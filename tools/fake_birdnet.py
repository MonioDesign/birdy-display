#!/usr/bin/env python3
"""A made-up BirdNET-Pi database, so Birdy can run without a microphone or BirdNET.

Birdy only reads BirdNET-Pi's birds.db (a `detections` table it copies a minute at a time), so a
birds.db of invented detections is all it needs. This writes one with a year or more of history
for a UK garden: about thirty species, a dawn chorus that follows sunrise, winter thrushes, summer
warblers and swifts, an owl at night, and busy and quiet days. Then, with --live, it keeps adding
birds as they are "heard", so Birdy's Just heard and Today move like the real thing.

The history is the same each time for the same dates (seeded by date); live birds are random.
With --audio, each live bird also gets a recording where BirdNET-Pi keeps them
(DIR/YYYY-MM-DD/Species_Name/file.mp3, Birdy's `birdnet.audioBase`): six seconds of made-up song
at 48 kHz, a pitch of its own for each species. Standard library only, plus ffmpeg for --audio.

    python3 tools/fake_birdnet.py --db ~/Work/birdy-test/birdnet/birds.db --days 420
    python3 tools/fake_birdnet.py --db ~/Work/birdy-test/birdnet/birds.db --live
    python3 tools/fake_birdnet.py --db ~/Work/birdy-test/birdnet/birds.db --live --audio ~/Work/birdy-test/birdnet/By_Date
"""

import argparse
import math
import os
import random
import re
import sqlite3
import subprocess
import time
import zlib
from datetime import date, datetime, timedelta, timezone
from pathlib import Path
from zoneinfo import ZoneInfo

ZONE = ZoneInfo("Europe/London")
LAT, LNG = 51.5, -0.13  # central London: any UK garden will do

# Scientific name, BirdNET's common name, detections on a usual day, when it's here, when it calls.
# Seasons: resident, winter (mid-October to late March), summer (April to September),
# swift (May to early August), chiffchaff (mid-March to mid-October).
SPECIES = [
    ("Erithacus rubecula", "European Robin", 90, "resident", "song"),
    ("Turdus merula", "Eurasian Blackbird", 60, "resident", "song"),
    ("Cyanistes caeruleus", "Eurasian Blue Tit", 70, "resident", "song"),
    ("Parus major", "Great Tit", 65, "resident", "song"),
    ("Troglodytes troglodytes", "Eurasian Wren", 55, "resident", "song"),
    ("Prunella modularis", "Dunnock", 35, "resident", "song"),
    ("Passer domesticus", "House Sparrow", 50, "resident", "day"),
    ("Columba palumbus", "Common Wood-Pigeon", 60, "resident", "day"),
    ("Pica pica", "Eurasian Magpie", 25, "resident", "day"),
    ("Corvus corone", "Carrion Crow", 20, "resident", "day"),
    ("Corvus monedula", "Eurasian Jackdaw", 15, "resident", "day"),
    ("Aegithalos caudatus", "Long-tailed Tit", 18, "resident", "day"),
    ("Carduelis carduelis", "European Goldfinch", 25, "resident", "day"),
    ("Fringilla coelebs", "Common Chaffinch", 12, "resident", "song"),
    ("Streptopelia decaocto", "Eurasian Collared-Dove", 15, "resident", "day"),
    ("Periparus ater", "Coal Tit", 10, "resident", "song"),
    ("Turdus philomelos", "Song Thrush", 12, "resident", "song"),
    ("Sturnus vulgaris", "European Starling", 15, "resident", "day"),
    ("Sitta europaea", "Eurasian Nuthatch", 6, "resident", "day"),
    ("Dendrocopos major", "Great Spotted Woodpecker", 4, "resident", "day"),
    ("Pyrrhula pyrrhula", "Eurasian Bullfinch", 1.5, "resident", "day"),
    ("Chloris chloris", "European Greenfinch", 4, "resident", "song"),
    ("Larus argentatus", "Herring Gull", 8, "resident", "day"),
    ("Psittacula krameri", "Rose-ringed Parakeet", 10, "resident", "day"),
    ("Strix aluco", "Tawny Owl", 6, "resident", "night"),
    ("Turdus iliacus", "Redwing", 25, "winter", "redwing"),
    ("Turdus pilaris", "Fieldfare", 4, "winter", "day"),
    ("Sylvia atricapilla", "Eurasian Blackcap", 8, "summer", "song"),
    ("Phylloscopus collybita", "Common Chiffchaff", 15, "chiffchaff", "song"),
    ("Apus apus", "Common Swift", 20, "swift", "day"),
]


