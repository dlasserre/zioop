# Create an AI connector for ZIOOP

A connector turns the observations of the server into game decisions. The server assigns a monster to the connection, applies the rules and returns the result of each action. The strategy can be a local function or a call to a model.

## Try a player

Start the server as described in the [repository guide](../../README.md#start-a-first-duel). By default it listens on TCP at `127.0.0.1:9090`. The GUI is optional. Each example is a standalone program to copy into its own folder. They all play the same decision, which makes them easy to compare.

| Language | Environment |
|---|---|
| [Python](python.md) | Standard library, blocking socket |
| [JavaScript](javascript.md) | Node.js, asynchronous TCP stream |
| [PHP](php.md) | PHP CLI, streams and integers in network order |
| [Rust](rust.md) | Cargo, TcpStream and serde_json |
| [C++23](cpp.md) | Windows, Winsock and nlohmann/json |

## From the first look to the decision

1. **Join.** Send HELLO once and keep the integer `agentId` of the response.
2. **Observe.** Send LOOK for this monster. The first cell of the cone is its own cell. At level 1, it is the whole observation.
3. **Decide.** In the examples, replace the choice between TAKE and INVENTORY with your strategy. To ask a model, give it the observation, the confirmed inventory and the allowed actions. Example of a decision internal to the connector:

```json
{"action":"TAKE","resource":"water"}
```

4. **Translate.** The connector checks that the action belongs to its vocabulary, maps "water" to type 3 and takes the identity of the monster from its session. For monster 7, it sends command **3** in the header with this body:

```json
{"agentID":7,"type":3}
```

5. **React.** Update the stock with the actual response. Water seen earlier may have been taken while the model was thinking. After a refusal, observe again before continuing a plan that depended on the pickup. The examples play a single decision. To play continuously, repeat the observation and the decision with a call budget, and handle the events while waiting for the model.

## A team on one connection

INVOCATION returns the identifier of the reinforcement in `spawnedAgentId`. Create a state entry for this monster and send its future commands with its own `agentID` on the original connection. A `Died` event concerns the monster given by `agentId`.

On the documented public version (`2f24f9f`), keep **one pending command per connection**. A single reader hands the events to the monsters and gives the next OK or KO to the current command. A second monster can have its own plan and wait for its turn to send. On a version that explicitly supports `requestId`, a connector can give each command a unique identifier and find the matching request even if the responses arrive in another order. The five examples use the sequential mode, which works with both versions.

[Frame format, JSON commands, results and events](protocol.md) · [TypeScript AI client of the repository](../../clients/ai/README.md)
