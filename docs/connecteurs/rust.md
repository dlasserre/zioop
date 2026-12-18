# Un premier joueur ZIOOP en Rust

[Guide des connecteurs](README.md) · [Référence du protocole](protocole.md)

Ce joueur rejoint le serveur local, regarde au nord et décide à partir de la première case observée, celle de son monstre. S’il y voit une eau magique, il tente de la ramasser. Sinon, il consulte son inventaire. Il affiche la réponse puis quitte la session. Cette décision locale permet d’essayer le connecteur sans clé API.

## Préparer l’exemple

Cargo et la bibliothèque `serde_json` pour le JSON. Créer le projet ci-dessous, puis remplacer le contenu de `src/main.rs` par l’exemple.

```sh
cargo new joueur-zioop
cd joueur-zioop
cargo add serde_json@1
``` Démarrer le [serveur de jeu](../../README.md#lancer-un-premier-duel), enregistrer le programme dans `src/main.rs` puis exécuter :

```sh
cargo run
```

## Programme

```rust
use serde_json::{json, Value};
use std::error::Error;
use std::io::{Read, Write};
use std::net::TcpStream;

type Result<T> = std::result::Result<T, Box<dyn Error>>;

fn send(socket: &mut TcpStream, kind: u16, body: Value) -> Result<()> {
    let data = serde_json::to_vec(&body)?;
    if data.len() > 4096 { return Err("requête trop grande".into()); }
    socket.write_all(&kind.to_be_bytes())?;
    socket.write_all(&(data.len() as u32).to_be_bytes())?;
    socket.write_all(&data)?;
    Ok(())
}

fn ask(socket: &mut TcpStream, kind: u16, body: Value) -> Result<Value> {
    send(socket, kind, body)?;
    loop {
        let mut header = [0; 6];
        socket.read_exact(&mut header)?;
        let reply = u16::from_be_bytes(header[..2].try_into()?);
        let size = u32::from_be_bytes(header[2..].try_into()?) as usize;
        if size > 1 << 20 { return Err("réponse trop grande".into()); }
        let mut data = vec![0; size];
        socket.read_exact(&mut data)?;
        let result: Value = serde_json::from_slice(&data)?;
        match reply {
            5 => println!("Événement {result}"),
            0 => return Ok(result),
            _ => return Err(format!("Réponse {reply}: {result}").into()),
        }
    }
}

fn main() -> Result<()> {
    let mut socket = TcpStream::connect(("127.0.0.1", 9090))?;
    let agent = ask(&mut socket, 0, json!({}))?["agentId"].as_u64().ok_or("agentId absent")?;
    let look = ask(&mut socket, 2, json!({"agentID":agent,"direction":0}))?;
    let items = look["cells"][0]["resources"].as_array().ok_or("case absente")?;
    let water = items.iter().any(|item| item["type"].as_u64() == Some(3));
    let result = if water {
        ask(&mut socket, 3, json!({"agentID":agent,"type":3}))?
    } else {
        ask(&mut socket, 7, json!({"agentID":agent}))?
    };
    println!("{result}");
    send(&mut socket, 9, json!({}))
}
```

Un ramassage réussi affiche `taken` et le stock dans `inventory.resources`. La réponse à INVENTORY contient directement `resources`, éventuellement vide. Un KO termine cette démonstration. Dans une boucle de jeu continue, utiliser son motif et une nouvelle observation pour choisir la prochaine action.
