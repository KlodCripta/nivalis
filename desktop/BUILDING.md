# Nivalis for GNU/Linux · Alpha 2.1

This source prerelease includes the Qt desktop client. To try the demo you only need the client. Live chat and point sharing require an XMPP server, existing accounts and a members-only family room.

## Requirements

- CMake 3.21 or newer, Ninja, a C++20 compiler and pkg-config.
- Qt 6.5 or newer with Core, Gui, Widgets, Quick, Qml, Positioning, Location, Sql, Network, Xml, DBus and Test.
- QXmpp for Qt 6, available as `QXmppQt6` version 1.10 or later through pkg-config.
- At runtime, the Qt Quick, Qt Quick Controls (Basic), Qt Location and Qt Positioning QML modules, the Qt OSM geoservices plugin, a TLS backend with system trust anchors, the Qt SQLite driver and a Qt platform plugin for your desktop session.
- The helper scripts use Bash. The updater also uses `pgrep`. NetworkManager enables Wi-Fi recognition. Saving passwords requires `secret-tool` and an unlocked Secret Service keyring. Manual sign-in works without them.

## Build and test

Start in the repository root or in the extracted GitHub source directory. Use the helper to build a Debug version in `desktop/build` and run the tests.

```sh
bash ./prepara.sh
```

The three suites use temporary databases, the offscreen platform and the itemsoverlay map plugin. They cover history and drafts, map and chat interactions, language and theme settings, and explicit application exit. They do not connect to a real server.

Launch a demo with simulated contacts or open the account setup dialog.

```sh
bash ./avvia-alpha.sh demo
```

```sh
bash ./avvia-alpha.sh profili
```

Run `bash ./avvia-alpha.sh` to open your last profile. The public launcher is named `avvia-alpha.sh` so a local, ignored `avvia.sh` can stay private.

## Install or update

For a per-user installation, close all running Nivalis profiles. From the repository root, run the following command without sudo.

```sh
bash ./aggiorna.sh
```

