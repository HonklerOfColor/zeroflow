<p align="center">
  <img src="../docs/images/zeroflow-icon.png" width="160" alt="Zeroflow icon">
</p>

<h1 align="center">Zeroflow</h1>

<p align="center">
  Share one keyboard and mouse between your computers, tuned for macOS: smoother cursor, lower latency, a native-looking app.
</p>

**Zeroflow** is a fork of [Deskflow](https://github.com/deskflow/deskflow), the free and open source keyboard and mouse sharing app (a software KVM without the video).
It keeps Deskflow's network protocol, so it works with Deskflow, Barrier, Input Leap and Synergy 1 peers,
and it keeps Deskflow's settings, so switching over loses nothing.

The changes focus on one thing: the cursor on the other computer should feel like it is plugged in directly.

<p align="center">
  <img src="../docs/images/main-window.png" width="640" alt="Zeroflow main window: Server/Client segmented control, settings card and a green status pill with 14 ms round trip time">
</p>

## What's new compared to Deskflow

### Latency you can see

- **Round trip time to every client**, measured on the keep-alive the server already sends every 3 seconds. No protocol change, so older clients report it too.
- **Status pill** in the main window: green when connected, pulsing amber while starting or waiting, red when disconnected, grey when stopped, with the latency next to it. With several clients it shows the worst value and a per-client tooltip.
- **Menu bar icon on macOS** that shows two screens joined by a link. The link lights up green (under 10 ms), yellow (under 50 ms) or red (above), and turns grey when no client is connected. It also carries the tray menu.

<p align="center">
  <img src="../docs/images/menubar-latency.png" height="44" alt="Menu bar icon: two screens joined by a green link">
</p>

### Arrange computers freely and to scale

The server configuration no longer forces computers onto a grid of whole edges. Each computer has a real position and size in screen points, and you drag them around like in the macOS display arrangement:

- edges snap together, drops never overlap, arrow keys nudge by 10 points (Shift: 100)
- where edges only partly touch, Zeroflow writes the matching edge ranges into the server config, so a small laptop next to a large display links at the right height
- clients report their screen size when they connect and are resized automatically; you can also set it by double-clicking a computer
- layouts saved with the old grid are converted, existing setups keep working

<p align="center">
  <img src="../docs/images/server-config.png" width="640" alt="Server configuration: a laptop placed at the left of a larger display, linked along the touching part of the edge">
</p>

### Smoother cursor and less waiting

- **No App Nap, no E-cores for input:** the core holds a latency-critical activity and runs the event tap, core and socket threads at user-interactive QoS.
- **Direct socket writes:** small writes go straight to the socket instead of through the multiplexer thread, and each packet's length and payload go out in one write (half the TCP segments).
- **No reply to every mouse move:** the client stopped answering each motion packet with a no-op, a workaround from before `TCP_NODELAY`.
- **Clipboard doesn't block the mouse:** large clipboards are sent in 64 KB chunks, one at a time, so mouse moves never queue behind megabytes of clipboard data. The pasteboard is only read again when it actually changed.
- **Log checks off the hot path:** the log level is an atomic, so the event tap thread never waits for another thread writing a log line.
- **Event tap stays in front:** when another program (for example a mouse utility) inserts its own event tap ahead of Zeroflow's, the server moves its tap back to the front, so forwarded motion stops stuttering.

### macOS fixes

- **Universal Clipboard placeholders are left alone.** Copying on an iPhone or iPad no longer makes the core fetch the data over Bluetooth and freeze behind a "Pasting from …" window.
- **Quit from the tray menu really quits**, even with "close to tray" on.
- **Self-contained app bundle** when built with Homebrew Qt: every Qt framework and plugin dependency is copied into the bundle, so it runs on Macs without Homebrew.

### A macOS-native look

- Server | Client segmented control, settings as rows of one card like System Settings, status, restart and start/stop in one row.
- Title bar merged into the window on Qt 6.9+, SF Symbols for icons, dialogs in the same style, a rebuilt About panel.
- The window opens large enough to read the log.
- New neon-sign app icon.

## Install

Download the DMG from the [latest release](https://github.com/HonklerOfColor/zeroflow/releases/latest) (Apple Silicon, macOS 27 or newer), or build from source (below).

The app is not notarized, so macOS reports it as damaged. After copying it to Applications, clear the quarantine flag once: `xattr -c /Applications/Zeroflow.app`

On first launch, allow **Accessibility** for both `Zeroflow` and `deskflow-core` in System Settings → Privacy & Security, and **Local Network** if macOS asks.
If you used Deskflow before, remove the old entries from the Accessibility list first.

Zeroflow keeps Deskflow's settings, TLS certificates and state paths. If Deskflow was set up on this Mac, Zeroflow starts with the same configuration.

## Build

Requirements and platform notes are the same as for Deskflow, see the [Deskflow build guide](https://github.com/deskflow/deskflow/wiki/Building). On macOS with Homebrew:

```bash
brew install cmake ninja qt openssl
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

The app ends up in `build/bin/Zeroflow.app`. For a signed development bundle use the `codesign-dev` target, for a DMG run `cpack` in the build directory.

Build options added by this fork:

| Option | Default | Meaning |
| --- | --- | --- |
| `CMAKE_PROJECT_PROPER_NAME` | `Zeroflow` | App, bundle and DMG name |
| `ENABLE_UPDATE_CHECK` | `ON` | The deskflow.org version check; hidden for builds under another name |

The bundle id stays `org.deskflow.deskflow`.

## Platforms

All changes are developed and tested on macOS (Apple Silicon). The network, clipboard and GUI changes are cross-platform and should build on Windows and Linux like upstream Deskflow, but they are not tested there.

## Compatibility

Zeroflow speaks the same protocol as Deskflow. A Zeroflow server works with Deskflow, Barrier and Input Leap clients and the other way round. Latency is shown for older clients as well.

## Credits

Zeroflow is built on [Deskflow](https://github.com/deskflow/deskflow) and its contributors, and on Synergy, created by Chris Schoeneman in 2001.
Wayland support in Deskflow is thanks to Peter Hutterer, Olivier Fourdan and Povilas Kanapickas.

## License

GPL-2.0 with an OpenSSL exception, like Deskflow. See [LICENSE](../LICENSE) and [the OpenSSL exception](../LICENSES/LicenseRef-OpenSSL-Exception.txt).
