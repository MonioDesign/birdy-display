<div align="center">

# Birdy Display

**A small desk screen for [Birdy](https://github.com/ideabake/birdy-pi).**<br>
The bird just heard, the garden's day against a usual one, and a fact about the garden.

<br>

<img src="docs/img/screens.png" width="820" alt="Four screens: Just heard (a Redwing, with a play button), Today so far (busier than usual), Top five so far, and a garden fact">

<sub>Just heard, Today, Top five and a garden fact, drawn by the display with its sample data.</sub>

</div>

<br>

Birdy Display is firmware for the Waveshare ESP32-S3-Touch-AMOLED-2.16, a 46 mm square screen
with Wi-Fi and a speaker. It reads Birdy over your home Wi-Fi and draws its own screens in Birdy's
colours and type, so it works with any Birdy and needs nothing changed on the server.

It only **reads** from Birdy, and gently: today's numbers every 30 seconds, the facts every
15 minutes. It never changes Birdy's settings or data.

## What it does

- **Just heard:** The bird's photo, its name and when. Tap play to hear its recording.
- **Today:** Busier or quieter than usual, then detections and species against a usual day by
  now, hour by hour.
- **Top five so far:** Each bird's count today, with a tick at its usual by now.
- **Garden facts:** Birdy's facts, one at a time. Tap for the next.
- **Moves on by itself** when it's left alone, back to Just heard for a bird that's new this
  week. It can also play each new bird as it's heard.
- **Kind to the screen:** It dims after dusk and sleeps from bedtime until the dawn chorus, so
  the AMOLED isn't lit all night. Every few minutes its layout moves a few pixels.
- **Any way up:** It turns its screens to match, so it can stand on whichever side suits.

<p align="center">
  <img src="docs/img/more-screens.png" width="620" alt="Three more screens: a fact about the Redwing, the last bird heard when Birdy can't be reached, and the night screen's clock">
</p>
<p align="center"><sub>A fact about one bird, the last bird when Birdy can't be reached, and the night screen.</sub></p>

## What you need

- **Birdy**, the public release on a Raspberry Pi or a copy on another computer, on the same
  home network.
- **The display:** a [Waveshare ESP32-S3-Touch-AMOLED-2.16](https://docs.waveshare.com/ESP32-S3-Touch-AMOLED-2.16).
- **A microSD card** (FAT32) and a computer to write a small file on it.
- **2.4 GHz Wi-Fi**, which most home routers offer alongside 5 GHz.
- **A USB-C phone charger.**

## Setting it up

1. Put the microSD card in the display and plug it in. A card without settings gets a file to
   fill in, `birdy-display.json`, and the screen says so. Until it's set up, the display shows
   sample birds, marked as a sample, with that screen coming round among them.
2. Put the card in a computer and open `birdy-display.json` in a plain-text editor:

   ```json
   {
     "wifi": { "name": "Your Wi-Fi", "password": "its password" },
     "birdy": "http://birdnetpi.local:3001",
     "bedtime": "22:30"
   }
   ```

   - **birdy** is the address you open Birdy at in a browser.
   - **bedtime** is when the screen goes dark each night (22:30 if it's left out).
   - **message** is optional: a few words shown each time the display is turned on, before
     the birds (the sample ones, if it isn't set up yet). Tapping it moves on. To stop it, delete it
     from the card's file, put the card back and unplug the display for a moment.
   - **demo** is optional: `"demo": true` (no quotes needed round the `true`) shows the sample birds
     even with a Wi-Fi filled in. Change it to `false`, or delete it, to see your own.
3. Put the card back in the display. It says how it's getting on (joining the Wi-Fi, finding
   Birdy) and what's wrong if something is: a mistake in the file, a Wi-Fi it can't find or a
   password it refuses, or a Birdy it can't reach. Fix the card and put it back, and it starts
   again by itself.

Once the birds are showing, the card can come out: the display keeps its settings. To change
something later, edit the card, put it back and unplug the display for a moment.

**No card reader?** With the display plugged into a computer, `tools/device.py wifi` sets the Wi-Fi
over USB (see [Building it](#building-it)). Take the card out first: a card in the slot wins.

A card to print and put in the box, with the setup and how to use it, is in
[docs/quick-start.html](docs/quick-start.html). Open it in a browser and print it A4 landscape at
100%, then cut at the corner marks and fold at the middle marks.

**A stand** to 3D-print is in [hardware/](hardware/). The display stands in it with the USB-C at
the bottom and pushes out through the hole in the back. With the display in, plug the cable in from
inside the stand's curve, then lay the cable in the slot down the middle of the foot, so it runs
out behind, hidden from the front. Print `fit-test.stl` first: it's the front of the stand's cup, so sliding the display in checks the fit
in a short print, with no supports. Then `stand.stl`, which prints on its side with the speaker's
window on the bed. The other side is a roof over the inside of the cup, so turn supports on and
"on build plate only" off: they stand inside the cup, where the display hides any marks, and in
the foot's cable slot. An elephant foot compensation of about 0.15 mm keeps the edges on the bed
clean. `stand.scad` is the design, in [OpenSCAD](https://openscad.org), for changing it.
The card slot is covered, so take the display out to change the card.

`stand-short.stl` (from `stand-short.scad`) is the first version: 9 mm lower, without the cable's
slot. There's less room under the display, so a straight plug 25 mm long won't go in with the
display in the stand.

## Using it

- **Swipe** left or right through Just heard, Today, Top five and a garden fact. On the fact, tap
  or swipe up for the next one, and swipe down for the one before.
- **Tap play** on Just heard to hear the bird; tap again to stop.
- **Press and hold** anywhere for a second for settings: the volume, the daytime brightness, the
  theme (Birdy's light or dark look, or Auto: light by day, dark from dusk), and
  "Play new birds", which plays each new bird as it's heard (off at first). The page also says
  whether the Wi-Fi and Birdy are connected. These settings live on the display, not the card.
- **At night** it dims from half an hour after sunset and goes dark at bedtime, until Birdy's
  dawn chorus. Touch it in the dark to see the time and the day's totals.

## Good to know

- **The clock comes from Birdy**, so there's no time zone to set, and summer time follows Birdy.
  Until Birdy first answers, the display has no clock and doesn't sleep.
- **If Birdy can't be reached**, the display keeps the last birds and says since when, and picks up
  again by itself.
- **Birdy by name** (an address like `http://mac-mini.local:3001`): the display remembers the
  address the name last had, in case the name goes unanswered on the network for a while.
- **Before giving the display to someone else**, wipe what it has saved (the Wi-Fi password among
  it) with `idf.py -p /dev/cu.usbmodem101 erase-flash flash` (see below).

---

## Building it

The firmware is an [ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/v5.5.7/esp32s3/get-started/)
project in `firmware/`, using ESP-IDF 5.5.7, LVGL 9.6 and Waveshare's board package. Install
ESP-IDF, then:

```bash
. ~/esp/esp-idf/export.sh
cd firmware
idf.py build
idf.py -p /dev/cu.usbmodem101 flash
```

The port's name varies (`ls /dev/cu.usbmodem*` on a Mac). If it doesn't appear, hold BOOT while
plugging the display in.

`tools/device.py` talks to the display over the same USB cable: its log, screenshots, and a
console that shows any screen, pretends it's night, plays a recording and more. Set it up once
with `python3 -m venv tools/.venv && tools/.venv/bin/pip install -r tools/requirements.txt`:

```bash
tools/.venv/bin/python tools/device.py screenshot shot.png
tools/.venv/bin/python tools/device.py run "screen today"
tools/.venv/bin/python tools/device.py run "night 23:10"
tools/.venv/bin/python tools/device.py log --reset
```

`tools/fake_birdnet.py` makes up a BirdNET-Pi database, with birds arriving live and recordings
of made-up song, for running a real Birdy without a microphone. [CLAUDE.md](CLAUDE.md) says how
the code is laid out, why it's built the way it is, and how to test it all against Birdy.

Birdy's colours and type are generated, not copied by hand: `tools/gen_tokens.py` reads Birdy's
`tokens.css` and `tools/gen_fonts.py` builds the fonts. The results are committed, so building
needs neither Python nor Node.

## Licence

[MIT](LICENSE), as Birdy is. Bird photos fetched while the display runs (Wikipedia) keep their own
licences, and so do the fonts and sample photos below.

## Credits

- **Birdy**, whose look, colours and type this follows: [ideabake/birdy-pi](https://github.com/ideabake/birdy-pi).
- **Fonts:** [Figtree](https://github.com/erikdkennedy/figtree) by Erik Kennedy and
  [Source Serif 4](https://github.com/adobe-fonts/source-serif) by Adobe, both under the SIL Open
  Font Licence (in `assets/fonts`).
- **Sample photos**, in the firmware and the pictures above, from Wikimedia Commons: by Andreas
  Trepte, Francis C. Franklin, Alexis Lours and Frank Vassen, under the Creative Commons licences
  listed in [firmware/main/sample/CREDITS.md](firmware/main/sample/CREDITS.md).
