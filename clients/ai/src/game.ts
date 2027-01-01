import { ErrorCode, type GameEvent, type GameReply } from "./protocol.js";

export const RESOURCE_CODES = ["a", "c", "m", "w"];
export const RESOURCE_NAMES = ["pomme", "gateau", "viande", "eau"];
export const REQUIREMENTS: number[][] = [
  [8, 4, 2, 1],
  [14, 6, 4, 2],
  [22, 9, 6, 3],
];
export const MAX_LEVEL = REQUIREMENTS.length + 1;
export const INVOCATION_COSTS: number[][] = [
  [16, 8, 4, 0],
  [16, 8, 4, 0],
  [16, 8, 4, 0],
  [16, 8, 4, 0],
];
/** Client limit, to contain paid calls: the server has none. */
export const MAX_TEAM = 4;
/** Copy of the level rule of World::attackRefusal: true when an agent cannot hit a higher level. */
export const SERVER_LEVEL_RULE: boolean = false;
export const RITUAL_SECONDS_PER_LEVEL = 5;
export const RESOURCE_LIFETIME_SECONDS = 300;

// The server sends core::Result::AttackStatus and GiveStatus as numbers, in declaration order.
const ATTACK_KILLED = 0;
const ATTACK_DAMAGED = 6;
const ATTACK_REFUSALS: Record<number, string> = {
  1: "rituel en cours",
  2: "cible introuvable",
  3: "agent de ton équipe",
  4: "cible plus sur ta case",
  5: "cible de niveau supérieur",
  7: "cible déjà morte",
};
const TARGET_GONE = new Set([2, 4, 7]);
const GIVE_GIVEN = 0;
const GIVE_REFUSALS: Record<number, string> = {
  1: "ressource absente de ton inventaire",
  2: "cible introuvable",
  3: "don à toi-même",
  4: "cible plus sur ta case",
  5: "échec du transfert",
};
const BASE_HP = 100;
const HP_PER_LEVEL = 25;
/** Copy of the value World::heal passes to Agent::heal, which caps the health at the maximum of the level. */
export const HEAL_POINTS = 50;

export function maxHealth(level: number): number {
  return BASE_HP + (Math.max(1, level) - 1) * HP_PER_LEVEL;
}
/** Why the server refuses a MOVE because of the board. Its other errors say nothing about the target cell. */
const MOVE_REFUSALS: Record<number, string> = {
  [ErrorCode.CELL_FULL]: "case pleine",
  [ErrorCode.CELL_OUT_OF_MATRIX]: "bord de carte",
};
const MAP_RADIUS = 5;
const RECENT_LINES = 8;
const RECENT_MESSAGES = 3;
const MAX_KNOWN_RESOURCES = 12;
const MAX_KNOWN_AGENTS = 8;

/** What the client keeps doing on its own while the AI thinks. */
export const OBJECTIVES = ["EXPLORE", "HARVEST", "RECRUIT", "FIGHT", "FLEE", "NONE"] as const;
export type Objective = typeof OBJECTIVES[number];
/** Beyond this distance from every known foe, FLEE stops running. */
export const SAFE_DISTANCE = 4;
/** A foe seen longer ago than this (in actions of the agent) is no longer chased nor avoided. */
const FRESH_SIGHT = 30;
export const MESSAGE_HEARD = "message reçu";

export type KnownAgent = { level: number; health: number; x: number; y: number; seenAt: number };
export type Member = { x: number; y: number; level: number; ritual: boolean };

export type State = {
  agentId: number;
  level: number;
  health: number;
  x: number;
  y: number;
  inventory: number[];
  alive: boolean;
  objective: Objective;
  /** Oldest visit first. */
  visited: Set<string>;
  resources: Map<string, number[]>;
  agents: Map<number, KnownAgent>;
  allies: Set<number>;
  /** Living agents of the team, shared by all of them. */
  members: Map<number, Member>;
  /** Attackers the AI has already been told about on this cell. */
  attackers: Set<number>;
  /** Last column and last row of the board, null until the server refuses a MOVE beyond them. */
  maxX: number | null;
  maxY: number | null;
  kills: number;
  memory: string;
  actions: number;
  recent: string[];
  messages: string[];
  ritualLevel: number | null;
};

