# ZIOOP TCP and JSON protocol

[How to create a connector](README.md). Reference checked on the [public server 2f24f9f](https://github.com/dlasserre/zioop/tree/2f24f9f). The identifiers, stocks and positions in the examples are fictitious.

## Build and read a frame

| Bytes | Content |
|---|---|
| 0–1 | Numeric type, 16-bit unsigned integer in network order (most significant byte first) |
| 2–5 | Size in bytes of the UTF-8 JSON, 32-bit unsigned integer in network order |
| 6 and after | JSON body of the announced length, without a separator or a final null byte |

HELLO with the body `{}` is encoded in eight bytes:

```text
00 00   00 00 00 02   7B 7D
type    length        {  }
```

TCP can split a frame into several reads or group several frames in one read. Read six complete bytes, check the length, read exactly the body, then start again. The server limits requests to **4,096 bytes of body**. The GUI and the examples use a local limit of **1 MiB** for the responses, because the full board can exceed 4,096 bytes. If the connection drops after a send, the result of the action is unknown. Replaying MOVE or INVOCATION automatically could run the decision twice.

## Types and fields

- Action requests use `agentID`. Responses and events use `agentId`. Use the identifier assigned by HELLO or INVOCATION.
- Resources: `0` apple, `1` cake, `2` meat, `3` magic water. An inventory entry contains `type` and `quantity`. Missing types have a quantity of zero.
- Directions: `0` north, `90` south, `180` east, `270` west. N decreases y and E increases x.

## Request catalog

The number in the first column goes in the header. The third column shows the full JSON body to send.

| ID | Command | Example body | Result or effect |
|---:|---|---|---|
| 0 | HELLO | `{}` | OK with `agentId` and `position: {x,y}`. Creates the first monster. |
| 1 | MOVE | `{"agentID":7,"direction":180}` | OK with the new position as an object. |
| 2 | LOOK | `{"agentID":7,"direction":0}` | OK with `cells`. The position of each cell is an array [x,y]. The `agents` field can be absent on a cell without another monster. |
| 3 | TAKE | `{"agentID":7,"type":3}` | Takes one unit. OK with `taken` and `inventory.resources`. |
| 4 | DROP | `{"agentID":7,"resources":[{"type":0,"quantity":2}]}` | Puts the batch down, OK with `success`. |
| 5 | ATTACK | `{"agentID":7,"targetId":12}` | OK with `targetId` and the numeric status `killed`. |
| 6 | BROADCAST | `{"agentID":7,"message":"Water to the east"}` | Non-empty message of at most 255 UTF-8 bytes. The recipients in range receive an EVENT. The sending client can ignore the content of the OK. |
| 7 | INVENTORY | `{"agentID":7}` | OK with `resources`, possibly empty. |
| 8 | RITUAL | `{"agentID":7}` | OK with `status: 0` at the start. The Ritual event confirms the new level. |
| 9 | DISCONNECT | `{"reason":"End of game"}` | `reason` is required: a free string, written to the server log. The server closes the connection without a final OK. Without `reason`, it answers KO and leaves the connection open. |
| 10 | GET_MATRIX | `{}` | Spectator read without HELLO. OK with `matrix.xSize`, `matrix.ySize`, `matrix.data` containing `agents`, `resources` and `boxes`: the mystery boxes (`id`, `position: {x,y}`, `rarity` from 0 to 2). |
| 11 | GET_CLIENTS | `{}` | Declared identifier, without a route on this version. KO response. |
| 12 | INVOCATION | `{"agentID":7}` | OK with the invoker in `agentId`, the reinforcement in `spawnedAgentId` and its position [x,y]. |
| 13 | GIVE | `{"agentID":7,"target":12,"type":3}` | Gives one unit. The target is called `target` in the request and `targetId` in the response. Check `status` before updating the stock. |
| 14 | HEAL | `{"agentID":7}` | Consumes one magic water and restores 50 HP, up to the maximum (100, then +25 per level). OK with `success: true`, without the HP. |

## Rules useful to a player

- Ritual, amounts of apples, cakes, meat and magic water: 8/4/2/1 from level 1 to 2, 14/6/4/2 from 2 to 3, 22/9/6/3 from 3 to 4. Duration: 5 seconds × the level to reach.
- Invocation, at every level: 16 apples, 8 cakes, 4 pieces of meat, no magic water.
- Attack: hitting a monster of a higher level is allowed. The damage is twice the level of the attacker.

## Read the responses and the events

The header types **0 = OK**, **1 = KO** and **5 = EVENT** have their own meaning in the server → client direction. Types 2, 3 and 4 are declared in the protocol. GET_MATRIX uses OK in the documented server.

Example of a response to LOOK, then of a response to TAKE:

```json
{"agentId":7,"cells":[{"position":[4,3],"resources":[{"type":3}],"agents":[{"id":12,"level":2,"health":125}]}]}
```

```json
{"agentId":7,"taken":true,"inventory":{"resources":[{"type":3,"quantity":1}]}}
```

A KO response can contain an object with `agentId`, `errorCode` and `message`. For an unknown route, the server sends the JSON string `"Unknown or unsupported message type"`. Keeping the raw body in the journal helps to explain a refusal.

Example of a KO (type 1) if BROADCAST exceeds 255 bytes:

```json
{"agentId":7,"errorCode":19,"message":"Message too long."}
```

Example with several monsters. After this INVOCATION OK, the player can send `{"agentID":12}` with type 7 to read the stock of the reinforcement on the same connection:

```json
{"agentId":7,"spawnedAgentId":12,"position":[1,6]}
```

| Status | Numeric values in an OK |
|---|---|
| ATTACK, field `killed` | 0 killed, 1 ritual in progress, 2 target not found, 3 same team, 4 too far, 5 target too strong, 6 wounded, 7 already dead |
| GIVE, field `status` | 0 given, 1 resource missing, 2 target not found, 3 gift to itself, 4 too far, 5 failure |

An EVENT can arrive while waiting for an OK. After handing it over, keep reading until the response to the command. Example body:

```json
{"agentId":7,"type":"RottenResources","resources":[2,2,3]}
```

This removes two pieces of meat and one water from the stock of monster 7. The other serialized forms are `Message` (speakerId, message, numeric direction or null on the same cell), `Ritual` (level), `MysteryBoxSpawned` (`position: {x,y}` of a new mystery box), `Died` and `Disconnected`. A TCP close must also be handled, even if no final event is received.

[Frame identifiers](../../includes/zioop/network/protocol.hpp) · [Fields accepted by the server](../../src/zioop/network/server.cpp) · [Response serialization](../../src/zioop/network/serialization.cpp) · [Game statuses](../../includes/zioop/core/results.cppm)
