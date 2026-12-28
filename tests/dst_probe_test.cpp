// How sprocklet_dst follows the probes of the cog, and when it sends a forget command. From the repo root:
//   g++ -std=c++17 -Icomponents/sprocklet_dst tests/dst_probe_test.cpp -o dst_probe_test
#include "ProbeTracker.h"
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>

using namespace esphome::sprocklet::dst01;

#define CHECK(x) do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); exit(1); } } while (0)

// Registers of a simulated cog. The events are written down as text.
struct Cog : ProbePort
{
    ProbeState state{};
    uint64_t ids[PROBES]{};
    int16_t temperatures[PROBES]{};
    bool answers = true;
    int reads = 0;
    std::function<void()> duringRead;
    std::string log;

    void reading(uint8_t slot, uint64_t id, int16_t temperature)
    {
        ids[slot] = id;
        temperatures[slot] = temperature;
        state.status[slot] = PROBE_OK;
        ++state.readCount;
    }
    void forget(uint8_t slot)
    {
        state.status[slot] = PROBE_EMPTY;
        temperatures[slot] = 0;
        ids[slot] = 0;
    }

    bool readState(ProbeState &s) override
    {
        s = state;
        return answers;
    }
    bool readProbe(uint8_t slot, uint64_t &id, int16_t &temperature) override
    {
        ++reads;
        if (duringRead)
        {
            duringRead();
            duringRead = nullptr;
        }
        id = ids[slot];
        temperature = temperatures[slot];
        return answers;
    }
    void add(const char *what, uint8_t slot, uint64_t id, int value)
    {
        log += std::string(what) + std::to_string(slot) + ":" + std::to_string(id) + "=" + std::to_string(value) + " ";
    }
    void onProbeFound(uint8_t slot, uint64_t id) override { add("found", slot, id, 0); }
    void onReading(uint8_t slot, uint64_t id, int16_t t) override { add("read", slot, id, t); }
    void onProbeFailed(uint8_t slot, uint64_t id, uint8_t status) override { add("failed", slot, id, status); }
    void onProbeGone(uint8_t slot, uint64_t id) override { add("gone", slot, id, 0); }

    std::string poll(ProbeTracker &t)
    {
        log.clear();
        t.poll(*this);
        return log;
    }
};

static void testReadings()
{
    Cog cog;
    ProbeTracker t;
    CHECK(cog.poll(t) == ""); // waiting for the first reading
    cog.reading(0, 11, -550);
    CHECK(cog.poll(t) == "found0:11=0 read0:11=-550 ");
    CHECK(t.id(0) == 11 && t.id(1) == 0);
    CHECK(cog.poll(t) == "");
    cog.reading(0, 11, -550); // the same value is a reading too
    CHECK(cog.poll(t) == "read0:11=-550 ");

    // The count wraps
    cog.state.readCount = 255;
    cog.poll(t);
    cog.reading(0, 11, 1);
    CHECK(cog.state.readCount == 0 && cog.poll(t) == "read0:11=1 ");
}

static void testErrors()
{
    Cog cog;
    ProbeTracker t;
    cog.reading(0, 11, 100);
    cog.reading(1, 22, 200);
    cog.poll(t);
    cog.state.status[0] = 2;
    CHECK(cog.poll(t) == "failed0:11=2 "); // once
    CHECK(cog.poll(t) == "");
    cog.reading(1, 22, 201);
    CHECK(cog.poll(t) == "read1:22=201 "); // not the old temperature of the failed one
    cog.state.status[0] = 3;
    CHECK(cog.poll(t) == "failed0:11=3 ");
    cog.reading(0, 11, 101);
    CHECK(cog.poll(t).find("read0:11=101 ") != std::string::npos);

    // A probe that has been missing since before the host started
    t.reset();
    cog.state.status[0] = 2;
    CHECK(cog.poll(t) == "found0:11=0 failed0:11=2 found1:22=0 read1:22=201 ");
}

