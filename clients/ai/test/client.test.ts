import assert from "node:assert/strict";
import { test, type TestContext } from "node:test";
import { createServer, type Socket } from "node:net";
import { mkdtemp, readFile, rm } from "node:fs/promises";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { setTimeout as delay } from "node:timers/promises";
import { ErrorCode, FrameDecoder, GameConnection, Message, encode, type GameReply } from "../src/protocol.js";
import { anywhere, GAME_INSTRUCTIONS, gameCommand, parseDecision, rebase, type Step } from "../src/commands.js";
import { Journal, readJournal } from "../src/history.js";
import { ritualTimeout, runAgent } from "../src/agent.js";
import { allyState, applyEvent, applyReply, initialState, missing, objectiveMove, renderState, ritualReady, wantedHere } from "../src/game.js";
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

/** Without `thinking`, the server predates THINKING: it refuses it with a bare text, like any unknown message. */
async function fixture(t: TestContext, handler: (type: number, data: Record<string, unknown>, socket: Socket) => void, { thinking = false } = {}) {
  const sockets = new Set<Socket>();
  const server = createServer((socket) => {
    sockets.add(socket);
    socket.on("close", () => sockets.delete(socket));
    socket.on("error", () => {});
    const decoder = new FrameDecoder();
    socket.on("data", (chunk: Buffer) => {
      for (const frame of decoder.push(chunk)) {
        if (frame.type === Message.THINKING && !thinking) socket.write(encode(1, "Unknown or unsupported message type"));
        else handler(frame.type, JSON.parse(frame.payload) as Record<string, unknown>, socket);
      }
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
  assert.equal(state.maxX, null, "a refusal without an error code says nothing about the board");
  applyReply(state, "MOVE", "W", { ok: true, data: { agentId: 12, position: { x: 1, y: 3 } } });
  assert.equal(state.x, 1);
  assert.equal(state.visited.has("1,3"), true);
  applyReply(state, "TAKE", "a", { ok: true, data: { agentId: 12, taken: true, inventory: { resources: [{ type: 0, quantity: 8 }, { type: 1, quantity: 4 }, { type: 2, quantity: 2 }, { type: 3, quantity: 1 }] } } });
  assert.deepEqual(state.inventory, [8, 4, 2, 1]);
  assert.equal(ritualReady(state), true);
  applyReply(state, "RITUAL", "", { ok: true, data: { agentId: 12, status: 0 } });
  assert.deepEqual(state.inventory, [0, 0, 0, 0]);
  assert.equal(state.ritualLevel, 2);
  assert.equal(applyEvent(state, { type: "Ritual", agentId: 12, level: 2 }).ritualDone, true);
  assert.equal(state.level, 2);
  assert.deepEqual(missing(state), [14, 6, 4, 2]);
  assert.equal(ritualTimeout(2), 30_000);
  state.inventory = [3, 0, 1, 0];
  applyEvent(state, { type: "RottenResources", agentId: 12, resources: [2, 0] });
  assert.deepEqual(state.inventory, [2, 0, 0, 0]);
  assert.equal(applyEvent(state, { type: "Died", agentId: 99 }).died, false);
  assert.equal(applyEvent(state, { type: "Message", agentId: 12, speakerId: 4, message: "salut", direction: 0 }).interrupt, "message reçu");
  assert.equal(applyEvent(state, { type: "Died", agentId: 12 }).died, true);
  assert.equal(state.alive, false);
});

const EDGE: GameReply = { ok: false, data: "Cell out of matrix", errorCode: ErrorCode.CELL_OUT_OF_MATRIX };
const FULL: GameReply = { ok: false, data: "Cell full", errorCode: ErrorCode.CELL_FULL };

function at(x: number, y: number) {
  return initialState({ ok: true, data: { agentId: 12, position: { x, y } } });
}

function moved(x: number, y: number): GameReply {
  return { ok: true, data: { agentId: 12, position: { x, y } } };
}

test("the client uses the error codes of core::ErrorCode", () => {
  assert.deepEqual(ErrorCode, { CELL_FULL: 21, CELL_OUT_OF_MATRIX: 25 });
});

for (const [side, axis, other] of [["E", "maxX", "maxY"], ["S", "maxY", "maxX"]] as const) {
  test(`the ${side === "E" ? "east" : "south"} edge is known from the first refusal`, () => {
    const state = at(2, 2);
    assert.equal(applyReply(state, "MOVE", side, EDGE).interrupt, "MOVE refusé");
    assert.equal(state[axis], 2);
    assert.equal(state[other], null);
    assert.equal(state.recent.at(-1), `MOVE ${side} KO: Cell out of matrix (bord de carte)`);
    assert.match(renderState(state, 5, null), side === "E" ? /x max 2, y max \?/ : /x max \?, y max 2/);
    const ally = allyState(state, 13, 1, 1);
    assert.deepEqual([ally.maxX, ally.maxY], [state.maxX, state.maxY], "an invoked ally knows the same edges");
  });
}

test("the north and west edges are named, and leave the size of the board unknown", () => {
  const state = at(0, 0);
  for (const side of ["N", "W"]) {
    applyReply(state, "MOVE", side, EDGE);
    assert.match(state.recent.at(-1)!, /\(bord de carte\)$/);
  }
  assert.deepEqual([state.x, state.y, state.maxX, state.maxY], [0, 0, null, null]);
});

test("a full cell never changes the size of the board", () => {
  const state = at(2, 2);
  for (const y of [2, 3]) {
    applyReply(state, "MOVE", "S", moved(2, y));
    for (const side of ["E", "S", "N", "W", "E"]) {
      assert.equal(applyReply(state, "MOVE", side, FULL).interrupt, "MOVE refusé");
      assert.equal(state.recent.at(-1), `MOVE ${side} KO: Cell full (case pleine)`);
    }
  }
  assert.deepEqual([state.maxX, state.maxY], [null, null]);
  applyReply(state, "MOVE", "E", EDGE);
  applyReply(state, "MOVE", "E", FULL);
  assert.equal(state.maxX, 2, "a known edge stays known");
});

test("a ritual in progress, an unknown agent and other errors never change the size of the board", () => {
  const errors: [number, string][] = [[5, "Failed to move agent."], [4, "Cell not found"], [26, "Cell target same from current cell"], [7, "Ritual in progress."], [17, "Agent [12] not found."], [18, "Cooldown progress."], [2, "Invalid payload"]];
  for (const [errorCode, data] of errors) {
    const state = at(2, 2);
    for (const y of [2, 3]) {
      applyReply(state, "MOVE", "S", moved(2, y));
      for (const side of ["E", "S"]) assert.equal(applyReply(state, "MOVE", side, { ok: false, data, errorCode }).interrupt, "MOVE refusé");
    }
    assert.deepEqual([state.maxX, state.maxY], [null, null], data);
    assert.equal(state.recent.at(-1), `MOVE S KO: ${data}`, "the AI reads the reason of the server");
  }
});

test("a refused MOVE costs no other command, and the AI is told what it means", async (t) => {
  for (const full of [false, true]) {
    const sent: number[] = [];
    const connection = await fixture(t, (type, data, socket) => {
      if (type === Message.DISCONNECT) return;
      sent.push(type);
      const reply = { requestId: data.requestId, agentId: 12 };
      if (type === Message.MOVE) socket.write(encode(1, { ...reply, errorCode: full ? ErrorCode.CELL_FULL : ErrorCode.CELL_OUT_OF_MATRIX, message: full ? "Cell full" : "Cell out of matrix" }));
      else if (type === Message.LOOK) socket.write(encode(0, { ...reply, cells: [{ position: [2, 2] }] }));
      else socket.write(encode(0, { ...reply, status: 0, position: { x: 2, y: 2 } }));
      if (type === Message.RITUAL) socket.write(encode(5, { type: "Ritual", agentId: 12, level: 2 }));
    });
    const prompts: string[] = [];
    const runDirectory = await directory(t);
    await runAgent({ connection, brain: brain([plan([["RITUAL"]]), plan([["MOVE", "E"], ["INVOCATION"]])], prompts),
      journal: new Journal(join(runDirectory, "history.jsonl")), runDirectory, maxDecisions: 3, signal: new AbortController().signal, log: () => {} });
    assert.deepEqual(sent, [Message.HELLO, Message.LOOK, Message.RITUAL, Message.MOVE], "no LOOK after the refusal, and the rest of the plan is dropped");
    assert.match(prompts[2]!, /rappel car: MOVE refusé/);
    assert.match(prompts[2]!, full ? /x max \?, y max \?/ : /x max 2, y max \?/);
    assert.match(prompts[2]!, full ? /MOVE E KO: Cell full \(case pleine\)/ : /MOVE E KO: Cell out of matrix \(bord de carte\)/);
    connection.close();
  }
});

test("DISCONNECT carries the reason required by the server", async (t) => {
  const received: Record<string, unknown>[] = [];
  let arrived = () => {};
  const arrival = new Promise<void>((resolve) => { arrived = resolve; });
  const connection = await fixture(t, (type, data) => {
    if (type !== Message.DISCONNECT) return;
    received.push(data);
    arrived();
  });
  connection.close();
  connection.close();
  await arrival;
  assert.deepEqual(received, [{ reason: "Client stopped" }]);
});

test("an invoked ally gets its own state and shows up in the team line", () => {
  const leader = initialState({ ok: true, data: { agentId: 12, position: { x: 2, y: 2 } } });
  leader.inventory = [16, 8, 4, 0];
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
  assert.match(GAME_INSTRUCTIONS, /niveau 1 = 8,4,2,1 ; niveau 2 = 14,6,4,2 ; niveau 3 = 22,9,6,3/);
  assert.match(GAME_INSTRUCTIONS, /niveau 1 = 16,8,4,0 ;/);
  assert.match(GAME_INSTRUCTIONS, /RECRUIT = /);
  assert.match(GAME_INSTRUCTIONS, /quel que soit son niveau/);
  assert.match(GAME_INSTRUCTIONS, /5 s x \(niveau actuel\+1\)/);
  assert.doesNotMatch(GAME_INSTRUCTIONS, /DISCONNECT/);
  assert.match(GAME_INSTRUCTIONS, /La victoire est détectée par le client, qui arrête la partie seul/);
  assert.match(GAME_INSTRUCTIONS, /Un seul rappel par attaquant tant que tu n'as pas changé de case/);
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

test("a series of hits calls the AI back once per attacker and keeps one history line", () => {
  const state = initialState({ ok: true, data: { agentId: 12, position: { x: 2, y: 2 } } });
  const hit = (attackerId: number, health: unknown, agentId = 12) => applyEvent(state, { type: "Damage", agentId, attackerId, health }).interrupt;
  assert.equal(hit(7, 98), "attaqué par #7");
  assert.equal(hit(7, 96), null);
  assert.equal(hit(7, 94), null);
  assert.equal(state.health, 94);
  assert.deepEqual(state.recent, ["attaqué par #7 (pv 94)"]);
  assert.equal(hit(8, 92), "attaqué par #8");
  assert.equal(hit(7, 90), null);
  assert.equal(hit(7, "beaucoup"), null);
  assert.equal(hit(7, -1), null);
  assert.equal(hit(9, 10, 99), null);
  assert.equal(state.health, 90);
  assert.match(renderState(state, 5, null), /pv=90/);
  const victory = applyEvent(state, { type: "Victory", agentId: 12 });
  assert.equal(victory.won, true);
  assert.equal(state.alive, true);
  assert.equal(state.recent.at(-1), "VICTOIRE");
});

test("repeated hits interrupt one plan only, until the agent leaves the cell", async (t) => {
  let health = 100;
  let x = 0;
  const sent: number[] = [];
  const connection = await fixture(t, (type, _data, socket) => {
    if (type === Message.DISCONNECT) return;
    sent.push(type);
    if (type === Message.HELLO) socket.write(encode(0, { agentId: 12, position: { x, y: 0 } }));
    if (type === Message.LOOK) socket.write(encode(0, { agentId: 12, cells: [] }));
    if (type === Message.INVENTORY) {
      health -= 2;
      socket.write(encode(5, { type: "Damage", agentId: 12, attackerId: 7, health }));
      socket.write(encode(0, { agentId: 12, resources: [] }));
    }
    if (type === Message.MOVE) socket.write(encode(0, { agentId: 12, position: { x: ++x, y: 0 } }));
  });
  const prompts: string[] = [];
  const runDirectory = await directory(t);
  const three: [Step["action"]][] = [["INVENTORY"], ["INVENTORY"], ["INVENTORY"]];
  await runAgent({ connection, brain: brain([plan(three), plan(three), plan([["MOVE", "E"]]), plan(three)], prompts),
    journal: new Journal(join(runDirectory, "history.jsonl")), runDirectory, maxDecisions: 5, signal: new AbortController().signal, log: () => {} });
  const count = (from: number, to: number) => sent.slice(from, to).filter((type) => type === Message.INVENTORY).length;
  const move = sent.indexOf(Message.MOVE);
  assert.equal(count(0, move), 4, "1 step for the interrupted plan, then the 3 steps of the next one");
  assert.equal(count(move, sent.length), 1, "after a move, the same attacker interrupts again");
  assert.match(prompts[1]!, /rappel car: attaqué par #7/);
  assert.match(prompts[2]!, /rappel car: plan terminé/);
  assert.match(prompts[2]!, /pv=92/);
});

test("a queued hit does not overwrite the health restored by HEAL", async (t) => {
  let socketOfGame: Socket | undefined;
  const connection = await fixture(t, (type, _data, socket) => {
    if (type === Message.DISCONNECT) return;
    socketOfGame = socket;
    if (type === Message.HELLO) socket.write(encode(0, { agentId: 12, position: { x: 0, y: 0 } }));
    if (type === Message.LOOK) socket.write(encode(0, { agentId: 12, cells: [] }));
    if (type === Message.HEAL) socket.write(encode(0, { agentId: 12, success: true }));
  });
  let calls = 0;
  const healer: Brain = { name: "Test", model: "test-model", pricing: null, effort: null, async decide() {
    if (++calls > 1) return { text: plan([["STOP"]]), usage: null };
    socketOfGame!.write(encode(5, { type: "Damage", agentId: 12, attackerId: 7, health: 40 }));
    await delay(20);
    return { text: plan([["HEAL"]]), usage: null };
  } };
  const runDirectory = await directory(t);
  const state = await runAgent({ connection, brain: healer, journal: new Journal(join(runDirectory, "history.jsonl")), runDirectory,
    maxDecisions: 5, signal: new AbortController().signal, log: () => {} });
  assert.equal(state.health, 90);
});

for (const moment of ["during a command", "while the AI is thinking"] as const) {
  test(`Victory received ${moment} ends the game without another command`, async (t) => {
    let socketOfGame: Socket | undefined;
    const sent: number[] = [];
    const victory = () => socketOfGame!.write(encode(5, { type: "Victory", agentId: 12 }));
    const connection = await fixture(t, (type, _data, socket) => {
      if (type === Message.DISCONNECT) return;
      socketOfGame = socket;
      sent.push(type);
      if (type === Message.HELLO) socket.write(encode(0, { agentId: 12, position: { x: 0, y: 0 } }));
      if (type === Message.LOOK) socket.write(encode(0, { agentId: 12, cells: [] }));
      if (type === Message.MOVE) {
        victory();
        socket.write(encode(0, { agentId: 12, position: { x: 1, y: 0 } }));
      }
    });
    let calls = 0;
    const winner: Brain = { name: "Test", model: "test-model", pricing: null, effort: null, async decide() {
      ++calls;
      if (moment === "while the AI is thinking") {
        victory();
        await delay(20);
      }
      return { text: plan([["MOVE", "E"], ["MOVE", "E"], ["STOP"]]), usage: null };
    } };
    const runDirectory = await directory(t);
    await runAgent({ connection, brain: winner, journal: new Journal(join(runDirectory, "history.jsonl")), runDirectory,
      maxDecisions: 5, signal: new AbortController().signal, log: () => {} });
    assert.equal(calls, 1);
    assert.deepEqual(sent, moment === "during a command" ? [Message.HELLO, Message.LOOK, Message.MOVE] : [Message.HELLO, Message.LOOK]);
    const session = JSON.parse(await readFile(join(runDirectory, "session.json"), "utf8"));
    assert.equal(session.status, "victory");
  });
}

test("one Victory stops every agent of the team", async (t) => {
  const sent: { type: number; agent: unknown }[] = [];
  const connection = await fixture(t, (type, data, socket) => {
    if (type === Message.DISCONNECT) return;
    sent.push({ type, agent: data.agentID });
    const reply = (body: Record<string, unknown>) => socket.write(encode(0, { requestId: data.requestId, ...body }));
    if (type === Message.HELLO) reply({ agentId: 12, position: { x: 1, y: 1 } });
    if (type === Message.LOOK) reply({ agentId: data.agentID, cells: [] });
    if (type === Message.INVOCATION) reply({ agentId: 12, spawnedAgentId: 13, position: [4, 4] });
    if (type === Message.INVENTORY) {
      // Only the leader receives the event here: the ally has to stop as well.
      socket.write(encode(5, { type: "Victory", agentId: 12 }));
      reply({ agentId: data.agentID, resources: [] });
    }
  });
  const team: Brain = { name: "Test", model: "test-model", pricing: null, effort: null, async decide(prompt) {
    if (prompt.startsWith("agent=#13")) {
      await delay(50);
      return { text: plan([["MOVE", "E"]]), usage: null };
    }
    return { text: prompt.includes("équipe: #13") ? plan([["INVENTORY"]]) : plan([["INVOCATION"]]), usage: null };
  } };
  const runDirectory = await directory(t);
  await runAgent({ connection, brain: team, journal: new Journal(join(runDirectory, "history.jsonl")), runDirectory,
    maxDecisions: 10, signal: new AbortController().signal, log: () => {} });
  assert.ok(!sent.some((entry) => entry.type === Message.MOVE));
  const session = JSON.parse(await readFile(join(runDirectory, "session.json"), "utf8"));
  assert.equal(session.status, "victory");
});

function goal(objective: string, steps: [Step["action"], string?][] = []): string {
  return JSON.stringify({ ...JSON.parse(plan(steps)), objective });
}

test("a decision without a known objective stands still, and only a known objective allows an empty plan", () => {
  assert.equal(parseDecision(plan([["MOVE", "N"]])).objective, "NONE");
  assert.equal(parseDecision(goal("DANCE", [["MOVE", "N"]])).objective, "NONE");
  assert.deepEqual(parseDecision(goal("HARVEST")).plan, []);
  assert.deepEqual(parseDecision(goal("NONE")), { objective: "NONE", plan: [], memory: "Remember the fruit", why: parseDecision(goal("NONE")).why }, "NONE and no action: wait");
  assert.throws(() => parseDecision(goal("DANCE")), /at least one/);
});

test("a plan written for another cell goes straight to its target", () => {
  const steps = (...list: string[]): Step[] => list.map((text) => ({ action: text.split(" ")[0] as Step["action"], arg: text.split(" ")[1] ?? "" }));
  const from = { x: 2, y: 2 };
  assert.deepEqual(rebase(steps("MOVE E", "MOVE E", "TAKE a"), from, from), steps("MOVE E", "MOVE E", "TAKE a"));
  assert.deepEqual(rebase(steps("MOVE E", "MOVE E", "TAKE a"), from, { x: 5, y: 1 }), steps("MOVE W", "MOVE S", "TAKE a"));
  assert.deepEqual(rebase(steps("MOVE E", "LOOK N", "MOVE N"), from, { x: 3, y: 2 }), steps("LOOK N", "MOVE N"));
  assert.deepEqual(rebase(steps("TAKE a"), from, { x: 2, y: 3 }), steps("MOVE N", "TAKE a"));
  assert.deepEqual(rebase(steps("HEAL", "RITUAL"), from, { x: 9, y: 9 }), steps("HEAL", "RITUAL"));
  assert.deepEqual(rebase(steps("ATTACK 7"), from, { x: 2, y: 3 }), steps("ATTACK 7"), "no way back for a target that has left");
  assert.deepEqual(anywhere(steps("MOVE E", "ATTACK 7", "INVOCATION", "TAKE a", "HEAL")), steps("INVOCATION", "HEAL"));
});

test("objectives choose the next move from what the agent knows", () => {
  const state = initialState({ ok: true, data: { agentId: 1, position: { x: 2, y: 2 } } });
  const none = new Set<string>();
  assert.equal(objectiveMove(state, "NONE", none, null), null);
  assert.equal(objectiveMove(state, "EXPLORE", none, "S"), "S");
  state.resources.set("2,0", [0]);
  state.resources.set("3,2", [2]);
  state.inventory = [0, 0, 2, 0];
  assert.equal(objectiveMove(state, "HARVEST", none, null), "N", "the closer meat is not needed any more");
  assert.notEqual(objectiveMove(state, "HARVEST", new Set(["2,1"]), null), "N", "a cell that refused the agent is left aside");
  state.inventory = [8, 4, 2, 1];
  assert.equal(objectiveMove(state, "HARVEST", none, null), null, "the ritual is possible");
  state.maxX = 2;
  state.maxY = 2;
  for (let x = 0; x <= 2; ++x) for (let y = 0; y <= 2; ++y) state.visited.add(`${x},${y}`);
  state.visited.delete("1,2");
  state.visited.delete("2,2");
  state.visited.add("1,2").add("2,2");
  assert.equal(objectiveMove(state, "EXPLORE", none, null), "N", "0,0 was left for the longest time");
});

test("RECRUIT collects for a reinforcement, even at the top level, until the team is full", () => {
  const state = initialState({ ok: true, data: { agentId: 1, position: { x: 2, y: 2 } } });
  const none = new Set<string>();
  state.level = 4;
  state.resources.set("2,0", [0]);
  state.resources.set("2,2", [0, 3]);
  assert.equal(objectiveMove(state, "RECRUIT", none, null), "N");
  assert.deepEqual(wantedHere(state), [], "nothing to collect at the top level without RECRUIT");
  state.objective = "RECRUIT";
  assert.deepEqual(wantedHere(state), [0], "an invocation needs no water");
  assert.match(renderState(state, 3, null), /manque=niveau max renfort=a16 c8 m4 w0 /);
  state.inventory = [16, 8, 4, 0];
  assert.equal(objectiveMove(state, "RECRUIT", none, null), null);
  assert.match(renderState(state, 3, null), /renfort=possible /);
  for (const id of [2, 3, 4]) {
    applyReply(state, "INVOCATION", "", { ok: true, data: { agentId: 1, spawnedAgentId: id, position: [0, id] } });
  }
  assert.equal(objectiveMove(state, "RECRUIT", none, null), null);
  assert.match(renderState(state, 3, null), /renfort=équipe complète /);
  const ally = allyState(state, 2, 0, 2);
  applyEvent(ally, { type: "Died", agentId: 2 });
  assert.match(renderState(state, 3, null), /renfort=a16 c8 m4 w0 /, "a dead ally leaves a place");
});

test("FIGHT joins allies on a stronger foe only when their levels add up to its level", () => {
  const leader = initialState({ ok: true, data: { agentId: 1, position: { x: 2, y: 2 } } });
  const none = new Set<string>();
  const foe = { level: 2, health: 125, x: 3, y: 2, seenAt: 0 };
  leader.agents.set(7, foe);
  assert.notEqual(objectiveMove(leader, "FIGHT", none, "E"), "E", "alone");
  const ally = allyState(leader, 2, 3, 2);
  assert.equal(objectiveMove(leader, "FIGHT", none, null), "E");
  foe.level = 3;
  assert.notEqual(objectiveMove(leader, "FIGHT", none, "E"), "E", "two agents of level 1 are not enough");
  foe.level = 2;
  applyReply(ally, "RITUAL", "", { ok: true, data: { agentId: 2, status: 0 } });
  assert.notEqual(objectiveMove(leader, "FIGHT", none, "E"), "E", "an ally in its ritual cannot hit");
});

test("the client does not invoke beyond four living agents", async (t) => {
  let invocations = 0;
  const connection = await fixture(t, (type, data, socket) => {
    if (type === Message.DISCONNECT) return;
    const reply = (body: Record<string, unknown>) => socket.write(encode(0, { requestId: data.requestId, ...body }));
    if (type === Message.HELLO) reply({ agentId: 12, position: { x: 1, y: 1 } });
    if (type === Message.LOOK) reply({ agentId: data.agentID, cells: [] });
    if (type === Message.INVOCATION) reply({ agentId: 12, spawnedAgentId: 13 + invocations++, position: [4, invocations] });
    if (type === Message.INVENTORY) reply({ agentId: data.agentID, resources: [] });
  });
  const prompts: string[] = [];
  const recruiter: Brain = {
    name: "Test",
    model: "test-model",
    pricing: null,
    effort: null,
    async decide(prompt) {
      prompts.push(prompt);
      return { text: prompt.startsWith("agent=#12") ? plan([["INVOCATION"]]) : plan([["INVENTORY"]]), usage: null };
    },
  };
  const runDirectory = await directory(t);
  await runAgent({ connection, brain: recruiter, journal: new Journal(join(runDirectory, "history.jsonl")), runDirectory,
    maxDecisions: 30, signal: new AbortController().signal, log: () => {} });
  assert.equal(invocations, 3);
  assert.ok(prompts.some((prompt) => prompt.includes("rappel car: équipe complète")));
});

/** A 6 x 6 board that refuses two commands at the same time. */
async function board(t: TestContext, onMove: (count: number, socket: Socket) => object[] = () => []) {
  const sent: { type: number; x: number; y: number }[] = [];
  let x = 0;
  let y = 0;
  let busy = false;
  let moves = 0;
  let agents: object[] = [];
  const connection = await fixture(t, (type, data, socket) => {
    if (type === Message.DISCONNECT) return;
    assert.equal(busy, false, "one command at a time");
    busy = true;
    setTimeout(() => {
      busy = false;
      let reply = encode(0, { requestId: data.requestId, agentId: 1, position: { x, y }, resources: [], cells: [{ position: [x, y], resources: [], agents }] });
      if (type === Message.MOVE) {
        const [dx, dy] = ({ 0: [0, -1], 90: [0, 1], 180: [1, 0], 270: [-1, 0] } as Record<number, [number, number]>)[Number(data.direction)]!;
        if (x + dx < 0 || x + dx > 5 || y + dy < 0 || y + dy > 5) reply = encode(1, { requestId: data.requestId, agentId: 1, errorCode: ErrorCode.CELL_OUT_OF_MATRIX, message: "Cell out of matrix" });
        else {
          x += dx;
          y += dy;
          agents = onMove(++moves, socket);
          reply = encode(0, { requestId: data.requestId, agentId: 1, position: { x, y } });
        }
      }
      sent.push({ type, x, y });
      if (!socket.destroyed) socket.write(reply);
    }, 4);
  });
  return { connection, sent };
}

function slowBrain(replies: string[], prompts: string[], thinking = 90): Brain {
  const quick = brain(replies, prompts);
  return { ...quick, async decide(prompt, signal) {
    const reply = await quick.decide(prompt, signal);
    await delay(thinking, undefined, { signal });
    return reply;
  } };
}

test("the agent follows its objective while the AI thinks, then goes to the cell of the plan", async (t) => {
  const { connection, sent } = await board(t);
  const prompts: string[] = [];
  const runDirectory = await directory(t);
  const state = await runAgent({ connection, brain: slowBrain([goal("EXPLORE", [["INVENTORY"]]), goal("NONE", [["MOVE", "E"], ["LOOK", "N"]]), plan([["INVENTORY"]])], prompts),
    journal: new Journal(join(runDirectory, "history.jsonl")), runDirectory, maxDecisions: 3, signal: new AbortController().signal, log: () => {} });
  const orders = sent.map(({ type }, index) => (type === Message.INVENTORY ? index : -1)).filter((index) => index >= 0);
  assert.deepEqual(sent.slice(0, orders[0]).map(({ type }) => type), [Message.HELLO, Message.LOOK], "no objective yet: it waits");
  assert.ok(sent.slice(orders[0]).filter(({ type }) => type === Message.MOVE).length >= 3, "it moves during the second call");
  assert.match(prompts[1]!, /objectif en cours: EXPLORE/);
  assert.match(prompts[1]!, /pos=0,0/);
  assert.deepEqual([state.x, state.y], [1, 0], "MOVE E was written for 0,0");
  assert.equal(sent.at(-1)!.type, Message.INVENTORY, "NONE: nothing moves during the third call");
});

test("an enemy met while the AI thinks cancels the outdated plan", async (t) => {
  const { connection, sent } = await board(t, (count) => (count === 2 ? [{ id: 7, level: 1, health: 100 }] : []));
  const prompts: string[] = [];
  const runDirectory = await directory(t);
  const journal = new Journal(join(runDirectory, "history.jsonl"));
  await runAgent({ connection, brain: slowBrain([goal("EXPLORE", [["INVENTORY"]]), goal("EXPLORE", [["BROADCAST", "outdated"]])], prompts),
    journal, runDirectory, maxDecisions: 3, signal: new AbortController().signal, log: () => {} });
  assert.equal(sent.filter(({ type }) => type === Message.MOVE).length, 2, "it stops next to the enemy");
  assert.ok(!sent.some(({ type }) => type === Message.BROADCAST));
  assert.match(prompts[2]!, /rappel car: agents sur ta case: #7/);
  assert.ok((await readJournal(journal.path)).some(({ response }) => (response.data as { dropped?: string }).dropped === "agents sur ta case: #7"));
});

test("a message heard while the AI thinks lets the first step through, then calls it back", async (t) => {
  const { connection, sent } = await board(t, (count, socket) => {
    if (count === 1) socket.write(encode(5, { type: "Message", agentId: 1, speakerId: 7, message: "hello" }));
    return [];
  });
  const prompts: string[] = [];
  const runDirectory = await directory(t);
  await runAgent({ connection, brain: slowBrain([goal("EXPLORE", [["INVENTORY"]]), goal("NONE", [["INVENTORY"], ["INVENTORY"]])], prompts),
    journal: new Journal(join(runDirectory, "history.jsonl")), runDirectory, maxDecisions: 3, signal: new AbortController().signal, log: () => {} });
  assert.equal(sent.filter(({ type }) => type === Message.INVENTORY).length, 2);
  assert.match(prompts[2]!, /rappel car: message reçu/);
});

test("an empty plan follows the objective for 8 moves, then calls the AI back", async (t) => {
  const { connection, sent } = await board(t);
  const prompts: string[] = [];
  const runDirectory = await directory(t);
  await runAgent({ connection, brain: brain([goal("EXPLORE")], prompts), journal: new Journal(join(runDirectory, "history.jsonl")),
    runDirectory, maxDecisions: 2, signal: new AbortController().signal, log: () => {} });
  assert.ok(sent.filter(({ type }) => type === Message.MOVE).length >= 8);
  assert.match(prompts[1]!, /rappel car: objectif EXPLORE poursuivi/);
});

for (const cause of ["AI", "connection"] as const) {
  test(`a failure of the ${cause} while the agent follows its objective stops the game at once`, async (t) => {
    const { connection } = await board(t, (count, socket) => {
      if (cause === "connection" && count === 2) socket.destroy();
      return [];
    });
    let calls = 0;
    const failing: Brain = { ...brain([]), async decide(_prompt, signal) {
      if (++calls === 1) return { text: goal("EXPLORE", [["INVENTORY"]]), usage: null };
      await delay(cause === "AI" ? 40 : 20_000, undefined, { signal });
      throw new Error("AI down");
    } };
    const runDirectory = await directory(t);
    const start = performance.now();
    await assert.rejects(runAgent({ connection, brain: failing, journal: new Journal(join(runDirectory, "history.jsonl")), runDirectory,
      maxDecisions: 5, signal: new AbortController().signal, log: () => {} }), cause === "AI" ? /AI down/ : /connection|closed|unknown/i);
    assert.ok(performance.now() - start < 5000);
  });
}

test("EXPLORE and HARVEST go around a foe seen recently", () => {
  const state = initialState({ ok: true, data: { agentId: 1, position: { x: 0, y: 0 } } });
  const none = new Set<string>();
  state.resources.set("1,0", [0]);
  assert.equal(objectiveMove(state, "HARVEST", none, null), "E");
  assert.equal(objectiveMove(state, "EXPLORE", none, "E"), "E");
  state.agents.set(7, { level: 1, health: 100, x: 1, y: 0, seenAt: 0 });
  assert.equal(objectiveMove(state, "HARVEST", none, null), "S", "the fruit is not worth a fight");
  assert.equal(objectiveMove(state, "EXPLORE", none, "E"), "S");
  assert.equal(objectiveMove(state, "FIGHT", none, null), "E", "FIGHT still joins it");
  state.agents.set(8, { level: 1, health: 100, x: 0, y: 1, seenAt: 0 });
  assert.equal(objectiveMove(state, "HARVEST", none, null), null, "both ways out are taken");
  state.allies.add(7);
  assert.equal(objectiveMove(state, "HARVEST", none, null), "E", "an ally is no foe");
  state.allies.delete(7);
  state.actions = 100;
  assert.equal(objectiveMove(state, "HARVEST", none, null), "E", "seen too long ago");
});

test("FIGHT and FLEE choose their moves from the foes seen recently", () => {
  const state = initialState({ ok: true, data: { agentId: 1, position: { x: 2, y: 2 } } });
  const none = new Set<string>();
  const foe = (x: number, y: number, level = 1) => ({ level, health: 100, x, y, seenAt: 0 });
  assert.equal(objectiveMove(state, "FLEE", none, null), null, "nobody to flee");
  state.agents.set(7, foe(2, 0));
  assert.equal(objectiveMove(state, "FIGHT", none, null), "N");
  assert.equal(objectiveMove(state, "FLEE", none, "S"), "S");
  assert.notEqual(objectiveMove(state, "FLEE", none, "N"), "N");
  assert.notEqual(objectiveMove(state, "FIGHT", none, "E", new Set([7])), "N", "a foe out of reach is left alone");
  state.agents.set(7, foe(3, 2, 2));
  assert.notEqual(objectiveMove(state, "FIGHT", none, "E"), "E", "a stronger foe is avoided");
  state.agents.set(7, foe(2, 2, 2));
  assert.equal(objectiveMove(state, "FIGHT", none, "W"), "W", "and left when it comes");
  state.agents.set(7, foe(4, 4));
  assert.equal(objectiveMove(state, "FLEE", none, null), null, "far enough");
  state.x = 0;
  state.y = 1;
  state.agents.set(7, foe(1, 1));
  assert.equal(objectiveMove(state, "FLEE", none, null), "S", "the corner has fewer ways out");
  state.actions = 100;
  assert.equal(objectiveMove(state, "FLEE", none, null), null, "seen too long ago");
  state.agents.set(7, { ...foe(0, 1), seenAt: 100 });
  state.allies.add(7);
  assert.equal(objectiveMove(state, "FLEE", none, null), null, "an ally is no foe");
});

const STEPS: Record<number, [number, number]> = { 0: [0, -1], 90: [0, 1], 180: [1, 0], 270: [-1, 0] };
type Foe = { x: number; y: number; level: number; health: number; ritual?: boolean };

/** A 6 x 6 board with one foe, #7. It refuses two commands at the same time. */
async function arena(t: TestContext, foe: Foe, self: { x: number; y: number; level?: number; health?: number; water?: number },
  onCommand: (type: number, count: number, socket: Socket) => void = () => {}) {
  const me = { level: 1, health: 100, water: 0, ...self };
  const sent: { type: number; x: number; y: number; data: Record<string, unknown> }[] = [];
  let busy = false;
  const connection = await fixture(t, (type, data, socket) => {
    if (type === Message.DISCONNECT) return;
    assert.equal(busy, false, "one command at a time");
    busy = true;
    setTimeout(() => {
      busy = false;
      const here = foe.health > 0 && foe.x === me.x && foe.y === me.y;
      const ok = (payload: object) => encode(0, { requestId: data.requestId, agentId: 1, ...payload });
      const ko = (message: string) => encode(1, { requestId: data.requestId, message });
      let reply = ok({ position: { x: me.x, y: me.y } });
      if (type === Message.LOOK) {
        const [dx, dy] = STEPS[Number(data.direction)]!;
        const cone = me.level > 1 ? [[0, 0], [dx, dy], [dx - dy, dy + dx], [dx + dy, dy - dx]] : [[0, 0]];
        reply = ok({ cells: cone.map(([x, y]) => [me.x + x!, me.y + y!]).filter(([x, y]) => x! >= 0 && y! >= 0 && x! <= 5 && y! <= 5).map(([x, y]) => ({ position: [x, y], resources: [], agents: [
          ...(x === me.x && y === me.y ? [{ id: 1, level: me.level, health: me.health }] : []),
          ...(foe.health > 0 && x === foe.x && y === foe.y ? [{ id: 7, level: foe.level, health: foe.health }] : [])] })) });
      }
      if (type === Message.INVENTORY) reply = ok({ resources: [{ type: 3, quantity: me.water }] });
      if (type === Message.ATTACK) {
        const status = foe.health <= 0 ? 2 : foe.ritual ? 1 : !here ? 4 : foe.level > me.level ? 5 : (foe.health -= 2 * me.level) > 0 ? 6 : 0;
        reply = ok({ targetId: 7, killed: status });
      }
      if (type === Message.HEAL) {
        reply = me.water > 0 ? ok({ success: true }) : ko("You don't have magic_water item.");
        if (me.water > 0) { --me.water; me.health = Math.min(100 + 25 * (me.level - 1), me.health + 50); }
      }
      if (type === Message.MOVE) {
        const [dx, dy] = STEPS[Number(data.direction)]!;
        if (me.x + dx < 0 || me.x + dx > 5 || me.y + dy < 0 || me.y + dy > 5) reply = ko("Unable to move agent");
        else {
          me.x += dx;
          me.y += dy;
          reply = ok({ position: { x: me.x, y: me.y } });
        }
      }
      sent.push({ type, x: me.x, y: me.y, data });
      if (socket.destroyed) return;
      socket.write(reply);
      onCommand(type, sent.length, socket);
    }, 4);
  });
  const count = (type: number) => sent.filter((command) => command.type === type).length;
  return { connection, sent, me, count };
}

async function play(t: TestContext, connection: GameConnection, replies: string[], maxDecisions: number, thinking = 90) {
  const prompts: string[] = [];
  const runDirectory = await directory(t);
  const journal = new Journal(join(runDirectory, "history.jsonl"));
  const state = await runAgent({ connection, brain: slowBrain(replies, prompts, thinking), journal, runDirectory, maxDecisions, signal: new AbortController().signal, log: () => {} });
  return { state, prompts, history: await readJournal(journal.path) };
}

test("FIGHT keeps hitting the foe while the AI thinks, then until it falls", async (t) => {
  const foe = { x: 0, y: 0, level: 1, health: 100 };
  const { connection, count, sent } = await arena(t, foe, { x: 0, y: 0 });
  const { state, prompts } = await play(t, connection, [goal("FIGHT", [["INVENTORY"]]), goal("FIGHT"), goal("FIGHT"), goal("FIGHT")], 5, 60);
  assert.equal(foe.health, 0);
  assert.equal(count(Message.ATTACK), 50, "no hit is wasted");
  assert.equal(state.kills, 1);
  const orders = sent.findIndex(({ type }) => type === Message.INVENTORY);
  assert.ok(sent.slice(orders).filter(({ type }) => type === Message.ATTACK).length > 20);
  assert.ok(!sent.slice(0, orders).some(({ type }) => type === Message.ATTACK), "the AI has not chosen to fight yet");
  assert.ok(prompts.length <= 5);
  const shown = prompts.slice(2).map((prompt) => /#7 niv1 pv(\d+) en 0,0 \(vu il y a (\d+) act/.exec(prompt)).filter((found) => found !== null);
  assert.ok(shown.length > 0);
  for (const [, health, age] of shown) assert.ok(Number(health) < 100 && Number(age) <= 1, "the AI reads the current health of its target");
});

test("FIGHT chases a foe that leaves the cell", async (t) => {
  const foe = { x: 1, y: 0, level: 1, health: 400 };
  const { connection, sent } = await arena(t, foe, { x: 0, y: 0, level: 2 }, (type, total, socket) => {
    if (total === 2) socket.write(encode(5, { type: "Ritual", agentId: 1, level: 2 }));
    if (type === Message.ATTACK && foe.x === 1) foe.x = 2;
  });
  await play(t, connection, [goal("NONE", [["LOOK", "E"]]), goal("FIGHT")], 3, 10);
  assert.ok(sent.some(({ type, x }) => type === Message.ATTACK && x === 1), "it joins the foe it has seen");
  assert.ok(sent.filter(({ type, x }) => type === Message.ATTACK && x === 2).length > 10, "and finds it again");
});

test("FIGHT leaves a foe in ritual and does not hit a stronger one", async (t) => {
  const ritual = await arena(t, { x: 0, y: 0, level: 1, health: 100, ritual: true }, { x: 0, y: 0 });
  await play(t, ritual.connection, [goal("FIGHT")], 1, 10);
  assert.equal(ritual.count(Message.ATTACK), 1);
  assert.ok(ritual.count(Message.MOVE) > 0);
  const stronger = await arena(t, { x: 1, y: 0, level: 2, health: 125 }, { x: 0, y: 0 });
  const { prompts } = await play(t, stronger.connection, [goal("NONE", [["MOVE", "E"]]), goal("FIGHT")], 3, 10);
  assert.equal(stronger.count(Message.ATTACK), 0);
  assert.notDeepEqual([stronger.me.x, stronger.me.y], [1, 0], "it leaves the cell");
  assert.equal(prompts.length, 3);
});

test("FLEE runs from the foe, drinks and calls nobody while the AI thinks", async (t) => {
  const foe = { x: 5, y: 5, level: 2, health: 125 };
  const { connection, count, me, sent } = await arena(t, foe, { x: 2, y: 2, health: 49, water: 1 }, (type, _total, socket) => {
    if (type !== Message.INVENTORY) return;
    foe.x = foe.y = 2;
    socket.write(encode(5, { type: "Damage", agentId: 1, attackerId: 7, health: 45 }));
  });
  await play(t, connection, [goal("FLEE", [["INVENTORY"]])], 2, 400);
  assert.equal(count(Message.ATTACK), 0);
  assert.equal(count(Message.HEAL), 1);
  assert.equal(me.health, 99);
  assert.ok(sent.findIndex(({ type }) => type === Message.MOVE) < sent.findIndex(({ type }) => type === Message.HEAL), "away first");
  assert.equal(Math.abs(me.x - 2) + Math.abs(me.y - 2), 4, "it stops when it is far enough");
});

test("FLEE runs again when the pursuer hits", async (t) => {
  const foe = { x: 2, y: 2, level: 2, health: 125 };
  let caught = 0;
  const { connection, sent, me } = await arena(t, foe, { x: 2, y: 2 }, (type, total, socket) => {
    if (type !== Message.LOOK || caught > 0 || total < 9) return;
    caught = total;
    foe.x = me.x;
    foe.y = me.y;
    socket.write(encode(5, { type: "Damage", agentId: 1, attackerId: 7, health: 96 }));
  });
  await play(t, connection, [goal("FLEE", [["INVENTORY"]])], 2, 700);
  assert.ok(caught > 0);
  assert.ok(sent.slice(caught).some(({ type }) => type === Message.MOVE));
  assert.notDeepEqual([me.x, me.y], [foe.x, foe.y]);
});

test("a foe met while the AI thinks does not cancel an answer that chooses to fight", async (t) => {
  const { connection, count } = await arena(t, { x: 0, y: 0, level: 1, health: 400 }, { x: 1, y: 0 });
  const { history } = await play(t, connection, [goal("EXPLORE", [["INVENTORY"]]), goal("FIGHT", [["BROADCAST", "outdated"]])], 2, 200);
  if (!history.some(({ response }) => (response.data as { dropped?: string })?.dropped)) return assert.fail("the foe was not met");
  assert.ok(count(Message.ATTACK) > 0);
  assert.equal(count(Message.BROADCAST), 0, "the plan was written without the foe");
});

test("NONE with an empty plan waits and watches, for the price of one call", async (t) => {
  const { connection, count } = await arena(t, { x: 5, y: 5, level: 1, health: 100 }, { x: 0, y: 0 });
  const start = performance.now();
  const { state, prompts } = await play(t, connection, [goal("NONE"), goal("NONE", [["INVENTORY"]])], 2, 5);
  assert.ok(performance.now() - start >= 3500);
  assert.equal(count(Message.MOVE), 0);
  assert.equal(count(Message.LOOK), 6, "the first one, then one per second");
  assert.match(prompts[1]!, /rappel car: attente terminée/);
  assert.equal(state.recent.filter((line) => line.startsWith("LOOK")).length, 1);
});

test("waiting ends as soon as someone comes", async (t) => {
  const foe = { x: 5, y: 5, level: 1, health: 100 };
  const { connection } = await arena(t, foe, { x: 0, y: 0 }, (type, total) => { if (total === 3) foe.x = foe.y = 0; });
  const start = performance.now();
  const { prompts } = await play(t, connection, [goal("NONE"), goal("NONE", [["INVENTORY"]])], 2, 5);
  assert.ok(performance.now() - start < 3000);
  assert.match(prompts[1]!, /rappel car: agents sur ta case: #7/);
});

test("a surrounded agent waits instead of calling the AI for nothing", async (t) => {
  const connection = await fixture(t, (type, data, socket) => {
    if (type === Message.DISCONNECT) return;
    const foe = (id: number, x: number, y: number) => ({ position: [x, y], resources: [], agents: [{ id, level: 1, health: 100 }] });
    assert.notEqual(type, Message.MOVE);
    socket.write(encode(0, { requestId: data.requestId, agentId: 1, position: { x: 0, y: 0 }, cells: [foe(7, 1, 0), foe(8, 0, 1)] }));
  });
  const start = performance.now();
  const { prompts } = await play(t, connection, [goal("EXPLORE"), goal("EXPLORE")], 2, 5);
  assert.equal(prompts.length, 2);
  assert.ok(performance.now() - start >= 3500);
});

for (const objective of ["EXPLORE", "HARVEST", "NONE"]) {
  test(`an agent hit during ${objective} hits back while the AI thinks, without chasing`, async (t) => {
    const foe = { x: 0, y: 0, level: 1, health: 400 };
    let health = 100;
    const { connection, sent, count } = await arena(t, foe, { x: 0, y: 0 }, (type, _total, socket) => {
      if (type === Message.INVENTORY) socket.write(encode(5, { type: "Damage", agentId: 1, attackerId: 7, health: health -= 2 }));
      if (type === Message.ATTACK && foe.health <= 380) foe.x = foe.y = 5;
    });
    await play(t, connection, [goal(objective, [["INVENTORY"]])], 2, 400);
    assert.equal(count(Message.ATTACK), 11, "10 hits, then the one that finds the foe gone");
    const first = sent.findIndex(({ type }) => type === Message.ATTACK);
    assert.ok(first > sent.findIndex(({ type }) => type === Message.INVENTORY), "it never hits first");
    assert.equal(count(Message.MOVE), 0);
  });
}

test("a peaceful neighbour is left alone while the AI thinks", async (t) => {
  const { connection, count } = await arena(t, { x: 0, y: 0, level: 1, health: 100 }, { x: 0, y: 0 });
  await play(t, connection, [goal("NONE", [["INVENTORY"]])], 2, 300);
  assert.equal(count(Message.ATTACK) + count(Message.MOVE), 0);
});

test("an agent met by a stronger foe runs while the AI thinks, and drops the outdated plan", async (t) => {
  const foe = { x: 5, y: 5, level: 2, health: 125 };
  const { connection, sent, me, count } = await arena(t, foe, { x: 2, y: 2 }, (type, _total, socket) => {
    if (type !== Message.INVENTORY) return;
    foe.x = foe.y = 2;
    socket.write(encode(5, { type: "Damage", agentId: 1, attackerId: 7, health: 96 }));
  });
  const { prompts } = await play(t, connection, [goal("NONE", [["INVENTORY"]]), goal("NONE", [["BROADCAST", "outdated"]])], 3, 300);
  assert.equal(count(Message.ATTACK) + count(Message.BROADCAST), 0);
  assert.ok(sent.some(({ type }) => type === Message.MOVE));
  assert.equal(Math.abs(me.x - 2) + Math.abs(me.y - 2), 4);
  assert.match(prompts[2]!, /rappel car: .*fuite devant #7, plus fort que toi/);
});

test("an attacker that comes out of its ritual stronger is no longer hit back", async (t) => {
  const foe = { x: 2, y: 2, level: 1, health: 100, ritual: true };
  const hit = (socket: Socket, health: number) => socket.write(encode(5, { type: "Damage", agentId: 1, attackerId: 7, health }));
  const { connection, count, me } = await arena(t, foe, { x: 2, y: 2 }, (type, _total, socket) => {
    if (type === Message.INVENTORY) hit(socket, 98);
    if (type === Message.ATTACK && foe.ritual) setTimeout(() => {
      foe.ritual = false;
      foe.level = 2;
      hit(socket, 94);
    }, 60);
  });
  await play(t, connection, [goal("NONE", [["INVENTORY"]])], 2, 400);
  assert.equal(count(Message.ATTACK), 2, "one refused by the ritual, one by the level");
  assert.notDeepEqual([me.x, me.y], [2, 2]);
});

test("an agent hit back at 30 % of its health drinks first", async (t) => {
  const { connection, sent, count, me } = await arena(t, { x: 0, y: 0, level: 1, health: 400 }, { x: 0, y: 0, health: 28, water: 1 }, (type, _total, socket) => {
    if (type === Message.INVENTORY) socket.write(encode(5, { type: "Damage", agentId: 1, attackerId: 7, health: 26 }));
  });
  await play(t, connection, [goal("HARVEST", [["INVENTORY"]])], 2, 200);
  assert.equal(count(Message.HEAL), 1);
  assert.equal(me.health, 78);
  assert.ok(sent.findIndex(({ type }) => type === Message.HEAL) <sent.findIndex(({ type }) => type === Message.ATTACK));
});

type Command = { type: number; agentID: unknown; thinking?: unknown };

/** Answers every command with OK. `notice` decides what becomes of THINKING. */
async function studio(t: TestContext, notice: "ok" | "old" | "refused" | "silent", onNotice: (thinking: boolean, socket: Socket) => void = () => {}) {
  const sent: Command[] = [];
  const connection = await fixture(t, (type, data, socket) => {
    if (type === Message.DISCONNECT) return;
    sent.push({ type, agentID: data.agentID, thinking: data.thinking });
    if (type === Message.THINKING) {
      const probe = sent.filter((command) => command.type === Message.THINKING).length === 1;
      if (notice === "old") socket.write(encode(1, "Unknown or unsupported message type"));
      else if (probe || notice === "ok") socket.write(encode(0, { requestId: data.requestId, agentId: data.agentID, thinking: data.thinking }));
      else if (notice === "refused") socket.write(encode(1, { requestId: data.requestId, agentId: data.agentID, message: "Agent not found" }));
      onNotice(data.thinking === true, socket);
      return;
    }
    const invocation = type === Message.INVOCATION ? { spawnedAgentId: 2, position: [1, 1] } : {};
    setTimeout(() => socket.write(encode(0, { requestId: data.requestId, agentId: data.agentID ?? 1, position: { x: 0, y: 0 }, resources: [], cells: [], ...invocation })), 2);
  }, { thinking: true });
  const notices = (agentID: number) => sent.filter((command) => command.type === Message.THINKING && command.agentID === agentID).map((command) => command.thinking);
  return { connection, sent, notices };
}

async function run(t: TestContext, connection: GameConnection, brainUnderTest: Brain, maxDecisions: number, signal = new AbortController().signal) {
  const runDirectory = await directory(t);
  const journal = new Journal(join(runDirectory, "history.jsonl"));
  await runAgent({ connection, brain: brainUnderTest, journal, runDirectory, maxDecisions, signal, log: () => {} });
  await delay(30);
  return readJournal(journal.path);
}

test("every call to the AI is framed by THINKING, for each agent of the team", async (t) => {
  const { connection, sent, notices } = await studio(t, "ok");
  let recruited = false;
  const recruiter: Brain = { ...brain([]), async decide(prompt) {
    await delay(20);
    const first = prompt.startsWith("agent=#1 ") && !recruited;
    if (first) recruited = true;
    return { text: plan([[first ? "INVOCATION" : "INVENTORY"]]), usage: null };
  } };
  const history = await run(t, connection, recruiter, 4);
  assert.deepEqual(sent.slice(0, 2).map((command) => command.type), [Message.HELLO, Message.THINKING], "asked before any other command");
  const calls = [notices(1).slice(1), notices(2)];
  assert.equal(calls.flat().length, 8, "one pair for each of the 4 calls");
  assert.deepEqual(notices(1)[0], false);
  for (const own of calls) {
    assert.ok(own.length >= 2);
    assert.deepEqual(own, own.map((_, index) => index % 2 === 0));
  }
  const decided = sent.findIndex((command) => command.type === Message.INVOCATION);
  assert.deepEqual(sent.slice(0, decided).filter((command) => command.type === Message.THINKING && command.agentID === 1).at(-1)?.thinking, false);
  assert.ok(!history.some(({ command }) => command === "THINKING"));
});

test("a server that predates THINKING is asked once, and its bare refusal is not taken for another reply", async (t) => {
  const { connection, sent, notices } = await studio(t, "old");
  const history = await run(t, connection, brain([plan([["INVENTORY"], ["INVENTORY"]]), plan([["INVENTORY"]])]), 2);
  assert.deepEqual(notices(1), [false]);
  assert.equal(sent.filter((command) => command.type === Message.INVENTORY).length, 3);
  assert.ok(history.every(({ response }) => response.ok));
});

for (const answer of ["refused", "silent"] as const) {
  test(`THINKING ${answer} during the game neither delays nor stops anything`, async (t) => {
    const { connection, sent, notices } = await studio(t, answer);
    const started = performance.now();
    const history = await run(t, connection, brain([plan([["INVENTORY"]]), plan([["INVENTORY"]])]), 2);
    assert.ok(performance.now() - started < 900, "nothing waits for the reply");
    assert.deepEqual(notices(1), [false, true, false, true, false]);
    assert.equal(sent.filter((command) => command.type === Message.INVENTORY).length, 2);
    assert.ok(history.every(({ response }) => response.ok));
  });
}

for (const end of ["failure", "timeout", "stop"] as const) {
  test(`THINKING ends after a ${end} of the call to the AI`, async (t) => {
    const { connection, notices } = await studio(t, "ok");
    const stop = new AbortController();
    const broken: Brain = { ...brain([]), async decide(_prompt, signal) {
      if (end === "failure") throw new Error("model failed");
      if (end === "timeout") throw new DOMException("too slow", "TimeoutError");
      setTimeout(() => stop.abort(new Error("stop")), 20);
      await delay(5000, undefined, { signal });
      throw new Error("not stopped");
    } };
    await assert.rejects(run(t, connection, broken, 1, stop.signal));
    await delay(30);
    assert.deepEqual(notices(1), [false, true, false]);
  });
}

for (const event of ["Died", "Victory"] as const) {
  test(`THINKING ends when the ${event} event comes while the AI thinks`, async (t) => {
    const { connection, sent, notices } = await studio(t, "ok", (thinking, socket) => {
      if (thinking) socket.write(encode(5, { type: event, agentId: 1 }));
    });
    const slow = slowBrain([plan([["INVENTORY"]])], [], 40);
    await run(t, connection, slow, 3);
    assert.deepEqual(notices(1), [false, true, false]);
    assert.equal(sent.filter((command) => command.type === Message.HELLO).length, 1);
  });
}

test("a bare refusal that comes late still goes to THINKING, not to the command in progress", async (t) => {
  let refuse = () => {};
  const connection = await fixture(t, (type, data, socket) => {
    if (type === Message.DISCONNECT) return;
    if (type === Message.THINKING) refuse = () => socket.write(encode(1, "Unknown or unsupported message type"));
    else {
      refuse();
      socket.write(encode(0, { requestId: data.requestId, agentId: 1 }));
    }
  }, { thinking: true });
  assert.equal(await connection.notify(Message.THINKING, { agentID: 1, thinking: false }, 20), false);
  assert.equal((await connection.request(Message.INVENTORY, { agentID: 1 }, 500, new AbortController().signal)).ok, true);
});
