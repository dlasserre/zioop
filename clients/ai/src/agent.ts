import { performance } from "node:perf_hooks";
import { writeFile } from "node:fs/promises";
import { join } from "node:path";
import { setTimeout as delay } from "node:timers/promises";
import type { Brain, BrainReply } from "./brain.js";
import { anywhere, direction, gameCommand, gift, MAX_HITS, MAX_PLAN, message, parseDecision, rebase, resource, type Decision, type Step } from "./commands.js";
import { allyState, applyEvent, applyReply, cellAfter, facesFoes, foesHere, freshFoes, initialState, maxHealth, MESSAGE_HEARD, note, objectiveMove, recruitReady, renderState, ritualReady, snapshot, threatened, tooStrong, wantedHere, MAX_TEAM, RESOURCE_CODES, RITUAL_SECONDS_PER_LEVEL, type State } from "./game.js";
import { Journal } from "./history.js";
import { Meter } from "./metrics.js";
import { GameConnection, Message, type GameEvent, type GameReply } from "./protocol.js";

export { initialState } from "./game.js";

const DECISION_TIMEOUT = 520_000;
const ACTION_TIMEOUT = 50_000;
const THINKING_TIMEOUT = 1_000;
const MAX_INVALID = 3;
const MAX_AUTO_TAKES = 8;
const WAIT_LOOKS = 5;
const POLL_MS = 250;
const REFLEX_POLL_MS = 50;
const LOW_HEALTH = 0.3;
const SAFE_HEALTH = 0.5;

export function ritualTimeout(level: number): number {
  return RITUAL_SECONDS_PER_LEVEL * 1000 * (level + 1) + 15_000;
}

