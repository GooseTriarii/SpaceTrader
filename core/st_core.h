// Space Trader core: portable C++11 port of the rules of Space Trader 1.2.2
// Original game: Copyright (C) 2000-2002 Pieter Spronck (GPL v2 or later),
// additional coding by Sam Anderson and Samuel Goldstein.
// This port keeps the rules and numbers; all UI/Palm code is replaced.
// No UI code here: the front end calls actions and shows `msgs`.
#pragma once
#include <string>
#include <vector>

namespace st {

enum {
  MAXTRADEITEM = 10, MAXSYSTEMS = 120, MAXWORMHOLE = 6, MAXCREWMEMBER = 31,
  MAXSKILL = 10, NAMELEN = 20, MAXWEAPON = 3, MAXSHIELD = 3, MAXGADGET = 3, MAXCREW = 3,
  MAXSHIPTYPE = 10, NUMSHIPTYPES = 15, NUMWEAPONTYPES = 4, NUMSHIELDTYPES = 3, NUMGADGETTYPES = 6,
  MAXRANGE = 20, MAXPOLITICS = 17, MAXTECHLEVEL = 8, MAXSIZE = 5, MAXRESOURCES = 13,
  MAXSTATUS = 8, MAXSPECIALEVENT = 37, ENDFIXED = 7, MAXDIFFICULTY = 5,
  GALAXYWIDTH = 150, GALAXYHEIGHT = 110, MAXHIGHSCORE = 3
};
// trade items
enum { WATER, FURS, FOOD, ORE, GAMES, FIREARMS, MEDICINE, MACHINERY, NARCOTICS, ROBOTS };
// status
enum { UNEVENTFUL, WAR, PLAGUE, DROUGHT, BOREDOM, COLD, CROPFAILURE, LACKOFWORKERS };
enum { BEGINNER, EASY, NORMAL, HARD, IMPOSSIBLE };
// resources
enum { NOSPECIALRESOURCES, MINERALRICH, MINERALPOOR, DESERT, LOTSOFWATER, RICHSOIL, POORSOIL,
       RICHFAUNA, LIFELESS, WEIRDMUSHROOMS, LOTSOFHERBS, ARTISTIC, WARLIKE };
// ship types (10 buyable + extras)
enum { MANTISTYPE = MAXSHIPTYPE + 2, SCARABTYPE = MAXSHIPTYPE + 3, BOTTLETYPE = MAXSHIPTYPE + 4 };
enum { PULSELASERWEAPON, BEAMLASERWEAPON, MILITARYLASERWEAPON, MORGANLASERWEAPON };
enum { ENERGYSHIELD, REFLECTIVESHIELD, LIGHTNINGSHIELD };
enum { EXTRABAYS, AUTOREPAIRSYSTEM, NAVIGATINGSYSTEM, TARGETINGSYSTEM, CLOAKINGDEVICE, FUELCOMPACTOR };
enum { ANARCHY = 0 };
enum { SKILL_PILOT = 1, SKILL_FIGHTER, SKILL_TRADER, SKILL_ENGINEER };
// encounter types
enum {
  POLICEINSPECTION = 0, POLICEIGNORE = 1, POLICEATTACK = 2, POLICEFLEE = 3,
  PIRATEATTACK = 10, PIRATEFLEE = 11, PIRATEIGNORE = 12, PIRATESURRENDER = 13,
  TRADERIGNORE = 20, TRADERFLEE = 21, TRADERATTACK = 22, TRADERSURRENDER = 23,
  TRADERSELL = 24, TRADERBUY = 25, TRADERNOTRADE = 26,
  SPACEMONSTERATTACK = 30, SPACEMONSTERIGNORE = 31,
  DRAGONFLYATTACK = 40, DRAGONFLYIGNORE = 41,
  SCARABATTACK = 60, SCARABIGNORE = 61,
  FAMOUSCAPATTACK = 71, CAPTAINAHABENCOUNTER = 72, CAPTAINCONRADENCOUNTER = 73, CAPTAINHUIEENCOUNTER = 74,
  MARIECELESTEENCOUNTER = 80, BOTTLEOLDENCOUNTER = 81, BOTTLEGOODENCOUNTER = 82,
  POSTMARIEPOLICEENCOUNTER = 83
};
// opponent kinds for GenerateOpponent
enum { OPP_POLICE = 0, OPP_PIRATE = 10, OPP_TRADER = 20, OPP_MANTIS = 50, OPP_FAMOUS = 70 };
inline bool encPolice(int a) { return a >= 0 && a <= 9; }
inline bool encPirate(int a) { return a >= 10 && a <= 19; }
inline bool encTrader(int a) { return a >= 20 && a <= 29; }
inline bool encMonster(int a) { return a >= 30 && a <= 39; }
inline bool encDragonfly(int a) { return a >= 40 && a <= 49; }
inline bool encScarab(int a) { return a >= 60 && a <= 69; }
inline bool encFamous(int a) { return a >= 70 && a <= 79; }
// special events
enum {
  DRAGONFLYDESTROYED, FLYBARATAS, FLYMELINA, FLYREGULAS, MONSTERKILLED, MEDICINEDELIVERY, MOONBOUGHT,
  MOONFORSALE, SKILLINCREASE, TRIBBLE, ERASERECORD, BUYTRIBBLE, SPACEMONSTER, DRAGONFLY, CARGOFORSALE,
  INSTALLLIGHTNINGSHIELD, JAPORIDISEASE, LOTTERYWINNER, ARTIFACTDELIVERY, ALIENARTIFACT, AMBASSADORJAREK,
  ALIENINVASION, GEMULONINVADED, GETFUELCOMPACTOR, EXPERIMENT, TRANSPORTWILD, GETREACTOR, GETSPECIALLASER,
  SCARAB, GETHULLUPGRADED, SCARABDESTROYED, REACTORDELIVERED, JAREKGETSOUT, GEMULONRESCUED,
  EXPERIMENTSTOPPED, EXPERIMENTNOTSTOPPED, WILDGETSOUT
};
// news event extras
enum { WILDARRESTED = 90, CAUGHTLITTERING = 91, EXPERIMENTPERFORMED = 92, ARRIVALVIASINGULARITY = 93 };
// special systems
enum { ACAMARSYSTEM = 0, BARATASSYSTEM = 6, DALEDSYSTEM = 17, DEVIDIASYSTEM = 22, GEMULONSYSTEM = 32,
       JAPORISYSTEM = 41, KRAVATSYSTEM = 50, MELINASYSTEM = 59, NIXSYSTEM = 67, OGSYSTEM = 70,
       REGULASSYSTEM = 82, SOLSYSTEM = 92, UTOPIASYSTEM = 109, ZALKONSYSTEM = 118 };
// end status
enum { KILLED = 0, RETIRED = 1, MOON = 2 };
// police record / reputation
enum { PSYCHOPATHSCORE = -70, VILLAINSCORE = -30, CRIMINALSCORE = -10, DUBIOUSSCORE = -5, CLEANSCORE = 0,
       LAWFULSCORE = 5, TRUSTEDSCORE = 10, HELPERSCORE = 25, HEROSCORE = 75 };
enum { ATTACKPOLICESCORE = -3, KILLPOLICESCORE = -6, CAUGHTWITHWILDSCORE = -4, ATTACKTRADERSCORE = -2,
       PLUNDERTRADERSCORE = -2, KILLTRADERSCORE = -4, KILLPIRATESCORE = 1, PLUNDERPIRATESCORE = -1,
       TRAFFICKING = -1, FLEEFROMINSPECTION = -2 };
enum { AVERAGESCORE = 40, DANGEROUSREP = 300, ELITESCORE = 1500 };
enum { DEBTWARNING = 75000, DEBTTOOLARGE = 100000 };
const long COSTMOON = 500000L;
const int MAXTRIBBLES = 100000;

struct ShipTypeInfo { const char* name; int cargoBays, weaponSlots, shieldSlots, gadgetSlots, crewQuarters, fuelTanks,
  minTech, costOfFuel; long price; int bounty, occurrence; long hull; int police, pirates, traders, repairCosts, size; };
struct WeaponInfo { const char* name; long power, price; int tech, chance; };
struct ShieldInfo { const char* name; long power, price; int tech, chance; };
struct GadgetInfo { const char* name; long price; int tech, chance; };
struct TradeItemInfo { const char* name; int techProduction, techUsage, techTopProduction, priceLowTech, priceInc,
  variance, doublePriceStatus, cheapResource, expensiveResource, minTradePrice, maxTradePrice, roundOff; };
struct PoliticsInfo { const char* name; int reactionIllegal, strengthPolice, strengthPirates, strengthTraders,
  minTech, maxTech, bribeLevel; bool drugsOK, firearmsOK; int wanted; };
struct SpecialEventInfo { const char* title; long price; int occurrence; bool justAMessage; };

extern const ShipTypeInfo Shiptype[NUMSHIPTYPES];
extern const WeaponInfo Weapontype[NUMWEAPONTYPES];
extern const ShieldInfo Shieldtype[NUMSHIELDTYPES];
extern const GadgetInfo Gadgettype[NUMGADGETTYPES];
extern const TradeItemInfo Tradeitem[MAXTRADEITEM];
extern const PoliticsInfo Politics[MAXPOLITICS];
extern const char* const SolarSystemName[MAXSYSTEMS];
extern const char* const MercenaryName[MAXCREWMEMBER];
extern const char* const DifficultyLevel[MAXDIFFICULTY];
extern const char* const SpecialResourceName[MAXRESOURCES];
extern const char* const StatusName[MAXSTATUS];
extern const char* const ActivityName[8];
extern const char* const SystemSizeName[MAXSIZE];
extern const char* const TechLevelName[MAXTECHLEVEL];
const char* PoliceRecordName(long score);
const char* ReputationName(long score);
extern const SpecialEventInfo SpecialEvent[MAXSPECIALEVENT];
const char* specialText(int ev);      // description shown at the special event screen
const char* specialYesLabel(int ev);  // label of the accept button ("" = just OK)

struct Ship {
  int type;
  int cargo[MAXTRADEITEM];
  int weapon[MAXWEAPON];
  int shield[MAXSHIELD];
  long shieldStrength[MAXSHIELD];
  int gadget[MAXGADGET];
  int crew[MAXCREW];
  int fuel;
  long hull;
  long tribbles;
};
struct Crew { int pilot, fighter, trader, engineer, curSystem; };
struct System {
  int nameIndex, tech, politics, status, x, y, resources, size;
  int qty[MAXTRADEITEM];
  int countdown;
  bool visited;
  int special;
};
struct Seen { int day; long buy[MAXTRADEITEM], sell[MAXTRADEITEM]; };  // market snapshot when last left a system (day -1 = never)
struct HighScore { std::string name; int status; int days; long worth; int difficulty; };

enum Phase { PH_DOCKED, PH_ENCOUNTER, PH_PLUNDER, PH_OVER };
enum Action { ACT_ATTACK, ACT_FLEE, ACT_IGNORE, ACT_SURRENDER, ACT_SUBMIT, ACT_BRIBE, ACT_PLUNDER,
              ACT_TRADE, ACT_YIELD, ACT_MEET, ACT_BOARD, ACT_DRINK };
enum Result { RS_OK, RS_FAIL, RS_NEEDCONFIRM };
enum SellOp { OP_SELL = 1, OP_DUMP = 2, OP_JETTISON = 3 };
enum EquipKind { EQ_WEAPON, EQ_SHIELD, EQ_GADGET };

struct Game {
  // ---- state (saved) ----
  Ship ship, opponent;
  Crew merc[MAXCREWMEMBER + 1];
  System sys[MAXSYSTEMS];
  int wormhole[MAXWORMHOLE];
  long credits, debt;
  int days;
  int warpSystem;
  long buyPrice[MAXTRADEITEM], sellPrice[MAXTRADEITEM], buyingPrice[MAXTRADEITEM], shipPrice[MAXSHIPTYPE];
  long policeKills, traderKills, pirateKills, policeRecordScore, reputationScore, monsterHull;
  int encounterType, noClaim, leaveEmpty, clicks;
  int monsterStatus, dragonflyStatus, japoriDiseaseStatus, difficulty, jarekStatus, invasionStatus,
      experimentStatus, fabricRipProbability, veryRareEncounter, wildStatus, reactorStatus, scarabStatus;
  bool autoFuel, autoRepair, raided, inspected, moonBought, escapePod, insurance, artifactOnBoard,
       reserveMoney, litterWarning, canSuperWarp, arrivedViaWormhole, possibleToGoThroughRip,
       alreadyPaidForNewspaper, justLootedMarie, tribbleMessage, alwaysIgnoreTraders, alwaysIgnorePolice,
       alwaysIgnorePirates, alwaysIgnoreTradeInOrbit, attackFleeing;
  int trackedSystem;
  int specialEventOccurrence[MAXSPECIALEVENT];
  std::string commanderName;
  unsigned int rng;
  Seen seen[MAXSYSTEMS];

