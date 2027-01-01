import { Socket } from "node:net";

export const Message = { HELLO: 0, MOVE: 1, LOOK: 2, TAKE: 3, ATTACK: 5, BROADCAST: 6, INVENTORY: 7, RITUAL: 8, DISCONNECT: 9, INVOCATION: 12, GIVE: 13, HEAL: 14, THINKING: 16 } as const;
export const Response = { OK: 0, KO: 1, EVENT: 5 } as const;
export const Direction = { NORTH: 0, SOUTH: 90, EAST: 180, WEST: 270 } as const;
/** core::ErrorCode values that the client tells apart. */
export const ErrorCode = { CELL_FULL: 21, CELL_OUT_OF_MATRIX: 25 } as const;
export type GameReply = { ok: boolean; data: unknown; errorCode?: number };
const MAX_PAYLOAD = 1024 * 1024;

export type GameEvent = Record<string, unknown> & { type?: unknown };

type Pending = { resolve: (reply: GameReply) => void; reject: (error: Error) => void; cleanup: () => void };

function parseJson(payload: string): unknown {
  try {
    return JSON.parse(payload);
  } catch {
    return undefined;
  }
}

export function requestIdOf(payload: string): number | undefined {
  const value = parseJson(payload);
  if (!value || typeof value !== "object" || !("requestId" in value)) return undefined;
  return Number.isSafeInteger(value.requestId) ? Number(value.requestId) : undefined;
}

export function errorCodeOf(payload: string): number | undefined {
  const value = parseJson(payload);
  if (!value || typeof value !== "object" || !("errorCode" in value)) return undefined;
  return Number.isSafeInteger(value.errorCode) ? Number(value.errorCode) : undefined;
}

export function failureReason(payload: string): string {
  try {
    const value: unknown = JSON.parse(payload);
    if (value && typeof value === "object") {
      if ("message" in value && typeof value.message === "string") return value.message;
      if ("reason" in value && typeof value.reason === "string") return value.reason;
    }
  } catch {
    return payload;
  }
  return payload;
}

export function encode(type: number, payload: unknown): Buffer {
  const body = Buffer.from(JSON.stringify(payload), "utf8");
  if (body.length > MAX_PAYLOAD) throw new Error("Payload exceeds 1 MiB");
  const header = Buffer.alloc(6);
  header.writeUInt16BE(type, 0);
  header.writeUInt32BE(body.length, 2);
  return Buffer.concat([header, body]);
}

export class FrameDecoder {
  private buffer: Buffer = Buffer.alloc(0);
  push(chunk: Buffer): { type: number; payload: string }[] {
    this.buffer = Buffer.concat([this.buffer, chunk]);
    const frames: { type: number; payload: string }[] = [];
    while (this.buffer.length >= 6) {
      const size = this.buffer.readUInt32BE(2);
      if (size > MAX_PAYLOAD) throw new Error("Server frame exceeds 1 MiB");
      if (this.buffer.length < size + 6) break;
      frames.push({ type: this.buffer.readUInt16BE(0), payload: this.buffer.subarray(6, size + 6).toString("utf8") });
      this.buffer = this.buffer.subarray(size + 6);
    }
    return frames;
  }
}

export class GameConnection {
  private readonly socket = new Socket();
  private readonly decoder = new FrameDecoder();
  private readonly pending = new Map<number, Pending>();
  private readonly notices = new Map<number, (accepted: boolean) => void>();
  private noticeEchoed = false;
  private nextRequestId = 1;
  private failure: Error | undefined;
  private connected = false;
  onDisconnect: (() => void) | undefined;
  onEvent: ((event: GameEvent) => void) | undefined;

  constructor() {
    this.socket.on("error", (error) => this.fail(error));
    this.socket.on("close", () => this.fail(new Error("Game connection closed")));
    this.socket.on("data", (chunk: Buffer) => {
      try {
        for (const frame of this.decoder.push(chunk)) {
          if (frame.type === Response.EVENT) {
            this.emit(frame.payload);
            continue;
          }
          if (frame.type !== Response.OK && frame.type !== Response.KO) throw new Error(`Unknown response type ${frame.type}`);
          const requestId = requestIdOf(frame.payload);
          const notice = this.claimNotice(frame.type, requestId);
          if (notice) {
            notice(frame.type === Response.OK);
            continue;
          }
          const pending = this.claim(requestId);
          const reply: GameReply = { ok: frame.type === Response.OK, data: frame.type === Response.OK ? JSON.parse(frame.payload) : failureReason(frame.payload) };
          const errorCode = reply.ok ? undefined : errorCodeOf(frame.payload);
          if (errorCode !== undefined) reply.errorCode = errorCode;
          pending.cleanup();
          pending.resolve(reply);
        }
      } catch (error) {
        this.fail(error instanceof Error ? error : new Error(String(error)));
      }
    });
  }

