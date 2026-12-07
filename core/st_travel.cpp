// Space Trader core: new game, travel, encounters and combat.
// Rules ported from Space Trader 1.2.2 (Copyright (C) 2000-2002 Pieter Spronck, GPL v2 or later).
#include "st_core.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace st {

static inline long lmin(long a, long b) { return a < b ? a : b; }
static inline long lmax(long a, long b) { return a > b ? a : b; }
static std::string num(long v) { char b[32]; std::snprintf(b, sizeof b, "%ld", v); return b; }
static int ST_SQ(int a) { return a * a; }

// ---------------------------------------------------------------- new game
void Game::newGame(const std::string& name, int diff, int pilot, int fighter, int trader, int engineer, unsigned seed) {
  rng = seed ? seed * 2654435761u : 88172645u;
  if (!rng) rng = 1;
  commanderName = name.empty() ? "Shelby" : name.substr(0, NAMELEN);
  difficulty = diff < 0 ? 0 : (diff >= MAXDIFFICULTY ? MAXDIFFICULTY - 1 : diff);
  msgs.clear(); news.clear();
  for (int i = 0; i < MAXSPECIALEVENT; ++i) specialEventOccurrence[i] = SpecialEvent[i].occurrence;
  for (int i = 0; i < MAXSYSTEMS; ++i) { sys[i].special = -1; sys[i].visited = false; sys[i].countdown = 0; seen[i].day = -1; }

  int i = 0;
  while (i < MAXSYSTEMS) {
    if (i < MAXWORMHOLE) {
      sys[i].x = ((13 >> 1) - rnd(13)) + ((GALAXYWIDTH * (1 + 2 * (i % 3))) / 6);
      sys[i].y = ((13 >> 1) - rnd(13)) + ((GALAXYHEIGHT * (i < 3 ? 1 : 3)) / 4);
      wormhole[i] = i;
    } else {
      sys[i].x = 1 + rnd(GALAXYWIDTH - 2);
      sys[i].y = 1 + rnd(GALAXYHEIGHT - 2);
    }
    bool closeFound = false, redo = false;
    if (i >= MAXWORMHOLE) {
      for (int j = 0; j < i; ++j) {
        if (sqrDistance(j, i) <= ST_SQ(6 + 1)) { redo = true; break; }
        if (sqrDistance(j, i) < ST_SQ(13)) closeFound = true;
      }
    }
    if (redo) continue;
    if (i >= MAXWORMHOLE && !closeFound) continue;
    sys[i].tech = rnd(MAXTECHLEVEL);
    sys[i].politics = rnd(MAXPOLITICS);
    if (Politics[sys[i].politics].minTech > sys[i].tech) continue;
    if (Politics[sys[i].politics].maxTech < sys[i].tech) continue;
    sys[i].resources = rnd(5) >= 3 ? 1 + rnd(MAXRESOURCES - 1) : 0;
    sys[i].size = rnd(MAXSIZE);
    sys[i].status = rnd(100) < 15 ? 1 + rnd(MAXSTATUS - 1) : UNEVENTFUL;
    sys[i].nameIndex = i;
    sys[i].special = -1;
    sys[i].countdown = 0;
    sys[i].visited = false;
    initializeTradeitems(i);
    ++i;
  }
  // spread the systems so the first names are not all in the centre
  for (i = 0; i < MAXSYSTEMS; ++i) {
    int d = 0;
    while (d < MAXWORMHOLE) { if (wormhole[d] == i) break; ++d; }
    int j = rnd(MAXSYSTEMS);
    if (wormholeExists(j, -1)) continue;
    int x = sys[i].x, y = sys[i].y;
    sys[i].x = sys[j].x; sys[i].y = sys[j].y;
    sys[j].x = x; sys[j].y = y;
    if (d < MAXWORMHOLE) wormhole[d] = j;
  }
  for (i = 0; i < MAXWORMHOLE; ++i) {
    int j = rnd(MAXWORMHOLE);
    int x = wormhole[i]; wormhole[i] = wormhole[j]; wormhole[j] = x;
  }

  // mercenaries
  merc[0].curSystem = 0;
  merc[0].pilot = pilot; merc[0].fighter = fighter; merc[0].trader = trader; merc[0].engineer = engineer;
  i = 1;
  while (i <= MAXCREWMEMBER) {
    merc[i].curSystem = rnd(MAXSYSTEMS);
    bool redo = false;
    for (int j = 1; j < i; ++j) if (merc[j].curSystem == merc[i].curSystem) { redo = true; break; }
    if (merc[i].curSystem == KRAVATSYSTEM) redo = true;
    if (redo) continue;
    merc[i].pilot = randomSkill(); merc[i].fighter = randomSkill();
    merc[i].trader = randomSkill(); merc[i].engineer = randomSkill();
    ++i;
  }
  merc[MAXCREWMEMBER - 1].curSystem = 255;  // Zeethibal is not for hire yet

  // special events
  sys[ACAMARSYSTEM].special = MONSTERKILLED;
  sys[BARATASSYSTEM].special = FLYBARATAS;
  sys[MELINASYSTEM].special = FLYMELINA;
  sys[REGULASSYSTEM].special = FLYREGULAS;
  sys[ZALKONSYSTEM].special = DRAGONFLYDESTROYED;
  sys[JAPORISYSTEM].special = MEDICINEDELIVERY;
  sys[UTOPIASYSTEM].special = MOONBOUGHT;
  sys[DEVIDIASYSTEM].special = JAREKGETSOUT;
  sys[KRAVATSYSTEM].special = WILDGETSOUT;

  // the Scarab hides at the exit of a wormhole
  bool freeWormhole = false;
  for (int k = 0; k < 40; ++k) {
    int w = wormhole[rnd(MAXWORMHOLE)];
    if (sys[w].special == -1 && w != GEMULONSYSTEM && w != DALEDSYSTEM && w != NIXSYSTEM) {
      sys[w].special = SCARABDESTROYED;
      freeWormhole = true;
      break;
    }
  }
  {
    int d = 999, k = -1;
    for (i = 0; i < MAXSYSTEMS; ++i) {
      int j = (int)realDistance(NIXSYSTEM, i);
      if (j >= 70 && j < d && sys[i].special < 0) { k = i; d = j; }
    }
    if (k >= 0) { sys[k].special = GETREACTOR; sys[NIXSYSTEM].special = REACTORDELIVERED; }
  }
  {
    int tries = 0;
    for (; tries < MAXSYSTEMS; ++tries) {
      int d = 1 + rnd(MAXSYSTEMS - 1);
      if (sys[d].special < 0 && sys[d].tech >= MAXTECHLEVEL - 1 && d != GEMULONSYSTEM && d != DALEDSYSTEM) {
        sys[d].special = ARTIFACTDELIVERY;
        break;
      }
    }
    if (tries >= MAXSYSTEMS) specialEventOccurrence[ALIENARTIFACT] = 0;
  }
  {
    int d = 999, k = -1;
    for (i = 0; i < MAXSYSTEMS; ++i) {
      int j = (int)realDistance(GEMULONSYSTEM, i);
      if (j >= 70 && j < d && sys[i].special < 0) { k = i; d = j; }
    }
    if (k >= 0) { sys[k].special = ALIENINVASION; sys[GEMULONSYSTEM].special = GEMULONRESCUED; }
  }
  {
    int d = 999, k = -1;
    for (i = 0; i < MAXSYSTEMS; ++i) {
      int j = (int)realDistance(DALEDSYSTEM, i);
      if (j >= 70 && j < d && sys[i].special < 0) { k = i; d = j; }
    }
    if (k >= 0) { sys[k].special = EXPERIMENT; sys[DALEDSYSTEM].special = EXPERIMENTSTOPPED; }
  }
  for (i = MOONFORSALE; i < MAXSPECIALEVENT - ENDFIXED; ++i) {
    for (int j = 0; j < specialEventOccurrence[i]; ++j) {
      for (int guard = 0; guard < 10000; ++guard) {
        int d = 1 + rnd(MAXSYSTEMS - 1);
        if (sys[d].special < 0) {
          if (freeWormhole || i != SCARAB) sys[d].special = i;
          break;
        }
      }
    }
  }

  // the commander starts somewhere peaceful with at least three neighbours
  for (i = 0; i < 200; ++i) {
    merc[0].curSystem = rnd(MAXSYSTEMS);
    if (cur().special >= 0) continue;
    if (i < 100 && (cur().tech <= 0 || cur().tech >= 6)) continue;
    int d = 0;
    for (int j = 0; j < MAXSYSTEMS; ++j) {
      if (j == merc[0].curSystem) continue;
      if (sqrDistance(j, merc[0].curSystem) <= ST_SQ(Shiptype[1].fuelTanks)) { ++d; if (d >= 3) break; }
    }
    if (d < 3) continue;
    break;
  }

  credits = 1000; debt = 0; days = 0;
  warpSystem = merc[0].curSystem;
  policeKills = traderKills = pirateKills = 0;
  policeRecordScore = 0; reputationScore = 0;
  monsterStatus = 0; dragonflyStatus = 0; scarabStatus = 0; japoriDiseaseStatus = 0;
  moonBought = false;
  monsterHull = Shiptype[MAXSHIPTYPE].hull;
  escapePod = false; insurance = false; noClaim = 0; artifactOnBoard = false;
  for (i = 0; i < MAXTRADEITEM; ++i) { buyingPrice[i] = 0; buyPrice[i] = 0; sellPrice[i] = 0; }
  for (i = 0; i < MAXSHIPTYPE; ++i) shipPrice[i] = 0;
  tribbleMessage = false;
  jarekStatus = 0; invasionStatus = 0; experimentStatus = 0; fabricRipProbability = 0;
  possibleToGoThroughRip = false; arrivedViaWormhole = false; veryRareEncounter = 0;
  wildStatus = 0; reactorStatus = 0; trackedSystem = -1; justLootedMarie = false;
  alreadyPaidForNewspaper = false; canSuperWarp = false; litterWarning = false;
  autoFuel = false; autoRepair = false; raided = false; inspected = false; reserveMoney = false;
  alwaysIgnoreTraders = false; alwaysIgnorePolice = true; alwaysIgnorePirates = false;
  alwaysIgnoreTradeInOrbit = false; attackFleeing = false;
  leaveEmpty = 0; clicks = 0; encounterType = 0;
  orbitItem = 0; orbitPrice = 0; orbitMax = 0;
  phase = PH_DOCKED; endStatus = KILLED;

  ship.type = 1;
  for (i = 0; i < MAXTRADEITEM; ++i) ship.cargo[i] = 0;
  ship.weapon[0] = 0;
  for (i = 1; i < MAXWEAPON; ++i) ship.weapon[i] = -1;
  for (i = 0; i < MAXSHIELD; ++i) { ship.shield[i] = -1; ship.shieldStrength[i] = 0; }
  for (i = 0; i < MAXGADGET; ++i) ship.gadget[i] = -1;
  ship.crew[0] = 0;
  for (i = 1; i < MAXCREW; ++i) ship.crew[i] = -1;
  ship.fuel = fuelTanks();
  ship.hull = Shiptype[ship.type].hull;
  ship.tribbles = 0;
  opponent = ship;

  determinePrices(merc[0].curSystem);
  if (difficulty < NORMAL && cur().special < 0) cur().special = LOTTERYWINNER;
  cur().visited = true;
}

