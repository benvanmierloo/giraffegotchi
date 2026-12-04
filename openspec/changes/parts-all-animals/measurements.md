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

**Heap drift.** The largest free block fell from 17,396 B at setup to 5.6–6.6 KB after the first picker round-trip, and stayed there. This is fragmentation from the sprite path's per-use mallocs: the picker icon decode, the food buffer re-allocated per species, and the PNG decode. Free heap itself stayed flat at ~68.9 KB between events. Removing the sprite path (Part B, below) is expected to fix this.

**Not checked here (needs eyes or fingers):** how each animal looks, the touch gaze and the picker faces. These are listed in the overnight log's "Morning checks".

## Part B: group 7, sprite path removed (filled in below)
