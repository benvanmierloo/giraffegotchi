# Measurements

## Part A: on-device serial check of groups 2–6 after the merge (2026-12-04)

Board: CYD at `/dev/cu.usbserial-140`, branch `glow-up` at b0bba1b (the merge of groups 2–6).

**Flash.** `bun prep` wrote 48,277 B of LittleFS data (5.3% of the 917,504 B `huge_app.csv` FS). Only icons, food, balls and dreams are left; every animal's poses are skipped. Then `bun flash` (first flash on the new table):
- release app 2,462,161 B = 78.3% of 3 MB;
- `DEBUG_KEYS` app 2,492,629 B = 79.2%.

**Saves survived the repartition.** The boot read `[save] v2 load` with all six blocks and `active=panda` with the same meters as before the flash. NVS was untouched.

**Release boot.** `[heap] setup done: free=75,988 largest8bit=17,396`. This matches the brief's ≈75,950 / 17,396.

**Scripted run.** A `DEBUG_KEYS` build ran a 625 s capture (`bun run serial:capture -- --seconds 625 --reset --keys ...`) through 100 s per animal: panda → giraffe → groundhog → flamingo → cheetah → duck → back to panda. Each block was:
- `h`;
- 12 × `e` (all 11 forced emotions, then off);
- `f`, `d`, `p`, `k`, `c`, `z`;
- `a` `a` (away on/off);
- `g` `g` (baby on/off);
- `P` / `B` (picker round-trip);
- `h`, then `s` (next animal).

**Result.** One boot, no `[lv-assert]`, panic or reboot, and no arena warnings. Every animal logged:
- all 12 `[rig] emotion override` lines, 6 × each;
- away on (`visible=0`) and off (`visible=1`);
- baby and grown-up tweens;
- picker open and closed;
- `[swap] now <next>`.

The rig re-attached each animal in 5.0–9.5 ms (arena use per animal: panda 65,556 B, duck 65,504 B, cheetah 56,620 B, groundhog 44,268 B, giraffe 33,932 B, flamingo 33,540 B, all within the 72,000 B arena).

| Animal | frame avg (ms) | worst 3 s avg | max frame | pet-parts draw avg / max | free heap during its block | largest block |
|---|---|---|---|---|---|---|
| panda | 25.8 | 36.4 | 173.6 | 3.6 / 54.1 | 58,252–75,144 | 6,132–17,396 |
| giraffe | 32.5 | 50.8 | 172.0 | 4.1 / 35.6 | 62,892–73,768 | 6,644–16,372 |
| groundhog | 26.7 | 35.7 | 173.8 | 3.0 / 32.9 | 58,036–73,768 | 5,620–16,372 |
| flamingo | 31.4 | 46.9 | 173.5 | 3.0 / 19.8 | 58,024–68,900 | 5,620–11,764 |
| cheetah | 36.8 | 59.4 | 188.6 | 4.1 / 38.1 | 58,000–68,880 | 5,876–11,764 |
| duck | 33.1 | 43.8 | 177.1 | 3.7 / 33.4 | 58,008–68,884 | 5,876–11,252 |

The frame columns come from `[rig] <sp> rig:` lines, 3 s windows, frames that drew something. Frames over 100 ms are full-screen repaints: the swap, the picker panel (~173 ms every time), the away toggle and the baby tween. The pet's own parts take 3–4 ms of an average frame. Free heap dips to ~58 KB only while the picker panel is up.

**Missing optional art no-ops as expected.** On the sprite path these logged a `[png] ... open failed` and drew nothing:
- giraffe, groundhog and flamingo daydreams: they declared `dreamN = 3` with no dream art;
- the duck's beach ball: `[ball] duck: none`, and its kick played without a ball.

**Heap.** Free heap sat at ~68.9 KB between events. The largest free block moved between 5.6 and 17.4 KB over the run: it fell to ~6 KB at the first picker round-trip and came back to 16.4 KB only at times (giraffe and groundhog). The cause was not isolated on the sprite firmware. Part B below shows the same run with the largest block flat.

**Not checked here (needs eyes or fingers):** how each animal looks, the touch gaze and the picker faces. These are listed in the overnight log's "Morning checks".

## Part B: group 7, sprite path removed (2026-12-04)

**Build.** `max_app_4MB.csv`:
- release app 2,578,761 B = 63.5% of 4,063,232 B;
- `DEBUG_KEYS` app 2,609,441 B = 64.2%;
- `env:gift` 2,578,569 B.

The app grew by 116,600 B over Part A. The props are now referenced, so the linker keeps them, and PNGdec and LittleFS went. Static RAM (.data + .bss) fell from 101,088 B to 54,784 B; PNGdec's static decoder object accounted for most of it.

**Saves.** One `bun upload` wrote the new partition table. Before it, the boot read active=panda, H99 T99 F99 C100 w18, giraffe/flamingo/cheetah H100 T100 F100, groundhog/duck H99 T99 F99. After it, the boot read the same animal and the same values for all six blocks.

**Heap after setup (release, WiFi on at boot then off):**

