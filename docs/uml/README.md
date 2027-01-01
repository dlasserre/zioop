# Zioop UML for StarUML

Open [zioop.mdj](zioop.mdj) in **StarUML** (`File > Open`). The file is a native StarUML project: classes, attributes, operations and relations can be edited in it. It contains five diagrams:

1. Overview
2. C++ engine
3. C++ network
4. C++ GUI and bots
5. TypeScript AI client

The model reflects the working files of September 24, 2026, local changes included. It therefore predates the current split of the GUI into folders. The methods show their names and return types; some signature details are shortened to keep the diagrams readable. In the TypeScript client, the elements with a `module` stereotype represent files of functions; the `type` stereotypes represent TypeScript types.

`network::Client` is declared, but its `.cpp` has no implementation yet. `ai::Test` matches old code, not included in `ZIOOP_AI_SOURCES`. `ai::Claude` is the rule-based C++ bot; the integration of the Claude SDK is in `clients/ai`.

`Server` owns the `Connection` objects. Each accepted connection carries its `clientId`, assigned by the server and used to check which client owns an agent. `ClientSession`, which only contained this identifier, was removed. The `agentId` is distinct from the `clientId`: a client can own several agents.

The clients do not depend on the `Server` class. The arrows to it were removed: they confused a TCP exchange at run time with a code dependency. The GUI and the C++ bot use the `zioop_protocol` library, isolated from the server implementation; their executables no longer link `zioop_network` or `zioop_core`. The bot only shares the `core::Direction` enum defined in `Types.hpp`. The TypeScript client implements the same frame format in `clients/ai/src/protocol.ts`. The server is still needed to play the online game and to provide the official state of the game.

The file can be generated again with:

```powershell
node docs/uml/generate-staruml.cjs
```

Validation: the original `.mdj` project was loaded by the StarUML CLI, which exported its five diagrams to SVG and PNG. The check images were removed afterwards; the file to open is `zioop.mdj`.

Documentation: [managing StarUML projects](https://docs.staruml.io/user-guide/managing-project), [command line interface](https://docs.staruml.io/v5/user-guide/cli-command-line-interface).
