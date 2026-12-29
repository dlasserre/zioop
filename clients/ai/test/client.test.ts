import assert from "node:assert/strict";
import { test, type TestContext } from "node:test";
import { createServer, type Socket } from "node:net";
import { mkdtemp, readFile, rm } from "node:fs/promises";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { setTimeout as delay } from "node:timers/promises";
import { FrameDecoder, GameConnection, Message, encode } from "../src/protocol.js";
import { GAME_INSTRUCTIONS, gameCommand, parseDecision, type Step } from "../src/commands.js";
import { Journal, readJournal } from "../src/history.js";
import { ritualTimeout, runAgent } from "../src/agent.js";
import { allyState, applyEvent, applyReply, initialState, missing, renderState, ritualReady, wantedHere } from "../src/game.js";
import { sdkOptions, threadOptions, type Brain } from "../src/brain.js";
import { readConfig, redact } from "../src/config.js";
import { isLoggedIn } from "../src/codex-login.js";

function plan(steps: [Step["action"], string?][], memory = "Remember the fruit"): string {
  return JSON.stringify({ plan: steps.map(([action, arg]) => ({ action, arg: arg ?? "" })), memory, why: "Test" });
}

function brain(replies: string[], prompts: string[] = []): Brain {
  return {
    name: "Test",
    model: "test-model",
    pricing: { input: 1, output: 1, cacheRead: 1, cacheWrite: 1 },
    effort: "low",
    async decide(prompt) {
      prompts.push(prompt);
      return { text: replies.shift() ?? plan([["STOP"]]), usage: { input: 10, output: 5, cacheRead: 100, cacheWrite: 0, thinking: 2 } };
    },
  };
}

function rawFrame(type: number, text: string): Buffer {
  const body = Buffer.from(text, "utf8");
  const header = Buffer.alloc(6);
  header.writeUInt16BE(type, 0);
  header.writeUInt32BE(body.length, 2);
  return Buffer.concat([header, body]);
}

async function fixture(t: TestContext, handler: (type: number, data: Record<string, unknown>, socket: Socket) => void) {
  const sockets = new Set<Socket>();
  const server = createServer((socket) => {
    sockets.add(socket);
    socket.on("close", () => sockets.delete(socket));
    socket.on("error", () => {});
    const decoder = new FrameDecoder();
    socket.on("data", (chunk: Buffer) => {
      for (const frame of decoder.push(chunk)) handler(frame.type, JSON.parse(frame.payload) as Record<string, unknown>, socket);
    });
  });
  await new Promise<void>((resolve) => server.listen(0, "127.0.0.1", resolve));
  const address = server.address();
  assert(address && typeof address === "object");
  t.after(async () => {
    for (const socket of sockets) socket.destroy();
    await new Promise<void>((resolve) => server.close(() => resolve()));
  });
  const connection = new GameConnection();
  t.after(() => connection.close());
  await connection.connect("127.0.0.1", address.port, new AbortController().signal);
  return connection;
}

async function directory(t: TestContext): Promise<string> {
  const path = await mkdtemp(join(tmpdir(), "zioop-client-test-"));
  t.after(() => rm(path, { recursive: true, force: true }));
  return path;
}

test("binary protocol supports fragmented and coalesced UTF-8 frames", () => {
  const first = encode(0, { message: "récolté" });
  assert.equal(first.readUInt32BE(2), Buffer.byteLength(JSON.stringify({ message: "récolté" })));
  const combined = Buffer.concat([first, encode(1, "refusé")]);
  const decoder = new FrameDecoder();
  const frames = [];
  for (const byte of combined) frames.push(...decoder.push(Buffer.from([byte])));
  assert.equal(frames.length, 2);
  assert.deepEqual(JSON.parse(frames[0]!.payload), { message: "récolté" });
  assert.equal(frames[1]!.type, 1);
  const bad = Buffer.alloc(6);
  bad.writeUInt32BE(2 * 1024 * 1024, 2);
  assert.throws(() => new FrameDecoder().push(bad), /1 MiB/);
});

