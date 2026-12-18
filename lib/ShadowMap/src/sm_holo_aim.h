// Holo aim: while the holo modifier (L1) is held on the dome controller, that controller's stick
// aims the front holoprojector instead of turning the dome. This is the sending side, with no
// Arduino in it: which passes the stick belongs to the holo, and what goes to the WCB when.
// The holo board's side is in DroidNet-FlthyHPs (src/aim/holo_aim.h). WIPDocs/HOLO_AIM_DESIGN.md.
//
//   <route>F107XXXYYYS   aim: the stick's X and Y, 000-255 (128 is the middle), and a counter 0-9
//   <route>F108          aim done
//
// <route> is how the WCB reaches the holo board (";W2;S3" is WCB 2's serial port 3). A line is never
// bare: the WCB would broadcast it to every board.
#pragma once

#include <stdint.h>

#include "sm_tx.h"

namespace sm {

// True for a route HoloAim may send: empty (aim off), or 2 to `kHoloAimRouteMax` printable
// characters that start with ';' and hold no space, no '^' and no ";T" (what SHADOW never sends).
constexpr uint8_t kHoloAimRouteMax = 12;
// (One return statement each: the firmware is built as C++11.)
constexpr bool holoAimRouteTail(const char *route, uint8_t n) {
    return route[n] == '\0'   ? true
           : n >= kHoloAimRouteMax || route[n] <= ' ' || route[n] > '~' || route[n] == '^' ? false
           : route[n] == ';' && (route[n + 1] == 'T' || route[n + 1] == 't')               ? false
                                                                                           : holoAimRouteTail(route, static_cast<uint8_t>(n + 1));
}
constexpr bool holoAimRouteOk(const char *route) {
    return route[0] == '\0' || (route[0] == ';' && route[1] != '\0' && holoAimRouteTail(route, 0));
}

class HoloAim {
  public:
    // At most one aim line every kMinIntervalMs (20 a second: 18 bytes each is under 40% of the
    // 9600 baud link), and only when the stick has moved kMoveBand counts on either axis. One goes
    // every kKeepAliveMs whatever the stick does: the holo board ends aim by itself 500 ms after
    // the last one.
    static constexpr uint16_t kMinIntervalMs = 50;
    static constexpr uint16_t kKeepAliveMs = 250;
    static constexpr uint8_t kMoveBand = 2;
    // The stick's own dead zone for aim, either axis: inside it the axis reads 128 (the holo's
    // Center), and the rest of the travel is stretched to cover 0-255.
    static constexpr uint8_t kStickDeadZone = 10;
    static constexpr uint8_t kAimLen = 11;   // F107XXXYYYS
    static constexpr uint8_t kDoneLen = 4;   // F108

    // What the dome controller is doing this pass.
    struct Stick {
        bool connected;  // connected and its reports are trusted
        bool modifier;   // L1 held
        bool button;     // a direction, L3 or PS held: a mapped combo (a holo preset) has the holo
        uint8_t x;       // LeftHatX, 0 is left
        uint8_t y;       // LeftHatY, 0 is up
    };

    // `route` must outlive this and pass holoAimRouteOk(); "" turns aim off (update() is then
    // always false and nothing is ever sent).
    HoloAim(TxQueue &tx, const char *route);

    // Once a pass, after the controllers are read (not in a fault pass). Returns true while the
    // dome stick must NOT turn the dome: L1 is held, or it was let go with the stick still pushed
    // over (until the stick is back inside `domeDeadZone`, so letting go can't spin the dome).
    //
    // Aim starts when the stick leaves its dead zone with L1 held and nothing else pressed, so
    // L1 + a direction still puts the holo on a preset and leaves it there. It ends when L1 is
    // let go, a mapped button goes down, or the controller is gone.
    bool update(uint32_t nowMs, const Stick &stick, uint8_t domeDeadZone);

    // Once a pass, after the mapping's work: queues at most one line, if one is due and the queue
    // has room beside a button command's. `maySend` false (the pass fired a press or handled an
    // @SM request) puts it off a pass. An aim line that can't go is not kept: the next one carries
    // the stick's newest position. "Aim done" is kept until it goes.
    void send(uint32_t nowMs, bool maySend);

    bool enabled() const { return routeLen_ != 0; }
    bool aiming() const { return state_ == State::Aiming; }
    bool doneOwed() const { return doneOwed_; }

    // One axis as it is sent: 128 inside the dead zone, the rest stretched to 0-255.
    static uint8_t scaleAxis(uint8_t raw);

  private:
    enum class State : uint8_t {
        Idle,     // L1 up
        Armed,    // L1 held, the stick hasn't moved yet (or a preset has the holo)
        Aiming,   // the holo follows the stick
        Lockout,  // L1 let go with the stick pushed over: the dome waits for the stick to center
    };

    bool push(const char *body, uint8_t len);

    TxQueue &tx_;
    const char *route_;
    uint8_t routeLen_;
    State state_ = State::Idle;
    bool doneOwed_ = false;  // "aim done" still has to go
    bool sent_ = false;      // this aim has sent a line
    uint8_t x_ = 128;        // the stick as it will be sent
    uint8_t y_ = 128;
    uint8_t sentX_ = 128;
    uint8_t sentY_ = 128;
    uint8_t seq_ = 0;
    uint32_t lastSend_ = 0;
};

}  // namespace sm
