#include "sm_holo_aim.h"

#include <string.h>

namespace sm {

namespace {

uint8_t gap(uint8_t a, uint8_t b) { return a > b ? static_cast<uint8_t>(a - b) : static_cast<uint8_t>(b - a); }

// Three decimal digits, without a division (the AVR has none in hardware).
void put3(char *out, uint8_t v) {
    char h = '0';
    while (v >= 100) {
        v = static_cast<uint8_t>(v - 100);
        ++h;
    }
    char t = '0';
    while (v >= 10) {
        v = static_cast<uint8_t>(v - 10);
        ++t;
    }
    out[0] = h;
    out[1] = t;
    out[2] = static_cast<char>('0' + v);
}

// The travel outside the dead zone, 1..kSpan steps, stretched to 1..`full` (128 below the middle,
// 127 above it) with one multiplication: the factor is full / kSpan in 1/256ths, rounded up so
// that the last step lands on `full` exactly (the static_asserts check both ends).
constexpr uint8_t kSpanLow = 128 - HoloAim::kStickDeadZone + 1;
constexpr uint8_t kSpanHigh = 127 - HoloAim::kStickDeadZone + 1;
constexpr uint16_t kStretchLow = (128u * 256u + kSpanLow - 1) / kSpanLow;
constexpr uint16_t kStretchHigh = (127u * 256u + kSpanHigh - 1) / kSpanHigh;
static_assert((kSpanLow * kStretchLow) >> 8 == 128 && kStretchLow >= 256, "the stick's low end is 0");
static_assert((kSpanHigh * kStretchHigh) >> 8 == 127 && kStretchHigh >= 256, "the stick's high end is 255");

}  // namespace

HoloAim::HoloAim(TxQueue &tx, const char *route)
    : tx_(tx), route_(route), routeLen_(route != nullptr ? static_cast<uint8_t>(strlen(route)) : 0) {}

uint8_t HoloAim::scaleAxis(uint8_t raw) {
    if (raw < 128) {
        const uint8_t d = static_cast<uint8_t>(128 - raw);
        if (d < kStickDeadZone)
            return 128;
        return static_cast<uint8_t>(128 - ((static_cast<uint16_t>(d - kStickDeadZone + 1) * kStretchLow) >> 8));
    }
    const uint8_t d = static_cast<uint8_t>(raw - 128);
    if (d < kStickDeadZone)
        return 128;
    return static_cast<uint8_t>(128 + ((static_cast<uint16_t>(d - kStickDeadZone + 1) * kStretchHigh) >> 8));
}

bool HoloAim::update(uint32_t nowMs, const Stick &stick, uint8_t domeDeadZone) {
    (void)nowMs;
    if (!enabled())
        return false;
    if (!stick.connected) {
        doneOwed_ = doneOwed_ || state_ == State::Aiming;
        state_ = State::Idle;
        return false;
    }
    if (stick.modifier) {
        if (stick.button) {
            doneOwed_ = doneOwed_ || state_ == State::Aiming;
            state_ = State::Armed;
            return true;
        }
        const uint8_t x = scaleAxis(stick.x);
        const uint8_t y = scaleAxis(stick.y);
        if (state_ != State::Aiming) {
            if (x == 128 && y == 128) {
                state_ = State::Armed;
                return true;
            }
            state_ = State::Aiming;
            doneOwed_ = false;  // the holo board takes a new aim line as a new aim
            sent_ = false;
        }
        x_ = x;
        y_ = y;
        return true;
    }
    doneOwed_ = doneOwed_ || state_ == State::Aiming;
    if (state_ == State::Aiming || state_ == State::Armed)
        state_ = State::Lockout;
    if (state_ == State::Lockout) {
        if (gap(stick.x, 128) >= domeDeadZone)
            return true;
        state_ = State::Idle;
    }
    return false;
}

bool HoloAim::push(const char *body, uint8_t len) {
    if (tx_.heldForCommand() || tx_.freeSpace() < routeLen_ + len + 1 + kCommandHeadroom)
        return false;
    return tx_.pushLine2(route_, routeLen_, body, len);
}

void HoloAim::send(uint32_t nowMs, bool maySend) {
    if (!maySend || !enabled())
        return;
    if (doneOwed_) {
        if (push("F108", kDoneLen))
            doneOwed_ = false;
        return;
    }
    if (state_ != State::Aiming)
        return;
    if (sent_) {
        const uint32_t since = nowMs - lastSend_;
        const bool moved = gap(x_, sentX_) >= kMoveBand || gap(y_, sentY_) >= kMoveBand;
        if (since < kKeepAliveMs && !(moved && since >= kMinIntervalMs))
            return;
    }
    char body[kAimLen] = {'F', '1', '0', '7'};
    put3(body + 4, x_);
    put3(body + 7, y_);
    body[10] = static_cast<char>('0' + seq_);
    if (!push(body, kAimLen))
        return;
    seq_ = static_cast<uint8_t>((seq_ + 1) % 10);
    sentX_ = x_;
    sentY_ = y_;
    lastSend_ = nowMs;
    sent_ = true;
}

}  // namespace sm
