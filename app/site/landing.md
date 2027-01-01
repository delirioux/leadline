# Leadline

A pocket Wi-Fi scanner for the M-VAVE FM-1, sounding out the networks around you.

**Pre-alpha test build {{VERSION}}.** The Wi-Fi list works on an FM-1; so does joining a network. The devices page is not proven there yet. You install it at your own risk, and the
installer can put M-VAVE's own firmware back.

**Back up first: everything on the FM-1 will be gone.** Presets, patterns, songs, samples and settings, of whatever firmware is
on it now. Save what you want to keep with that firmware's own backup before you install.

- [Install](install/) it from Chrome or Edge, with the FM-1 connected by USB.
- [Look at it in the browser](emu/), with made-up networks: a browser has no radio to scan with.
- [Download {{PKG}}](firmware/{{PKG}}) for the command-line installer.
- The [source](https://github.com/delirioux/leadline) is under GPL-3.0, built on
  [fm1-base](https://github.com/charlesvestal/fm1-base).

SELECT picks a network, PLAY freezes the list. Every network pings as it is heard, the stronger the higher; REC held pings
the picked one only, OCT- turns the sound off and on. SEQ joins a WPA2 network: its addresses, its devices and the quality
of the connection. Nothing is kept when the FM-1 goes off. 2.4 GHz only. HOME changes to the Bluetooth devices around and back.

M-VAVE and FM-1 are trademarks of their owners. Leadline is not affiliated with M-VAVE.
