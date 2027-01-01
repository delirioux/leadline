# Leadline

![Leadline](docs/leadline-logo.png)

A pocket Wi-Fi scanner for the M-VAVE FM-1, sounding out the networks around you.

**Pre-alpha, under development.** The Wi-Fi list works on an FM-1; joining a network works there too. The devices page has only run in the simulator.

![The Wi-Fi list, with made-up networks](docs/screen-scan.png) ![The Bluetooth list, with made-up devices](docs/screen-bluetooth.png)

A leadline is the weighted line sailors used to sound the depth of the water. This one sounds the air.

## What it does so far

- Lists the access points heard, strongest first, with the signal in dBm
- SELECT picks a row: its address, channel and security (open, WPA2 or other) show at the bottom
- PLAY freezes the list, PLAY again goes on
- Each access point gives a sonar ping when it is heard: the stronger, the higher and louder
- REC held: only the picked one pings; OCT- turns the sound off and on; MASTER is the volume
- HOME goes on to the Bluetooth page: the devices around, by name where they give one, else by maker or kind
- SEQ joins the picked network (WPA2), see below
- 2.4 GHz only; hidden networks are not shown; the 48 strongest are kept

## Joining a network

![The password](docs/screen-password.png) ![The network](docs/screen-network.png) ![The devices](docs/screen-devices.png) ![The quality](docs/screen-quality.png) ![Compared](docs/screen-compare.png)

The password: OCT- is small letters, OCT+ capitals, and K4 goes on to digits and signs; K1 goes along them and K2 up and down. SEQ adds the
character, REC wipes one, K3 moves the cursor, FX hides the text, PLAY joins, HOME gives up.

Joined, HOME goes round Wi-Fi, Bluetooth and four more pages:

- **network**: the address, gateway and DNS server, and the address outside; SEQ leaves the network
- **devices**: what is on the network, by address. Each one is asked by ARP, three rounds, while the page is open; the name comes from
  the router, mDNS, NetBIOS or SSDP, else it is the maker of the MAC address. SEQ measures the picked device, PLAY looks again
- **quality**: one host's last 60 seconds, its time, jitter and loss; SELECT changes between the gateway, 1.1.1.1, 8.8.8.8 and the device picked
- **compare**: the three together, and what they say about where a problem is

Each is asked once a second: the gateway with ARP, the other two with a DNS question, so a network that blocks DNS to the outside
shows them as not answering. The times have the FM-1's own few milliseconds in them. On the Bluetooth page the measuring waits.

The password and the network are kept in memory only: switched off, the FM-1 has forgotten them. Only join and scan networks you may use: a sweep
can show up in a network's monitoring.

## About the Bluetooth page

It shows Bluetooth Low Energy devices that announce themselves and can be connected to; beacons that only broadcast and
classic Bluetooth are left out. It never connects or pairs. The signal is relative, 0 to 100, not dBm. A phone changes its
address now and then, so it can show up twice, and mostly without a name.

## Install

[delirioux.github.io/leadline](https://delirioux.github.io/leadline/) has the main build, and [/dev/](https://delirioux.github.io/leadline/dev/) the newest one: install it from Chrome or Edge with the
FM-1 on USB, or look at it in the browser with made-up networks.

**Back up first: everything on the FM-1 will be gone.** Presets, patterns, songs, samples and settings, of whatever firmware is
on it now. Save what you want to keep with that firmware's own backup before you install.

## Build

    git clone --recurse-submodules https://github.com/delirioux/leadline
    cd leadline/base
    tools/setup_toolchain.sh --only jieli,ac79-sdk,zig
    python3 tools/build.py ../app
    python3 tools/fm1_install.py ../app/build/leadline.fwsc

The installer needs `mido` and `python-rtmidi`.

Leadline is for looking at networks and stays that: no synth, no radio player.

## The plan

- A channel view that shows where it is crowded
- Faster tracking of one access point, by staying on its channel

Until you join a network it only listens.

## Credits

Built on [fm1-base](https://github.com/charlesvestal/fm1-base) by Charles Vestal (MPL-2.0), with Henri David's open Wi-Fi stack from
[Optimist](https://github.com/w0ts/optimist). The makers of MAC addresses are from the IEEE's public registry.

## Licence

GPL-3.0, see [LICENSE](LICENSE).