function integer(value: unknown, minimum = 0): number {
  if (!Number.isSafeInteger(value) || Number(value) < minimum) throw new Error("Invalid integer from game server");
  return value as number;
}

function record(value: unknown): Record<string, unknown> {
  if (!value || typeof value !== "object" || Array.isArray(value)) throw new Error("Expected a JSON object from game server");
  return value as Record<string, unknown>;
}

function key(x: number, y: number): string {
  return `${x},${y}`;
}

export function initialState(reply: GameReply): State {
  if (!reply.ok) throw new Error(`HELLO rejected: ${String(reply.data)}`);
  const data = record(reply.data);
  const position = record(data.position);
  const state: State = {
    agentId: integer(data.agentId, 1),
    level: 1,
    health: 100,
    x: integer(position.x),
    y: integer(position.y),
    inventory: [0, 0, 0, 0],
    alive: true,
    objective: "NONE",
    visited: new Set(),
    resources: new Map(),
    agents: new Map(),
    allies: new Set(),
    members: new Map(),
    attackers: new Set(),
    maxX: null,
    maxY: null,
    kills: 0,
    memory: "",
    actions: 0,
    recent: [],
    messages: [],
    ritualLevel: null,
  };
  state.visited.add(key(state.x, state.y));
  state.allies.add(state.agentId);
  updateMember(state);
  return state;
}

export function allyState(parent: State, agentId: number, x: number, y: number): State {
  const state: State = {
    agentId,
    level: 1,
    health: maxHealth(1),
    x,
    y,
    inventory: [0, 0, 0, 0],
    alive: true,
    objective: "NONE",
    visited: new Set([key(x, y)]),
    resources: new Map([...parent.resources].map(([where, types]) => [where, [...types]])),
    agents: new Map(),
    allies: parent.allies,
    members: parent.members,
    attackers: new Set(),
    maxX: parent.maxX,
    maxY: parent.maxY,
    kills: 0,
    memory: "",
    actions: 0,
    recent: [],
    messages: [],
    ritualLevel: null,
  };
  state.allies.add(agentId);
  updateMember(state);
  return state;
}

function updateMember(state: State): void {
  state.members.set(state.agentId, { x: state.x, y: state.y, level: state.level, ritual: state.ritualLevel !== null });
}

function shortfall(state: State, cost: number[]): number[] {
  return cost.map((needed, type) => Math.max(0, needed - (state.inventory[type] ?? 0)));
}

export function missing(state: State): number[] | null {
  const cost = REQUIREMENTS[state.level - 1];
  return cost ? shortfall(state, cost) : null;
}

/** What is missing to invoke a reinforcement, null when the team is full. */
export function missingRecruit(state: State): number[] | null {
  const cost = INVOCATION_COSTS[state.level - 1];
  return cost && state.members.size < MAX_TEAM ? shortfall(state, cost) : null;
}

export function recruitReady(state: State): boolean {
  const need = missingRecruit(state);
  return need !== null && need.every((count) => count === 0);
}

/** What an objective collects for: a reinforcement under RECRUIT, otherwise the next ritual. */
function needFor(state: State, objective: Objective): number[] | null {
  return objective === "RECRUIT" ? missingRecruit(state) : missing(state);
}

export function ritualReady(state: State): boolean {
  const need = missing(state);
  return need !== null && need.every((count) => count === 0);
}

export function wantedHere(state: State): number[] {
  const need = needFor(state, state.objective);
  const here = state.resources.get(key(state.x, state.y)) ?? [];
  if (!need) return [];
  const wanted: number[] = [];
  const left = [...need];
  for (const type of here) {
    if ((left[type] ?? 0) > 0) {
      wanted.push(type);
      left[type] = (left[type] ?? 0) - 1;
    }
  }
  return wanted;
}

/** Agents of other teams on the agent's cell, weakest first. */
export function foesHere(state: State): [number, KnownAgent][] {
  return [...state.agents].filter(([id, agent]) => agent.x === state.x && agent.y === state.y && !state.allies.has(id))
    .sort(([, a], [, b]) => a.health - b.health);
}

/** An enemy shares the cell, or has just hit the agent: EXPLORE and HARVEST stop there. */
export function threatened(state: State): boolean {
  return state.attackers.size > 0 || foesHere(state).length > 0;
}

/** FIGHT and FLEE keep going when an enemy is on the cell. */
export function facesFoes(objective: Objective): boolean {
  return objective === "FIGHT" || objective === "FLEE";
}