def sun_times(d):
    """Sunrise and sunset for the date, as local minutes after midnight (the sunrise equation)."""
    n = (datetime(d.year, d.month, d.day, 12, tzinfo=timezone.utc).timestamp() / 86400 + 2440587.5) - 2451545.0 + 0.0008
    j = n - LNG / 360
    m = (357.5291 + 0.98560028 * j) % 360
    c = 1.9148 * sin(m) + 0.02 * sin(2 * m) + 0.0003 * sin(3 * m)
    lam = (m + c + 180 + 102.9372) % 360
    transit = 2451545.0 + j + 0.0053 * sin(m) - 0.0069 * sin(2 * lam)
    decl = math.asin(sin(lam) * sin(23.4397))
    cos_w = (sin(-0.833) - sin(LAT) * math.sin(decl)) / (cos(LAT) * math.cos(decl))
    w = math.degrees(math.acos(max(-1, min(1, cos_w))))

    def local_minutes(jd):
        t = datetime.fromtimestamp((jd - 2440587.5) * 86400, timezone.utc).astimezone(ZONE)
        return t.hour * 60 + t.minute + t.second / 60

    return local_minutes(transit - w / 360), local_minutes(transit + w / 360)


def sin(deg):
    return math.sin(math.radians(deg))


def cos(deg):
    return math.cos(math.radians(deg))


def presence(season, d):
    """How present a species is on the date, 0 to 1, with soft edges for arrivals and departures."""
    doy = d.timetuple().tm_yday

    def window(start, end, ramp=10):
        # start and end are days of the year; the window may wrap over the new year
        length = (end - start) % 365
        x = (doy - start) % 365
        if x > length:
            return 0.0
        return min(1.0, x / ramp, (length - x) / ramp)

    if season == "resident":
        return 1.0
    if season == "winter":
        return window(288, 84)  # 15 Oct to 25 Mar
    if season == "summer":
        return window(91, 258) + 0.08 * (1 - window(91, 258))  # a few stay the winter
    if season == "chiffchaff":
        return window(74, 288)
    if season == "swift":
        return window(125, 222, ramp=5)
    raise ValueError(season)


def song_factor(d):
    """Birds sing most in spring and least in late autumn."""
    doy = d.timetuple().tm_yday
    return 1 + 0.5 * math.cos(2 * math.pi * (doy - 110) / 365)


def profile(kind, sunrise, sunset):
    """When in the day a kind of bird is heard: (weight, ('gauss', mean, sd) or ('flat', a, b))."""
    day = ("flat", sunrise + 20, sunset - 10)
    if kind == "song":
        return [(0.5, ("gauss", sunrise + 25, 45)), (0.35, day), (0.15, ("gauss", sunset - 30, 35))]
    if kind == "day":
        return [(0.25, ("gauss", sunrise + 90, 60)), (0.75, day)]
    if kind == "night":
        return [(0.5, ("flat", sunset + 30, 1440)), (0.5, ("flat", 0, sunrise - 40))]
    if kind == "redwing":  # thin calls overhead at night, as well as by day
        return [(0.6, day), (0.2, ("flat", sunset + 60, 1440)), (0.2, ("flat", 0, sunrise - 60))]
    raise ValueError(kind)


def density(parts, minute):
    """Share of a day's detections per minute at that minute."""
    total = 0.0
    for weight, (shape, a, b) in parts:
        if shape == "gauss":
            total += weight * math.exp(-0.5 * ((minute - a) / b) ** 2) / (b * math.sqrt(2 * math.pi))
        elif a <= minute < b:
            total += weight / (b - a)
    return total


