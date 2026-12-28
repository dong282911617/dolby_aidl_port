# Test report (TEST_REPORT)

Version: v3.9.8-v4final (versionCode 30822)
Device: moto g100 (portov) / LineageOS 23 / Android 17 (SDK 37)
Report date: 2026-12-24

---

## 2026-12-24 correction: direction of the volume leveler

> **This section is an appended correction; the section 3 text below is kept unchanged.**

The 2026-12-22 record (`V306_SWITCH_AND_PROFILE_RECEIPT.md`) said:

```
volume leveler on = about −8.6 dB lower
```

**That direction was wrong and is void.**

2026-12-24 three-segment measurement + the user's listening both confirm:

```
on = higher, about +9.4 dB, fully reversible
after switching off the sound is clearly quieter
```

Suspected cause: the "on / off" segments were labelled the wrong way round at the time. [speculation, not re-verified]

Data in section 3 test 3 of this file. Evidence: `v324/V331_SUMMARY.md`, `AUDIO_TEST_20261224_093530/`
Also see the same correction at the top of `V306_SWITCH_AND_PROFILE_RECEIPT.md`.

---

## 1. What "verified" means here

**A/B compares "whether the final sound is equivalent", not "whether the implementation is the same".**

- reference device (stock): Android 14 / HIDL / Dolby 1.0.5
- G100 (this module): Android 17 / AIDL / this project's shim
- `libdlbvolaidl.so` comes with the G100's ROM, not changed by this module

The two differ in effect HAL architecture, library names and transport layer; there is no implementation baseline to align item by item.
So the conclusion only answers "how the final sound behaves under the given settings".

**Strength of criteria**: recording "on−off" difference (objective) > blind listening (subjective) > chain status (only proves it runs).
Even if all three agree, it may only be stated as "**no difference found**", never as "equivalent".

---

## 2. Verified items (with evidence)

| Item | Result | Evidence |
|---|---|---|
| gain matches the original and is not passthrough | DSP really computing, `dsp=1 broken=0`, `diffSamples` non-zero (historically 99.47% of samples rewritten) | `v324/FINAL_20261224/UIB/SNAP.txt` |
| EQ saving | custom profile 20 bands `eq_gains=192`, no snap-back after leaving and re-entering, `geq_presets custom selected=3` kept | `AUDIO_TEST_20261224_093530/`, `v324/V331_SUMMARY.md` |
| profile switching | Music → Movie → Music, switch state not lost, dsp=1 throughout | `AUDIO_TEST_20261224_093530/` |
| surround virtualizer | on 31× / off 12×, takes effect in real time, difference about −8.3 dB | same, section 3 test 2 |
| volume leveler | on 22× / off 8× / on again 22×, +9.4 dB, reversible | same, section 3 test 3 |
| scenario / cold boot | opening the UI after boot starts daxservice (4052) and initialises the DSP | `v324/FINAL_20261224/UIB/SNAP.txt` |
| uninstall restore | both cand2 uninstalls completed the wrap-up restore | `V321_UNINSTALL_SUCCESS.md`, `V322_UNINSTALL_2ND.md`, `C84_iso_restore.log` |
| final build acceptance | version 30822, 111 files, HAL 1954, dsp=1, Lunaris enabled=3, UI DB 10 rows no duplicates | `v324/FINAL_20261224/UIB/SNAP.txt`, `v324/V331_SUMMARY.md`, `v324/C330_PACK.txt` |

---

## 3. Raw functional test data

**Test 1 · profile switching**: Music → Movie → Music, normal, switch state not lost, dsp=1 throughout.

**Test 2 · surround virtualizer** (Music profile, volume leveler stays on):

| State | rmsOut | pkOut | relative gain |
|---|---|---|---|
| on | 213~301 | 1574~1762 | about 31× |
| off | 103~171 | 730~960 | about 12× |

**Test 3 · volume leveler** (Music profile, three segments):

| Segment | volumeLeveler | rmsOut | pkOut | gain |
|---|---|---|---|---|
| both on | 1 | 180~295 | 1187~1564 | about 22× |
| leveler off | 0 | 71~103 | 429~586 | about 8× |
| on again | 1 | 173~292 | 1113~1578 | about 22× |

User listening confirms: "switching it off makes it quieter" — matches the data.

**Test 4 · EQ saving**: custom profile EQ all at max → provider `eq_gains` all 20 bands 192;
after leaving and re-entering `geq_presets custom selected=3` unchanged, `eq_gains` still 192.

**Level sampling** (3 times, the 1st and 3rd almost identical):