// ---------------------------------------------------------------- time
void Game::incDays(int amount) {
  days += amount;
  if (invasionStatus > 0 && invasionStatus < 8) {
    invasionStatus += amount;
    if (invasionStatus >= 8) {
      invasionStatus = 8;
      sys[GEMULONSYSTEM].special = GEMULONINVADED;
      sys[GEMULONSYSTEM].tech = 0;
      sys[GEMULONSYSTEM].politics = ANARCHY;
    }
  }
  if (reactorStatus > 0 && reactorStatus < 21) {
    reactorStatus += amount;
    if (reactorStatus > 20) reactorStatus = 20;
  }
  if (experimentStatus > 0 && experimentStatus < 12) {
    experimentStatus += amount;
    if (experimentStatus > 11) {
      fabricRipProbability = 25;
      sys[DALEDSYSTEM].special = EXPERIMENTNOTSTOPPED;
      experimentStatus = 12;
      say("Dr. Fehler's experiment has been performed. A tear in space-time appears near Daled.");
      addNews(EXPERIMENTPERFORMED);
    }
  } else if (experimentStatus == 12 && fabricRipProbability > 0) {
    fabricRipProbability -= amount;
  }
}

void Game::shuffleStatus() {
  for (int i = 0; i < MAXSYSTEMS; ++i) {
    if (sys[i].status > 0) { if (rnd(100) < 15) sys[i].status = UNEVENTFUL; }
    else if (rnd(100) < 15) sys[i].status = 1 + rnd(MAXSTATUS - 1);
  }
}

void Game::changeQuantities() {
  int startCountdown = 3 + difficulty;
  for (int i = 0; i < MAXSYSTEMS; ++i) {
    if (sys[i].countdown > 0) {
      --sys[i].countdown;
      if (sys[i].countdown > startCountdown) sys[i].countdown = startCountdown;
      else if (sys[i].countdown <= 0) initializeTradeitems(i);
      else {
        for (int j = 0; j < MAXTRADEITEM; ++j) {
          if ((j == NARCOTICS && !Politics[sys[i].politics].drugsOK) ||
              (j == FIREARMS && !Politics[sys[i].politics].firearmsOK) ||
              sys[i].tech < Tradeitem[j].techProduction) { sys[i].qty[j] = 0; continue; }
          sys[i].qty[j] = sys[i].qty[j] + rnd(5) - rnd(5);
          if (sys[i].qty[j] < 0) sys[i].qty[j] = 0;
        }
      }
    }
  }
}

void Game::arrival() {
  merc[0].curSystem = warpSystem;
  shuffleStatus();
  changeQuantities();
  determinePrices(merc[0].curSystem);
  alreadyPaidForNewspaper = false;
}

bool Game::cloaked(const Ship& a, const Ship& b) const {
  return hasGadget(a, CLOAKINGDEVICE) && (engineerSkill(a) > engineerSkill(b));
}
int Game::strengthPolice(int id) const {
  int base = Politics[sys[id].politics].strengthPolice;
  if (policeRecordScore < PSYCHOPATHSCORE) return 3 * base;
  if (policeRecordScore < VILLAINSCORE) return 2 * base;
  return base;
}

// ---------------------------------------------------------------- departure
Result Game::warp(int dest, bool viaSingularity, bool confirmed) {
  if (phase != PH_DOCKED) return RS_FAIL;
  if (dest < 0 || dest >= MAXSYSTEMS || dest == merc[0].curSystem) return RS_FAIL;
  if (viaSingularity && !canSuperWarp) return RS_FAIL;
  if (!viaSingularity && !inRange(dest)) { say("That system is out of range."); return RS_FAIL; }
  if (wildStatus == 1 && !hasWeapon(ship, BEAMLASERWEAPON, false)) {
    if (!confirmed) {
      confirmText = "Jonathan Wild won't fly in a ship without a beam laser or better. Say goodbye to Wild?";
      return RS_NEEDCONFIRM;
    }
    say(std::string("Wild leaves your ship at ") + SolarSystemName[cur().nameIndex] + ".");
    wildStatus = 0;
  }
  if (debt > DEBTTOOLARGE) { say("Your debt is too large. Pay some back before you can travel."); return RS_FAIL; }
  if (mercenaryMoney() > credits) { say("You don't have enough credits to pay your mercenaries."); return RS_FAIL; }
  if (insurance && insuranceMoney() + mercenaryMoney() > credits) { say("You can't pay for your insurance."); return RS_FAIL; }
  if (insuranceMoney() + mercenaryMoney() + wormholeTax(merc[0].curSystem, dest) > credits) {
    say("You can't pay the wormhole tax."); return RS_FAIL;
  }
  {  // remember this market for the star chart
    Seen& sn = seen[merc[0].curSystem];
    sn.day = days;
    for (int i = 0; i < MAXTRADEITEM; ++i) { sn.buy[i] = (cur().qty[i] > 0) ? buyPrice[i] : 0; sn.sell[i] = sellPrice[i]; }
  }
  warpSystem = dest;
  if (viaSingularity) canSuperWarp = false;
  if (!viaSingularity) {
    credits -= wormholeTax(merc[0].curSystem, warpSystem);
    credits -= mercenaryMoney();
    credits -= insuranceMoney();
  }
  for (int i = 0; i < MAXSHIELD; ++i) {
    if (ship.shield[i] < 0) break;
    ship.shieldStrength[i] = Shieldtype[ship.shield[i]].power;
  }
  cur().countdown = 3 + difficulty;
  int distance;
  if (wormholeExists(merc[0].curSystem, warpSystem) || viaSingularity) {
    distance = 0;
    arrivedViaWormhole = true;
  } else {
    distance = (int)realDistance(merc[0].curSystem, warpSystem);
    ship.fuel -= (int)lmin(distance, fuel());
    arrivedViaWormhole = false;
  }
  news.clear();
  if (!viaSingularity) {
    payInterest();
    incDays(1);
    if (insurance) ++noClaim;
  } else addNews(ARRIVALVIASINGULARITY);
  clicks = 21;
  raided = false;
  inspected = false;
  litterWarning = false;
  monsterHull = (monsterHull * 105) / 100;
  if (monsterHull > Shiptype[MAXSHIPTYPE].hull) monsterHull = Shiptype[MAXSHIPTYPE].hull;
  if (days % 3 == 0) { if (policeRecordScore > CLEANSCORE) --policeRecordScore; }
  if (policeRecordScore < DUBIOUSSCORE) {
    if (difficulty <= NORMAL) ++policeRecordScore;
    else if (days % difficulty == 0) ++policeRecordScore;
  }
  possibleToGoThroughRip = true;
  determinePrices(warpSystem);
  travel();
  return RS_OK;
}

// ---------------------------------------------------------------- opponent generation
void Game::setupFixedOpponent(int which) {
  // which: 0 monster, 1 scarab, 2 dragonfly
  Ship& o = opponent;
  for (int i = 0; i < MAXTRADEITEM; ++i) o.cargo[i] = 0;
  for (int i = 0; i < MAXWEAPON; ++i) o.weapon[i] = -1;
  for (int i = 0; i < MAXSHIELD; ++i) { o.shield[i] = -1; o.shieldStrength[i] = 0; }
  for (int i = 0; i < MAXGADGET; ++i) o.gadget[i] = -1;
  o.crew[0] = MAXCREWMEMBER; o.crew[1] = -1; o.crew[2] = -1;
  o.fuel = 1; o.tribbles = 0;
  Crew& c = merc[MAXCREWMEMBER];
  if (which == 0) {
    o.type = MAXSHIPTYPE; o.weapon[0] = o.weapon[1] = o.weapon[2] = 2; o.hull = monsterHull;
    c.pilot = 8 + difficulty; c.fighter = 8 + difficulty; c.trader = 1; c.engineer = 1 + difficulty;
  } else if (which == 1) {
    o.type = SCARABTYPE; o.weapon[0] = o.weapon[1] = 2; o.hull = 400;
    c.pilot = 5 + difficulty; c.fighter = 6 + difficulty; c.trader = 1; c.engineer = 6 + difficulty;
  } else {
    o.type = MAXSHIPTYPE + 1; o.weapon[0] = 2; o.weapon[1] = 0;
    for (int i = 0; i < 3; ++i) { o.shield[i] = LIGHTNINGSHIELD; o.shieldStrength[i] = Shieldtype[LIGHTNINGSHIELD].power; }
    o.gadget[0] = AUTOREPAIRSYSTEM; o.gadget[1] = TARGETINGSYSTEM; o.hull = 10;
    c.pilot = 4 + difficulty; c.fighter = 6 + difficulty; c.trader = 1; c.engineer = 6 + difficulty;
  }
}

