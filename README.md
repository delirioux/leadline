# Leadline

![Leadline](docs/leadline-logo.png)

A pocket Wi-Fi scanner for the M-VAVE FM-1, sounding out the networks around you.

**Pre-alpha, under development.** The scan test builds and runs in the simulator; it has not been tried on an FM-1 yet.

![The Wi-Fi list, with made-up networks](docs/screen-scan.png) ![The Bluetooth list, with made-up devices](docs/screen-bluetooth.png)

A leadline is the weighted line sailors used to sound the depth of the water. This one sounds the air.

## What it does so far

- Lists the access points heard, strongest first, with channel and signal in dBm
- SELECT picks a row: its address and security (open, WPA2 or other) show at the bottom
- PLAY freezes the list, PLAY again goes on
- Each access point gives a sonar ping when it is heard: the stronger, the higher and louder
- REC held: only the picked one pings; OCT- turns the sound off and on; MASTER is the volume
- HOME changes to the Bluetooth devices around and back: by name where a device gives one, else its maker or kind
- 2.4 GHz only; hidden networks are not shown; the 48 strongest are kept

## About the Bluetooth list

It shows Bluetooth Low Energy devices that announce themselves and can be connected to; beacons that only broadcast and
classic Bluetooth are left out. It never connects or pairs. The signal is relative, 0 to 100, not dBm. A phone changes its
address now and then, so it can show up twice, and mostly without a name.

## Install

[delirioux.github.io/leadline](https://delirioux.github.io/leadline/) has the main build, and [/dev/](https://delirioux.github.io/leadline/dev/) the newest one: install it from Chrome or Edge with the
FM-1 on USB, or look at it in the browser with made-up networks. Back up first: installing replaces the firmware, and the
radio's settings are kept at 0xDE000, where Felucca-based firmwares keep user presets.

## Build

    git clone --recurse-submodules https://github.com/delirioux/leadline
    cd leadline/base
    tools/setup_toolchain.sh --only jieli,ac79-sdk,zig
    python3 tools/build.py ../app
    python3 tools/fm1_install.py ../app/build/leadline.fwsc

The installer needs `mido` and `python-rtmidi`.

## The plan

- A channel view that shows where it is crowded
- Faster tracking of one access point, by staying on its channel

It only listens: it joins no network and keeps no passwords.

## Credits

Built on [fm1-base](https://github.com/charlesvestal/fm1-base) by Charles Vestal (MPL-2.0), with Henri David's open Wi-Fi stack from
[Optimist](https://github.com/w0ts/optimist).

## Licence

GPL-3.0, see [LICENSE](LICENSE).