This checks for running clients, builds the application, runs the tests and installs into `~/.local`. An existing installation is backed up under `$XDG_STATE_HOME/nivalis-backups` or `~/.local/state/nivalis-backups`. The backup covers the executable, icon, desktop entry and license. Back up your [profile data](#local-data) separately with Nivalis closed.

To launch, select **Nivalis Alpha** from the application menu or run `"$HOME/.local/bin/nivalis-alpha"`. Check the installed version with `"$HOME/.local/bin/nivalis-alpha" --version`. Enable autostart from the installed application so it uses the correct executable path.

To restore an older installation, exit all profiles and copy the contents of the program backup directory reported by the updater back into `~/.local`, preserving subdirectories. To uninstall, disable autostart and review `desktop/build/install_manifest.txt` for the installed files.

### Manual CMake alternative

From the repository root, run each command after the previous one succeeds. The final install step does not make a backup.

```sh
cmake -S desktop -B desktop/build -G Ninja -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON
cmake --build desktop/build --parallel 2
ctest --test-dir desktop/build --output-on-failure
cmake --install desktop/build --prefix "$HOME/.local"
```

## Changes in Alpha 2.1

Quit and Ctrl+Q save the draft and explicitly exit the application event loop, including when the window is already hidden. Closing the window with the tray enabled still hides it. The regression test disables automatic exit on the last closed window and verifies that the application event loop returns before the timeout.

## Changes in Alpha 2

The application still uses the Alpha 1 profile directories and database format. The interface reads the saved language as a boolean on restart. Appearance previews each choice in the main window and a sample conversation. Cancel restores the saved theme. Native dialogs follow the Linux desktop.

Snow and Nordic adapt the original [Nivalis stylesheets](https://github.com/KlodCripta/nivalis-legacy/tree/main/themes) by Klod Cripta to Qt Quick. [Frozen Forest](https://github.com/KlodCripta/frozen-forest-theme) is a separate palette by the same author. Midnight remains the default. Marker colours distinguish family members across themes. The map and search credits support keyboard focus, hover and press feedback.

With a working tray icon enabled, closing or minimizing hides the window. Sharing continues until stopped. Use the tray menu to stop sharing or quit. Ctrl+Q exits from the main window. With no tray icon, closing exits. Choosing a position and sharing it are separate actions.

## Alpha profiles and desktop integration

The application accepts existing accounts on one XMPP domain per profile. Use the GUI or pass `--account alex --domain xmpp.example.org --contacts anna,teo`. Add `--host` with a numeric address when necessary. Use lowercase ASCII account names. Chat partners must use their local usernames as room nicknames. The account list does not create or remove server accounts or change room membership. The room remains famiglia@conference.DOMAIN. Local aliases and avatars never change these identifiers. A removed contact’s old group entries remain marked as former contact. Re-adding that login restores access to the direct thread, draft and unread count.

Press `Ctrl+,` to open preferences. Choose a language and theme, configure notifications, manage the tray and set up automatic login. Autostart is per Linux user. Each profile has its own lock, database, theme and preferences. Optional avatar imports store only a resized copy. Wi-Fi associations and device names from the previous lab are not imported. Back up the data directories with the app closed. Avoid sharing the Linux account with anyone who should not see the local chats.

A transient disconnect schedules reconnection at 2, 4, 8, 16, 32 and then 60 second intervals. Cancel or log out to stop. After reconnection the room is rejoined and sharing stays disabled. The client never resends uncertain messages automatically. A filled peer dot shows room presence only. Notifications omit message bodies. Old delayed messages can increment unread counts without producing a desktop alert.

## Local PC name

The PC marker defaults to the short system hostname read at startup, with “PC · locale” as a fallback. No login name is added. Open “Posizione PC” → “Rinomina PC” to override it. Save an empty field to restore automatic naming. Only the override is stored in device.ini under the local NivalisAlpha data directory, shared by demo and test profiles of this Linux user. Already open windows for other accounts read the new label on their next launch. Renaming does not change the system hostname, Wi-Fi associations or XMPP identity. The label stays local.

## Local PC position

Use the “Posizione PC” button to select a point, or right-click the map and choose “Imposta qui la posizione del PC”. With the crosshair, pan and zoom before selecting “Avanti”. Enter a name and optionally a local note. Editing the note does not move the pin. “Solo per ora” sets a temporary point without modifying any stored association.

On Linux with NetworkManager, the application reads the primary Wi-Fi profile via the system D-Bus. On a new profile the dialog invites you to select a place. “Casa” is suggested until the first association is saved. “Associa a questa rete” stores the profile UUID, place name, optional address and coordinates in the current account's plain SQLite database. Later visits to that profile restore the point automatically. Use “Posizione PC” to update or forget the current association. Hiding a point is temporary. Forgetting the association removes the row from the database, without a secure erase guarantee.

A network profile is a hint. It cannot verify your physical location. Avoid saving mobile hotspots and profiles used at multiple sites. Recreating a profile can require a new association. With no recognized Wi-Fi profile, set a temporary point manually. Network changes outside NetworkManager may not be detected.

This build does not use GeoClue. Choosing a position or restoring a Wi-Fi association leaves sharing off. OpenStreetMap tile requests can reveal the area being viewed. Use sample locations for testing.

## Testing point sharing

Use fictional places and a controlled, members-only test room. Launch two different test accounts as described below. Once both show “Nel gruppo”, pick a public landmark on one PC with “Posizione PC” and “Solo per ora”. Click “Condividi punto”, review the coordinates and confirm. In the other window, select the sender’s chat to center on the marker. In the family chat, “Ricentra” frames the available points. Check that “Interrompi” removes the marker, and that changing the selected point or switching detected Wi-Fi profiles ends sharing. Signing back in requires a fresh confirmation. The demo has no sharing controls.

To check overlapping markers, select the same public landmark in both windows and enable sharing in both. Each window should report one received point. The labels should sit side by side, with a line to each selected coordinate. Stop sharing in one window and check that the other keeps its local marker and removes the remote one.

While enabled, a directed XMPP presence update to the sender’s own room occupant address carries a custom point extension (urn:nivalis:room-point:1). It contains latitude, longitude and the update time in Unix milliseconds. The one-minute refresh repeats the manually chosen point. The timestamp shows when the client refreshed the point. The PC does not measure its location. Keep device clocks in sync. Recipients discard stale points after about 150 seconds and clear them on room exit. A network failure may delay withdrawal. A mobile hotspot can move without any change in its profile.

The server and all occupants of the room can receive the point, including new arrivals while it is active. The server must enforce members-only access. The client checks its own affiliation but does not audit the room configuration. When the server omits real JIDs, names are based on room nicknames. Do not use this prototype to verify anyone’s identity or whereabouts. The location extension omits the hostname, network identifiers, place label and address. Nivalis keeps incoming markers in memory and sends no chat message for location changes. The server and other clients may retain data.

## Optional online place search

Select “Posizione PC” → “Cerca indirizzo”. Pressing “Cerca” or Enter submits the text to the public [Photon demo](https://github.com/komoot/photon) over HTTPS. The service receives the query and can see the client's IP address. Search is explicit and has no type-ahead requests. The search starts blank and never submits the local note, profile identifiers, map center or chat data. For sensitive locations use the manual map picker.

Select a result, check the crosshair and pan to correct it if needed. Press “Avanti”, then “Solo per ora” to test a location without replacing an existing Wi-Fi association. Permanent changes require the separate association or update button. The suggested name comes from the chosen result. Edit it before saving. The search does not create a query history.

The demo service is for very occasional lookups. Deploy a dedicated Photon instance for wider distribution. Search data © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright). Tests use a simulated HTTP response and make no live requests.

## Desktop shortcuts

Right-click a message to copy the full text or just the selection. Right-click the composer to edit a draft or the password field to paste or clear it. Shift+F10 opens the focused input menu. Right-click the map to copy coordinates or change the center. Escape closes a menu.

## Live test

Provision test1 through test4 on an XMPP server with STARTTLS and a certificate trusted for its domain. Create a persistent, hidden, members-only MUC room at `famiglia@conference.xmpp.example.org`. Assign ownership to test1 and membership to test2 and test3. Leave test4 unaffiliated for the access check. Replace the documentation address and domain below with your test environment. Run once for each account in separate terminals.

```sh
./desktop/build/nivalis --account test1 --domain xmpp.example.org --host 192.0.2.10
./desktop/build/nivalis --account test2 --domain xmpp.example.org --host 192.0.2.10
```

Enter the password in the app. Each window starts on the Famiglia tab. Wait for “Nel gruppo”, send a short message and reply from a different account. Confirm that each window shows one copy per message. A single check in Famiglia means the room echoed the message. It does not confirm delivery to each member. Try a direct message in the adjacent tab and verify that the group does not receive it. Check that test4 receives a membership error and can still use direct chats.

The room uses the account name as a nickname. Only nicknames in the active local profile appear in chats. Enter all peers explicitly. A nickname alone cannot verify the sender's account. Use controlled test accounts only. Prosody enforces room membership. The client handles recent room history supplied on join, deduplicating by sender and message ID. Full MAM synchronization, attachments, automatic message resending and GPS are outside this build. A pending message may have reached the server. Check before resending.

## Timestamps and delivery

The conversation uses local calendar dates. Today and yesterday appear as “Oggi” and “Ieri”. Older days show the full date. Each bubble retains its local time. Delayed messages use the XMPP delay timestamp when available.

Hover over a status icon for details. In direct chats ✓ means the message was sent, and ✓✓ means the recipient's client sent a delivery receipt ([XEP-0184](https://xmpp.org/extensions/xep-0184.html)). A receipt does not indicate that a person read the message. A message can remain at ✓ if the peer does not send a receipt or the receipt is lost. No read markers are sent. The clock marks a pending send and ! indicates a rejected or uncertain send. Verify before retrying.

For a live check, keep test1 connected, disconnect test2 and send a new direct message from test1. Verify that only one check appears until test2 reconnects. With both clients running this build, expect two checks once test2 stores the message. Reopen test1 and check that the status persisted. Earlier messages retain their recorded states.

## Local data

Running without options opens the last account or the setup dialog. Use --setup to change profile, --demo for the local demo. To customize the four sample names, pass a JSON array with the local user first using --profile /path/to/names.private.json. Keep personal profiles and launchers outside the public source tree.

Account configuration normally lives in `~/.config/NivalisAlpha`. SQLite stores plain text under `~/.local/share/NivalisAlpha/xmpp` or `~/.local/share/NivalisAlpha/demo`. Custom XDG paths can change these locations. Each account has its own directory. Drafts are saved on switching threads or closing the window normally. Optional password storage uses secret-tool and a Secret Service backend. Passwords are never stored in the application database or preferences. A person using the same Linux account can access history without the XMPP password. The XMPP server may retain message contents. Use test data only.

The map requests tiles from OpenStreetMap. Map data © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright). Before distribution, review the [tile usage policy](https://operations.osmfoundation.org/policies/tiles/) and select a suitable tile service for the deployment.
