# Leadline

![Leadline](docs/leadline-logo.png)

A pocket Wi-Fi scanner for the M-VAVE FM-1, sounding out the networks around you.

> **2.4 GHz only.** That is the radio the FM-1 has. Networks on 5 and 6 GHz are not seen, so a network or channel that looks quiet here says
> nothing about those bands.

![The start](docs/screen-start.png) ![Wi-Fi](docs/screen-scan.png) ![Channels](docs/screen-channels.png) ![One network](docs/screen-channel.png) ![A network](docs/screen-netw.png) ![Its access points](docs/screen-places.png) ![A Bluetooth device](docs/screen-btdevice.png) ![Trackers](docs/screen-trackers.png) ![Ready to pair](docs/screen-classic.png) ![Who asks](docs/screen-asks.png) ![Joined](docs/screen-home.png) ![Quality](docs/screen-compare.png)

(All screens here have made-up networks and devices.)

A leadline is the weighted line sailors used to sound the depth of the water. This one sounds the air.

[Watch the video](docs/leadline-video.mp4): Leadline in use, one minute.

![Cheat sheet](docs/leadline-cheatsheet.png)

## Three things to know

- **KNOB 1** chooses (SELECT does the same, for the left hand)
- **SEQ** is OK; the foot of the screen says what it does there
- **HOME** goes back

Only the buttons that do something are lit. OCT- turns the sound off and on, MASTER is the volume.

## Not connected

The main page counts the **Wi-Fi** networks and **Bluetooth** devices around, in turn: there is one radio.

- **Wi-Fi**: strongest first, in dBm, with security and channel. 2.4 GHz only. SEQ opens one: its security (WPA3, WEP and company logins too),
  Wi-Fi generation, channel and width, maker, and how many devices it has and how busy the air is, if it says so. From there **Connect**,
  or **Access points**: every place the same network is sent from, the strongest on top, to walk a building with
- **Bluetooth**, with KNOB 2 for the other lists. The signal is relative, 0 to 100, not dBm. Leadline never connects or pairs
  - **Bluetooth**: every Low Energy device that says something, by name where it gives one, else by kind or maker. SEQ opens one: how often
    it speaks, since when, and its signal over the last minute; SEQ again follows it by ear. A phone changes its address now and then
  - **Trackers**: AirTags and other Find My tags away from their owner, Google, Samsung, Tile and Chipolo tags, and for how long each has been
    near; orange after ten minutes. iPhones, Macs and AirPods use Find My too, and a tag can be with its owner: those are in the first list
    only. A tag changes its address now and then, which starts its time again
  - **Ready to pair**: classic Bluetooth, such as speakers, headphones and cars. Only what is in pairing mode answers
  - **Who asks**: phones and computers that look for a device or connect to one
- **Channels**: an arc for each network, as high as it is strong and as wide as the band it takes (20 or 40 MHz), and which of 1, 6 and 11 is
  the quietest. KNOB 1 picks one: its name, channel and width

Each network and device pings as it is heard: the stronger, the higher and louder. REC held follows the picked one only: the radio then stays
on its channel, so it pings several times a second and you can walk towards it by ear.

## Connecting

![The password](docs/screen-password.png)

KNOB 1 goes along the characters and KNOB 2 up and down. OCT+ goes on through small letters, capitals, digits and signs, OCT- goes back. SEQ
adds the character, REC wipes one, KNOB 3 moves the cursor, FX hides the text, PLAY connects. WPA2 networks only.

The network and its password are kept in memory only: switched off, the FM-1 has forgotten them. Only connect to and test networks you
may use: a sweep or a look at ports can show up in a network's monitoring.

## Connected

![Devices](docs/screen-devices.png) ![A device](docs/screen-dev.png) ![Its ports](docs/screen-ports.png) ![The long test](docs/screen-long.png) ![Network check](docs/screen-check.png) ![Radio](docs/screen-radio.png) ![DNS](docs/screen-dns.png) ![Route](docs/screen-route.png) ![Report](docs/screen-report.png) ![Addresses](docs/screen-network.png) ![One host](docs/screen-quality.png)

The main page now begins with the verdict, such as "All good", or what is wrong and where to look.

- **Quality**: the gateway, 1.1.1.1 and 8.8.8.8 over the last minute, and with KNOB 1 each on its own: time, jitter and loss. Each is asked
  once a second, the gateway with ARP, the other two with a DNS question, so a network that blocks DNS to the outside shows them as not
  answering. The times have the FM-1's own few milliseconds in them
- **Devices**: what is on the network, by address. The name comes from the router, mDNS, NetBIOS or SSDP, else it is the maker of the MAC
  address. SEQ opens one: whether it answers a ping, its quality over time, and which of 28 common ports are open
- **Tests**: the **long test** runs by itself from the moment you connect and keeps every interruption: when, how long, and whether the Wi-Fi, the
  router or the line was gone; a lost network is joined again by itself. The **network check** looks for a second DHCP server (it asks for an address
  and takes none), a login page (it fetches connectivitycheck.gstatic.com/generate_204, as Android does) and a second router. **Radio** is
  the link itself: how many packets had to be sent again or never arrived, so whether it is the signal or the noise. **DNS** asks this network's server, 1.1.1.1 and 8.8.8.8 five new
  names each. **Route** is the way to 1.1.1.1, hop by hop
- **Report**: all of it as text in a QR code, for a phone to read. **The QR code itself contains the data of the report**:
  there is no link behind it and nothing is put online. It has the network's name and addresses in it, so mind who you show it to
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

`patches/fm1-base.patch` is the few lines Leadline needs in fm1-base: ICMP, TCP and DHCP answers, whole
beacons and every Bluetooth packet handed to the app, and a scan that stays on one channel. They are MPL-2.0, as the files they change.

The installer needs `mido` and `python-rtmidi`.

Leadline is for looking at networks and stays that: no synth, no radio player.

## Credits

Built on [fm1-base](https://github.com/charlesvestal/fm1-base) by Charles Vestal (MPL-2.0), with Henri David's open Wi-Fi stack from
[Optimist](https://github.com/w0ts/optimist). The makers of MAC addresses are from the IEEE's public registry.

The board support under it all is [felucca-bsp](https://github.com/hugelton/felucca-bsp) by Leo Kuroshita (Hügelton Instruments), whose
[Felucca](https://github.com/hugelton/Felucca) fm1-base grew from.

The screen while it installs is felucca-bsp's update loader: the screen and its bar by Charles Vestal; the percentage, USB LOST, DONE and the
moving piece while it waits by Henri David; the keys that fill up with the bar by KarolGralewski. The panel's setup, for the right colours on
newer FM-1s, was found by Jake Handy and is in the board support by Drew Robinson.

Also in the base: Kerem Kilic (Ellic Studio), Adrien Tibi (Recursive Field Instruments), Chris Farrell (the web installer's checks), Julius
Vitkauskas, and everyone in [fm1-base's credits](https://github.com/charlesvestal/fm1-base/blob/main/CREDITS.md). The radio's start-up data is
Zhuhai Jieli Technology's (Apache-2.0), the elliptic-curve code Kenneth MacKay's micro-ecc. The letters are Barlow by The Barlow Project Authors
(SIL OFL 1.1). The colours for colour blindness are after Okabe and Ito. The System, About page on the FM-1 names everybody.

## Licence

GPL-3.0, see [LICENSE](LICENSE).
