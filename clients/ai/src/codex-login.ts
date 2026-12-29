import { spawnSync } from "node:child_process";
import { mkdirSync } from "node:fs";
import { createRequire } from "node:module";
import { dirname, join } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";
import { runtimeEnvironment } from "./brain.js";

// Dedicated Codex home (clients/ai/.codex): the ChatGPT login survives between games
// without inheriting the settings, plugins and MCP servers of the personal ~/.codex.
export const CHATGPT_HOME = join(dirname(fileURLToPath(import.meta.url)), "..", "..", ".codex");

function codexLogin(args: string[], home: string, stdio: "inherit" | "ignore"): boolean {
  mkdirSync(home, { recursive: true });
  const cli = createRequire(import.meta.url).resolve("@openai/codex/bin/codex.js");
  const result = spawnSync(process.execPath, [
    cli, "-c", 'forced_login_method="chatgpt"', "-c", 'cli_auth_credentials_store="file"', "login", ...args,
  ], { env: { ...runtimeEnvironment(process.env), CODEX_HOME: home }, stdio });
  if (result.error) throw result.error;
  return result.status === 0;
}

export function isLoggedIn(home = CHATGPT_HOME): boolean {
  return codexLogin(["status"], home, "ignore");
}

if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) {
  if (!codexLogin(process.argv.slice(2), CHATGPT_HOME, "inherit")) process.exitCode = 1;
}
