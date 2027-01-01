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

The Qt 6 desktop client supports direct messages and a members-only family chat on a self-hosted XMPP server. The development build uses four test accounts. Each account keeps its own SQLite history and drafts. Conversations are grouped by day.

In direct chats, two checks mean the recipient’s client confirmed delivery. In the family chat, one check means the room confirmed the message. Neither indicates who has read it.

On the [OpenStreetMap](https://www.openstreetmap.org/about) map, you can mark the PC’s location by hand or search for a place with Photon. You can rename the marker, use a temporary location or associate a point with a Wi-Fi profile. With NetworkManager, reconnecting to that profile restores the saved point. For mobile hotspots, choose “Solo per ora” to keep the location temporary.

In Lab 05, the PC’s position stays local until you confirm “Condividi punto” in the family room. Each shared marker shows the latest update time. When markers overlap, Nivalis separates the labels and draws a line from each one to its location. The offline demo uses simulated contacts.

The desktop client repeats the selected point every minute while sharing is active. It cannot track movement. “Interrompi” stops sharing. If the connection drops, other Nivalis clients remove stale points after about two and a half minutes.

Android development is planned after the desktop client is working. There is no packaged release yet.

## Planned features

- **Messaging** — Desktop notifications and history synchronization across devices.
- **Location sharing** — Each person can enable continuous sharing on Android and pause it at any time. Updates are designed to slow down when the phone is stationary to save battery.
- **Photos and documents** — Take a picture, select one from the gallery or attach a document. Photos can be sent in their original quality.

## Privacy and hosting

**Use test data only.** During testing, Prosody denied a non-member access to the family room while direct messaging remained available. After admission, the new member could see recent messages sent before they joined. Check the room’s history settings before inviting someone.

The desktop client requires TLS for XMPP connections. Messages are readable by the server operator and stored locally in plain text. Anyone using the same Linux account can open the local history. Saved places and Wi-Fi profile identifiers are stored locally in plain text.

The server and everyone in the room can receive your coordinates and the update time, including people who enter while sharing is active. The point update leaves out the PC name, Wi-Fi profile and local address note. Nivalis keeps received points in memory. Other clients and the server may retain copies.

The map requests tiles from OpenStreetMap for the visible area. Pressing “Cerca” or Enter in the address search sends the search text to the public Photon service, which also sees the client’s IP address. To keep an address out of search requests, select the point directly on the map.

## License

Nivalis is licensed under the [GNU General Public License, version 3 only](LICENSE).

Project by [Klod Cripta](https://github.com/KlodCripta).