```
pkIn  median  51
pkOut median  about 2050 (1626~2254)
rmsIn median  11.5 (10~12)
rmsOut median 320 (279~355)
gain          about 27.8×
dsp/broken    1 / 0
```

> Note: internal gain numbers like 27.8× only mean something for the G100; the reference device has a different baseline, **no cross-device comparison**.

---

## 4. Uninstall restore (cand2, twice)

| Time | Result | Evidence |
|---|---|---|
| first | wrap-up completed, Lunaris restored, one more reboot needed to take effect | `V321_UNINSTALL_SUCCESS.md`, `C83_iso_restore_full.log` |
| second | re-verification passed, restore stable | `V322_UNINSTALL_2ND.md`, `C84_iso_restore.log` |

---

## 5. A/B recording comparison

**Status: pending.**

The on/off recording comparison between the reference device and the G100 **has not been run**; this report draws no equivalence or difference conclusion.
Test tone and procedure are ready: `ab_pink_30s.wav`, `AB_TOMORROW_CHECKLIST.md`.

---

## 6. V2 / V3 variants

**Build-verified only** [not run on a device with the matching HAL version]:

- NEEDED = 6 (expected 6)
- no `NSt3__1`
- exported symbols identical before and after strip
- debug sections 0 after strip

Evidence: `v327/C327_GEN.txt`, `v327/C328_GATE.txt`, `v324/C330_PACK.txt`

---

## 7. Not verified / not done

| Item | Status |
|---|---|
| devices other than the G100 | [unverified] all |
| V2/V3 variants on a real device | [unverified] build only |
| A/B recording comparison | pending |
| whether the reference device is a G75 | to confirm (if different, note the model; do not apply the G75 conclusion) |
| clipping transients / headphone Bluetooth / 44.1 kHz / multi-app concurrency | deferred this round, to be discussed at the next audio test |

---

# 2026-12-25 addendum: A/B comparison, stress test, wrap-up verification (the text above is kept unchanged)

## A. A/B recording comparison (done, closed)

- reference: moto G75 (Android 14, stock Dolby 1.0.5); device under test: moto G100 (v4final 30822);
  recorder: vivo Y300T, 30 cm, AGC/noise reduction off; test tone `ab_pink_30s.wav` (−20 dBFS pink, md5 ef5d1224…).
- settings: both in **Music profile + graphic equalizer "voice enhancement" preset + surround virtualizer on + volume leveler on**, media volume at max (G100 = 30/30).
  "voice enhancement" is **not a flat setting**; the common rise at 1250–1600 Hz is mostly a feature of that preset, not the engine itself.
