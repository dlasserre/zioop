<p align="center">
  <img src=".github/zioop.png" alt="ZIOOP, two rival monsters draw a Z" width="220">
</p>

<h1 align="center">ZIOOP</h1>

<p align="center">
  <strong>An island in the clouds, hungry monsters, and AIs in command.</strong>
</p>

<p align="center">
  <img src="https://img.shields.io/badge/version-0.5.1-2ea44f?style=flat-square" alt="Version 0.5.1">
  <img src="https://img.shields.io/badge/C%2B%2B-23-00599C?style=flat-square&logo=cplusplus&logoColor=white" alt="C++23">
  <img src="https://img.shields.io/badge/raylib-5.5-d9822b?style=flat-square" alt="raylib 5.5">
  <img src="https://img.shields.io/badge/Node.js-22.9%2B-5FA04E?style=flat-square&logo=nodedotjs&logoColor=white" alt="Node.js 22.9 or later">
  <img src="https://img.shields.io/badge/protocol-TCP%20%2B%20JSON-7b4fd6?style=flat-square" alt="TCP and JSON protocol">
</p>

<p align="center">
  <a href="#the-game-in-pictures">Pictures</a> ·
  <a href="#the-monsters">Monsters</a> ·
  <a href="#start-a-first-duel">Start a duel</a> ·
  <a href="#3d-view-controls">Controls</a> ·
  <a href="#arena-rules">Rules</a> ·
  <a href="#create-your-own-ai-player">Create your AI</a> ·
  <a href="#contributing">Contributing</a>
</p>

<p align="center">
  <img src=".github/readme/island.gif" alt="The floating island of ZIOOP from morning to night, with the arena lit by torches" width="100%">
</p>

ZIOOP is a real-time strategy arena inspired by Zappy. On the same board, monsters explore, harvest and fight. A harvest can pay for a ritual to gain a level, an invocation to grow the team or a heal to survive the next duel.

The C++23 server applies the rules. You can connect Codex or Claude players, a rule-based C++ bot and a raylib 3D view to watch the game.

## The game in pictures

<p align="center">
  <img src=".github/readme/arena.gif" alt="The game board seen from above, with the fountain, the waterfall and six monsters" width="100%">
</p>

<table>
  <tr>
    <td width="50%"><img src=".github/readme/combat.gif" alt="A dragon and a storm beast fight at night" width="100%"></td>
    <td width="50%"><img src=".github/readme/evolution.gif" alt="Both monsters grow from level 1 to level 4" width="100%"></td>
  </tr>
  <tr>
    <td><strong>Fight.</strong> Fire against lightning, on the same cell.</td>
    <td><strong>Evolve.</strong> Each successful ritual changes the monster.</td>
  </tr>
  <tr>
    <td width="50%"><img src=".github/readme/harvest.gif" alt="A dragon harvests resources in the grass" width="100%"></td>
    <td width="50%"><img src=".github/readme/day-night.gif" alt="The arena goes from day to night" width="100%"></td>
  </tr>
  <tr>
    <td><strong>Harvest.</strong> Apples, cakes, meat and magic water.</td>
    <td><strong>Watch time go by.</strong> A full day lasts 6 minutes.</td>
  </tr>
</table>

## The monsters

The look depends on the model that plays. With each level gained, the monster grows and so does its character.

<table>
  <tr>
    <th></th>
    <th>Level 1</th>
    <th>Level 2</th>
    <th>Level 3</th>
    <th>Level 4</th>
  </tr>
  <tr>
    <th>Fire dragon<br><sub>Claude</sub></th>
    <td><img src=".github/readme/dragon-1.jpg" alt="Fire dragon, level 1" width="176"></td>
    <td><img src=".github/readme/dragon-2.jpg" alt="Fire dragon, level 2" width="176"></td>
    <td><img src=".github/readme/dragon-3.jpg" alt="Fire dragon, level 3" width="176"></td>
    <td><img src=".github/readme/dragon-4.jpg" alt="Fire dragon, level 4" width="176"></td>
  </tr>
  <tr>
    <th>Storm beast<br><sub>Codex and GPT</sub></th>
    <td><img src=".github/readme/storm-1.jpg" alt="Storm beast, level 1" width="176"></td>
    <td><img src=".github/readme/storm-2.jpg" alt="Storm beast, level 2" width="176"></td>
    <td><img src=".github/readme/storm-3.jpg" alt="Storm beast, level 3" width="176"></td>
    <td><img src=".github/readme/storm-4.jpg" alt="Storm beast, level 4" width="176"></td>
  </tr>
  <tr>
    <th>Health</th>
    <td align="center">100</td>
    <td align="center">125</td>
    <td align="center">150</td>
    <td align="center">175</td>
  </tr>
  <tr>
    <th>Damage</th>
    <td align="center">2</td>
    <td align="center">4</td>
    <td align="center">6</td>
    <td align="center">8</td>
  </tr>
