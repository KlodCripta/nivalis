# Nivalis for GNU/Linux

This development build runs a local demo. The main window shows four simulated positions in Milan, a family chat and three direct conversations. Selecting your own marker returns to the family chat.

## Build and test

Use CMake 3.21 or newer, Ninja, a C++20 compiler and Qt 6.5 or newer. The build looks for Core, Gui, Quick, Qml, Positioning, Location, Sql and Test. The runtime also needs the Qt Quick, Qt Location and Qt Positioning QML modules, the Qt OSM geoservices plugin, the SQLite driver for Qt and a Qt platform plugin for the desktop session. No KDE or LXQt library is required.

From this directory, run each step after the previous one succeeds.

```sh
cmake -S . -B build -G Ninja
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
./build/nivalis
```

Tests use temporary databases. The UI test uses the Qt offscreen platform and itemsoverlay map plugin, so it requests no map tiles. A desktop session is needed to check the actual map, input devices and display scaling.

## Local data

Pass `--profile /path/to/names.private.json` to change the four demo names. Use a JSON array with four short display names, with the local user first. Keep personal profiles outside the source tree. Changing the names or their order chooses a different demo database.

The preloaded examples are part of the interface. New messages are saved locally on submission. Drafts are saved on switching threads or closing the window normally. The unencrypted SQLite database is under `$XDG_DATA_HOME/NivalisLab/demo-v1/` (usually `~/.local/share/NivalisLab/demo-v1/`). Only use test messages. No messages are delivered to other devices. The app does not read GPS or connect to XMPP. The map uses the network to request map tiles for the visible area from OpenStreetMap.

Map data © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright). Before distribution, review the [tile usage policy](https://operations.osmfoundation.org/policies/tiles/) and select a suitable tile service for the deployment.
