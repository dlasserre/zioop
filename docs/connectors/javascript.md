# A first ZIOOP player in JavaScript

[Connector guide](README.md) · [Protocol reference](protocol.md)

This player joins the local server, looks north and decides from the first observed cell, the one of its monster. If it sees magic water there, it tries to pick it up. Otherwise, it reads its inventory. It prints the response, then leaves the session. This local decision lets you try the connector without an API key.

## Prepare the example

Node.js 22+ with its built-in TCP module. The `.mjs` extension enables ECMAScript modules. Start the [game server](../../README.md#start-a-first-duel), save the program in `agent.mjs`, then run:

```sh
node agent.mjs
```

## Program

```javascript
import net from "node:net";
import { once } from "node:events";

const socket = net.createConnection({ host: "127.0.0.1", port: 9090 });
await once(socket, "connect");
const chunks = socket[Symbol.asyncIterator]();
let buffer = Buffer.alloc(0);

async function readExact(size) {
  while (buffer.length < size) {
    const { value, done } = await chunks.next();
    if (done) throw new Error("Connection closed");
    buffer = Buffer.concat([buffer, value]);
  }
  const bytes = buffer.subarray(0, size);
  buffer = buffer.subarray(size);
  return bytes;
}

function send(kind, body) {
  const data = Buffer.from(JSON.stringify(body), "utf8");
  if (data.length > 4096) throw new Error("Request too large");
  const header = Buffer.alloc(6);
  header.writeUInt16BE(kind, 0);
  header.writeUInt32BE(data.length, 2);
  socket.write(Buffer.concat([header, data]));
}

async function ask(kind, body) {
  send(kind, body);
  for (;;) {
    const header = await readExact(6);
    const reply = header.readUInt16BE(0);
    const size = header.readUInt32BE(2);
    if (size > 1024 * 1024) throw new Error("Response too large");
    const result = JSON.parse((await readExact(size)).toString("utf8"));
    if (reply === 5) { console.log("Event", result); continue; }
    if (reply !== 0) throw new Error(JSON.stringify(result));
    return result;
  }
}

try {
  const { agentId } = await ask(0, {});
  const actor = { agentID: agentId };
  const { cells } = await ask(2, { ...actor, direction: 0 });
  const water = cells[0].resources.some(item => item.type === 3);
  console.log(water ? await ask(3, { ...actor, type: 3 }) : await ask(7, actor));
  send(9, {});
  socket.end();
} catch (error) {
  socket.destroy();
  throw error;
}
```

A successful pickup prints `taken` and the stock in `inventory.resources`. The response to INVENTORY directly contains `resources`, possibly empty. A KO ends this demonstration. In a continuous game loop, use its reason and a new observation to choose the next action.
