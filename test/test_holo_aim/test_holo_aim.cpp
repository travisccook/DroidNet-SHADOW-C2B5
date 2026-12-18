// sm::HoloAim, pass by pass: which passes the dome stick belongs to the holo, what goes to the
// WCB and when, the lockout after L1 is let go, and that a button command always has room.
#include <unity.h>

#include <ShadowMap.h>
#include <sm_fakes.h>
#define SM_TEST_OWN_SETUP
#include <sm_test_main.h>
#include <new>
#include <string.h>

using namespace sm;

namespace {

constexpr uint8_t kDomeDeadZone = 10;
const char kRoute[] = ";W2;S3";

struct Rig {
    TxQueue tx;
    HoloAim aim{tx, kRoute};
    WcbSim wcb;
};
Rig *rig = nullptr;

HoloAim::Stick stick(bool l1, uint8_t x = 128, uint8_t y = 128, bool button = false) {
    return {true, l1, button, x, y};
}
const HoloAim::Stick kGone = {false, false, false, 128, 128};

// One loop() pass at `t` ms: update, send, drain. Returns whether the stick is the holo's.
bool pass(uint32_t t, const HoloAim::Stick &s, bool maySend = true) {
    const bool holds = rig->aim.update(t, s, kDomeDeadZone);
    rig->aim.send(t, maySend);
    rig->tx.drain(rig->wcb);
    rig->wcb.refill();
    return holds;
}
void hold(uint32_t from, uint32_t to, const HoloAim::Stick &s) {
    for (uint32_t t = from; t <= to; ++t)
        pass(t, s);
}
uint32_t lines() { return rig->wcb.commands.count; }
const char *last(uint8_t back = 0) { return rig->wcb.commands.last(back); }

}  // namespace

void setUp() {
    static Rig instance;
    instance.~Rig();
    new (&instance) Rig();
    rig = &instance;
}

void tearDown() {
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(0, rig->wcb.violations, "SHADOW broke a WCB rule");
    TEST_ASSERT_EQUAL_UINT32(0, rig->wcb.overruns);
}

static void test_nothing_without_the_modifier() {
    TEST_ASSERT_FALSE(pass(0, stick(false, 0, 0)));  // the stick turns the dome as always
    hold(1, 2000, stick(false, 255, 128));
    TEST_ASSERT_EQUAL_UINT32(0, lines());
    TEST_ASSERT_FALSE(rig->aim.aiming());
}

static void test_l1_takes_the_stick_but_aim_waits_for_it_to_move() {
    TEST_ASSERT_TRUE(pass(0, stick(true)));  // L1 alone: the dome holds still
    hold(1, 2000, stick(true, 133, 122));    // inside the stick's dead zone
    TEST_ASSERT_FALSE(rig->aim.aiming());
    TEST_ASSERT_EQUAL_UINT32(0, lines());    // so L1 + a direction leaves the holo on its preset
    TEST_ASSERT_FALSE(pass(2001, stick(false)));
    TEST_ASSERT_EQUAL_UINT32(0, lines());    // and no "aim done" for an aim that never started
}

static void test_aim_starts_when_the_stick_moves() {
    pass(0, stick(true));
    TEST_ASSERT_TRUE(pass(1, stick(true, 0, 128)));
    TEST_ASSERT_TRUE(rig->aim.aiming());
    TEST_ASSERT_EQUAL_UINT32(1, lines());  // at once
    TEST_ASSERT_EQUAL_STRING(";W2;S3F1070001280", last());
}

static void test_lines_are_paced_and_counted() {
    pass(0, stick(true, 0, 128));  // counter 0
    for (uint32_t t = 1; t <= 1000; ++t)  // a stick that never stops moving (and stays out of its dead zone)
        pass(t, stick(true, static_cast<uint8_t>((t / 5) % 100), 128));
    TEST_ASSERT_EQUAL_UINT32(1 + 1000 / HoloAim::kMinIntervalMs, lines());  // 20 a second
    TEST_ASSERT_EQUAL_CHAR('0', last()[16]);  // the 21st line: the counter has gone round twice
    TEST_ASSERT_EQUAL_CHAR('9', last(1)[16]);
    TEST_ASSERT_EQUAL_CHAR('8', last(2)[16]);
}

