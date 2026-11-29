// USBTMC split transactions (src/usb/instrument/tmc_recovery.cpp): the global OUT NAK's timeout.
#include "openosc/usb/tmc_recovery.hpp"
#include <unity.h>

using namespace openosc::usb;
using Status = TmcRecovery::Status;
using Kind = TmcRecovery::Kind;

namespace {
struct FakePort final : TmcRecovery::Port {
    bool nak = false, effectiveNak = false, completion = false;
    uint32_t ms = 1000;
    void request(bool on) override { nak = on; }
    bool effective() const override { return nak && effectiveNak; }
    bool completionPending() const override { return completion; }
    bool bulkInBusy() const override { return false; }
    uint32_t milliseconds() const override { return ms; }
};
struct FakeTarget final : TmcRecovery::Target {
    unsigned clears = 0;
    void abortBulkOut() override {}
    void abortBulkIn() override {}
    void clear() override { ++clears; }
    bool bulkInQueued() const override { return false; }
    bool shortPending() const override { return false; }
    uint32_t bulkOutBytes() const override { return 0; }
    uint32_t bulkInBytes() const override { return 0; }
};
Status check(TmcRecovery &recovery) {
    uint8_t queued = 0;
    uint32_t count = 0;
    return recovery.check(Kind::Clear, queued, count);
}
void clear(TmcRecovery &recovery, FakePort &port, FakeTarget &target) {
    uint8_t tag = 0;
    TEST_ASSERT_EQUAL_UINT8(TmcRecovery::Success, recovery.initiate(Kind::Clear, 0, false, tag));
    recovery.poll(port, target, 0); // Requests the global OUT NAK.
    TEST_ASSERT_TRUE(port.nak);
}
}

void setUp() {}
void tearDown() {}

// A main pass that runs long between two polls is one late look, not 10 ms of waiting.
void test_slow_pass_before_the_nak_takes_effect() {
    TmcRecovery recovery; FakePort port; FakeTarget target;
    clear(recovery, port, target);
    port.ms += 30;
    recovery.poll(port, target, 0);
    TEST_ASSERT_EQUAL_UINT8(TmcRecovery::Pending, check(recovery));
    port.effectiveNak = true; port.ms += 1;
    recovery.poll(port, target, 0); // Fence.
    recovery.poll(port, target, 0); // Act: the clear, then done.
    TEST_ASSERT_EQUAL_UINT8(TmcRecovery::Success, check(recovery));
    TEST_ASSERT_EQUAL_UINT(1, target.clears);
    TEST_ASSERT_FALSE(port.nak);
}

void test_slow_pass_while_a_completion_is_pending() {
    TmcRecovery recovery; FakePort port; FakeTarget target;
    clear(recovery, port, target);
    port.effectiveNak = true; port.completion = true; port.ms += 1;
    recovery.poll(port, target, 0); // Fence.
    port.ms += 40;
    recovery.poll(port, target, 0);
    TEST_ASSERT_EQUAL_UINT8(TmcRecovery::Pending, check(recovery));
    port.completion = false; port.ms += 1;
    recovery.poll(port, target, 0);
    TEST_ASSERT_EQUAL_UINT8(TmcRecovery::Success, check(recovery));
}

// The NAK requested in the background pass (a fresh time), then polled by the main pass with
// the older time taken at its start.
void test_an_earlier_pass_time_after_the_request_is_not_a_timeout() {
    TmcRecovery recovery; FakePort port; FakeTarget target;
    clear(recovery, port, target);
    port.ms -= 12;
    recovery.poll(port, target, 0);
    TEST_ASSERT_EQUAL_UINT8(TmcRecovery::Pending, check(recovery));
    port.effectiveNak = true; port.ms += 13;
    recovery.poll(port, target, 0); // Fence.
    recovery.poll(port, target, 0); // Act.
    TEST_ASSERT_EQUAL_UINT8(TmcRecovery::Success, check(recovery));
}