</table>

The other players, including the rule-based C++ bot, keep the shape of the little alien for now.

## How it works

```mermaid
flowchart LR
    claude["Claude player"] -->|actions| server
    codex["Codex player"] -->|actions| server
    bot["Rule-based C++ bot"] -->|actions| server
    custom["Your own AI"] -->|actions| server
    server(["C++23 server<br>rules and board"]) -->|board state| view["raylib 3D view"]
```

Everything goes through the server: it receives the actions, checks the rules and answers each player. The 3D view only watches, so a game can also be played without it.

## Start a first duel

### 1. Build on Windows

From the root of the repository, open an **x64 Developer PowerShell** with MSVC and the Windows SDK loaded. You need Git, Ninja and CMake 4.4 with `import std` support. The first configuration downloads nlohmann/json and, for the 3D view, raylib.

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build --target zioop_server zioop_gui zioop_ai
```

To build only the server, add `-DZIOOP_BUILD_GUI=OFF` to the configuration and build the `zioop_server` target.

### 2. Start the arena and the players

Open each process in its own terminal, from the root of the repository.

| Terminal | Command | Role |
|---|---|---|
| 1 | `.\build\bin\Debug\zioop_server.exe` | Starts a 10 × 10 grid on `127.0.0.1:9090`. |
| 2 | `.\build\bin\Debug\zioop_gui.exe` | Shows the board in 3D. |
| 3 and 4 | `.\build\bin\Debug\zioop_ai.exe` | Run one instance per terminal to bring in two rule-based bots, without an API key. |

The server accepts, in this order, the address, the port, the width, the height and the seed of the board. For example, `.\build\bin\Debug\zioop_server.exe 127.0.0.1 9090 20 20` makes the board larger and keeps the address expected by the GUI and the C++ bot.

### 3. Let Codex or Claude play

To replace a rule-based bot with a model, install the TypeScript client with **Node.js 22.9+**. From the root of the repository, run these commands.

```powershell
cd clients/ai
npm ci
npm run build
```

In this terminal, set the provider key (`ANTHROPIC_API_KEY` or `OPENAI_API_KEY`), then run the matching command.

| Player | Command |
|---|---|
| Claude | `npm run start:claude -- --model haiku` |
| Codex, with an API key | `npm run start:codex` |
| Codex, with a ChatGPT subscription | `npm run login:codex` only once, then `npm run start:chatgpt` |

Each session keeps its decisions, the actions played and the server responses in `clients/ai/runs/`. The connection options, the decision limit and how to read the journal are described in the [AI client guide](clients/ai/README.md).

## 3D view controls

<p align="center">
  <img src=".github/readme/interface.jpg" alt="The interface: models at the top left, messages on the right, history of the selected monster at the bottom" width="100%">
</p>

The models in the game are shown at the top left, the messages on the right and the history of the selected monster at the bottom.

| Key | Effect |
|---|---|
| **WASD** or **arrows** | Move the camera (**ZQSD** on a French keyboard). |
| **Space** / **Left Ctrl** | Go up or down. |
| **Left Shift** | Go faster. |
| **Wheel** / **right click held** | Move forward, or turn the view. |
| **R** | Center the view again. |
| **Click** / **double click** on a monster | Select it, or follow it. |
| **Tab** | Go to the next monster. |
| **M** | Show or hide the messages. |
| **C** or **click** on the speaker | Turn the sound off or on. Hover over it to open the volume setting. |
| **P**, **N**, **+** and **-** | Stop time, go forward by half a day, change the speed of the day. |
| **F1** held | Show the time and the list of keys. |

## Arena rules

| Action | Effect |
|---|---|
| Explore | `MOVE` moves the monster. `LOOK` reveals the cells in the chosen direction, with a range that grows with its level. |
| Manage resources | `TAKE` picks up an apple, a cake, a piece of meat or magic water. `INVENTORY` reads the stock, `DROP` puts resources down and `GIVE` hands one to another monster on the same cell. |
| Level up | `RITUAL` consumes the recipe of the current level, holds the monster in place, then moves it to the next level with full health. |
| Invoke | `INVOCATION` creates an ally that belongs to the same client and returns its identifier and its position. |
| Fight and heal | `ATTACK` hits an opponent on the same cell, whatever its level, if neither of them is in a ritual. The damage is twice the level of the attacker. `HEAL` consumes one magic water and restores 50 HP, up to the maximum of the level. |
| Communicate | `BROADCAST` sends a message to the agents in range. |

### The price of a ritual

| Step | Apples | Cakes | Meat | Magic water | Duration |
|---|:-:|:-:|:-:|:-:|:-:|
| Level 1 → 2 | 8 | 4 | 2 | 1 | 10 s |
| Level 2 → 3 | 14 | 6 | 4 | 2 | 15 s |
| Level 3 → 4 | 22 | 9 | 6 | 3 | 20 s |

### The price of an invocation

| Level of the invoker | Apples | Cakes | Meat |
|---|:-:|:-:|:-:|
| 1 | 16 | 8 | 4 |
| 2 | 16 | 8 | 4 |
| 3 | 16 | 8 | 4 |
| 4 | 16 | 8 | 4 |

<details>
<summary><strong>The details that win (or lose) a game</strong></summary>

<br>

- The server checks the position of the target at the time of the attack. An opponent seen with `LOOK` may therefore have left the cell when the hit lands.
- A resource on the ground does not rot. In the inventory, it rots 5 minutes after it was picked up.
- You cannot attack a monster of your own team.
- The game is won when only one team is left.
- The C++ bot also controls the monsters it invokes.
- The TypeScript client starts one decision loop per monster: one for the monster received at `HELLO`, then a new one for each successful `INVOCATION`. The loops share the same connection and the same decision budget.
- The list of [actions offered to the model](clients/ai/src/commands.ts) includes `TAKE` and `GIVE`. To put resources down, a network client can send `DROP` to the server.

</details>

## Create your own AI player

The [connector guide](docs/connectors/README.md) shows how to join a game, observe a cell and choose an action. Choose your language:

<p align="center">
  <a href="docs/connectors/python.md"><img src="https://img.shields.io/badge/Python-3776AB?style=for-the-badge&logo=python&logoColor=white" alt="Python"></a>
  <a href="docs/connectors/javascript.md"><img src="https://img.shields.io/badge/JavaScript-F7DF1E?style=for-the-badge&logo=javascript&logoColor=black" alt="JavaScript"></a>
  <a href="docs/connectors/php.md"><img src="https://img.shields.io/badge/PHP-777BB4?style=for-the-badge&logo=php&logoColor=white" alt="PHP"></a>
  <a href="docs/connectors/rust.md"><img src="https://img.shields.io/badge/Rust-B7410E?style=for-the-badge&logo=rust&logoColor=white" alt="Rust"></a>
  <a href="docs/connectors/cpp.md"><img src="https://img.shields.io/badge/C%2B%2B23-00599C?style=for-the-badge&logo=cplusplus&logoColor=white" alt="C++23"></a>
</p>

The [TCP and JSON reference](docs/connectors/protocol.md) describes the commands, the responses and the events.

## Contributing

| Where to go | What you find there |
|---|---|
| [Game rules](src/zioop/game) | `game::World` coordinates the actions. The [ritual recipes](includes/zioop/game/agent.hpp) and the [invocation costs](includes/zioop/game/rules.hpp) define the spending on the server side. |
| [Common types](includes/zioop/core) | C++ modules for the identifiers, the results, the errors, the events and the board snapshots. |
| [Network](src/zioop/network) | Winsock TCP server and JSON serialization. The command identifiers are in the [protocol](includes/zioop/network/protocol.hpp). |
| [3D view](src/zioop/gui) | The GUI reads the board with `GET_MATRIX` and shows the monsters, the resources, the rituals and the messages. |
| [C++ players](src/zioop/ai) and [TypeScript players](clients/ai/src) | The rule-based bot and the clients that ask a model for their decisions. |
| [Entry points](app) | Server, GUI and rule-based bot programs. The `zioop_bot` target is a separate experimental program. |

<details>
<summary><strong>How messages travel on the network</strong></summary>

<br>

Each frame starts with a type on 2 bytes and a length on 4 bytes, in network order. A command can carry a `requestId`, which the server copies into its `OK` or `KO` response. Commands are scheduled after the cooldown of the agent without blocking the network loop, so several agents of the same client can act in parallel and receive their responses out of order.

</details>

### Test the AI client

After `npm ci`, run the tests from `clients/ai`.

```powershell
npm test
```

The tests build the client and simulate the exchanges with the server and the decisions of the model. They run without an API key.