static void test_a_still_stick_sends_only_the_keep_alive() {
    pass(0, stick(true, 40, 200));
    hold(1, 799, stick(true, 40, 200));
    hold(800, 999, stick(true, 41, 200));  // one count of jitter: not a move
    TEST_ASSERT_EQUAL_UINT32(1 + 999 / HoloAim::kKeepAliveMs, lines());
    char want[24];
    snprintf(want, sizeof(want), ";W2;S3F107%03u%03u3", static_cast<unsigned>(HoloAim::scaleAxis(40)),
             static_cast<unsigned>(HoloAim::scaleAxis(200)));
    TEST_ASSERT_EQUAL_STRING(want, last());
    pass(1000, stick(true, 41, 200));  // the next keep-alive carries the stick as it is now
    snprintf(want, sizeof(want), ";W2;S3F107%03u%03u4", static_cast<unsigned>(HoloAim::scaleAxis(41)),
             static_cast<unsigned>(HoloAim::scaleAxis(200)));
    TEST_ASSERT_EQUAL_STRING(want, last());
}

static void test_the_stick_back_in_the_middle_sends_center() {
    pass(0, stick(true, 0, 0));
    hold(1, 300, stick(true, 126, 131));  // let go of the stick, L1 still held
    TEST_ASSERT_TRUE(rig->aim.aiming());  // still aiming: the holo follows it to Center
    TEST_ASSERT_EQUAL_INT(0, strncmp(last() + 6, "F107128128", 10));
}

static void test_release_sends_done_once() {
    pass(0, stick(true, 0, 128));
    hold(1, 100, stick(true, 0, 128));
    const uint32_t before = lines();
    TEST_ASSERT_FALSE(pass(101, stick(false)));  // let go with the stick centered: the dome is free at once
    TEST_ASSERT_EQUAL_UINT32(before + 1, lines());
    TEST_ASSERT_EQUAL_STRING(";W2;S3F108", last());
    hold(102, 3000, stick(false));
    TEST_ASSERT_EQUAL_UINT32(before + 1, lines());
}

static void test_release_with_the_stick_over_locks_the_dome_out() {
    pass(0, stick(true, 250, 128));
    TEST_ASSERT_TRUE(pass(100, stick(false, 250, 128)));  // L1 up, stick still hard right: no dome
    TEST_ASSERT_EQUAL_STRING(";W2;S3F108", last());
    TEST_ASSERT_TRUE(pass(200, stick(false, 139, 128)));  // still outside the dome's dead zone
    TEST_ASSERT_TRUE(pass(201, stick(false, 20, 128)));   // swung to the other side: still locked
    TEST_ASSERT_FALSE(pass(300, stick(false, 137, 128))); // centered: the stick is the dome's again
    TEST_ASSERT_FALSE(pass(301, stick(false, 250, 128)));
    const uint32_t n = lines();
    hold(302, 1000, stick(false, 250, 128));
    TEST_ASSERT_EQUAL_UINT32(n, lines());
}

static void test_lockout_ignores_the_y_axis() {
    pass(0, stick(true, 128, 0));
    TEST_ASSERT_FALSE(pass(100, stick(false, 128, 0)));  // pushed up only: the dome never read Y
}

static void test_lockout_also_after_l1_without_aim() {
    // L1 pressed while the dome was turning (stick over, and it counts as aim), or held through a
    // preset: either way the stick has to come back before it turns the dome.
    pass(0, stick(true, 128, 128, true));                 // L1 + a direction
    TEST_ASSERT_TRUE(pass(1, stick(true, 250, 128, true)));
    TEST_ASSERT_FALSE(rig->aim.aiming());                 // a preset has the holo
    TEST_ASSERT_TRUE(pass(2, stick(false, 250, 128)));
    TEST_ASSERT_FALSE(pass(3, stick(false, 128, 128)));
    TEST_ASSERT_EQUAL_UINT32(0, lines());
}

