<div align="center">
  <img src="package/contents/icons/kfritz_icon_128x128.png" width="80" alt="KFritz logo">
  <h1>KFritz</h1>
  <p>KDE Plasma 6 widget for FRITZ!Box call monitoring, network status and guest Wi-Fi.</p>
  <a href="https://kde.org/de/">
    <img src="https://img.shields.io/badge/KDE_Plasma-6.1+-blue?style=flat&logo=kde" alt="KDE Plasma">
  </a>
  <a href="https://www.gnu.org/licenses/gpl-3.0.html">
    <img src="https://img.shields.io/badge/License-GPLv3-blue.svg" alt="License: GPLv3">
  </a>
  <a href="https://build.opensuse.org/package/show/home:Agundur/KFritz">
    <img src="https://build.opensuse.org/projects/home:Agundur/packages/KFritz/badge.svg?type=default" alt="OBS build result">
  </a>
  <a href="https://paypal.me/agundur">
    <img src="https://img.shields.io/badge/donate-PayPal-%2337a556" alt="Donate via PayPal">
  </a>
</div>

KFritz is a KDE Plasma 6 widget that connects to your AVM FRITZ!Box and
shows real-time incoming calls: caller name and number, call history, and
KDE notifications — with a sound, and quick actions to add unknown callers
to your phonebook or block them. An optional status bar provides internet
connection diagnostics and direct access to the FRITZ!Box guest Wi-Fi.

*(FRITZ!Box is a popular router/modem brand in Germany and other parts of
Europe, with built-in telephony features.)*