void Game::generateOpponent(int opp) {
  Ship& o = opponent;
  int tries = 1;
  if (opp == OPP_FAMOUS) {
    o.type = MAXSHIPTYPE - 1;
    for (int i = 0; i < MAXSHIELD; ++i) { o.shield[i] = REFLECTIVESHIELD; o.shieldStrength[i] = Shieldtype[REFLECTIVESHIELD].power; }
    for (int i = 0; i < MAXWEAPON; ++i) o.weapon[i] = MILITARYLASERWEAPON;
    o.gadget[0] = TARGETINGSYSTEM; o.gadget[1] = NAVIGATINGSYSTEM; o.gadget[2] = -1;
    for (int i = 0; i < MAXTRADEITEM; ++i) o.cargo[i] = 0;
    o.hull = Shiptype[MAXSHIPTYPE - 1].hull;
    o.crew[0] = MAXCREWMEMBER; o.crew[1] = -1; o.crew[2] = -1;
    o.fuel = 1; o.tribbles = 0;
    Crew& c = merc[o.crew[0]];
    c.pilot = c.fighter = c.trader = c.engineer = MAXSKILL;
    return;
  }
  if (opp == OPP_MANTIS) tries = 1 + difficulty;
  if (opp == OPP_POLICE) {
    if (policeRecordScore < VILLAINSCORE && wildStatus != 1) tries = 3;
    else if (policeRecordScore < PSYCHOPATHSCORE || wildStatus == 1) tries = 5;
    tries = (int)lmax(1, tries + difficulty - NORMAL);
  }
  if (opp == OPP_PIRATE) {
    tries = 1 + (int)(currentWorth() / 100000L);
    tries = (int)lmax(1, tries + difficulty - NORMAL);
  }
  o.type = opp == OPP_TRADER ? 0 : 1;
  int k = difficulty >= NORMAL ? difficulty - NORMAL : 0;
  const PoliticsInfo& pol = Politics[sys[warpSystem].politics];
  for (int j = 0; j < tries; ++j) {
    bool redo = true;
    int i = 0;
    while (redo) {
      int d = rnd(100);
      i = 0;
      int sum = Shiptype[0].occurrence;
      while (sum < d) {
        if (i >= MAXSHIPTYPE - 1) break;
        ++i;
        sum += Shiptype[i].occurrence;
      }
      if (opp == OPP_POLICE && (Shiptype[i].police < 0 || pol.strengthPolice + k < Shiptype[i].police)) continue;
      if (opp == OPP_PIRATE && (Shiptype[i].pirates < 0 || pol.strengthPirates + k < Shiptype[i].pirates)) continue;
      if (opp == OPP_TRADER && (Shiptype[i].traders < 0 || pol.strengthTraders + k < Shiptype[i].traders)) continue;
      redo = false;
    }
    if (i > o.type) o.type = i;
  }
  if (opp == OPP_MANTIS) o.type = MANTISTYPE;
  else tries = (int)lmax(1, (currentWorth() / 150000L) + difficulty - NORMAL);

  const ShipTypeInfo& st = Shiptype[o.type];
  // gadgets
  int d;
  if (st.gadgetSlots <= 0) d = 0;
  else if (difficulty <= HARD) {
    d = rnd(st.gadgetSlots + 1);
    if (d < st.gadgetSlots) {
      if (tries > 4) ++d;
      else if (tries > 2) d += rnd(2);
    }
  } else d = st.gadgetSlots;
  for (int i = 0; i < MAXGADGET; ++i) o.gadget[i] = -1;
  for (int i = 0; i < d && i < MAXGADGET; ++i) {
    int f = 0;
    for (int e = 0; e < tries; ++e) {
      int kk = rnd(100), j = 0, sum = Gadgettype[0].chance;
      while (kk < sum) {
        if (j >= 5 - 1) break;
        ++j;
        sum += Gadgettype[j].chance;
      }
      if (!hasGadget(o, j) && j > f) f = j;
    }
    o.gadget[i] = f;
  }
  // cargo bays
  int bays = st.cargoBays;
  for (int i = 0; i < MAXGADGET; ++i) if (o.gadget[i] == EXTRABAYS) bays += 5;
  for (int i = 0; i < MAXTRADEITEM; ++i) o.cargo[i] = 0;
  if (bays > 5) {
    int sum;
    if (difficulty >= NORMAL) { long m = 3 + rnd(bays - 5); sum = (int)lmin(m, 15); }
    else sum = bays;
    if (opp == OPP_POLICE) sum = 0;
    if (opp == OPP_PIRATE) { if (difficulty < NORMAL) sum = (sum * 4) / 5; else sum = sum / difficulty; }
    if (sum < 1) sum = 1;
    int i = 0;
    while (i < sum) {
      int j = rnd(MAXTRADEITEM);
      int kk = 1 + rnd(10 - j);
      if (i + kk > sum) kk = sum - i;
      o.cargo[j] += kk;
      i += kk;
    }
  }
  o.fuel = st.fuelTanks;
  o.tribbles = 0;
  // weapons
  if (st.weaponSlots <= 0) d = 0;
  else if (st.weaponSlots <= 1) d = 1;
  else if (difficulty <= HARD) {
    d = 1 + rnd(st.weaponSlots);
    if (d < st.weaponSlots) {
      if (tries > 4 && difficulty >= HARD) ++d;
      else if (tries > 3 || difficulty >= HARD) d += rnd(2);
    }
  } else d = st.weaponSlots;
  for (int i = 0; i < MAXWEAPON; ++i) o.weapon[i] = -1;
  for (int i = 0; i < d && i < MAXWEAPON; ++i) {
    int f = 0;
    for (int e = 0; e < tries; ++e) {
      int kk = rnd(100), j = 0, sum = Weapontype[0].chance;
      while (kk < sum) {
        if (j >= 3 - 1) break;
        ++j;
        sum += Weapontype[j].chance;
      }
      if (j > f) f = j;
    }
    o.weapon[i] = f;
  }
  // shields
  if (st.shieldSlots <= 0) d = 0;
  else if (difficulty <= HARD) {
    d = rnd(st.shieldSlots + 1);
    if (d < st.shieldSlots) {
      if (tries > 3) ++d;
      else if (tries > 1) d += rnd(2);
    }
  } else d = st.shieldSlots;
  for (int i = 0; i < MAXSHIELD; ++i) { o.shield[i] = -1; o.shieldStrength[i] = 0; }
  for (int i = 0; i < d && i < MAXSHIELD; ++i) {
    int f = 0;
    for (int e = 0; e < tries; ++e) {
      int kk = rnd(100), j = 0, sum = Shieldtype[0].chance;
      while (kk < sum) {
        if (j >= 2 - 1) break;
        ++j;
        sum += Shieldtype[j].chance;
      }
      if (j > f) f = j;
    }
    o.shield[i] = f;
    long best = 0;
    for (int j = 0; j < 5; ++j) { long e = 1 + rnd((int)Shieldtype[f].power); if (e > best) best = e; }
    o.shieldStrength[i] = best;
  }
  // hull
  if (o.shield[0] >= 0 && rnd(10) <= 7) o.hull = st.hull;
  else {
    long best = 0;
    for (int i = 0; i < 5; ++i) { long e = 1 + rnd((int)st.hull); if (e > best) best = e; }
    o.hull = best;
  }
  if (opp == OPP_MANTIS) o.hull = st.hull;
  // crew
  o.crew[0] = MAXCREWMEMBER;
  Crew& c = merc[o.crew[0]];
  c.pilot = 1 + rnd(MAXSKILL); c.fighter = 1 + rnd(MAXSKILL); c.trader = 1 + rnd(MAXSKILL); c.engineer = 1 + rnd(MAXSKILL);
  if (warpSystem == KRAVATSYSTEM && wildStatus == 1 && (rnd(10) < difficulty + 1)) c.engineer = MAXSKILL;
  if (difficulty <= HARD) {
    d = 1 + rnd(st.crewQuarters);
    if (difficulty >= HARD && d < st.crewQuarters) ++d;
  } else d = st.crewQuarters;
  for (int i = 1; i < MAXCREW; ++i) o.crew[i] = -1;
  for (int i = 1; i < d && i < MAXCREW; ++i) o.crew[i] = rnd(MAXCREWMEMBER);
}

// ---------------------------------------------------------------- trader helpers
bool Game::hasTradeableItems(const Ship& s, int op) const {
  for (int i = 0; i < MAXTRADEITEM; ++i) {
    bool ok = false;
    if (s.cargo[i] > 0 && op == TRADERSELL && buyPrice[i] > 0) ok = true;
    else if (s.cargo[i] > 0 && op == TRADERBUY && sellPrice[i] > 0) ok = true;
    if (policeRecordScore < DUBIOUSSCORE && i != FIREARMS && i != NARCOTICS) ok = false;
    else if (policeRecordScore >= DUBIOUSSCORE && (i == FIREARMS || i == NARCOTICS)) ok = false;
    if (ok) return true;
  }
  return false;
}
int Game::randomTradeableItem(const Ship& s, int op) {
  auto good = [&](int j) {
    bool price = (op == TRADERSELL && buyPrice[j] > 0) || (op == TRADERBUY && sellPrice[j] > 0);
    bool legal = (policeRecordScore < DUBIOUSSCORE && (j == FIREARMS || j == NARCOTICS)) ||
                 (policeRecordScore >= DUBIOUSSCORE && j != FIREARMS && j != NARCOTICS);
    return s.cargo[j] > 0 && price && legal;
  };
  for (int i = 0; i < 10; ++i) { int j = rnd(MAXTRADEITEM); if (good(j)) return j; }
  for (int j = 0; j < MAXTRADEITEM; ++j) if (good(j)) return j;
  return 0;
}

