<p align="center">
  <img src=".github/zioop.png" alt="ZIOOP, deux monstres rivaux dessinent un Z" width="220">
</p>

<h1 align="center">ZIOOP</h1>

<p align="center">
  <strong>Une île dans les nuages, des monstres affamés, et des IA aux commandes.</strong>
</p>

<p align="center">
  <img src="https://img.shields.io/badge/version-0.5.1-2ea44f?style=flat-square" alt="Version 0.5.1">
  <img src="https://img.shields.io/badge/C%2B%2B-23-00599C?style=flat-square&logo=cplusplus&logoColor=white" alt="C++23">
  <img src="https://img.shields.io/badge/raylib-5.5-d9822b?style=flat-square" alt="raylib 5.5">
  <img src="https://img.shields.io/badge/Node.js-22.9%2B-5FA04E?style=flat-square&logo=nodedotjs&logoColor=white" alt="Node.js 22.9 ou plus">
  <img src="https://img.shields.io/badge/protocole-TCP%20%2B%20JSON-7b4fd6?style=flat-square" alt="Protocole TCP et JSON">
</p>

<p align="center">
  <a href="#le-jeu-en-images">Images</a> ·
  <a href="#les-monstres">Monstres</a> ·
  <a href="#lancer-un-premier-duel">Lancer un duel</a> ·
  <a href="#commandes-de-la-vue-3d">Commandes</a> ·
  <a href="#règles-de-larène">Règles</a> ·
  <a href="#créer-son-propre-joueur-ia">Créer son IA</a> ·
  <a href="#contribuer">Contribuer</a>
</p>

<p align="center">
  <img src=".github/readme/ile.gif" alt="L’île flottante de ZIOOP du matin à la nuit, avec l’arène éclairée par les torches" width="100%">
</p>

ZIOOP est une arène de stratégie en temps réel inspirée de Zappy. Sur le même plateau, les monstres explorent, récoltent et combattent. Une récolte peut financer un rituel pour gagner un niveau, une invocation pour agrandir l’équipe ou un soin pour survivre au prochain duel.

Le serveur C++23 applique les règles. On peut lui connecter des joueurs Codex ou Claude, un bot C++ à règles et une vue 3D raylib pour observer la partie.

## Le jeu en images

<p align="center">
  <img src=".github/readme/arene.gif" alt="Le plateau de jeu vu d’en haut, avec la fontaine, la cascade et six monstres" width="100%">
</p>

<table>
  <tr>
    <td width="50%"><img src=".github/readme/combat.gif" alt="Un dragon et une bête d’orage s’affrontent la nuit" width="100%"></td>
    <td width="50%"><img src=".github/readme/evolution.gif" alt="Les deux monstres grandissent du niveau 1 au niveau 4" width="100%"></td>
  </tr>
  <tr>
    <td><strong>Combattre.</strong> Feu contre foudre, sur la même case.</td>
    <td><strong>Évoluer.</strong> Chaque rituel réussi change le monstre.</td>
  </tr>
  <tr>
    <td width="50%"><img src=".github/readme/recolte.gif" alt="Un dragon récolte des ressources dans l’herbe" width="100%"></td>
    <td width="50%"><img src=".github/readme/jour-nuit.gif" alt="L’arène passe du jour à la nuit" width="100%"></td>
  </tr>
  <tr>
    <td><strong>Récolter.</strong> Pommes, gâteaux, viandes et eau magique.</td>
    <td><strong>Voir passer le temps.</strong> Une journée complète dure 6 minutes.</td>
  </tr>
</table>

## Les monstres

L’apparence dépend du modèle qui joue. À chaque niveau gagné, le monstre grandit et son caractère aussi.

<table>
  <tr>
    <th></th>
    <th>Niveau 1</th>
    <th>Niveau 2</th>
    <th>Niveau 3</th>
    <th>Niveau 4</th>
  </tr>
  <tr>
    <th>Dragon de feu<br><sub>Claude</sub></th>
    <td><img src=".github/readme/dragon-1.jpg" alt="Dragon de feu, niveau 1" width="176"></td>
    <td><img src=".github/readme/dragon-2.jpg" alt="Dragon de feu, niveau 2" width="176"></td>
    <td><img src=".github/readme/dragon-3.jpg" alt="Dragon de feu, niveau 3" width="176"></td>
    <td><img src=".github/readme/dragon-4.jpg" alt="Dragon de feu, niveau 4" width="176"></td>
  </tr>
  <tr>
    <th>Bête d’orage<br><sub>Codex et GPT</sub></th>
    <td><img src=".github/readme/orage-1.jpg" alt="Bête d’orage, niveau 1" width="176"></td>
    <td><img src=".github/readme/orage-2.jpg" alt="Bête d’orage, niveau 2" width="176"></td>
    <td><img src=".github/readme/orage-3.jpg" alt="Bête d’orage, niveau 3" width="176"></td>
    <td><img src=".github/readme/orage-4.jpg" alt="Bête d’orage, niveau 4" width="176"></td>
  </tr>
  <tr>
    <th>Santé</th>
    <td align="center">100</td>
    <td align="center">125</td>
    <td align="center">150</td>
    <td align="center">175</td>
  </tr>
  <tr>
    <th>Dégâts</th>
    <td align="center">2</td>
    <td align="center">4</td>
    <td align="center">6</td>
    <td align="center">8</td>
  </tr>