static void test_a_preset_button_ends_aim() {
    pass(0, stick(true, 0, 128));
    hold(1, 100, stick(true, 128, 128));
    const uint32_t before = lines();
    TEST_ASSERT_TRUE(pass(101, stick(true, 128, 128, true)));  // L1 + UP: frontholoup fires from the mapping
    TEST_ASSERT_FALSE(rig->aim.aiming());
    TEST_ASSERT_EQUAL_UINT32(before + 1, lines());
    TEST_ASSERT_EQUAL_STRING(";W2;S3F108", last());
    hold(102, 2000, stick(true, 128, 128, true));
    hold(2001, 4000, stick(true, 128, 128));  // button up, L1 held, stick untouched
    TEST_ASSERT_EQUAL_UINT32(before + 1, lines());  // nothing pulls the holo off the preset
    pass(4001, stick(true, 128, 255));  // the stick moves: a new aim
    TEST_ASSERT_TRUE(rig->aim.aiming());
    TEST_ASSERT_EQUAL_INT(0, strncmp(last() + 6, "F107128255", 10));
}

static void test_a_lost_controller_ends_aim() {
    pass(0, stick(true, 0, 128));
    TEST_ASSERT_FALSE(pass(50, kGone));
    TEST_ASSERT_EQUAL_STRING(";W2;S3F108", last());
    const uint32_t n = lines();
    hold(51, 2000, kGone);
    TEST_ASSERT_EQUAL_UINT32(n, lines());
    TEST_ASSERT_FALSE(pass(2001, stick(false, 250, 128)));  // back, L1 up: no lockout left over
}

static void test_a_busy_pass_puts_the_line_off() {
    pass(0, stick(true, 0, 128), false);  // this pass fired a press or handled a request
    TEST_ASSERT_EQUAL_UINT32(0, lines());
    pass(1, stick(true, 3, 128), false);
    pass(2, stick(true, 255, 128));       // the line that goes carries the newest position
    TEST_ASSERT_EQUAL_UINT32(1, lines());
    TEST_ASSERT_EQUAL_STRING(";W2;S3F1072551280", last());
    pass(3, stick(false), false);         // "aim done" waits too, and is not lost
    TEST_ASSERT_TRUE(rig->aim.doneOwed());
    pass(4, stick(false));
    TEST_ASSERT_EQUAL_STRING(";W2;S3F108", last());
}

static void test_a_button_command_always_has_room() {
    // A WCB that takes nothing: the queue fills with aim lines up to the room kept for a command.
    for (uint32_t t = 0; t < 5000; ++t) {
        rig->aim.update(t, stick(true, static_cast<uint8_t>(t), 128), kDomeDeadZone);
        rig->aim.send(t, true);
    }
    TEST_ASSERT_TRUE(rig->tx.freeSpace() >= kCommandHeadroom);
    TEST_ASSERT_TRUE(pushCommand(rig->tx, ";W1;C", "frontholocenter", ""));
    // and none while a press is waiting for room
    while (rig->tx.used() > 0) {
        rig->tx.drain(rig->wcb);
        rig->wcb.refill();
    }
    const uint32_t n = lines();
    rig->tx.holdForCommand(true);
    hold(5000, 6000, stick(true, 9, 9));
    TEST_ASSERT_EQUAL_UINT32(n, lines());
    rig->tx.holdForCommand(false);
    pass(6001, stick(true, 9, 9));
    TEST_ASSERT_EQUAL_UINT32(n + 1, lines());
}

static void test_aim_again_before_done_went_out() {
    pass(0, stick(true, 0, 128));
    pass(1, stick(false), false);        // done owed, not sent
    pass(2, stick(true, 0, 0), false);   // L1 again, stick over: aiming again
    TEST_ASSERT_FALSE(rig->aim.doneOwed());
    pass(3, stick(true, 0, 0));
    TEST_ASSERT_EQUAL_STRING(";W2;S3F1070000001", last());  // straight on, the next counter
}

