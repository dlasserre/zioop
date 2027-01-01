# Agents Codex et Claude pour Zioop

Client autonome TypeScript avec les SDK officiels `@openai/codex-sdk` et
`@anthropic-ai/sdk` (API Messages de Claude). Chaque agent se connecte au serveur
TCP existant, récolte les ressources, lance ses rituels et combat. Le client est
conçu pour limiter le nombre de tokens consommés par partie.

## Installation et lancement

Prérequis : Node.js 22.9 ou plus récent, npm, un serveur Zioop démarré et une clé API
du fournisseur choisi : OpenAI pour Codex, Anthropic pour Claude.

```powershell
cd C:\Users\damie\CLionProjects\zioop\clients\ai
npm ci
npm run build
Copy-Item .env.example .env
```

Renseigner les clés nécessaires dans `.env`, ou dans l'environnement du processus :

```dotenv
OPENAI_API_KEY=ta_cle_openai
ANTHROPIC_API_KEY=ta_cle_anthropic
```

Le fichier `.env` est ignoré par Git. La clé va uniquement au SDK concerné, jamais
dans le prompt ni dans les messages TCP envoyés à Zioop.

```powershell
npm run start:claude -- --model haiku --max-decisions 50 -v
npm run start:claude -- --model opus --effort medium
npm run start:codex -- --max-decisions 100
```

### Jouer avec un abonnement ChatGPT

Codex peut utiliser un abonnement ChatGPT à la place d'une clé API :

```powershell
npm run login:codex      # une seule fois, ouvre le navigateur
npm run start:chatgpt -- --max-decisions 50
```

La connexion est gardée dans `clients/ai/.codex/`, ignoré par Git et séparé du
`~/.codex` personnel. Ce dossier donne accès au compte : ne pas le partager.
Les parties consomment les limites Codex de l'abonnement. Avec `CODEX_AUTH=chatgpt`
dans `.env`, `npm run start:codex` utilise aussi l'abonnement.

| Option | Effet |
|---|---|
| `--auth` | Codex : `api` (défaut) ou `chatgpt`. Équivalent : `CODEX_AUTH`. |
| `--model`, `-m` | Claude : `haiku`, `sonnet`, `opus` (défaut) ou `fable`, ou un identifiant complet `claude-*`. Codex : identifiant du modèle. Équivalent : `CLAUDE_MODEL` / `CODEX_MODEL`. |
| `--effort` | Claude : `low` (défaut), `medium`, `high`, `xhigh` ou `max`. Plus l'effort est élevé, plus la réflexion coûte de tokens de sortie. Équivalent : `CLAUDE_EFFORT`. |
| `--max-decisions` | Nombre maximal d'appels à l'IA (100 par défaut). Chaque appel produit un plan de plusieurs actions. |
| `--decision-time` | Durée fixe de chaque décision, de 1 à 300 secondes (aucune par défaut). Équivalent : `ZIOOP_DECISION_TIME`. |
| `-v`, `--verbose` | Affiche le prompt envoyé, les réponses du serveur, les événements et les tokens de chaque appel. |

### Comparer des modèles

Sans délai fixe, un modèle rapide joue plus d'actions et agit sur des observations plus
fraîches : la partie mesure aussi sa vitesse. Avec `--decision-time 10`, chaque décision
dure 10 secondes pour tous les modèles :

```powershell
npm run start:claude -- --model haiku --decision-time 10
npm run start:claude -- --model sonnet --decision-time 10
```

Une réponse plus rapide attend la fin du délai. Une réponse plus lente est jouée quand même
et comptée dans `decisionOverruns` (`session.json`) : avec beaucoup de dépassements,
choisir un délai plus long. Le délai égalise le rythme, il ne rend pas les observations
plus fraîches.

Alias et tarifs utilisés pour l'estimation des coûts (dollars par million de tokens) :

| Alias | Modèle | Entrée | Sortie | Lecture cache | Écriture cache |
|---|---|---|---|---|---|
| `haiku` | `claude-haiku-5-5` | 0,10 | 0,50 | 0,01 (estimé) | 0,125 |
| `sonnet` | `claude-sonnet-5-5` | 2 | 10 | 0,20 | 2,50 |
| `opus` | `claude-opus-5-5` | 4 | 20 | 0,20 | 5 |
| `fable` | `claude-fable-5-1` | 10 | 50 | 0,25 | 12,50 |

Pour `sonnet`, `opus` et `fable`, le client active le repli automatique côté serveur
(`fallbacks: "default"`) : si le modèle refuse une requête, l'API la rejoue sur un
autre modèle au lieu d'échouer.

## Stratégie d'économie de tokens

