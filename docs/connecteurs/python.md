# Un premier joueur ZIOOP en Python

[Guide des connecteurs](README.md) · [Référence du protocole](protocole.md)

Ce joueur rejoint le serveur local, regarde au nord et décide à partir de la première case observée, celle de son monstre. S’il y voit une eau magique, il tente de la ramasser. Sinon, il consulte son inventaire. Il affiche la réponse puis quitte la session. Cette décision locale permet d’essayer le connecteur sans clé API.

## Préparer l’exemple

Python 3.8+ et sa bibliothèque standard. Démarrer le [serveur de jeu](../../README.md#lancer-un-premier-duel), enregistrer le programme dans `agent.py` puis exécuter :

```sh
python agent.py
```

## Programme

```python
import json
import socket
import struct

HEADER = struct.Struct("!HI")


def read_exact(sock, size):
    data = bytearray()
    while len(data) < size:
        chunk = sock.recv(size - len(data))
        if not chunk:
            raise EOFError("Connexion fermée")
        data.extend(chunk)
    return bytes(data)


def send(sock, kind, body):
    data = json.dumps(body, separators=(",", ":"), ensure_ascii=False).encode("utf-8")
    if len(data) > 4096:
        raise ValueError("Requête trop grande")
    sock.sendall(HEADER.pack(kind, len(data)) + data)


def ask(sock, kind, body):
    send(sock, kind, body)
    while True:
        reply, size = HEADER.unpack(read_exact(sock, HEADER.size))
        if size > 1 << 20:
            raise ValueError("Réponse trop grande")
        result = json.loads(read_exact(sock, size).decode("utf-8"))
        if reply == 5:
            print("Événement", result)
            continue
        if reply != 0:
            raise RuntimeError(result)
        return result


with socket.create_connection(("127.0.0.1", 9090), timeout=10) as game:
    agent = ask(game, 0, {})["agentId"]
    cells = ask(game, 2, {"agentID": agent, "direction": 0})["cells"]
    water = any(item["type"] == 3 for item in cells[0]["resources"])
    action, body = (3, {"agentID": agent, "type": 3}) if water else (7, {"agentID": agent})
    print(ask(game, action, body))
    send(game, 9, {})
```

Un ramassage réussi affiche `taken` et le stock dans `inventory.resources`. La réponse à INVENTORY contient directement `resources`, éventuellement vide. Un KO termine cette démonstration. Dans une boucle de jeu continue, utiliser son motif et une nouvelle observation pour choisir la prochaine action.