To see incoming Android phone calls in KFritz, set up
[ScreenRing Phone](#screenring-companion-apps). ScreenRing TV can show the same
mobile alerts on Google TV and Android TV.

If KFritz is useful to you, [support continued KDE/Linux development through GitHub Sponsors](https://github.com/sponsors/Agundur-KDE).

## Visuals

| Main window and network status | Internet diagnostics on hover |
| --- | --- |
| <img src="docs/screenshots/kfritz-status.png" alt="KFritz call history with internet status and guest Wi-Fi controls" width="400"> | <img src="docs/screenshots/kfritz-internet-details.png" alt="Internet connection tooltip with live rates, line capacity, uptime and WAN addresses" width="480"> |

| Guest Wi-Fi QR dialog | Panel right-click menu |
| --- | --- |
| <img src="docs/screenshots/kfritz-guest-qr.png" alt="Resizable KFritz guest Wi-Fi QR code dialog" width="360"> | <img src="docs/screenshots/kfritz-context-menu.png" alt="KFritz panel context menu for enabling or disabling guest Wi-Fi and showing a QR code" width="400"> |

The new screenshots use a simulated FRITZ!Box with example callers, WAN
addresses and guest Wi-Fi credentials.

![KFritz Notify](KFritzNotifications.png)
![KFritz phonebook configuration in English](KFritz_Config.png)

## What it does

- **Real-time call monitoring** via the FritzBox's CallMonitor port.
- **Caller name resolution** from one or more FritzBox phonebooks (TR-064) —
  configure which phonebook(s) to check under Settings › Contacts sources.
- **Blocklist support**: a number found in any configured blocklist
  phonebook is fully silent (no popup, no sound) and shows red/struck-through
  in the call list — instead of a designated "block all numbers" phonebook,
  since AVM's built-in call-barring feature caps out at 32 entries, too few
  for an internet-sourced spam list. Understands AVM's wildcard entries
  (a trailing `*` on a number = prefix match), common in bulk spam lists.
- **Sound + KDE notification** on incoming calls (skipped for blocked ones).
- **Quick actions** on an unrecognized caller: "Add to Contacts" (with a
  name field and number type) or "Add to Blocklist" — each writes to one
  designated phonebook per role, so a WebDAV-synced blocklist that gets
  overwritten on every sync can stay a read-only source while a
  hand-maintained one takes new entries.
- **Missed-call catch-up**: calls that came in while the widget wasn't
  running are fetched from the FritzBox's own call list on startup, with an
  unread-count badge on the panel icon (clears when you open the widget).
- **Phonebook auto-sync**: optionally re-downloads every assigned
  Contacts/Blocklist phonebook on a daily or weekly schedule, so a stale
  local cache doesn't silently miss numbers a WebDAV sync picked up since
  the last manual refresh.
- Optional call OSD above fullscreen applications on Plasma Wayland, with
  configurable font, text color and nine screen positions. The overlay accepts no input
  and disappears after eight seconds; blocked calls never trigger it.
- **Internet status** at the bottom of the main widget. Hover over the indicator
  for connection type, physical link status, current and maximum download/upload
  rates, connection duration, WAN IPv4/IPv6 addresses, and model-specific DSL or
  mobile diagnostics when the FRITZ!Box supplies them.
- **Guest Wi-Fi controls** in the status bar and the panel widget's right-click
  menu. Toggle the guest network and display a locally generated, resizable
  QR code guests can scan with their phone. Failed operations open an error dialog.
- Compact and full Plasma representations.

### Network status and guest Wi-Fi

The internet indicator reacts to local network changes and FRITZ!Box WAN
events when UPnP event delivery is available. If events cannot be received,
KFritz checks the WAN connection every five seconds. This works independently
of the FRITZ!Box call monitor. Detailed network values refresh while you
hover over the internet status label.

The guest Wi-Fi button shows the current state and toggles the guest access
point. When guest Wi-Fi is enabled, the QR button fetches the guest network's
SSID and security settings over TR-064 and generates a QR code locally. Resize
the dialog to enlarge the code while keeping it square. The same guest Wi-Fi
actions are available by right-clicking KFritz in a Plasma panel.

For a call-monitor-only setup, open **Configure KFritz → Network** and disable
**Show status bar**. This also turns off the additional network-status queries
and hides the guest Wi-Fi context actions.

## Requirements

- KDE Plasma 6.1+, Qt ≥ 6.7, KDE Frameworks ≥ 6.10, LayerShellQt ≥ 6.1
- KDE Prison QML module for guest Wi-Fi QR codes (included as a package dependency)
- For landline alerts through a FRITZ!Box:
  - CallMonitor enabled (see below)
  - TR-064 enabled
  - A user account with phonebook/call-list read permission

## Install

Grab the `.deb`/`.rpm` from the
[latest release](https://github.com/Agundur-KDE/kfritz/releases/latest), or:

Choose the repository for your installed distribution. Add it only once; the same repository provides the other Agundur packages too.

**openSUSE Tumbleweed:**

```bash
sudo zypper ar -f https://download.opensuse.org/repositories/home:/Agundur/openSUSE_Tumbleweed/home:Agundur.repo
sudo zypper --gpg-auto-import-keys ref
sudo zypper in kfritz
```

**openSUSE Leap 16.1:**

```bash
sudo zypper ar -f https://download.opensuse.org/repositories/home:/Agundur/16.1/home:Agundur.repo
sudo zypper --gpg-auto-import-keys ref
sudo zypper in kfritz
```

**openSUSE Leap 16.0:**

```bash
sudo zypper ar -f https://download.opensuse.org/repositories/home:/Agundur/16.0/home:Agundur.repo
sudo zypper --gpg-auto-import-keys ref
sudo zypper in kfritz
```

**openSUSE Slowroll (x86_64):**

```bash
sudo zypper ar -f https://download.opensuse.org/repositories/home:/Agundur/openSUSE_Slowroll/home:Agundur.repo
sudo zypper --gpg-auto-import-keys ref
sudo zypper in kfritz
```

```bash
# Debian 13 (Trixie) / compatible — download the .deb from the release page, then:
sudo apt install ./kfritz_*.deb
```

Unlike the other Agundur-KDE plasmoids, KFritz has a real compiled C++
plugin (phonebook/TR-064 handling), so there's no `.plasmoid`/GHNS install —
building from source needs the full toolchain:

```bash
git clone https://github.com/Agundur-KDE/kfritz.git
cd kfritz
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
make
sudo make install
```

## Tested Hardware/Software

- FRITZ!Box 6690 Cable
- FRITZ!Box 6660 Cable

Call monitoring was tested with FRITZ!OS 7.57 and 8.03. Internet status and
guest Wi-Fi controls were tested on a FRITZ!Box 6690 Cable with FRITZ!OS 8.51.
Network features require the appropriate TR-064 and UPnP interfaces and user
permissions. Available features depend on the FRITZ!Box model and firmware.

## FritzBox Setup

KFritz uses three interfaces of the FRITZ!Box:
- The CallMonitor on port 1012 for incoming call events
- The TR-064 API for phonebook name resolution, blocklist checks, and
  the "Add to Contacts"/"Add to Blocklist" actions, plus guest Wi-Fi controls
- UPnP Internet Gateway Device (IGD) for WAN status events and read-only
  connection diagnostics, if supported and enabled on the router

### Enable CallMonitor

Connect a telephone to your FRITZ!Box (DECT handset or analog), then dial:

```
#96*5*
```

This enables the call monitor on port 1012 (persists across reboots).
To disable it again: `#96*0*`.

### Enable TR-064

Newer FritzOS versions don't have a separate "allow TR-064" toggle anymore —
it's available as soon as a FRITZ!Box user with the right permission (below)
exists. Older versions: FRITZ!Box web interface (`http://fritz.box`) →
Home Network › Network › Network Settings → "Allow access for applications
(TR-064)".

### Create a dedicated user

System › FRITZ!Box Users → Add User:
- Username: `kfritz` (recommended)
- For call monitoring and phonebooks, grant "Sprachnachrichten, Faxnachrichten,
  FRITZ!App Fon und Anrufliste" ("Voice messages, faxes, FRITZ!App Fon and call list").
- The optional guest Wi-Fi controls and QR code require permission to change
  the guest access point and read its security settings. Depending on the
  FRITZ!OS version and account type, this may require "FRITZ!Box Settings" or
  appropriate app rights. Grant only the rights required by the features you use.
  See the [FRITZ! TR-064 interface documentation](https://fritz.com/en/pages/interfaces).

This user authenticates KFritz's TR-064 calls (phonebook download, blocklist
checks, adding contacts). Run `./setup_test.sh` (see below) to verify the
permission is actually sufficient before filing a bug.

## Configuration

Right-click the widget → Configure KFritz:

- **Network**: Host (usually `192.168.178.1`), Port (`49000` default),
  Username/Password (the dedicated user created above), and **Show status bar**
  to enable or disable internet diagnostics and guest Wi-Fi controls
- **Phonebook**: country code, then assign one or more downloaded
  phonebooks to the "Contacts" role (used for caller ID) and/or the
  "Blocklist" role (checked first on every call) — each role has one
  designated write target for the quick-action buttons

- **OSD**: enable the additional call overlay, choose its font (including
  size and style), text color and position. It is off by default and requires Wayland.
  Standard KDE notifications and sounds continue to work. Use "Test OSD" to preview the current settings immediately, even before
  applying them. The overlay uses the active
  screen; visibility and input behavior should be checked with your game.

Only needs to be done once, settings persist across reboots.

## Troubleshooting

Before filing a bug, run the included diagnostic script — it checks the
CallMonitor port, the TR-064 port, and phonebook/call-list access against
your box directly, independent of the widget. No need to clone the whole
repo, download it directly:

```bash
curl -O https://raw.githubusercontent.com/Agundur-KDE/kfritz/main/setup_test.sh
chmod +x setup_test.sh   # a plain download doesn't carry the executable bit

./setup_test.sh
# or non-interactively: ./setup_test.sh <host> <login> <password>
```

`errorCode 502 "XML error"` on the phonebook/call-list check, even with
correct permissions, usually means the box isn't actually handling telephony
— e.g. it's running as a Mesh repeater / IP-client (DECT only) while a
third-party VoIP provider (Sipgate etc.) handles calls elsewhere. AVM's
`X_AVM-DE_OnTel` service isn't active on that box in that case; this isn't a
KFritz bug.

## Support

Open an issue: [KFritz Issues](https://github.com/Agundur-KDE/kfritz/issues)

## Contributing

Fork and adapt freely.

After changing translatable text, run `bash Messages.sh`, update every
shipped language catalog and run `bash tools/check-translations.sh`. The
check rejects missing, untranslated or fuzzy entries and invalid formats.

## License

GPL-3.0-or-later

## ScreenRing companion apps

[![ScreenRing Phone on Google Play](https://img.shields.io/badge/ScreenRing%20Phone-Google%20Play-157347?logo=googleplay&logoColor=white)](https://play.google.com/store/apps/details?id=de.agundur.screenring.phone)
[![ScreenRing TV on Google Play](https://img.shields.io/badge/ScreenRing%20TV-Google%20Play-157347?logo=googleplay&logoColor=white)](https://play.google.com/store/apps/details?id=de.agundur.screenring)

- **ScreenRing Phone** ([Google Play](https://play.google.com/store/apps/details?id=de.agundur.screenring.phone) · [APK release on GitHub](https://github.com/Agundur-KDE/ScreenRing-Phone/releases/tag/v0.6.0-alpha.2)) is a free app for Android 8 or later. It sends incoming mobile call alerts over your home network to **KFritz 0.5.0 or later**, to ScreenRing TV, or to both.
- **ScreenRing TV** ([Google Play](https://play.google.com/store/apps/details?id=de.agundur.screenring)) shows call alerts over the picture on Google TV and Android TV. It receives mobile alerts directly from ScreenRing Phone and can receive landline alerts directly from a FRITZ!Box.

Each receiver has its own pairing key. KFritz can monitor FRITZ!Box landline
calls on its own. For mobile alerts, the phone and its receivers only need to
reach each other on your home network.

The [illustrated English setup guide](https://www.agundur.de/projects/android-phone-call-alerts-tv-kde-fritzbox.html)
covers all four setups and troubleshooting. You can also
[share your experience](https://github.com/Agundur-KDE/ScreenRing-Phone/discussions/1).
App and KFritz versions and general device details are useful. Keep caller data,
pairing keys and unredacted screenshots private.

### Pair your phone

1. In KFritz **Settings → Mobile calls**, enable reception, generate a pairing
   key and save. Reception is disabled by default.
2. In ScreenRing Phone, enable **Send call alerts to KFritz** and enter your
   computer's local IP address, port (default **10123**) and the pairing key.
3. Tap **Save and forward calls** and grant Android phone-state permission.
   Call your phone from a second phone and check for the alert on the KDE
   desktop. If a firewall blocks the connection, allow the configured TCP
   port only on your trusted home network.

Mobile alerts have their own source in KFritz history and use Plasma
notifications and the optional on-screen display. KFritz 0.5.1 also supports
separate caller ID notifications and history entries from ScreenRing Phone
builds with the optional Android caller ID feature. Existing phone builds
continue to work with the same pairing. You answer and end calls on your phone.

### Protocol and development checks

See the [ScreenRing protocol documentation](docs/screenring-protocol.md) for
the encrypted payload, visible headers and authenticated acknowledgements.
OpenSSL Crypto is a build dependency for the receiver.

```sh
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```