1. **Aucun historique de conversation.** Chaque appel est indépendant : le modèle
   reçoit uniquement les règles du jeu et un état compact (environ 500 caractères).
   Le coût d'un appel reste constant pendant toute la partie au lieu de croître.
2. **Mémoire écrite par le modèle.** Le champ `memory` (200 caractères maximum)
   est la seule mémoire entre deux appels. Le modèle y note son plan, les zones
   intéressantes et les menaces ; le client le lui renvoie au tour suivant.
3. **Règles en cache.** Le prompt système est identique d'un appel à l'autre et
   marqué `cache_control` : après le premier appel, il est relu depuis le cache à
   environ 5 % du prix (Opus) au lieu du plein tarif.
4. **Plans de plusieurs actions.** Le modèle renvoie jusqu'à 8 actions exécutées
   à la suite. Il n'est rappelé que si une action échoue, si un `LOOK` montre un
   agent non allié sur sa case, si un message arrive, si un nouvel attaquant le frappe, après un rituel
   ou à la fin du plan. Les coups suivants du même attaquant ne rappellent pas le
   modèle tant que l'agent reste sur sa case : une rafale coûte un seul appel.
5. **Automatismes sans IA.** Après chaque déplacement, le client fait un `LOOK`,
   prend les ressources utiles au prochain rituel (ou à la prochaine invocation avec `RECRUIT`) et interrompt le plan si un `TAKE`
   est refusé. Seul le modèle décide de dépenser l’inventaire en lançant `RITUAL`.
   Le client attend alors la fin du rituel (événement `Ritual`) sans appeler
   le modèle, et s'arrête à la réception de l'événement `Died`.
6. **Objectif poursuivi sans IA.** Pendant que le modèle réfléchit, l'agent ne reste pas
   figé : le client poursuit seul le dernier objectif choisi, combat compris, et se défend
   s'il est attaqué (voir ci-dessous).
   Un plan vide avance de 8 cases, ou frappe jusqu'à 20 fois, en un seul appel.
7. **Réflexion limitée.** L'effort `low` par défaut réduit les tokens de réflexion,
   qui sont facturés comme des tokens de sortie.

Le bilan de fin de partie et `session.json` donnent le nombre d'appels, d'actions
par appel, les tokens (entrée, cache lu, cache écrit, sortie), le taux de cache et
le coût estimé par appel et par action.

## Plan renvoyé par le modèle

```json
{ "objective": "HARVEST", "plan": [{ "action": "MOVE", "arg": "E" }, { "action": "MOVE", "arg": "E" }], "memory": "...", "why": "..." }
```

`objective` est ce que l'agent fait seul pendant l'appel suivant, quel que soit le modèle :

| Objectif | Effet |
|---|---|
| `EXPLORE` | visite les cases inconnues les plus proches, puis les plus anciennes |
| `HARVEST` | va à la ressource connue la plus proche qui manque au prochain rituel, sinon explore ; s'arrête quand le rituel est possible |
| `RECRUIT` | comme `HARVEST`, mais pour la prochaine invocation, même au niveau maximum ; s'arrête quand elle est possible |
| `FIGHT` | frappe l'adversaire attaquable sur la case tant qu'il y est, sinon poursuit le plus proche vu récemment, sinon patrouille ; évite les niveaux supérieurs, sauf si le niveau de l'agent ajouté à ceux des alliés sur la case adverse atteint le sien ; boit une eau à 30 % des PV |
| `FLEE` | s'éloigne des adversaires vus récemment, jusqu'à 4 cases ; boit une eau à 50 % des PV à l'écart, à 30 % avec un adversaire sur la case |
| `NONE` | reste sur place (valeur prise si le champ manque) |

`EXPLORE`, `HARVEST` et `RECRUIT` s'arrêtent si un agent non allié est sur la case ou si l'agent est frappé ;
`FIGHT` et `FLEE` continuent. Les trois premiers contournent les cases où un adversaire a été vu récemment.

Réflexe de survie, pendant la réflexion du modèle avec `EXPLORE`, `HARVEST`, `RECRUIT` ou `NONE` :

- un adversaire de niveau supérieur sur la case, sans assez d'alliés : l'agent s'éloigne, jusqu'à 4 cases ;
- un autre attaquant : l'agent rend les coups tant que l'attaquant est sur la case, sans le poursuivre ;
- il boit une eau à 30 % des PV ;
- il ne frappe jamais le premier : un voisin pacifique peut être un allié temporaire.

Si un nouvel adversaire arrive sur la case pendant la réflexion, le plan
reçu est abandonné, comme après une fuite (`dropped` dans `history.jsonl`) et le modèle est rappelé avec la nouvelle situation.
S'il a répondu `FIGHT` ou `FLEE`, le client applique aussitôt cet objectif, sans nouvel appel.