  // ---- transient ----
  Phase phase;
  int travelSeq = 0;                   // bumped whenever the journey advances (UI uses it to spot a new encounter)
  int endStatus;
  std::vector<std::string> msgs;       // reports to show, oldest first
  std::vector<int> news;               // news event flags for this arrival
  // orbit trade offer
  int orbitItem; long orbitPrice; int orbitMax;
  std::string confirmText;             // set when a call returns RS_NEEDCONFIRM

  Game();
  // randomness
  int rnd(int a);
  // setup
  void newGame(const std::string& name, int diff, int pilot, int fighter, int trader, int engineer, unsigned seed);
  // basic queries
  Crew& commander() { return merc[0]; }
  System& cur() { return sys[merc[0].curSystem]; }
  int pilotSkill(const Ship& s) const;
  int fighterSkill(const Ship& s) const;
  int traderSkill(const Ship& s) const;
  int engineerSkill(const Ship& s) const;
  int adaptDifficulty(int lvl) const;
  bool hasGadget(const Ship& s, int g) const;
  bool hasShield(const Ship& s, int g) const;
  bool hasWeapon(const Ship& s, int g, bool exact) const;
  long totalWeapons(const Ship& s, int minW, int maxW) const;
  int totalCargoBays() const;
  int filledCargoBays() const;
  long hullStrength() const;
  int fuelTanks() const;
  int fuel() const;
  long currentWorth() const;
  long currentShipPrice(bool forInsurance) const;
  long currentShipPriceWithoutCargo(bool forInsurance) const;
  long enemyShipPrice(const Ship& s) const;
  long insuranceMoney() const;
  long mercenaryMoney() const;
  int mercHirePrice(int a) const;
  long wormholeTax(int a, int b) const;
  long toSpend() const;
  long maxLoan() const;
  bool wormholeExists(int a, int b) const;
  long realDistance(int a, int b) const;
  long sqrDistance(int a, int b) const;
  bool inRange(int dest) const;            // reachable now (fuel or wormhole)
  long warpCosts(int dest) const;          // total daily costs paid at departure
  int availableQuarters() const;
  int mercForHire() const;                 // merc index in this system or -1
  int openQuests() const;
  std::vector<std::string> questLines() const;
  long standardPrice(int good, int size, int tech, int gov, int resources) const;
  int nextSystemWithinRange(int current, bool back) const;
  long score(int endStatus, int daysPlayed, long worth, int level) const;
  long bounty(const Ship& s) const;
  // docked actions
  Result buyCargo(int item, int amount);
  Result sellCargo(int item, int amount, int op);
  Result buyFuel(long amount);
  Result buyRepairs(long amount);
  Result buyEscapePod();
  Result buyEquipment(int kind, int idx);
  Result sellEquipment(int kind, int slot);
  long equipPrice(int kind, int idx) const;     // 0 = not available here
  long equipSellPrice(int kind, int slot) const;
  void determineShipPrices();
  Result buyShip(int idx, bool transferLightning, bool transferCompactor, bool transferMorgan);
  Result hireMerc();
  Result fireMerc(int slot);
  Result getLoan(long amount);
  Result payBack(long amount);
  Result setInsurance(bool on);
  Result buyNewspaper();                        // charges once per arrival
  std::vector<std::string> newspaper() const;
  Result acceptSpecial(bool confirmed = false);
  bool specialAvailable() const;
  Result retire();
  void setReserveMoney(bool v) { reserveMoney = v; }
  // travel / encounters
  Result warp(int dest, bool viaSingularity = false, bool confirmed = false);
  Result encounterAction(int act, bool confirmed = false);
  Result plunder(int item, int amount);
  void plunderDone();
  Result orbitPrepare();                        // sets orbitItem/Price/Max
  Result orbitFinish(int qty);
  std::string opponentName() const;
  std::string encounterText() const;
  std::vector<int> encounterActions() const;
  const char* actionLabel(int act) const;
  // misc
  std::string serialize() const;
  bool deserialize(const std::string& text);
  void endGame(int status);
  std::string finalScoreText() const;

