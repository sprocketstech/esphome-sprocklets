// Runs the chain logic against simulated cogs. From the repo root:
//   g++ -std=c++17 -Icomponents/sprocklet tests/chain_test.cpp components/sprocklet/Chain.cpp -o chain_test
#include "Chain.h"
#include "RegisterMaps.h"
#include <cstdio>
#include <cstdlib>

using namespace esphome::sprocklet;

#define CHECK(x) do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); exit(1); } } while (0)

static uint32_t now = 0xFFFFF000u; // so that millis() wraps during the first test

// A cog as the firmware behaves: boots when its CPGM goes high, listens at 0x0A, releases the next.
struct SimCog
{
    uint16_t id{0xdead};
    uint16_t version{1};
    bool plugged{true}, powered{false}, hung{false};
    uint8_t address{0};
    uint32_t bootAt{0};
};

struct SimChain : ChainPort
{
    std::vector<SimCog> cogs;
    bool pin{false};
    int resets{0};
    int glitches{0}; // this many transactions fail

    void settle()
    {
        bool in = pin;
        for (SimCog &c : cogs)
        {
            bool run = in && c.plugged;
            if (run && !c.powered) { c.bootAt = now + 5; c.address = 0; }
            if (!run) c.address = 0;
            c.powered = run;
            in = run && c.address != 0;
        }
    }
    SimCog *at(uint8_t a)
    {
        settle();
        if (glitches > 0) { --glitches; return nullptr; }
        SimCog *found = nullptr;
        for (SimCog &c : cogs)
            if (c.powered && !c.hung && (int32_t)(now - c.bootAt) >= 0 && (c.address ? c.address : 0x0A) == a)
            {
                CHECK(found == nullptr); // never two cogs on one address
                found = &c;
            }
        return found;
    }
    void cpgm(bool high) override
    {
        if (!high) { ++resets; for (SimCog &c : cogs) c.hung = false; }
        pin = high;
        settle();
    }
    bool write8(uint8_t a, uint8_t reg, uint8_t v) override
    {
        SimCog *c = at(a);
        if (!c) return false;
        if (a == 0x0A && reg == 0xff) { c->address = v; settle(); }
        return true;
    }
    bool read8(uint8_t a, uint8_t, uint8_t &v) override
    {
        SimCog *c = at(a);
        if (c) v = c->address;
        return c != nullptr;
    }
    bool read16(uint8_t a, uint8_t reg, uint16_t &v) override
    {
        SimCog *c = at(a);
        CHECK(reg == 0 || reg == 2);
        if (c) v = reg == 0 ? c->id : c->version;
        return c != nullptr;
    }
    void brownout(int i) { cogs[i].powered = false; cogs[i].address = 0; settle(); }
};

// The component knows two versions of this cog, which keep the LED state in different registers.
struct Registers { uint16_t version; uint8_t ledState; uint8_t powerLimit; };
static const Registers V1 = {1, 5, NO_REGISTER}, V2 = {2, 17, 23};
static const Registers *const MAPS[] = {&V1, &V2};

struct Cog : Sprocklet
{
    const Registers *registers{nullptr};
    bool selectRegisters(uint16_t v) override
    {
        registers = findRegisters(MAPS, v);
        return registers != nullptr;
    }
    int restores{0}, offs{0}, syncs{0};
    explicit Cog(int p) : Sprocklet("cog", p) {}
    uint16_t deviceId() override { return 0xdead; }
    void sync() override { ++syncs; }
    void onRestore() override { ++restores; }
    void onLoadOff() override { ++offs; }
    void fail() { check(false); }
};

struct Rig
{
    SimChain sim;
    Chain chain{sim};
    std::vector<Cog *> cogs;
    explicit Rig(int configured, int plugged, std::vector<uint8_t> reserved = {})
    {
        sim.cogs.resize(plugged);
        for (int i = 0; i < configured; ++i) { cogs.push_back(new Cog(i)); chain.add(cogs[i]); }
        for (uint8_t address : reserved) chain.reserve(address);
        chain.start(now);
    }
    void run(uint32_t ms) { for (uint32_t end = now + ms; now != end; ++now) chain.tick(now); }
};

