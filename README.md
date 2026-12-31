<p align="center">
  <img src="assets/nivalis-banner.png" width="720" alt="Nivalis — Open Source Messenger &amp; Family Locator">
</p>

<h1 align="center">Nivalis</h1>
<p align="center"><strong>Open Source Messenger &amp; Family Locator</strong></p>
<p align="center">GNU/Linux · Android · Self-hosted · <a href="LICENSE">GPL-3.0-only</a></p>

Nivalis is a family messenger in development for GNU/Linux and Android. The design places the map above the conversation so family members can check each other’s last shared locations and agree on a meeting point without switching screens.

Each family will run its own [Prosody](https://prosody.im/) XMPP server and decide who can join, where files are stored and how long they are kept.

## Development status

**GNU/Linux · 0.0.1-dev** · [Build and test the desktop client](desktop/BUILDING.md)

The Qt 6 client supports direct text messages between four test accounts on a self-hosted XMPP server. Selecting a marker opens the corresponding conversation. Each account keeps its own SQLite history and drafts.

Two GNU/Linux clients exchanged messages over a local network using Prosody. A message sent while the recipient was offline appeared once in the correct conversation after reconnection.

The map uses simulated positions. The family group is available in the local demo only. Android development is planned after the desktop client is working. There is no packaged release yet.

## Planned features

- **Messaging** — A family group and one-to-one conversations, with notifications and chat history across devices.
- **Map** — An [OpenStreetMap](https://www.openstreetmap.org/about) view with a timestamp for each marker. Selecting a person opens the corresponding chat.
- **Location sharing** — Each person can enable continuous sharing on Android and pause it at any time. Updates are designed to slow down when the phone is stationary to save battery.
- **Photos and documents** — Take a picture, select one from the gallery or attach a document. Photos can be sent in their original quality.

## Privacy and hosting

Use test data only. The desktop client requires TLS for XMPP connections. Messages are readable by the server operator and stored locally in plain text. Anyone using the same Linux account can open the local history. The map requests tiles from OpenStreetMap for the visible area.

## License

Nivalis is licensed under the [GNU General Public License, version 3 only](LICENSE).

Project by [Klod Cripta](https://github.com/KlodCripta).
