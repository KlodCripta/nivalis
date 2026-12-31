# Nivalis for GNU/Linux · Lab 02

This development build supports one-to-one text chats between four test accounts. The map uses simulated coordinates in Milan. The group chat is available in the local demo only.

## Build and test

Use CMake 3.21 or newer, Ninja, a C++20 compiler, pkg-config, QXmpp for Qt 6 (QXmppQt6 1.10 or later) and Qt 6.5 or newer. The build looks for Core, Gui, Quick, Qml, Positioning, Location, Sql, Network, Xml and Test. Runtime dependencies include the Qt Quick, Qt Quick Controls (Basic), Qt Location and Qt Positioning QML modules, the Qt OSM geoservices plugin, a TLS backend with system trust anchors, the Qt SQLite driver and a Qt platform plugin. KDE and LXQt are optional.

From this directory, run each step after the previous one succeeds.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

Tests use temporary databases, the offscreen platform and the itemsoverlay map plugin. They cover local history, drafts, receiving a duplicate, recovering from a failed database operation and preventing submissions while disconnected. They do not connect to a real server.

## Desktop shortcuts

Right-click a message to copy the full text or just the selection. Right-click the composer to edit a draft or the password field to paste or clear it. Shift+F10 opens the focused input menu. Right-click the map to copy coordinates or change the center. Escape closes a menu.

## Live test

Provision test1 and test2 on an XMPP server with STARTTLS and a certificate trusted for its domain. Replace the documentation address and domain below with your test environment. Run once for each account in separate terminals.

```sh
./build/nivalis --account test1 --domain xmpp.example.org --host 192.0.2.10
./build/nivalis --account test2 --domain xmpp.example.org --host 192.0.2.10
```

Enter the password in the app. Each window starts on the other account's tab. Type a short message and press Enter. Reply from the other window. Confirm both directions on the receiving side. A server acknowledgement does not prove delivery or reading by the recipient. Each profile handles direct text chats with the other three test accounts only. No MAM sync, MUC, presence display, attachments, automatic retries or GPS. A message left pending when the app closes has an uncertain outcome. Check with the recipient before resending.

## Local data

Running without options opens the offline messaging demo. To customize the four sample names, pass a JSON array with the local user first using --profile /path/to/names.private.json. Keep personal profiles and launchers outside the public source tree.

SQLite stores plain text in the user data directory under NivalisLab/xmpp-lab02 or NivalisLab/demo-lab02. Each account has its own directory. Drafts are saved on switching threads or closing the window normally. The app does not save passwords to disk. A person using the same Linux account can access history without the XMPP password. The XMPP server may retain message contents. Use test data only.

The map requests tiles from OpenStreetMap. Map data © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright). Before distribution, review the [tile usage policy](https://operations.osmfoundation.org/policies/tiles/) and select a suitable tile service for the deployment.