static void startup()
{
    Rig r(10, 10);
    uint32_t t = now;
    while (!r.chain.settled()) r.run(1);
    printf("  10 cogs addressed in %u ms\n", (unsigned)(now - t));
    CHECK(now - t < 200);
    CHECK(!r.chain.fault() && !r.chain.unstable() && r.chain.detail() == "OK");
    for (int i = 0; i < 10; ++i) CHECK(r.sim.cogs[i].address == 0x10 + i && r.cogs[i]->restores == 1);
    r.run(5000);
    CHECK(r.chain.resetsLastHour() == 0 && r.sim.resets == 1);
}

static void oneResetRecoversWithoutFault()
{
    Rig r(5, 5);
    r.run(1000);
    r.sim.brownout(2);
    for (int i = 0; i < 2000; ++i) { r.run(1); CHECK(!r.chain.fault()); }
    CHECK(r.chain.resetsLastHour() == 1 && !r.chain.unstable());
    CHECK(r.sim.resets == 1);             // no full reset
    CHECK(r.cogs[1]->restores == 1);      // cogs before it are left alone
    CHECK(r.cogs[2]->restores == 2 && r.cogs[4]->restores == 2);
    CHECK(r.cogs[4]->address() == 0x14);
    r.run(3600000);
    CHECK(r.chain.resetsLastHour() == 0);
}

static void glitchIsNotAReset()
{
    Rig r(3, 3);
    r.run(1000);
    r.sim.glitches = 3;
    r.run(3000);
    CHECK(r.chain.resetsLastHour() == 0 && r.cogs[2]->restores == 1);
    r.cogs[1]->fail(); // a lost write on a cog that is fine
    r.run(50);
    CHECK(r.cogs[1]->syncs == 1 && !r.cogs[1]->busFailed() && r.chain.resetsLastHour() == 0);
}

static void unstableAtThresholdAndClears()
{
    Rig r(3, 3);
    r.run(1000);
    for (int i = 0; i < 3; ++i) { CHECK(!r.chain.unstable()); r.sim.brownout(1); r.run(300000); }
    CHECK(r.chain.unstable() && !r.chain.fault() && r.chain.detail() == "cog 1: repeated resets");
    CHECK(!r.cogs[1]->held());
    r.run(3600000);
    CHECK(!r.chain.unstable() && r.chain.detail() == "OK");
}

static void resetLoopIsHeldThenReleased()
{
    Rig r(3, 3);
    r.run(1000);
    for (int i = 0; i < 3; ++i) { r.sim.brownout(1); r.run(5000); }
    CHECK(r.cogs[1]->held() && r.cogs[1]->offs == 1 && r.cogs[1]->restores == 3);
    CHECK(!r.cogs[2]->held());
    CHECK(r.chain.fault() && r.chain.detail() == "cog 1: reset loop");
    r.run(500000);
    CHECK(r.cogs[1]->held());
    r.run(110000);
    CHECK(!r.cogs[1]->held() && r.cogs[1]->restores == 4 && !r.chain.fault());

    for (int i = 0; i < 3; ++i) { r.sim.brownout(1); r.run(5000); }
    CHECK(r.cogs[1]->held());
    r.cogs[1]->release(); // the user changed a setting
    r.run(50);
    CHECK(!r.chain.fault());
    r.sim.brownout(1); // one more is not a loop
    r.run(5000);
    CHECK(!r.cogs[1]->held());
}

static void unpluggedGoesOfflineAndComesBack()
{
    Rig r(4, 4);
    r.run(1000);
    r.sim.cogs[2].plugged = false;
    r.run(3000);
    CHECK(r.chain.fault() && r.chain.detail() == "cog 2: offline");
    CHECK(r.sim.resets == 2);
    r.run(120000);
    CHECK(r.sim.resets == 2); // retries don't blink the working cogs
    CHECK(r.cogs[1]->addressed() && !r.cogs[2]->addressed());
    r.sim.brownout(0); // a reset before a cog that is missing: no full reset for the missing one
    r.run(5000);
    CHECK(r.sim.resets == 2 && r.cogs[1]->addressed());
    r.sim.cogs[2].plugged = true;
    r.run(31000);
    CHECK(!r.chain.fault() && r.cogs[3]->address() == 0x13);
}