- two rounds (the second reversed) + one re-recording (in round 2 the G75's MX player volume was touched by mistake, re-recorded).

**Conclusion (criterion: whether the final sound is equivalent)**:

| Item | Round 1 | Round 2 |
|---|---|---|
| G100 − G75 overall gain difference | +0.6 dB | +0.5 dB |
| per-device drift between rounds | — | G75 0.7 dB / G100 0.6 dB (both same direction and magnitude, cancels in the difference) |

- overall gain: difference 0.5–0.6 dB, **≈ measurement repeatability → no measurable difference found** (do not write "equivalent").
- spectral shape (160 Hz–8 kHz, 18 one-third-octave bands): cross-device correlation 0.71; cross-device difference 1.8 dB ≈ same-device repeatability 1.4–2.1 dB.
- **≤100 Hz not measurable with this method** (phone mic + 30 cm cannot capture it; OFF absolute level −42~−57 dB).
- peak differences: consistent across rounds (G75 with Dolby on peak drops 1.1–1.5 dB, crest −2 dB; G100 rises 3.9–4.8 dB, crest +3.4 dB).

## B. T2 level sweep A/B (done, accepted)

- test tone `v349_sweep.wav`: −36/−30/−24/−18/−12/−9/−6/−3 dBFS, 3 s each (md5 71adce0a…).
- placement: both upright, speaker facing up toward the Y300T microphone, 30 cm apart (charging ports facing each other). Two rounds × 4 segments = 8 segments.

**Ruling (the reviewer, 2026-12-25)**: accepted.

- curve shapes similar: both "level first, then linear rise" (volume leveler). The G100 plateau is about 2.5 dB lower than the G75, the knee later.
- **the −3 dBFS jump is a problem with the OFF reference**: with Dolby off the G100 recorded −24 dB at that step (10 dB below the −6 step,
  consistent across rounds), as if speaker protection clamped the off state. **"G100 clamps 7 dB more" is void**; the on/off difference at high levels is untrustworthy on both sides.
- **volume leveler target level matches**: looking at absolute level with Dolby on, both first raise to the same plateau
  (equivalent to about −21.5 dBFS, estimate error about ±1.5 dB).
- distortion (THD 2–5 harmonics relative to fundamental): with Dolby on G100 about −32 dB, G75 about −20 dB (the G75 does not change with level, cause unknown, numbers only).
- gap: engine heartbeat was not captured during T2 (`v335_watch.sh sweep` not run), recorded honestly.

## C. V335 stress test (15 items, all passed)

Stability: HAL pid 1946, daxservice pid 4115 unchanged throughout; crashes 0→0; tombstones 8→8; dsp=1 broken=0;
the user's listening for all 15 items "normal, no crackle, no stutter".

| Test | pkOut max | rmsIn | rmsOut | gain |
|---|---|---|---|---|
| C1–C6 (pulse / tone / sweep / low freq / EQ maxed) | 32764 | 1070–16401 | 3004–21424 | 1.3–3.4× |
| S0/S2/S3 | 32764 | 2749–5818 | 10362–20077 | 3.3–3.8× |
| M1–M5 | 20981–32764 | 60–3271 | 2515–11187 | 3.1–41.9× |

- **engine output ceiling 32764**: 104 of 110 heartbeats exactly 32764 (never 32767) → the engine has an internal output ceiling
  (limiting or saturation, cannot tell from the number). With high-level input the output sits at the engine ceiling.
- clipping criterion: the old `v335_analyze.py` used >=32767 to detect clipping, blind to the 32764 ceiling (recorded here).

## D. T1 sample-rate follow-up (S1, done)

| | gain | relative to S0 |
|---|---|---|
| S0 48 kHz pink | 3.3× | baseline |
| **S1b 44.1 kHz pink** | **3.2×** | **−0.26 dB** |
| S2 44.1 kHz tone | 3.5× | +0.5 dB |
| S3 96 kHz pink | 3.8× | +1.2 dB |

All within ±1.5 dB → passed. (The first S1 never reached DAP: the log was full of "no input data for over 1 second state=2 blk=0"; voided and re-measured.)

## E. T3 soak (60 entries / 1 h 9 min, passed)

HAL RSS 23,768 → 23,032 kB (−3.1%), daxservice 110,116 → 109,356 kB (−0.7%);
tombstones 8→8; crashes 0; pid 1946/4115 unchanged; blk 2812642 → 3570270 kept growing; dsp=1 broken=0 throughout.

## F. T4 cold boot ×3 + disable/enable drill (passed)

- BOOT1/2/3: Lunaris enabled=3; daxservice/dolbyui running; crashes 0; heartbeat dsp=1 broken=0;
  UI DB 10 rows → 3 device rows (one extra USB_HEADSET row, normal): device_settings=3 (1 loudspeaker, 2 template_connected_device, 3 USB headset),
  device_profile_settings=15, geq_presets=75; stable across three boots, not growing.
- drill: tap "action" button → Lunaris enabled=1; disable + reboot → enabled=1, our effect not loaded (0 DAP heartbeats);
  enable + reboot → enabled=3, dsp=1 broken=0. While disabled there are two Dolby icons on the home screen (Lunaris + Moto UI, the latter a /data/app user app).
- after the drill one UI "loading" happened (see KNOWN_ISSUES item 10), cold reboot recovered.

## G. Games (Honor of Kings) — correction 2026-12-25

**v344 measurement**: Honor of Kings uses a normal AudioTrack (flags 0x000, not FAST), usage=GAME, latency 64.5 ms,
on the same output thread AudioOut_D as the DAP chain, processed through the **session 0 global DAP chain** (heartbeat dsp=1 broken=0, has gain).
At that time the media volume was only 1/30 (−56 dB gain before the effect), so rmsIn was low and the listening weak; it was not that the game bypasses Dolby.
**The earlier "fast track bypass" statement is void.**

Standard wording: games (e.g. Honor of Kings, usage=GAME) use normal AudioTrack, on the same output thread as music, processed through the session 0 global
DAP chain. If a game switches to the AAudio/OpenSL **low-latency FAST path**, it does not go through the effect chain (Android design limit,
same for stock 1.0.5); Honor of Kings on this device does not do that.

Comparison (MX Player): uses its own session chain (5 effects: EQ / BassBoost / Virtualizer attached by MX itself,
two Volume Listeners attached automatically by policy); DAP is still in the session 0 global chain (the DAP chain follows the output thread where music is).

## H. Not done / not verified

- USB-C headphone path: not tested (after the UI issue is characterised);
- Bluetooth headset: not tested (no device);
- other devices / platforms, V2/V3 on a real device: unverified.
