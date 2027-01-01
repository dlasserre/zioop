# Protocole TCP et JSON de ZIOOP

[Parcours de création d’un connecteur](README.md). Référence vérifiée sur le [serveur public 2f24f9f](https://github.com/dlasserre/zioop/tree/2f24f9f). Les identifiants, stocks et positions des exemples sont fictifs.

## Construire et lire une trame

| Octets | Contenu |
|---|---|
| 0–1 | Type numérique, entier non signé de 16 bits en ordre réseau (octet fort en premier) |
| 2–5 | Taille en octets du JSON UTF-8, entier non signé de 32 bits en ordre réseau |
| 6 et suivants | Corps JSON de la longueur annoncée, sans séparateur ni octet nul final |

HELLO avec le corps `{}` s’encode en huit octets :

```text
00 00   00 00 00 02   7B 7D
type    longueur      {  }
```

TCP peut couper une trame en plusieurs lectures ou en regrouper plusieurs dans une lecture. Lire six octets complets, vérifier la longueur, lire exactement le corps, puis recommencer. Le serveur limite les requêtes à **4 096 octets de corps**. La GUI et les exemples utilisent une limite locale de **1 Mio** pour les réponses, car le plateau complet peut dépasser 4 096 octets. Une coupure après envoi laisse l’issue de l’action inconnue. Rejouer automatiquement MOVE ou INVOCATION pourrait exécuter deux fois la décision.

## Types et champs

- Les requêtes d’action utilisent `agentID`. Les réponses et événements emploient `agentId`. Utiliser l’identifiant attribué par HELLO ou INVOCATION.
- Ressources : `0` pomme, `1` gâteau, `2` viande, `3` eau magique. Une entrée d’inventaire contient `type` et `quantity`. Les types absents ont une quantité nulle.
- Directions : `0` nord, `90` sud, `180` est, `270` ouest. N réduit y et E augmente x.

## Catalogue des requêtes

Le numéro de la première colonne va dans l’en-tête. La troisième colonne montre le corps JSON complet à envoyer.

| ID | Commande | Corps d’exemple | Résultat ou effet |
|---:|---|---|---|
| 0 | HELLO | `{}` | OK avec `agentId` et `position: {x,y}`. Crée le premier monstre. |
| 1 | MOVE | `{"agentID":7,"direction":180}` | OK avec la nouvelle position sous forme d’objet. |
| 2 | LOOK | `{"agentID":7,"direction":0}` | OK avec `cells`. La position de chaque case est un tableau [x,y]. Le champ `agents` peut être absent sur une case sans autre monstre. |
| 3 | TAKE | `{"agentID":7,"type":3}` | Prend une unité. OK avec `taken` et `inventory.resources`. |
| 4 | DROP | `{"agentID":7,"resources":[{"type":0,"quantity":2}]}` | Dépose le lot, OK avec `success`. |
| 5 | ATTACK | `{"agentID":7,"targetId":12}` | OK avec `targetId` et le statut numérique `killed`. |
| 6 | BROADCAST | `{"agentID":7,"message":"Eau à l’est"}` | Message non vide de 255 octets UTF-8 maximum. Les destinataires à portée reçoivent un EVENT. Le client émetteur peut ignorer le contenu de l’OK. |
| 7 | INVENTORY | `{"agentID":7}` | OK avec `resources`, éventuellement vide. |
| 8 | RITUAL | `{"agentID":7}` | OK avec `status: 0` au démarrage. L’événement Ritual confirme le nouveau niveau. |
| 9 | DISCONNECT | `{"reason":"Fin de partie"}` | `reason` est obligatoire : une chaîne libre, écrite dans le journal du serveur. Le serveur ferme la connexion sans OK final. Sans `reason`, il répond KO et laisse la connexion ouverte. |
| 10 | GET_MATRIX | `{}` | Consultation spectateur sans HELLO. OK avec `matrix.xSize`, `matrix.ySize`, `matrix.data` contenant `agents`, `resources` et `boxes` : les boîtes mystère (`id`, `position: {x,y}`, `rarity` de 0 à 2). |
| 11 | GET_CLIENTS | `{}` | Identifiant déclaré, sans route sur cette version. Réponse KO. |
| 12 | INVOCATION | `{"agentID":7}` | OK avec l’invocateur dans `agentId`, le renfort dans `spawnedAgentId` et sa position [x,y]. |
| 13 | GIVE | `{"agentID":7,"target":12,"type":3}` | Donne une unité. La cible s’appelle `target` à l’envoi et `targetId` au retour. Vérifier `status` avant d’actualiser le stock. |
| 14 | HEAL | `{"agentID":7}` | Consomme une eau magique et rend 50 PV, sans dépasser le maximum (100, puis +25 par niveau). OK avec `success: true`, sans les PV. |

## Règles utiles à un joueur

- Rituel, quantités de pommes, gâteaux, viandes et eaux magiques : 8/4/2/1 du niveau 1 au 2, 14/6/4/2 du 2 au 3, 22/9/6/3 du 3 au 4. Durée : 5 secondes × le niveau à atteindre.
- Invocation, à tous les niveaux : 16 pommes, 8 gâteaux, 4 viandes, sans eau magique.
- Attaque : il est permis de frapper un monstre de niveau supérieur. Les dégâts valent deux fois le niveau de l’attaquant.

## Lire les réponses et les événements

Les types d’en-tête **0 = OK**, **1 = KO** et **5 = EVENT** ont un sens propre au trajet serveur → client. Les types 2, 3 et 4 sont déclarés dans le protocole. GET_MATRIX utilise OK dans le serveur documenté.

Exemple de réponse à LOOK, puis de réponse à TAKE :

```json
{"agentId":7,"cells":[{"position":[4,3],"resources":[{"type":3}],"agents":[{"id":12,"level":2,"health":125}]}]}
```

```json
{"agentId":7,"taken":true,"inventory":{"resources":[{"type":3,"quantity":1}]}}
```

Une réponse KO peut contenir un objet avec `agentId`, `errorCode` et `message`. Pour une route inconnue, le serveur envoie la chaîne JSON `"Unknown or unsupported message type"`. Conserver le corps brut dans le journal permet d’expliquer un refus.

Exemple de KO (type 1) si BROADCAST dépasse 255 octets :

```json
{"agentId":7,"errorCode":19,"message":"Message too long."}
```

Exemple multi-monstres. Après ce OK d’INVOCATION, le joueur peut envoyer `{"agentID":12}` avec le type 7 pour consulter le stock du renfort sur la même connexion :

```json
{"agentId":7,"spawnedAgentId":12,"position":[1,6]}
```

| Statut | Valeurs numériques dans un OK |
|---|---|
| ATTACK, champ `killed` | 0 tué, 1 rituel en cours, 2 cible introuvable, 3 même équipe, 4 trop loin, 5 cible trop forte, 6 blessé, 7 déjà mort |
| GIVE, champ `status` | 0 donné, 1 ressource absente, 2 cible introuvable, 3 don à soi-même, 4 trop loin, 5 échec |

Un EVENT peut arriver pendant l’attente d’un OK. Après l’avoir distribué, continuer à lire la réponse à la commande. Corps d’exemple :

```json
{"agentId":7,"type":"RottenResources","resources":[2,2,3]}
```

Cela retire deux viandes et une eau du stock du monstre 7. Les autres formes sérialisées sont `Message` (speakerId, message, direction numérique ou null sur la même case), `Ritual` (level), `MysteryBoxSpawned` (`position: {x,y}` d’une nouvelle boîte mystère), `Died` et `Disconnected`. Une fermeture TCP est également à traiter, même si aucun événement final n’est reçu.

[Identifiants de trame](../../includes/zioop/network/protocol.hpp) · [Champs acceptés par le serveur](../../src/zioop/network/server.cpp) · [Sérialisation des réponses](../../src/zioop/network/serialization.cpp) · [Statuts métier](../../includes/zioop/core/results.cppm)
