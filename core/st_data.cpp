// Data tables for the Space Trader core. Numbers come from Space Trader 1.2.2
// (Copyright (C) 2000-2002 Pieter Spronck, GPL v2 or later).
#include "st_core.h"

namespace st {

const ShipTypeInfo Shiptype[NUMSHIPTYPES] = {
  // name, bays, weap, shield, gadget, crew, tanks, minTech, fuelCost, price, bounty, occ, hull, police, pirates, traders, repair, size
  {"Flea",          10, 0, 0, 0, 1, MAXRANGE, 4,  1,   2000,   5,  2,  25, -1, -1,  0, 1, 0},
  {"Gnat",          15, 1, 0, 1, 1, 14,       5,  2,  10000,  50, 28, 100,  0,  0,  0, 1, 1},
  {"Firefly",       20, 1, 1, 1, 1, 17,       5,  3,  25000,  75, 20, 100,  0,  0,  0, 1, 1},
  {"Mosquito",      15, 2, 1, 1, 1, 13,       5,  5,  30000, 100, 20, 100,  0,  1,  0, 1, 1},
  {"Bumblebee",     25, 1, 2, 2, 2, 15,       5,  7,  60000, 125, 15, 100,  1,  1,  0, 1, 2},
  {"Beetle",        50, 0, 1, 1, 3, 14,       5, 10,  80000,  50,  3,  50, -1, -1,  0, 1, 2},
  {"Hornet",        20, 3, 2, 1, 2, 16,       6, 15, 100000, 200,  6, 150,  2,  3,  1, 2, 3},
  {"Grasshopper",   30, 2, 2, 3, 3, 15,       6, 15, 150000, 300,  2, 150,  3,  4,  2, 3, 3},
  {"Termite",       60, 1, 3, 2, 3, 13,       7, 20, 225000, 300,  2, 200,  4,  5,  3, 4, 4},
  {"Wasp",          35, 3, 2, 2, 3, 14,       7, 20, 300000, 500,  2, 200,  5,  6,  4, 5, 4},
  // can't be bought
  {"Space monster",  0, 3, 0, 0, 1,  1,       8,  1, 500000,   0,  0, 500,  8,  8,  8, 1, 4},
  {"Dragonfly",      0, 2, 3, 2, 1,  1,       8,  1, 500000,   0,  0,  10,  8,  8,  8, 1, 1},
  {"Mantis",         0, 3, 1, 3, 3,  1,       8,  1, 500000,   0,  0, 300,  8,  8,  8, 1, 2},
  {"Scarab",        20, 2, 0, 0, 2,  1,       8,  1, 500000,   0,  0, 400,  8,  8,  8, 1, 3},
  {"Bottle",         0, 0, 0, 0, 0,  1,       8,  1,    100,   0,  0,  10,  8,  8,  8, 1, 1}
};

const WeaponInfo Weapontype[NUMWEAPONTYPES] = {
  {"Pulse laser",    15,  2000, 5, 50},
  {"Beam laser",     25, 12500, 6, 35},
  {"Military laser", 35, 35000, 7, 15},
  {"Morgan's laser", 85, 50000, 8, 0}
};

const ShieldInfo Shieldtype[NUMSHIELDTYPES] = {
  {"Energy shield",     100,  5000, 5, 70},
  {"Reflective shield", 200, 20000, 6, 30},
  {"Lightning shield",  350, 45000, 8, 0}
};

const GadgetInfo Gadgettype[NUMGADGETTYPES] = {
  {"5 extra cargo bays",  2500, 4, 35},
  {"Auto-repair system",  7500, 5, 20},
  {"Navigating system",  15000, 6, 20},
  {"Targeting system",   25000, 6, 20},
  {"Cloaking device",   100000, 7, 5},
  {"Fuel compactor",     30000, 8, 0}
};

const TradeItemInfo Tradeitem[MAXTRADEITEM] = {
  // name, techProd, techUse, techTop, priceLow, priceInc, var, dblStatus, cheapRes, expRes, minTrade, maxTrade, roundOff
  {"Water",     0, 0, 2,   30,   +3,   4, DROUGHT,       LOTSOFWATER,    DESERT,        30,   50,   1},
  {"Furs",      0, 0, 0,  250,  +10,  10, COLD,          RICHFAUNA,      LIFELESS,     230,  280,   5},
  {"Food",      1, 0, 1,  100,   +5,   5, CROPFAILURE,   RICHSOIL,       POORSOIL,      90,  160,   5},
  {"Ore",       2, 2, 3,  350,  +20,  10, WAR,           MINERALRICH,    MINERALPOOR,  350,  420,  10},
  {"Games",     3, 1, 6,  250,  -10,   5, BOREDOM,       ARTISTIC,       -1,           160,  270,   5},
  {"Firearms",  3, 1, 5, 1250,  -75, 100, WAR,           WARLIKE,        -1,           600, 1100,  25},
  {"Medicine",  4, 1, 6,  650,  -20,  10, PLAGUE,        LOTSOFHERBS,    -1,           400,  700,  25},
  {"Machines",  4, 3, 5,  900,  -30,   5, LACKOFWORKERS, -1,             -1,           600,  800,  25},
  {"Narcotics", 5, 0, 5, 3500, -125, 150, BOREDOM,       WEIRDMUSHROOMS, -1,          2000, 3000,  50},
  {"Robots",    6, 4, 7, 5000, -150, 100, LACKOFWORKERS, -1,             -1,          3500, 5000, 100}
};

const PoliticsInfo Politics[MAXPOLITICS] = {
  // name, reactIllegal, police, pirates, traders, minTech, maxTech, bribe, drugsOK, firearmsOK, wanted
  {"Anarchy",          0, 0, 7, 1, 0, 5, 7, true,  true,  FOOD},
  {"Capitalist State", 2, 3, 2, 7, 4, 7, 1, true,  true,  ORE},
  {"Communist State",  6, 6, 4, 4, 1, 5, 5, true,  true,  -1},
  {"Confederacy",      5, 4, 3, 5, 1, 6, 3, true,  true,  GAMES},
  {"Corporate State",  2, 6, 2, 7, 4, 7, 2, true,  true,  ROBOTS},
  {"Cybernetic State", 0, 7, 7, 5, 6, 7, 0, false, false, ORE},
  {"Democracy",        4, 3, 2, 5, 3, 7, 2, true,  true,  GAMES},
  {"Dictatorship",     3, 4, 5, 3, 0, 7, 2, true,  true,  -1},
  {"Fascist State",    7, 7, 7, 1, 4, 7, 0, false, true,  MACHINERY},
  {"Feudal State",     1, 1, 6, 2, 0, 3, 6, true,  true,  FIREARMS},
  {"Military State",   7, 7, 0, 6, 2, 7, 0, false, true,  ROBOTS},
  {"Monarchy",         3, 4, 3, 4, 0, 5, 4, true,  true,  MEDICINE},
  {"Pacifist State",   7, 2, 1, 5, 0, 3, 1, true,  false, -1},
  {"Socialist State",  4, 2, 5, 3, 0, 5, 6, true,  true,  -1},
  {"State of Satori",  0, 1, 1, 1, 0, 1, 0, false, false, -1},
  {"Technocracy",      1, 6, 3, 6, 4, 7, 2, true,  true,  WATER},
  {"Theocracy",        5, 6, 1, 4, 0, 4, 0, true,  true,  NARCOTICS}
};

const char* const SolarSystemName[MAXSYSTEMS] = {
  "Acamar", "Adahn", "Aldea", "Andevian", "Antedi", "Balosnee", "Baratas", "Brax", "Bretel", "Calondia",
  "Campor", "Capelle", "Carzon", "Castor", "Cestus", "Cheron", "Courteney", "Daled", "Damast", "Davlos",
  "Deneb", "Deneva", "Devidia", "Draylon", "Drema", "Endor", "Esmee", "Exo", "Ferris", "Festen",
  "Fourmi", "Frolix", "Gemulon", "Guinifer", "Hades", "Hamlet", "Helena", "Hulst", "Iodine", "Iralius",
  "Janus", "Japori", "Jarada", "Jason", "Kaylon", "Khefka", "Kira", "Klaatu", "Klaestron", "Korma",
  "Kravat", "Krios", "Laertes", "Largo", "Lave", "Ligon", "Lowry", "Magrat", "Malcoria", "Melina",
  "Mentar", "Merik", "Mintaka", "Montor", "Mordan", "Myrthe", "Nelvana", "Nix", "Nyle", "Odet",
  "Og", "Omega", "Omphalos", "Orias", "Othello", "Parade", "Penthara", "Picard", "Pollux", "Quator",
  "Rakhar", "Ran", "Regulas", "Relva", "Rhymus", "Rochani", "Rubicum", "Rutia", "Sarpeidon", "Sefalla",
  "Seltrice", "Sigma", "Sol", "Somari", "Stakoron", "Styris", "Talani", "Tamus", "Tantalos", "Tanuga",
  "Tarchannen", "Terosa", "Thera", "Titan", "Torin", "Triacus", "Turkana", "Tyrus", "Umberlee", "Utopia",
  "Vadera", "Vagra", "Vandor", "Ventax", "Xenon", "Xerxes", "Yew", "Yojimbo", "Zalkon", "Zuul"
};

const char* const MercenaryName[MAXCREWMEMBER] = {
  "Commander", "Alyssa", "Armatur", "Bentos", "C2U2", "Chi'Ti", "Crystal", "Dane", "Deirdre", "Doc",
  "Draco", "Iranda", "Jeremiah", "Jujubal", "Krydon", "Luis", "Mercedez", "Milete", "Muri-L", "Mystyc",
  "Nandi", "Orestes", "Pancho", "PS37", "Quarck", "Sosumi", "Uma", "Wesley", "Wonton", "Yorvick", "Zeethibal"
};

const char* const DifficultyLevel[MAXDIFFICULTY] = {"Beginner", "Easy", "Normal", "Hard", "Impossible"};
const char* const SpecialResourceName[MAXRESOURCES] = {
  "Nothing special", "Mineral rich", "Mineral poor", "Desert", "Sweetwater oceans", "Rich soil", "Poor soil",
  "Rich fauna", "Lifeless", "Weird mushrooms", "Special herbs", "Artistic populace", "Warlike populace"
};
const char* const StatusName[MAXSTATUS] = {
  "under no particular pressure", "at war", "ravaged by a plague", "suffering from a drought",
  "suffering from extreme boredom", "suffering from a cold spell", "suffering from a crop failure",
  "lacking enough workers"
};
const char* const ActivityName[8] = {"Absent", "Minimal", "Few", "Some", "Moderate", "Many", "Abundant", "Swarms"};
const char* const SystemSizeName[MAXSIZE] = {"Tiny", "Small", "Medium", "Large", "Huge"};
const char* const TechLevelName[MAXTECHLEVEL] = {
  "Pre-agricultural", "Agricultural", "Medieval", "Renaissance", "Early Industrial", "Industrial",
  "Post-industrial", "Hi-tech"
};

const char* PoliceRecordName(long score) {
  static const struct { const char* n; int m; } t[10] = {
    {"Psycho", -100}, {"Villain", PSYCHOPATHSCORE}, {"Criminal", VILLAINSCORE}, {"Crook", CRIMINALSCORE},
    {"Dubious", DUBIOUSSCORE}, {"Clean", CLEANSCORE}, {"Lawful", LAWFULSCORE}, {"Trusted", TRUSTEDSCORE},
    {"Liked", HELPERSCORE}, {"Hero", HEROSCORE}};
  int i = 0;
  while (i < 10 && score >= t[i].m) ++i;
  --i;
  if (i < 0) i = 0;
  return t[i].n;
}

const char* ReputationName(long score) {
  static const struct { const char* n; int m; } t[9] = {
    {"Harmless", 0}, {"Mostly harmless", 10}, {"Poor", 20}, {"Average", AVERAGESCORE},
    {"Above average", 80}, {"Competent", 150}, {"Dangerous", DANGEROUSREP}, {"Deadly", 600},
    {"Elite", ELITESCORE}};
  int i = 0;
  while (i < 9 && score >= t[i].m) ++i;
  --i;
  if (i < 0) i = 0;
  return t[i].n;
}

// title, price, occurrence, justAMessage
const SpecialEventInfo SpecialEvent[MAXSPECIALEVENT] = {
  {"Dragonfly Destroyed",     0, 0, true},
  {"Weird Ship",              0, 0, true},
  {"Lightning Ship",          0, 0, true},
  {"Strange Ship",            0, 0, true},
  {"Monster Killed",     -15000, 0, true},
  {"Medicine Delivery",       0, 0, true},
  {"Retirement",              0, 0, false},
  {"Moon For Sale",    COSTMOON, 4, false},
  {"Skill Increase",       3000, 3, false},
  {"Merchant Prince",      1000, 1, false},
  {"Erase Record",         5000, 3, false},
  {"Tribble Buyer",           0, 3, false},
  {"Space Monster",           0, 1, true},
  {"Dragonfly",               0, 1, true},
  {"Cargo For Sale",       1000, 3, false},
  {"Lightning Shield",        0, 0, false},
  {"Japori Disease",          0, 1, false},
  {"Lottery Winner",      -1000, 0, true},
  {"Artifact Delivery",  -20000, 0, true},
  {"Alien Artifact",          0, 1, false},
  {"Ambassador Jarek",        0, 1, false},
  {"Alien Invasion",          0, 0, true},
  {"Gemulon Invaded",         0, 0, true},
  {"Fuel Compactor",          0, 0, false},
  {"Dangerous Experiment",    0, 0, true},
  {"Jonathan Wild",           0, 1, false},
  {"Morgan's Reactor",        0, 0, false},
  {"Install Morgan's Laser",  0, 0, false},
  {"Scarab Stolen",           0, 1, true},
  {"Upgrade Hull",            0, 0, false},
  {"Scarab Destroyed",        0, 0, true},
  {"Reactor Delivered",       0, 0, true},
  {"Jarek Gets Out",          0, 0, true},
  {"Gemulon Rescued",         0, 0, true},
  {"Disaster Averted",        0, 0, true},
  {"Experiment Failed",       0, 0, true},
  {"Wild Gets Out",           0, 0, true}
};

// Short event descriptions (own wording, replacing the original resource strings).
const char* specialText(int ev) {
  switch (ev) {
    case DRAGONFLYDESTROYED: return "Space Corps thanks you for destroying the Dragonfly. A lightning shield is waiting for you at Zalkon.";
    case FLYBARATAS: return "A strange ship with a weird shape passed through here and headed for Melina. Follow it.";
    case FLYMELINA: return "A strange ship with a weird shape passed through here and headed for Regulas. Follow it.";
    case FLYREGULAS: return "A strange ship with a weird shape passed through here and headed for Zalkon. Follow it.";
    case MONSTERKILLED: return "The Space Corps pays you 15,000 credits for killing the space monster near Acamar.";
    case MEDICINEDELIVERY: return "The Japori antidote arrives just in time. In gratitude the people train you; two of your skills improve.";
    case MOONBOUGHT: return "Your moon at Utopia awaits. Claim it and retire in luxury.";
    case MOONFORSALE: return "A moon is for sale in the Utopia system. Buy it for 500,000 credits, then fly to Utopia to retire.";
    case SKILLINCREASE: return "A recent discovery trains pilots. For 3,000 credits one of your skills will improve.";
    case TRIBBLE: return "A merchant prince offers to sell you a cute, harmless furball called a tribble for 1,000 credits.";
    case ERASERECORD: return "A hacker offers to erase your police record for 5,000 credits.";
    case BUYTRIBBLE: return "A collector wants to buy your tribbles. He pays half a credit per tribble.";
    case SPACEMONSTER: return "A space monster has settled in Acamar and is attacking all ships. The Space Corps asks for help to kill it.";
    case DRAGONFLY: return "A Dragonfly of unknown origin has been sighted near Baratas, Melina, Regulas and Zalkon. Hunt it down.";
    case CARGOFORSALE: return "A trader offers three sealed canisters of unknown cargo for 1,000 credits.";
    case INSTALLLIGHTNINGSHIELD: return "The Space Corps will install a lightning shield on your ship, free of charge.";
    case JAPORIDISEASE: return "A strange disease threatens Japori. Carry 10 canisters of antidote there, free of charge. It takes up 10 cargo bays.";
    case LOTTERYWINNER: return "You have won 1,000 credits in the lottery.";
    case ARTIFACTDELIVERY: return "Professor Berger is delighted with the artifact and pays you 20,000 credits.";
    case ALIENARTIFACT: return "A scientist asks you to deliver an alien artifact to Professor Berger at a hi-tech system. Aliens may chase you.";
    case AMBASSADORJAREK: return "Ambassador Jarek needs a lift to Devidia. He pays in gratitude with better prices. You need a free crew quarter.";
    case ALIENINVASION: return "Aliens are about to invade Gemulon. Warn the system within 7 days.";
    case GEMULONINVADED: return "Gemulon has been invaded by aliens. It is now a ruined, anarchic world.";
    case GETFUELCOMPACTOR: return "Gemulon thanks you with a fuel compactor, a gadget that extends your fuel tanks to 18 parsecs.";
    case EXPERIMENT: return "Dr. Fehler's dangerous experiment at Daled could tear space-time. Reach Daled within 10 days to stop it.";
    case TRANSPORTWILD: return "Jonathan Wild, a wanted criminal, needs smuggling to Kravat. You need a free quarter and at least a beam laser.";
    case GETREACTOR: return "Henry Morgan asks you to deliver an unstable ion reactor to Nix. It uses 15 cargo bays and is illegal. Deliver it fast.";
    case GETSPECIALLASER: return "Henry Morgan fits his special laser on your ship in return for the reactor.";
    case SCARAB: return "A stolen Scarab warship hides at a wormhole exit. Destroy it to earn a hull upgrade.";
    case GETHULLUPGRADED: return "The shipyard offers to upgrade your hull with +50 strength, free of charge.";
    case SCARABDESTROYED: return "The Space Corps is grateful you destroyed the Scarab and promises a hull upgrade.";
    case REACTORDELIVERED: return "Henry Morgan thanks you for the reactor and offers a special laser.";
    case JAREKGETSOUT: return "Ambassador Jarek arrives at Devidia. He thanks you; traders now give you better prices.";
    case GEMULONRESCUED: return "Gemulon is warned in time. The grateful government offers a fuel compactor.";
    case EXPERIMENTSTOPPED: return "You stopped Dr. Fehler's experiment. He gives you a portable singularity for fast travel.";
    case EXPERIMENTNOTSTOPPED: return "The dangerous experiment was performed and space-time near here has been torn. Strange things may happen.";
    case WILDGETSOUT: return "Jonathan Wild thanks you for helping him escape. His nephew can join your crew, and your police record is cleaned.";
    default: return "";
  }
}

const char* specialYesLabel(int ev) {
  switch (ev) {
    case MOONFORSALE: return "Buy moon";
    case MOONBOUGHT: return "Retire";
    case SKILLINCREASE: return "Train";
    case TRIBBLE: return "Buy tribble";
    case ERASERECORD: return "Erase";
    case BUYTRIBBLE: return "Sell";
    case CARGOFORSALE: return "Buy cargo";
    case INSTALLLIGHTNINGSHIELD: case GETSPECIALLASER: case GETFUELCOMPACTOR: case GETHULLUPGRADED:
      return "Accept";
    case JAPORIDISEASE: case ALIENARTIFACT: case AMBASSADORJAREK: case TRANSPORTWILD: case GETREACTOR:
    case EXPERIMENT: case ALIENINVASION: case SPACEMONSTER: case DRAGONFLY: case SCARAB:
      return "Accept";
    default: return "";
  }
}

}  // namespace st
