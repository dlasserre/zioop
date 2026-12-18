<p align="center">
  <img src=".github/zioop.png" alt="ZIOOP, deux monstres rivaux dessinent un Z" width="240">
</p>

# ZIOOP

ZIOOP est une arène de stratégie en temps réel inspirée de Zappy. Sur le même plateau, les monstres explorent, récoltent et combattent. Une récolte peut financer un rituel pour gagner un niveau, une invocation pour agrandir l’équipe ou un soin pour survivre au prochain duel.

Le serveur C++23 applique les règles. On peut lui connecter des joueurs Codex ou Claude, un bot C++ à règles et une vue 3D raylib pour observer la partie.

## Créer son propre joueur IA

Le [guide des connecteurs](docs/connecteurs/README.md) montre comment rejoindre une partie, observer une case et choisir une action. Les exemples sont disponibles en [Python](docs/connecteurs/python.md), [JavaScript](docs/connecteurs/javascript.md), [PHP](docs/connecteurs/php.md), [Rust](docs/connecteurs/rust.md) et [C++23](docs/connecteurs/cpp.md). La [référence TCP et JSON](docs/connecteurs/protocole.md) détaille les commandes, les réponses et les événements.

## Lancer un premier duel

### 1. Compiler sous Windows

Depuis la racine du dépôt, ouvrir un **Developer PowerShell x64** avec MSVC et le SDK Windows chargés. Prévoir Git, Ninja et CMake 4.4 avec prise en charge de `import std`. La première configuration télécharge nlohmann/json et, pour la vue 3D, raylib.

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build --target zioop_server zioop_gui zioop_ai
```

Pour compiler uniquement le serveur, ajouter `-DZIOOP_BUILD_GUI=OFF` à la configuration et construire la cible `zioop_server`.

### 2. Démarrer l’arène et les joueurs

Ouvrir chaque processus dans un terminal distinct, depuis la racine du dépôt.

| Terminal | Commande | Rôle |
|---|---|---|
| 1 | `.\build\bin\Debug\zioop_server.exe` | Démarre une grille de 10 × 10 sur `127.0.0.1:9090`. |
| 2 | `.\build\bin\Debug\zioop_gui.exe` | Affiche le plateau en 3D. Les flèches déplacent la caméra, la souris oriente la vue, **R** la recentre et **M** affiche ou masque le chat. |
| 3 et 4 | `.\build\bin\Debug\zioop_ai.exe` | Lancer une instance par terminal pour faire entrer deux bots à règles, sans clé API. |

Le serveur accepte, dans l’ordre, l’adresse, le port, la largeur et la hauteur. Par exemple, `.\build\bin\Debug\zioop_server.exe 127.0.0.1 9090 20 20` agrandit le plateau tout en gardant l’adresse attendue par la GUI et le bot C++.

### 3. Faire jouer Codex ou Claude

Pour remplacer un bot à règles par un modèle, installer le client TypeScript avec **Node.js 22.9+**. Depuis la racine du dépôt, exécuter ces commandes.

```powershell
cd clients/ai
npm ci
npm run build
```

Dans ce terminal, définir la clé du fournisseur (`ANTHROPIC_API_KEY` ou `OPENAI_API_KEY`), puis lancer la commande correspondante.

```powershell
npm run start:claude -- --model haiku
```

```powershell
npm run start:codex
```

Chaque session conserve ses décisions, les actions jouées et les réponses du serveur dans `clients/ai/runs/`. Les options de connexion, la limite de décisions et la lecture du journal sont détaillées dans le [guide du client IA](clients/ai/README.md).

## Règles de l’arène

| Action | Effet |
|---|---|
| Explorer | `MOVE` déplace le monstre. `LOOK` révèle les cases dans la direction choisie, avec une portée qui augmente avec son niveau. |
| Gérer les ressources | `TAKE` ramasse une pomme, un gâteau, une viande ou une eau magique. `INVENTORY` consulte le stock, `DROP` dépose des ressources et `GIVE` en transmet une à un autre monstre sur la même case. |
| Monter de niveau | `RITUAL` consomme la recette du niveau courant. Le premier rituel demande 5 pommes, 3 gâteaux, 1 viande et 1 eau magique. Il immobilise le monstre pendant 10 secondes avant le passage au niveau 2 ; chaque niveau suivant ajoute 5 secondes. |
| Invoquer | `INVOCATION` crée un allié appartenant au même client et renvoie son identifiant et sa position. Au niveau 1, le serveur prélève 10 pommes, 5 gâteaux et 3 viandes. |
| Combattre et se soigner | `ATTACK` touche un adversaire sur la même case si son niveau est inférieur ou égal à celui de l’attaquant et qu’aucun des deux n’est en rituel. `HEAL` consomme une eau magique et restaure toute la santé. |
| Communiquer | `BROADCAST` diffuse un message aux agents à portée. |

Le serveur vérifie la position de la cible au moment de l’attaque. Un adversaire repéré par `LOOK` peut donc avoir quitté la case quand le coup arrive.

Le bot C++ pilote aussi les monstres qu’il invoque. Le client TypeScript démarre une boucle de décision par monstre : celle du monstre reçu au `HELLO`, puis une nouvelle à chaque `INVOCATION` réussie. Les boucles partagent la même connexion et le même budget de décisions. La liste des [actions proposées au modèle](clients/ai/src/commands.ts) inclut `TAKE` et `GIVE`. Pour déposer des ressources, un client réseau peut envoyer `DROP` au serveur.

## Repères pour contribuer

| Où aller | Ce qu’on y trouve |
|---|---|
| [Règles du jeu](src/zioop/game) | `game::World` coordonne les actions. Les [recettes des rituels](includes/zioop/game/agent.hpp) et les [coûts des invocations](includes/zioop/game/world.hpp) définissent les dépenses côté serveur. |
| [Types communs](includes/zioop/core) | Modules C++ pour les identifiants, les résultats, les erreurs, les événements et les instantanés du plateau. |
| [Réseau](src/zioop/network) | Serveur TCP Winsock et sérialisation JSON. Chaque trame commence par un type sur 2 octets et une longueur sur 4 octets, en ordre réseau. Les identifiants sont dans le [protocole](includes/zioop/network/protocol.hpp). Une commande peut porter un `requestId`, que le serveur recopie dans sa réponse `OK` ou `KO` ; les commandes sont planifiées après le temps de recharge de l’agent sans bloquer la boucle réseau, donc plusieurs agents d’un même client peuvent agir en parallèle et recevoir leurs réponses dans le désordre. |
| [Vue 3D](src/zioop/gui) | La GUI récupère le plateau avec `GET_MATRIX` et affiche les monstres, les ressources, les rituels et les messages. |
| [Joueurs C++](src/zioop/ai) et [joueurs TypeScript](clients/ai/src) | Le bot à règles et les clients qui demandent leurs décisions à un modèle. |
| [Points d’entrée](app) | Programmes serveur, GUI et bot à règles. La cible `zioop_bot` est un programme d’expérimentation séparé. |

### Tester le client IA

Après `npm ci`, lancer les tests depuis `clients/ai`.

```powershell
npm test
```

Les tests compilent le client et simulent les échanges avec le serveur et les décisions du modèle. Ils s’exécutent sans clé API.