function normalize(step: Step): Step {
  if (step.action === "MOVE" || step.action === "LOOK") return { action: step.action, arg: direction(step.arg).charAt(0) };
  if (step.action === "TAKE") return { action: step.action, arg: RESOURCE_CODES[resource(step.arg)]! };
  if (step.action === "ATTACK") return { action: step.action, arg: step.arg.trim().replace(/^#/, "") };
  if (step.action === "GIVE") {
    const { targetId, type } = gift(step.arg);
    return { action: step.action, arg: `${targetId}:${RESOURCE_CODES[type]!}` };
  }
  if (step.action === "BROADCAST") return { action: step.action, arg: message(step.arg) };
  return { action: step.action, arg: "" };
}

export type AgentOptions = {
  connection: GameConnection;
  brain: Brain;
  journal: Journal;
  runDirectory: string;
  maxDecisions: number;
  /** Fixed duration of every decision, so that models of different speeds act at the same pace. 0 disables it. */
  decisionTimeMs?: number;
  signal: AbortSignal;
  log?: (line: string) => void;
  verbose?: boolean;
};

export async function runAgent(options: AgentOptions): Promise<State> {
  const { connection, brain, journal, runDirectory, maxDecisions, signal } = options;
  const log = options.log ?? console.log;
  const verbose = options.verbose ?? false;
  const decisionTimeMs = options.decisionTimeMs ?? 0;
  const meter = new Meter(brain.pricing);
  const team = new Map<number, State>();
  const inboxes = new Map<number, GameEvent[]>();
  const tasks: Promise<void>[] = [];
  const halt = new AbortController();
  const teamSignal = AbortSignal.any([signal, halt.signal]);
  let decisions = 0;
  let invoking = 0;
  let overruns = 0;
  let stopRequested = false;
  let won = false;
  let failure: unknown;
  let saving: Promise<void> = Promise.resolve();

  /** Never awaited: a decision and its actions do not wait for the GUI. */
  function showThinking(agentId: number, thinking: boolean): void {
    if (showsThinking) void connection.notify(Message.THINKING, { agentID: agentId, thinking }, THINKING_TIMEOUT);
  }

  function inbox(agentId: number): GameEvent[] {
    let queue = inboxes.get(agentId);
    if (!queue) {
      queue = [];
      inboxes.set(agentId, queue);
    }
    return queue;
  }

  connection.onEvent = (event) => {
    if (Number.isSafeInteger(event.agentId)) inbox(Number(event.agentId)).push(event);
    // The server confirms the end of the round: every agent of the team stops, not only the addressee.
    if (event.type === "Victory") won = true;
  };

  const hello = await connection.request(Message.HELLO, { name: brain.name, model: brain.model }, ACTION_TIMEOUT, signal);
  const leader = initialState(hello);
  // Only a decoration of the GUI. An older server refuses it: asked once, before any other command.
  const showsThinking = await connection.notify(Message.THINKING, { agentID: leader.agentId, thinking: false }, THINKING_TIMEOUT);
  await journal.append({ command: "HELLO", parameters: { name: brain.name, model: brain.model }, reason: "Join the game", response: hello, durationMs: 0 });
  log(`Agent ${brain.name} #${leader.agentId} (${brain.model}) connecté en (${leader.x}, ${leader.y}).`);

  function save(status: string): Promise<void> {
    const content = JSON.stringify({ status, provider: brain.name, model: brain.model, effort: brain.effort,
      maxDecisions, decisionTimeMs: decisionTimeMs || null, decisionOverruns: overruns, state: snapshot(leader),
      team: [...team.values()].map(snapshot), metrics: meter.summary() }, null, 2);
    const write = saving.then(() => writeFile(join(runDirectory, "session.json"), content, { encoding: "utf8", mode: 0o600 }));
    saving = write.catch(() => {});
    return write;
  }

  function launch(state: State): void {
    team.set(state.agentId, state);
    tasks.push(pilot(state).catch((error: unknown) => {
      failure ??= error;
      halt.abort(error);
    }));
  }

  function report(): string {
    return `Bilan : ${meter.describe()}${decisionTimeMs > 0 ? `, délai fixe ${decisionTimeMs / 1000} s dépassé ${overruns} fois` : ""}`;
  }

  async function pilot(state: State): Promise<void> {
    const say = (line: string) => log(`[#${state.agentId}] ${line}`);
    const events = inbox(state.agentId);

    function drain(): { interrupt: string | null; died: boolean; ritualDone: boolean } {
      let interrupt: string | null = null;
      let died = false;
      let ritualDone = false;
      while (events.length > 0) {
        const event = events.shift()!;
        if (verbose) say(`  événement ${JSON.stringify(event)}`);
        const effect = applyEvent(state, event);
        interrupt ??= effect.interrupt;
        died ||= effect.died;
        ritualDone ||= effect.ritualDone;
      }
      return { interrupt, died, ritualDone };
    }

    async function act(step: Step, reason: string): Promise<{ reply: GameReply; interrupt: string | null }> {
      const request = gameCommand(step, state.agentId);
      const start = performance.now();
      let reply: GameReply;
      try {
        reply = await connection.request(request.type, request.payload, ACTION_TIMEOUT, teamSignal);
      } catch (error) {
        await journal.append({ command: step.action, parameters: request.payload, reason,
          response: { ok: false, data: { outcome: "unknown", message: "Transport interrupted; command is not retried" } }, durationMs: performance.now() - start });
        throw error;
      }
      meter.countAction();
      await journal.append({ command: step.action, parameters: request.payload, reason, response: reply, durationMs: performance.now() - start });
      // Hits still queued were dealt before this HEAL: the server healed from the health they left, so take it
      // first, then keep those events from overwriting the healed one later.
      if (step.action === "HEAL" && reply.ok) for (const event of events) if (event.type === "Damage") {
        if (Number.isSafeInteger(event.health)) state.health = Number(event.health);
        delete event.health;
      }
      const outcome = applyReply(state, step.action, step.arg, reply);
      say(`  ${step.action}${step.arg ? ` ${step.arg}` : ""} ${reply.ok ? "OK" : `KO — ${String(reply.data)}`}${verbose && reply.ok ? ` ${JSON.stringify(reply.data)}` : ""}`);
      if (outcome.spawned) {
        const { agentId, x, y } = outcome.spawned;
        say(`  Allié #${agentId} invoqué en (${x}, ${y}) : il joue désormais avec sa propre mémoire.`);
        launch(allyState(state, agentId, x, y));
      }
      return { reply, interrupt: outcome.interrupt };
    }

    async function autoTake(): Promise<string | null> {
      for (let i = 0; i < MAX_AUTO_TAKES && !won; ++i) {
        const wanted = wantedHere(state);
        if (wanted.length === 0) break;
        const { interrupt } = await act({ action: "TAKE", arg: RESOURCE_CODES[wanted[0]!]! }, "auto: ressource utile");
        if (interrupt) return interrupt;
      }
      return null;
    }

    async function ritual(reason: string): Promise<string> {
      const { reply } = await act({ action: "RITUAL", arg: "" }, reason);
      if (!reply.ok) return "rituel refusé";
      const deadline = Date.now() + ritualTimeout(state.level);
      say(`  Rituel en cours vers le niveau ${state.level + 1}...`);
      while (Date.now() < deadline) {
        const effect = drain();
        if (effect.died) return "mort";
        if (won) return "victoire";
        if (effect.ritualDone) return `rituel terminé, niveau ${state.level}`;
        await delay(250, undefined, { signal: teamSignal });
      }
      note(state, "attente du rituel expirée");
      return "rituel sans confirmation";
    }

    /** One step, with the automatic LOOK and TAKE that follow a MOVE. `event` is what the server announced meanwhile. */
    async function advance(step: Step, why: string, collect = true): Promise<{ ok: boolean; interrupt: string | null; event: string | null }> {
      const { reply, interrupt } = await act(step, why);
      let reason = interrupt;
      if (reply.ok && step.action === "MOVE" && !won) {
        const look = await act({ action: "LOOK", arg: step.arg }, "auto: observation après déplacement");
        reason ??= look.interrupt;
        if (!reason && collect) reason = await autoTake();
      }
      const effect = drain();
      if (effect.died) return { ok: reply.ok, interrupt: "mort", event: null };
      // Leaving the cell ends the fight. Cleared after drain(), which reads the hits received before the move.
      if (reply.ok && step.action === "MOVE") state.attackers.clear();
      return { ok: reply.ok, interrupt: reason, event: effect.interrupt };
    }

    /**
     * Follows the current objective without the AI. While the AI thinks (`answered` given), it goes on until the reply
     * and keeps the messages for later; otherwise it stops after MAX_PLAN moves or at the first event.
     * `danger` tells that the situation changed too much for a plan written before.
     */
    async function pursue(answered?: () => boolean): Promise<{ interrupt: string | null; danger: boolean }> {
      const { objective } = state;
      const blocked = new Set<string>();
      let heading: string | null = null;
      let heard: string | null = null;
      if (answered && threatened(state)) return { interrupt: null, danger: false };
      for (let moves = 0; answered ? !answered() : moves < MAX_PLAN; ++moves) {
        if (won || stopRequested || !state.alive) break;
        // Useful resources can already lie here, for instance after a ritual changed the needs.
        const here = `${state.x},${state.y}`;
        if ((objective === "HARVEST" || objective === "RECRUIT") && !blocked.has(here) && (await autoTake())) blocked.add(here);
        const move = objectiveMove(state, objective, blocked, heading);
        if (!move) {
          if (objective === "HARVEST" && ritualReady(state)) heard ??= "récolte terminée, rituel possible";
          else if (objective === "RECRUIT" && recruitReady(state)) heard ??= "récolte terminée, renfort possible";
          else if (objective === "RECRUIT" && state.members.size >= MAX_TEAM) heard ??= "équipe complète, renfort inutile";
          // Surrounded by foes to avoid: wait for them to leave instead of calling the AI for nothing.
          else if (!answered && moves === 0) heard ??= await watch();
          break;
        }
        const next = cellAfter(state.x, state.y, move);
        const { ok, interrupt, event } = await advance({ action: "MOVE", arg: move }, `auto: objectif ${objective}`);
        if (!state.alive) return { interrupt: "mort", danger: true };
        if (threatened(state)) return { interrupt: [interrupt, event].filter(Boolean).join(" ; "), danger: true };
        heard ??= event;
        if (heard && !answered) break;
        // A refused MOVE or TAKE is no reason to call the AI: this cell is left aside.
        if (interrupt) blocked.add(`${next.x},${next.y}`);
        if (ok) heading = move;
      }
      return { interrupt: heard, danger: false };
    }

    /** Stands still and looks around for about 5 seconds, or until something happens. */
    async function watch(): Promise<string> {
      const known = new Set(foesHere(state).map(([id]) => id));
      for (let i = 0; i < WAIT_LOOKS && !won; ++i) {
        // These LOOKs must not flush the recent actions shown to the AI.
        const recent = [...state.recent];
        await act({ action: "LOOK", arg: "NESW".charAt(i % 4) }, "auto: attente");
        state.recent = recent;
        for (let waited = 0; ; waited += POLL_MS) {
          const effect = drain();
          if (effect.died) return "mort";
          if (effect.interrupt) return effect.interrupt;
          if (won || waited >= 3 * POLL_MS) break;
          await delay(POLL_MS, undefined, { signal: teamSignal });
        }
        const newcomers = foesHere(state).filter(([id]) => !known.has(id));
        if (newcomers.length > 0) return `agents sur ta case: ${newcomers.map(([id]) => `#${id}`).join(" ")}`;
      }
      return "attente terminée";
    }

    /**
     * Follows FIGHT or FLEE without the AI, with the same contract as pursue(). Hits and enemies are its job:
     * while the AI thinks, only its reply ends it. `objective` differs from the one of the AI for a reflex.
     */
    async function battle(answered?: () => boolean, objective = state.objective): Promise<{ interrupt: string | null; danger: boolean }> {
      const why = `auto: ${objective === state.objective ? "objectif" : "réflexe"} ${objective}`;
      const known = new Set(foesHere(state).map(([id]) => id));
      const share = () => state.health / maxHealth(state.level);
      const weakened = share() <= LOW_HEALTH;
      const skipped = new Set<number>();
      const blocked = new Set<string>();
      let heading: string | null = null;
      let heard: string | null = null;
      let canHeal = true;
      let scan: string[] = [];
      let moves = 0;
      let hits = 0;
      while (answered ? !answered() : moves < MAX_PLAN && hits < MAX_HITS) {
        const { interrupt: event } = drain();
        if (event === MESSAGE_HEARD) heard ??= event;
        if (won || stopRequested || !state.alive || (heard && !answered)) break;
        const foes = foesHere(state);
        if (state.attackers.size > 0 && foes.length === 0) {
          // Hit by someone not seen yet, or already gone.
          await act({ action: "LOOK", arg: heading ?? "N" }, why);
          if (foesHere(state).length === 0) state.attackers.clear();
          continue;
        }
        if (canHeal && state.inventory[3]! > 0 && share() <= (state.objective === "FLEE" && foes.length === 0 ? SAFE_HEALTH : LOW_HEALTH)) {
          canHeal = !(await act({ action: "HEAL", arg: "" }, why)).interrupt;
          continue;
        }
        const chasing = objective === "FIGHT" && freshFoes(state).some(([id, foe]) => !tooStrong(state, foe) && !skipped.has(id));
        if (objective === "FIGHT") {
          const stronger = foes.find(([, foe]) => tooStrong(state, foe));
          if (stronger && !answered && !known.has(stronger[0])) {
            heard = `adversaire plus fort sur ta case: #${stronger[0]}`;
            break;
          }
          const target = stronger ? undefined : foes.find(([id]) => !skipped.has(id));
          if (target) {
            if (!answered && !weakened && share() <= LOW_HEALTH) {
              heard = "pv bas";
              break;
            }
            const [id] = target;
            const { kills } = state;
            ++hits;
            const { interrupt } = await act({ action: "ATTACK", arg: String(id) }, why);
            if (state.kills > kills && !answered) {
              heard = `#${id} éliminé`;
              break;
            }
            // Still there but out of reach, for instance during its ritual: leave it alone for now.
            if (interrupt && state.agents.has(id)) skipped.add(id);
            // From level 2, the agent sees the neighbouring cells: look for the runaway.
            else if (interrupt && state.level > 1) scan = ["N", "E", "S", "W"];
            continue;
          }
          if (chasing || stronger) scan = [];
          const side = scan.shift();
          if (side) {
            await act({ action: "LOOK", arg: side }, why);
            continue;
          }
        }
        const move = objectiveMove(state, objective, blocked, heading, skipped);
        if (!move) {
          if (!answered) {
            heard = moves > 0 ? "à l'écart" : await watch();
            break;
          }
          blocked.clear();
          await delay(POLL_MS, undefined, { signal: teamSignal });
          continue;
        }
        ++moves;
        const next = cellAfter(state.x, state.y, move);
        const step = await advance({ action: "MOVE", arg: move }, why, objective === "FIGHT" && !chasing);
        if (step.event === MESSAGE_HEARD) heard ??= step.event;
        if (step.ok) heading = move;
        else blocked.add(`${next.x},${next.y}`);
      }
      // The AI is about to be called: a hit does not tell the health left to the foe, a LOOK does.
      if (!answered && hits > 0 && !won && state.alive && foesHere(state).length > 0) {
        await act({ action: "LOOK", arg: heading ?? "N" }, why);
        if (drain().interrupt === MESSAGE_HEARD) heard ??= MESSAGE_HEARD;
      }
      if (!state.alive) return { interrupt: "mort", danger: true };
      const newcomers = foesHere(state).filter(([id]) => !known.has(id)).map(([id]) => `#${id}`);
      const danger = newcomers.length > 0;
      return { interrupt: heard ?? (danger ? `agents sur ta case: ${newcomers.join(" ")}` : null), danger };
    }

    /**
     * Survival reflex while the AI thinks: runs from a stronger enemy, hits back an attacker of the same level or lower
     * as long as it stays on the cell. An enemy that does not hit is left alone: it may be a temporary ally.
     * `known` holds the foes described to the AI.
     */
    async function defend(answered: () => boolean, known: Set<number>): Promise<{ interrupt: string | null; danger: boolean }> {
      const why = "auto: réflexe riposte";
      const skipped = new Set<number>();
      const sought = new Set<number>();
      let heard: string | null = null;
      let canHeal = true;
      while (!answered()) {
        const { health } = state;
        heard ??= drain().interrupt;
        if (won || stopRequested || !state.alive) break;
        // Hit again: the attacker is within reach, or came back.
        if (state.health < health) {
          skipped.clear();
          sought.clear();
        }
        const foes = foesHere(state);
        const unseen = [...state.attackers].filter((id) => !sought.has(id) && !foes.some(([foe]) => foe === id));
        if (unseen.length > 0) {
          for (const id of unseen) sought.add(id);
          await act({ action: "LOOK", arg: "N" }, why);
          continue;
        }
        const stronger = foes.find(([, foe]) => tooStrong(state, foe));
        if (stronger) {
          await battle(answered, "FLEE");
          return { interrupt: state.alive ? `fuite devant #${stronger[0]}, plus fort que toi` : "mort", danger: true };
        }
        if (canHeal && threatened(state) && state.inventory[3]! > 0 && state.health <= LOW_HEALTH * maxHealth(state.level)) {
          canHeal = !(await act({ action: "HEAL", arg: "" }, why)).interrupt;
          continue;
        }
        const target = foes.find(([id]) => state.attackers.has(id) && !skipped.has(id));
        if (!target) {
          await delay(REFLEX_POLL_MS, undefined, { signal: teamSignal });
          continue;
        }
        const { interrupt } = await act({ action: "ATTACK", arg: String(target[0]) }, why);
        // Out of reach: it is in its ritual, or its level has changed since it was seen.
        if (interrupt && state.agents.has(target[0])) {
          skipped.add(target[0]);
          await act({ action: "LOOK", arg: "N" }, why);
        }
      }
      if (!state.alive) return { interrupt: "mort", danger: true };
      const newcomers = foesHere(state).filter(([id]) => !known.has(id)).map(([id]) => `#${id}`);
      return newcomers.length > 0 ? { interrupt: `agents sur ta case: ${newcomers.join(" ")}`, danger: true } : { interrupt: heard, danger: false };
    }

    /** What the agent does while the AI thinks: its objective, then its reflexes as soon as it stops. */
    async function meantime(answered: () => boolean): Promise<{ interrupt: string | null; danger: boolean }> {
      if (facesFoes(state.objective)) return battle(answered);
      const known = new Set(foesHere(state).map(([id]) => id));
      const walk = await pursue(answered);
      const reflex = await defend(answered, known);
      const reasons = new Set([walk.interrupt, reflex.interrupt].filter((reason) => reason !== null));
      return { interrupt: [...reasons].join(" ; ") || null, danger: walk.danger || reflex.danger };
    }

    /** `heard` is an event received while the AI was thinking: it still lets the first step through. */
    async function execute(decision: Decision, from: { x: number; y: number }, heard: string | null): Promise<{ interrupt: string | null; stop: boolean }> {
      const { objective } = decision;
      const moved = from.x !== state.x || from.y !== state.y;
      const plan = moved && facesFoes(objective) ? anywhere(decision.plan) : decision.plan;
      if (plan.length === 0) {
        const interrupt = heard ?? (objective === "NONE" ? await watch() : (await (facesFoes(objective) ? battle() : pursue())).interrupt);
        return { interrupt: interrupt ?? `objectif ${objective} poursuivi`, stop: !state.alive };
      }
      for (const step of rebase(plan.map(normalize), from, state)) {
        if (won) break;
        if (step.action === "STOP") return { interrupt: null, stop: true };
        if (step.action === "RITUAL") return { interrupt: await ritual(decision.why), stop: !state.alive };
        const recruiting = step.action === "INVOCATION";
        if (recruiting && state.members.size + invoking >= MAX_TEAM) {
          note(state, `INVOCATION ignorée: équipe complète (${MAX_TEAM} agents)`);
          return { interrupt: "équipe complète", stop: false };
        }
        if (recruiting) ++invoking;
        const { interrupt, event } = await advance(step, decision.why).finally(() => { if (recruiting) --invoking; });
        if (!state.alive) return { interrupt: "mort", stop: true };
        const reason = interrupt ?? event ?? heard;
        if (reason) return { interrupt: reason, stop: false };
      }
      return { interrupt: "plan terminé", stop: false };
    }

    async function ask(prompt: string, abort: AbortSignal): Promise<{ reply: BrainReply; latency: number }> {
      const start = performance.now();
      showThinking(state.agentId, true);
      let reply: BrainReply;
      try {
        reply = await brain.decide(prompt, AbortSignal.any([teamSignal, abort, AbortSignal.timeout(DECISION_TIMEOUT)]));
      } finally {
        showThinking(state.agentId, false);
      }
      const latency = performance.now() - start;
      const usageLine = meter.record(reply.usage, latency, prompt.length);
      say(`  [IA] ${usageLine}`);
      if (decisionTimeMs > 0) {
        if (latency > decisionTimeMs) {
          ++overruns;
          say(`  Délai de décision dépassé : ${Math.round(latency)} ms pour ${decisionTimeMs} ms.`);
        } else {
          await delay(decisionTimeMs - latency, undefined, { signal: teamSignal });
        }
      }
      return { reply, latency };
    }

    let interruption: string | null = state === leader ? "début de partie" : "tu viens d'être invoqué";
    let invalid = 0;
    const initial = await act({ action: "LOOK", arg: "N" }, "auto: observation initiale");
    interruption = initial.interrupt ?? interruption;
    if (!initial.interrupt) interruption = (await autoTake()) ?? interruption;
    for (;;) {
      teamSignal.throwIfAborted();
      const effect = drain();
      if (effect.died || !state.alive) {
        say("Agent éliminé.");
        return;
      }
      if (won || stopRequested || decisions >= maxDecisions) return;
      const call = decisions++;
      interruption = effect.interrupt ?? interruption;
      const prompt = renderState(state, maxDecisions - call, interruption, [...team.values()]);
      if (verbose) say(`--- prompt (${prompt.length} car.) ---\n${prompt}\n---`);
      const from = { x: state.x, y: state.y };
      // The agent follows its objective while the AI thinks. Both have ended before the plan starts: one command at a time.
      const broken = new AbortController();
      let answered = false;
      const thinking = ask(prompt, broken.signal).finally(() => { answered = true; });
      const walking = meantime(() => answered).catch((error: unknown) => { broken.abort(error); throw error; });
      await Promise.allSettled([thinking, walking]);
      const meanwhile = await walking;
      const { reply, latency } = await thinking;
      // The round ended, or the agent died, while the AI was thinking: its plan is dropped.
      if (won || !state.alive) continue;
      let decision: Decision;
      try {
        decision = parseDecision(reply.text);
      } catch (error) {
        const message = error instanceof Error ? error.message : "Invalid decision";
        await journal.append({ command: "INVALID_DECISION", parameters: { agentId: state.agentId, text: reply.text.slice(0, 500) }, reason: "Decision rejected by client", response: { ok: false, data: message }, durationMs: latency });
        if (++invalid >= MAX_INVALID) throw new Error(`${brain.name} produced ${MAX_INVALID} invalid decisions; stopping`);
        interruption = `décision invalide: ${message}`;
        continue;
      }
      invalid = 0;
      state.memory = decision.memory;
      // A new enemy came while the AI was thinking: the plan is outdated, unless the AI chose to fight or to flee.
      const dropped = meanwhile.danger && !facesFoes(decision.objective);
      if (!dropped || !facesFoes(state.objective)) state.objective = decision.objective;
      await journal.append({ command: "DECISION", parameters: { agentId: state.agentId, objective: decision.objective, plan: decision.plan, memory: decision.memory }, reason: decision.why,
        response: { ok: true, data: { usage: reply.usage, latencyMs: Math.round(latency), promptChars: prompt.length, ...(meanwhile.danger ? { dropped: meanwhile.interrupt } : {}) } }, durationMs: latency });
      say(`[${call + 1}/${maxDecisions}] ${decision.objective === "NONE" && decision.plan.length > 0 ? "" : `{${decision.objective}} `}${decision.plan.map((step) => `${step.action}${step.arg ? ` ${step.arg}` : ""}`).join(", ")} — ${decision.why}`);
      if (verbose) say(`  mémoire: ${decision.memory}`);
      if (dropped) {
        say(`  Plan abandonné : ${meanwhile.interrupt}.`);
        interruption = meanwhile.interrupt;
        await save("running");
        continue;
      }
      const result = await execute(meanwhile.danger ? { ...decision, plan: [] } : decision, from, meanwhile.danger ? null : meanwhile.interrupt);
      if (result.stop) {
        if (state.alive) {
          stopRequested = true;
          say("Arrêt demandé par l'IA.");
        } else {
          say("Agent éliminé.");
        }
        return;
      }
      interruption = result.interrupt;
      await save("running");
    }
  }

  try {
    await save("running");
    launch(leader);
    for (let i = 0; i < tasks.length; ++i) await tasks[i];
  } finally {
    connection.onEvent = undefined;
  }

  if (failure !== undefined) {
    log(report());
    await save(signal.aborted ? "interrupted" : "failed");
    throw failure;
  }

  const alive = [...team.values()].some((member) => member.alive);
  const status = won ? "victory" : !alive ? "died" : stopRequested ? "stopped" : "decision_limit";
  log({ victory: "Victoire : la manche est gagnée, arrêt.", died: "Tous les agents sont éliminés : arrêt.", stopped: "Arrêt demandé par l'IA.", decision_limit: "Limite de décisions atteinte." }[status]);
  log(report());
  await save(status);
  return leader;
}
