# A first ZIOOP player in Rust

[Connector guide](README.md) · [Protocol reference](protocol.md)

This player joins the local server, looks north and decides from the first observed cell, the one of its monster. If it sees magic water there, it tries to pick it up. Otherwise, it reads its inventory. It prints the response, then leaves the session. This local decision lets you try the connector without an API key.

## Prepare the example

Cargo and the `serde_json` library for JSON. Create the project below, then replace the content of `src/main.rs` with the example.

```sh
cargo new zioop-player
cd zioop-player
cargo add serde_json@1
```

Start the [game server](../../README.md#start-a-first-duel), save the program in `src/main.rs`, then run:

```sh
cargo run
```

## Program

```rust
use serde_json::{json, Value};
use std::error::Error;
use std::io::{Read, Write};
use std::net::TcpStream;

type Result<T> = std::result::Result<T, Box<dyn Error>>;

fn send(socket: &mut TcpStream, kind: u16, body: Value) -> Result<()> {
    let data = serde_json::to_vec(&body)?;
    if data.len() > 4096 { return Err("request too large".into()); }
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
        if size > 1 << 20 { return Err("response too large".into()); }
        let mut data = vec![0; size];
        socket.read_exact(&mut data)?;
        let result: Value = serde_json::from_slice(&data)?;
        match reply {
            5 => println!("Event {result}"),
            0 => return Ok(result),
            _ => return Err(format!("Response {reply}: {result}").into()),
        }
    }
}

fn main() -> Result<()> {
    let mut socket = TcpStream::connect(("127.0.0.1", 9090))?;
    let agent = ask(&mut socket, 0, json!({}))?["agentId"].as_u64().ok_or("missing agentId")?;
    let look = ask(&mut socket, 2, json!({"agentID":agent,"direction":0}))?;
    let items = look["cells"][0]["resources"].as_array().ok_or("missing cell")?;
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

A successful pickup prints `taken` and the stock in `inventory.resources`. The response to INVENTORY directly contains `resources`, possibly empty. A KO ends this demonstration. In a continuous game loop, use its reason and a new observation to choose the next action.
