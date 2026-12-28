# Hypermonitors 0.5.0

As many sensors on a screen as you like. Beta: keep a backup of your saves.

## New

- **No limit on sensors per screen:** it was 96. Every sensor set to show a graph now gets one, too.
- **Per page:** set how many sensors a screen shows at a time. With 100 sensors and 10 per page, it goes through 10 pages. Leave it blank and the screen fits as many as it can.
- **Seconds per page:** set how long each page stays up. It was always 8 seconds.
- **Hyperstorage tanks:** put a monitor or sensor on a [Hyperstorage](https://github.com/josh-tf/hyperstorage) fluid tank to see how full it is, what is in it and how fast that changes. Needs Hyperstorage 0.2.0.

## Changed

- **Handheld Monitor:** its dashboard shows up to 50 sensors, up from 24.
- **Monitors on the side of a machine** stand in front of ribs, rails and pipes, up to 1 m out, so nothing cuts through them. Monitors you have already placed stay where they are.
- **Less network traffic:** only readings that changed are sent, and long lists only go to players near the screen.

The new text is in English and 12 more languages. The translations are AI-made, so some lines may sound wrong. Fixes are welcome: see [Help translate](https://github.com/josh-tf/hypermonitors#help-translate).

## Install

Download the zip for your platform (`Hypermonitors-0.5.0-Windows.zip`, `-WindowsServer.zip` or `-LinuxServer.zip`) and extract it into `FactoryGame/Mods/Hypermonitors`. `Hypermonitors-0.5.0.zip` holds all three, for mod managers. It isn't on ficsit.app yet.

Built for Satisfactory 1.2.6 with SML 3.12.1. Use the same mod version on the server and every client.
