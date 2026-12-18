# Setting up holo aim

Holo aim needs the holoprojector board's WCB route in SHADOW's firmware. The repository has C2-B5's
(`";W6,"`, the holo board on the mesh as device 6), where it has worked since 2026-12-18. On another
droid, set your own route, and treat the first session as a bench test: wheels off the ground, the
holo free to move, and a hand near the power switch.

What it does, and why, is in [`HOLO_AIM_DESIGN.md`](HOLO_AIM_DESIGN.md).

## What you need

- The holoprojector board running [DroidNet-FlthyHPs](https://github.com/travisccook/DroidNet-FlthyHPs)
  from `main` at `23799e5` or later. An older build ignores aim lines, and stock FlthyHPs misreads them.
- The board's route from SHADOW's WCB (WCB 1, where SHADOW is on port S2):

  | The holo board is                                  | Route      |
  | -------------------------------------------------- | ---------- |
  | the ESP32 build, on the mesh as device 6 (C2-B5)   | `";W6,"`   |
  | the ESP32 build, on the mesh as device `<id>`      | `";W<id>,"` |
  | wired to serial port 3 of WCB 2                    | `";W2;S3"` |
  | wired to serial port 4 of WCB 1                    | `";S4"`    |

  For the ESP32 build, `<id>` is `MESH_DEVICE_ID` in that repo's `include/mesh_config.h`. The comma
  after it is part of the route.

## Steps

1. **Flash the holo board first.** ESP32 build: `pio run -e FlthyHPs-qtpys3 -t upload` in
   DroidNet-FlthyHPs (its README, "Building, flashing and the mesh"). Check it joined:
   `?WDP,LIST` on any WCB lists `FlthyHPs`.
2. **Calibrate the front holo** on the Booster's Flthy tab, at least Center and the four sides. Aim
   moves between the nine saved positions, so it can only point as well as they do.
3. **Check the route by hand before SHADOW uses it.** From the Booster's WCB tab send the route and a
   preset, for example `;W6,F1011` (front holo to Center) then `;W6,F1013` (Left). The holo must
   move. If it doesn't, the route is wrong or the board isn't on the mesh; fix that first.
4. **Set the route in SHADOW.** In `include/config.h`:

   ```c
   #define SHADOW_HOLO_AIM_ROUTE ";W6,"
   ```

   The build refuses a route that is bare, longer than 12 characters, or holds a space, `^` or `;T`.
5. **Build and flash SHADOW:** `pio run -t upload` (for a release `.hex`, `scripts/build_release.sh`).
6. **Try it.** Hold L1 on the dome controller and move its stick: the front holo follows and the dome
   stays still. Let go of L1 and center the stick: the stick turns the dome again.

## First-session checks

1. Sweep to each corner slowly. Nothing should hit the cowl. The corners are the holo's own calibrated
   corner positions, so a bad corner is a calibration fault: fix it on the Booster's Flthy tab
   (ESP32 and Mega builds; the Booster's `docs/FLTHY_CALIBRATION_GUIDE.md`) or in the `HPpos` table.
2. An axis runs backwards: tick "swap left and right" or "swap up and down" on the Flthy tab, or set
   `AIM_INVERT_X` / `AIM_INVERT_Y` in DroidNet-FlthyHPs's `src/main.cpp`.
3. Let go of L1 with the stick pushed over: the dome must not move until the stick has been centered.
4. L1 + a d-pad direction with the stick untouched: the holo goes to that preset and stays.
5. Switch the dome controller off mid-aim: the holo's twitch is back within about half a second.
6. Drive while aiming: feet and dome feel unchanged, button commands still fire.

The full bench list is in the FlthyHPs spec,
`docs/superpowers/specs/2026-12-12-holo-joystick-follow-design.md`.

## Turning it off again

Set `SHADOW_HOLO_AIM_ROUTE` back to `""` and flash SHADOW. L1 + the stick turns the dome as before.
The holo board needs no change.

## If it doesn't work

| What you see                                   | Likely cause                                                  |
| ---------------------------------------------- | ------------------------------------------------------------- |
| Dome stops with L1 held, holo doesn't move     | Wrong route, or the board lacks the aim command (step 3)      |
| Holo jumps instead of following                | Lines are being lost: check the mesh link (`?WDP,LIST`, RSSI) |
| Holo lags the stick                            | Route too long: put the board on the mesh or on WCB 1         |
| L1 + stick still turns the dome                | SHADOW was built with the route `""`                          |
| Holo freezes after aiming and never twitches   | A fault: the board's 500 ms deadman should prevent it         |
