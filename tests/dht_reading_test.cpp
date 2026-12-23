// How sprocklet_dht follows the readings of the cog. From the repo root:
//   g++ -std=c++17 -Icomponents/sprocklet_dht tests/dht_reading_test.cpp -o dht_reading_test
#include "ReadingTracker.h"
#include <cstdio>
#include <cstdlib>

using esphome::sprocklet::dht01::ReadingTracker;

#define CHECK(x) do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); exit(1); } } while (0)

int main()
{
    ReadingTracker t;
    CHECK(t.update(false, false, 0) == ReadingTracker::NOTHING); // waiting for the first reading
    CHECK(t.update(true, false, 1) == ReadingTracker::READ && t.accept(1));
    CHECK(t.update(true, false, 1) == ReadingTracker::NOTHING);

    // The cog changes the values while they are read: try again.
    CHECK(t.update(true, false, 2) == ReadingTracker::READ && !t.accept(3));
    CHECK(t.update(true, false, 3) == ReadingTracker::READ && t.accept(3));

    // A loss is reported once, and the next reading counts even if the number is the same.
    CHECK(t.update(false, true, 3) == ReadingTracker::LOST);
    CHECK(t.update(false, true, 3) == ReadingTracker::NOTHING);
    CHECK(t.update(true, false, 3) == ReadingTracker::READ && t.accept(3));
    CHECK(t.update(false, true, 3) == ReadingTracker::LOST);

    // After a reset of the cog, the count can come back to the last one.
    CHECK(t.update(true, false, 1) == ReadingTracker::READ && t.accept(1));
    t.reset();
    CHECK(t.update(false, false, 0) == ReadingTracker::NOTHING);
    CHECK(t.update(true, false, 1) == ReadingTracker::READ && t.accept(1));

    printf("dht readings: all tests passed\n");
}