static void testForgotten()
{
    Cog cog;
    ProbeTracker t;
    cog.reading(0, 11, 100);
    cog.poll(t);
    cog.forget(0);
    CHECK(cog.poll(t) == "gone0:11=0 ");
    CHECK(t.id(0) == 0 && cog.poll(t) == "");
    cog.reading(0, 33, 300);
    CHECK(cog.poll(t) == "found0:33=0 read0:33=300 ");

    // Forgotten and taken by another probe between two polls
    cog.forget(0);
    cog.reading(0, 44, 400);
    CHECK(cog.poll(t) == "gone0:33=0 found0:44=0 read0:44=400 ");
}

static void testChangesWhileReading()
{
    Cog cog;
    ProbeTracker t;
    cog.reading(0, 11, 100);
    cog.duringRead = [&] { cog.reading(0, 11, 101); };
    CHECK(cog.poll(t) == "");
    CHECK(cog.poll(t) == "found0:11=0 read0:11=101 ");

    // Forgetting doesn't change the count: the cleared temperature must not be taken for a reading.
    cog.reading(0, 11, 102);
    cog.duringRead = [&] { cog.forget(0); };
    CHECK(cog.poll(t) == "");
    CHECK(cog.poll(t) == "gone0:11=0 ");

    cog.reading(0, 11, 103);
    cog.answers = false;
    CHECK(cog.poll(t) == "");
    cog.answers = true;
    cog.duringRead = [&] { cog.answers = false; };
    CHECK(cog.poll(t) == "");
    cog.answers = true;
    CHECK(cog.poll(t) == "found0:11=0 read0:11=103 ");
}

static void testManyProbes()
{
    Cog cog;
    ProbeTracker t;
    for (uint8_t i = 0; i < PROBES; ++i)
    {
        cog.reading(i, i + 1, i);
    }
    std::string all;
    for (int i = 0; i < 3; ++i)
    {
        cog.reads = 0;
        all += cog.poll(t);
        CHECK(cog.reads <= ProbeTracker::PER_POLL);
    }
    for (uint8_t i = 0; i < PROBES; ++i)
    {
        CHECK(all.find("read" + std::to_string(i) + ":") != std::string::npos);
    }
    CHECK(cog.poll(t) == "");

    // New readings before every poll: the last probes still get their turn.
    all.clear();
    for (int i = 0; i < 3; ++i)
    {
        cog.reading(0, 1, 50);
        all += cog.poll(t);
    }
    CHECK(all.find("read7:") != std::string::npos);
}

static void testForgetQueue()
{
    ForgetQueue q;
    const uint32_t start = 0xfffff000; // millis() wraps during the wait
    CHECK(!q.restart(start));
    CHECK(q.next(start + 60000) == 0);

    q.restart(start);
    q.add(2);
    q.add(0);
    CHECK(q.next(start + ForgetQueue::GUARD_MS - 1) == 0);
    const uint32_t now = start + ForgetQueue::GUARD_MS;
    CHECK(q.next(now) == 1);
    CHECK(q.next(now) == 1); // not acknowledged: again
    q.sent(1);
    CHECK(q.next(now) == 3);
    q.sent(3);
    CHECK(q.next(now) == 0 && !q.waiting());

    q.add(7);
    CHECK(q.next(now) == 8);
    q.addAll();
    CHECK(q.next(now) == ForgetQueue::ALL);
    q.sent(ForgetQueue::ALL);
    CHECK(!q.waiting()); // all includes number 8

    // Never again after a reset of the cog
    q.addAll();
    CHECK(q.restart(now));
    CHECK(q.next(now + 60000) == 0);
}

int main()
{
    testReadings();
    testErrors();
    testForgotten();
    testChangesWhileReading();
    testManyProbes();
    testForgetQueue();
    printf("dst probes: all tests passed\n");
}
