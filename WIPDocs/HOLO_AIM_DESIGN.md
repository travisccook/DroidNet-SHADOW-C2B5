# Holo aim: the dome stick aims the front holoprojector

Date: 2026-12-18 · Status: **in use on C2-B5 since 2026-12-18** (SHADOW `ab204f8`, the holo board on
the mesh as device 6). Aiming was confirmed by its operator; the bench list has not been gone through
item by item. `SHADOW_HOLO_AIM_ROUTE` is `";W6,"`; `""` turns it off.

While L1 is held on the dome controller, that controller's stick aims the front holoprojector instead
of turning the dome. Dome L1 was already the front holo's modifier (L1 + a direction is a holo preset,
L1 + L3 centers it), so the stick is the same idea without steps.

The holo board's side, the wire format in full and the bench list are in DroidNet-FlthyHPs:
[`docs/superpowers/specs/2026-12-12-holo-joystick-follow-design.md`](https://github.com/travisccook/DroidNet-FlthyHPs/blob/main/docs/superpowers/specs/2026-12-12-holo-joystick-follow-design.md).
This note covers SHADOW. To switch it on: [`HOLO_AIM_ENABLE_GUIDE.md`](HOLO_AIM_ENABLE_GUIDE.md).

## What the operator sees

| Dome controller                     | Result                                                        |
| ----------------------------------- | ------------------------------------------------------------- |
| L1 held, stick still                | The dome stops. The holo stays where it is.                   |
| L1 held, stick moved                | The front holo follows the stick. The dome stays still.       |
| L1 + a direction, L3 or PS          | That combo's command, as before. It ends an aim.              |
| L1 let go, stick centered           | The stick turns the dome again. The holo twitches again.      |
| L1 let go, stick still pushed over  | Nothing turns until the stick has been back to the middle.    |

One thing changed for a droid with aim on: L1 + the stick used to turn the dome like the stick alone.

## Approaches considered

1. **SHADOW sends the stick's position; the holo board maps it to its servos (chosen).** SHADOW adds a
   few bytes of state and one line format. The calibrated servo positions stay on the board that owns
   them, and the board's own deadman covers a lost controller or a lost line.
2. **SHADOW sends servo pulses.** One less step on the board, but SHADOW would need a copy of the
   board's calibration table, and the two would drift apart the first time a holo is re-seated.
3. **Stored commands only, as for every button.** A WCB stored command takes no values, so the stick
   would be cut into a 3 by 3 grid of the existing presets. No new firmware on the holo board, but it
   isn't following the stick, and firing a preset every time the stick crosses a boundary is worse
   than the d-pad that already does this.

## What SHADOW sends

```
<route>F107XXXYYYS\r    aim: X and Y, 000-255 (128 is the middle), and a counter 0-9
<route>F108\r           aim done
```

`<route>` is `SHADOW_HOLO_AIM_ROUTE` (`include/config.h`): how the WCB reaches the holo board.
`";W2;S3"` is serial port 3 of WCB 2; `";W20,"` is an ESP32 build of the board on the mesh as device 20.
`""`, the value in the repository, turns aim off. The build refuses a route that would make a bare line
(the WCB would broadcast 20 lines a second to every board) or that holds `^` or `;T`.

These are the only lines besides raw commands that SHADOW sends to a board directly, not as a WCB
stored command: a stored command can't carry the stick's position.

## Rules (`sm::HoloAim`, `lib/ShadowMap/src/sm_holo_aim.*`)

- **Aim starts when the stick moves**, not when L1 goes down: the stick has to leave its dead zone
  (10 counts, either axis) with no direction, L3 or PS held. So L1 + a direction with the stick
  untouched leaves the holo on its preset.
- **The stick as sent:** 128 inside the dead zone, the rest of the travel stretched to 0-255, so the
  holo rests on its Center position and doesn't jump as the stick leaves the middle.
- **Pacing:** a line when the stick has moved 2 counts, at most every 50 ms (20 a second: 18 bytes each
  with a 6-character route, under 40% of the 9600 baud link), and one every 250 ms regardless. The
  holo board ends aim by itself 500 ms after the last line.
- **Aim ends** when L1 is let go, a direction, L3 or PS goes down, or the dome controller is gone
  (disconnected, or waiting for a reconnect). `F108` goes once and is kept until it goes.
- **The lockout:** from L1 let go until the stick's X is back inside the dome's dead zone
  (`joystickDomeDeadZoneRange`), `update()` keeps saying the stick isn't the dome's.
- **A button command always has room.** An aim line goes into `sm::TxQueue` only if the room kept for a
  button command (`kCommandHeadroom`) stays free and no press is waiting. One that can't go is
  dropped; the next carries a newer position.
- **Not in a busy pass.** `loop()` calls `send()` last, and not in a pass that fired a press or
  handled an `@SM` request.

## In `src/main.cpp`

- `holoAimStick()`, once a pass before `domeDrive()`: reads L1, the buttons and the stick into
  `sm::HoloAim::Stick` and keeps `update()`'s answer in `holoHoldsDomeStick`.
- `domeDrive()` uses speed 0 in place of `ps3DomeDrive()` while that is true. `rotateDome(0)` stops
  the SyRen if it was turning, within its usual 50 ms spacing. Dome automation isn't cancelled by an
  aim, and the foot controller's L2 + stick is untouched.
- `holoAim.send()` at the end of the pass.
- A pass that returns early on a controller fault runs none of this. If aim lines stop, the holo
  board's deadman ends the aim.

## Timing

Measured on the emulated ATmega2560 (`test_avr_timing_aim`, 12-character route):

| us   | What                                                   |
| ---- | ------------------------------------------------------ |
| 9.5  | `update()`, every pass (worst of 400)                  |
| 69.5 | `send()` in a pass that queues a line (worst of 400)   |
| 79.0 | both at their worst; the test fails at 100             |

A line is queued only in a pass that fired no press and handled no request. The worst such pass of
the mapping is the junk pass, 708.5 us (`COMMAND_MAPPING_DESIGN.md`, Timing and memory), so about
788 us with a line. The worst pass of all, 921.5 us, gets `update()` only: about 931 us. Those two
sums are arithmetic on separate measurements; no suite measures a whole pass with aim in it.

## Tests

- `test/test_holo_aim` (18 tests, host and emulated Mega): when aim starts, pacing and the counter, the
  keep-alive, `F108` once, the lockout (and that it ignores Y), presets ending an aim, a lost
  controller, busy passes, a full queue never taking a button command's room, the dead zone stretch,
  aim off with no route, and the route rules.
- `test/test_avr_timing_aim` (emulated Mega): the figures above.
- The firmware builds with aim off (59,014 B) and on (59,024 B); it was 57,946 B before.

## Not done yet

- Nothing here has run on the droid. Bench list: the FlthyHPs spec above.
- The route for C2-B5's holo board isn't set: it needs the WCB and port the board is wired to.
- Rear and top holos (the board takes `R107` and `T107`; SHADOW only sends `F`).
- A way to set the route, or switch aim off, from DroidNet without reflashing.
- Done on the holo board's side (2026-12-18): its positions and aim directions are set from DroidNet's
  Flthy tab without a reflash (DroidNet-FlthyHPs, saved calibration).
