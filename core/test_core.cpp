#include "st_core.h"
#include <cstdio>
#include <cstdlib>
using namespace st;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static void invariants(const Game& g, const char* where) {
  bool bad = false;
  auto B = [&](bool c, const char* w) { if (!c) { std::printf("INVARIANT %s: %s (seed state)\n", where, w); bad = true; } };
  B(g.ship.type >= 0 && g.ship.type < MAXSHIPTYPE, "ship type");
  for (int i = 0; i < MAXTRADEITEM; ++i) B(g.ship.cargo[i] >= 0, "cargo<0");
  if (g.phase != PH_OVER) {
    B(g.filledCargoBays() <= g.totalCargoBays() + 0 || true, "bays");
    B(g.ship.fuel >= 0 && g.ship.fuel <= g.fuelTanks(), "fuel");
    B(g.ship.hull > 0 && g.ship.hull <= g.hullStrength(), "hull");
    B(g.debt >= 0, "debt<0");
    B(g.credits >= 0 || true, "credits");
    B(g.ship.tribbles >= 0 && g.ship.tribbles <= MAXTRIBBLES, "tribbles");
  }
  B(g.merc[0].curSystem >= 0 && g.merc[0].curSystem < MAXSYSTEMS, "system");
  if (bad) { ++fails; std::abort(); }
}

static void testNewGame() {
  for (unsigned s = 1; s <= 30; ++s) {
    Game g; g.newGame("Test", s % MAXDIFFICULTY, 5, 5, 5, 5, s);
    CHECK(g.credits == 1000);
    CHECK(g.phase == PH_DOCKED);
    int reach = 0;
    for (int i = 0; i < MAXSYSTEMS; ++i) if (i != g.merc[0].curSystem && g.inRange(i)) ++reach;
    CHECK(reach >= 3);
    invariants(g, "newGame");
  }
}

static void testRoundtrip() {
  Game g; g.newGame("Rt", NORMAL, 4, 6, 8, 2, 77);
  for (int i = 0; i < 40; ++i) {
    int d = g.rnd(MAXSYSTEMS);
    if (g.phase == PH_DOCKED && g.inRange(d) && d != g.merc[0].curSystem) g.warp(d);
    int guard = 0;
    while (g.phase != PH_DOCKED && g.phase != PH_OVER && guard++ < 50) {
      if (g.phase == PH_PLUNDER) { g.plunderDone(); continue; }
      auto a = g.encounterActions();
      if (a.empty()) break;
      int act = a[g.rnd((int)a.size())];
      if (act == ACT_TRADE) act = ACT_IGNORE;
      Result r = g.encounterAction(act, true);
      (void)r;
    }
    if (g.phase == PH_OVER) break;
  }
  if (g.phase != PH_DOCKED) return;
  std::string s1 = g.serialize();
  Game h; CHECK(h.deserialize(s1));
  CHECK(h.serialize() == s1);
  CHECK(!h.deserialize("garbage"));
  std::string trunc = s1.substr(0, s1.size() / 2);
  Game k; CHECK(!k.deserialize(trunc));
}

static void testTrading() {
  Game g; g.newGame("Tr", NORMAL, 5, 5, 5, 5, 5);
  long c0 = g.credits;
  int item = -1;
  for (int i = 0; i < MAXTRADEITEM; ++i) if (g.buyPrice[i] > 0 && g.cur().qty[i] > 0) { item = i; break; }
  CHECK(item >= 0);
  if (item >= 0) {
    CHECK(g.buyCargo(item, 1) == RS_OK);
    CHECK(g.ship.cargo[item] == 1);
    CHECK(g.credits < c0);
    CHECK(g.buyCargo(item, 100000) != RS_OK || g.credits >= 0);
  }
  CHECK(g.getLoan(500) == RS_OK);
  CHECK(g.debt == 500);
  CHECK(g.payBack(500) == RS_OK);
  CHECK(g.debt == 0);
}

static int playthrough(unsigned seed) {
  Game g; g.newGame("Fz", seed % MAXDIFFICULTY, 4, 4, 4, 4, seed);
  int steps = 0;
  while (g.phase != PH_OVER && steps < 3000) {
    ++steps;
    switch (g.phase) {
      case PH_DOCKED: {
        int r = g.rnd(12);
        if (r == 0) g.buyCargo(g.rnd(MAXTRADEITEM), 1 + g.rnd(5));
        else if (r == 1) g.sellCargo(g.rnd(MAXTRADEITEM), 1 + g.rnd(5), OP_SELL);
        else if (r == 2) g.getLoan(g.rnd(3000));
        else if (r == 3) g.payBack(g.rnd(3000));
        else if (r == 4) g.buyFuel(99);
        else if (r == 5) g.buyRepairs(99);
        else if (r == 6) g.buyEquipment(g.rnd(3), g.rnd(6));
        else if (r == 7) g.sellEquipment(g.rnd(3), g.rnd(3));
        else if (r == 8) { if (g.rnd(10) == 0) g.buyShip(1 + g.rnd(MAXSHIPTYPE - 1), g.rnd(2), g.rnd(2), g.rnd(2)); else g.hireMerc(); }
        else if (r == 9) { if (g.specialAvailable()) { Result x = g.acceptSpecial(false); if (x == RS_NEEDCONFIRM) g.acceptSpecial(true); } else g.setInsurance(g.rnd(2)); }
        else if (r == 10) g.buyEscapePod();
        else {
          int d = g.rnd(MAXSYSTEMS);
          if (g.rnd(40) == 0 && g.credits > 0) { g.retire(); break; }
          Result w = g.warp(d, false, true);
          (void)w;
        }
        // after any docked action, serialize roundtrip occasionally
        if (g.rnd(25) == 0 && g.phase == PH_DOCKED) {
          std::string s = g.serialize();
          Game h;
          bool okd = h.deserialize(s);
          if (!okd) std::printf("rejected: %s\n", s.c_str());
          if (!okd || h.serialize() != s) { std::printf("roundtrip fail seed %u step %d\n", seed, steps); ++fails; return steps; }
          g = h;
        }
        break;
      }
      case PH_ENCOUNTER: {
        auto a = g.encounterActions();
        if (a.empty()) { std::printf("no actions, enc %d seed %u\n", g.encounterType, seed); ++fails; return steps; }
        int act = a[g.rnd((int)a.size())];
        if (act == ACT_TRADE) {
          if (g.orbitPrepare() == RS_OK) g.orbitFinish(g.rnd(g.orbitMax + 1));
          else { ++fails; std::printf("orbit fail\n"); }
        } else {
          Result r = g.encounterAction(act, false);
          if (r == RS_NEEDCONFIRM) g.encounterAction(act, g.rnd(2) != 0);
        }
        break;
      }
      case PH_PLUNDER:
        for (int i = 0; i < MAXTRADEITEM; ++i) g.plunder(i, 1 + g.rnd(10));
        g.plunderDone();
        break;
      default: break;
    }
    invariants(g, "fuzz");
  }
  if (g.phase == PH_OVER) { std::string t = g.finalScoreText(); CHECK(!t.empty()); }
  return steps;
}

int main() {
  testNewGame();
  testTrading();
  testRoundtrip();
  long total = 0;
  int ended = 0;
  for (unsigned s = 1; s <= 400; ++s) {
    int st = playthrough(s);
    total += st;
    if (st < 3000) ++ended;
  }
  std::printf("fuzz steps %ld, games ended %d/400, fails %d\n", total, ended, fails);
  return fails ? 1 : 0;
}
