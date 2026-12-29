import { parseArgs } from "node:util";
import { resolve } from "node:path";
import { parseEffort, resolveModel, type Effort, type ModelInfo } from "./models.js";

export type Config = {
  help: boolean;
  provider: "codex" | "claude";
  auth: "api" | "chatgpt";
  host: string;
  port: number;
  model: string | undefined;
  claudeModel: ModelInfo | null;
  effort: Effort;
  verbose: boolean;
  maxDecisions: number;
  decisionTimeMs: number;
  logDirectory: string;
};

export function readConfig(args: string[], env: NodeJS.ProcessEnv): Config {
  const { values } = parseArgs({ args, options: {
    provider: { type: "string" }, auth: { type: "string" },
    host: { type: "string" }, port: { type: "string" }, model: { type: "string", short: "m" },
    effort: { type: "string" }, verbose: { type: "boolean", short: "v" },
    "max-decisions": { type: "string" }, "decision-time": { type: "string" }, "log-dir": { type: "string" }, help: { type: "boolean", short: "h" },
  } });
  const provider = values.provider ?? env.ZIOOP_PROVIDER ?? "codex";
  if (provider !== "codex" && provider !== "claude") throw new Error("provider must be codex or claude");
  if (values.auth && provider === "claude") throw new Error("--auth only applies to codex");
  const auth = provider === "codex" ? (values.auth ?? (env.CODEX_AUTH?.trim() || "api")) : "api";
  if (auth !== "api" && auth !== "chatgpt") throw new Error("auth must be api or chatgpt");
  function number(value: string, name: string, max: number): number {
    if (!/^\d+$/.test(value)) throw new Error(`${name} must be a positive integer`);
    const result = Number(value);
    if (!Number.isSafeInteger(result) || result < 1 || result > max) throw new Error(`${name} must be between 1 and ${max}`);
    return result;
  }
  const model = (values.model ?? (provider === "codex" ? env.CODEX_MODEL : env.CLAUDE_MODEL)?.trim()) || undefined;
  const decisionTime = values["decision-time"] ?? (env.ZIOOP_DECISION_TIME?.trim() || undefined);
  return {
    help: values.help ?? false,
    provider,
    auth,
    host: values.host ?? env.ZIOOP_HOST ?? "127.0.0.1",
    port: number(values.port ?? env.ZIOOP_PORT ?? "9090", "port", 65535),
    model,
    claudeModel: provider === "claude" ? resolveModel(model) : null,
    effort: parseEffort(values.effort ?? env.CLAUDE_EFFORT),
    verbose: values.verbose ?? false,
    maxDecisions: number(values["max-decisions"] ?? env.ZIOOP_MAX_DECISIONS ?? "100", "max-decisions", 10_000),
    decisionTimeMs: decisionTime === undefined ? 0 : number(decisionTime, "decision-time", 300) * 1000,
    logDirectory: resolve(values["log-dir"] ?? "runs"),
  };
}

export function redact(message: string, secret: string): string {
  return (secret ? message.split(secret).join("[REDACTED]") : message).replace(/sk-[A-Za-z0-9_-]{8,}/g, "[REDACTED]");
}
