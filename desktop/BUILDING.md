# Nivalis for GNU/Linux · Lab 04

This GNU/Linux development build supports direct messages and a private XMPP group chat. The map supports a local PC position. Only the demo shows simulated contacts.

## Build and test

Use CMake 3.21 or newer, Ninja, a C++20 compiler, pkg-config, QXmpp for Qt 6 (QXmppQt6 1.10 or later) and Qt 6.5 or newer. The build looks for Core, Gui, Quick, Qml, Positioning, Location, Sql, Network, Xml, DBus and Test. Runtime dependencies include the Qt Quick, Qt Quick Controls (Basic), Qt Location and Qt Positioning QML modules, the Qt OSM geoservices plugin, a TLS backend with system trust anchors, the Qt SQLite driver and a Qt platform plugin. KDE and LXQt are optional.

From this directory, run each step after the previous one succeeds.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

Tests use temporary databases, the offscreen platform and the itemsoverlay map plugin. They cover local history, drafts, receiving a duplicate, recovering from a failed database operation and preventing submissions while disconnected. They do not connect to a real server.

## Local PC name

The PC marker defaults to the short system hostname read at startup, with “PC · locale” as a fallback. No login name is added. Open “Posizione PC” → “Rinomina PC” to override it. Save an empty field to restore automatic naming. Only the override is stored in device-lab04.ini under the local NivalisLab data directory, shared by demo and test profiles of this Linux user. Already open windows for other accounts read the new label on their next launch. Renaming does not change the system hostname, Wi-Fi associations or XMPP identity. The label stays local.

## Local PC position

Use the “Posizione PC” button to select a point, or right-click the map and choose “Imposta qui la posizione del PC”. With the crosshair, pan and zoom before selecting “Avanti”. Enter a name and optionally a local note. Editing the note does not move the pin. “Solo per ora” sets a temporary point without modifying any stored association.

On Linux with NetworkManager, the application reads the primary Wi-Fi profile via the system D-Bus. On a new profile the dialog invites you to select a place. “Casa” is suggested until the first association is saved. “Associa a questa rete” stores the profile UUID, place name, optional address and coordinates in the current account's plain SQLite database. Later visits to that profile restore the point automatically. Use “Posizione PC” to update or forget the current association. Hiding a point is temporary. Forgetting the association removes the row from the database, without a secure erase guarantee.

A network profile is a hint, not proof of physical location. Avoid saving mobile hotspots and profiles used at multiple sites. Recreating a profile can require a new association. With no recognized Wi-Fi profile, set a temporary point manually. Network changes outside NetworkManager may not be detected.

This build does not use GeoClue or transmit locations to XMPP. OpenStreetMap tile requests can reveal the area being viewed. Use sample locations for testing.

## Optional online place search

Select “Posizione PC” → “Cerca indirizzo”. Pressing “Cerca” or Enter submits the text to the public [Photon demo](https://github.com/komoot/photon) over HTTPS. The service receives the query and can see the client's IP address. Search is explicit and has no type-ahead requests. The search starts blank and never submits the local note, profile identifiers, map center or chat data. For sensitive locations use the manual map picker.

Select a result, check the crosshair and pan to correct it if needed. Press “Avanti”, then “Solo per ora” to test a location without replacing an existing Wi-Fi association. Permanent changes require the separate association or update button. The suggested name comes from the chosen result. Edit it before saving. The search does not create a query history.

The demo service is for very occasional lookups. Deploy a dedicated Photon instance for wider distribution. Search data © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright). Tests use a simulated HTTP response and make no live requests.

## Desktop shortcuts

Right-click a message to copy the full text or just the selection. Right-click the composer to edit a draft or the password field to paste or clear it. Shift+F10 opens the focused input menu. Right-click the map to copy coordinates or change the center. Escape closes a menu.

## Live test

Provision test1 through test4 on an XMPP server with STARTTLS and a certificate trusted for its domain. Create a persistent, hidden, members-only MUC room at `famiglia@conference.xmpp.example.org`. Assign ownership to test1 and membership to test2 and test3. Leave test4 unaffiliated for the access check. Replace the documentation address and domain below with your test environment. Run once for each account in separate terminals.

```sh
./build/nivalis --account test1 --domain xmpp.example.org --host 192.0.2.10
./build/nivalis --account test2 --domain xmpp.example.org --host 192.0.2.10
```

Enter the password in the app. Each window starts on the Famiglia tab. Wait for “Nel gruppo”, send a short message and reply from a different account. Confirm that each window shows one copy per message. A single check in Famiglia means the room echoed the message. It does not confirm delivery to each member. Try a direct message in the adjacent tab and verify that the group does not receive it. Check that test4 receives a membership error and can still use direct chats.

The room uses the account name as a nickname. This lab maps only the four known nicknames to profile labels. A nickname alone cannot verify the sender's account. Use controlled test accounts only. Prosody enforces room membership. The client handles recent room history supplied on join, deduplicating by sender and message ID. Full MAM synchronization, attachments, automatic retries and GPS are outside this build. A pending message may have reached the server. Check before resending.

## Timestamps and delivery

The conversation uses local calendar dates. Today and yesterday appear as “Oggi” and “Ieri”. Older days show the full date. Each bubble retains its local time. Delayed messages use the XMPP delay timestamp when available.

Hover over a status icon for details. In direct chats ✓ means the message was sent, and ✓✓ means the recipient's client sent a delivery receipt ([XEP-0184](https://xmpp.org/extensions/xep-0184.html)). A receipt does not indicate that a person read the message. A message can remain at ✓ if the peer does not send a receipt or the receipt is lost. No read markers are sent. The clock marks a pending send and ! indicates a rejected or uncertain send. Verify before retrying.

For a live check, keep test1 connected, disconnect test2 and send a new direct message from test1. Verify that only one check appears until test2 reconnects. With both clients running this build, expect two checks once test2 stores the message. Reopen test1 and check that the status persisted. Earlier messages retain their recorded states.

## Local data

Running without options opens the offline messaging demo. To customize the four sample names, pass a JSON array with the local user first using --profile /path/to/names.private.json. Keep personal profiles and launchers outside the public source tree.

SQLite stores plain text in the user data directory under NivalisLab/xmpp-lab04 or NivalisLab/demo-lab04. Each account has its own directory. Drafts are saved on switching threads or closing the window normally. The app does not save passwords to disk. A person using the same Linux account can access history without the XMPP password. The XMPP server may retain message contents. Use test data only.

The map requests tiles from OpenStreetMap. Map data © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright). Before distribution, review the [tile usage policy](https://operations.osmfoundation.org/policies/tiles/) and select a suitable tile service for the deployment.