def sample_minute(parts, rng):
    weight_sum = sum(w for w, _ in parts)
    pick = rng.random() * weight_sum
    for weight, (shape, a, b) in parts:
        pick -= weight
        if pick <= 0:
            break
    m = rng.gauss(a, b) if shape == "gauss" else rng.uniform(a, b)
    return min(1439.99, max(0.0, m))


def poisson(lam, rng):
    if lam <= 0:
        return 0
    if lam > 30:
        return max(0, round(rng.gauss(lam, math.sqrt(lam))))
    limit, k, p = math.exp(-lam), 0, 1.0
    while True:
        p *= rng.random()
        if p <= limit:
            return k
        k += 1


def day_plan(d):
    """Each species' expected count for the date: the same every time for the same date."""
    rng = random.Random(f"plan-{d.isoformat()}")
    busy = math.exp(rng.gauss(0, 0.25))  # weather: some days are busier for everyone
    sunrise, sunset = sun_times(d)
    plan = []
    for sci, com, usual, season, kind in SPECIES:
        here = presence(season, d)
        if here <= 0:
            continue
        singing = song_factor(d) if kind == "song" else 1.0
        expected = usual * here * singing * busy * math.exp(rng.gauss(0, 0.35))
        plan.append((sci, com, expected, profile(kind, sunrise, sunset)))
    return plan


def row(d, minute, sci, com, rng):
    secs = int(minute * 60)
    t = f"{secs // 3600:02d}:{secs // 60 % 60:02d}:{secs % 60:02d}"
    conf = round(rng.uniform(0.7, 0.98), 4)
    week = min(48, int((d.timetuple().tm_yday - 1) / 7.6) + 1)
    file_name = f"{com.replace(' ', '_').replace(chr(39), '')}-{int(conf * 100)}-{d.isoformat()}-birdnet-{t}.mp3"
    return (d.isoformat(), t, sci, com, conf, LAT, LNG, 0.7, week, 1.25, 0.0, file_name)


INSERT = """INSERT INTO detections (Date, Time, Sci_Name, Com_Name, Confidence, Lat, Lon, Cutoff, Week,
    Sens, Overlap, File_Name) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)"""


def open_db(path, fresh):
    path = Path(path).expanduser()
    path.parent.mkdir(parents=True, exist_ok=True)
    if fresh and path.exists():
        path.unlink()
    db = sqlite3.connect(path)  # BirdNET-Pi's default rollback journal, as Birdy expects
    db.execute("""CREATE TABLE IF NOT EXISTS detections (
        Date DATE, Time TIME, Sci_Name VARCHAR(100) NOT NULL, Com_Name VARCHAR(100) NOT NULL,
        Confidence FLOAT, Lat FLOAT, Lon FLOAT, Cutoff FLOAT, Week INT, Sens FLOAT, Overlap FLOAT,
        File_Name VARCHAR(100) NOT NULL)""")
    db.execute("CREATE INDEX IF NOT EXISTS detections_Com_Name ON detections (Com_Name)")
    db.execute("CREATE INDEX IF NOT EXISTS detections_Date_Time ON detections (Date DESC, Time DESC)")
    return db


def backfill(db, days, now):
    """Every day from `days` ago up to now, replacing what's there."""
    today = now.date()
    now_minute = now.hour * 60 + now.minute + now.second / 60
    total = 0
    for k in range(days, -1, -1):
        d = today - timedelta(days=k)
        rng = random.Random(f"birds-{d.isoformat()}")
        rows = []
        for sci, com, expected, parts in day_plan(d):
            for _ in range(poisson(expected, rng)):
                m = sample_minute(parts, rng)
                if d < today or m <= now_minute:
                    rows.append(row(d, m, sci, com, rng))
        rows.sort(key=lambda r: r[1])
        db.executemany(INSERT, rows)
        total += len(rows)
    db.commit()
    return total


