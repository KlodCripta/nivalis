<p align="center">
  <img src="assets/nivalis-banner.png" width="720" alt="Nivalis — Open Source Messenger &amp; Family Locator">
</p>

<h1 align="center">Nivalis</h1>
<p align="center"><strong>Open Source Messenger &amp; Family Locator</strong></p>
<p align="center">GNU/Linux · Android planned · Self-hosted · <a href="LICENSE">GPL-3.0-only</a></p>

Nivalis brings family chat and a shared map into one window. The GNU/Linux client connects to your own [Prosody](https://prosody.im/) XMPP server. You decide who can join the family room.

**GNU/Linux Alpha 2.1** · `v0.1.0-alpha.2.1` · [Build and install](desktop/BUILDING.md) · [Guida in italiano](LEGGIMI.txt)

This is a source prerelease for testing. Use test accounts, sample messages and public landmarks. Android is planned.

## Try it on GNU/Linux

Install the [build dependencies](desktop/BUILDING.md#requirements) first. From the repository root or the extracted source directory, build the client and run the three test suites. Then launch the demo.

```sh
bash ./prepara.sh
bash ./avvia-alpha.sh demo
```

The demo uses simulated contacts and needs no XMPP account. The map can still request tiles online.

For a real session, run `bash ./avvia-alpha.sh` and enter an existing account, your XMPP domain and the other family members’ usernames. Set up a members-only room on the server before sharing a location. See the [two-client test](desktop/BUILDING.md#live-test) for details.

## What you can test

**Chat.** Switch between the family room and direct conversations. Each account keeps its own SQLite history, drafts and unread counts. In a direct conversation, two checks mean the recipient’s client acknowledged delivery. In the family room, one check means the room echoed the message. Neither confirms that someone read it.

**Map.** Pick a point on [OpenStreetMap](https://www.openstreetmap.org/about) or search for a place with Photon. Save a point against a NetworkManager Wi-Fi profile to restore it locally when you reconnect. For a mobile hotspot, choose “Solo per ora” so the same network won’t place you at an old address.

**Location sharing.** Select “Condividi punto” and confirm to share with the family room. The client sends the selected point and a timestamp every minute. The time shows the latest update of a manual point. The PC does not track movement. When markers overlap, labels move apart and lines connect them to their coordinates.

**Desktop.** Press Ctrl+, to choose Italian or English, preview Midnight, Nordic, Snow and Frozen Forest, or set local aliases and avatars. Notifications, automatic sign-in, password storage in the system keyring, autostart and tray integration are configurable.

With the tray icon enabled and available, closing the window hides Nivalis and keeps sharing active. Use “Interrompi” to stop sharing or “Esci” to quit. Ctrl+Q quits from the main window. Sharing stays off after reconnection until you confirm again. Following an unexpected disconnect, remote points expire after about 150 seconds without updates.

## Privacy and hosting

The client requires TLS for XMPP connections. The server operator can read messages. Anyone with access to the same Linux account can open local history. Messages, saved places and Wi-Fi profile identifiers are stored locally in plain text.

The server and everyone in the room can receive your coordinates and the update time, including people who enter while sharing is active. The point update leaves out the PC name, Wi-Fi profile and local address note. Nivalis keeps received points in memory. Other clients and the server may retain copies.

Room access is controlled by the server. In testing, Prosody denied a non-member access to the family room while direct messaging remained available. After admission, the new member could see recent messages sent before they joined. Check room history settings before inviting someone.

The map requests tiles from OpenStreetMap for the visible area. Pressing “Cerca” or Enter in the address search sends the search text to the public Photon service, which also sees the client’s IP address. To keep an address out of search requests, select the point directly on the map.

## Planned work

- Optional automatic sharing and a last known position with its timestamp.
- An Android client with location updates and a way to pause sharing.
- Photo and document attachments, plus history synchronization across devices.

## License

Nivalis is licensed under the [GNU General Public License, version 3 only](LICENSE).

Project by [Klod Cripta](https://github.com/KlodCripta).
