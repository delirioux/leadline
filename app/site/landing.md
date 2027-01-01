# Leadline

A pocket Wi-Fi scanner for the M-VAVE FM-1, sounding out the networks around you.

**Version {{VERSION}}.** Made and tried on one FM-1, so it may have rough edges. You install it at your own risk, and the installer can
put M-VAVE's own firmware back.

**Back up first: everything on the FM-1 will be gone.** Presets, patterns, songs, samples and settings, of whatever firmware is
on it now. Save what you want to keep with that firmware's own backup before you install.

- [Install](install/) it from Chrome or Edge, with the FM-1 connected by USB.
- [Look at it in the browser](emu/), with made-up networks: a browser has no radio to scan with.
- [Download {{PKG}}](firmware/{{PKG}}) for the command-line installer.
- The [source](https://github.com/delirioux/leadline) is under GPL-3.0, built on
  [fm1-base](https://github.com/charlesvestal/fm1-base).

[Cheat sheet](leadline-cheatsheet.png)

KNOB 1 chooses, SEQ is OK, HOME goes back. It lists the Wi-Fi networks and Bluetooth devices around you; connected to a WPA2 network it
tells how good the connection is, keeps every dropout, lists the devices and their open ports, tests the DNS and the route, and puts it all in
a QR code for your phone. The network and its password are forgotten when the
FM-1 goes off; the theme, sound and brightness are kept. 2.4 GHz only.

M-VAVE and FM-1 are trademarks of their owners. Leadline is not affiliated with M-VAVE.
