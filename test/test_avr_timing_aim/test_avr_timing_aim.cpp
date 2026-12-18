// What holo aim adds to a loop() pass on the emulated ATmega2560: HoloAim::update() every pass and
// HoloAim::send() in a pass that fired no press and handled no @SM request (main.cpp), with the
// longest route. AVR only (simavr); see test/support/sm_avr_timing.h for the method. These are
// building blocks, on top of the mapping's own pass (the other test_avr_timing_* suites): the test
// fails if the two together reach kAimShareUs.
#include <unity.h>

#include <ShadowMap.h>
#include <sm_fakes.h>
#include <sm_test_main.h>
#include <sm_avr_timing.h>

#if defined(__AVR__)

using namespace sm;
using namespace smt;

namespace {

constexpr uint16_t kAimShareUs = 100;
const char kRoute12[] = ";W12;S5;W12,";  // kHoloAimRouteMax characters
static_assert(sizeof(kRoute12) - 1 == kHoloAimRouteMax, "the longest route");

TxQueue tx;
HoloAim aim(tx, kRoute12);
bool gHolds = false;

}  // namespace

static void test_aim_share_of_a_pass() {
    timerBegin();
    HoloAim::Stick s = {true, true, false, 128, 128};
    part(PSTR("HoloAim::update(): L1 held, stick centered (armed)"), ticksOf([&] { gHolds = aim.update(0, s, 10); }));
    TEST_ASSERT_TRUE(gHolds);
    s.x = 3;
    s.y = 250;
    const uint16_t tUpdate = ticksOf([&] { gHolds = aim.update(1, s, 10); });
    part(PSTR("HoloAim::update(): aim starts, both axes scaled"), tUpdate);
    TEST_ASSERT_TRUE(aim.aiming());
    const uint16_t tSend = ticksOf([&] { aim.send(1, true); });
    part(PSTR("HoloAim::send(): an aim line queued (12-char route + F107XXXYYYS)"), tSend);
    TEST_ASSERT_EQUAL_UINT8(kHoloAimRouteMax + HoloAim::kAimLen + 1, tx.used());

    uint16_t worstUpdate = tUpdate, worstSend = tSend;
    for (uint32_t ms = 2; ms < 400; ++ms) {  // a moving stick: most passes send nothing
        s.x = static_cast<uint8_t>(ms);
        const uint16_t tu = ticksOf([&] { gHolds = aim.update(ms, s, 10); });
        const uint16_t ts = ticksOf([&] { aim.send(ms, true); });
        if (tu > worstUpdate)
            worstUpdate = tu;
        if (ts > worstSend)
            worstSend = ts;
    }
    TEST_ASSERT_TRUE(tx.used() > 100);  // lines went in until only a command's room was left
    part(PSTR("HoloAim::update(): worst of 400 passes"), worstUpdate);
    part(PSTR("HoloAim::send(): worst of 400 passes"), worstSend);

    s.modifier = false;  // let go, the stick still over: "aim done" and the lockout
    const uint16_t tOff = ticksOf([&] { gHolds = aim.update(400, s, 10); });
    part(PSTR("HoloAim::update(): L1 let go (lockout)"), tOff);
    TEST_ASSERT_TRUE(gHolds);
    if (tOff > worstUpdate)
        worstUpdate = tOff;

    record(PSTR("holo aim's share of a pass: update() + send(), each at its worst"),
           static_cast<uint16_t>(worstUpdate + worstSend), kPart);
    TEST_ASSERT_TRUE_MESSAGE(worstUpdate + worstSend < 2u * kAimShareUs, "holo aim takes 100 us or more of a pass");
}

#else

static void test_aim_share_of_a_pass() { TEST_IGNORE_MESSAGE("AVR only (pio test -e simavr)"); }

#endif

int runAllTests() {
    UNITY_BEGIN();
    RUN_TEST(test_aim_share_of_a_pass);
    return UNITY_END();
}
