import { performance } from "node:perf_hooks";
import { writeFile } from "node:fs/promises";
import { join } from "node:path";
import { setTimeout as delay } from "node:timers/promises";
import type { Brain } from "./brain.js";
import { direction, gameCommand, gift, message, parseDecision, resource, type Decision, type Step } from "./commands.js";
import { allyState, applyEvent, applyReply, initialState, note, renderState, snapshot, wantedHere, RESOURCE_CODES, RITUAL_SECONDS_PER_LEVEL, type State } from "./game.js";
import { Journal } from "./history.js";
import { Meter } from "./metrics.js";
import { GameConnection, Message, type GameEvent, type GameReply } from "./protocol.js";

export { initialState } from "./game.js";

const DECISION_TIMEOUT = 520_000;
const ACTION_TIMEOUT = 50_000;
const MAX_INVALID = 3;
const MAX_AUTO_TAKES = 8;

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
  let overruns = 0;
  let stopRequested = false;
  let failure: unknown;
  let saving: Promise<void> = Promise.resolve();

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
  };

  const hello = await connection.request(Message.HELLO, { name: brain.name, model: brain.model }, ACTION_TIMEOUT, signal);
  const leader = initialState(hello);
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
      for (let i = 0; i < MAX_AUTO_TAKES; ++i) {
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
        if (effect.ritualDone) return `rituel terminé, niveau ${state.level}`;
        await delay(250, undefined, { signal: teamSignal });
      }
      note(state, "attente du rituel expirée");
      return "rituel sans confirmation";
    }

    async function execute(decision: Decision): Promise<{ interrupt: string | null; stop: boolean }> {
      for (const raw of decision.plan) {
        const step = normalize(raw);
        if (step.action === "STOP") return { interrupt: null, stop: true };
        if (step.action === "RITUAL") return { interrupt: await ritual(decision.why), stop: !state.alive };
        const { reply, interrupt } = await act(step, decision.why);
        let reason = interrupt;
        if (reply.ok && step.action === "MOVE") {
          const look = await act({ action: "LOOK", arg: step.arg }, "auto: observation après déplacement");
          reason ??= look.interrupt;
          if (!reason) reason = await autoTake();
        }
        const effect = drain();
        if (effect.died) return { interrupt: "mort", stop: true };
        reason ??= effect.interrupt;
        if (reason) return { interrupt: reason, stop: false };
      }
      return { interrupt: "plan terminé", stop: false };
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
      if (stopRequested || decisions >= maxDecisions) return;
      const call = decisions++;
      interruption = effect.interrupt ?? interruption;
      const prompt = renderState(state, maxDecisions - call, interruption, [...team.values()]);
      if (verbose) say(`--- prompt (${prompt.length} car.) ---\n${prompt}\n---`);
      const start = performance.now();
      const reply = await brain.decide(prompt, AbortSignal.any([teamSignal, AbortSignal.timeout(DECISION_TIMEOUT)]));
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
      await journal.append({ command: "DECISION", parameters: { agentId: state.agentId, plan: decision.plan, memory: decision.memory }, reason: decision.why,
        response: { ok: true, data: { usage: reply.usage, latencyMs: Math.round(latency), promptChars: prompt.length } }, durationMs: latency });
      say(`[${call + 1}/${maxDecisions}] ${decision.plan.map((step) => `${step.action}${step.arg ? ` ${step.arg}` : ""}`).join(", ")} — ${decision.why}`);
      if (verbose) say(`  mémoire: ${decision.memory}`);
      const result = await execute(decision);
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
  const status = !alive ? "died" : stopRequested ? "stopped" : "decision_limit";
  log(status === "died" ? "Tous les agents sont éliminés : arrêt." : status === "stopped" ? "Arrêt demandé par l'IA." : "Limite de décisions atteinte.");
  log(report());
  await save(status);
  return leader;
}
