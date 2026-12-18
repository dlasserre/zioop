# Un premier joueur ZIOOP en PHP

[Guide des connecteurs](README.md) · [Référence du protocole](protocole.md)

Ce joueur rejoint le serveur local, regarde au nord et décide à partir de la première case observée, celle de son monstre. S’il y voit une eau magique, il tente de la ramasser. Sinon, il consulte son inventaire. Il affiche la réponse puis quitte la session. Cette décision locale permet d’essayer le connecteur sans clé API.

## Préparer l’exemple

PHP 8 en ligne de commande. Le format `nN` de `pack` encode les deux entiers en ordre réseau. La conversion en objet permet à HELLO d’envoyer `{}` même avec une liste de champs vide. Démarrer le [serveur de jeu](../../README.md#lancer-un-premier-duel), enregistrer le programme dans `agent.php` puis exécuter :

```sh
php agent.php
```

## Programme

```php
<?php
declare(strict_types=1);

function readExact($socket, int $size): string {
    $data = '';
    while (strlen($data) < $size) {
        $chunk = fread($socket, $size - strlen($data));
        if ($chunk === false || $chunk === '') {
            throw new RuntimeException('Lecture interrompue');
        }
        $data .= $chunk;
    }
    return $data;
}

function sendFrame($socket, int $kind, array $fields): void {
    $body = json_encode((object)$fields, JSON_THROW_ON_ERROR);
    if (strlen($body) > 4096) throw new LengthException('Requête trop grande');
    $frame = pack('nN', $kind, strlen($body)) . $body;
    for ($i = 0; $i < strlen($frame); $i += $written) {
        $written = fwrite($socket, substr($frame, $i));
        if ($written === false || $written === 0) throw new RuntimeException('Écriture interrompue');
    }
}

function ask($socket, int $kind, array $fields): array {
    sendFrame($socket, $kind, $fields);
    while (true) {
        $h = unpack('nkind/Nsize', readExact($socket, 6));
        if ($h['size'] > 1048576) throw new LengthException('Réponse trop grande');
        $raw = readExact($socket, $h['size']);
        $body = json_decode($raw, true, 512, JSON_THROW_ON_ERROR);
        if ($h['kind'] === 5) { echo "Événement ", $raw, PHP_EOL; continue; }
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

Un ramassage réussi affiche `taken` et le stock dans `inventory.resources`. La réponse à INVENTORY contient directement `resources`, éventuellement vide. Un KO termine cette démonstration. Dans une boucle de jeu continue, utiliser son motif et une nouvelle observation pour choisir la prochaine action.