// ---------------------------------------------------------------- the journey
void Game::travel() {
  ++travelSeq;
  bool pirate = false, trader = false, police = false, mantis = false;
  bool haveMilitaryLaser = hasWeapon(ship, MILITARYLASERWEAPON, true);
  bool haveReflective = hasShield(ship, REFLECTIVESHIELD);
  phase = PH_DOCKED;

  if (possibleToGoThroughRip && experimentStatus == 12 && fabricRipProbability > 0 &&
      (rnd(100) < fabricRipProbability || fabricRipProbability == 25)) {
    say("You flew through a tear in space-time! You come out somewhere else.");
    warpSystem = rnd(MAXSYSTEMS);
  }
  possibleToGoThroughRip = false;

  int startClicks = clicks;
  --clicks;
  while (clicks > 0) {
    // the engineer repairs the hull a bit
    long rep = rnd(engineerSkill(ship)) >> 1;
    ship.hull += rep;
    if (ship.hull > hullStrength()) { rep = ship.hull - hullStrength(); ship.hull = hullStrength(); }
    else rep = 0;
    rep = 2 * rep;
    for (int i = 0; i < MAXSHIELD; ++i) {
      if (ship.shield[i] < 0) break;
      ship.shieldStrength[i] += rep;
      if (ship.shieldStrength[i] > Shieldtype[ship.shield[i]].power) {
        rep = ship.shieldStrength[i] - Shieldtype[ship.shield[i]].power;
        ship.shieldStrength[i] = Shieldtype[ship.shield[i]].power;
      } else rep = 0;
    }

    if (clicks == 1 && warpSystem == ACAMARSYSTEM && monsterStatus == 1) {
      setupFixedOpponent(0);
      encounterType = cloaked(ship, opponent) ? SPACEMONSTERIGNORE : SPACEMONSTERATTACK;
      phase = PH_ENCOUNTER; return;
    }
    if (clicks == 20 && sys[warpSystem].special == SCARABDESTROYED && scarabStatus == 1 && arrivedViaWormhole) {
      setupFixedOpponent(1);
      encounterType = cloaked(ship, opponent) ? SCARABIGNORE : SCARABATTACK;
      phase = PH_ENCOUNTER; return;
    }
    if (clicks == 1 && warpSystem == ZALKONSYSTEM && dragonflyStatus == 4) {
      setupFixedOpponent(2);
      encounterType = cloaked(ship, opponent) ? DRAGONFLYIGNORE : DRAGONFLYATTACK;
      phase = PH_ENCOUNTER; return;
    }

    const PoliticsInfo& pol = Politics[sys[warpSystem].politics];
    if (warpSystem == GEMULONSYSTEM && invasionStatus > 7) {
      if (rnd(10) > 4) mantis = true;
    } else {
      int test = rnd(44 - (2 * difficulty));
      if (ship.type == 0) test *= 2;
      if (test < pol.strengthPirates && !raided) pirate = true;
      else if (test < pol.strengthPirates + strengthPolice(warpSystem)) police = true;
      else if (test < pol.strengthPirates + strengthPolice(warpSystem) + pol.strengthTraders) trader = true;
      else if (wildStatus == 1 && warpSystem == KRAVATSYSTEM) {
        int r = rnd(100);
        if (difficulty <= EASY && r < 25) police = true;
        else if (difficulty == NORMAL && r < 33) police = true;
        else if (difficulty > NORMAL && r < 50) police = true;
      }
      if (!(trader || police || pirate))
        if (artifactOnBoard && rnd(20) <= 3) mantis = true;
    }

    if (police) {
      generateOpponent(OPP_POLICE);
      encounterType = POLICEIGNORE;
      if (cloaked(ship, opponent)) encounterType = POLICEIGNORE;
      else if (policeRecordScore < DUBIOUSSCORE) {
        if (totalWeapons(opponent, -1, -1) <= 0) {
          if (cloaked(opponent, ship)) encounterType = POLICEIGNORE;
          else encounterType = POLICEFLEE;
        }
        if (reputationScore < AVERAGESCORE) encounterType = POLICEATTACK;
        else if (rnd(ELITESCORE) > (reputationScore / (1 + opponent.type))) encounterType = POLICEATTACK;
        else if (cloaked(opponent, ship)) encounterType = POLICEIGNORE;
        else encounterType = POLICEFLEE;
      } else if (policeRecordScore >= DUBIOUSSCORE && policeRecordScore < CLEANSCORE && !inspected) {
        encounterType = POLICEINSPECTION;
        inspected = true;
      } else if (policeRecordScore < LAWFULSCORE) {
        if (rnd(12 - difficulty) < 1 && !inspected) { encounterType = POLICEINSPECTION; inspected = true; }
      } else {
        if (rnd(40) == 1 && !inspected) { encounterType = POLICEINSPECTION; inspected = true; }
      }
      if (encounterType == POLICEFLEE && opponent.type > ship.type) {
        encounterType = policeRecordScore < DUBIOUSSCORE ? POLICEATTACK : POLICEINSPECTION;
      }
      if (encounterType == POLICEIGNORE && cloaked(opponent, ship)) { --clicks; police = false; continue; }
      if (alwaysIgnorePolice && (encounterType == POLICEIGNORE || encounterType == POLICEFLEE)) { --clicks; police = false; continue; }
      phase = PH_ENCOUNTER; return;
    } else if (pirate || mantis) {
      generateOpponent(mantis ? OPP_MANTIS : OPP_PIRATE);
      if (cloaked(ship, opponent)) encounterType = PIRATEIGNORE;
      else if (opponent.type >= 7 || rnd(ELITESCORE) > (reputationScore * 4) / (1 + opponent.type)) encounterType = PIRATEATTACK;
      else encounterType = PIRATEFLEE;
      if (mantis) encounterType = PIRATEATTACK;
      if (encounterType == PIRATEFLEE && opponent.type > ship.type) encounterType = PIRATEATTACK;
      if ((encounterType == PIRATEIGNORE || encounterType == PIRATEFLEE) && cloaked(opponent, ship)) { --clicks; pirate = mantis = false; continue; }
      if (alwaysIgnorePirates && (encounterType == PIRATEIGNORE || encounterType == PIRATEFLEE)) { --clicks; pirate = mantis = false; continue; }
      phase = PH_ENCOUNTER; return;
    } else if (trader) {
      generateOpponent(OPP_TRADER);
      encounterType = TRADERIGNORE;
      if (cloaked(ship, opponent)) encounterType = TRADERIGNORE;
      else if (policeRecordScore <= CRIMINALSCORE) {
        if (rnd(ELITESCORE) <= (reputationScore * 10) / (1 + opponent.type)) {
          encounterType = cloaked(opponent, ship) ? TRADERIGNORE : TRADERFLEE;
        }
      }
      if (encounterType == TRADERIGNORE && rnd(1000) < 100) {
        if (filledCargoBays() < totalCargoBays() && hasTradeableItems(opponent, TRADERSELL)) encounterType = TRADERSELL;
        if (hasTradeableItems(ship, TRADERBUY) && encounterType != TRADERSELL) encounterType = TRADERBUY;
      }
      if ((encounterType == TRADERIGNORE || encounterType == TRADERFLEE || encounterType == TRADERSELL ||
           encounterType == TRADERBUY) && cloaked(opponent, ship)) { --clicks; trader = false; continue; }
      if (alwaysIgnoreTraders && (encounterType == TRADERIGNORE || encounterType == TRADERFLEE)) { --clicks; trader = false; continue; }
      if (alwaysIgnoreTradeInOrbit && (encounterType == TRADERBUY || encounterType == TRADERSELL)) { --clicks; trader = false; continue; }
      phase = PH_ENCOUNTER; return;
    } else if (days > 10 && rnd(1000) < 5) {
      int rare = rnd(6);
      switch (rare) {
        case 0:
          if (!(veryRareEncounter & 1)) {
            veryRareEncounter += 1;
            encounterType = MARIECELESTEENCOUNTER;
            generateOpponent(OPP_TRADER);
            for (int i = 0; i < MAXTRADEITEM; ++i) opponent.cargo[i] = 0;
            opponent.cargo[NARCOTICS] = (int)lmin(Shiptype[opponent.type].cargoBays, 5);
            phase = PH_ENCOUNTER; return;
          }
          break;
        case 1:
          if (haveReflective && merc[0].pilot < 10 && policeRecordScore > CRIMINALSCORE && !(veryRareEncounter & 2)) {
            veryRareEncounter += 2; encounterType = CAPTAINAHABENCOUNTER; generateOpponent(OPP_FAMOUS);
            phase = PH_ENCOUNTER; return;
          }
          break;
        case 2:
          if (haveMilitaryLaser && merc[0].engineer < 10 && policeRecordScore > CRIMINALSCORE && !(veryRareEncounter & 4)) {
            veryRareEncounter += 4; encounterType = CAPTAINCONRADENCOUNTER; generateOpponent(OPP_FAMOUS);
            phase = PH_ENCOUNTER; return;
          }
          break;
        case 3:
          if (haveMilitaryLaser && merc[0].trader < 10 && policeRecordScore > CRIMINALSCORE && !(veryRareEncounter & 8)) {
            veryRareEncounter |= 8; encounterType = CAPTAINHUIEENCOUNTER; generateOpponent(OPP_FAMOUS);
            phase = PH_ENCOUNTER; return;
          }
          break;
        case 4:
          if (!(veryRareEncounter & 16)) {
            veryRareEncounter |= 16; encounterType = BOTTLEOLDENCOUNTER; generateOpponent(OPP_TRADER);
            opponent.type = BOTTLETYPE; opponent.hull = 10;
            phase = PH_ENCOUNTER; return;
          }
          break;
        case 5:
          if (!(veryRareEncounter & 32)) {
            veryRareEncounter |= 32; encounterType = BOTTLEGOODENCOUNTER; generateOpponent(OPP_TRADER);
            opponent.type = BOTTLETYPE; opponent.hull = 10;
            phase = PH_ENCOUNTER; return;
          }
          break;
      }
    }
    --clicks;
  }

  if (justLootedMarie) {
    generateOpponent(OPP_POLICE);
    encounterType = POSTMARIEPOLICEENCOUNTER;
    justLootedMarie = false;
    clicks++;
    phase = PH_ENCOUNTER;
    return;
  }

  // arrival
  say(startClicks > 20 ? std::string("Uneventful trip to ") + SolarSystemName[sys[warpSystem].nameIndex] + "."
                       : std::string("You arrive at ") + SolarSystemName[sys[warpSystem].nameIndex] + ".");
  if (debt >= DEBTWARNING) say("Warning: your debt is getting large. Pay it back before it passes 100,000 cr.");
  if (debt > 0 && days % 5 == 0) say("Reminder: you owe " + num(debt) + " cr.");
  arrival();

  if (reactorStatus == 2) say("The reactor is consuming fuel fast. Hurry to Nix.");
  else if (reactorStatus == 16) say("The reactor makes a worrying noise. Deliver it soon!");
  else if (reactorStatus == 18) say("Smoke is coming from the reactor. This is your last warning!");
  if (reactorStatus == 20) {
    say("The reactor meltdown destroys your ship!");
    reactorStatus = 0;
    if (escapePod) { escapeWithPod(); return; }
    say("Your ship is destroyed.");
    endGame(KILLED);
    return;
  }
  if (trackedSystem == merc[0].curSystem) trackedSystem = -1;

  bool foodOnBoard = false;
  long prevTribbles = ship.tribbles;
  if (ship.tribbles > 0 && reactorStatus > 0 && reactorStatus < 21) {
    ship.tribbles /= 2;
    if (ship.tribbles < 10) { ship.tribbles = 0; say("The radiation killed all your tribbles."); }
    else say("The reactor's radiation kills half your tribbles.");
  } else if (ship.tribbles > 0 && ship.cargo[NARCOTICS] > 0) {
    ship.tribbles = 1 + rnd(3);
    int j = 1 + rnd(3);
    int i = (int)lmin(j, ship.cargo[NARCOTICS]);
    buyingPrice[NARCOTICS] = (buyingPrice[NARCOTICS] * (ship.cargo[NARCOTICS] - i)) / ship.cargo[NARCOTICS];
    ship.cargo[NARCOTICS] -= i;
    ship.cargo[FURS] += i;
    say("The tribbles ate narcotics and turned it into furs. Most of them died.");
  } else if (ship.tribbles > 0 && ship.cargo[FOOD] > 0) {
    ship.tribbles += 100 + rnd(ship.cargo[FOOD] * 100);
    int i = rnd(ship.cargo[FOOD]);
    buyingPrice[FOOD] = (buyingPrice[FOOD] * i) / ship.cargo[FOOD];
    ship.cargo[FOOD] = i;
    say("The tribbles ate some of your food and multiplied.");
    foodOnBoard = true;
  }
  if (ship.tribbles > 0 && ship.tribbles < MAXTRIBBLES)
    ship.tribbles += 1 + rnd((int)lmax(1, (ship.tribbles >> (foodOnBoard ? 0 : 1))));
  if (ship.tribbles > MAXTRIBBLES) ship.tribbles = MAXTRIBBLES;
  if ((prevTribbles < 100 && ship.tribbles >= 100) || (prevTribbles < 1000 && ship.tribbles >= 1000) ||
      (prevTribbles < 10000 && ship.tribbles >= 10000) || (prevTribbles < 50000 && ship.tribbles >= 50000)) {
    say(ship.tribbles >= MAXTRIBBLES ? "A dangerous number of tribbles is on board." :
        "Your ship now carries " + num(ship.tribbles) + " tribbles.");
  }
  tribbleMessage = false;

  ship.hull += rnd(engineerSkill(ship));
  if (ship.hull > hullStrength()) ship.hull = hullStrength();

  bool tryAutoRepair = true;
  if (autoFuel) {
    buyFuel(999);
    if (fuel() < fuelTanks()) {
      if (autoRepair && ship.hull < hullStrength()) { say("You couldn't afford a full tank or full repairs."); tryAutoRepair = false; }
      else say("You couldn't afford a full tank.");
    }
  }
  if (autoRepair && tryAutoRepair) {
    buyRepairs(9999);
    if (ship.hull < hullStrength()) say("You couldn't afford full repairs.");
  }

  if (merc[0].curSystem == OGSYSTEM) {
    int i = 0;
    while (i < MAXTRADEITEM) { if (ship.cargo[i] != 1) break; ++i; }
    if (i >= MAXTRADEITEM) {
      say("Og's trade ritual is complete: a lightning shield for one of each good!");
      int slot = firstEmptySlot(Shiptype[ship.type].shieldSlots, ship.shield);
      if (slot >= 0) {
        ship.shield[slot] = LIGHTNINGSHIELD;
        ship.shieldStrength[slot] = Shieldtype[LIGHTNINGSHIELD].power;
        for (int k = 0; k < MAXTRADEITEM; ++k) { ship.cargo[k] = 0; buyingPrice[k] = 0; }
      }
    }
  }
  for (int i = 0; i < MAXTRADEITEM; ++i) if (ship.cargo[i] < 0) ship.cargo[i] = 0;
  cur().visited = true;
  phase = PH_DOCKED;
}

