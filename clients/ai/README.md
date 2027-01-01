# Codex and Claude agents for Zioop

Standalone TypeScript client using the official SDKs `@openai/codex-sdk` and
`@anthropic-ai/sdk` (Claude Messages API). Each agent connects to the existing TCP
server, harvests resources, starts its rituals and fights. The client is designed to
limit the number of tokens used per game.

## Installation and start

Requirements: Node.js 22.9 or later, npm, a running Zioop server and an API key from
the chosen provider: OpenAI for Codex, Anthropic for Claude.

```powershell
cd C:\Users\damie\CLionProjects\zioop\clients\ai
npm ci
npm run build
Copy-Item .env.example .env
```

Set the keys you need in `.env`, or in the environment of the process:

```dotenv
OPENAI_API_KEY=your_openai_key
ANTHROPIC_API_KEY=your_anthropic_key
```

The `.env` file is ignored by Git. The key only goes to the matching SDK, never into
the prompt or into the TCP messages sent to Zioop.

```powershell
npm run start:claude -- --model haiku --max-decisions 50 -v
npm run start:claude -- --model opus --effort medium
npm run start:codex -- --max-decisions 100
```

### Play with a ChatGPT subscription

Codex can use a ChatGPT subscription instead of an API key. Log in only once, the
command opens the browser:

```powershell
npm run login:codex
```

Then start the player:

```powershell
npm run start:chatgpt -- --max-decisions 50
```

The login is kept in `clients/ai/.codex/`, ignored by Git and separate from your
personal `~/.codex`. This folder gives access to the account: do not share it.
Games use the Codex limits of the subscription. With `CODEX_AUTH=chatgpt` in `.env`,
`npm run start:codex` uses the subscription too.

| Option | Effect |
|---|---|
| `--auth` | Codex: `api` (default) or `chatgpt`. Equivalent: `CODEX_AUTH`. |
| `--model`, `-m` | Claude: `haiku`, `sonnet`, `opus` (default) or `fable`, or a full `claude-*` identifier. Codex: model identifier. Equivalent: `CLAUDE_MODEL` / `CODEX_MODEL`. |
| `--effort` | Claude: `low` (default), `medium`, `high`, `xhigh` or `max`. The higher the effort, the more output tokens the thinking costs. Equivalent: `CLAUDE_EFFORT`. |
| `--max-decisions` | Maximum number of AI calls (100 by default). Each call produces a plan of several actions. |
| `--decision-time` | Fixed duration of each decision, from 1 to 300 seconds (none by default). Equivalent: `ZIOOP_DECISION_TIME`. |
| `-v`, `--verbose` | Prints the prompt sent, the server responses, the events and the tokens of each call. |

### Compare models

Without a fixed time, a fast model plays more actions and acts on fresher observations:
the game also measures its speed. With `--decision-time 10`, each decision lasts
10 seconds for every model:

```powershell
npm run start:claude -- --model haiku --decision-time 10
npm run start:claude -- --model sonnet --decision-time 10
```

A faster response waits for the end of the time. A slower response is played anyway and
counted in `decisionOverruns` (`session.json`): with many overruns, choose a longer time.
The fixed time evens out the pace, it does not make the observations fresher.

Aliases and prices used to estimate the costs (dollars per million tokens):

| Alias | Model | Input | Output | Cache read | Cache write |
|---|---|---|---|---|---|
| `haiku` | `claude-haiku-5-5` | 0.10 | 0.50 | 0.01 (estimated) | 0.125 |
| `sonnet` | `claude-sonnet-5-5` | 2 | 10 | 0.20 | 2.50 |
| `opus` | `claude-opus-5-5` | 4 | 20 | 0.20 | 5 |
| `fable` | `claude-fable-5-1` | 10 | 50 | 0.25 | 12.50 |

For `sonnet`, `opus` and `fable`, the client enables the automatic server-side fallback
(`fallbacks: "default"`): if the model refuses a request, the API replays it on another
model instead of failing.

## Token saving strategy

1. **No conversation history.** Each call is independent: the model only receives the
   rules of the game and a compact state (about 500 characters). The cost of a call
   stays constant during the whole game instead of growing.
2. **Memory written by the model.** The `memory` field (200 characters at most) is the
   only memory between two calls. The model writes its plan, the interesting areas and
   the threats there; the client sends it back on the next turn.
3. **Cached rules.** The system prompt is the same from one call to the next and marked
   with `cache_control`: after the first call, it is read from the cache at about 5% of
   the price (Opus) instead of the full rate.
4. **Plans of several actions.** The model returns up to 8 actions run one after the
   other. It is only called again if an action fails, if a `LOOK` shows a non-allied
   agent on its cell, if a message arrives, if a new attacker hits it, after a ritual
   or at the end of the plan. The next hits from the same attacker do not call the model
   again while the agent stays on its cell: a burst costs a single call.
5. **Automatic steps without AI.** After each move, the client does a `LOOK`, takes the
   resources useful for the next ritual (or for the next invocation with `RECRUIT`) and
   interrupts the plan if a `TAKE` is refused. Only the model decides to spend the
   inventory by starting `RITUAL`. The client then waits for the end of the ritual
   (`Ritual` event) without calling the model, and stops when it receives the `Died`
   event.
6. **Objective pursued without AI.** While the model thinks, the agent does not stand
   still: the client pursues the last chosen objective on its own, fighting included,
   and defends itself if it is attacked (see below).
   An empty plan moves forward by 8 cells, or hits up to 20 times, in a single call.
7. **Limited thinking.** The default `low` effort reduces the thinking tokens, which are
   billed as output tokens.

The end-of-game summary and `session.json` give the number of calls, the actions per
call, the tokens (input, cache read, cache written, output), the cache rate and the
estimated cost per call and per action.

