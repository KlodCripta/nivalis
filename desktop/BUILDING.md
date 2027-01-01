# Nivalis for GNU/Linux · Lab 03

This GNU/Linux development build supports direct messages and a private XMPP group chat. The map uses simulated coordinates in Milan.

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

Provision test1 through test4 on an XMPP server with STARTTLS and a certificate trusted for its domain. Create a persistent, hidden, members-only MUC room at `famiglia@conference.xmpp.example.org`. Assign ownership to test1 and membership to test2 and test3. Leave test4 unaffiliated for the access check. Replace the documentation address and domain below with your test environment. Run once for each account in separate terminals.

```sh
./build/nivalis --account test1 --domain xmpp.example.org --host 192.0.2.10
./build/nivalis --account test2 --domain xmpp.example.org --host 192.0.2.10
```

Enter the password in the app. Each window starts on the Famiglia tab. Wait for “Nel gruppo”, send a short message and reply from a different account. Confirm that each window shows one copy per message. “Confermato dal gruppo” indicates an echo from the room. Individual read receipts are unavailable. Try a direct message in the adjacent tab and verify that the group does not receive it. Check that test4 receives a membership error and can still use direct chats.

The room uses the account name as a nickname. This lab maps only the four known nicknames to profile labels. A nickname alone cannot verify the sender's account. Use controlled test accounts only. Prosody enforces room membership. The client handles recent room history supplied on join, deduplicating by sender and message ID. Full MAM synchronization, attachments, automatic retries and GPS are outside this build. A pending message may have reached the server. Check before resending.

## Local data

Running without options opens the offline messaging demo. To customize the four sample names, pass a JSON array with the local user first using --profile /path/to/names.private.json. Keep personal profiles and launchers outside the public source tree.

SQLite stores plain text in the user data directory under NivalisLab/xmpp-lab03 or NivalisLab/demo-lab03. Each account has its own directory. Drafts are saved on switching threads or closing the window normally. The app does not save passwords to disk. A person using the same Linux account can access history without the XMPP password. The XMPP server may retain message contents. Use test data only.

The map requests tiles from OpenStreetMap. Map data © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright). Before distribution, review the [tile usage policy](https://operations.osmfoundation.org/policies/tiles/) and select a suitable tile service for the deployment.