static void test_scale_axis() {
    TEST_ASSERT_EQUAL_UINT8(0, HoloAim::scaleAxis(0));
    TEST_ASSERT_EQUAL_UINT8(255, HoloAim::scaleAxis(255));
    for (int v = 128 - HoloAim::kStickDeadZone + 1; v < 128 + HoloAim::kStickDeadZone; ++v)
        TEST_ASSERT_EQUAL_UINT8(128, HoloAim::scaleAxis(static_cast<uint8_t>(v)));
    TEST_ASSERT_EQUAL_UINT8(127, HoloAim::scaleAxis(128 - HoloAim::kStickDeadZone));
    TEST_ASSERT_EQUAL_UINT8(129, HoloAim::scaleAxis(128 + HoloAim::kStickDeadZone));
    for (int v = 1; v < 256; ++v)  // never backwards, never a jump
        TEST_ASSERT_TRUE(HoloAim::scaleAxis(static_cast<uint8_t>(v)) >= HoloAim::scaleAxis(static_cast<uint8_t>(v - 1)) &&
                         HoloAim::scaleAxis(static_cast<uint8_t>(v)) - HoloAim::scaleAxis(static_cast<uint8_t>(v - 1)) <= 2);
}

static void test_no_route_turns_it_off() {
    TxQueue tx;
    HoloAim off(tx, "");
    TEST_ASSERT_FALSE(off.enabled());
    for (uint32_t t = 0; t < 1000; ++t) {
        TEST_ASSERT_FALSE(off.update(t, stick(true, 0, 0), kDomeDeadZone));  // L1 + stick turns the dome, as before
        off.send(t, true);
    }
    TEST_ASSERT_EQUAL_UINT8(0, tx.used());
}

static void test_route_rules() {
    static_assert(holoAimRouteOk(""), "off");
    static_assert(holoAimRouteOk(";W2;S3"), "a serial port on another WCB");
    static_assert(holoAimRouteOk(";W20,"), "a mesh device, as the droid writes it (;w15,#HLD)");
    static_assert(holoAimRouteOk(";S4"), "a serial port on SHADOW's own WCB");
    static_assert(!holoAimRouteOk("F"), "bare");
    static_assert(!holoAimRouteOk(";"), "nothing after the ;");
    static_assert(!holoAimRouteOk(";W2^;S3"), "the WCB's delimiter");
    static_assert(!holoAimRouteOk(";W2;T1"), ";T");
    static_assert(!holoAimRouteOk(";W2;t1"), ";t");
    static_assert(!holoAimRouteOk(";W2 ;S3"), "a space");
    static_assert(!holoAimRouteOk(";W2;S3;W2;S3;"), "too long");
    TEST_ASSERT_TRUE(holoAimRouteOk(kRoute));
}

int runAllTests() {
    UNITY_BEGIN();
    RUN_TEST(test_nothing_without_the_modifier);
    RUN_TEST(test_l1_takes_the_stick_but_aim_waits_for_it_to_move);
    RUN_TEST(test_aim_starts_when_the_stick_moves);
    RUN_TEST(test_lines_are_paced_and_counted);
    RUN_TEST(test_a_still_stick_sends_only_the_keep_alive);
    RUN_TEST(test_the_stick_back_in_the_middle_sends_center);
    RUN_TEST(test_release_sends_done_once);
    RUN_TEST(test_release_with_the_stick_over_locks_the_dome_out);
    RUN_TEST(test_lockout_ignores_the_y_axis);
    RUN_TEST(test_lockout_also_after_l1_without_aim);
    RUN_TEST(test_a_preset_button_ends_aim);
    RUN_TEST(test_a_lost_controller_ends_aim);
    RUN_TEST(test_a_busy_pass_puts_the_line_off);
    RUN_TEST(test_a_button_command_always_has_room);
    RUN_TEST(test_aim_again_before_done_went_out);
    RUN_TEST(test_scale_axis);
    RUN_TEST(test_no_route_turns_it_off);
    RUN_TEST(test_route_rules);
    return UNITY_END();
}