// ---------------------------------------------------------------- pod, prison
void Game::escapeWithPod() {
  say("Your escape pod is activated. You escape to the nearest system.");
  if (scarabStatus == 3) scarabStatus = 0;
  arrival();
  if (reactorStatus > 0 && reactorStatus < 21) { say("The reactor is destroyed with your ship."); reactorStatus = 0; }
  if (japoriDiseaseStatus == 1) { say("The antidote was destroyed with your ship."); japoriDiseaseStatus = 0; }
  if (artifactOnBoard) { say("The alien artifact was lost with your ship."); artifactOnBoard = false; }
  if (jarekStatus == 1) { say("Ambassador Jarek is taken home."); jarekStatus = 0; }
  if (wildStatus == 1) {
    say("Jonathan Wild is arrested; your record suffers.");
    policeRecordScore += CAUGHTWITHWILDSCORE;
    addNews(WILDARRESTED);
    wildStatus = 0;
  }
  if (ship.tribbles > 0) { say("The tribbles survive in the escape pod?! Not for long."); ship.tribbles = 0; }
  if (insurance) { say("Your insurance pays out."); credits += currentShipPriceWithoutCargo(true); }
  say("A new Flea is built for you (500 cr.).");
  if (credits > 500) credits -= 500;
  else { debt += (500 - credits); credits = 0; }
  incDays(3);
  createFlea();
  phase = PH_DOCKED;
}

void Game::arrested() {
  long fine = ((1 + (((currentWorth() * lmin(80, -policeRecordScore)) / 100) / 500)) * 500);
  if (wildStatus == 1) fine = (long)(fine * 1.05);
  long prison = lmax(30, -policeRecordScore);
  say("You are arrested.");
  say("You are convicted to " + num(prison) + " days in prison and a fine of " + num(fine) + " credits.");
  if (ship.cargo[NARCOTICS] > 0 || ship.cargo[FIREARMS] > 0) {
    say("The police impound your illegal goods.");
    ship.cargo[NARCOTICS] = 0; ship.cargo[FIREARMS] = 0;
    buyingPrice[NARCOTICS] = 0; buyingPrice[FIREARMS] = 0;
  }
  if (insurance) { say("Your insurance is canceled."); insurance = false; noClaim = 0; }
  if (ship.crew[1] >= 0) { say("Your mercenaries leave you."); for (int i = 1; i < MAXCREW; ++i) ship.crew[i] = -1; }
  if (japoriDiseaseStatus == 1) { say("The police confiscate the antidote."); japoriDiseaseStatus = 2; }
  if (jarekStatus == 1) { say("Ambassador Jarek is taken home."); jarekStatus = 0; }
  if (wildStatus == 1) { say("Jonathan Wild is arrested too."); addNews(WILDARRESTED); wildStatus = 0; }
  if (reactorStatus > 0 && reactorStatus < 21) { say("The police confiscate the reactor."); reactorStatus = 0; }
  arrival();
  incDays((int)prison);
  if (credits >= fine) credits -= fine;
  else {
    credits += currentShipPrice(true);
    if (credits >= fine) credits -= fine; else credits = 0;
    say("Your ship is sold to pay the fine.");
    if (ship.tribbles > 0) { say("The tribbles are sold with the ship."); ship.tribbles = 0; }
    say("You are given a Flea.");
    createFlea();
  }
  policeRecordScore = DUBIOUSSCORE;
  if (debt > 0) {
    if (credits >= debt) { credits -= debt; debt = 0; }
    else { debt -= credits; credits = 0; }
  }
  for (long i = 0; i < prison; ++i) payInterest();
  phase = PH_DOCKED;
}

void Game::scoop() {
  if (difficulty >= NORMAL && rnd(difficulty) != 1) return;
  int d = rnd(MAXTRADEITEM);
  if (d >= 5) d = rnd(MAXTRADEITEM);
  if (filledCargoBays() < totalCargoBays()) {
    ++ship.cargo[d];
    say(std::string("You scoop up a drifting canister of ") + Tradeitem[d].name + ".");
  } else {
    say(std::string("A canister of ") + Tradeitem[d].name + " drifts by, but you have no room.");
  }
}

// ---------------------------------------------------------------- combat
long Game::totalWeapons(const Ship& s, int minW, int maxW) const {
  long j = 0;
  for (int i = 0; i < MAXWEAPON; ++i) {
    if (s.weapon[i] < 0) break;
    if ((minW != -1 && s.weapon[i] < minW) || (maxW != -1 && s.weapon[i] > maxW)) continue;
    j += Weapontype[s.weapon[i]].power;
  }
  return j;
}

bool Game::executeAttack(Ship& att, Ship& def, bool flees, bool cmdUnderAttack) {
  if (difficulty == BEGINNER && cmdUnderAttack && flees) return false;
  if (rnd(fighterSkill(att) + Shiptype[def.type].size) < (flees ? 2 : 1) * rnd(5 + (pilotSkill(def) >> 1))) return false;
  long damage;
  if (totalWeapons(att, -1, -1) <= 0) damage = 0;
  else if (def.type == SCARABTYPE) {
    long pm = totalWeapons(att, PULSELASERWEAPON, PULSELASERWEAPON) + totalWeapons(att, MORGANLASERWEAPON, MORGANLASERWEAPON);
    damage = pm <= 0 ? 0 : rnd((int)(pm * (100 + 2 * engineerSkill(att)) / 100));
  } else damage = rnd((int)(totalWeapons(att, -1, -1) * (100 + 2 * engineerSkill(att)) / 100));
  if (damage <= 0) return false;
  if (cmdUnderAttack && reactorStatus > 0 && reactorStatus < 21) {
    if (difficulty < NORMAL) damage = (long)(damage * (1 + (difficulty + 1) * 0.25));
    else damage = (long)(damage * (1 + (difficulty + 1) * 0.33));
  }
  for (int i = 0; i < MAXSHIELD; ++i) {
    if (def.shield[i] < 0) break;
    if (damage <= def.shieldStrength[i]) { def.shieldStrength[i] -= damage; damage = 0; break; }
    damage -= def.shieldStrength[i];
    def.shieldStrength[i] = 0;
  }
  if (damage > 0) {
    damage -= rnd(engineerSkill(def));
    if (damage <= 0) damage = 1;
    long cap = (cmdUnderAttack && scarabStatus == 3 ? hullStrength() : Shiptype[def.type].hull) /
               (cmdUnderAttack ? lmax(1, (IMPOSSIBLE - difficulty)) : 2);
    damage = lmin(damage, cap);
    def.hull -= damage;
    if (def.hull < 0) def.hull = 0;
  }
  return true;
}

std::string Game::opponentName() const {
  if (encPolice(encounterType) || encounterType == POSTMARIEPOLICEENCOUNTER) return "police ship";
  if (encPirate(encounterType)) return opponent.type == MANTISTYPE ? "alien ship" : "pirate ship";
  if (encTrader(encounterType)) return "trader ship";
  if (encMonster(encounterType)) return "space monster";
  if (encDragonfly(encounterType)) return "Dragonfly";
  if (encScarab(encounterType)) return "Scarab";
  if (encFamous(encounterType)) return "Captain";
  if (encounterType == MARIECELESTEENCOUNTER) return "Marie Celeste";
  return "bottle";
}