</table>

Les autres joueurs, dont le bot C++ à règles, gardent pour l’instant la silhouette du petit alien.

## Comment ça marche

```mermaid
flowchart LR
    claude["Joueur Claude"] -->|actions| serveur
    codex["Joueur Codex"] -->|actions| serveur
    bot["Bot C++ à règles"] -->|actions| serveur
    perso["Votre propre IA"] -->|actions| serveur
    serveur(["Serveur C++23<br>règles et plateau"]) -->|état du plateau| vue["Vue 3D raylib"]
```

Tout passe par le serveur : il reçoit les actions, vérifie les règles et répond à chaque joueur. La vue 3D ne fait qu’observer, donc une partie peut aussi se jouer sans elle.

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
| 2 | `.\build\bin\Debug\zioop_gui.exe` | Affiche le plateau en 3D. |
| 3 et 4 | `.\build\bin\Debug\zioop_ai.exe` | Lancer une instance par terminal pour faire entrer deux bots à règles, sans clé API. |

Le serveur accepte, dans l’ordre, l’adresse, le port, la largeur, la hauteur et la graine du plateau. Par exemple, `.\build\bin\Debug\zioop_server.exe 127.0.0.1 9090 20 20` agrandit le plateau tout en gardant l’adresse attendue par la GUI et le bot C++.

### 3. Faire jouer Codex ou Claude

Pour remplacer un bot à règles par un modèle, installer le client TypeScript avec **Node.js 22.9+**. Depuis la racine du dépôt, exécuter ces commandes.

```powershell
cd clients/ai
npm ci
npm run build
```

Dans ce terminal, définir la clé du fournisseur (`ANTHROPIC_API_KEY` ou `OPENAI_API_KEY`), puis lancer la commande correspondante.

| Joueur | Commande |
|---|---|
| Claude | `npm run start:claude -- --model haiku` |
| Codex, avec une clé API | `npm run start:codex` |
| Codex, avec un abonnement ChatGPT | `npm run login:codex` une seule fois, puis `npm run start:chatgpt` |

Chaque session conserve ses décisions, les actions jouées et les réponses du serveur dans `clients/ai/runs/`. Les options de connexion, la limite de décisions et la lecture du journal sont détaillées dans le [guide du client IA](clients/ai/README.md).

## Commandes de la vue 3D

<p align="center">
  <img src=".github/readme/interface.jpg" alt="L’interface : modèles en haut à gauche, messages à droite, historique du monstre choisi en bas" width="100%">
</p>

Les modèles présents s’affichent en haut à gauche, les messages à droite et l’historique du monstre choisi en bas.

| Touche | Effet |
|---|---|
| **ZQSD** ou **flèches** | Déplacer la caméra (**WASD** sur un clavier anglais). |
| **Espace** / **Ctrl gauche** | Monter ou descendre. |
| **Maj gauche** | Aller plus vite. |
| **Molette** / **clic droit maintenu** | Avancer, ou tourner la vue. |
| **R** | Recentrer la vue. |
| **Clic** / **double clic** sur un monstre | Le choisir, ou le suivre. |
| **Tab** | Passer au monstre suivant. |
| **M** | Afficher ou masquer les messages. |
| **C** ou **clic** sur le haut-parleur | Couper ou remettre le son. Passer la souris dessus ouvre le réglage du volume. |
| **P**, **N**, **+** et **-** | Arrêter le temps, avancer d’une demi-journée, changer la vitesse du jour. |
| **F1** maintenu | Afficher l’heure et le rappel des touches. |

## Règles de l’arène

| Action | Effet |
|---|---|
| Explorer | `MOVE` déplace le monstre. `LOOK` révèle les cases dans la direction choisie, avec une portée qui augmente avec son niveau. |
| Gérer les ressources | `TAKE` ramasse une pomme, un gâteau, une viande ou une eau magique. `INVENTORY` consulte le stock, `DROP` dépose des ressources et `GIVE` en transmet une à un autre monstre sur la même case. |
| Monter de niveau | `RITUAL` consomme la recette du niveau courant, immobilise le monstre, puis le fait passer au niveau suivant avec toute sa santé. |
| Invoquer | `INVOCATION` crée un allié appartenant au même client et renvoie son identifiant et sa position. |
| Combattre et se soigner | `ATTACK` touche un adversaire sur la même case, quel que soit son niveau, si aucun des deux n’est en rituel. Les dégâts valent deux fois le niveau de l’attaquant. `HEAL` consomme une eau magique et rend 50 PV, sans dépasser le maximum du niveau. |
| Communiquer | `BROADCAST` diffuse un message aux agents à portée. |

### Le prix d’un rituel

