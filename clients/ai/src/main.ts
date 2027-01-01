import { randomUUID } from "node:crypto";
import { mkdir } from "node:fs/promises";
import { join } from "node:path";
import { createCodexBrain } from "./brain.js";
import { createClaudeBrain } from "./claude-brain.js";
import { CHATGPT_HOME, isLoggedIn } from "./codex-login.js";
import { runAgent } from "./agent.js";
import { readConfig, redact } from "./config.js";
import { MODEL_ALIASES } from "./models.js";
import { Journal } from "./history.js";
import { GameConnection } from "./protocol.js";

let apiKey = "";
const stop = new AbortController();
const connection = new GameConnection();
let userInterrupted = false;
const interrupt = () => { userInterrupted = true; stop.abort(new Error("Stop requested")); connection.close(); };
process.once("SIGINT", interrupt);
process.once("SIGTERM", interrupt);

try {
  const config = readConfig(process.argv.slice(2), process.env);
  const keyVariable = config.provider === "codex" ? "OPENAI_API_KEY" : "ANTHROPIC_API_KEY";
  const subscription = config.auth === "chatgpt";
  apiKey = subscription ? "" : (config.provider === "codex" ? (process.env.OPENAI_API_KEY?.trim() || process.env.CODEX_API_KEY) : process.env.ANTHROPIC_API_KEY)?.trim() ?? "";
  if (config.help) {
    console.log(`Zioop agents with the Codex and Claude SDKs

Codex: OPENAI_API_KEY; Claude: ANTHROPIC_API_KEY.
Keys come from the environment or .env.
ChatGPT subscription without an API key: npm run login:codex once, then --auth chatgpt.

npm start -- [--provider codex|claude] [--host 127.0.0.1] [--port 9090]
             [--auth api|chatgpt] [--model ${MODEL_ALIASES.join("|")}|ID] [--effort low|medium|high|xhigh|max]
             [--max-decisions 100] [--decision-time seconds] [--log-dir runs] [-v]

--model  Claude: alias or full identifier (default opus). Codex: model identifier.
--auth   Codex: api (default, OpenAI key) or chatgpt (subscription).
--effort Claude: thinking depth (default low, the cheapest).
--max-decisions maximum number of AI calls (each call produces a plan of several actions).
--decision-time fixed duration of each decision, from 1 to 300 s (default: none). A faster answer
         waits for the end of the delay; a slower answer is played and counted as an overrun.
-v       shows the prompt sent, the server responses and the tokens per call.

Shortcuts: npm run start:codex / npm run start:chatgpt / npm run start:claude
Ctrl+C stops the client. A new connection creates a new agent.`);
  } else {
    if (subscription) {
      if (!isLoggedIn()) throw new Error("No ChatGPT login. Run this first: npm run login:codex");
    } else if (!apiKey) throw new Error(`${keyVariable} is missing. Set it in your environment or in clients/ai/.env (ignored by Git).`);
    const runDirectory = join(config.logDirectory, `${config.provider}-${new Date().toISOString().replaceAll(":", "-")}-${randomUUID().slice(0, 8)}`);
    await mkdir(runDirectory, { recursive: true });
    const brain = config.claudeModel ? createClaudeBrain(apiKey, config.claudeModel, config.effort) : await createCodexBrain(
      subscription ? { method: "chatgpt", home: CHATGPT_HOME } : { method: "api", apiKey }, runDirectory, config.model);
    const journal = new Journal(join(runDirectory, "history.jsonl"));
    await connection.connect(config.host, config.port, stop.signal);
    connection.onDisconnect = () => stop.abort(new Error("Game connection closed"));
    console.log(`History: ${journal.path}`);
    await runAgent({ connection, brain, journal, runDirectory, maxDecisions: config.maxDecisions, decisionTimeMs: config.decisionTimeMs, signal: stop.signal, verbose: config.verbose,
      log: (line) => console.log(redact(line, apiKey)) });
  }
} catch (error) {
  console.error(redact(error instanceof Error ? error.message : String(error), apiKey));
  process.exitCode = userInterrupted ? 130 : 1;
} finally {
  connection.onDisconnect = undefined;
  connection.close();
  process.off("SIGINT", interrupt);
  process.off("SIGTERM", interrupt);
}