/** Foes seen recently enough to be chased or avoided. */
export function freshFoes(state: State): [number, KnownAgent][] {
  return [...state.agents].filter(([id, agent]) => !state.allies.has(id) && state.actions - agent.seenAt <= FRESH_SIGHT);
}

/**
 * A foe of higher level is left alone, unless the server allows the hit and the allies on its cell, added to the agent,
 * reach its level.
 */
export function tooStrong(state: State, foe: KnownAgent): boolean {
  if (foe.level <= state.level) return false;
  if (SERVER_LEVEL_RULE) return true;
  let group = state.level;
  for (const [id, member] of state.members) {
    if (id !== state.agentId && !member.ritual && member.x === foe.x && member.y === foe.y) group += member.level;
  }
  return group < foe.level;
}

const MOVES: Record<string, [number, number]> = { N: [0, -1], E: [1, 0], S: [0, 1], W: [-1, 0] };

export function cellAfter(x: number, y: number, move: string): { x: number; y: number } {
  const [dx, dy] = MOVES[move]!;
  return { x: x + dx, y: y + dy };
}

/** Moves that bring the agent closer to a cell. */
function movesToward(state: State, x: number, y: number, blocked: Set<string>): string[] {
  return Object.keys(MOVES).filter((move) => {
    const next = cellAfter(state.x, state.y, move);
    return Math.abs(next.x - x) + Math.abs(next.y - y) < distance(state, x, y) && !blocked.has(key(next.x, next.y));
  });
}

/** Move that leads farthest from these foes, or null when they are far enough or when no move helps. */
function escapeMove(state: State, foes: [number, KnownAgent][], blocked: Set<string>, heading: string | null): string | null {
  const gap = (x: number, y: number) => Math.min(...foes.map(([, foe]) => Math.abs(foe.x - x) + Math.abs(foe.y - y)));
  const exits = (x: number, y: number) => Object.keys(MOVES).filter((move) => {
    const next = cellAfter(x, y, move);
    const inside = next.x >= 0 && next.y >= 0 && (state.maxX === null || next.x <= state.maxX) && (state.maxY === null || next.y <= state.maxY);
    return inside && !blocked.has(key(next.x, next.y));
  });
  const now = gap(state.x, state.y);
  if (now >= SAFE_DISTANCE) return null;
  let best: { move: string; score: number } | null = null;
  for (const move of exits(state.x, state.y)) {
    const next = cellAfter(state.x, state.y, move);
    if (gap(next.x, next.y) <= now) continue;
    // Equally far: prefer the cell with more ways out, so as not to end in a corner.
    const score = gap(next.x, next.y) + exits(next.x, next.y).length / 10 + (move === heading ? 0.05 : 0);
    if (!best || score > best.score) best = { move, score };
  }
  return best?.move ?? null;
}

/**
 * Next move of an objective, or null when there is nothing left to do.
 * `blocked` holds the cells that refused the agent; `heading` is the last move, kept when two cells are equally close.
 * `skipped` holds the foes that FIGHT cannot hit for now.
 */