## Plan returned by the model

```json
{ "objective": "HARVEST", "plan": [{ "action": "MOVE", "arg": "E" }, { "action": "MOVE", "arg": "E" }], "memory": "...", "why": "..." }
```

`objective` is what the agent does on its own during the next call, whatever the model:

| Objective | Effect |
|---|---|
| `EXPLORE` | visits the nearest unknown cells, then the oldest ones |
| `HARVEST` | goes to the nearest known resource missing for the next ritual, otherwise explores; stops when the ritual is possible |
| `RECRUIT` | like `HARVEST`, but for the next invocation, even at the maximum level; stops when it is possible |
| `FIGHT` | hits the attackable opponent on the cell while it is there, otherwise chases the nearest one seen recently, otherwise patrols; avoids higher levels, unless the level of the agent added to those of the allies on the opponent's cell reaches the opponent's level; drinks a water at 30% of its HP |
| `FLEE` | moves away from the opponents seen recently, up to 4 cells; drinks a water at 50% of its HP when away from them, at 30% with an opponent on the cell |
| `NONE` | stays in place (value used if the field is missing) |

`EXPLORE`, `HARVEST` and `RECRUIT` stop if a non-allied agent is on the cell or if the agent is hit;
`FIGHT` and `FLEE` continue. The first three go around the cells where an opponent was seen recently.

Survival reflex, while the model thinks with `EXPLORE`, `HARVEST`, `RECRUIT` or `NONE`:

- an opponent of a higher level on the cell, without enough allies: the agent moves away, up to 4 cells;
- another attacker: the agent hits back while the attacker is on the cell, without chasing it;
- it drinks a water at 30% of its HP;
- it never hits first: a peaceful neighbor can be a temporary ally.

If a new opponent arrives on the cell during the thinking, the received plan is dropped,
as after a flight (`dropped` in `history.jsonl`), and the model is called again with the new situation.
If it answered `FIGHT` or `FLEE`, the client applies this objective at once, without a new call.

The client stops invoking from 4 living agents (`MAX_TEAM`), to limit the paid calls; the server itself
has no limit. `SERVER_LEVEL_RULE` in `src/game.ts` must follow `World::attackRefusal`: `true` if the
server forbids hitting a higher level.

The plan starts from the position sent to the model: if the agent has moved since then, the client goes
directly to the cell targeted by the first `MOVE` actions. With `FIGHT` or `FLEE`, it then only keeps the
actions that can be done anywhere (`HEAL`, `RITUAL`, `INVOCATION`, `BROADCAST`...).

`plan` can be empty if `objective` is given: the client follows the objective, then calls the model again.
With `NONE`, it waits 5 seconds while looking around, or until the first event.

| Action | Argument |
|---|---|
| `MOVE`, `LOOK` | `N`, `S`, `E` or `W` |
| `TAKE` | `a` (apple), `c` (cake), `m` (meat) or `w` (magic water) |
| `ATTACK` | identifier of the targeted agent |
| `GIVE` | `id:resource`, for example `12:w` |
| `BROADCAST` | text of the message |
| `INVENTORY`, `RITUAL`, `HEAL`, `INVOCATION`, `STOP` | empty |

A `TAKE` without a resource (`taken: false`), an attack or a gift refused by its status
interrupt the plan, like a `KO` response, and the reason is given to the model.
After a refused `TAKE`, the client only forgets the resource if the server answers
`Resource not found`: a blocked resource or a ritual in progress keeps it in memory.

The client validates each action, adds the identifier of the acting agent and
translates the directions to the protocol (NORTH=0, SOUTH=90, EAST=180, WEST=270).
It never replays a command after a lost connection or a timeout.

## Several agents

Each agent of the team has its own decision loop: the first one is the agent of the
`HELLO`, then a new one starts for each successful `INVOCATION`. The loops run in
parallel on the same TCP connection and share the `--max-decisions` budget. Each agent
has its state, its memory and its events (sorted by `agentId`); its prompt gives the
exact position of its allies. The game stops when the server sends `Victory`, when all
the agents are dead, when one of them chooses `STOP` or when the budget is used up. The
`status` field of `session.json` is then `victory`, `died`, `stopped` or `decision_limit`.

Each request carries a `requestId` field (increasing integer) that the server must send
back in the `OK` or `KO` response: the responses can then arrive out of order. A response
without `requestId` is only accepted if there is a single pending command.

## Thinking indicator

Before each call to the model, then at its end whatever the outcome (response, error,
timeout, death, victory, stop), the client sends the `THINKING` message (type 16) for the
agent concerned, which the GUI shows above the monster:

```json
{"agentID": 12, "thinking": true, "requestId": 5}
```

It is only visual: the client does not wait for the response, a refusal or a silence does
not delay any decision, and nothing goes into the history or the prompt. Right after
`HELLO`, a first message (`thinking: false`) checks that the server knows it. If the server
refuses it, or does not answer within 1 second, the client stops sending it on this
connection. A refusal without `requestId` from an older server is attributed to this
message, never to a command in progress.

## Journal

Each game creates a `runs/<provider-date-identifier>/` folder that contains:

- `history.jsonl`: actions, plans, real `OK`/`KO` responses, tokens and latency of each call;
- `session.json`: status, model, effort, decision time, final state and cost metrics.

```powershell
npm run history -- --file runs/<session>/history.jsonl --last 20
```

## Tests

```powershell
npm test
```

The tests use a simulated TCP server and deterministic decisions: they do not use any API
credit. They check the protocol, the plans, the objectives, the automatic steps, the
rituals by event, the death of the agent, the construction of the Claude requests (cache,
effort, structured output, fallback) and the cost calculation.
