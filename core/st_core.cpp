// Space Trader core: state, queries and docked actions.
// Rules ported from Space Trader 1.2.2 (Copyright (C) 2000-2002 Pieter Spronck, GPL v2 or later).
#include "st_core.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sstream>

namespace st {

static inline long lmin(long a, long b) { return a < b ? a : b; }
static inline long lmax(long a, long b) { return a > b ? a : b; }
static std::string num(long v) { char b[32]; std::snprintf(b, sizeof b, "%ld", v); return b; }

Game::Game() {
  rng = 12345u;
  phase = PH_DOCKED;
  endStatus = KILLED;
  newGame("Jameson", NORMAL, 5, 5, 5, 5, 1u);
}

int Game::rnd(int a) {
  rng ^= rng << 13;
  rng ^= rng >> 17;
  rng ^= rng << 5;
  if (a <= 0) return 0;
  return (int)(rng % (unsigned)a);
}

// ---------------------------------------------------------------- skills
int Game::adaptDifficulty(int lvl) const {
  if (difficulty == BEGINNER || difficulty == EASY) return lvl + 1;
  if (difficulty == IMPOSSIBLE) return lmax(1, lvl - 1);
  return lvl;
}
bool Game::hasGadget(const Ship& s, int g) const {
  for (int i = 0; i < MAXGADGET; ++i) if (s.gadget[i] >= 0 && s.gadget[i] == g) return true;
  return false;
}
bool Game::hasShield(const Ship& s, int g) const {
  for (int i = 0; i < MAXSHIELD; ++i) if (s.shield[i] >= 0 && s.shield[i] == g) return true;
  return false;
}
bool Game::hasWeapon(const Ship& s, int g, bool exact) const {
  for (int i = 0; i < MAXWEAPON; ++i) {
    if (s.weapon[i] < 0) continue;
    if (s.weapon[i] == g || (s.weapon[i] > g && !exact)) return true;
  }
  return false;
}
int Game::pilotSkill(const Ship& s) const {
  int m = merc[s.crew[0]].pilot;
  for (int i = 1; i < MAXCREW; ++i) {
    if (s.crew[i] < 0) break;
    if (merc[s.crew[i]].pilot > m) m = merc[s.crew[i]].pilot;
  }
  if (hasGadget(s, NAVIGATINGSYSTEM)) m += 3;
  if (hasGadget(s, CLOAKINGDEVICE)) m += 2;
  return adaptDifficulty(m);
}
int Game::fighterSkill(const Ship& s) const {
  int m = merc[s.crew[0]].fighter;
  for (int i = 1; i < MAXCREW; ++i) {
    if (s.crew[i] < 0) break;
    if (merc[s.crew[i]].fighter > m) m = merc[s.crew[i]].fighter;
  }
  if (hasGadget(s, TARGETINGSYSTEM)) m += 3;
  return adaptDifficulty(m);
}
int Game::traderSkill(const Ship& s) const {
  int m = merc[s.crew[0]].trader;
  for (int i = 1; i < MAXCREW; ++i) {
    if (s.crew[i] < 0) break;
    if (merc[s.crew[i]].trader > m) m = merc[s.crew[i]].trader;
  }
  if (jarekStatus >= 2) ++m;
  return adaptDifficulty(m);
}
int Game::engineerSkill(const Ship& s) const {
  int m = merc[s.crew[0]].engineer;
  for (int i = 1; i < MAXCREW; ++i) {
    if (s.crew[i] < 0) break;
    if (merc[s.crew[i]].engineer > m) m = merc[s.crew[i]].engineer;
  }
  if (hasGadget(s, AUTOREPAIRSYSTEM)) m += 3;
  return adaptDifficulty(m);
}
int Game::randomSkill() { return 1 + rnd(5) + rnd(6); }

int Game::nthLowestSkill(const Ship& s, int n) const {
  int i = 0, lower = 1, ret = 0;
  const Crew& c = merc[s.crew[0]];
  while (i <= MAXSKILL + 3) {
    if (c.pilot == i) { if (lower == n) return SKILL_PILOT; lower++; }
    if (c.fighter == i) { if (lower == n) return SKILL_FIGHTER; lower++; }
    if (c.trader == i) { if (lower == n) return SKILL_TRADER; lower++; }
    if (c.engineer == i) { if (lower == n) return SKILL_ENGINEER; lower++; }
    i++;
  }
  return ret;
}

void Game::increaseRandomSkill() {
  Crew& c = merc[0];
  if (c.pilot >= MAXSKILL && c.trader >= MAXSKILL && c.fighter >= MAXSKILL && c.engineer >= MAXSKILL) return;
  int old = traderSkill(ship), d;
  for (;;) {
    d = rnd(4);
    if ((d == 0 && c.pilot < MAXSKILL) || (d == 1 && c.fighter < MAXSKILL) ||
        (d == 2 && c.trader < MAXSKILL) || (d == 3 && c.engineer < MAXSKILL)) break;
  }
  if (d == 0) c.pilot += 1;
  else if (d == 1) c.fighter += 1;
  else if (d == 2) { c.trader += 1; if (old != traderSkill(ship)) recalcBuyPrices(c.curSystem); }
  else c.engineer += 1;
}

void Game::decreaseRandomSkill(int amount) {
  Crew& c = merc[0];
  if (c.pilot >= MAXSKILL && c.trader >= MAXSKILL && c.fighter >= MAXSKILL && c.engineer >= MAXSKILL) return;
  // guard against an endless loop when no skill is high enough
  if (!(c.pilot > amount || c.fighter > amount || c.trader > amount || c.engineer > amount)) return;
  int old = traderSkill(ship), d;
  for (;;) {
    d = rnd(4);
    if ((d == 0 && c.pilot > amount) || (d == 1 && c.fighter > amount) ||
        (d == 2 && c.trader > amount) || (d == 3 && c.engineer > amount)) break;
  }
  if (d == 0) c.pilot -= amount;
  else if (d == 1) c.fighter -= amount;
  else if (d == 2) { c.trader -= amount; if (old != traderSkill(ship)) recalcBuyPrices(c.curSystem); }
  else c.engineer -= amount;
}

void Game::tonicTweakRandomSkill() {
  Crew& c = merc[0];
  int p = c.pilot, f = c.fighter, t = c.trader, e = c.engineer;
  if (difficulty < HARD) {
    int guard = 0;
    while (p == c.pilot && f == c.fighter && t == c.trader && e == c.engineer && guard++ < 200) {
      increaseRandomSkill();
      decreaseRandomSkill(1);
    }
  } else {
    increaseRandomSkill();
    increaseRandomSkill();
    decreaseRandomSkill(3);
  }
}

// ---------------------------------------------------------------- ship / money queries
int Game::totalCargoBays() const {
  int bays = Shiptype[ship.type].cargoBays;
  for (int i = 0; i < MAXGADGET; ++i) if (ship.gadget[i] == EXTRABAYS) bays += 5;
  if (japoriDiseaseStatus == 1) bays -= 10;
  if (reactorStatus > 0 && reactorStatus < 21) bays -= (5 + 10 - (reactorStatus - 1) / 2);
  return bays;
}
int Game::filledCargoBays() const {
  int sum = 0;
  for (int i = 0; i < MAXTRADEITEM; ++i) sum += ship.cargo[i];
  return sum;
}
long Game::hullStrength() const {
  return scarabStatus == 3 ? Shiptype[ship.type].hull + 50 : Shiptype[ship.type].hull;
}
int Game::fuelTanks() const { return hasGadget(ship, FUELCOMPACTOR) ? 18 : Shiptype[ship.type].fuelTanks; }
int Game::fuel() const { return ship.fuel < fuelTanks() ? ship.fuel : fuelTanks(); }

long Game::enemyShipPrice(const Ship& s) const {
  long p = Shiptype[s.type].price;
  for (int i = 0; i < MAXWEAPON; ++i) if (s.weapon[i] >= 0) p += Weapontype[s.weapon[i]].price;
  for (int i = 0; i < MAXSHIELD; ++i) if (s.shield[i] >= 0) p += Shieldtype[s.shield[i]].price;
  long long v = (long long)p * (2 * pilotSkill(s) + engineerSkill(s) + 3 * fighterSkill(s)) / 60;
  return (long)v;
}
long Game::currentShipPriceWithoutCargo(bool forInsurance) const {
  long p = ((Shiptype[ship.type].price * (ship.tribbles > 0 && !forInsurance ? 1 : 3)) / 4)
           - (hullStrength() - ship.hull) * Shiptype[ship.type].repairCosts
           - (Shiptype[ship.type].fuelTanks - fuel()) * Shiptype[ship.type].costOfFuel;
  for (int i = 0; i < MAXWEAPON; ++i) if (ship.weapon[i] >= 0) p += sellBase(ship.weapon[i], Weapontype[ship.weapon[i]].price);
  for (int i = 0; i < MAXSHIELD; ++i) if (ship.shield[i] >= 0) p += sellBase(ship.shield[i], Shieldtype[ship.shield[i]].price);
  for (int i = 0; i < MAXGADGET; ++i) if (ship.gadget[i] >= 0) p += sellBase(ship.gadget[i], Gadgettype[ship.gadget[i]].price);
  return p;
}
long Game::currentShipPrice(bool forInsurance) const {
  long p = currentShipPriceWithoutCargo(forInsurance);
  for (int i = 0; i < MAXTRADEITEM; ++i) p += buyingPrice[i];
  return p;
}
long Game::currentWorth() const {
  return currentShipPrice(false) + credits - debt + (moonBought ? COSTMOON : 0);
}
long Game::insuranceMoney() const {
  if (!insurance) return 0;
  return lmax(1, (((currentShipPriceWithoutCargo(true) * 5) / 2000) * (100 - lmin(noClaim, 90)) / 100));
}
int Game::mercHirePrice(int a) const {
  if (a < 0 || (a >= MAXCREWMEMBER && wildStatus == 2)) return 0;
  return (merc[a].pilot + merc[a].fighter + merc[a].trader + merc[a].engineer) * 3;
}
long Game::mercenaryMoney() const {
  long t = 0;
  for (int i = 1; i < MAXCREW; ++i) if (ship.crew[i] >= 0) t += mercHirePrice(ship.crew[i]);
  return t;
}
bool Game::wormholeExists(int a, int b) const {
  int i = 0;
  while (i < MAXWORMHOLE) { if (wormhole[i] == a) break; ++i; }
  if (i < MAXWORMHOLE) {
    if (b < 0) return true;
    if (i < MAXWORMHOLE - 1) { if (wormhole[i + 1] == b) return true; }
    else if (wormhole[0] == b) return true;
  }
  return false;
}
long Game::wormholeTax(int a, int b) const {
  return wormholeExists(a, b) ? Shiptype[ship.type].costOfFuel * 25L : 0L;
}
long Game::toSpend() const {
  if (!reserveMoney) return credits;
  return lmax(0, credits - mercenaryMoney() - insuranceMoney());
}
long Game::maxLoan() const {
  return policeRecordScore >= CLEANSCORE ? lmin(25000L, lmax(1000L, ((currentWorth() / 10L) / 500L) * 500L)) : 500L;
}
long Game::sqrDistance(int a, int b) const {
  long dx = sys[a].x - sys[b].x, dy = sys[a].y - sys[b].y;
  return dx * dx + dy * dy;
}
long Game::realDistance(int a, int b) const {
  long v = sqrDistance(a, b), i = 0;
  while (i * i < v) ++i;
  if (i > 0 && (i * i - v) > (v - (i - 1) * (i - 1))) --i;
  return i;
}
bool Game::inRange(int dest) const {
  if (dest == merc[0].curSystem) return false;
  if (wormholeExists(merc[0].curSystem, dest)) return true;
  long d = realDistance(merc[0].curSystem, dest);
  return d > 0 && d <= fuel();
}
long Game::warpCosts(int dest) const {
  return insuranceMoney() + mercenaryMoney() + (debt > 0 ? lmax(debt / 10, 1) : 0) +
         wormholeTax(merc[0].curSystem, dest);
}
int Game::nextSystemWithinRange(int current, bool back) const {
  int i = current;
  back ? --i : ++i;
  while (true) {
    if (i < 0) i = MAXSYSTEMS - 1;
    else if (i >= MAXSYSTEMS) i = 0;
    if (i == current) break;
    if (wormholeExists(merc[0].curSystem, i)) return i;
    long d = realDistance(merc[0].curSystem, i);
    if (d <= fuel() && d > 0) return i;
    back ? --i : ++i;
  }
  return -1;
}
int Game::availableQuarters() const {
  return Shiptype[ship.type].crewQuarters - (jarekStatus == 1 ? 1 : 0) - (wildStatus == 1 ? 1 : 0);
}
int Game::mercForHire() const {
  for (int i = 1; i < MAXCREWMEMBER; ++i) {
    if (i == ship.crew[1] || i == ship.crew[2]) continue;
    if (merc[i].curSystem == merc[0].curSystem) return i;
  }
  return -1;
}
long Game::score(int es, int daysPlayed, long worth, int level) const {
  long long w = worth < 1000000 ? worth : 1000000LL + ((worth - 1000000LL) / 10);
  if (es == KILLED) return (long)((level + 1LL) * ((w * 90) / 50000));
  if (es == RETIRED) return (long)((level + 1LL) * ((w * 95) / 50000));
  long long d = ((level + 1LL) * 100) - daysPlayed;
  if (d < 0) d = 0;
  return (long)((level + 1LL) * ((w + (d * 1000)) / 500));
}
long Game::bounty(const Ship& s) const {
  long b = enemyShipPrice(s);
  b /= 200;
  b /= 25;
  b *= 25;
  if (b <= 0) b = 25;
  if (b > 2500) b = 2500;
  return b;
}
long Game::standardPrice(int good, int size, int tech, int gov, int resources) const {
  if ((good == NARCOTICS && !Politics[gov].drugsOK) || (good == FIREARMS && !Politics[gov].firearmsOK)) return 0;
  long price = Tradeitem[good].priceLowTech + (tech * (long)Tradeitem[good].priceInc);
  if (Politics[gov].wanted == good) price = (price * 4) / 3;
  price = (price * (100 - (2 * Politics[gov].strengthTraders))) / 100;
  price = (price * (100 - size)) / 100;
  if (resources > 0) {
    if (Tradeitem[good].cheapResource >= 0 && resources == Tradeitem[good].cheapResource) price = (price * 3) / 4;
    if (Tradeitem[good].expensiveResource >= 0 && resources == Tradeitem[good].expensiveResource) price = (price * 4) / 3;
  }
  if (tech < Tradeitem[good].techUsage) return 0;
  if (price < 0) return 0;
  return price;
}

// ---------------------------------------------------------------- prices
void Game::recalcBuyPrices(int id) {
  for (int i = 0; i < MAXTRADEITEM; ++i) {
    if (sys[id].tech < Tradeitem[i].techProduction) buyPrice[i] = 0;
    else if ((i == NARCOTICS && !Politics[sys[id].politics].drugsOK) ||
             (i == FIREARMS && !Politics[sys[id].politics].firearmsOK)) buyPrice[i] = 0;
    else {
      if (policeRecordScore < DUBIOUSSCORE) buyPrice[i] = (sellPrice[i] * 100) / 90;
      else buyPrice[i] = sellPrice[i];
      buyPrice[i] = (buyPrice[i] * (103 + (MAXSKILL - traderSkill(ship))) / 100);
      if (buyPrice[i] <= sellPrice[i]) buyPrice[i] = sellPrice[i] + 1;
    }
  }
}
void Game::recalcSellPrices() {
  for (int i = 0; i < MAXTRADEITEM; ++i) sellPrice[i] = (sellPrice[i] * 100) / 90;
}
void Game::determinePrices(int id) {
  for (int i = 0; i < MAXTRADEITEM; ++i) {
    buyPrice[i] = standardPrice(i, sys[id].size, sys[id].tech, sys[id].politics, sys[id].resources);
    if (buyPrice[i] <= 0) { buyPrice[i] = 0; sellPrice[i] = 0; continue; }
    if (Tradeitem[i].doublePriceStatus >= 0 && sys[id].status == Tradeitem[i].doublePriceStatus)
      buyPrice[i] = (buyPrice[i] * 3) >> 1;
    buyPrice[i] = buyPrice[i] + rnd(Tradeitem[i].variance) - rnd(Tradeitem[i].variance);
    if (buyPrice[i] <= 0) { buyPrice[i] = 0; sellPrice[i] = 0; continue; }
    sellPrice[i] = buyPrice[i];
    if (policeRecordScore < DUBIOUSSCORE) sellPrice[i] = (sellPrice[i] * 90) / 100;
  }
  recalcBuyPrices(id);
}
void Game::initializeTradeitems(int idx) {
  System& s = sys[idx];
  for (int i = 0; i < MAXTRADEITEM; ++i) {
    if ((i == NARCOTICS && !Politics[s.politics].drugsOK) || (i == FIREARMS && !Politics[s.politics].firearmsOK) ||
        s.tech < Tradeitem[i].techProduction) { s.qty[i] = 0; continue; }
    // note: the original indexed the size by the item number (a bug); the system size is meant
    s.qty[i] = ((9 + rnd(5)) - std::abs(Tradeitem[i].techTopProduction - s.tech)) * (1 + s.size);
    if (i == ROBOTS || i == NARCOTICS) s.qty[i] = ((s.qty[i] * (5 - difficulty)) / (6 - difficulty)) + 1;
    if (Tradeitem[i].cheapResource >= 0 && s.resources == Tradeitem[i].cheapResource) s.qty[i] = (s.qty[i] * 4) / 3;
    if (Tradeitem[i].expensiveResource >= 0 && s.resources == Tradeitem[i].expensiveResource) s.qty[i] = (s.qty[i] * 3) >> 2;
    if (Tradeitem[i].doublePriceStatus >= 0 && s.status == Tradeitem[i].doublePriceStatus) s.qty[i] = s.qty[i] / 5;
    s.qty[i] = s.qty[i] - rnd(10) + rnd(10);
    if (s.qty[i] < 0) s.qty[i] = 0;
  }
}

// ---------------------------------------------------------------- trading
Result Game::buyCargo(int item, int amount) {
  if (item < 0 || item >= MAXTRADEITEM || amount <= 0) return RS_FAIL;
  if (debt > DEBTTOOLARGE) { say("You can't buy goods while your debt is above 100,000 cr."); return RS_FAIL; }
  if (cur().qty[item] <= 0 || buyPrice[item] <= 0) { say("None of that is for sale here."); return RS_FAIL; }
  if (totalCargoBays() - filledCargoBays() - leaveEmpty <= 0) { say("Your cargo bays are full."); return RS_FAIL; }
  if (toSpend() < buyPrice[item]) { say("You can't afford any."); return RS_FAIL; }
  long n = lmin(amount, cur().qty[item]);
  n = lmin(n, totalCargoBays() - filledCargoBays() - leaveEmpty);
  n = lmin(n, toSpend() / buyPrice[item]);
  ship.cargo[item] += (int)n;
  credits -= n * buyPrice[item];
  buyingPrice[item] += n * buyPrice[item];
  cur().qty[item] -= (int)n;
  return RS_OK;
}

Result Game::sellCargo(int item, int amount, int op) {
  if (item < 0 || item >= MAXTRADEITEM || amount <= 0) return RS_FAIL;
  if (ship.cargo[item] <= 0) { say(op == OP_SELL ? "You have none to sell." : "You have none to dump."); return RS_FAIL; }
  if (sellPrice[item] <= 0 && op == OP_SELL) { say("Nobody here is interested in that."); return RS_FAIL; }
  if (op == OP_JETTISON && policeRecordScore > DUBIOUSSCORE && !litterWarning) {
    litterWarning = true;
    confirmText = "Space litterers will be punished. Jettison anyway?";
    return RS_NEEDCONFIRM;
  }
  long n = lmin(amount, ship.cargo[item]);
  if (op == OP_DUMP) n = lmin(n, toSpend() / (5 * (difficulty + 1)));
  if (n <= 0) { say("You can't afford the disposal fee."); return RS_FAIL; }
  buyingPrice[item] = (buyingPrice[item] * (ship.cargo[item] - n)) / ship.cargo[item];
  ship.cargo[item] -= (int)n;
  if (op == OP_SELL) credits += n * sellPrice[item];
  if (op == OP_DUMP) credits -= n * 5 * (difficulty + 1);
  if (op == OP_JETTISON && rnd(10) < difficulty + 1) {
    if (policeRecordScore > DUBIOUSSCORE) policeRecordScore = DUBIOUSSCORE; else --policeRecordScore;
    addNews(CAUGHTLITTERING);
  }
  return RS_OK;
}

Result Game::buyFuel(long amount) {
  long maxFuel = (long)(fuelTanks() - fuel()) * Shiptype[ship.type].costOfFuel;
  if (amount > maxFuel) amount = maxFuel;
  if (amount > credits) amount = credits;
  if (amount <= 0) return RS_FAIL;
  long parsecs = amount / Shiptype[ship.type].costOfFuel;
  ship.fuel += (int)parsecs;
  credits -= parsecs * Shiptype[ship.type].costOfFuel;
  return parsecs > 0 ? RS_OK : RS_FAIL;
}

Result Game::buyRepairs(long amount) {
  long maxRep = (hullStrength() - ship.hull) * Shiptype[ship.type].repairCosts;
  if (amount > maxRep) amount = maxRep;
  if (amount > credits) amount = credits;
  if (amount <= 0) return RS_FAIL;
  long pct = amount / Shiptype[ship.type].repairCosts;
  ship.hull += pct;
  credits -= pct * Shiptype[ship.type].repairCosts;
  return pct > 0 ? RS_OK : RS_FAIL;
}

Result Game::buyEscapePod() {
  if (escapePod) { say("You already have an escape pod."); return RS_FAIL; }
  if (credits < 2000) { say("You can't afford an escape pod (2,000 cr.)."); return RS_FAIL; }
  credits -= 2000;
  escapePod = true;
  return RS_OK;
}

long Game::equipPrice(int kind, int idx) const {
  const System& s = sys[merc[0].curSystem];
  long base; int tech;
  if (kind == EQ_WEAPON) { if (idx < 0 || idx >= 3) return 0; base = Weapontype[idx].price; tech = Weapontype[idx].tech; }
  else if (kind == EQ_SHIELD) { if (idx < 0 || idx >= 2) return 0; base = Shieldtype[idx].price; tech = Shieldtype[idx].tech; }
  else { if (idx < 0 || idx >= 5) return 0; base = Gadgettype[idx].price; tech = Gadgettype[idx].tech; }
  return tech > s.tech ? 0 : (base * (100 - traderSkill(ship))) / 100;
}
long Game::equipSellPrice(int kind, int slot) const {
  if (kind == EQ_WEAPON) return ship.weapon[slot] >= 0 ? sellBase(ship.weapon[slot], Weapontype[ship.weapon[slot]].price) : 0;
  if (kind == EQ_SHIELD) return ship.shield[slot] >= 0 ? sellBase(ship.shield[slot], Shieldtype[ship.shield[slot]].price) : 0;
  return ship.gadget[slot] >= 0 ? sellBase(ship.gadget[slot], Gadgettype[ship.gadget[slot]].price) : 0;
}
int Game::firstEmptySlot(int slots, const int* item) const {
  for (int j = 0; j < slots; ++j) if (item[j] < 0) return j;
  return -1;
}

Result Game::buyEquipment(int kind, int idx) {
  long price = equipPrice(kind, idx);
  int slots = kind == EQ_WEAPON ? Shiptype[ship.type].weaponSlots :
              kind == EQ_SHIELD ? Shiptype[ship.type].shieldSlots : Shiptype[ship.type].gadgetSlots;
  int* arr = kind == EQ_WEAPON ? ship.weapon : kind == EQ_SHIELD ? ship.shield : ship.gadget;
  if (kind == EQ_GADGET && idx != EXTRABAYS && hasGadget(ship, idx)) { say("You can only install one of those."); return RS_FAIL; }
  int slot = firstEmptySlot(slots, arr);
  if (price <= 0) { say("That isn't sold here."); return RS_FAIL; }
  if (debt > 0) { say("You can't buy equipment while you're in debt."); return RS_FAIL; }
  if (price > toSpend()) { say("You can't afford that."); return RS_FAIL; }
  if (slot < 0) { say("You have no free slot for that."); return RS_FAIL; }
  arr[slot] = idx;
  if (kind == EQ_SHIELD) ship.shieldStrength[slot] = Shieldtype[idx].power;
  credits -= price;
  return RS_OK;
}

Result Game::sellEquipment(int kind, int slot) {
  if (slot < 0 || slot >= 3) return RS_FAIL;
  if (kind == EQ_WEAPON) {
    if (ship.weapon[slot] < 0) return RS_FAIL;
    credits += equipSellPrice(kind, slot);
    for (int i = slot + 1; i < MAXWEAPON; ++i) ship.weapon[i - 1] = ship.weapon[i];
    ship.weapon[MAXWEAPON - 1] = -1;
  } else if (kind == EQ_SHIELD) {
    if (ship.shield[slot] < 0) return RS_FAIL;
    credits += equipSellPrice(kind, slot);
    for (int i = slot + 1; i < MAXSHIELD; ++i) { ship.shield[i - 1] = ship.shield[i]; ship.shieldStrength[i - 1] = ship.shieldStrength[i]; }
    ship.shield[MAXSHIELD - 1] = -1;
    ship.shieldStrength[MAXSHIELD - 1] = 0;
  } else {
    if (ship.gadget[slot] < 0) return RS_FAIL;
    if (ship.gadget[slot] == EXTRABAYS && filledCargoBays() > totalCargoBays() - 5) {
      say("Your cargo bays are too full to sell the extra bays."); return RS_FAIL;
    }
    credits += equipSellPrice(kind, slot);
    for (int i = slot + 1; i < MAXGADGET; ++i) ship.gadget[i - 1] = ship.gadget[i];
    ship.gadget[MAXGADGET - 1] = -1;
  }
  return RS_OK;
}

// ---------------------------------------------------------------- ships
void Game::createShip(int idx) {
  ship.type = idx;
  for (int i = 0; i < MAXWEAPON; ++i) ship.weapon[i] = -1;
  for (int i = 0; i < MAXSHIELD; ++i) { ship.shield[i] = -1; ship.shieldStrength[i] = 0; }
  for (int i = 0; i < MAXGADGET; ++i) ship.gadget[i] = -1;
  for (int i = 0; i < MAXTRADEITEM; ++i) { ship.cargo[i] = 0; buyingPrice[i] = 0; }
  ship.fuel = fuelTanks();
  ship.hull = Shiptype[ship.type].hull;
}
void Game::createFlea() {
  createShip(0);
  for (int i = 1; i < MAXCREW; ++i) ship.crew[i] = -1;
  escapePod = false;
  insurance = false;
  noClaim = 0;
}
void Game::determineShipPrices() {
  for (int i = 0; i < MAXSHIPTYPE; ++i) {
    if (Shiptype[i].minTech <= cur().tech) {
      shipPrice[i] = (Shiptype[i].price * (100 - traderSkill(ship))) / 100 - currentShipPrice(false);
      if (shipPrice[i] == 0) shipPrice[i] = 1;
    } else shipPrice[i] = 0;
  }
}

Result Game::buyShip(int idx, bool tLightning, bool tCompactor, bool tMorgan) {
  if (idx < 0 || idx >= MAXSHIPTYPE) return RS_FAIL;
  determineShipPrices();
  const ShipTypeInfo& ns = Shiptype[idx];
  int crewCount = 0;
  for (int i = 0; i < MAXCREW; ++i) if (ship.crew[i] >= 0) ++crewCount;
  if (shipPrice[idx] == 0) { say("That ship is not available here."); return RS_FAIL; }
  if (shipPrice[idx] > 0 && debt > 0) { say("You can't buy a ship while you're in debt."); return RS_FAIL; }
  if (shipPrice[idx] > toSpend()) { say("You can't afford that ship."); return RS_FAIL; }
  if (jarekStatus == 1 && ns.crewQuarters < 2) { say("Ambassador Jarek needs a crew quarter."); return RS_FAIL; }
  if (wildStatus == 1 && ns.crewQuarters < 2) { say("Jonathan Wild needs a crew quarter."); return RS_FAIL; }
  if (reactorStatus > 0 && reactorStatus < 21) { say("You can't trade in your ship while carrying the reactor."); return RS_FAIL; }
  if (crewCount > ns.crewQuarters) { say("That ship has too few crew quarters for your crew."); return RS_FAIL; }
  bool hasL = hasShield(ship, LIGHTNINGSHIELD), hasC = hasGadget(ship, FUELCOMPACTOR),
       hasM = hasWeapon(ship, MORGANLASERWEAPON, true);
  long extra = 0;
  bool addL = false, addC = false, addM = false;
  if (tLightning && hasL && ns.shieldSlots > 0 && shipPrice[idx] + extra + 30000 <= toSpend()) { addL = true; extra += 30000; }
  if (tCompactor && hasC && ns.gadgetSlots > 0 && shipPrice[idx] + extra + 20000 <= toSpend()) { addC = true; extra += 20000; }
  if (tMorgan && hasM && ns.weaponSlots > 0 && shipPrice[idx] + extra + 33333 <= toSpend()) { addM = true; extra += 33333; }
  credits -= shipPrice[idx];
  createShip(idx);
  if (scarabStatus == 3) scarabStatus = 0;
  credits -= extra;
  if (addC) ship.gadget[0] = FUELCOMPACTOR;
  if (addL) { ship.shield[0] = LIGHTNINGSHIELD; ship.shieldStrength[0] = Shieldtype[LIGHTNINGSHIELD].power; }
  if (addM) ship.weapon[0] = MORGANLASERWEAPON;
  ship.tribbles = 0;
  determineShipPrices();
  return RS_OK;
}

// ---------------------------------------------------------------- crew, bank
Result Game::hireMerc() {
  int forHire = mercForHire();
  int oldTrader = traderSkill(ship);
  int firstFree = -1;
  if (ship.crew[1] == -1) firstFree = 1;
  else if (ship.crew[2] == -1) firstFree = 2;
  if (forHire < 0) return RS_FAIL;
  if (firstFree < 0 || availableQuarters() <= firstFree) { say("You have no free crew quarters."); return RS_FAIL; }
  ship.crew[firstFree] = forHire;
  if (oldTrader != traderSkill(ship)) recalcBuyPrices(merc[0].curSystem);
  return RS_OK;
}
Result Game::fireMerc(int slot) {
  int oldTrader = traderSkill(ship);
  if (slot == 1 && ship.crew[1] >= 0) { ship.crew[1] = ship.crew[2]; ship.crew[2] = -1; }
  else if (slot == 2 && ship.crew[2] >= 0) ship.crew[2] = -1;
  else return RS_FAIL;
  if (oldTrader != traderSkill(ship)) recalcBuyPrices(merc[0].curSystem);
  return RS_OK;
}
Result Game::getLoan(long amount) {
  if (debt >= maxLoan()) { say("Your debt is too high to borrow more."); return RS_FAIL; }
  long a = lmin(maxLoan() - debt, amount);
  if (a <= 0) return RS_FAIL;
  credits += a;
  debt += a;
  return RS_OK;
}
Result Game::payBack(long cash) {
  if (debt <= 0) { say("You have no debt."); return RS_FAIL; }
  long a = lmin(debt, cash);
  a = lmin(a, credits);
  if (a <= 0) return RS_FAIL;
  credits -= a;
  debt -= a;
  return RS_OK;
}
Result Game::setInsurance(bool on) {
  if (on) {
    if (!escapePod) { say("You need an escape pod before you can buy insurance."); return RS_FAIL; }
    insurance = true;
  } else {
    insurance = false;
    noClaim = 0;
  }
  return RS_OK;
}
void Game::payInterest() {
  if (debt > 0) {
    long inc = lmax(1, debt / 10);
    if (credits > inc) credits -= inc;
    else { debt += (inc - credits); credits = 0; }
  }
}

// ---------------------------------------------------------------- news
void Game::addNews(int f) { if (news.size() < 4) news.push_back(f); }
void Game::replaceNews(int from, int to) {
  if (from == -1) { addNews(to); return; }
  for (size_t i = 0; i < news.size(); ++i) if (news[i] == from) news[i] = to;
}
int Game::latestNews() const { return news.empty() ? -1 : news.back(); }
bool Game::isNews(int f) const { return std::find(news.begin(), news.end(), f) != news.end(); }

Result Game::buyNewspaper() {
  if (alreadyPaidForNewspaper) return RS_OK;
  if (toSpend() < difficulty + 1) { say("You can't afford a newspaper."); return RS_FAIL; }
  credits -= (difficulty + 1);
  alreadyPaidForNewspaper = true;
  return RS_OK;
}

std::vector<std::string> Game::newspaper() const {
  std::vector<std::string> out;
  const System& s = sys[merc[0].curSystem];
  static const char* const mast[3] = {"The %s Daily", "%s Gazette", "%s Free Press"};
  char b[96];
  std::snprintf(b, sizeof b, mast[(merc[0].curSystem + s.politics) % 3], SolarSystemName[s.nameIndex]);
  out.push_back(b);
  std::vector<int> ev = news;
  if (s.special > -1) {
    int sp = s.special;
    if ((sp == MONSTERKILLED && monsterStatus == 2) || sp == DRAGONFLY || sp == SCARAB ||
        (sp == SCARABDESTROYED && scarabStatus == 2) || (sp == FLYBARATAS && dragonflyStatus == 1) ||
        (sp == FLYMELINA && dragonflyStatus == 2) || (sp == FLYREGULAS && dragonflyStatus == 3) ||
        (sp == DRAGONFLYDESTROYED && dragonflyStatus == 5) || (sp == MEDICINEDELIVERY && japoriDiseaseStatus == 1) ||
        (sp == ARTIFACTDELIVERY && artifactOnBoard) || (sp == JAPORIDISEASE && japoriDiseaseStatus == 0) ||
        (sp == JAREKGETSOUT && jarekStatus == 1) || (sp == WILDGETSOUT && wildStatus == 1) ||
        (sp == GEMULONRESCUED && invasionStatus > 0 && invasionStatus < 8) || sp == ALIENINVASION ||
        (sp == EXPERIMENTSTOPPED && experimentStatus > 0 && experimentStatus < 12) || sp == EXPERIMENTNOTSTOPPED)
      ev.push_back(sp);
  }
  for (size_t i = 0; i < ev.size(); ++i) {
    switch (ev[i]) {
      case MONSTERKILLED: out.push_back("Space monster killed! Hero of Acamar still unknown."); break;
      case DRAGONFLY: out.push_back("Strange Dragonfly ship seen near here. Pilots warned."); break;
      case SCARAB: out.push_back("Scarab warship stolen! Believed to hide near a wormhole."); break;
      case SCARABDESTROYED: out.push_back("Scarab destroyed by unknown pilot. Space Corps relieved."); break;
      case FLYBARATAS: case FLYMELINA: case FLYREGULAS: out.push_back("A weird ship was spotted flying through this region."); break;
      case DRAGONFLYDESTROYED: out.push_back("Dragonfly destroyed! The skies are safe again."); break;
      case MEDICINEDELIVERY: out.push_back("Antidote reaches Japori in time. Disease under control."); break;
      case ARTIFACTDELIVERY: out.push_back("Professor Berger's artifact has arrived; science rejoices."); break;
      case JAPORIDISEASE: out.push_back("A mysterious disease strikes Japori. Medicine urgently needed."); break;
      case JAREKGETSOUT: out.push_back("Ambassador Jarek returns to Devidia, safe and sound."); break;
      case WILDGETSOUT: out.push_back("Jonathan Wild escapes custody and vanishes into Kravat."); break;
      case GEMULONRESCUED: out.push_back("Gemulon warned in time. Invasion repelled."); break;
      case ALIENINVASION: out.push_back("Alien invasion imminent at Gemulon!"); break;
      case EXPERIMENTSTOPPED: out.push_back("Dr. Fehler's experiment stopped just in time."); break;
      case EXPERIMENTNOTSTOPPED: out.push_back("Space-time torn by the Daled experiment. Strange things happen."); break;
      case EXPERIMENTPERFORMED: out.push_back("Scientists warn: dangerous experiment performed at Daled."); break;
      case WILDARRESTED: out.push_back("Jonathan Wild arrested while smuggled aboard a trader."); break;
      case CAUGHTLITTERING: out.push_back("Space littering caught on camera! Perpetrator unknown."); break;
      case ARRIVALVIASINGULARITY: out.push_back("A ship appeared from nowhere through a singularity."); break;
      default: break;
    }
  }
  switch (s.status) {
    case WAR: out.push_back("War rages here. Ore and firearms in demand."); break;
    case PLAGUE: out.push_back("A plague ravages the population. Medicine in demand."); break;
    case DROUGHT: out.push_back("Drought threatens crops. Water prices soar."); break;
    case BOREDOM: out.push_back("Boredom spreads. Games and narcotics in demand."); break;
    case COLD: out.push_back("Cold spell grips the system. Furs in demand."); break;
    case CROPFAILURE: out.push_back("Crop failure raises food prices."); break;
    case LACKOFWORKERS: out.push_back("Worker shortage. Machines and robots wanted."); break;
    default: {
      static const char* const filler[4] = {
        "Local economy stable; trade as usual.", "Government assures citizens all is well.",
        "Traders report quiet lanes in the region.", "Pirate activity unchanged, police say."};
      out.push_back(filler[(days + merc[0].curSystem) % 4]);
    }
  }
  std::snprintf(b, sizeof b, "Police: %s. Pirates: %s. Traders: %s.", ActivityName[Politics[s.politics].strengthPolice],
                ActivityName[Politics[s.politics].strengthPirates], ActivityName[Politics[s.politics].strengthTraders]);
  out.push_back(b);
  return out;
}

// ---------------------------------------------------------------- quests
int Game::openQuests() const {
  int r = 0;
  if (monsterStatus == 1) ++r;
  if (dragonflyStatus >= 1 && dragonflyStatus <= 4) ++r;
  else if (sys[ZALKONSYSTEM].special == INSTALLLIGHTNINGSHIELD) ++r;
  if (japoriDiseaseStatus == 1) ++r;
  if (artifactOnBoard) ++r;
  if (wildStatus == 1) ++r;
  if (jarekStatus == 1) ++r;
  if (invasionStatus >= 1 && invasionStatus < 7) ++r;
  else if (sys[GEMULONSYSTEM].special == GETFUELCOMPACTOR) ++r;
  if (experimentStatus >= 1 && experimentStatus < 11) ++r;
  if (reactorStatus >= 1 && reactorStatus < 21) ++r;
  if (sys[NIXSYSTEM].special == GETSPECIALLASER) ++r;
  if (scarabStatus == 1) ++r;
  if (ship.tribbles > 0) ++r;
  if (moonBought) ++r;
  return r;
}
std::vector<std::string> Game::questLines() const {
  std::vector<std::string> q;
  if (monsterStatus == 1) q.push_back("Kill the space monster at Acamar.");
  if (dragonflyStatus >= 1 && dragonflyStatus <= 4) {
    static const char* const t[4] = {"Baratas", "Melina", "Regulas", "Zalkon"};
    q.push_back(std::string("Follow the Dragonfly to ") + t[dragonflyStatus - 1] + ".");
  } else if (sys[ZALKONSYSTEM].special == INSTALLLIGHTNINGSHIELD) q.push_back("Get your lightning shield at Zalkon.");
  if (japoriDiseaseStatus == 1) q.push_back("Deliver the antidote to Japori.");
  if (artifactOnBoard) {
    std::string where = "a hi-tech system";
    for (int i = 0; i < MAXSYSTEMS; ++i) if (sys[i].special == ARTIFACTDELIVERY) where = SolarSystemName[sys[i].nameIndex];
    q.push_back("Deliver the alien artifact to Professor Berger at " + where + ".");
  }
  if (wildStatus == 1) q.push_back("Smuggle Jonathan Wild to Kravat.");
  if (jarekStatus == 1) q.push_back("Bring Ambassador Jarek to Devidia.");
  if (invasionStatus >= 1 && invasionStatus < 7) {
    q.push_back(std::string("Inform Gemulon about the alien invasion ") +
                (invasionStatus == 6 ? "by tomorrow." : "within " + num(7 - invasionStatus) + " days."));
  } else if (sys[GEMULONSYSTEM].special == GETFUELCOMPACTOR) q.push_back("Get your fuel compactor at Gemulon.");
  if (experimentStatus >= 1 && experimentStatus < 11)
    q.push_back(std::string("Stop Dr. Fehler's experiment at Daled ") +
                (experimentStatus == 10 ? "by tomorrow." : "within " + num(11 - experimentStatus) + " days."));
  if (reactorStatus >= 1 && reactorStatus < 21)
    q.push_back(reactorStatus < 2 ? "Deliver the unstable reactor to Nix for Henry Morgan."
                                  : "Deliver the reactor to Nix before it consumes all its fuel.");
  if (sys[NIXSYSTEM].special == GETSPECIALLASER) q.push_back("Get your special laser at Nix.");
  if (scarabStatus == 1) q.push_back("Find and destroy the Scarab hiding at a wormhole exit.");
  if (ship.tribbles > 0) q.push_back("Get rid of those pesky tribbles.");
  if (moonBought) q.push_back("Claim your moon at Utopia.");
  if (q.empty()) q.push_back("There are no open quests.");
  return q;
}

bool Game::specialAvailable() const {
  const System& c = sys[merc[0].curSystem];
  int sp = c.special;
  if (sp < 0) return false;
  if ((sp == BUYTRIBBLE && ship.tribbles <= 0) ||
      (sp == ERASERECORD && policeRecordScore >= DUBIOUSSCORE) ||
      (sp == CARGOFORSALE && filledCargoBays() > totalCargoBays() - 3) ||
      ((sp == DRAGONFLY || sp == JAPORIDISEASE || sp == ALIENARTIFACT || sp == AMBASSADORJAREK ||
        sp == EXPERIMENT) && policeRecordScore < DUBIOUSSCORE) ||
      (sp == TRANSPORTWILD && policeRecordScore >= DUBIOUSSCORE) ||
      (sp == GETREACTOR && (policeRecordScore >= DUBIOUSSCORE || reputationScore < AVERAGESCORE || reactorStatus != 0)) ||
      (sp == REACTORDELIVERED && !(reactorStatus > 0 && reactorStatus < 21)) ||
      (sp == MONSTERKILLED && monsterStatus < 2) ||
      (sp == EXPERIMENTSTOPPED && !(experimentStatus >= 1 && experimentStatus < 12)) ||
      (sp == FLYBARATAS && dragonflyStatus < 1) || (sp == FLYMELINA && dragonflyStatus < 2) ||
      (sp == FLYREGULAS && dragonflyStatus < 3) || (sp == DRAGONFLYDESTROYED && dragonflyStatus < 5) ||
      (sp == SCARAB && (reputationScore < AVERAGESCORE || scarabStatus != 0)) ||
      (sp == SCARABDESTROYED && scarabStatus != 2) || (sp == GETHULLUPGRADED && scarabStatus != 2) ||
      (sp == MEDICINEDELIVERY && japoriDiseaseStatus != 1) || (sp == JAPORIDISEASE && japoriDiseaseStatus != 0) ||
      (sp == ARTIFACTDELIVERY && !artifactOnBoard) || (sp == JAREKGETSOUT && jarekStatus != 1) ||
      (sp == WILDGETSOUT && wildStatus != 1) ||
      (sp == GEMULONRESCUED && !(invasionStatus >= 1 && invasionStatus <= 7)) ||
      (sp == MOONFORSALE && (moonBought || currentWorth() < (COSTMOON * 4) / 5)) ||
      (sp == MOONBOUGHT && !moonBought))
    return false;
  if (openQuests() > 3 &&
      (sp == TRIBBLE || sp == SPACEMONSTER || sp == DRAGONFLY || sp == JAPORIDISEASE || sp == ALIENARTIFACT ||
       sp == AMBASSADORJAREK || sp == ALIENINVASION || sp == EXPERIMENT || sp == TRANSPORTWILD ||
       sp == GETREACTOR || sp == SCARAB))
    return false;
  return true;
}

Result Game::acceptSpecial(bool confirmed) {
  System& c = cur();
  int sp = c.special;
  if (sp < 0 || !specialAvailable()) return RS_FAIL;
  if (toSpend() < SpecialEvent[sp].price) { say("You can't afford that."); return RS_FAIL; }
  bool keep = false;  // true = special stays (the original's "handled")
  switch (sp) {
    case GETREACTOR:
      if (filledCargoBays() > totalCargoBays() - 15) { say("You need 15 free cargo bays for the reactor."); return RS_FAIL; }
      if (wildStatus == 1) {
        if (!confirmed) { confirmText = "Jonathan Wild won't stay aboard with the reactor. Say goodbye to Wild?"; return RS_NEEDCONFIRM; }
        wildStatus = 0;
        say("Wild leaves your ship at " + std::string(SolarSystemName[c.nameIndex]) + ".");
      }
      say("The reactor is loaded. It is unstable, so deliver it to Nix quickly.");
      reactorStatus = 1;
      break;
    case REACTORDELIVERED:
      c.special = GETSPECIALLASER; reactorStatus = 21; keep = true;
      say("Morgan thanks you for the reactor.");
      break;
    case MONSTERKILLED: break;
    case SCARAB: scarabStatus = 1; break;
    case SCARABDESTROYED: scarabStatus = 2; c.special = GETHULLUPGRADED; keep = true; break;
    case GETHULLUPGRADED:
      say("Your hull is upgraded by 50 points.");
      ship.hull += 50; scarabStatus = 3; keep = true;
      c.special = -1; keep = true;
      break;
    case EXPERIMENT: experimentStatus = 1; break;
    case EXPERIMENTSTOPPED: experimentStatus = 13; canSuperWarp = true; break;
    case EXPERIMENTNOTSTOPPED: break;
    case ARTIFACTDELIVERY: artifactOnBoard = false; break;
    case ALIENARTIFACT: artifactOnBoard = true; break;
    case FLYBARATAS: case FLYMELINA: case FLYREGULAS: ++dragonflyStatus; break;
    case DRAGONFLYDESTROYED: c.special = INSTALLLIGHTNINGSHIELD; keep = true; break;
    case GEMULONRESCUED: c.special = GETFUELCOMPACTOR; invasionStatus = 0; keep = true; break;
    case MEDICINEDELIVERY: japoriDiseaseStatus = 2; increaseRandomSkill(); increaseRandomSkill(); break;
    case MOONFORSALE: say("You bought a moon!"); moonBought = true; break;
    case MOONBOUGHT: endGame(MOON); return RS_OK;
    case SKILLINCREASE: say("You feel your skills improve."); increaseRandomSkill(); break;
    case TRIBBLE: say("You have a tribble now. It looks harmless."); ship.tribbles = 1; break;
    case BUYTRIBBLE: say("The tribbles are beamed over."); credits += (ship.tribbles >> 1); ship.tribbles = 0; break;
    case ERASERECORD: say("Your police record is clean."); policeRecordScore = CLEANSCORE; recalcSellPrices(); break;
    case SPACEMONSTER:
      monsterStatus = 1;
      for (int i = 0; i < MAXSYSTEMS; ++i) if (sys[i].special == SPACEMONSTER) sys[i].special = -1;
      break;
    case DRAGONFLY:
      dragonflyStatus = 1;
      for (int i = 0; i < MAXSYSTEMS; ++i) if (sys[i].special == DRAGONFLY) sys[i].special = -1;
      break;
    case AMBASSADORJAREK:
      if (ship.crew[Shiptype[ship.type].crewQuarters - 1] >= 0) { say("You have no free crew quarter for Ambassador Jarek."); return RS_FAIL; }
      say("Ambassador Jarek is on board."); jarekStatus = 1;
      break;
    case TRANSPORTWILD:
      if (ship.crew[Shiptype[ship.type].crewQuarters - 1] >= 0) { say("You have no free crew quarter for Jonathan Wild."); return RS_FAIL; }
      if (!hasWeapon(ship, BEAMLASERWEAPON, false)) { say("Wild refuses to board a ship without a beam laser or better."); return RS_FAIL; }
      if (reactorStatus > 0 && reactorStatus < 21) { say("Wild is afraid of the reactor and won't board."); return RS_FAIL; }
      say("Jonathan Wild is on board."); wildStatus = 1;
      break;
    case ALIENINVASION: invasionStatus = 1; break;
    case JAREKGETSOUT: jarekStatus = 2; recalcBuyPrices(merc[0].curSystem); break;
    case WILDGETSOUT: {
      wildStatus = 2;
      Crew& z = merc[MAXCREWMEMBER - 1];
      z.curSystem = KRAVATSYSTEM;
      z.pilot = z.fighter = z.trader = z.engineer = 5;
      for (int k = 1; k <= 2; ++k) {
        int v = k == 1 ? 10 : 8;
        switch (nthLowestSkill(ship, k)) {
          case SKILL_PILOT: z.pilot = v; break;
          case SKILL_FIGHTER: z.fighter = v; break;
          case SKILL_TRADER: z.trader = v; break;
          case SKILL_ENGINEER: z.engineer = v; break;
        }
      }
      if (policeRecordScore < CLEANSCORE) policeRecordScore = CLEANSCORE;
      break;
    }
    case CARGOFORSALE: {
      say("You find three sealed canisters in your hold.");
      int i = rnd(MAXTRADEITEM);
      ship.cargo[i] += 3;
      buyingPrice[i] += SpecialEvent[sp].price;
      break;
    }
    case INSTALLLIGHTNINGSHIELD: {
      int slot = firstEmptySlot(Shiptype[ship.type].shieldSlots, ship.shield);
      if (slot < 0) { say("You have no free shield slot."); credits += SpecialEvent[sp].price; return RS_FAIL; }
      say("A lightning shield is installed.");
      ship.shield[slot] = LIGHTNINGSHIELD; ship.shieldStrength[slot] = Shieldtype[LIGHTNINGSHIELD].power;
      break;
    }
    case GETSPECIALLASER: {
      int slot = firstEmptySlot(Shiptype[ship.type].weaponSlots, ship.weapon);
      if (slot < 0) { say("You have no free weapon slot."); return RS_FAIL; }
      say("Morgan's laser is installed.");
      ship.weapon[slot] = MORGANLASERWEAPON;
      break;
    }
    case GETFUELCOMPACTOR: {
      int slot = firstEmptySlot(Shiptype[ship.type].gadgetSlots, ship.gadget);
      if (slot < 0) { say("You have no free gadget slot."); return RS_FAIL; }
      say("A fuel compactor is installed.");
      ship.gadget[slot] = FUELCOMPACTOR;
      ship.fuel = fuelTanks();
      break;
    }
    case JAPORIDISEASE:
      if (filledCargoBays() > totalCargoBays() - 10) { say("You need 10 free cargo bays for the antidote."); return RS_FAIL; }
      say("The antidote is loaded.");
      japoriDiseaseStatus = 1;
      break;
    default: break;
  }
  credits -= SpecialEvent[sp].price;
  if (!keep) c.special = -1;
  return RS_OK;
}

Result Game::retire() {
  if (phase != PH_DOCKED) return RS_FAIL;
  endGame(RETIRED);
  return RS_OK;
}

void Game::endGame(int status) {
  endStatus = status;
  phase = PH_OVER;
}

std::string Game::finalScoreText() const {
  long a = score(endStatus, days, currentWorth(), difficulty);
  char b[96];
  std::snprintf(b, sizeof b, "You achieved a score of %ld.%ld%%.", a / 50L, (a % 50L) / 5);
  return b;
}

// ---------------------------------------------------------------- save / load
static void put(std::ostringstream& o, long v) { o << v << ' '; }

std::string Game::serialize() const {
  std::ostringstream o;
  o << "STSAVE2\n" << commanderName << "\n";
  put(o, ship.type);
  for (int i = 0; i < 10; ++i) put(o, ship.cargo[i]);
  for (int i = 0; i < 3; ++i) put(o, ship.weapon[i]);
  for (int i = 0; i < 3; ++i) put(o, ship.shield[i]);
  for (int i = 0; i < 3; ++i) put(o, ship.shieldStrength[i]);
  for (int i = 0; i < 3; ++i) put(o, ship.gadget[i]);
  for (int i = 0; i < 3; ++i) put(o, ship.crew[i]);
  put(o, ship.fuel); put(o, ship.hull); put(o, ship.tribbles);
  o << "\n";
  for (int i = 0; i <= MAXCREWMEMBER; ++i) {
    put(o, merc[i].pilot); put(o, merc[i].fighter); put(o, merc[i].trader); put(o, merc[i].engineer); put(o, merc[i].curSystem);
  }
  o << "\n";
  for (int i = 0; i < MAXSYSTEMS; ++i) {
    const System& s = sys[i];
    put(o, s.nameIndex); put(o, s.tech); put(o, s.politics); put(o, s.status); put(o, s.x); put(o, s.y);
    put(o, s.resources); put(o, s.size); put(o, s.countdown); put(o, s.visited); put(o, s.special);
    for (int k = 0; k < 10; ++k) put(o, s.qty[k]);
    o << "\n";
  }
  for (int i = 0; i < MAXWORMHOLE; ++i) put(o, wormhole[i]);
  o << "\n";
  long vals[] = {credits, debt, days, warpSystem, policeKills, traderKills, pirateKills, policeRecordScore,
                 reputationScore, monsterHull, noClaim, leaveEmpty, monsterStatus, dragonflyStatus,
                 japoriDiseaseStatus, difficulty, jarekStatus, invasionStatus, experimentStatus,
                 fabricRipProbability, veryRareEncounter, wildStatus, reactorStatus, scarabStatus, trackedSystem,
                 autoFuel, autoRepair, moonBought, escapePod, insurance, artifactOnBoard, reserveMoney,
                 litterWarning, canSuperWarp, alreadyPaidForNewspaper, tribbleMessage,
                 alwaysIgnoreTraders, alwaysIgnorePolice, alwaysIgnorePirates, alwaysIgnoreTradeInOrbit,
                 (long)rng};
  for (size_t i = 0; i < sizeof vals / sizeof vals[0]; ++i) put(o, vals[i]);
  o << "\n";
  for (int i = 0; i < 10; ++i) { put(o, buyingPrice[i]); put(o, buyPrice[i]); put(o, sellPrice[i]); }
  for (int i = 0; i < MAXSPECIALEVENT; ++i) put(o, specialEventOccurrence[i]);
  o << "\n";
  for (int i = 0; i < MAXSYSTEMS; ++i) {
    put(o, seen[i].day);
    if (seen[i].day >= 0)
      for (int k = 0; k < MAXTRADEITEM; ++k) { put(o, seen[i].buy[k]); put(o, seen[i].sell[k]); }
  }
  o << "\n";
  return o.str();
}

bool Game::deserialize(const std::string& text) {
  std::istringstream in(text);
  std::string magic, name;
  if (!std::getline(in, magic) || (magic != "STSAVE1" && magic != "STSAVE2")) return false;
  if (!std::getline(in, name) || name.empty() || name.size() > NAMELEN) return false;
  Game g;  // fresh state to fill; copied over only if everything validates
  g.commanderName = name;
  long v;
  auto rd = [&](long lo, long hi, long& dst) -> bool {
    if (!(in >> v)) return false;
    if (v < lo || v > hi) return false;
    dst = v;
    return true;
  };
  long t;
#define RD(dst, lo, hi) do { if (!rd(lo, hi, t)) return false; dst = (decltype(dst))t; } while (0)
  RD(g.ship.type, 0, MAXSHIPTYPE - 1);
  for (int i = 0; i < 10; ++i) RD(g.ship.cargo[i], 0, 100000);
  for (int i = 0; i < 3; ++i) RD(g.ship.weapon[i], -1, NUMWEAPONTYPES - 1);
  for (int i = 0; i < 3; ++i) RD(g.ship.shield[i], -1, NUMSHIELDTYPES - 1);
  for (int i = 0; i < 3; ++i) RD(g.ship.shieldStrength[i], 0, 1000);
  for (int i = 0; i < 3; ++i) RD(g.ship.gadget[i], -1, NUMGADGETTYPES - 1);
  for (int i = 0; i < 3; ++i) RD(g.ship.crew[i], -1, MAXCREWMEMBER - 1);
  RD(g.ship.fuel, 0, 30); RD(g.ship.hull, 0, 1000); RD(g.ship.tribbles, 0, MAXTRIBBLES);
  for (int i = 0; i <= MAXCREWMEMBER; ++i) {
    RD(g.merc[i].pilot, 0, 30); RD(g.merc[i].fighter, 0, 30); RD(g.merc[i].trader, 0, 30);
    RD(g.merc[i].engineer, 0, 30); RD(g.merc[i].curSystem, 0, 255);
  }
  for (int i = 0; i < MAXSYSTEMS; ++i) {
    System& s = g.sys[i];
    RD(s.nameIndex, 0, MAXSYSTEMS - 1); RD(s.tech, 0, MAXTECHLEVEL - 1); RD(s.politics, 0, MAXPOLITICS - 1);
    RD(s.status, 0, MAXSTATUS - 1); RD(s.x, 0, 255); RD(s.y, 0, 255); RD(s.resources, 0, MAXRESOURCES - 1);
    RD(s.size, 0, MAXSIZE - 1); RD(s.countdown, 0, 100); RD(s.visited, 0, 1); RD(s.special, -1, MAXSPECIALEVENT - 1);
    for (int k = 0; k < 10; ++k) RD(s.qty[k], 0, 100000);
  }
  for (int i = 0; i < MAXWORMHOLE; ++i) RD(g.wormhole[i], 0, MAXSYSTEMS - 1);
  RD(g.credits, -2000000000L, 2000000000L); RD(g.debt, 0, 2000000000L); RD(g.days, 0, 1000000);
  RD(g.warpSystem, 0, MAXSYSTEMS - 1); RD(g.policeKills, 0, 1000000); RD(g.traderKills, 0, 1000000);
  RD(g.pirateKills, 0, 1000000); RD(g.policeRecordScore, -100000, 100000); RD(g.reputationScore, -100000, 1000000);
  RD(g.monsterHull, 0, 1000); RD(g.noClaim, 0, 1000000); RD(g.leaveEmpty, 0, 100);
  RD(g.monsterStatus, 0, 2); RD(g.dragonflyStatus, 0, 5); RD(g.japoriDiseaseStatus, 0, 2);
  RD(g.difficulty, 0, MAXDIFFICULTY - 1); RD(g.jarekStatus, 0, 2); RD(g.invasionStatus, 0, 8);
  RD(g.experimentStatus, 0, 13); RD(g.fabricRipProbability, 0, 100); RD(g.veryRareEncounter, 0, 255);
  RD(g.wildStatus, 0, 2); RD(g.reactorStatus, 0, 21); RD(g.scarabStatus, 0, 3); RD(g.trackedSystem, -1, MAXSYSTEMS - 1);
  RD(g.autoFuel, 0, 1); RD(g.autoRepair, 0, 1); RD(g.moonBought, 0, 1); RD(g.escapePod, 0, 1); RD(g.insurance, 0, 1);
  RD(g.artifactOnBoard, 0, 1); RD(g.reserveMoney, 0, 1); RD(g.litterWarning, 0, 1); RD(g.canSuperWarp, 0, 1);
  RD(g.alreadyPaidForNewspaper, 0, 1); RD(g.tribbleMessage, 0, 1); RD(g.alwaysIgnoreTraders, 0, 1);
  RD(g.alwaysIgnorePolice, 0, 1); RD(g.alwaysIgnorePirates, 0, 1); RD(g.alwaysIgnoreTradeInOrbit, 0, 1);
  if (!(in >> v)) return false;
  g.rng = (unsigned)v ? (unsigned)v : 1u;
  for (int i = 0; i < 10; ++i) { RD(g.buyingPrice[i], 0, 2000000000L); RD(g.buyPrice[i], 0, 2000000000L); RD(g.sellPrice[i], 0, 2000000000L); }
  for (int i = 0; i < MAXSPECIALEVENT; ++i) RD(g.specialEventOccurrence[i], 0, 100);
  if (magic == "STSAVE2") {
    for (int i = 0; i < MAXSYSTEMS; ++i) {
      RD(g.seen[i].day, -1, 1000000);
      if (g.seen[i].day >= 0)
        for (int k = 0; k < MAXTRADEITEM; ++k) { RD(g.seen[i].buy[k], 0, 2000000000L); RD(g.seen[i].sell[k], 0, 2000000000L); }
    }
  }
#undef RD
  if (g.merc[0].curSystem >= MAXSYSTEMS) return false;
  g.phase = PH_DOCKED;
  g.msgs.clear();
  g.news.clear();
  *this = g;
  return true;
}

}  // namespace st