export function objectiveMove(state: State, objective: Objective, blocked: Set<string>, heading: string | null, skipped: Set<number> = new Set()): string | null {
  if (objective === "NONE" || (objective === "HARVEST" && ritualReady(state))) return null;
  if (objective === "RECRUIT" && (missingRecruit(state) === null || recruitReady(state))) return null;
  if (objective === "FLEE") return escapeMove(state, freshFoes(state), blocked, heading);

  function nearest(cells: string[]): string | null {
    let best: { move: string; score: number } | null = null;
    for (const cell of cells) {
      if (blocked.has(cell)) continue;
      const [x, y] = cell.split(",").map(Number) as [number, number];
      const moves = movesToward(state, x, y, blocked);
      if (moves.length === 0) continue;
      const straight = heading !== null && moves.includes(heading);
      const score = distance(state, x, y) - (straight ? 0.5 : 0);
      if (!best || score < best.score) best = { move: straight ? heading : moves[0]!, score };
    }
    return best?.move ?? null;
  }

  if (objective === "FIGHT") {
    const foes = freshFoes(state);
    const stronger = foes.filter(([, foe]) => tooStrong(state, foe));
    if (stronger.some(([, foe]) => foe.x === state.x && foe.y === state.y)) return escapeMove(state, stronger, blocked, heading);
    blocked = new Set([...blocked, ...stronger.map(([, foe]) => key(foe.x, foe.y))]);
    const move = nearest(foes.filter(([id, foe]) => !tooStrong(state, foe) && !skipped.has(id)).map(([, foe]) => key(foe.x, foe.y)));
    if (move) return move;
  } else {
    // A resource or an unknown cell is not worth a fight that the AI has not chosen.
    blocked = new Set([...blocked, ...freshFoes(state).map(([, foe]) => key(foe.x, foe.y))]);
  }

  if (objective === "HARVEST" || objective === "RECRUIT") {
    const need = needFor(state, objective);
    const useful = [...state.resources].filter(([, types]) => types.some((type) => (need?.[type] ?? 0) > 0)).map(([where]) => where);
    const move = nearest(useful);
    if (move) return move;
  }

  const seen = [...state.visited].map((where) => where.split(",").map(Number) as [number, number]);
  const right = state.maxX ?? Math.max(...seen.map(([x]) => x)) + 1;
  const bottom = state.maxY ?? Math.max(...seen.map(([, y]) => y)) + 1;
  const unknown: string[] = [];
  for (let x = 0; x <= right; ++x) {
    for (let y = 0; y <= bottom; ++y) if (!state.visited.has(key(x, y))) unknown.push(key(x, y));
  }
  const move = nearest(unknown);
  if (move) return move;
  // Everything has been visited: resources grow back, so return to the cell left for the longest time.
  for (const where of state.visited) {
    const again = nearest([where]);
    if (again) return again;
  }
  return null;
}

export function note(state: State, line: string): void {
  state.recent.push(line);
  if (state.recent.length > RECENT_LINES) state.recent.splice(0, state.recent.length - RECENT_LINES);
}

function readInventory(state: State, resources: unknown): void {
  if (!Array.isArray(resources)) throw new Error("Invalid inventory from server");
  const inventory = [0, 0, 0, 0];
  for (const entry of resources) {
    if (!entry || typeof entry !== "object" || Array.isArray(entry)) continue;
    const item = entry as Record<string, unknown>;
    const type = Number(item.type);
    if (Number.isInteger(type) && type >= 0 && type < inventory.length) inventory[type] = integer(item.quantity);
  }
  state.inventory = inventory;
}

function readLook(state: State, cells: unknown): string[] {
  if (!Array.isArray(cells)) throw new Error("Invalid LOOK from server");
  const newcomers: string[] = [];
  for (const value of cells) {
    const cell = record(value);
    if (!Array.isArray(cell.position) || cell.position.length !== 2) throw new Error("Invalid cell position from game server");
    const x = integer(cell.position[0]);
    const y = integer(cell.position[1]);
    const types = Array.isArray(cell.resources) ? cell.resources.map((resource) => integer(record(resource).type)).filter((type) => type < RESOURCE_CODES.length) : [];
    if (types.length > 0) state.resources.set(key(x, y), types);
    else state.resources.delete(key(x, y));
    for (const [id, known] of state.agents) {
      if (known.x === x && known.y === y) state.agents.delete(id);
    }
    for (const agent of Array.isArray(cell.agents) ? cell.agents : []) {
      const seen = record(agent);
      const id = integer(seen.id, 1);
      if (id === state.agentId) {
        if (Number.isSafeInteger(seen.health)) state.health = Number(seen.health);
        continue;
      }
      if (x === state.x && y === state.y && !state.allies.has(id)) newcomers.push(`#${id}`);
      state.agents.set(id, { level: integer(seen.level, 1), health: Number.isSafeInteger(seen.health) ? Number(seen.health) : 100, x, y, seenAt: state.actions });
    }
  }
  return newcomers;
}

export type Spawn = { agentId: number; x: number; y: number };
export type Outcome = { interrupt: string | null; spawned?: Spawn };

// The server refuses a TAKE for several reasons; only these mean that the resource is really gone.
const RESOURCE_GONE = /resource not found|cell not found/i;

function forgetHere(state: State, type: number): void {
  const where = key(state.x, state.y);
  const left = (state.resources.get(where) ?? []).filter((other) => other !== type);
  if (left.length > 0) state.resources.set(where, left);
  else state.resources.delete(where);
}