void test_a_nak_that_never_takes_effect_still_fails() {
    TmcRecovery recovery; FakePort port; FakeTarget target;
    clear(recovery, port, target);
    for (unsigned i = 0; i < 9; ++i) {
        port.ms += 1;
        recovery.poll(port, target, 0);
        TEST_ASSERT_EQUAL_UINT8(TmcRecovery::Pending, check(recovery));
    }
    port.ms += 1;
    recovery.poll(port, target, 0); // 10 ms watched.
    TEST_ASSERT_EQUAL_UINT8(TmcRecovery::Failed, check(recovery));
    TEST_ASSERT_FALSE(port.nak);
    TEST_ASSERT_TRUE(recovery.holdsBulkOut()); // Fails closed until a CLEAR succeeds.
}

void test_slow_passes_fail_a_stuck_nak_after_two_late_looks() {
    TmcRecovery recovery; FakePort port; FakeTarget target;
    clear(recovery, port, target);
    port.ms += 100;
    recovery.poll(port, target, 0);
    TEST_ASSERT_EQUAL_UINT8(TmcRecovery::Pending, check(recovery));
    port.ms += 100;
    recovery.poll(port, target, 0);
    TEST_ASSERT_EQUAL_UINT8(TmcRecovery::Failed, check(recovery));
}

void test_a_completion_that_stays_pending_fails_in_the_fence() {
    TmcRecovery recovery; FakePort port; FakeTarget target;
    clear(recovery, port, target);
    port.ms += 4;
    recovery.poll(port, target, 0);
    port.effectiveNak = true; port.completion = true;
    recovery.poll(port, target, 0); // Fence. The budget is shared with the drain.
    for (unsigned i = 0; i < 5; ++i) { port.ms += 1; recovery.poll(port, target, 0); }
    TEST_ASSERT_EQUAL_UINT8(TmcRecovery::Pending, check(recovery));
    port.ms += 1;
    recovery.poll(port, target, 0); // 10 ms watched.
    TEST_ASSERT_EQUAL_UINT8(TmcRecovery::Failed, check(recovery));
    TEST_ASSERT_FALSE(port.nak);
}

void test_abort_bulk_out_survives_a_slow_pass() {
    TmcRecovery recovery; FakePort port; FakeTarget target;
    recovery.publish({7, 0, true, false}, 0); // A Bulk-OUT transfer with bTag 7 in progress.
    uint8_t tag = 0;
    TEST_ASSERT_EQUAL_UINT8(TmcRecovery::Success, recovery.initiate(Kind::AbortOut, 7, false, tag));
    recovery.poll(port, target, 0);
    port.ms += 50;
    recovery.poll(port, target, 0);
    port.effectiveNak = true; port.ms += 1;
    recovery.poll(port, target, 0); // Fence.
    recovery.poll(port, target, 0); // Act.
    uint8_t queued = 0;
    uint32_t count = 0;
    TEST_ASSERT_EQUAL_UINT8(TmcRecovery::Success, recovery.check(Kind::AbortOut, queued, count));
}

void test_a_later_clear_recovers_after_a_failure() {
    TmcRecovery recovery; FakePort port; FakeTarget target;
    clear(recovery, port, target);
    for (unsigned i = 0; i < 10; ++i) { port.ms += 1; recovery.poll(port, target, 0); }
    TEST_ASSERT_EQUAL_UINT8(TmcRecovery::Failed, check(recovery));
    port.effectiveNak = true;
    clear(recovery, port, target);
    port.ms += 1;
    recovery.poll(port, target, 0); // Fence.
    recovery.poll(port, target, 0); // Act.
    TEST_ASSERT_EQUAL_UINT8(TmcRecovery::Success, check(recovery));
    TEST_ASSERT_FALSE(recovery.holdsBulkOut());
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_slow_pass_before_the_nak_takes_effect);
    RUN_TEST(test_slow_pass_while_a_completion_is_pending);
    RUN_TEST(test_an_earlier_pass_time_after_the_request_is_not_a_timeout);
    RUN_TEST(test_a_nak_that_never_takes_effect_still_fails);
    RUN_TEST(test_slow_passes_fail_a_stuck_nak_after_two_late_looks);
    RUN_TEST(test_a_completion_that_stays_pending_fails_in_the_fence);
    RUN_TEST(test_abort_bulk_out_survives_a_slow_pass);
    RUN_TEST(test_a_later_clear_recovers_after_a_failure);
    return UNITY_END();
}
