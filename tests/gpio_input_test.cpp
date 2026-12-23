// How sprocklet_gpio follows a polled input. From the repo root:
//   g++ -std=c++17 -Icomponents/sprocklet_gpio tests/gpio_input_test.cpp -o gpio_input_test
#include "InputTracker.h"
#include <cstdio>
#include <cstdlib>

using esphome::sprocklet::gpio01::InputTracker;

#define CHECK(x) do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); exit(1); } } while (0)

int main()
{
    InputTracker t;
    CHECK(t.update(true, 0) == InputTracker::CHANGED && t.state()); // first state is always reported
    CHECK(t.update(true, 0) == InputTracker::NOTHING);
    CHECK(t.update(false, 1) == InputTracker::CHANGED && !t.state());
    CHECK(t.update(true, 2) == InputTracker::CHANGED && t.state());
    CHECK(t.update(true, 4) == InputTracker::PULSED && t.state());  // pressed and released between polls
    CHECK(t.update(true, 4) == InputTracker::NOTHING);

    // The pin changes after the state was read and before the count is.
    CHECK(t.update(true, 5) == InputTracker::NOTHING);
    CHECK(t.update(false, 5) == InputTracker::CHANGED && !t.state());

    // The count wraps.
    t.reset();
    CHECK(t.update(false, 255) == InputTracker::CHANGED);
    CHECK(t.update(false, 1) == InputTracker::PULSED);
    CHECK(t.update(true, 2) == InputTracker::CHANGED);

    // First read before the cog had settled: wrong state, and settling isn't counted. It must recover.
    t.reset();
    CHECK(t.update(false, 0) == InputTracker::CHANGED);
    CHECK(t.update(true, 0) == InputTracker::NOTHING);
    CHECK(t.update(true, 0) == InputTracker::CHANGED && t.state());
    CHECK(t.update(false, 1) == InputTracker::CHANGED);

    printf("gpio input: all tests passed\n");
}