export function applyReply(state: State, action: string, arg: string, reply: GameReply): Outcome {
  ++state.actions;
  if (!reply.ok) {
    let reason = String(reply.data);
    if (action === "MOVE" && reply.errorCode !== undefined) {
      const refusal = MOVE_REFUSALS[reply.errorCode];
      if (refusal) reason += ` (${refusal})`;
      if (reply.errorCode === ErrorCode.CELL_OUT_OF_MATRIX && arg === "E") state.maxX = state.x;
      if (reply.errorCode === ErrorCode.CELL_OUT_OF_MATRIX && arg === "S") state.maxY = state.y;
    }
    if (action === "TAKE" && RESOURCE_GONE.test(reason)) forgetHere(state, RESOURCE_CODES.indexOf(arg));
    note(state, `${action} ${arg} KO: ${reason}`.replace(/\s+/g, " ").trim());
    return { interrupt: `${action} refusé` };
  }
  const data = record(reply.data);
  if (action === "MOVE") {
    const position = record(data.position);
    state.x = integer(position.x);
    state.y = integer(position.y);
    state.visited.delete(key(state.x, state.y));
    state.visited.add(key(state.x, state.y));
    updateMember(state);
    note(state, `MOVE ${arg} -> ${state.x},${state.y}`);
    return { interrupt: null };
  }
  if (action === "LOOK") {
    const newcomers = readLook(state, data.cells);
    const here = state.resources.get(key(state.x, state.y)) ?? [];
    note(state, `LOOK ${arg}: ${here.length > 0 ? `ici ${here.map((type) => RESOURCE_CODES[type]).join("")}` : "rien ici"}${newcomers.length > 0 ? `, agents ${newcomers.join(" ")}` : ""}`);
    return { interrupt: newcomers.length > 0 ? `agents sur ta case: ${newcomers.join(" ")}` : null };
  }
  if (action === "TAKE" || action === "INVENTORY") {
    readInventory(state, action === "TAKE" ? record(data.inventory).resources : data.resources);
    if (action === "TAKE") {
      const where = key(state.x, state.y);
      const here = state.resources.get(where);
      const type = RESOURCE_CODES.indexOf(arg);
      if (data.taken !== true) {
        forgetHere(state, type);
        note(state, `TAKE ${arg} KO: rien ramassé`);
        return { interrupt: "TAKE refusé" };
      }
      if (here) {
        const index = here.indexOf(type);
        if (index >= 0) here.splice(index, 1);
        if (here.length === 0) state.resources.delete(where);
      }
    }
    note(state, `${action} ${arg} ok`.trim());
    return { interrupt: null };
  }
  if (action === "RITUAL") {
    const cost = REQUIREMENTS[state.level - 1] ?? [0, 0, 0, 0];
    state.inventory = state.inventory.map((count, type) => Math.max(0, count - (cost[type] ?? 0)));
    state.ritualLevel = state.level + 1;
    updateMember(state);
    note(state, `RITUAL lancé vers niveau ${state.ritualLevel}`);
    return { interrupt: null };
  }
  if (action === "ATTACK") {
    const targetId = integer(data.targetId, 1);
    const status = Number(data.killed);
    if (status === ATTACK_KILLED) {
      state.agents.delete(targetId);
      ++state.kills;
      note(state, `ATTACK #${targetId} tué`);
      return { interrupt: null };
    }
    if (status === ATTACK_DAMAGED) {
      const hit = state.agents.get(targetId);
      if (hit) hit.seenAt = state.actions;
      note(state, `ATTACK #${targetId} touché`);
      return { interrupt: null };
    }
    if (TARGET_GONE.has(status)) state.agents.delete(targetId);
    note(state, `ATTACK #${targetId} KO: ${ATTACK_REFUSALS[status] ?? `statut ${String(data.killed)}`}`);
    return { interrupt: "ATTACK refusé" };
  }
  if (action === "HEAL") {
    if (data.success !== true) {
      note(state, "HEAL KO: pas d'eau");
      return { interrupt: "HEAL refusé" };
    }
    state.inventory[3] = Math.max(0, (state.inventory[3] ?? 0) - 1);
    state.health = Math.min(maxHealth(state.level), state.health + HEAL_POINTS);
    note(state, "HEAL ok");
    return { interrupt: null };
  }
  if (action === "INVOCATION") {
    const spawned = integer(data.spawnedAgentId, 1);
    const cost = INVOCATION_COSTS[state.level - 1] ?? [0, 0, 0, 0];
    state.inventory = state.inventory.map((count, type) => Math.max(0, count - (cost[type] ?? 0)));
    state.allies.add(spawned);
    const position = Array.isArray(data.position) && data.position.length === 2 ? data.position : null;
    const at = position ? { x: integer(position[0]), y: integer(position[1]) } : { x: state.x, y: state.y };
    state.members.set(spawned, { ...at, level: 1, ritual: false });
    note(state, `INVOCATION allié #${spawned}${position ? ` en ${String(position[0])},${String(position[1])}` : ""}`);
    if (!position) return { interrupt: null };
    return { interrupt: null, spawned: { agentId: spawned, x: integer(position[0]), y: integer(position[1]) } };
  }
  if (action === "GIVE") {
    const status = Number(data.status);
    if (status !== GIVE_GIVEN) {
      note(state, `GIVE ${arg} KO: ${GIVE_REFUSALS[status] ?? `statut ${String(data.status)}`}`);
      return { interrupt: "GIVE refusé" };
    }
    const type = integer(data.resource);
    if (type < state.inventory.length) state.inventory[type] = Math.max(0, (state.inventory[type] ?? 0) - 1);
    note(state, `GIVE ${arg} ok`);
    return { interrupt: null };
  }
  if (action === "BROADCAST") {
    note(state, `BROADCAST envoyé`);
    return { interrupt: null };
  }
  return { interrupt: null };
}