static void hungCogIsFreedByFullReset()
{
    Rig r(3, 3);
    r.run(1000);
    r.sim.cogs[0].hung = true;
    r.sim.glitches = 0;
    // A hung cog still holds the next one up, so only its own traffic shows it.
    r.cogs[0]->fail();
    r.run(2000);
    CHECK(r.sim.resets == 2 && !r.chain.fault() && r.cogs[0]->restores == 2);
}

static void missingAtStartAndWrongDevice()
{
    Rig a(3, 1);
    a.run(1000);
    CHECK(a.chain.fault() && a.chain.detail() == "cog 1: offline" && a.sim.resets == 1);

    Rig n(2, 0);
    n.run(40000);
    CHECK(n.chain.detail() == "cog 0: offline" && n.sim.resets == 2);

    Rig w(3, 3);
    w.sim.cogs[1].id = 0xde02;
    w.run(1000);
    CHECK(w.chain.detail() == "cog 1: wrong device");
    CHECK(w.cogs[1]->restores == 0 && w.cogs[2]->restores == 1);
}

static void everyKnownVersionWorks()
{
    Rig r(4, 4);
    r.sim.cogs[1].version = 2;
    r.sim.cogs[2].version = 3; // newer than the component
    r.run(1000);
    CHECK(r.cogs[0]->registers->ledState == 5 && r.cogs[1]->registers->ledState == 17);
    CHECK(r.cogs[0]->restores == 1 && r.cogs[1]->restores == 1);
    // The unknown one is left alone and reported; the cog after it works.
    CHECK(!r.cogs[2]->addressed() && r.cogs[2]->restores == 0);
    CHECK(r.cogs[3]->address() == 0x13 && r.cogs[3]->restores == 1);
    CHECK(r.chain.fault() && r.chain.detail() == "cog 2: unsupported version 3");

    // Flashed and plugged in again while the controller runs
    r.sim.cogs[2].plugged = false;
    r.run(3000);
    r.sim.cogs[2].version = 2;
    r.sim.cogs[2].plugged = true;
    r.run(31000);
    CHECK(!r.chain.fault() && r.cogs[2]->registers->ledState == 17);
}

static void missedAcknowledgeAtStart()
{
    Rig r(2, 2);
    r.run(1000);
    // Pretend the controller never learned that cog 1 took its address.
    Rig s(2, 1);
    s.run(1000);
    s.sim.cogs.push_back(SimCog());
    s.sim.settle();
    s.sim.cogs[1].address = 0x11;
    s.run(31000);
    CHECK(!s.chain.fault());
}

static void reservedAddressesAreSkipped()
{
    Rig r(4, 4, {0x76, 0x12, 0x10, 0x11}); // other devices, in any order
    r.run(1000);
    CHECK(!r.chain.fault());
    for (int i = 0; i < 4; ++i) CHECK(r.sim.cogs[i].address == 0x13 + i && r.cogs[i]->address() == 0x13 + i);
    r.sim.brownout(1);
    r.run(2000);
    CHECK(!r.chain.fault() && r.chain.resetsLastHour() == 1);
    for (int i = 0; i < 4; ++i) CHECK(r.sim.cogs[i].address == 0x13 + i);

    Rig gap(3, 3, {0x11});
    gap.run(1000);
    CHECK(gap.cogs[0]->address() == 0x10 && gap.cogs[1]->address() == 0x12 && gap.cogs[2]->address() == 0x13);
}

int main()
{
#define RUN(t) printf(#t "\n"); t()
    RUN(startup);
    RUN(oneResetRecoversWithoutFault);
    RUN(glitchIsNotAReset);
    RUN(unstableAtThresholdAndClears);
    RUN(resetLoopIsHeldThenReleased);
    RUN(unpluggedGoesOfflineAndComesBack);
    RUN(hungCogIsFreedByFullReset);
    RUN(missingAtStartAndWrongDevice);
    RUN(everyKnownVersionWorks);
    RUN(missedAcknowledgeAtStart);
    RUN(reservedAddressesAreSkipped);
    printf("all passed\n");
}
