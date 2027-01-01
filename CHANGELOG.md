# Changelog

## 0.1.2

- With a Google Stadia controller each trigger fired both ways at once. Now the right one fires and the left one is the
  second way to fire. Other controllers work as before.
- Built with tanmatsu-port-kit 0.4.3, which has the repair. Still ESP-IDF v6.0.2. In the game itself nothing changed:
  its files, settings and saved games stay as they are.

## 0.1.1

- The sound starts at the volume that you set in the launcher, for the speaker or for headphones. 0.1.0 always started at the highest.
  The volume keys change it until you leave the game, as before; the game does not store it.
- When the game stands still for a minute, the app goes back to the launcher by itself. 0.1.0 should have done that too, but the detector for it was
  switched off in the release.
- The licence file of the app has the notice of the motion sensor's driver, which was missing.
- The common code of the badge's ports is its version 0.4.2. In the game itself nothing changed.

## 0.1.0

- The first version: the single-player campaign with speech, music, saving and loading; keyboard, USB mouse and USB gamepad.