export type EventEffect = { interrupt: string | null; died: boolean; ritualDone: boolean; won: boolean };

export function applyEvent(state: State, event: GameEvent): EventEffect {
  const effect: EventEffect = { interrupt: null, died: false, ritualDone: false, won: false };
  if (event.agentId !== state.agentId) return effect;
  if (event.type === "Died") {
    state.alive = false;
    state.members.delete(state.agentId);
    effect.died = true;
    note(state, "MORT");
  } else if (event.type === "Ritual") {
    if (Number.isSafeInteger(event.level)) state.level = Number(event.level);
    state.health = maxHealth(state.level);
    state.ritualLevel = null;
    updateMember(state);
    effect.ritualDone = true;
    note(state, `RITUEL terminé: niveau ${state.level}`);
  } else if (event.type === "RottenResources" && Array.isArray(event.resources)) {
    const lost = [0, 0, 0, 0];
    for (const type of event.resources) {
      if (Number.isInteger(type) && type >= 0 && type < lost.length) {
        lost[type] = (lost[type] ?? 0) + 1;
        state.inventory[type] = Math.max(0, (state.inventory[type] ?? 0) - 1);
      }
    }
    note(state, `pourri: ${lost.map((count, type) => (count > 0 ? `${RESOURCE_CODES[type]}${count}` : "")).join("")}`);
  } else if (event.type === "Message" && typeof event.message === "string") {
    const line = `#${String(event.speakerId)}${typeof event.direction === "number" ? ` (dir ${event.direction})` : " (ta case)"}: ${event.message.slice(0, 120)}`;
    state.messages.push(line);
    if (state.messages.length > RECENT_MESSAGES) state.messages.splice(0, state.messages.length - RECENT_MESSAGES);
    effect.interrupt = MESSAGE_HEARD;
  } else if (event.type === "Damage") {
    if (Number.isSafeInteger(event.health) && Number(event.health) >= 0) state.health = Number(event.health);
    const attacker = Number.isSafeInteger(event.attackerId) ? Number(event.attackerId) : 0;
    const hit = `attaqué par #${attacker}`;
    // A series of hits keeps a single line, so that it does not flush the recent actions.
    if (state.recent.at(-1)?.startsWith(`${hit} `)) state.recent.pop();
    note(state, `${hit} (pv ${state.health})`);
    // Only the first hit of an attacker calls the AI back: one call per hit would be costly.
    if (!state.attackers.has(attacker)) {
      state.attackers.add(attacker);
      effect.interrupt = hit;
    }
  } else if (event.type === "Victory") {
    effect.won = true;
    note(state, "VICTOIRE");
  }
  return effect;
}

