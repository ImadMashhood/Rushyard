//! One private match. Unreal owns the loopback listener and all game state.
//! The invitation only selects a built-in relay and an ephemeral public key.
//! Its last 96 bits authenticate the guest inside the encrypted QUIC stream.
use data_encoding::BASE32_NOPAD;
use iroh::{Endpoint, EndpointAddr, EndpointId, endpoint::presets};
use tokio::{
    io::{AsyncReadExt, AsyncWriteExt},
    net::TcpStream,
    time::{Duration, timeout},
};
type Result<T> = std::result::Result<T, Box<dyn std::error::Error + Send + Sync>>;
const PROTOCOL: &[u8] = b"rushyard/1";

#[tokio::main(worker_threads = 2)]
async fn main() -> Result<()> {
    let port: u16 = std::env::args()
        .nth(1)
        .ok_or("missing local port")?
        .parse()?;
    let mut game = TcpStream::connect(("127.0.0.1", port)).await?;
    game.set_nodelay(true)?;
    let role = game.read_u8().await?;
    let mut join = [0u8; 72];
    if role == 1 {
        game.read_exact(&mut join).await?;
    } else if role != 0 {
        return Err("invalid role".into());
    }
    let builder = Endpoint::builder(presets::N0);
    let builder = if std::env::var_os("RUSH_RELAY_ONLY").is_some() {
        builder.clear_ip_transports()
    } else {
        builder
    };
    let ep = builder
        .clear_address_lookup()
        .alpns(if role == 0 {
            vec![PROTOCOL.to_vec()]
        } else {
            vec![]
        })
        .bind()
        .await?;
    let mut relays = iroh::endpoint::default_relay_mode()
        .relay_map()
        .urls::<Vec<_>>();
    relays.sort();
    let (conn, mut send, mut recv) = if role == 0 {
        timeout(Duration::from_secs(25), ep.online()).await?;
        let addr = ep.addr();
        let home = addr.relay_urls().next().ok_or("no relay")?;
        let secret = rand::random::<[u8; 12]>();
        let mut room = vec![
            relays
                .iter()
                .position(|r| r == home)
                .ok_or("relay unavailable")? as u8,
        ];
        room.extend(ep.id().as_bytes());
        room.extend(secret);
        game.write_all(BASE32_NOPAD.encode(&room).as_bytes())
            .await?;
        loop {
            let mut disconnected = [0u8; 1];
            let incoming = tokio::select! {
                r=ep.accept()=>r.ok_or("closed")?,
                _=game.read(&mut disconnected)=>return Ok(()),
            };
            let check = async {
                let c = incoming.await?;
                let (tx, mut rx) = c.accept_bi().await?;
                let mut token = [0u8; 12];
                rx.read_exact(&mut token).await?;
                if token != secret {
                    return Err("invalid invitation".into());
                }
                Ok::<_, Box<dyn std::error::Error + Send + Sync>>((c, tx, rx))
            };
            if let Ok(Ok(valid)) = timeout(Duration::from_secs(7), check).await {
                break valid;
            }
        }
    } else {
        let code = BASE32_NOPAD.decode(&join)?;
        let id = EndpointId::from_bytes(code[1..33].try_into()?)?;
        let relay = relays.get(code[0] as usize).ok_or("unknown relay")?.clone();
        let addr = EndpointAddr::new(id).with_relay_url(relay);
        let c = timeout(Duration::from_secs(25), ep.connect(addr, PROTOCOL)).await??;
        let (mut tx, rx) = c.open_bi().await?;
        tx.write_all(&code[33..]).await?;
        (c, tx, rx)
    };
    game.write_all(b"+").await?;
    let (mut local_in, mut local_out) = game.split();
    tokio::select! {
        _=tokio::io::copy(&mut local_in,&mut send)=>{},
        _=tokio::io::copy(&mut recv,&mut local_out)=>{},
        _=conn.closed()=>{},
    }
    conn.close(0u32.into(), b"left");
    ep.close().await;
    Ok(())
}