bool Game::executeAction(bool commanderFlees) {
  bool cmdHit = false, oppHit = false;
  long oppHullBefore = opponent.hull, shipHullBefore = ship.hull;
  int et = encounterType;
  if (et == PIRATEATTACK || et == POLICEATTACK || et == TRADERATTACK || et == SPACEMONSTERATTACK ||
      et == DRAGONFLYATTACK || et == POSTMARIEPOLICEENCOUNTER || et == SCARABATTACK || et == FAMOUSCAPATTACK)
    cmdHit = executeAttack(opponent, ship, commanderFlees, true);
  if (!commanderFlees) {
    if (et == POLICEFLEE || et == TRADERFLEE || et == PIRATEFLEE) oppHit = executeAttack(ship, opponent, true, false);
    else oppHit = executeAttack(ship, opponent, false, false);
  }

  if (ship.hull <= 0 && opponent.hull <= 0) {
    if (escapePod) { escapeWithPod(); return true; }
    say("You and your opponent are both destroyed.");
    endGame(KILLED);
    return false;
  } else if (opponent.hull <= 0) {
    if (encPirate(et) && opponent.type != MANTISTYPE && policeRecordScore >= DUBIOUSSCORE)
      say("You destroy the " + opponentName() + " and earn a bounty of " + num(bounty(opponent)) + " cr.");
    else say("You destroy the " + opponentName() + ".");
    if (encPolice(et)) { ++policeKills; policeRecordScore += KILLPOLICESCORE; }
    else if (encFamous(et)) {
      if (reputationScore < DANGEROUSREP) reputationScore = DANGEROUSREP; else reputationScore += 100;
      replaceNews(latestNews(), latestNews() + 10);
    } else if (encPirate(et)) {
      if (opponent.type != MANTISTYPE) {
        credits += bounty(opponent);
        policeRecordScore += KILLPIRATESCORE;
        scoop();
      }
      ++pirateKills;
    } else if (encTrader(et)) {
      ++traderKills;
      policeRecordScore += KILLTRADERSCORE;
      scoop();
    } else if (encMonster(et)) { ++pirateKills; policeRecordScore += KILLPIRATESCORE; monsterStatus = 2; }
    else if (encDragonfly(et)) { ++pirateKills; policeRecordScore += KILLPIRATESCORE; dragonflyStatus = 5; }
    else if (encScarab(et)) { ++pirateKills; policeRecordScore += KILLPIRATESCORE; scarabStatus = 2; }
    reputationScore += 1 + (opponent.type >> 1);
    return false;
  } else if (ship.hull <= 0) {
    if (escapePod) { escapeWithPod(); return true; }
    say("Your ship is destroyed.");
    endGame(KILLED);
    return false;
  }

  if (commanderFlees) {
    if (difficulty == BEGINNER) {
      say("You escaped.");
      if (encMonster(et)) monsterHull = opponent.hull;
      return false;
    } else if ((rnd(7) + (pilotSkill(ship) / 3)) * 2 >= rnd(pilotSkill(opponent)) * (2 + difficulty)) {
      say(cmdHit ? "You escaped, but not without damage." : "You escaped.");
      if (encMonster(et)) monsterHull = opponent.hull;
      return false;
    }
  } else if (et == POLICEFLEE || et == TRADERFLEE || et == PIRATEFLEE || et == TRADERSURRENDER || et == PIRATESURRENDER) {
    if (rnd(pilotSkill(ship)) * 4 <= rnd(7 + (pilotSkill(opponent) / 3)) * 2) {
      say("Your opponent got away.");
      return false;
    }
  }

  int prev = encounterType;
  if (opponent.hull < oppHullBefore) {
    if (encPolice(encounterType)) {
      if (opponent.hull < (oppHullBefore >> 1)) {
        if (ship.hull < (shipHullBefore >> 1)) { if (rnd(10) > 5) encounterType = POLICEFLEE; }
        else encounterType = POLICEFLEE;
      }
    } else if (encounterType == POSTMARIEPOLICEENCOUNTER) {
      encounterType = POLICEATTACK;
    } else if (encPirate(encounterType)) {
      if (opponent.hull < (oppHullBefore * 2) / 3) {
        if (ship.hull < (shipHullBefore * 2) / 3) { if (rnd(10) > 3) encounterType = PIRATEFLEE; }
        else {
          encounterType = PIRATEFLEE;
          if (rnd(10) > 8 && opponent.type < MAXSHIPTYPE) encounterType = PIRATESURRENDER;
        }
      }
    } else if (encTrader(encounterType)) {
      if (opponent.hull < (oppHullBefore * 2) / 3) {
        encounterType = rnd(10) > 3 ? TRADERSURRENDER : TRADERFLEE;
      } else if (opponent.hull < (oppHullBefore * 9) / 10) {
        if (ship.hull < (shipHullBefore * 2) / 3) { if (rnd(10) > 7) encounterType = TRADERFLEE; }
        else if (ship.hull < (shipHullBefore * 9) / 10) { if (rnd(10) > 3) encounterType = TRADERFLEE; }
        else encounterType = TRADERFLEE;
      }
    }
  }

  std::string who = prev == POSTMARIEPOLICEENCOUNTER ? "police ship" : opponentName();
  if (cmdHit) say("The " + who + " hits you.");
  if (!(prev == POLICEFLEE || prev == TRADERFLEE || prev == PIRATEFLEE) && !cmdHit) say("The " + who + " missed you.");
  if (oppHit) say("You hit the " + who + ".");
  if (!commanderFlees && !oppHit) say("You missed the " + who + ".");
  if (prev == POLICEFLEE || prev == TRADERFLEE || prev == PIRATEFLEE) say("The " + who + " didn't get away.");
  if (commanderFlees) say("The " + who + " is still following you.");
  return true;
}

// ---------------------------------------------------------------- encounter interface
std::vector<int> Game::encounterActions() const {
  std::vector<int> a;
  int e = encounterType;
  if (e == POLICEINSPECTION) { a = {ACT_ATTACK, ACT_FLEE, ACT_SUBMIT, ACT_BRIBE}; }
  else if (e == POSTMARIEPOLICEENCOUNTER) { a = {ACT_ATTACK, ACT_FLEE, ACT_YIELD, ACT_BRIBE}; }
  else if (e == POLICEFLEE || e == TRADERFLEE || e == PIRATEFLEE) { a = {ACT_ATTACK, ACT_IGNORE}; }
  else if (e == PIRATEATTACK || e == POLICEATTACK || e == SCARABATTACK) { a = {ACT_ATTACK, ACT_FLEE, ACT_SURRENDER}; }
  else if (e == FAMOUSCAPATTACK) { a = {ACT_ATTACK, ACT_FLEE}; }
  else if (e == TRADERATTACK || e == SPACEMONSTERATTACK || e == DRAGONFLYATTACK) { a = {ACT_ATTACK, ACT_FLEE}; }
  else if (e == TRADERIGNORE || e == POLICEIGNORE || e == PIRATEIGNORE || e == SPACEMONSTERIGNORE ||
           e == DRAGONFLYIGNORE || e == SCARABIGNORE) { a = {ACT_ATTACK, ACT_IGNORE}; }
  else if (e == TRADERSURRENDER || e == PIRATESURRENDER) { a = {ACT_ATTACK, ACT_PLUNDER}; }
  else if (e == MARIECELESTEENCOUNTER) { a = {ACT_BOARD, ACT_IGNORE}; }
  else if (encFamous(e)) { a = {ACT_ATTACK, ACT_IGNORE, ACT_MEET}; }
  else if (e == BOTTLEOLDENCOUNTER || e == BOTTLEGOODENCOUNTER) { a = {ACT_DRINK, ACT_IGNORE}; }
  else if (e == TRADERSELL || e == TRADERBUY) { a = {ACT_ATTACK, ACT_IGNORE, ACT_TRADE}; }
  return a;
}

const char* Game::actionLabel(int act) const {
  switch (act) {
    case ACT_ATTACK: return "Attack";
    case ACT_FLEE: return "Flee";
    case ACT_IGNORE: return encounterType == POLICEFLEE || encounterType == TRADERFLEE || encounterType == PIRATEFLEE
                             ? "Let it go" : "Ignore";
    case ACT_SURRENDER: return "Surrender";
    case ACT_SUBMIT: return "Submit";
    case ACT_BRIBE: return "Bribe";
    case ACT_PLUNDER: return "Plunder";
    case ACT_TRADE: return "Trade";
    case ACT_YIELD: return "Yield";
    case ACT_MEET: return "Meet";
    case ACT_BOARD: return "Board";
    case ACT_DRINK: return "Drink";
  }
  return "";
}

std::string Game::encounterText() const {
  int e = encounterType;
  std::string kind = opponentName();
  std::string head;
  if (e == MARIECELESTEENCOUNTER) head = "You encounter the Marie Celeste.";
  else if (e == BOTTLEOLDENCOUNTER || e == BOTTLEGOODENCOUNTER) head = "You find a floating bottle.";
  else if (encFamous(e)) head = "You meet a famous captain.";
  else if (e == POSTMARIEPOLICEENCOUNTER) head = "You are stopped by a police ship.";
  else head = "You encounter a " + std::string(Shiptype[opponent.type].name) + " class " + kind + ".";
  std::string t;
  if (e == POLICEINSPECTION) t = "The police summon you to submit to an inspection.";
  else if (e == POSTMARIEPOLICEENCOUNTER) t = "\"We know you removed illegal goods from the Marie Celeste. Give them up at once!\"";
  else if (e == POLICEATTACK && policeRecordScore > CRIMINALSCORE) t = "The police hail they want you to surrender.";
  else if (e == POLICEFLEE || e == TRADERFLEE || e == PIRATEFLEE) t = "Your opponent is fleeing.";
  else if (e == PIRATEATTACK || e == POLICEATTACK || e == TRADERATTACK || e == SPACEMONSTERATTACK ||
           e == DRAGONFLYATTACK || e == SCARABATTACK || e == FAMOUSCAPATTACK) t = "Your opponent attacks.";
  else if (e == TRADERIGNORE || e == POLICEIGNORE || e == SPACEMONSTERIGNORE || e == DRAGONFLYIGNORE ||
           e == PIRATEIGNORE || e == SCARABIGNORE) t = cloaked(ship, opponent) ? "It doesn't notice you." : "It ignores you.";
  else if (e == TRADERSELL || e == TRADERBUY) t = "You are hailed with an offer to trade goods.";
  else if (e == TRADERSURRENDER || e == PIRATESURRENDER) t = "Your opponent hails that he surrenders to you.";
  else if (e == MARIECELESTEENCOUNTER) t = "The Marie Celeste appears to be completely abandoned.";
  else if (encFamous(e) && e != FAMOUSCAPATTACK) t = "The Captain requests a brief meeting with you.";
  else if (e == BOTTLEOLDENCOUNTER || e == BOTTLEGOODENCOUNTER) t = "It appears to be a rare bottle of Captain Marmoset's Skill Tonic!";
  return head + "\n" + t;
}