test("plans restrict actions and arguments", () => {
  const decision = parseDecision(plan([["MOVE", "W"], ["TAKE", "pomme"], ["ATTACK", "#7"], ["LOOK", "north"]]));
  assert.deepEqual(gameCommand(decision.plan[0]!, 12), { type: 1, payload: { agentID: 12, direction: 270 } });
  assert.deepEqual(gameCommand(decision.plan[1]!, 12), { type: 3, payload: { agentID: 12, type: 0 } });
  assert.deepEqual(gameCommand(decision.plan[2]!, 12), { type: 5, payload: { agentID: 12, targetId: 7 } });
  assert.deepEqual(gameCommand(decision.plan[3]!, 12), { type: 2, payload: { agentID: 12, direction: 0 } });
  assert.equal(gameCommand({ action: "TAKE", arg: "w" }, 12).payload.type, 3);
  assert.throws(() => parseDecision(plan([["MOVE", "UP"]])), /direction/);
  assert.throws(() => parseDecision(plan([["TAKE", "gold"]])), /resource/);
  assert.throws(() => parseDecision(plan([["ATTACK", "0"]])), /target/);
  assert.throws(() => parseDecision(plan([])), /at least one/);
  assert.throws(() => parseDecision(JSON.stringify({ plan: [{ action: "DROP", arg: "" }], memory: "", why: "" })), /Unsupported/);
  assert.equal(parseDecision(plan(Array.from({ length: 12 }, (): [Step["action"], string] => ["MOVE", "N"]))).plan.length, 8);
  assert.equal(parseDecision(plan([["STOP"]], "x".repeat(900))).memory.length, 200);
});

test("SDK uses API key authentication, isolated context and read-only permissions", () => {
  const options = sdkOptions({ method: "api", apiKey: "test-secret" }, "/session", { PATH: "runtime", OPENAI_API_KEY: "do-not-inherit", CODEX_HOME: "/personal", GITHUB_TOKEN: "private" });
  assert.equal(options.apiKey, "test-secret");
  assert.equal(options.env?.PATH, "runtime");
  assert.equal(options.env?.OPENAI_API_KEY, undefined);
  assert.equal(options.env?.GITHUB_TOKEN, undefined);
  assert.equal(options.env?.CODEX_HOME, join("/session", "codex-home"));
  assert.equal(options.config?.forced_login_method, "api");
  assert.equal(threadOptions("/session").sandboxMode, "read-only");
  assert.equal(threadOptions("/session").approvalPolicy, "never");
  assert.equal(threadOptions("/session").networkAccessEnabled, false);
  assert.equal(threadOptions("/session").webSearchMode, "disabled");
  assert.equal(threadOptions("/session").model, undefined);
});

test("ChatGPT subscription uses its own Codex home and never an API key", () => {
  const options = sdkOptions({ method: "chatgpt", home: "/game-login" }, "/session", { OPENAI_API_KEY: "do-not-inherit", CODEX_API_KEY: "do-not-inherit", CODEX_HOME: "/personal" });
  assert.equal("apiKey" in options, false);
  assert.equal(options.env?.OPENAI_API_KEY, undefined);
  assert.equal(options.env?.CODEX_API_KEY, undefined);
  assert.equal(options.env?.CODEX_HOME, "/game-login");
  assert.equal(options.config?.forced_login_method, "chatgpt");
});

test("ChatGPT login status is false for an empty Codex home", async (t) => {
  assert.equal(isLoggedIn(await directory(t)), false);
});

test("config selects the Codex authentication method", () => {
  assert.equal(readConfig([], {}).auth, "api");
  assert.equal(readConfig([], { CODEX_AUTH: "" }).auth, "api");
  assert.equal(readConfig(["--auth", "chatgpt"], {}).auth, "chatgpt");
  assert.equal(readConfig([], { CODEX_AUTH: "chatgpt" }).auth, "chatgpt");
  assert.equal(readConfig(["--auth", "api"], { CODEX_AUTH: "chatgpt" }).auth, "api");
  assert.equal(readConfig(["--provider", "claude"], { CODEX_AUTH: "chatgpt" }).auth, "api");
  assert.throws(() => readConfig(["--auth", "other"], {}), /auth/);
  assert.throws(() => readConfig(["--provider", "claude", "--auth", "chatgpt"], {}), /codex/);
});

