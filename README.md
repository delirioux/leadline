# Leadline

![Leadline](docs/leadline-logo.png)

A pocket Wi-Fi scanner for the M-VAVE FM-1, sounding out the networks around you.

> **2.4 GHz only.** That is the radio the FM-1 has. Networks on 5 and 6 GHz are not seen, so a network or channel that looks quiet here says
> nothing about those bands.

![The start](docs/screen-start.png) ![Wi-Fi](docs/screen-scan.png) ![Channels](docs/screen-channels.png) ![Joined](docs/screen-home.png) ![Quality](docs/screen-compare.png)

(All screens here have made-up networks and devices.)

A leadline is the weighted line sailors used to sound the depth of the water. This one sounds the air.

[Watch the video](docs/leadline-video.mp4): Leadline in use, 50 seconds.

![Cheat sheet](docs/leadline-cheatsheet.png)

## Three things to know

- **KNOB 1** chooses (SELECT does the same, for the left hand)
- **SEQ** is OK; the foot of the screen says what it does there
- **HOME** goes back

Only the buttons that do something are lit. OCT- turns the sound off and on, MASTER is the volume.

## Not connected

The main page counts the **Wi-Fi** networks and **Bluetooth** devices around, in turn: there is one radio.

- **Wi-Fi**: strongest first, in dBm, with security and channel. SEQ connects. 2.4 GHz only, hidden networks are not shown
- **Bluetooth**: the Low Energy devices that announce themselves and can be connected to, by name where they give one, else by maker or
  kind. SEQ follows one by ear. The signal is relative, 0 to 100, not dBm. Leadline never connects or pairs. A phone changes its address
  now and then, so it can show up twice, and mostly without a name

- **Channels**: how many networks are on each channel, how strong, and which of 1, 6 and 11 is the quietest

Each network and device pings as it is heard: the stronger, the higher and louder. REC held follows the picked one only: the radio then stays
on its channel, so it pings several times a second and you can walk towards it by ear.

## Connecting

![The password](docs/screen-password.png)

KNOB 1 goes along the characters and KNOB 2 up and down. OCT+ goes on through small letters, capitals, digits and signs, OCT- goes back. SEQ
adds the character, REC wipes one, KNOB 3 moves the cursor, FX hides the text, PLAY connects. WPA2 networks only.

The network and its password are kept in memory only: switched off, the FM-1 has forgotten them. Only connect to and test networks you
may use: a sweep or a look at ports can show up in a network's monitoring.

## Connected

![Devices](docs/screen-devices.png) ![A device](docs/screen-dev.png) ![Its ports](docs/screen-ports.png) ![The long test](docs/screen-long.png) ![DNS](docs/screen-dns.png) ![Route](docs/screen-route.png) ![Report](docs/screen-report.png) ![Addresses](docs/screen-network.png) ![One host](docs/screen-quality.png)

The main page now begins with the verdict, such as "All good", or what is wrong and where to look.

- **Quality**: the gateway, 1.1.1.1 and 8.8.8.8 over the last minute, and with KNOB 1 each on its own: time, jitter and loss. Each is asked
  once a second, the gateway with ARP, the other two with a DNS question, so a network that blocks DNS to the outside shows them as not
  answering. The times have the FM-1's own few milliseconds in them
- **Devices**: what is on the network, by address. The name comes from the router, mDNS, NetBIOS or SSDP, else it is the maker of the MAC
  address. SEQ opens one: whether it answers a ping, its quality over time, and which of 28 common ports are open
- **Tests**: the **long test** runs by itself from the moment you connect and keeps every interruption: when, how long, and whether the Wi-Fi, the
  router or the line was gone; a lost network is joined again by itself. **DNS** asks this network's server, 1.1.1.1 and 8.8.8.8 five new
  names each. **Route** is the way to 1.1.1.1, hop by hop
- **Report**: all of it as text in a QR code, for a phone to read. It has the network's name and addresses in it, so mind who you show it to
- **Addresses**: yours, the router's, the DNS server's and the one outside
- **Bluetooth**: as above; the measuring waits meanwhile
- **Disconnect**

## System

![System](docs/screen-system.png) ![About](docs/screen-about.png)

The theme, the sound, the length of a ping (short, medium or long) and the brightness, kept when the FM-1 goes off. About shows who made it all; KNOB 1 scrolls.

Themes: Leadline, Black and white, Daylight, Night, and one for each kind of colour blindness: Deuteranopia (green-blind), Protanopia
(red-blind) and Tritanopia (blue-blind). Black and white is for who sees no colour at all. Whatever the theme, a warning also has a "!".

## Install

[delirioux.github.io/leadline](https://delirioux.github.io/leadline/) has the main build, and [/dev/](https://delirioux.github.io/leadline/dev/) the newest one: install it from Chrome or Edge with the
FM-1 on USB, or look at it in the browser with made-up networks.

**Back up first: everything on the FM-1 will be gone.** Presets, patterns, songs, samples and settings, of whatever firmware is
on it now. Save what you want to keep with that firmware's own backup before you install.

## Build

    git clone --recurse-submodules https://github.com/delirioux/leadline
    cd leadline/base
    tools/setup_toolchain.sh --only jieli,ac79-sdk,zig
    ../tools/patch_base.sh
    python3 tools/build.py ../app
    python3 tools/fm1_install.py ../app/build/leadline.fwsc

`patches/fm1-base.patch` is the few lines Leadline needs in fm1-base: ICMP and TCP answers handed to the app, and a scan that stays on one
channel. They are MPL-2.0, as the files they change.

The installer needs `mido` and `python-rtmidi`.

Leadline is for looking at networks and stays that: no synth, no radio player.

## Credits

Built on [fm1-base](https://github.com/charlesvestal/fm1-base) by Charles Vestal (MPL-2.0), with Henri David's open Wi-Fi stack from
[Optimist](https://github.com/w0ts/optimist). The makers of MAC addresses are from the IEEE's public registry.

The keys that fill up with the progress bar while it installs are KarolGralewski's, in the update loader of
[felucca-bsp](https://github.com/hugelton/felucca-bsp) by Leo Kuroshita (Hügelton Instruments), the board support under it all.

## Licence

GPL-3.0, see [LICENSE](LICENSE).
