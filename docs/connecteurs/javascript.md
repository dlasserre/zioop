# Un premier joueur ZIOOP en JavaScript

[Guide des connecteurs](README.md) · [Référence du protocole](protocole.md)

Ce joueur rejoint le serveur local, regarde au nord et décide à partir de la première case observée, celle de son monstre. S’il y voit une eau magique, il tente de la ramasser. Sinon, il consulte son inventaire. Il affiche la réponse puis quitte la session. Cette décision locale permet d’essayer le connecteur sans clé API.

## Préparer l’exemple

Node.js 22+ avec son module TCP intégré. L’extension `.mjs` active les modules ECMAScript. Démarrer le [serveur de jeu](../../README.md#lancer-un-premier-duel), enregistrer le programme dans `agent.mjs` puis exécuter :

```sh
node agent.mjs
```

## Programme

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
    if (done) throw new Error("Connexion fermée");
    buffer = Buffer.concat([buffer, value]);
  }
  const bytes = buffer.subarray(0, size);
  buffer = buffer.subarray(size);
  return bytes;
}

function send(kind, body) {
  const data = Buffer.from(JSON.stringify(body), "utf8");
  if (data.length > 4096) throw new Error("Requête trop grande");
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
    if (size > 1024 * 1024) throw new Error("Réponse trop grande");
    const result = JSON.parse((await readExact(size)).toString("utf8"));
    if (reply === 5) { console.log("Événement", result); continue; }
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

Un ramassage réussi affiche `taken` et le stock dans `inventory.resources`. La réponse à INVENTORY contient directement `resources`, éventuellement vide. Un KO termine cette démonstration. Dans une boucle de jeu continue, utiliser son motif et une nouvelle observation pour choisir la prochaine action.
