# A first ZIOOP player in Python

[Connector guide](README.md) · [Protocol reference](protocol.md)

This player joins the local server, looks north and decides from the first observed cell, the one of its monster. If it sees magic water there, it tries to pick it up. Otherwise, it reads its inventory. It prints the response, then leaves the session. This local decision lets you try the connector without an API key.

## Prepare the example

Python 3.8+ and its standard library. Start the [game server](../../README.md#start-a-first-duel), save the program in `agent.py`, then run:

```sh
python agent.py
```

## Program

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
            raise EOFError("Connection closed")
        data.extend(chunk)
    return bytes(data)


def send(sock, kind, body):
    data = json.dumps(body, separators=(",", ":"), ensure_ascii=False).encode("utf-8")
    if len(data) > 4096:
        raise ValueError("Request too large")
    sock.sendall(HEADER.pack(kind, len(data)) + data)


def ask(sock, kind, body):
    send(sock, kind, body)
    while True:
        reply, size = HEADER.unpack(read_exact(sock, HEADER.size))
        if size > 1 << 20:
            raise ValueError("Response too large")
        result = json.loads(read_exact(sock, size).decode("utf-8"))
        if reply == 5:
            print("Event", result)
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

A successful pickup prints `taken` and the stock in `inventory.resources`. The response to INVENTORY directly contains `resources`, possibly empty. A KO ends this demonstration. In a continuous game loop, use its reason and a new observation to choose the next action.