function inventoryText(counts: number[]): string {
  return counts.map((count, type) => `${RESOURCE_CODES[type]}${count}`).join(" ");
}

function localMap(state: State): string {
  const rows: string[] = [];
  const occupied = new Set([...state.agents.values()].map((agent) => key(agent.x, agent.y)));
  for (let y = state.y - MAP_RADIUS; y <= state.y + MAP_RADIUS; ++y) {
    let row = "";
    for (let x = state.x - MAP_RADIUS; x <= state.x + MAP_RADIUS; ++x) {
      const outside = x < 0 || y < 0 || (state.maxX !== null && x > state.maxX) || (state.maxY !== null && y > state.maxY);
      if (outside) row += "#";
      else if (x === state.x && y === state.y) row += "@";
      else if (occupied.has(key(x, y))) row += "A";
      else if (state.resources.has(key(x, y))) row += "r";
      else if (state.visited.has(key(x, y))) row += ".";
      else row += "?";
    }
    rows.push(row);
  }
  return rows.join("\n");
}

function distance(state: State, x: number, y: number): number {
  return Math.abs(state.x - x) + Math.abs(state.y - y);
}

function teamText(state: State, team: State[]): string {
  const members = team
    .filter((member) => member.agentId !== state.agentId && member.alive)
    .map((member) => `#${member.agentId} niv${member.level} pv${member.health} en ${member.x},${member.y}${member.ritualLevel ? " (rituel)" : ""}`);
  return members.length > 0 ? members.join(" ; ") : "aucun allié vivant";
}

export function renderState(state: State, remainingCalls: number, interruption: string | null, team: State[] = []): string {
  const need = missing(state);
  const recruit = missingRecruit(state);
  const reinforcement = !recruit ? "équipe complète" : recruitReady(state) ? "possible" : inventoryText(recruit);
  const resources = [...state.resources.entries()]
    .map(([where, types]) => {
      const [x, y] = where.split(",").map(Number) as [number, number];
      return { where, types, d: distance(state, x, y) };
    })
    .sort((a, b) => a.d - b.d)
    .slice(0, MAX_KNOWN_RESOURCES)
    .map(({ where, types }) => `${where}:${types.map((type) => RESOURCE_CODES[type]).join("")}`);
  const agents = [...state.agents.entries()]
    .sort((a, b) => distance(state, a[1].x, a[1].y) - distance(state, b[1].x, b[1].y))
    .slice(0, MAX_KNOWN_AGENTS)
    .map(([id, agent]) => `#${id}${state.allies.has(id) ? " allié" : ""} niv${agent.level} pv${agent.health} en ${agent.x},${agent.y} (vu il y a ${state.actions - agent.seenAt} act.)`);
  const lines = [
    `agent=#${state.agentId} pos=${state.x},${state.y} niv=${state.level} pv=${state.health} inv=${inventoryText(state.inventory)} manque=${need ? inventoryText(need) : "niveau max"} renfort=${reinforcement} tués=${state.kills}`,
    `bords: x max ${state.maxX ?? "?"}, y max ${state.maxY ?? "?"} ; cases visitées ${state.visited.size} ; appels restants ${remainingCalls}`,
    `carte (rayon ${MAP_RADIUS}, ligne 1 = y ${state.y - MAP_RADIUS}):`,
    localMap(state),
    `ressources connues: ${resources.length > 0 ? resources.join(" ") : "aucune"}`,
    `agents connus: ${agents.length > 0 ? agents.join(" ; ") : "aucun"}`,
    `équipe: ${teamText(state, team)}`,
  ];
  if (state.messages.length > 0) lines.push(`messages: ${state.messages.join(" | ")}`);
  lines.push(`dernières actions: ${state.recent.length > 0 ? state.recent.join(" ; ") : "aucune"}`);
  lines.push(`objectif en cours: ${state.objective}`);
  if (interruption) lines.push(`rappel car: ${interruption}`);
  lines.push(`mémoire: ${state.memory || "(vide)"}`);
  return lines.join("\n");
}

export function snapshot(state: State): Record<string, unknown> {
  return {
    agentId: state.agentId,
    level: state.level,
    health: state.health,
    position: { x: state.x, y: state.y },
    inventory: state.inventory,
    alive: state.alive,
    kills: state.kills,
    visited: state.visited.size,
    memory: state.memory,
    actions: state.actions,
  };
}