test("config resolves Claude model aliases, effort and verbosity", () => {
  assert.equal(readConfig(["--port", "1234", "--max-decisions", "3"], {}).port, 1234);
  assert.throws(() => readConfig(["--max-decisions", "0"], {}), /between/);
  assert.throws(() => readConfig(["--api-key", "secret"], {}));
  assert.equal(redact("token test-secret and sk-abcdefghi", "test-secret"), "token [REDACTED] and [REDACTED]");
  assert.equal(readConfig([], {}).provider, "codex");
  assert.equal(readConfig([], {}).claudeModel, null);
  assert.equal(readConfig(["--provider", "claude"], {}).claudeModel?.id, "claude-opus-5-5");
  assert.equal(readConfig(["--provider", "claude", "--model", "haiku"], {}).claudeModel?.id, "claude-haiku-5-5");
  assert.equal(readConfig(["--provider", "claude", "-m", "Sonnet"], {}).claudeModel?.id, "claude-sonnet-5-5");
  assert.equal(readConfig(["--provider", "claude"], { CLAUDE_MODEL: "fable" }).claudeModel?.id, "claude-fable-5-1");
  assert.equal(readConfig(["--provider", "claude", "--model", "claude-opus-5"], {}).claudeModel?.pricing, null);
  assert.throws(() => readConfig(["--provider", "claude", "--model", "gpt"], {}), /model/);
  assert.equal(readConfig(["--provider", "codex"], { ZIOOP_PROVIDER: "claude", CODEX_MODEL: "codex-model" }).model, "codex-model");
  assert.equal(readConfig([], {}).effort, "low");
  assert.equal(readConfig(["--effort", "HIGH"], {}).effort, "high");
  assert.throws(() => readConfig(["--effort", "turbo"], {}), /effort/);
  assert.equal(readConfig(["-v"], {}).verbose, true);
  assert.throws(() => readConfig(["--provider", "unknown"], {}), /provider/);
});

test("history paginates older events and persists actual replies", async (t) => {
  const path = join(await directory(t), "history.jsonl");
  const journal = new Journal(path);
  for (let i = 0; i < 25; ++i) await journal.append({ command: "MOVE", parameters: { direction: 90 }, reason: "Explore", response: { ok: i % 2 === 0, data: i }, durationMs: 2 });
  const last = journal.page(null, 5);
  assert.deepEqual(last.entries.map((entry) => entry.sequence), [21, 22, 23, 24, 25]);
  assert.equal(last.nextBefore, 21);
  assert.equal((await readJournal(path))[1]!.response.ok, false);
});

test("state follows server replies, rituals and events", () => {
  const state = initialState({ ok: true, data: { agentId: 12, position: { x: 2, y: 3 } } });
  assert.equal(applyReply(state, "MOVE", "E", { ok: false, data: "Unable to move agent" }).interrupt, "MOVE refusé");
  assert.equal(state.maxX, 2);
  applyReply(state, "MOVE", "W", { ok: true, data: { agentId: 12, position: { x: 1, y: 3 } } });
  assert.equal(state.x, 1);
  assert.equal(state.visited.has("1,3"), true);
  applyReply(state, "TAKE", "a", { ok: true, data: { agentId: 12, taken: true, inventory: { resources: [{ type: 0, quantity: 5 }, { type: 1, quantity: 3 }, { type: 2, quantity: 1 }, { type: 3, quantity: 1 }] } } });
  assert.deepEqual(state.inventory, [5, 3, 1, 1]);
  assert.equal(ritualReady(state), true);
  applyReply(state, "RITUAL", "", { ok: true, data: { agentId: 12, status: 0 } });
  assert.deepEqual(state.inventory, [0, 0, 0, 0]);
  assert.equal(state.ritualLevel, 2);
  assert.equal(applyEvent(state, { type: "Ritual", agentId: 12, level: 2 }).ritualDone, true);
  assert.equal(state.level, 2);
  assert.deepEqual(missing(state), [10, 4, 2, 2]);
  assert.equal(ritualTimeout(2), 30_000);
  state.inventory = [3, 0, 1, 0];
  applyEvent(state, { type: "RottenResources", agentId: 12, resources: [2, 0] });
  assert.deepEqual(state.inventory, [2, 0, 0, 0]);
  assert.equal(applyEvent(state, { type: "Died", agentId: 99 }).died, false);
  assert.equal(applyEvent(state, { type: "Message", agentId: 12, speakerId: 4, message: "salut", direction: 0 }).interrupt, "message reçu");
  assert.equal(applyEvent(state, { type: "Died", agentId: 12 }).died, true);
  assert.equal(state.alive, false);
});

