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
   à la suite. Il n'est rappelé que si une action échoue, si un agent apparaît sur
   sa case, si un message arrive, après un rituel ou à la fin du plan.
5. **Automatismes sans IA.** Après chaque déplacement, le client fait un `LOOK`,
   prend les ressources utiles au prochain rituel et interrompt le plan si un `TAKE`
   est refusé. Seul le modèle décide de dépenser l’inventaire en lançant `RITUAL`.
   Le client attend alors la fin du rituel (événement `Ritual`) sans appeler
   le modèle, et s'arrête à la réception de l'événement `Died`.
6. **Réflexion limitée.** L'effort `low` par défaut réduit les tokens de réflexion,
   qui sont facturés comme des tokens de sortie.

Le bilan de fin de partie et `session.json` donnent le nombre d'appels, d'actions
par appel, les tokens (entrée, cache lu, cache écrit, sortie), le taux de cache et
le coût estimé par appel et par action.

## Plan renvoyé par le modèle

```json
{ "plan": [{ "action": "MOVE", "arg": "E" }, { "action": "MOVE", "arg": "E" }], "memory": "...", "why": "..." }
```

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
quand tous les agents sont morts, quand l'un d'eux choisit `STOP` ou quand le budget
est épuisé.

Chaque requête porte un champ `requestId` (entier croissant) que le serveur doit
renvoyer dans la réponse `OK` ou `KO` : les réponses peuvent ainsi arriver dans le
désordre. Une réponse sans `requestId` n'est acceptée que s'il n'y a qu'une seule
commande en attente.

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
consomment aucun crédit API. Ils vérifient le protocole, les plans, les
automatismes, les rituels par événement, la mort de l'agent, la construction des
requêtes Claude (cache, effort, sortie structurée, repli) et le calcul des coûts.