def record(audio, r):
    """A made-up recording for detection row `r`: phrases of falling chirps at the species' own pitch,
    over a little noise, as BirdNET-Pi's clips have the garden behind the bird."""
    date, com, file_name = r[0], r[3], r[11]
    species = re.match(r"^(.+?)-\d+-\d{4}-\d{2}-\d{2}-birdnet-", file_name).group(1)  # as Birdy reads it
    path = os.path.join(audio, date, species, file_name)
    if os.path.exists(path):
        return
    os.makedirs(os.path.dirname(path), exist_ok=True)
    h = zlib.crc32(com.encode())
    f0, note, gap = 2200 + h % 2800, 0.08 + (h >> 12) % 8 / 100, 0.05 + (h >> 16) % 6 / 100
    period, phrase = note + gap, 0.9 + (h >> 20) % 10 / 10
    u = f"mod(mod(t,{phrase + 0.8}),{period})"
    song = (f"0.35*sin(2*PI*({f0}*{u}-{f0 * 3}*{u}*{u}))*lt({u},{note})*sin(PI*{u}/{note})"
            f"*lt(mod(t,{phrase + 0.8}),{phrase})*gt(t,0.5)*lt(t,5.5)")
    subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-f", "lavfi",
                    "-i", f"aevalsrc=exprs='{song}+0.01*(random(0)*2-1)':s=48000:d=6",
                    "-ac", "2", "-b:a", "128k", path], check=True)


def live(db, interval, audio=None):
    """Add the birds heard since the last one, then keep going every `interval` seconds."""
    rng = random.Random()
    if audio:  # the last few birds before now get recordings too, so there's one to play at once
        for r in db.execute("SELECT * FROM detections ORDER BY Date DESC, Time DESC LIMIT 5").fetchall():
            record(audio, r)
    last = db.execute("SELECT Date, Time FROM detections ORDER BY Date DESC, Time DESC LIMIT 1").fetchone()
    since = datetime.fromisoformat(f"{last[0]}T{last[1]}").replace(tzinfo=ZONE) if last else datetime.now(ZONE)
    print(f"Live from {since:%Y-%m-%d %H:%M:%S}; Ctrl-C stops", flush=True)
    while True:
        now = datetime.now(ZONE)
        rows = []
        t = since
        while t < now:  # a minute at a time, so a long gap is caught up too
            step = min(now, t + timedelta(minutes=1))
            d = t.date()
            minute = t.hour * 60 + t.minute + t.second / 60
            span = (step - t).total_seconds() / 60
            for sci, com, expected, parts in day_plan(d):
                for _ in range(poisson(expected * density(parts, minute) * span, rng)):
                    rows.append(row(d, minute + rng.random() * span, sci, com, rng))
            t = step
        if rows:
            rows.sort(key=lambda r: (r[0], r[1]))
            db.executemany(INSERT, rows)
            db.commit()
            for r in rows:
                print(f"{r[0]} {r[1]}  {r[3]}", flush=True)
                if audio:
                    record(audio, r)
        since = now
        time.sleep(interval)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--db", required=True, help="where to write birds.db")
    ap.add_argument("--days", type=int, help="write a fresh database with this many days of history, up to now")
    ap.add_argument("--live", action="store_true", help="keep adding birds as they are heard")
    ap.add_argument("--interval", type=float, default=30, help="seconds between live additions (default 30)")
    ap.add_argument("--audio", metavar="DIR", help="with --live: write each bird's recording under DIR (needs ffmpeg)")
    args = ap.parse_args()
    if not args.days and not args.live:
        ap.error("give --days, --live or both")
    db = open_db(args.db, fresh=bool(args.days))
    if args.days:
        n = backfill(db, args.days, datetime.now(ZONE))
        print(f"Wrote {n} detections over {args.days + 1} days to {args.db}", flush=True)
    if args.live:
        try:
            live(db, args.interval, os.path.expanduser(args.audio) if args.audio else None)
        except KeyboardInterrupt:
            pass


if __name__ == "__main__":
    main()
