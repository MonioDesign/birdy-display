# Birdy Display

Firmware for a small desk screen that shows what [Birdy](https://github.com/ideabake/birdy-pi) has
heard: the bird just heard, today against a usual day, and a fact about the garden. It runs on a
Waveshare ESP32-S3-Touch-AMOLED-2.16 and reads Birdy's API over the home Wi-Fi.

**Where it is:** the firmware joins the Wi-Fi from a settings file on a microSD card, reads Birdy
and shows the first version's screens in Birdy's look with its data and Wikipedia's photos: swipe
between them, and the IMU turns them. Out of the box, with no Wi-Fi to join, it shows sample birds. It's in Birdy's light colours by day and its dark ones from dusk (or either, as chosen), dims at dusk, sleeps from bedtime to the dawn chorus and
moves its layout now and then for the AMOLED. It plays each bird's recording through its speaker,
on a tap or, if chosen on its settings screen, as each bird is heard. Tested against Birdy's public
release with made-up birds and recordings (`tools/fake_birdnet.py`). Not yet: the phone setup.
Keep this file describing how things are: replace a section when what it says changes.

## Repository
| Path | What |
|---|---|
| `firmware/` | The ESP-IDF project. `main/main.c` starts everything |
| `firmware/main/display.c` | Panel, touch and LVGL, with rotation done in software (see Display) |
| `firmware/main/orientation.c` | QMI8658 accelerometer: which way up the device is |
| `firmware/main/settings.c` | The settings card (`birdy-display.json`) into NVS; says on screen what's wrong with a bad file |
| `firmware/main/net.c` | Joins the home Wi-Fi and keeps trying; tells "not found" from "refused" |
| `firmware/main/birdy.c` | Reads Birdy (`/api/today`, `/api/insights`, `/api/series/days`, `/api/images`), fetches the photos, hands it all to the screens |
| `firmware/main/night.c` | The clock (Birdy's) and the night: dimmer from dusk, dark from bedtime to the dawn chorus |
| `firmware/main/audio.c` | Plays a recording: fetches the MP3 from Birdy, decodes it (`esp_audio_codec`) and sends it to the ES8311 and the speaker |
| `firmware/main/devconsole.c` | Developer console on the USB port: `screenshot`, `screen`, `transition`, `rotate`, `brightness`, `accel`, `birdy`, `night`, `message`, `wifi`, `play`, `volume`, `theme`, `sample` |
| `firmware/main/ui/theme.[ch]` | Birdy's type roles, scale, chips, drawn icons, number formatting and `seq` steps, on top of the generated tokens and fonts |
| `firmware/main/ui/model.h` | What the screens show, in the shape of Birdy's API; NULL or -1 for "not known" |
| `firmware/main/ui/screen_*.c` | One file per screen (see Decisions); `screens.c` moves between them |
| `firmware/main/ui/photo.[ch]` | Birds' photos: JPEG decoded once (`esp_new_jpeg`) and cut to fill a frame, from a quarter of the way down (heads are above the middle) |
| `firmware/main/ui/live.h` | Birdy's data as the screens get it (`screens_set_live`) |
| `firmware/main/ui/sample.c`, `main/sample/` | Sample data and photos, for the console before Birdy's data arrives (photo credits in `sample/CREDITS.md`) |
| `firmware/main/ui/generated/` | Made by the scripts in `tools/`; never edit by hand |
| `firmware/dependencies.lock` | Pins the component versions (committed) |
| `firmware/partitions.csv` | 16 MB: two 4 MB app slots for updates over Wi-Fi, a 64 KB core dump, 7.8 MB `storage` |
| `hardware/stand.scad` | A desk stand in OpenSCAD, the source: change it here, then export the STLs (the commands are at its top) |
| `hardware/stand.stl`, `fit-test.stl` | Exported, ready to slice: the stand laid on its speaker's side (supports inside the cup, not only from the bed), and the cup's front 18 mm stood on its face (no supports) |
| `hardware/stand-short.scad`, `stand-short.stl` | The first, shorter stand (91 mm, no cable slot), kept as it was printed. A straight 25 mm plug can't be pushed in with the display in it. Change `stand.scad`, not this |
| `tools/gen_tokens.py` | Birdy's `tokens.css` → `birdy_tokens.[ch]` (both themes, radii, motion), and a copy in `docs/` |
| `tools/gen_fonts.py` | `assets/fonts` → LVGL fonts for each type role |
| `tools/device.py` | Log, screenshot and console commands over USB, from the Mac |
| `tools/fake_birdnet.py` | A made-up BirdNET-Pi `birds.db` for testing against a real Birdy, with `--live` adding birds as they're "heard" and `--audio` a made-up recording for each (ffmpeg) |
| `assets/fonts/` | Birdy's Figtree and Source Serif 4 (variable woff2, OFL) |
| `README.md`, `docs/img/` | For people: what it is and how to set it up. The pictures are device screenshots of the sample data (`sample on` in the console), so they hold nothing from a real garden |
| `docs/quick-start.html` | A card for the box: setup and use on two A6 panels, printed A4 landscape at 100%, cut and folded. Birdy's tokens (`docs/birdy-tokens.css`, copied by `gen_tokens.py`) and fonts |

## Ground rules
- **Birdy is read-only from here.** GET requests only, and gently: `/api/today` no more than every
  30 s. Never call anything that writes (`/api/settings`, `/api/updates/*`, `/api/likelihood/override`,
  `/api/sightings` POST) unless a feature is added on purpose for it.
- **No household details in the repo**: no Wi-Fi names or passwords, addresses, hostnames, people's
  names or coordinates. Everything site-specific is entered on the device at setup and kept in NVS.
- **Birdy's look, not a new one.** Colours are generated from Birdy's
  `frontend/src/styles/tokens.css` (never a hex written by hand); type is Figtree and Source Serif 4
  at the roles in Birdy's `docs/DESIGN_SYSTEM.md`. Its rules apply here too: the finding first, every
  number with a baseline, colour only for data, 24-hour times (`06:26`), dates as `4 May`, no
  count-ups, motion is opacity and transform only.
- **Look after the AMOLED.** Nothing static for hours: dim or sleep at night, shift the layout a few
  pixels now and then, dark in the evening (the Auto theme) and always at night.
- **Tolerant of Birdy's version.** Birdy may be the public release on a Pi
  (`http://birdnetpi.local:3001` by default) or an older copy on another machine. A missing endpoint
  or field means "don't show that", never a crash or a blank screen. Keep the last good data when
  Birdy can't be reached, and say when it was last reached.

## Hardware

Waveshare ESP32-S3-Touch-AMOLED-2.16, in Waveshare's white case. Identified from the factory
firmware's boot log and `esptool flash_id`; pins from the
[Waveshare wiki](https://docs.waveshare.com/ESP32-S3-Touch-AMOLED-2.16) and
[schematic](https://files.waveshare.com/wiki/ESP32-S3-Touch-AMOLED-2.16/ESP32-S3-Touch-AMOLED-2.16-Schematic.pdf).

| Part | Detail |
|---|---|
| SoC | ESP32-S3R8 (QFN56, rev v0.2), 2 × 240 MHz, 8 MB octal PSRAM in package, 16 MB QIO flash |
| USB | Native USB-Serial/JTAG on the USB-C port (VID 0x303A, PID 0x1001); shows as `/dev/cu.usbmodem*` |
| Display | 2.16" AMOLED, 480 × 480, CO5300 over QSPI, big-endian RGB565. The `esp_lcd_co5300` driver can't swap X and Y, so rotation is done in software. Brightness is a panel command (0x51), there is no backlight. No TE pin is wired |
| Display pins | CS 12, SIO0–3 4/5/6/7, SCL 38, RESET 39 |
| Touch | CST9217 driver, I2C 0x5A, INT 11, RESET 40. The chip reports type 0x9220 (the wiki says CST9220) |
| I2C bus | SCL 14, SDA 15, shared by touch, AXP2101 (0x34), QMI8658, PCF85063, ES8311, ES7210 |
| Power | AXP2101 PMU; MX1.25 battery connector (3.7 V Li-ion), charges from USB; PWR button on the PMU |
| IMU | QMI8658 accelerometer and gyro at I2C 0x6B (INT1 17, INT2 21) |
| RTC | PCF85063A (INT 13) |
| Audio out | ES8311 codec, speaker amp enable on GPIO 46, speaker behind the grille on the right side |
| Audio in | ES7210 ADC, two microphones (echo cancellation) |
| I2S | MCLK 42, SCLK 9, LRCK 45, DSDIN 8, ASDOUT 10 |
| microSD | CMD 1, CLK 2, D0 3, CS 41 |
| Buttons | BOOT on GPIO 0, KEY on GPIO 18 (pulled up, low when pressed), PWR on the AXP2101 |
| Radio | 2.4 GHz Wi-Fi b/g/n only (no 5 GHz), Bluetooth 5 LE |

**Case** (Waveshare's outline drawing, in mm): 46.0 × 46.0 × 22.5 deep; glass 43.3 square; active
area 38.99 square; back corners R5.8; four back screws 37.0 × 34.0 apart. Looking at the screen:
three buttons on top (KEY, PWR, BOOT, Φ5.3 at 10 mm pitch), USB-C on the bottom, microSD slot on the
left, speaker grille on the right.

**Orientation.** In its stand (`hardware/`) the display stands USB-C down, at rotation 0: the
plug hangs behind the neck and the cable runs back along the foot. Without a stand, with the USB-C
at the bottom the case can't stand on a desk. Turned 90° anticlockwise it stands on the microSD side, with the USB-C on the right and the speaker
grille facing up; turned clockwise it would stand on (and muffle) the speaker. The screen is square,
so every orientation gets the same layout: the IMU turns it to match (`orientation.c`, after a second
steady; lying flat keeps the last rotation), and the console's `rotate` locks it. In LVGL's terms,
rotation 0 is USB-C at the bottom and the stand-on-the-microSD-side position is 270 (both checked
on the glass). The IMU's x runs along the panel's x and its y points up the screen; the readings
behind that are in `orientation.c`.

## Decisions so far
- **Toolchain:** ESP-IDF v5.5.7 (the board package needs 5.5.5 or later; the factory firmware was
  built with 6.1), LVGL 9.6, and the board support package `waveshare/esp32_s3_touch_amoled_2_16`
  2.0.2 from the component registry. Not Arduino: Waveshare's Arduino examples are pinned to LVGL 8.4.
- **Display:** the board package's `bsp_display_start()` goes through `esp_lvgl_adapter`, which
  won't rotate a QSPI panel without a TE pin. So `display.c` uses only `bsp_display_new()` and
  `bsp_touch_new()` and drives LVGL itself: two 40-line draw buffers in internal DMA RAM,
  `RGB565_SWAPPED`, and a flush that turns each strip with `lv_draw_rotate()`. LVGL turns touch
  points to match. Areas are rounded to even pixels, as the CO5300 needs. `lv_lock()` guards LVGL.
- **Scale:** 2 device pixels per Birdy CSS pixel (`BIRDY_SCALE`, and `SCALE` in `gen_fonts.py`):
  480 px is 39 mm, about 313 ppi, so this makes a CSS pixel about the size it is on a phone. The
  fonts are generated for each role at that size (Display 60, Body 30, Eyebrow 22 and so on).
- **Colours and fonts are generated and committed,** so building needs neither Python nor Node.
  Rerun the scripts when Birdy's tokens or the roles change.
- **The device draws its own screens** from Birdy's JSON, so it works with any Birdy and needs no
  change on the server. A later option: Birdy renders 480 × 480 frames with its share-card renderer
  (satori and resvg) and the device only shows them, so screens can be redesigned in JSX without
  reflashing.
- **Setup is a file on a microSD card** (FAT32), read at every power-on and saved in NVS, so the
  card can then come out. `birdy-display.json` at the card's root:
  ```json
  { "wifi": { "name": "…", "password": "…" }, "birdy": "http://birdnetpi.local:3001", "bedtime": "22:30" }
  ```
  JSON so that where a value starts and ends is exact. The card is read as it is: blank is blank
  (a rehearsal showed "blank keeps the last value" confuses). Without a card the display keeps what
  it last read, so taking the card out keeps the password off it. `bedtime` is optional (22:30
  without it). `message` (up to 399 bytes) is from whoever gave the display, and `"demo": true` shows the sample birds whatever the Wi-Fi: see Screens for both. Neither is in the template. A card
  without the file gets a template; a
  file that isn't right (curly quotes from TextEdit, a missing comma, an unquoted number, rich
  text) is explained on screen (curly quotes only when the file doesn't read: inside a value,
  as in a message, they're fine) and the display doesn't join. Until Birdy's data arrives a status
  screen says how far it has got (no card, the file to fill in or fix, joining, the Wi-Fi not
  found or refusing the password, Birdy's name not found, Birdy not answering), and the display
  checks the card every 3 s: put back changed, it restarts itself with it, so nobody needs to know
  to unplug it. A card taken out isn't a change. Once Birdy's data is showing, a changed card waits
  for the next power-on. With nothing to join at all (no card, or no Wi-Fi on it, and none saved: as
  it comes out of the box), it runs a demo meanwhile (see Screens). The password is never logged. Without a card reader, `tools/device.py
  wifi` sets the Wi-Fi over USB (it asks for the password without showing it); a card in the slot
  still wins at the next power-on, so take it out first.
- **Phone setup, later and optional:** a QR code joins a "Birdy Display" network, a captive page in
  Birdy's look picks the Wi-Fi, the device looks for Birdy on the network, and a settings page at
  `http://birdy-display.local` changes things afterwards. Holding KEY at power-on forgets the Wi-Fi.
- **Finding Birdy by name:** the card's address may be a name (`mac-mini.local`), found by mDNS
  (lwIP's `LWIP_DNS_SUPPORT_MDNS_QUERIES`). Over Wi-Fi the answer doesn't always come: in the
  rehearsal a Mac went unanswered for 18 minutes, then answered every time. So the address the name
  last had is kept (NVS namespace `birdy`, saved from main's loop because flash can't be written
  from the Birdy task's PSRAM stack) and used when the name goes unanswered. Requests go to the
  address; the screens show the name.
- **Reading Birdy:** `/api/today` every 30 s, `/api/insights` every 15 minutes (`facts` is
  `{shown, more}` now; a plain list is accepted too), and each bird's photo once:
  `/api/images/:scientificName` gives a Wikipedia thumbnail, asked for at 500 px (baseline JPEGs of
  30 to 70 KB) and fetched over HTTPS with the certificate bundle. 32 photos are kept in PSRAM. Some
  birds have none (`imageUrl` null): the screens leave an empty frame. After three missed reads
  (90 s) Just heard says "Can't reach Birdy since" Birdy's own last `soFar.cutoff`, and everything
  else keeps the last data. `/api/series/days` once a day gives the sunset.
- **The clock is Birdy's:** each `/api/today` answer has the UTC time in its HTTP `Date` header and
  Birdy's local time in `soFar.cutoff`, so the device runs its clock in UTC and takes the garden's
  offset from Birdy, to the quarter hour. No time zone to set, summer time follows Birdy, and no
  time server is needed. Until Birdy first answers there is no clock and no night.
- **The night** (`night.c`): 70% by day (or as set on the settings screen); from dusk (sunset +
  30 min) it fades to 40% (or the day's level, if that's lower); at bedtime (`bedtime` on the card, 22:30 by default) it goes black, which on an AMOLED
  is pixels off, until the dawn chorus: Birdy's `chorus`, sunrise plus the last week's usual start
  against it (06:30 until Birdy says). Not at dusk itself: in winter that's 16:30, the whole
  evening. Touched in the dark, the night screen comes up at 25% for 30 s; nothing swipes or
  moves on while it's asleep. `night 23:10` in the console pretends it's that time, `night off`
  goes back.
- **Light and dark** (Birdy's two palettes, both generated): the settings screen's Theme is Auto
  (the default), Light or Dark. Auto is light by day and dark from dusk, as `night.c` says
  (`screens_set_daylight`), and light until there's a clock (the demo). Each screen is built from
  `birdy`, the palette pointer, which `load()` sets for every screen, so a change is a rebuild (a
  cut). The night and dark screens are always dark. The setup QR code is dark on light in both.
- **The stand** (`hardware/stand.scad`): one bent ribbon, a foot under the display that turns up
  into a neck leaning back 25°, and a cup the display sits in with its glass flush. The sizes are
  Waveshare's drawing; a printed fit test fitted within a fraction of a millimetre (the case
  measured 46.14 mm wide with calipers), so print `fit-test.stl` again before changing the cup's
  size or fits. The three buttons share one slot (a hole each was too small for a finger), the
  speaker has a window (placed from a photo), the plug a hole underneath, and the push-out hole is
  in the back. The cable is plugged in with the display in the stand, from inside the bend: the neck
  is long enough to hold the plug lined up under the socket before pushing it in (`plug_travel`, for
  a plug up to 25 mm), and the cable then lies in a slot down the middle of the foot, out at the
  back, so the front stays whole. The microSD slot is covered: the card is only for setup. It prints on its side, so the
  cup's outside corners meet the sides as a 45° bevel: rounded all the way, they drooped into a lip
  at the bed and stepped at the top. The stand is light, so a
  hand on the foot steadies it when pressing the screen.
- **Burn-in care:** besides the night and the idle rotation, every 5 minutes the whole layout moves
  to the next of nine offsets within 4 px (a third of a millimetre), translating each screen's
  children, so no edge stays on the same pixels.
- **Memory:** internal RAM is the tight one (about 22 KB free, the largest block about 13 KB): the
  display's draw buffers take 77 KB of it. The Birdy and audio tasks' stacks, TLS and lwIP are in
  PSRAM, and Wi-Fi has 8 receive buffers rather than 16 (`sdkconfig.defaults`). Check with the
  console's `birdy` before adding anything big.
- **Recordings** (`audio.c`): `latest.fileName` from `/api/today` is fetched whole from
  `/api/audio/<fileName>` (BirdNET's MP3s, about 100 KB for 6 s; up to 2 MB) into PSRAM, decoded
  and played at the file's own rate, stereo mixed down to the one speaker, faded in and out over a
  few milliseconds so it doesn't click. Only the MP3 decoder is built in (the rest are off in
  `sdkconfig.defaults`), and the speaker (I2S, ES8311, amplifier) and decoder are set up for each
  recording and freed after it: they'd otherwise keep 11 KB of internal RAM. Playing costs about
  5 KB of it while it lasts. A recording Birdy doesn't have yet (a 404) leaves the play button faded.
- **Screens for the first version** (chosen from HTML mockups at 480 × 480; all built, from sample data):
  - **Just heard:** the photo across the top half with "First this week" (Birdy's `notable`) and the
    status chip on it, a play button on its lower edge, then the name (smaller when it's long), time
    and minutes ago. Tapping play plays the bird's recording (a stop square while it plays; tap to
    stop). Swiping away or bedtime stops it; a new bird arriving while it plays waits for the end.
  - **Today:** the finding first ("Busier than usual", with Birdy's 15% band), detections and species
    against a usual day by now, and the hours as a strip on the `seq` ramp (hours to come outlined).
  - **Top five so far:** each bird's count as a bar, with a tick at its usual by now.
  - **A garden fact,** as Birdy's fact share card: the headline's first number big (the rest of the
    sentence under it), or the bird's photo for a fact about one bird, then the detail. The detail
    is dropped if it doesn't fit.
  - **Out of reach:** Just heard with the last bird and "Can't reach Birdy since 10:12".
  - **Setup:** a QR code that joins the display's own "Birdy Display" Wi-Fi.
  - **Night:** the screen sleeps from bedtime and wakes for the dawn chorus (see "The night").
    Touched, it shows a dim clock, the day's totals against usual and when it wakes.
  - **Settings:** press and hold any day screen for a second. Volume and the daytime brightness in
    steps of ten (each volume step plays the latest bird at the new level), the theme (Auto, Light,
    Dark), "Play new birds" (off at first), and lines on the Wi-Fi, Birdy's address and when it was
    last reached, and the firmware version, for when something isn't working. Done, or 30 s
    untouched, goes back. The page is full: anything more needs room made. Kept in
    NVS (`settings` namespace: `volume`, `brightness`, `theme`, `autoplay`), not on the card, so it's set on
    the display and lasts through restarts. Bedtime stays card-only so it can't be set in two places.
  - **Play new birds** (autoplay): each new recording plays as it arrives, on Just heard; on another
    day screen only after a minute untouched, moving to Just heard to play it. Not the bird already
    there when the data first comes, not asleep, not when Birdy can't be reached.
  - **The demo** (`screens_start_demo`, from `main.c`): with no Wi-Fi to join, or with `"demo": true` on the
    card (kept in NVS like the rest; it joins nothing, and the status screen says to change it to false), the sample birds go
    round as the day screens do (Just heard, Today, Top five, both facts), each marked "SAMPLE
    BIRDS" along the bottom (`make_room` lifts the facts and Top five clear of it), with the
    status screen saying what to put on the card as the sixth. Swipes and the settings screen work;
    the sample's play button is faded (no recording on the display); there's no night (no clock
    without Birdy). Putting a card in restarts it, as on any setup screen.
  - **A message** (the card's `message`): at each power-on, when the birds appear (the demo's, when there's
    no Wi-Fi yet, so it's the first thing seen out of the box), before Just heard, in
    Birdy's serif when it's short (Section, then Takeaway) and its body text when it's long, with
    "Tap to see what Birdy has heard". Any touch moves on, until the next power-on; it stays
    until touched, and goes for good when it's deleted from the card and the card is read again. It's
    personal, so it lives on the card and in NVS, never in the repo. `message "Words"` in the
    console tries a wording without keeping it.
  - Swipe left and right through the day screens: Just heard, Today, Top five and a fact. On the
    fact, a tap or a swipe up shows the next fact, a swipe down the one before.
  - Left alone for a minute, it moves on every 30 s by itself (a new fact each time round), and
    goes back to Just heard for a bird Birdy calls notable ("First this week"). Not for every bird:
    a garden hears one a minute or more, so the other screens would hardly be seen.
  - Every screen can still be shown from the console (`screen out-of-reach`); before Birdy's data
    they use the sample data. Each screen is rebuilt with a straight cut when Birdy's data changes.
  - Screens change on LVGL's next cycle (`lv_async_call`), never inside a touch's event handler:
    loading a screen deletes the old one while LVGL is still delivering the event to it, which
    corrupted the heap and restarted the device.
  - Screens are built and drawn only in LVGL's task (8 KB stack). The console's commands hand
    their screen changes and screenshots to it with `lv_async_call`: the console's 6 KB stack
    overflowed drawing the settings screen for a screenshot.
- **Screens change with a straight cut** (chosen on the glass). A full redraw takes about 100 ms
  here (QSPI, software rotation, 40-line buffers), so LVGL's own fades and slides stutter. The
  alternative, kept behind `transition dip` in the console, dips through black with the panel's
  brightness (0x51: down in 120 ms, the new screen drawn while dark, up in 200 ms, Birdy's motion
  tokens). Brightness changes go under the LVGL lock, as the command shares the bus with the frames.
- **The version** is `PROJECT_VER` in `firmware/CMakeLists.txt` (1.0 is the first release; 1.1 shows the message at each power-on and adds `demo`), shown
  on the settings screen and in the boot log. Raise it for each release.
- **Releases** (later): GitHub Actions builds the firmware; an install page with ESP Web Tools flashes
  it from a browser; the device can update itself from the latest release over Wi-Fi.

## Later ideas (not for the first version)
- **Watchlist alerts:** a soft chime and the bird on screen for a new, unusual or returning bird
  (`/api/notifications/unread`). Quiet at night.
- **Listen live:** play the garden microphone through the speaker (`/api/audio/live`).
- **"Who's singing?"**, a quiz by ear on the device using Birdy's Learn clips (`/api/learning/*`),
  with picture-only rounds for children.
- **A "Spotted" button** for the household league. It POSTs to `/api/sightings`, so it would be a
  deliberate exception to the read-only rule.
- **Weather and a clock face** for the night or idle screen.
- **The battery:** pick it up and take it to the window, with the IMU waking it.
- **The microphones as another listening station**, streaming to BirdNET (it accepts RTSP inputs).
  Indoors this hears little, so only by an open window. Speculative.
- **Screens drawn by Birdy:** a display endpoint renders 480 × 480 frames with the share-card
  renderer, and the device shows them (see Decisions).

## Birdy API (from the public repo; check against the real one)
- `GET /api/today`, built by `backend/services/today.js`, returns:
  - `latest` {`commonName`, `scientificName`, `time`, `minutesAgo`, `confidence`, `notable`,
    `status`, `fileName`}
  - `soFar` {`detections`, `usualDetections`, `species`, `usualSpecies`}
  - `top[]` {`commonName`, `today`, `usualByNow`, `hours[]`}
  - `hours[]` {`hour`, `today`, `median`, `q1`, `q3`}
  - `chorus` {`onset`, `sunrise`, `relToSunrise`, `firstVoice`, `usualRelToSunrise`}, in minutes
    after midnight; `date` and `soFar.cutoff` are Birdy's local date and time
- `GET /api/insights` returns `facts` (ready-made sentences).
- `GET /api/series/days?from=YYYY-MM-DD&to=YYYY-MM-DD` returns `days[]` {`date`, `detections`,
  `species`, `chorusOnsetMin`, `sunriseMin`, `sunsetMin`, `firstVoice`}.
- `GET /api/images/:scientificName` returns {`imageUrl`}, a Wikipedia thumbnail (HTTPS, outside the
  home network).
- `GET /api/notifications/unread` covers watchlist alerts. `GET /api/weather/current`.
  `GET /api/health`.
- `GET /api/audio/...` serves recordings and `GET /api/audio/live` the live stream.
- `GET /api/config` gives the site name and features (public version only).

## Commands
ESP-IDF lives in `~/esp/esp-idf` (tools in `~/.espressif`). On macOS it was installed with
Homebrew's Python 3.12, which must come first on the PATH when loading it:
```bash
export PATH="/opt/homebrew/opt/python@3.12/libexec/bin:$PATH" && . ~/esp/esp-idf/export.sh
cd firmware
idf.py build
idf.py -p /dev/cu.usbmodem101 flash          # then: idf.py -p /dev/cu.usbmodem101 monitor (Ctrl-] quits)
```
From the repo root, with the tools' Python (`python3 -m venv tools/.venv && tools/.venv/bin/pip
install -r tools/requirements.txt`):
```bash
tools/.venv/bin/python tools/device.py screenshot shot.png   # what LVGL draws, before rotation
tools/.venv/bin/python tools/device.py run "screen today"    # show a screen; "screen" alone lists them
tools/.venv/bin/python tools/device.py run "rotate 270"      # or 0, 90, 180, auto; also "brightness 40"
tools/.venv/bin/python tools/device.py accel                 # the IMU and the rotation it asks for
tools/.venv/bin/python tools/device.py run "birdy"           # uptime, last restart, Wi-Fi, Birdy, memory, night
tools/.venv/bin/python tools/device.py run "night 23:10"     # pretend it's 23:10; "night off" for the real time
tools/.venv/bin/python tools/device.py run "play"            # play (or stop) the latest bird's recording
tools/.venv/bin/python tools/device.py run "volume 50"       # 0 to 100, until the next restart (the settings screen keeps it)
tools/.venv/bin/python tools/device.py run "theme light"     # or dark, auto; until the next restart
tools/.venv/bin/python tools/device.py run "sample on"       # the sample data instead of Birdy's, for pictures; "sample off" 
tools/.venv/bin/python tools/device.py run 'message "Hello"' # try a message's wording (not kept)
tools/.venv/bin/python tools/device.py wifi                  # join another Wi-Fi without the card
tools/.venv/bin/python tools/device.py log --reset           # restart and print the boot log
python3 tools/gen_tokens.py [path/to/birdy/frontend/src/styles/tokens.css]   # default: public repo
tools/.venv/bin/python tools/gen_fonts.py                    # needs Node for npx lv_font_conv
```
Opening the port doesn't restart the device (`device.py` lowers RTS before DTR); `idf.py monitor`
does. Only one program can hold the port. The `birdy` console command and the log show the Wi-Fi's
name (never its password): keep them out of anything shared.

**Testing against a real Birdy without a microphone:** Birdy only reads BirdNET-Pi's `birds.db`, so
a made-up one is enough. Clone Birdy's public repo, `npm ci` in `backend/` and `frontend/`, and
`npm run build` in `frontend/` (Node 24). Then, with a data directory whose `config.json` points
`birdnet.dbPath` at the made-up database:
```bash
python3 tools/fake_birdnet.py --db path/to/birds.db --days 56          # fill it, up to now
python3 tools/fake_birdnet.py --db path/to/birds.db --live --audio path/to/By_Date   # keep adding birds, with recordings
cd path/to/birdy-pi/backend && BIRDY_DATA_DIR=path/to/data HOST=0.0.0.0 PORT=3001 node server.js
```
`HOST=0.0.0.0` lets the display reach it; the card's `birdy` is then this computer's address.
`--audio` needs ffmpeg and writes where BirdNET-Pi keeps recordings (`By_Date/<date>/<Species>/`):
point the config's `birdnet.audioBase` at the same folder. The songs are made-up chirps, a pitch of
their own for each species.

Before giving a display to someone, wipe everything it has saved (the Wi-Fi password, Birdy's
address, core dumps, which may hold RAM) and put the firmware back:
```bash
idf.py -p /dev/cu.usbmodem101 erase-flash flash
```

Restore Waveshare's factory firmware (the backup is not in the repo):
```bash
esptool.py --chip esp32s3 --port /dev/cu.usbmodem101 write_flash 0 factory-backup/waveshare-factory-16MB.bin
```
If the port doesn't appear, hold BOOT while plugging in the USB-C to enter download mode.