  async connect(host: string, port: number, signal: AbortSignal): Promise<void> {
    signal.throwIfAborted();
    await new Promise<void>((resolve, reject) => {
      const timeout = setTimeout(() => this.fail(new Error("Game connection timed out")), 10_000);
      const abort = () => this.fail(new Error("Connection cancelled"));
      const cleanup = () => {
        clearTimeout(timeout);
        signal.removeEventListener("abort", abort);
        this.socket.off("connect", onConnect);
        this.socket.off("close", onClose);
      };
      const onConnect = () => { cleanup(); this.connected = true; resolve(); };
      const onClose = () => { cleanup(); reject(this.failure ?? new Error("Connection closed")); };
      this.socket.once("connect", onConnect);
      this.socket.once("close", onClose);
      signal.addEventListener("abort", abort, { once: true });
      this.socket.connect(port, host);
    });
  }

  async request(type: number, payload: Record<string, unknown>, timeoutMs: number, signal: AbortSignal): Promise<GameReply> {
    signal.throwIfAborted();
    if (this.failure) throw this.failure;
    if (!this.connected) throw new Error("Not connected to Zioop");
    const requestId = this.nextRequestId++;
    const frame = encode(type, { ...payload, requestId });
    return new Promise<GameReply>((resolve, reject) => {
      // A timeout closes the connection: replaying a TAKE/RITUAL could apply it twice.
      const timeout = setTimeout(() => this.fail(new Error("Game response timed out; command outcome is unknown")), timeoutMs);
      const abort = () => this.fail(new Error("Game command cancelled"));
      this.pending.set(requestId, { resolve, reject, cleanup: () => {
        clearTimeout(timeout);
        signal.removeEventListener("abort", abort);
      } });
      signal.addEventListener("abort", abort, { once: true });
      this.socket.write(frame);
    });
  }

  /** A cosmetic message: neither a refusal nor silence fails the connection. True when the server accepts it in time. */
  notify(type: number, payload: Record<string, unknown>, timeoutMs: number): Promise<boolean> {
    if (!this.connected || this.failure) return Promise.resolve(false);
    const requestId = this.nextRequestId++;
    return new Promise((resolve) => {
      const timeout = setTimeout(() => resolve(false), timeoutMs);
      // Kept after the timeout: a late reply must not be taken for the reply of a command.
      this.notices.set(requestId, (accepted) => {
        clearTimeout(timeout);
        resolve(accepted);
      });
      this.socket.write(encode(type, { ...payload, requestId }));
    });
  }

  /** The server requires `reason`, a free text that it writes in its log. */
  close(reason = "Client stopped"): void {
    if (this.connected && !this.failure) this.socket.write(encode(Message.DISCONNECT, { reason }));
    this.fail(new Error("Game connection stopped"));
  }

  private claimNotice(type: number, requestId: number | undefined): ((accepted: boolean) => void) | undefined {
    // A server that does not know a notice refuses it with a bare text. It reads frames in order, so this text is for
    // the oldest notice, unless the server has already answered one with its requestId.
    const id = requestId ?? (type === Response.KO && !this.noticeEchoed ? this.notices.keys().next().value : undefined);
    if (id === undefined) return undefined;
    const notice = this.notices.get(id);
    if (notice) {
      this.notices.delete(id);
      this.noticeEchoed ||= requestId !== undefined;
    }
    return notice;
  }

  private claim(requestId: number | undefined): Pending {
    if (requestId === undefined) {
      const only = this.pending.size === 1 ? [...this.pending][0] : undefined;
      if (!only) throw new Error("Server response without requestId; cannot correlate commands");
      this.pending.delete(only[0]);
      return only[1];
    }
    const pending = this.pending.get(requestId);
    if (!pending) throw new Error(`Server response for unknown request ${requestId}`);
    this.pending.delete(requestId);
    return pending;
  }

  private emit(payload: string): void {
    let event: unknown;
    try {
      event = JSON.parse(payload);
    } catch {
      return;
    }
    if (event && typeof event === "object" && !Array.isArray(event)) this.onEvent?.(event as GameEvent);
  }

  private fail(error: Error): void {
    if (this.failure) return;
    this.failure = error;
    this.connected = false;
    const pending = [...this.pending.values()];
    this.pending.clear();
    for (const entry of pending) {
      entry.cleanup();
      entry.reject(error);
    }
    const notices = [...this.notices.values()];
    this.notices.clear();
    for (const notice of notices) notice(false);
    this.socket.destroy();
    this.onDisconnect?.();
  }
}