test("an invoked ally gets its own state and shows up in the team line", () => {
  const leader = initialState({ ok: true, data: { agentId: 12, position: { x: 2, y: 2 } } });
  leader.inventory = [10, 5, 3, 0];
  const outcome = applyReply(leader, "INVOCATION", "", { ok: true, data: { agentId: 12, spawnedAgentId: 13, position: [5, 6] } });
  assert.deepEqual(outcome.spawned, { agentId: 13, x: 5, y: 6 });
  assert.deepEqual(leader.inventory, [0, 0, 0, 0]);
  const ally = allyState(leader, 13, 5, 6);
  assert.equal(ally.allies, leader.allies);
  assert.ok(leader.allies.has(13) && ally.allies.has(12));
  ally.inventory[0] = 3;
  assert.equal(leader.inventory[0], 0);
  const look = applyReply(leader, "LOOK", "N", { ok: true, data: { cells: [{ position: [2, 2], agents: [{ id: 13, level: 1, health: 100 }] }] } });
  assert.equal(look.interrupt, null);
  assert.match(renderState(leader, 3, null, [leader, ally]), /agent=#12 .*\n[\s\S]*équipe: #13 niv1 pv100 en 5,6/);
  assert.match(renderState(ally, 3, null, [leader, ally]), /équipe: #12 niv1/);
});

test("LOOK feeds known resources, agents and the compact prompt", () => {
  const state = initialState({ ok: true, data: { agentId: 12, position: { x: 2, y: 2 } } });
  const outcome = applyReply(state, "LOOK", "N", { ok: true, data: { agentId: 12, cells: [
    { position: [2, 2], resources: [{ type: 0 }, { type: 2 }, { type: 0 }], agents: [{ id: 7, level: 1, health: 90 }, { id: 12, level: 1, health: 100 }] },
    { position: [2, 1], resources: [{ type: 1 }] },
  ] } });
  assert.match(outcome.interrupt!, /#7/);
  assert.deepEqual(wantedHere(state), [0, 2, 0]);
  assert.equal(state.agents.has(12), false);
  applyReply(state, "ATTACK", "7", { ok: true, data: { agentId: 12, targetId: 7, killed: 0 } });
  assert.equal(state.kills, 1);
  const prompt = renderState(state, 5, "test");
  assert.match(prompt, /pos=2,2 niv=1/);
  assert.match(prompt, /2,1:c/);
  assert.match(prompt, /@/);
  assert.ok(prompt.length < 1500, `prompt too long: ${prompt.length}`);
});

test("a TAKE answered OK without a resource counts as a refusal", () => {
  const state = initialState({ ok: true, data: { agentId: 12, position: { x: 2, y: 2 } } });
  applyReply(state, "LOOK", "N", { ok: true, data: { cells: [{ position: [2, 2], resources: [{ type: 0 }, { type: 0 }, { type: 1 }] }] } });
  const outcome = applyReply(state, "TAKE", "a", { ok: true, data: { taken: false, inventory: { resources: [{ type: 2, quantity: 1 }] } } });
  assert.equal(outcome.interrupt, "TAKE refusé");
  assert.deepEqual(state.inventory, [0, 0, 1, 0]);
  assert.deepEqual(state.resources.get("2,2"), [1]);
  assert.match(state.recent.at(-1)!, /TAKE a KO/);
});

test("a refused TAKE forgets the resource only when the server no longer finds it", () => {
  const cases: [string, number[] | undefined][] = [
    ["Resource not found", [1]],
    ["Cant take resource.", [0, 0, 1]],
    ["Ritual in progress.", [0, 0, 1]],
    ["Agent not yet ready.", [0, 0, 1]],
  ];
  for (const [reason, expected] of cases) {
    const state = initialState({ ok: true, data: { agentId: 12, position: { x: 2, y: 2 } } });
    applyReply(state, "LOOK", "N", { ok: true, data: { cells: [{ position: [2, 2], resources: [{ type: 0 }, { type: 0 }, { type: 1 }] }] } });
    assert.equal(applyReply(state, "TAKE", "a", { ok: false, data: reason }).interrupt, "TAKE refusé");
    assert.deepEqual(state.resources.get("2,2"), expected, reason);
    assert.ok(state.recent.at(-1)!.includes(reason));
  }
});

test("ATTACK statuses separate kills, hits and refusals", () => {
  const state = initialState({ ok: true, data: { agentId: 12, position: { x: 2, y: 2 } } });
  const attack = (killed: number) => {
    state.agents.set(7, { level: 1, health: 100, x: 2, y: 2, seenAt: 0 });
    return applyReply(state, "ATTACK", "7", { ok: true, data: { targetId: 7, killed } }).interrupt;
  };
  assert.equal(attack(6), null);
  assert.match(state.recent.at(-1)!, /touché/);
  assert.equal(state.kills, 0);
  for (const [status, known] of [[1, true], [2, false], [3, true], [4, false], [5, true], [7, false], [42, true]] as const) {
    assert.equal(attack(status), "ATTACK refusé");
    assert.equal(state.agents.has(7), known);
  }
  assert.equal(state.kills, 0);
  assert.equal(attack(0), null);
  assert.equal(state.kills, 1);
  assert.equal(state.agents.has(7), false);
});

test("GIVE uses the server field and only spends a resource when it is given", () => {
  assert.deepEqual(gameCommand({ action: "GIVE", arg: "7:w" }, 12), { type: 13, payload: { agentID: 12, target: 7, type: 3 } });
  const state = initialState({ ok: true, data: { agentId: 12, position: { x: 2, y: 2 } } });
  state.inventory = [0, 0, 0, 2];
  assert.equal(applyReply(state, "GIVE", "7:w", { ok: true, data: { targetId: 7, status: 1, resource: 3 } }).interrupt, "GIVE refusé");
  assert.deepEqual(state.inventory, [0, 0, 0, 2]);
  assert.equal(applyReply(state, "GIVE", "7:w", { ok: true, data: { targetId: 7, status: 0, resource: 3 } }).interrupt, null);
  assert.deepEqual(state.inventory, [0, 0, 0, 1]);
});

test("LOOK refreshes the agent's own health", () => {
  const state = initialState({ ok: true, data: { agentId: 12, position: { x: 2, y: 2 } } });
  applyReply(state, "LOOK", "N", { ok: true, data: { cells: [{ position: [2, 2], agents: [{ id: 12, level: 1, health: 64 }] }] } });
  assert.match(renderState(state, 5, null), /pv=64/);
});

test("instructions state the current rules and only existing actions", () => {
  assert.match(GAME_INSTRUCTIONS, /niveau 1 = 5,3,1,1 ; niveau 2 = 10,4,2,2 ; niveau 3 = 20,5,3,3/);
  assert.match(GAME_INSTRUCTIONS, /niveau 1 = 10,5,3,0 ;/);
  assert.match(GAME_INSTRUCTIONS, /5 s x \(niveau actuel\+1\)/);
  assert.doesNotMatch(GAME_INSTRUCTIONS, /DISCONNECT/);
});

test("config reads the fixed decision time in seconds", () => {
  assert.equal(readConfig([], {}).decisionTimeMs, 0);
  assert.equal(readConfig([], { ZIOOP_DECISION_TIME: "" }).decisionTimeMs, 0);
  assert.equal(readConfig([], { ZIOOP_DECISION_TIME: "8" }).decisionTimeMs, 8000);
  assert.equal(readConfig(["--decision-time", "10"], { ZIOOP_DECISION_TIME: "8" }).decisionTimeMs, 10_000);
  assert.throws(() => readConfig(["--decision-time", "0"], {}), /between/);
});

for (const [thinking, slot, overruns] of [[0, 150, 0], [60, 20, 1]] as const) {
  test(`a ${overruns ? "slow" : "fast"} decision with a fixed time ${overruns ? "is counted as an overrun" : "waits for its slot"}`, async (t) => {
    let moved = 0;
    const connection = await fixture(t, (type, _data, socket) => {
      if (type === Message.DISCONNECT) return;
      if (type === Message.MOVE) moved = performance.now();
      if (type === Message.LOOK) socket.write(encode(0, { cells: [] }));
      else socket.write(encode(0, { agentId: 1, position: { x: 0, y: 0 } }));
    });
    let asked = 0;
    const timed: Brain = { name: "Test", model: "test-model", pricing: null, effort: "high", async decide() {
      asked = performance.now();
      await delay(thinking);
      return { text: plan([["MOVE", "E"]]), usage: null };
    } };
    const runDirectory = await directory(t);
    await runAgent({ connection, brain: timed, journal: new Journal(join(runDirectory, "history.jsonl")), runDirectory,
      maxDecisions: 1, decisionTimeMs: slot, signal: new AbortController().signal, log: () => {} });
    if (!overruns) assert.ok(moved - asked >= slot - 5, `acted after ${moved - asked} ms`);
    const session = JSON.parse(await readFile(join(runDirectory, "session.json"), "utf8"));
    assert.equal(session.decisionOverruns, overruns);
    assert.equal(session.decisionTimeMs, slot);
    assert.equal(session.effort, "high");
    assert.ok(session.metrics.averageLatencyMs < 140);
  });
}

test("KO replies expose the server message as text", async (t) => {
  const replies = [encode(1, { agentId: 1, message: "Target is too far from you" }), encode(1, { reason: "Old reason" }), rawFrame(1, "Invalid payload")];
  const connection = await fixture(t, (type, _data, socket) => {
    if (type !== Message.DISCONNECT) socket.write(replies.shift()!);
  });
  const signal = new AbortController().signal;
  assert.deepEqual(await connection.request(Message.ATTACK, { agentID: 1, targetId: 2 }, 500, signal), { ok: false, data: "Target is too far from you" });
  assert.deepEqual(await connection.request(Message.ATTACK, { agentID: 1, targetId: 2 }, 500, signal), { ok: false, data: "Old reason" });
  assert.deepEqual(await connection.request(Message.ATTACK, { agentID: 1, targetId: 2 }, 500, signal), { ok: false, data: "Invalid payload" });
});

test("concurrent requests are matched by requestId even when replies arrive out of order", async (t) => {
  const connection = await fixture(t, (type, data, socket) => {
    if (type === Message.DISCONNECT) return;
    const wait = type === Message.MOVE ? 40 : 10;
    setTimeout(() => {
      socket.write(encode(5, { type: "Message", agentId: data.agentID, message: "hello" }));
      const frame = type === Message.LOOK
        ? encode(1, { requestId: data.requestId, agentId: data.agentID, message: "Not ready" })
        : encode(0, { requestId: data.requestId, agentId: data.agentID, type });
      socket.write(frame.subarray(0, 3));
      socket.write(frame.subarray(3));
    }, wait);
  });
  const events: unknown[] = [];
  connection.onEvent = (event) => events.push(event);
  const signal = new AbortController().signal;
  const order: string[] = [];
  const move = connection.request(Message.MOVE, { agentID: 1 }, 500, signal).then((reply) => { order.push("move"); return reply; });
  const take = connection.request(Message.TAKE, { agentID: 2 }, 500, signal).then((reply) => { order.push("take"); return reply; });
  const look = connection.request(Message.LOOK, { agentID: 3 }, 500, signal);
  assert.deepEqual(await move, { ok: true, data: { requestId: 1, agentId: 1, type: Message.MOVE } });
  assert.deepEqual(await take, { ok: true, data: { requestId: 2, agentId: 2, type: Message.TAKE } });
  assert.deepEqual(await look, { ok: false, data: "Not ready" });
  assert.deepEqual(order, ["take", "move"]);
  assert.equal(events.length, 3);
});

test("a reply without requestId is refused when several commands are pending", async (t) => {
  const connection = await fixture(t, (type, _data, socket) => {
    if (type === Message.MOVE) socket.write(encode(0, { agentId: 1 }));
  });
  const signal = new AbortController().signal;
  const first = connection.request(Message.MOVE, { agentID: 1 }, 500, signal);
  const second = connection.request(Message.TAKE, { agentID: 2 }, 500, signal);
  await assert.rejects(first, /cannot correlate/);
  await assert.rejects(second, /cannot correlate/);
});

test("timeout closes the connection instead of replaying an uncertain command", async (t) => {
  const connection = await fixture(t, () => {});
  const signal = new AbortController().signal;
  await assert.rejects(connection.request(Message.TAKE, { agentID: 1, type: 0 }, 20, signal), /unknown/);
  await assert.rejects(connection.request(Message.TAKE, { agentID: 1, type: 0 }, 20, signal), /unknown/);
});

test("Ctrl+C cancels a pending command", async (t) => {
  const connection = await fixture(t, () => {});
  const controller = new AbortController();
  const pending = connection.request(Message.RITUAL, { agentID: 1 }, 75_000, controller.signal);
  controller.abort();
  await assert.rejects(pending, /cancelled/);
});

test("auto-take leaves the inventory available until the agent orders a ritual", async (t) => {
  const sent: number[] = [];
  let x = 2;
  let ritual = false;
  const connection = await fixture(t, (type, data, socket) => {
    if (type === Message.DISCONNECT) return;
    assert.equal(ritual, false, "No command should overlap the ritual");
    sent.push(type);
    if (type === Message.HELLO) socket.write(encode(0, { agentId: 12, position: { x, y: 2 } }));
    if (type === Message.MOVE) {
      x += 1;
      socket.write(encode(0, { agentId: 12, position: { x, y: 2 } }));
    }
    if (type === Message.LOOK) socket.write(encode(0, { agentId: 12, cells: [{ position: [x, 2], resources: x === 4 ? [{ type: 0 }] : [] }] }));
    if (type === Message.TAKE) {
      assert.equal(data.type, 0);
      socket.write(encode(0, { agentId: 12, taken: true, inventory: { resources: [{ type: 0, quantity: 10 }, { type: 1, quantity: 5 }, { type: 2, quantity: 2 }, { type: 3, quantity: 1 }] } }));
    }
    if (type === Message.RITUAL) {
      ritual = true;
      socket.write(encode(0, { agentId: 12, status: 0 }));
      setTimeout(() => {
        ritual = false;
        socket.write(encode(5, { type: "Ritual", agentId: 12, level: 2 }));
      }, 40);
    }
  });
  const prompts: string[] = [];
  const runDirectory = await directory(t);
  const journal = new Journal(join(runDirectory, "history.jsonl"));
  const state = await runAgent({ connection, brain: brain([plan([["MOVE", "E"], ["MOVE", "E"], ["MOVE", "E"], ["RITUAL"]])], prompts), journal, runDirectory,
    maxDecisions: 5, signal: new AbortController().signal, log: () => {} });
  assert.equal(state.level, 2);
  assert.deepEqual(sent, [Message.HELLO, Message.LOOK, Message.MOVE, Message.LOOK, Message.MOVE, Message.LOOK, Message.TAKE, Message.MOVE, Message.LOOK, Message.RITUAL]);
  assert.equal(prompts.length, 2);
  assert.match(prompts[1]!, /rituel terminé, niveau 2/);
  assert.match(prompts[1]!, /Remember the fruit/);
  const session = JSON.parse(await readFile(join(runDirectory, "session.json"), "utf8"));
  assert.equal(session.status, "stopped");
  assert.equal(session.metrics.calls, 2);
  assert.equal(session.metrics.actions, 9);
  assert.equal(session.metrics.usage.cacheRead, 200);
  assert.ok((await readJournal(journal.path)).some((entry) => entry.command === "DECISION"));
});

for (const automatic of [false, true]) {
  test(`a rejected ${automatic ? "automatic" : "planned"} TAKE interrupts before INVOCATION`, async (t) => {
    const sent: number[] = [];
    let x = 0;
    const connection = await fixture(t, (type, _data, socket) => {
      if (type === Message.DISCONNECT) return;
      sent.push(type);
      if (type === Message.HELLO || type === Message.MOVE) {
        if (type === Message.MOVE) ++x;
        socket.write(encode(0, { agentId: 1, position: { x, y: 0 } }));
      } else if (type === Message.LOOK) {
        const resources = x === 1 ? [{ type: 0 }] : [];
        socket.write(encode(0, { cells: [{ position: [x, 0], resources }] }));
      } else {
        socket.write(encode(1, { message: "Resource unavailable" }));
      }
    });
    const first: [Step["action"], string] = automatic ? ["MOVE", "E"] : ["TAKE", "a"];
    const prompts: string[] = [];
    const runDirectory = await directory(t);
    await runAgent({ connection, brain: brain([plan([first, ["INVOCATION"]])], prompts),
      journal: new Journal(join(runDirectory, "history.jsonl")), runDirectory, maxDecisions: 2,
      signal: new AbortController().signal, log: () => {} });
    assert.ok(sent.includes(Message.TAKE));
    assert.ok(!sent.includes(Message.INVOCATION));
    assert.match(prompts[1]!, /rappel car: TAKE refusé/);
  });
}

test("a KO interrupts the plan and the agent stops when it dies", async (t) => {
  const sent: number[] = [];
  const connection = await fixture(t, (type, _data, socket) => {
    if (type === Message.DISCONNECT) return;
    sent.push(type);
    if (type === Message.HELLO) socket.write(encode(0, { agentId: 12, position: { x: 0, y: 0 } }));
    if (type === Message.LOOK) socket.write(encode(0, { agentId: 12, cells: [{ position: [0, 0], resources: [] }] }));
    if (type === Message.MOVE) {
      socket.write(encode(5, { type: "Died", agentId: 12 }));
      socket.write(encode(1, { agentId: 12, message: "Unable to move agent" }));
    }
  });
  const prompts: string[] = [];
  const runDirectory = await directory(t);
  const state = await runAgent({ connection, brain: brain([plan([["MOVE", "N"], ["MOVE", "N"]])], prompts), journal: new Journal(join(runDirectory, "history.jsonl")),
    runDirectory, maxDecisions: 5, signal: new AbortController().signal, log: () => {} });
  assert.equal(state.alive, false);
  assert.deepEqual(sent, [Message.HELLO, Message.LOOK, Message.MOVE]);
  assert.equal(prompts.length, 1);
});

test("three invalid model decisions stop the client", async (t) => {
  const sent: number[] = [];
  const connection = await fixture(t, (type, _data, socket) => {
    if (type === Message.DISCONNECT) return;
    sent.push(type);
    if (type === Message.HELLO) socket.write(encode(0, { agentId: 1, position: { x: 0, y: 0 } }));
    if (type === Message.LOOK) socket.write(encode(0, { agentId: 1, cells: [] }));
  });
  const runDirectory = await directory(t);
  await assert.rejects(runAgent({ connection, brain: brain(["not json", "{}", "[]"]), journal: new Journal(join(runDirectory, "history.jsonl")),
    runDirectory, maxDecisions: 10, signal: new AbortController().signal, log: () => {} }), /3 invalid/);
  assert.deepEqual(sent, [Message.HELLO, Message.LOOK]);
  await delay(1);
});

test("an INVOCATION starts a second decision loop that drives the ally in parallel", async (t) => {
  const sent: { type: number; agent: unknown }[] = [];
  const connection = await fixture(t, (type, data, socket) => {
    if (type === Message.DISCONNECT) return;
    sent.push({ type, agent: data.agentID });
    const reply = (body: Record<string, unknown>) => socket.write(encode(0, { requestId: data.requestId, ...body }));
    if (type === Message.HELLO) reply({ agentId: 12, position: { x: 1, y: 1 } });
    if (type === Message.LOOK) reply({ agentId: data.agentID, cells: [] });
    if (type === Message.INVOCATION) reply({ agentId: 12, spawnedAgentId: 13, position: [4, 4] });
    if (type === Message.MOVE) setTimeout(() => reply({ agentId: data.agentID, position: { x: 5, y: 4 } }), 20);
    if (type === Message.INVENTORY) reply({ agentId: data.agentID, resources: [] });
  });
  const prompts: string[] = [];
  const parallel: Brain = {
    name: "Test",
    model: "test-model",
    pricing: null,
    effort: null,
    async decide(prompt) {
      prompts.push(prompt);
      const ally = prompt.startsWith("agent=#13");
      const leaderCalls = prompts.filter((earlier) => earlier.startsWith("agent=#12")).length;
      const text = ally ? plan([["MOVE", "E"]]) : leaderCalls === 1 ? plan([["INVOCATION"]]) : plan([["INVENTORY"]]);
      return { text, usage: null };
    },
  };
  const runDirectory = await directory(t);
  const leader = await runAgent({ connection, brain: parallel, journal: new Journal(join(runDirectory, "history.jsonl")), runDirectory,
    maxDecisions: 4, signal: new AbortController().signal, log: () => {} });
  assert.equal(leader.agentId, 12);
  assert.ok(sent.some((entry) => entry.type === Message.INVOCATION && entry.agent === 12));
  assert.ok(sent.some((entry) => entry.type === Message.MOVE && entry.agent === 13));
  const allyPrompt = prompts.find((prompt) => prompt.startsWith("agent=#13"));
  assert.ok(allyPrompt);
  assert.match(allyPrompt, /tu viens d'être invoqué/);
  assert.match(allyPrompt, /équipe: #12/);
  const session = JSON.parse(await readFile(join(runDirectory, "session.json"), "utf8"));
  assert.equal(session.status, "decision_limit");
  assert.deepEqual(session.team.map((member: { agentId: number }) => member.agentId), [12, 13]);
});