Le client n'invoque plus à partir de 4 agents vivants (`MAX_TEAM`), pour limiter les appels payants ; le serveur,
lui, n'a pas de limite. `SERVER_LEVEL_RULE` dans `src/game.ts` doit suivre `World::attackRefusal` : `true` si le
serveur interdit de frapper un niveau supérieur.

Le plan part de la position envoyée au modèle : si l'agent a bougé depuis, le client va directement à
la case visée par les premiers `MOVE`. Avec `FIGHT` ou `FLEE`, il ne garde alors que les actions
faisables partout (`HEAL`, `RITUAL`, `INVOCATION`, `BROADCAST`...).

`plan` peut être vide si `objective` est donné : le client suit l'objectif, puis rappelle le modèle.
Avec `NONE`, il attend 5 secondes en regardant autour de lui, ou jusqu'au premier événement.

| Action | Argument |
|---|---|
| `MOVE`, `LOOK` | `N`, `S`, `E` ou `W` |
| `TAKE` | `a` (pomme), `c` (gâteau), `m` (viande) ou `w` (eau magique) |
| `ATTACK` | identifiant de l'agent ciblé |
| `GIVE` | `id:ressource`, par exemple `12:w` |
| `BROADCAST` | texte du message |
| `INVENTORY`, `RITUAL`, `HEAL`, `INVOCATION`, `STOP` | vide |

Un `TAKE` sans ressource (`taken: false`), une attaque ou un don refusés par leur statut
interrompent le plan, comme une réponse `KO`, et le motif est donné au modèle.
Après un `TAKE` refusé, le client n'oublie la ressource que si le serveur répond
`Resource not found` : une ressource bloquée ou un rituel en cours la laisse en mémoire.

Le client valide chaque action, ajoute l'identifiant de l'agent qui agit et
traduit les directions vers le protocole (NORTH=0, SOUTH=90, EAST=180, WEST=270).
Il ne relance jamais une commande après une coupure ou un timeout.

## Plusieurs agents

Chaque agent de l'équipe a sa propre boucle de décision : le premier est celui du
`HELLO`, puis un nouveau démarre à chaque `INVOCATION` réussie. Les boucles
tournent en parallèle sur la même connexion TCP et partagent le budget
`--max-decisions`. Chaque agent a son état, sa mémoire et ses événements (triés par
`agentId`) ; son prompt indique la position exacte de ses alliés. La partie s'arrête
quand le serveur envoie `Victory`, quand tous les agents sont morts, quand l'un d'eux
choisit `STOP` ou quand le budget est épuisé. Le champ `status` de `session.json` vaut
alors `victory`, `died`, `stopped` ou `decision_limit`.

Chaque requête porte un champ `requestId` (entier croissant) que le serveur doit
renvoyer dans la réponse `OK` ou `KO` : les réponses peuvent ainsi arriver dans le
désordre. Une réponse sans `requestId` n'est acceptée que s'il n'y a qu'une seule
commande en attente.

## Indicateur de réflexion

Avant chaque appel au modèle, puis à sa fin quelle qu'en soit l'issue (réponse,
erreur, délai dépassé, mort, victoire, arrêt), le client envoie pour l'agent concerné
le message `THINKING` (type 16), que la GUI affiche au-dessus du monstre :

```json
{"agentID": 12, "thinking": true, "requestId": 5}
```

C'est un décor : le client n'attend pas la réponse, un refus ou un silence ne retarde
aucune décision, et rien n'entre dans l'historique ni dans le prompt. Juste après
`HELLO`, un premier envoi (`thinking: false`) vérifie que le serveur connaît le
message. S'il le refuse, ou ne répond pas en 1 seconde, le client ne l'envoie plus
sur cette connexion. Le refus sans `requestId` d'un serveur plus ancien est attribué
à ce message, jamais à une commande en cours.

## Journal

Chaque partie crée un dossier `runs/<fournisseur-date-identifiant>/` contenant :

- `history.jsonl` : actions, plans, réponses réelles `OK`/`KO`, tokens et latence de chaque appel ;
- `session.json` : statut, modèle, effort, délai de décision, état final et métriques de coût.

```powershell
npm run history -- --file runs/<session>/history.jsonl --last 20
```

## Tests

```powershell
npm test
```

Les tests utilisent un serveur TCP simulé et des décisions déterministes : ils ne
consomment aucun crédit API. Ils vérifient le protocole, les plans, les objectifs, les
automatismes, les rituels par événement, la mort de l'agent, la construction des
requêtes Claude (cache, effort, sortie structurée, repli) et le calcul des coûts.
