# A first ZIOOP player in PHP

[Connector guide](README.md) · [Protocol reference](protocol.md)

This player joins the local server, looks north and decides from the first observed cell, the one of its monster. If it sees magic water there, it tries to pick it up. Otherwise, it reads its inventory. It prints the response, then leaves the session. This local decision lets you try the connector without an API key.

## Prepare the example

PHP 8 on the command line. The `nN` format of `pack` encodes both integers in network order. The conversion to an object lets HELLO send `{}` even with an empty list of fields. Start the [game server](../../README.md#start-a-first-duel), save the program in `agent.php`, then run:

```sh
php agent.php
```

## Program

```php
<?php
declare(strict_types=1);

function readExact($socket, int $size): string {
    $data = '';
    while (strlen($data) < $size) {
        $chunk = fread($socket, $size - strlen($data));
        if ($chunk === false || $chunk === '') {
            throw new RuntimeException('Read interrupted');
        }
        $data .= $chunk;
    }
    return $data;
}

function sendFrame($socket, int $kind, array $fields): void {
    $body = json_encode((object)$fields, JSON_THROW_ON_ERROR);
    if (strlen($body) > 4096) throw new LengthException('Request too large');
    $frame = pack('nN', $kind, strlen($body)) . $body;
    for ($i = 0; $i < strlen($frame); $i += $written) {
        $written = fwrite($socket, substr($frame, $i));
        if ($written === false || $written === 0) throw new RuntimeException('Write interrupted');
    }
}

function ask($socket, int $kind, array $fields): array {
    sendFrame($socket, $kind, $fields);
    while (true) {
        $h = unpack('nkind/Nsize', readExact($socket, 6));
        if ($h['size'] > 1048576) throw new LengthException('Response too large');
        $raw = readExact($socket, $h['size']);
        $body = json_decode($raw, true, 512, JSON_THROW_ON_ERROR);
        if ($h['kind'] === 5) { echo "Event ", $raw, PHP_EOL; continue; }
        if ($h['kind'] !== 0) throw new RuntimeException($raw);
        return $body;
    }
}

$socket = stream_socket_client('tcp://127.0.0.1:9090', $errno, $error, 10);
if (!$socket) throw new RuntimeException($error, $errno);
stream_set_timeout($socket, 10);
try {
    $actor = ['agentID' => ask($socket, 0, [])['agentId']];
    $cells = ask($socket, 2, $actor + ['direction' => 0])['cells'];
    $water = in_array(3, array_column($cells[0]['resources'], 'type'), true);
    print_r($water ? ask($socket, 3, $actor + ['type' => 3]) : ask($socket, 7, $actor));
    sendFrame($socket, 9, []);
} finally {
    fclose($socket);
}
```

A successful pickup prints `taken` and the stock in `inventory.resources`. The response to INVENTORY directly contains `resources`, possibly empty. A KO ends this demonstration. In a continuous game loop, use its reason and a new observation to choose the next action.