| | free | largest block |
|---|---|---|
| before (sprite path, `huge_app.csv`) | 75,988 | 17,396 |
| after (no sprite path, `max_app_4MB.csv`) | 125,596 (125,476 on a second boot) | 38,900 |
| change | +49.6 KB | +21.5 KB |

The `DEBUG_KEYS` builds' boots read 75,552 / 17,396 before and 125,068 / 38,900 after.

**Scripted run.** A `DEBUG_KEYS` build ran 725 s with the same per-animal script as Part A, then 18 × `s` (all six animals three times). The result:
- one boot; no `[lv-assert]`, panic or reboot;
- every animal: all 12 emotion overrides, away on/off, baby/grown-up, picker open/closed;
- `[ball] ok` for panda, giraffe, flamingo and cheetah; `[ball] duck: none` (no art).

| Animal | frame avg (ms) | worst 3 s avg | max frame | pet-parts draw avg / max | free heap during its block | largest block |
|---|---|---|---|---|---|---|
| panda | 24.2 | 41.6 | 244.9 | 3.9 / 58.5 | 107,464–124,660 | 38,900 |
| giraffe | 28.7 | 45.8 | 241.1 | 4.1 / 38.5 | 107,216–123,388 | 38,900 |
| groundhog | 24.8 | 32.4 | 242.3 | 3.2 / 23.0 | 107,120–123,304 | 38,900 |
| flamingo | 27.1 | 43.6 | 243.9 | 3.1 / 23.5 | 107,112–123,208 | 38,900 |
| cheetah | 31.7 | 48.5 | 245.3 | 4.0 / 42.0 | 107,128–123,208 | 38,900 |
| duck | 29.6 | 40.2 | 243.9 | 3.9 / 35.2 | 107,128–123,208 | 38,900 |

- **The largest free block never moved from 38,900 B** across the whole run: picker, food, kicks, daydreams and 24 swaps.
- **Swap soak (7.3).** All 24 `[heap] swap` lines read 123,060–123,356 B free, a spread of 296 B (the gate is 4 KB). Largest block 38,900 every time.
- **Picker.** The six face tiles (about 40 LVGL objects drawing from flash) cost ~16 KB of free heap while the panel is up, against ~11 KB for the old icon tiles. All of it comes back after closing: the probe after `B` reads ~123.2 KB again.
  - The panel's first paint is now the slowest frame, at ~242 ms (old icon panel ~173 ms). The faces are scaled, antialiased images drawn from flash. It happens once per opening.
- **Frame averages are 2–5 ms lower** than on the sprite firmware.

## Part C: group 9, integration check after the hatch-and-grow / candy merges (2026-12-04)

Build: `DEBUG_KEYS` on `glow-up` at 0d1bc8c, `bun upload` (2,681,248 B app). `E` reset the life records, then one 625 s capture (WiFi on at boot, NTP synced) ran 96 s per animal in the order flamingo, cheetah, duck, panda, giraffe, groundhog (then back to flamingo). Each block: `s` swap (egg shown), `W` hatch, `h`, 12 x `e` (all emotion overrides), `f d p k c z`, `a` `a`, `P` `B`, `N` `D`, `h`, `s`.

**Result.** One boot, no `[lv-assert]`, panic or reboot (`crash=no`). Every animal showed its egg, hatched on `W` (`[life] hatched <sp>`), logged all 12 emotion overrides, away on/off, picker open/close, forced night/day. `[ball]` ok for flamingo, cheetah, panda, giraffe; `duck: none` (no art, as before). Only the kick play kind was driven (`k`); the other PLAY kinds belong to `play-and-games`, which is not merged yet. A literal 30 min soak and the visual check were not done (nobody watching).

| Animal | frame avg (ms) | worst 3 s avg | max frame | pet-parts draw avg / max | free heap | largest block |
|---|---|---|---|---|---|---|
| flamingo | 58.5 | 90.7 | 265 | 4.9 / 27.4 | 97,300–114,580 | 38,900 |
| cheetah | 72.2 | 125.0 | 267 | 8.4 / 31.5 | 97,144–113,272 | 38,900 |
| duck | 61.8 | 85.0 | 265 | 6.2 / 37.0 | 97,132–113,212 | 38,900 |
| panda | 48.0 | 62.0 | 264 | 5.9 / 29.2 | 97,152–113,212 | 38,900 |
| giraffe | 60.3 | 100.4 | 267 | 7.3 / 38.6 | 97,128–113,200 | 38,900 |
| groundhog | 52.5 | 73.0 | 265 | 5.6 / 28.5 | 97,128–113,200 | 38,900 |

- **Heap flat.** Largest block 38,900 B throughout; all swap lines 112,960–113,288 B free (spread ~330 B); picker open ~97.2 KB and back to ~97.1 KB on close. `[heap] setup done` 115,432 free (release at 54355c2: 116,024).
- **Frame averages are 2x the Part B figures** (24–32 ms then, 48–72 ms now). The action bar, status pill and egg/stage/decor layers added since then account for it; the pet parts themselves are 5–8 ms. Cheetah is the heaviest (worst 3 s avg 125 ms). Worth a look if the pet feels laggy; not a heap or stability problem.
