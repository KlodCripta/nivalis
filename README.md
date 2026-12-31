<p align="center">
  <img src="assets/nivalis-banner.png" width="720" alt="Nivalis — Open Source Messenger &amp; Family Locator">
</p>

<h1 align="center">Nivalis</h1>
<p align="center"><strong>Open Source Messenger &amp; Family Locator</strong></p>
<p align="center">GNU/Linux · Android · Self-hosted · <a href="LICENSE">GPL-3.0-only</a></p>

Nivalis is a family messenger in development for GNU/Linux and Android. The design places the map above the conversation so family members can check each other’s last shared locations and agree on a meeting point without switching screens.

Each family will run its own [Prosody](https://prosody.im/) XMPP server and decide who can join, where files are stored and how long they are kept.

## Development status

**First milestone · Alpha 0.0.1**

Development started with an experimental XMPP desktop client. The first milestone is a working exchange between a GNU/Linux computer and an Android phone. Both devices should be able to send and receive messages. The desktop map should display the phone’s last shared position and the time it was recorded.

There is no installable release yet.

## Planned features

- **Messaging** — A family group and one-to-one conversations, with notifications and chat history across devices.
- **Map** — An [OpenStreetMap](https://www.openstreetmap.org/about) view with a timestamp for each marker. Selecting a person opens the corresponding chat.
- **Location sharing** — Each person can enable continuous sharing on Android and pause it at any time. Updates are designed to slow down when the phone is stationary to save battery.
- **Photos and documents** — Take a picture, select one from the gallery or attach a document. Photos can be sent in their original quality.

## Privacy and hosting

The planned clients will use TLS for connections to the server. Messages and shared locations will be readable by the server operator. End-to-end encryption is outside the scope of the first release.

## License

Nivalis is licensed under the [GNU General Public License, version 3 only](LICENSE).

Project by [Klod Cripta](https://github.com/KlodCripta).
