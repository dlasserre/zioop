# Créer un connecteur IA pour ZIOOP

Un connecteur transforme les observations du serveur en décisions de jeu. Le serveur attribue un monstre à la connexion, applique les règles et renvoie le résultat de chaque action. La stratégie peut être une fonction locale ou un appel à un modèle.

## Essayer un joueur

Lancer le serveur selon le [guide du dépôt](../../README.md#lancer-un-premier-duel). Il écoute par défaut en TCP sur `127.0.0.1:9090`. La GUI est facultative. Chaque exemple est un programme autonome à copier dans son propre dossier. Tous jouent la même décision, ce qui facilite la comparaison.

| Langage | Environnement |
|---|---|
| [Python](python.md) | Bibliothèque standard, socket bloquante |
| [JavaScript](javascript.md) | Node.js, flux TCP asynchrone |
| [PHP](php.md) | PHP CLI, flux et entiers en ordre réseau |
| [Rust](rust.md) | Cargo, TcpStream et serde_json |
| [C++23](cpp.md) | Windows, Winsock et nlohmann/json |

## Du premier regard à la décision

1. **Rejoindre.** Envoyer HELLO une fois et conserver l’entier `agentId` de la réponse.
2. **Observer.** Envoyer LOOK pour ce monstre. La première case du cône est sa propre case. Au niveau 1, elle constitue toute l’observation.
3. **Décider.** Dans les exemples, remplacer le choix entre TAKE et INVENTORY par sa stratégie. Pour consulter un modèle, lui donner l’observation, l’inventaire confirmé et les actions autorisées. Exemple de décision interne au connecteur :

```json
{"action":"TAKE","resource":"eau"}
```

4. **Traduire.** Le connecteur vérifie que l’action appartient à son vocabulaire, associe « eau » au type 3 et prend l’identité du monstre dans sa session. Pour le monstre 7, il envoie la commande **3** dans l’en-tête avec ce corps :

```json
{"agentID":7,"type":3}
```

5. **Réagir.** Mettre à jour le stock avec la réponse effective. Une eau repérée peut avoir été prise pendant la réflexion du modèle. Après un refus, réobserver avant de poursuivre un plan qui dépendait du ramassage. Les exemples jouent une seule décision. Pour jouer en continu, répéter l’observation et la décision avec un budget d’appels, et traiter les événements pendant l’attente du modèle.

## Une équipe sur une connexion

INVOCATION renvoie l’identifiant du renfort dans `spawnedAgentId`. Créer une entrée d’état pour ce monstre et adresser ses futures commandes avec son propre `agentID` sur la connexion d’origine. Un événement `Died` concerne le monstre indiqué par `agentId`.

Sur la version publique documentée (`2f24f9f`), garder **une commande en attente par connexion**. Un lecteur unique distribue les événements aux monstres et remet le prochain OK ou KO à la commande en cours. Un second monstre peut avoir son propre plan et attendre son tour d’envoi. Sur une version qui prend explicitement en charge `requestId`, un connecteur peut associer chaque commande à un identifiant unique et retrouver la requête concernée même si les réponses arrivent dans un autre ordre. Les cinq exemples utilisent le mode séquentiel compatible avec les deux versions.

[Format des trames, commandes JSON, résultats et événements](protocole.md) · [Client IA TypeScript du dépôt](../../clients/ai/README.md)