 private:
  void say(const std::string& s) { msgs.push_back(s); }
  void addNews(int f);
  void replaceNews(int from, int to);
  int latestNews() const;
  bool isNews(int f) const;
  void initializeTradeitems(int idx);
  void determinePrices(int sysId);
  void recalcBuyPrices(int sysId);
  void recalcSellPrices();
  void generateOpponent(int opp);
  void changeQuantities();
  void shuffleStatus();
  void incDays(int n);
  void payInterest();
  void travel();
  void arrival();
  void arrivalAfterTravel(int startClicks);
  void escapeWithPod();
  void arrested();
  void createShip(int idx);
  void createFlea();
  void scoop();
  bool executeAttack(Ship& att, Ship& def, bool flees, bool commanderUnderAttack);
  bool executeAction(bool commanderFlees);  // true = fight continues
  void increaseRandomSkill();
  void decreaseRandomSkill(int amount);
  void tonicTweakRandomSkill();
  int nthLowestSkill(const Ship& s, int n) const;
  int randomSkill();
  int firstEmptySlot(int slots, const int* item) const;
  bool hasTradeableItems(const Ship& s, int op) const;
  int randomTradeableItem(const Ship& s, int op);
  bool cloaked(const Ship& a, const Ship& b) const;
  int strengthPolice(int sysId) const;
  void endEncounterContinue();
  void setupFixedOpponent(int which);
  long sellBase(int idx, long price) const { return idx >= 0 ? (price * 3) / 4 : 0; }
};

}  // namespace st