void Game::endEncounterContinue() { travel(); }

Result Game::encounterAction(int act, bool confirmed) {
  if (phase != PH_ENCOUNTER) return RS_FAIL;
  int e = encounterType;
  switch (act) {
    case ACT_ATTACK: {
      if (totalWeapons(ship, -1, -1) <= 0) { say("You have no weapons!"); return RS_FAIL; }
      if (e == POLICEINSPECTION && ship.cargo[FIREARMS] <= 0 && ship.cargo[NARCOTICS] <= 0 && !confirmed) {
        confirmText = "You have no illegal goods, so inspection is harmless. Attack the police anyway?";
        return RS_NEEDCONFIRM;
      }
      if ((encPolice(e) || e == POSTMARIEPOLICEENCOUNTER) && policeRecordScore > CRIMINALSCORE && !confirmed) {
        confirmText = "Are you sure you want to attack the police? Your record is clean.";
        return RS_NEEDCONFIRM;
      }
      if ((e == TRADERIGNORE || e == TRADERBUY || e == TRADERSELL) && policeRecordScore >= CLEANSCORE && !confirmed) {
        confirmText = "Attacking an innocent trader will damage your police record. Attack?";
        return RS_NEEDCONFIRM;
      }
      if (encFamous(e) && e != FAMOUSCAPATTACK && !confirmed) {
        confirmText = "Famous captains are very dangerous. Are you sure you want to attack?";
        return RS_NEEDCONFIRM;
      }
      if (encPolice(e) || e == POSTMARIEPOLICEENCOUNTER) {
        if (policeRecordScore > CRIMINALSCORE) policeRecordScore = CRIMINALSCORE;
        policeRecordScore += ATTACKPOLICESCORE;
        if (e == POLICEIGNORE || e == POLICEINSPECTION || e == POSTMARIEPOLICEENCOUNTER) encounterType = POLICEATTACK;
      } else if (encPirate(e)) {
        if (e == PIRATEIGNORE) encounterType = PIRATEATTACK;
      } else if (encTrader(e)) {
        if (e == TRADERIGNORE || e == TRADERBUY || e == TRADERSELL) {
          if (policeRecordScore >= CLEANSCORE) policeRecordScore = DUBIOUSSCORE;
          else policeRecordScore += ATTACKTRADERSCORE;
        }
        if (encounterType != TRADERFLEE) {
          if (totalWeapons(opponent, -1, -1) <= 0) encounterType = TRADERFLEE;
          else if (rnd(ELITESCORE) <= (reputationScore * 10) / (1 + opponent.type)) encounterType = TRADERFLEE;
          else encounterType = TRADERATTACK;
        }
      } else if (encMonster(e)) { if (e == SPACEMONSTERIGNORE) encounterType = SPACEMONSTERATTACK; }
      else if (encDragonfly(e)) { if (e == DRAGONFLYIGNORE) encounterType = DRAGONFLYATTACK; }
      else if (encScarab(e)) { if (e == SCARABIGNORE) encounterType = SCARABATTACK; }
      else if (encFamous(e)) {
        if (policeRecordScore > VILLAINSCORE) policeRecordScore = VILLAINSCORE;
        policeRecordScore += ATTACKTRADERSCORE;
        if (e == CAPTAINHUIEENCOUNTER) addNews(100);
        else if (e == CAPTAINAHABENCOUNTER) addNews(102);
        else if (e == CAPTAINCONRADENCOUNTER) addNews(101);
        encounterType = FAMOUSCAPATTACK;
      }
      bool cont = executeAction(false);
      if (phase != PH_ENCOUNTER) return RS_OK;
      if (cont) return RS_OK;
      if (ship.hull <= 0) return RS_OK;
      break;
    }
    case ACT_FLEE: {
      if (e == POLICEINSPECTION && ship.cargo[FIREARMS] <= 0 && ship.cargo[NARCOTICS] <= 0 && wildStatus != 1 &&
          (reactorStatus == 0 || reactorStatus == 21) && !confirmed) {
        confirmText = "You have nothing illegal, so you have nothing to fear from an inspection. Flee anyway?";
        return RS_NEEDCONFIRM;
      }
      if (e == POSTMARIEPOLICEENCOUNTER && !confirmed) {
        confirmText = "These police know what you took from the Marie Celeste. Fleeing makes it worse. Flee anyway?";
        return RS_NEEDCONFIRM;
      }
      if (e == POLICEINSPECTION) {
        encounterType = POLICEATTACK;
        if (policeRecordScore > DUBIOUSSCORE) policeRecordScore = DUBIOUSSCORE - (difficulty < NORMAL ? 0 : 1);
        else policeRecordScore += FLEEFROMINSPECTION;
      } else if (e == POSTMARIEPOLICEENCOUNTER) {
        encounterType = POLICEATTACK;
        if (policeRecordScore >= CRIMINALSCORE) policeRecordScore = CRIMINALSCORE;
        else policeRecordScore += ATTACKPOLICESCORE;
      }
      bool cont = executeAction(true);
      if (phase != PH_ENCOUNTER) return RS_OK;
      if (cont) return RS_OK;
      if (ship.hull <= 0) return RS_OK;
      break;
    }
    case ACT_IGNORE: break;
    case ACT_TRADE: return orbitPrepare();
    case ACT_YIELD: {
      bool bad = wildStatus == 1 || (reactorStatus > 0 && reactorStatus < 21);
      if (bad && !confirmed) {
        confirmText = wildStatus == 1 ? "You have Jonathan Wild on board! Wild will be arrested too. Yield?"
                                      : "You have an illegal reactor on board! They will destroy it. Yield?";
        return RS_NEEDCONFIRM;
      }
      if (bad) { arrested(); return RS_OK; }
      if (policeRecordScore > DUBIOUSSCORE) policeRecordScore = DUBIOUSSCORE;
      ship.cargo[NARCOTICS] = 0; ship.cargo[FIREARMS] = 0;
      say("You give up the narcotics and firearms. The police let you go.");
      break;
    }
    case ACT_SURRENDER: {
      if (opponent.type == MANTISTYPE) {
        if (artifactOnBoard) {
          if (!confirmed) { confirmText = "Surrendering to the aliens means losing the artifact. Surrender?"; return RS_NEEDCONFIRM; }
          say("The aliens take the artifact and leave.");
          artifactOnBoard = false;
        } else { say("Surrender is not an option with these aliens."); return RS_FAIL; }
      } else if (encPolice(e)) {
        if (policeRecordScore <= PSYCHOPATHSCORE) { say("The police will not accept your surrender."); return RS_FAIL; }
        if (!confirmed) {
          confirmText = wildStatus == 1 ? "You have Jonathan Wild on board! Wild will be arrested too. Surrender?" :
                        (reactorStatus > 0 && reactorStatus < 21) ? "You have an illegal reactor on board! They will destroy it. Surrender?" :
                        "Surrendering means arrest and a fine. Surrender?";
          return RS_NEEDCONFIRM;
        }
        arrested();
        return RS_OK;
      } else {
        raided = true;
        int total = 0;
        for (int i = 0; i < MAXTRADEITEM; ++i) total += ship.cargo[i];
        if (total <= 0) {
          long blackmail = lmin(25000, lmax(500, currentWorth() / 20));
          say("The pirates find no cargo on your ship. They demand " + num(blackmail) + " cr. as blackmail.");
          if (credits >= blackmail) credits -= blackmail;
          else { debt += (blackmail - credits); credits = 0; }
        } else {
          say("The pirates plunder your cargo.");
          int bays = Shiptype[opponent.type].cargoBays;
          for (int i = 0; i < MAXGADGET; ++i) if (opponent.gadget[i] == EXTRABAYS) bays += 5;
          for (int i = 0; i < MAXTRADEITEM; ++i) bays -= opponent.cargo[i];
          if (bays >= total) {
            for (int i = 0; i < MAXTRADEITEM; ++i) { ship.cargo[i] = 0; buyingPrice[i] = 0; }
          } else {
            while (bays > 0) {
              int i = rnd(MAXTRADEITEM);
              if (ship.cargo[i] > 0) {
                buyingPrice[i] = (buyingPrice[i] * (ship.cargo[i] - 1)) / ship.cargo[i];
                --ship.cargo[i];
                --bays;
              }
            }
          }
        }
        if (wildStatus == 1 && Shiptype[opponent.type].crewQuarters > 1) { wildStatus = 0; say("Jonathan Wild hops onto the pirate ship."); }
        else if (wildStatus == 1) say("The pirates have no room for Wild, so he stays aboard.");
        if (reactorStatus > 0 && reactorStatus < 21) say("The pirates are puzzled by the reactor and leave it alone.");
      }
      break;
    }
    case ACT_BRIBE: {
      if (Politics[sys[warpSystem].politics].bribeLevel <= 0) { say("These police can't be bribed."); return RS_FAIL; }
      if (e == POSTMARIEPOLICEENCOUNTER) { say("These police can't be bribed after the Marie Celeste."); return RS_FAIL; }
      if (e == POLICEINSPECTION && ship.cargo[FIREARMS] <= 0 && ship.cargo[NARCOTICS] <= 0 && wildStatus != 1 && !confirmed) {
        confirmText = "You have nothing illegal, so you don't need to bribe anyone. Bribe anyway?";
        return RS_NEEDCONFIRM;
      }
      long bribe = currentWorth() / ((10L + 5L * (IMPOSSIBLE - difficulty)) * Politics[sys[warpSystem].politics].bribeLevel);
      if (bribe % 100 != 0) bribe += (100 - (bribe % 100));
      if (wildStatus == 1 || (reactorStatus > 0 && reactorStatus < 21)) bribe *= (difficulty <= NORMAL ? 2 : 3);
      bribe = lmax(100, lmin(bribe, 10000));
      if (!confirmed) { confirmText = "Offer a bribe of " + num(bribe) + " credits?"; return RS_NEEDCONFIRM; }
      if (credits < bribe) { say("You don't have enough credits for the bribe."); return RS_FAIL; }
      credits -= bribe;
      say("The officer takes your bribe and lets you pass.");
      break;
    }
    case ACT_SUBMIT: {
      bool bad = e == POLICEINSPECTION && (ship.cargo[FIREARMS] > 0 || ship.cargo[NARCOTICS] > 0 || wildStatus == 1 ||
                                           (reactorStatus > 1 && reactorStatus < 21));
      if (bad && !confirmed) {
        std::string what = wildStatus == 1 ? "Jonathan Wild" : (reactorStatus > 0 && reactorStatus < 21) ? "an illegal reactor" : "illegal goods";
        confirmText = "You are carrying " + what + (wildStatus == 1 || (reactorStatus > 0 && reactorStatus < 21) ? ". You will be arrested! " : ". ") + "Submit?";
        return RS_NEEDCONFIRM;
      }
      if (ship.cargo[FIREARMS] > 0 || ship.cargo[NARCOTICS] > 0) {
        ship.cargo[FIREARMS] = 0; buyingPrice[FIREARMS] = 0;
        ship.cargo[NARCOTICS] = 0; buyingPrice[NARCOTICS] = 0;
        long fine = currentWorth() / ((IMPOSSIBLE + 2 - difficulty) * 10L);
        if (fine % 50 != 0) fine += (50 - (fine % 50));
        fine = lmax(100, lmin(fine, 10000));
        if (credits >= fine) credits -= fine; else { debt += (fine - credits); credits = 0; }
        say("The police impound your illegal goods and fine you " + num(fine) + " credits.");
        policeRecordScore += TRAFFICKING;
      } else if (wildStatus != 1) {
        say("The police find nothing illegal. Your record improves.");
        policeRecordScore -= TRAFFICKING;
      }
      if (wildStatus == 1) { arrested(); return RS_OK; }
      if (reactorStatus > 0 && reactorStatus < 21) { say("The police confiscate the reactor."); reactorStatus = 0; }
      break;
    }
    case ACT_PLUNDER:
      if (encTrader(e)) policeRecordScore += PLUNDERTRADERSCORE; else policeRecordScore += PLUNDERPIRATESCORE;
      phase = PH_PLUNDER;
      return RS_OK;
    case ACT_MEET: {
      if (e == CAPTAINAHABENCOUNTER || e == CAPTAINCONRADENCOUNTER || e == CAPTAINHUIEENCOUNTER) {
        if (!confirmed) {
          confirmText = e == CAPTAINAHABENCOUNTER ? "Captain Ahab will train your piloting if you trade him a reflective shield. Trade?" :
                        e == CAPTAINCONRADENCOUNTER ? "Captain Conrad will train your engineering if you trade him a military laser. Trade?" :
                        "Captain Huie will train your trading if you trade him a military laser. Trade?";
          return RS_NEEDCONFIRM;
        }
        if (e == CAPTAINAHABENCOUNTER) {
          if (!hasShield(ship, REFLECTIVESHIELD)) { say("You have no reflective shield to trade."); break; }
          for (int i = MAXSHIELD - 1; i >= 0; --i) {
            if (ship.shield[i] == REFLECTIVESHIELD) {
              for (int m = i + 1; m < MAXSHIELD; ++m) { ship.shield[m - 1] = ship.shield[m]; ship.shieldStrength[m - 1] = ship.shieldStrength[m]; }
              ship.shield[MAXSHIELD - 1] = -1; ship.shieldStrength[MAXSHIELD - 1] = 0;
              break;
            }
          }
          merc[0].pilot += difficulty < HARD ? 2 : 1;
          if (merc[0].pilot > MAXSKILL) merc[0].pilot = MAXSKILL;
          say("Your training is complete. Your piloting improves.");
        } else {
          if (!hasWeapon(ship, MILITARYLASERWEAPON, true)) { say("You have no military laser to trade."); break; }
          for (int i = MAXWEAPON - 1; i >= 0; --i) {
            if (ship.weapon[i] == MILITARYLASERWEAPON) {
              for (int m = i + 1; m < MAXWEAPON; ++m) ship.weapon[m - 1] = ship.weapon[m];
              ship.weapon[MAXWEAPON - 1] = -1;
              break;
            }
          }
          int add = difficulty < HARD ? 2 : 1;
          if (e == CAPTAINCONRADENCOUNTER) { merc[0].engineer += add; if (merc[0].engineer > MAXSKILL) merc[0].engineer = MAXSKILL; say("Your training is complete. Your engineering improves."); }
          else { merc[0].trader += add; if (merc[0].trader > MAXSKILL) merc[0].trader = MAXSKILL; recalcBuyPrices(merc[0].curSystem); say("Your training is complete. Your trading improves."); }
        }
      }
      break;
    }
    case ACT_BOARD:
      if (e == MARIECELESTEENCOUNTER) {
        if (!confirmed) { confirmText = "The ship carries narcotics (illegal). Take the cargo?"; return RS_NEEDCONFIRM; }
        orbitItem = ship.cargo[NARCOTICS];  // remember how many we had, to detect looting
        phase = PH_PLUNDER;
        return RS_OK;
      }
      break;
    case ACT_DRINK:
      if (e == BOTTLEGOODENCOUNTER || e == BOTTLEOLDENCOUNTER) {
        if (!confirmed) { confirmText = "Drink the Skill Tonic?"; return RS_NEEDCONFIRM; }
        if (e == BOTTLEGOODENCOUNTER) {
          increaseRandomSkill();
          if (difficulty < HARD) increaseRandomSkill();
          say("Wow! That tasted great. Your skills improve.");
        } else {
          tonicTweakRandomSkill();
          say("Yuck! That was stale. Your skills changed a bit.");
        }
      }
      break;
    default: return RS_FAIL;
  }
  travel();
  return RS_OK;
}

