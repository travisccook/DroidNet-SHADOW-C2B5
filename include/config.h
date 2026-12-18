#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>

// =======================================================================================
//                          SHADOW+MD+C2B5 Configuration File
// =======================================================================================
//
// This file contains all user-configurable settings for the droid controller.
// Modify these values to customize your droid's behavior.
//
// =======================================================================================

// ---------------------------------------------------------------------------------------
//                          Debug and Logging Settings
// ---------------------------------------------------------------------------------------

//#define SHADOW_DEBUG   // uncomment this for console DEBUG output
//#define SHADOW_VERBOSE // uncomment this for console VERBOSE output (bench only: printOutput() blocks the loop
                         // while it sends, several ms a pass when driving; see WIPDocs/TIMING_ROUND_2_DESIGN.md)

// Firmware version, reported to DroidNet (@SM HELLO) and in the WCB device announce. The
// firmware build sets it to the git commit (scripts/git_rev.py, "+" if the tree had
// uncommitted changes); "dev" is only for builds that don't run that script.
#ifndef SHADOW_FW_VERSION
#define SHADOW_FW_VERSION "dev"
#endif

// Announce SHADOW to its WCB every 25-30 s ("@WDP1 {...}", WCB 6.2.1 and later), so the WCB
// mesh and DroidNet can see which port SHADOW is on. Comment out for WCB firmware older than
// 6.2.1, which would broadcast the announce line to every board instead of recognising it.
#define SHADOW_WDP_ANNOUNCE

// Report the controllers' battery levels to DroidNet ("@SM BAT", through the WCB to the Pi)
// when one changes and every 30 s. Comment out to stop the reports; DroidNet can still ask
// with "@SM BAT".
#define SHADOW_BATTERY_REPORT

// Double taps: how soon (ms) after the first press of a combo the second press has to come.
// Only combos with a double tap mapped wait for it, so their single press fires this much
// later; every other combo fires at once, as always.
#define SHADOW_DOUBLE_TAP_MS 350

// Long presses: how long (ms) a combo has to be held for its long press. Only combos with a
// long press mapped wait for it: their single press fires on release instead of at once, and
// holding them doesn't repeat. Every other combo fires at once, as always.
#define SHADOW_LONG_PRESS_MS 600

// Holo aim: while L1 is held on the dome controller, that controller's stick aims the front
// holoprojector instead of turning the dome (WIPDocs/HOLO_AIM_DESIGN.md). This is how the WCB
// reaches the holo board, put in front of every aim line:
//   ";W2;S3"  the board is wired to serial port 3 of WCB 2
//   ";S4"     it is on serial port 4 of SHADOW's own WCB
//   ";W20,"    it is on the mesh itself as device 20 (the ESP32 build of DroidNet-FlthyHPs)
// "" turns holo aim off: L1 + the stick turns the dome, as it always did. The board needs a
// DroidNet-FlthyHPs build with the aim command (F107/F108); an older one ignores the lines.
#define SHADOW_HOLO_AIM_ROUTE ";W6,"

// ---------------------------------------------------------------------------------------
//                          PS3 Controller MAC Addresses
// ---------------------------------------------------------------------------------------

// The build's allowed controllers, in the order F (foot), D (dome), F2, D2 (backups), from
// include/controller_macs.h when it exists. Text that isn't an address (the template's
// "XX:XX:XX:XX:XX:XX", or "") means none. Addresses set with "@SM MAC" (kept in EEPROM) take
// precedence; see WIPDocs/CONTROLLER_ADDRESSES_DESIGN.md.
extern const char controllerMacs[4][18] PROGMEM;

// ---------------------------------------------------------------------------------------
//                          Drive System Configuration
// ---------------------------------------------------------------------------------------

extern byte drivespeed1;               // Normal drive speed (0-127)
extern byte drivespeed2;               // Over throttle drive speed (0-127)
extern byte turnspeed;                 // Turn speed in place
extern byte ramping;                   // Speed ramping factor
extern int invertTurnDirection;        // Turn direction multiplier (-1 or 1)

// ---------------------------------------------------------------------------------------
//                          Dome Configuration
// ---------------------------------------------------------------------------------------

extern byte domespeed;                 // Maximum dome rotation speed (0-127)
extern byte domeAutoSpeed;            // Speed for dome automation (50-100)
extern int time360DomeTurn;           // Time in ms for full 360° dome turn (2000-8000)

// ---------------------------------------------------------------------------------------
//                          Controller Deadzone Settings
// ---------------------------------------------------------------------------------------

extern byte joystickFootDeadZoneRange; // Foot controller deadzone
extern byte joystickDomeDeadZoneRange; // Dome controller deadzone
extern byte driveDeadBandRange;        // Sabertooth motor deadband

// ---------------------------------------------------------------------------------------
//                          Communication Settings
// ---------------------------------------------------------------------------------------

extern int motorControllerBaudRate;    // Sabertooth/SyRen baud rate
extern int marcDuinoBaudRate;          // WCB (Serial1) baud rate
extern unsigned int SerialLatency;     // Serial communication delay (ms)

// ---------------------------------------------------------------------------------------
//                          Hardware Addresses
// ---------------------------------------------------------------------------------------

#define SYREN_ADDR 129                 // Serial Address for Dome SyRen
#define SABERTOOTH_ADDR 128            // Serial Address for Foot Sabertooth
#define ENABLE_UHS_DEBUGGING 1         // USB Host Shield debugging


// ---------------------------------------------------------------------------------------
//                          Button Mapping
// ---------------------------------------------------------------------------------------
//
// The built-in button mappings are in src/default_mappings.cpp. DroidNet can change them at
// runtime; see WIPDocs/COMMAND_MAPPING_DESIGN.md.
//
// ---------------------------------------------------------------------------------------

#endif // CONFIG_H 