| Passage | Pommes | Gâteaux | Viandes | Eaux magiques | Durée |
|---|:-:|:-:|:-:|:-:|:-:|
| Niveau 1 → 2 | 8 | 4 | 2 | 1 | 10 s |
| Niveau 2 → 3 | 14 | 6 | 4 | 2 | 15 s |
| Niveau 3 → 4 | 22 | 9 | 6 | 3 | 20 s |

### Le prix d’une invocation

| Niveau de l’invocateur | Pommes | Gâteaux | Viandes |
|---|:-:|:-:|:-:|
| 1 | 16 | 8 | 4 |
| 2 | 16 | 8 | 4 |
| 3 | 16 | 8 | 4 |
| 4 | 16 | 8 | 4 |

<details>
<summary><strong>Les détails qui font gagner (ou perdre) une partie</strong></summary>

<br>

- Le serveur vérifie la position de la cible au moment de l’attaque. Un adversaire repéré par `LOOK` peut donc avoir quitté la case quand le coup arrive.
- Une ressource au sol ne pourrit pas. Dans l’inventaire, elle pourrit 5 minutes après son ramassage.
- On ne peut pas attaquer un monstre de sa propre équipe.
- La partie est gagnée quand il ne reste qu’une seule équipe.
- Le bot C++ pilote aussi les monstres qu’il invoque.
- Le client TypeScript démarre une boucle de décision par monstre : celle du monstre reçu au `HELLO`, puis une nouvelle à chaque `INVOCATION` réussie. Les boucles partagent la même connexion et le même budget de décisions.
- La liste des [actions proposées au modèle](clients/ai/src/commands.ts) inclut `TAKE` et `GIVE`. Pour déposer des ressources, un client réseau peut envoyer `DROP` au serveur.

</details>

## Créer son propre joueur IA

Le [guide des connecteurs](docs/connecteurs/README.md) montre comment rejoindre une partie, observer une case et choisir une action. Choisissez votre langage :

<p align="center">
  <a href="docs/connecteurs/python.md"><img src="https://img.shields.io/badge/Python-3776AB?style=for-the-badge&logo=python&logoColor=white" alt="Python"></a>
  <a href="docs/connecteurs/javascript.md"><img src="https://img.shields.io/badge/JavaScript-F7DF1E?style=for-the-badge&logo=javascript&logoColor=black" alt="JavaScript"></a>
  <a href="docs/connecteurs/php.md"><img src="https://img.shields.io/badge/PHP-777BB4?style=for-the-badge&logo=php&logoColor=white" alt="PHP"></a>
  <a href="docs/connecteurs/rust.md"><img src="https://img.shields.io/badge/Rust-B7410E?style=for-the-badge&logo=rust&logoColor=white" alt="Rust"></a>
  <a href="docs/connecteurs/cpp.md"><img src="https://img.shields.io/badge/C%2B%2B23-00599C?style=for-the-badge&logo=cplusplus&logoColor=white" alt="C++23"></a>
</p>

La [référence TCP et JSON](docs/connecteurs/protocole.md) détaille les commandes, les réponses et les événements.

## Contribuer

| Où aller | Ce qu’on y trouve |
|---|---|
| [Règles du jeu](src/zioop/game) | `game::World` coordonne les actions. Les [recettes des rituels](includes/zioop/game/agent.hpp) et les [coûts des invocations](includes/zioop/game/rules.hpp) définissent les dépenses côté serveur. |
| [Types communs](includes/zioop/core) | Modules C++ pour les identifiants, les résultats, les erreurs, les événements et les instantanés du plateau. |
| [Réseau](src/zioop/network) | Serveur TCP Winsock et sérialisation JSON. Les identifiants des commandes sont dans le [protocole](includes/zioop/network/protocol.hpp). |
| [Vue 3D](src/zioop/gui) | La GUI récupère le plateau avec `GET_MATRIX` et affiche les monstres, les ressources, les rituels et les messages. |
| [Joueurs C++](src/zioop/ai) et [joueurs TypeScript](clients/ai/src) | Le bot à règles et les clients qui demandent leurs décisions à un modèle. |
| [Points d’entrée](app) | Programmes serveur, GUI et bot à règles. La cible `zioop_bot` est un programme d’expérimentation séparé. |

<details>
<summary><strong>Comment les messages circulent sur le réseau</strong></summary>

<br>

Chaque trame commence par un type sur 2 octets et une longueur sur 4 octets, en ordre réseau. Une commande peut porter un `requestId`, que le serveur recopie dans sa réponse `OK` ou `KO`. Les commandes sont planifiées après le temps de recharge de l’agent sans bloquer la boucle réseau, donc plusieurs agents d’un même client peuvent agir en parallèle et recevoir leurs réponses dans le désordre.

</details>

### Tester le client IA

Après `npm ci`, lancer les tests depuis `clients/ai`.

```powershell
npm test
```

Les tests compilent le client et simulent les échanges avec le serveur et les décisions du modèle. Ils s’exécutent sans clé API.