// ---------------------------------------------------------------- plunder
Result Game::plunder(int item, int amount) {
  if (phase != PH_PLUNDER || item < 0 || item >= MAXTRADEITEM) return RS_FAIL;
  if (opponent.cargo[item] <= 0) { say("Your victim has none of those."); return RS_FAIL; }
  if (totalCargoBays() - filledCargoBays() <= 0) { say("You have no empty cargo bays."); return RS_FAIL; }
  long n = lmin(amount, opponent.cargo[item]);
  n = lmin(n, totalCargoBays() - filledCargoBays());
  if (n <= 0) return RS_FAIL;
  ship.cargo[item] += (int)n;
  opponent.cargo[item] -= (int)n;
  return RS_OK;
}

void Game::plunderDone() {
  if (phase != PH_PLUNDER) return;
  if (encounterType == MARIECELESTEENCOUNTER && ship.cargo[NARCOTICS] > orbitItem) justLootedMarie = true;
  travel();
}

// ---------------------------------------------------------------- trade in orbit
Result Game::orbitPrepare() {
  if (phase != PH_ENCOUNTER) return RS_FAIL;
  if (encounterType == TRADERBUY) {
    int i = randomTradeableItem(ship, TRADERBUY);
    double p = (double)sellPrice[i];
    if (i == NARCOTICS || i == FIREARMS) p *= (rnd(100) <= 45 ? 0.8 : 1.1);
    else p *= (rnd(100) <= 10 ? 0.9 : 1.1);
    long pr = (long)p;
    pr /= Tradeitem[i].roundOff;
    ++pr;
    pr *= Tradeitem[i].roundOff;
    if (pr < Tradeitem[i].minTradePrice) pr = Tradeitem[i].minTradePrice;
    if (pr > Tradeitem[i].maxTradePrice) pr = Tradeitem[i].maxTradePrice;
    sellPrice[i] = pr;
    orbitItem = i; orbitPrice = pr;
    orbitMax = (int)lmin(ship.cargo[i], Shiptype[opponent.type].cargoBays);
    return RS_OK;
  }
  if (encounterType == TRADERSELL) {
    int i = randomTradeableItem(opponent, TRADERSELL);
    double p = (double)buyPrice[i];
    if (i == NARCOTICS || i == FIREARMS) p *= (rnd(100) <= 45 ? 1.1 : 0.8);
    else p *= (rnd(100) <= 10 ? 1.1 : 0.9);
    long pr = (long)p;
    pr /= Tradeitem[i].roundOff;
    pr *= Tradeitem[i].roundOff;
    if (pr < Tradeitem[i].minTradePrice) pr = Tradeitem[i].minTradePrice;
    if (pr > Tradeitem[i].maxTradePrice) pr = Tradeitem[i].maxTradePrice;
    buyPrice[i] = pr;
    orbitItem = i; orbitPrice = pr;
    long afford = credits / pr;
    orbitMax = (int)lmin(lmin(opponent.cargo[i], totalCargoBays() - filledCargoBays()), afford);
    if (orbitMax < 0) orbitMax = 0;
    return RS_OK;
  }
  return RS_FAIL;
}

Result Game::orbitFinish(int qty) {
  if (phase != PH_ENCOUNTER) return RS_FAIL;
  int i = orbitItem;
  if (qty < 0) qty = 0;
  if (encounterType == TRADERBUY) {
    long j = lmin(qty, ship.cargo[i]);
    j = lmin(j, Shiptype[opponent.type].cargoBays);
    if (j > 0) {
      buyingPrice[i] = buyingPrice[i] * (ship.cargo[i] - j) / ship.cargo[i];
      ship.cargo[i] -= (int)j;
      opponent.cargo[i] = (int)j;
      credits += j * sellPrice[i];
      say(std::string("Thanks for selling us the ") + Tradeitem[i].name + ".");
    }
  } else if (encounterType == TRADERSELL) {
    long j = lmin(qty, opponent.cargo[i]);
    j = lmin(j, credits / buyPrice[i]);
    j = lmin(j, totalCargoBays() - filledCargoBays());
    if (j > 0) {
      ship.cargo[i] += (int)j;
      opponent.cargo[i] -= (int)j;
      buyingPrice[i] += j * buyPrice[i];
      credits -= j * buyPrice[i];
      say(std::string("Thanks for buying the ") + Tradeitem[i].name + ".");
    }
  } else return RS_FAIL;
  travel();
  return RS_OK;
}

}  // namespace st
