// Space Trader for PocketBook Era Color: thin InkView layer over core/st_core.
// All game rules live in the core; this file draws screens and forwards taps.
// Space Trader 1.2.2 is Copyright (C) 2000-2002 Pieter Spronck (GPL v2 or later).
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "inkview.h"
#include "st_core.h"

using namespace st;

// ------------------------------------------------------------------ palette (flat, bold)
static const int C_WHITE = 0x00FFFFFF, C_BLACK = 0x00000000, C_GREY = 0x00555555;
static const int C_NAVY = 0x00182848, C_PARCH = 0x00E8EEF8, C_BTN = 0x00BCD4EE;
static const int C_GOOD = 0x00B8E0B8, C_BAD = 0x00F0B8B8, C_OFF = 0x00DDDDDD, C_GOLD = 0x00F0C040;
static const int C_RED = 0x00B02020, C_GREEN = 0x00208020, C_AMBER = 0x00D09000, C_SPACE = 0x000A1428;

static ifont *fMain = nullptr, *fSmall = nullptr, *fBig = nullptr, *fTiny = nullptr;
static int SW = 1264, SH = 1680;  // virtual (base) size: layout is written for 1264x1680

// ---- screen scaling: all layout code works in base units; these wrappers map them to real pixels
static double gScale = 1.0;
static int gRW = 1264, gRH = 1680;
static double gFontScale = 0.0;
static inline int Sc(int v) { return (int)(v * gScale + (v >= 0 ? 0.5 : -0.5)); }
static void vFillArea(int x, int y, int w, int h, int c) {
    int x0 = Sc(x), y0 = Sc(y), x1 = Sc(x + w), y1 = Sc(y + h);
    if (w > 0 && x1 <= x0) x1 = x0 + 1;
    if (h > 0 && y1 <= y0) y1 = y0 + 1;
    if (x1 > x0 && y1 > y0) FillArea(x0, y0, x1 - x0, y1 - y0, c);
}
static void vDrawTextRect(int x, int y, int w, int h, const char *s, int align) {
    DrawTextRect(Sc(x), Sc(y), Sc(w), Sc(h), s, align);
}
#define FillArea vFillArea
#define DrawTextRect vDrawTextRect
static void computeScale() {
    gRW = ScreenWidth();
    gRH = ScreenHeight();
    const double a = gRW / 1264.0, b = gRH / 1680.0;
    gScale = a < b ? a : b;
    if (gScale < 0.3 || gScale > 3.0) gScale = 1.0;
    SW = (int)(gRW / gScale + 0.5);
    SH = (int)(gRH / gScale + 0.5);
}
static void openFonts() {
    if (fMain && gFontScale == gScale) return;
    if (fMain) CloseFont(fMain);
    if (fSmall) CloseFont(fSmall);
    if (fBig) CloseFont(fBig);
    if (fTiny) CloseFont(fTiny);
    fMain = OpenFont("LiberationSans", Sc(44), 1);
    fSmall = OpenFont("LiberationSans", Sc(36), 1);
    fBig = OpenFont("LiberationSans", Sc(72), 1);
    fTiny = OpenFont("LiberationSans", Sc(28), 1);
    gFontScale = gScale;
}

// ------------------------------------------------------------------ app state
enum Screen {
    SC_TITLE, SC_NAME, SC_SKILLS, SC_HOME, SC_MARKET, SC_PAD, SC_YARD, SC_EQUIP, SC_SHIPS, SC_CREW, SC_BANK,
    SC_CHART, SC_STATUS, SC_NEWS, SC_SPECIAL, SC_MSG, SC_ENC, SC_PLUNDER, SC_CONFIRM, SC_OVER, SC_SCORES
};
enum PadKind { PK_BUY, PK_SELL, PK_DUMP, PK_LOAN, PK_PAYBACK, PK_ORBIT };
enum Pend { PD_NONE, PD_ENC, PD_WARP, PD_SPECIAL, PD_SHIP, PD_RETIRE };

static Game game;
static Screen scr = SC_TITLE, lastScr = (Screen)-1;
static std::string toast;
static int partials = 0;
static int tapX = 0, tapY = 0;

static PadKind padKind = PK_BUY;
static int padItem = 0;
static long padMax = 0, padValue = 0;
static std::string padTitle, padInfo;
static Screen padReturn = SC_HOME;

static std::string nameText;
static const size_t kMaxName = 20;
static int diffSel = NORMAL;
static int sk[4] = {1, 1, 1, 1};
static int skPool = 12;

static std::vector<std::string> popup, encLog;
static Pend pend = PD_NONE;
static int pendA = 0, pendB = 0;
static Screen confirmBack = SC_HOME;
static int eqTab = 0;
static int selSys = -1;
static bool scoreSaved = false;
static bool showNames = false;
static std::vector<std::string> encHist;

static const char *kSavePath = STATEPATH "/spacetrader.sav";
static const char *kSaveTmp = STATEPATH "/spacetrader.sav.tmp";
static const char *kScorePath = STATEPATH "/spacetrader.scores";

// ------------------------------------------------------------------ buttons
enum Kind {
    K_NONE = 0, K_NAV, K_BUY, K_SELL, K_KEY, K_CLR, K_DEL, K_MAX, K_OK, K_PADCANCEL, K_CH, K_NAMEDEL, K_NAMECLR,
    K_NAMEDONE, K_DIFF, K_SKPLUS, K_SKMINUS, K_START, K_CONTINUE, K_NEW, K_FUEL, K_REPAIR, K_POD, K_EQBUY,
    K_EQSELL, K_EQTAB, K_SHIP, K_HIRE, K_FIRE, K_LOAN, K_PAYBACK, K_INSURE, K_NEWSPAPER, K_SPECIAL, K_SPECYES,
    K_RETIRE, K_NAMES, K_AUTOFUEL, K_AUTOREPAIR, K_CHART, K_WARP, K_SING, K_ACT, K_PLUNDER, K_PLUNDERDONE, K_YES, K_NO, K_CONT, K_HOME
};
#define ID(k, a) ((int)(k) * 256 + (a))
struct Btn { int x, y, w, h, id; };
static std::vector<Btn> btns;

// ------------------------------------------------------------------ helpers
static std::string commas(long n) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%ld", n < 0 ? -n : n);
    std::string s = buf, out;
    int cnt = 0;
    for (int i = (int)s.size() - 1; i >= 0; i--) {
        out.insert(out.begin(), s[i]);
        if (++cnt % 3 == 0 && i > 0) out.insert(out.begin(), ',');
    }
    return n < 0 ? "-" + out : out;
}
static std::string cr(long n) { return commas(n) + " cr."; }

static void txt(int x, int y, int w, int h, const std::string &s, int align, ifont *f, int color) {
    SetFont(f, color);
    DrawTextRect(x, y, w, h, s.c_str(), align);
}

static std::vector<std::string> wrap(const std::string &s, int w, ifont *f) {
    std::vector<std::string> out;
    SetFont(f, C_BLACK);
    std::string para;
    for (size_t i = 0; i <= s.size(); i++) {
        if (i == s.size() || s[i] == '\n') {
            std::string cur, word;
            for (size_t j = 0; j <= para.size(); j++) {
                if (j == para.size() || para[j] == ' ') {
                    if (!word.empty()) {
                        std::string t = cur.empty() ? word : cur + " " + word;
                        if (!cur.empty() && StringWidth(t.c_str()) > Sc(w)) {
                            out.push_back(cur);
                            cur = word;
                        } else {
                            cur = t;
                        }
                        word.clear();
                    }
                } else {
                    word += para[j];
                }
            }
            out.push_back(cur);
            para.clear();
        } else {
            para += s[i];
        }
    }
    return out;
}

// Wrapped paragraph; returns the y below it.
static int para(int x, int y, int w, const std::string &s, int lineH, ifont *f, int color, int align = ALIGN_LEFT) {
    std::vector<std::string> v = wrap(s, w, f);
    for (size_t i = 0; i < v.size(); i++) {
        if (!v[i].empty()) txt(x, y, w, lineH, v[i], align | VALIGN_MIDDLE, f, color);
        y += lineH;
    }
    return y;
}

static void fillCircle(int cx, int cy, int r, int color) {
    for (int dy = -r; dy <= r; dy++) {
        const int half = (int)std::sqrt((double)(r * r - dy * dy));
        FillArea(cx - half, cy + dy, 2 * half + 1, 1, color);
    }
}

static void box(int x, int y, int w, int h, int fill, int border = 4) {
    FillArea(x, y, w, h, C_BLACK);
    FillArea(x + border, y + border, w - 2 * border, h - 2 * border, fill);
}

static void button(int id, int x, int y, int w, int h, const std::string &label, int fill, bool enabled = true,
                   ifont *f = nullptr, int textColor = C_BLACK) {
    if (!f) f = fMain;
    box(x, y, w, h, enabled ? fill : C_OFF);
    const int color = enabled ? textColor : 0x00888888;
    if (label.find('\n') == std::string::npos) {
        txt(x, y, w, h, label, ALIGN_CENTER | VALIGN_MIDDLE, f, color);
    } else {
        int n = 1;
        for (size_t i = 0; i < label.size(); i++)
            if (label[i] == '\n') n++;
        const int lh = (f == fBig) ? 90 : (f == fSmall) ? 44 : (f == fTiny) ? 34 : 56;
        std::string cur;
        int yy = y + (h - n * lh) / 2;
        for (size_t i = 0; i <= label.size(); i++) {
            if (i == label.size() || label[i] == '\n') {
                txt(x, yy, w, lh, cur, ALIGN_CENTER | VALIGN_MIDDLE, f, color);
                yy += lh;
                cur.clear();
            } else {
                cur += label[i];
            }
        }
    }
    if (enabled) {
        Btn b = {x, y, w, h, id};
        btns.push_back(b);
    }
}

static const int BACK_Y = 1450, BACK_H = 170;
static void backButton(const char *label = "Back") {
    button(ID(K_HOME, 0), 20, SH - 165, SW - 40, 140, label, C_BTN, true, fBig);
}
static void navButton(Screen s, int x, int y, int w, int h, const std::string &label, int fill = C_BTN,
                      bool enabled = true, ifont *f = nullptr) {
    button(ID(K_NAV, s), x, y, w, h, label, fill, enabled, f);
}

// ------------------------------------------------------------------ saving
static void saveGame() {
    if (game.phase != PH_DOCKED) return;
    const std::string s = game.serialize();
    {
        std::ofstream f(kSaveTmp, std::ios::binary | std::ios::trunc);
        if (!f) return;
        f << s;
        if (!f) return;
    }
    std::rename(kSaveTmp, kSavePath);
}
static bool loadInto(Game &g) {
    std::ifstream f(kSavePath, std::ios::binary);
    if (!f) return false;
    std::stringstream ss;
    ss << f.rdbuf();
    return g.deserialize(ss.str());
}
static void deleteSave() { std::remove(kSavePath); }
static bool haveSave() {
    std::ifstream f(kSavePath, std::ios::binary);
    return (bool)f;
}

// ------------------------------------------------------------------ high scores
struct Score { std::string name; int status, days, diff; long worth, score; };
static std::vector<Score> loadScores() {
    std::vector<Score> v;
    std::ifstream f(kScorePath);
    std::string line;
    while (std::getline(f, line)) {
        std::istringstream in(line);
        Score s;
        std::string nm;
        if (!std::getline(in, nm, '\t')) continue;
        s.name = nm;
        if (!(in >> s.status >> s.days >> s.diff >> s.worth >> s.score)) continue;
        v.push_back(s);
    }
    return v;
}
static void recordScore() {
    if (scoreSaved) return;
    scoreSaved = true;
    std::vector<Score> v = loadScores();
    Score s;
    s.name = game.commanderName;
    s.status = game.endStatus;
    s.days = game.days;
    s.diff = game.difficulty;
    s.worth = game.currentWorth();
    s.score = game.score(game.endStatus, game.days, s.worth, game.difficulty);
    v.push_back(s);
    std::stable_sort(v.begin(), v.end(), [](const Score &a, const Score &b) { return a.score > b.score; });
    if (v.size() > 5) v.resize(5);
    std::ofstream f(kScorePath, std::ios::trunc);
    for (size_t i = 0; i < v.size(); i++)
        f << v[i].name << '\t' << v[i].status << ' ' << v[i].days << ' ' << v[i].diff << ' ' << v[i].worth << ' ' << v[i].score << '\n';
}

// ------------------------------------------------------------------ flow
static void gotoPhase() {
    switch (game.phase) {
    case PH_DOCKED:
        scr = SC_HOME;
        encHist.clear();
        saveGame();
        break;
    case PH_ENCOUNTER: scr = SC_ENC; break;
    case PH_PLUNDER: scr = SC_PLUNDER; break;
    case PH_OVER:
        scr = SC_OVER;
        recordScore();
        deleteSave();
        break;
    }
}

// After warp / encounter calls: the messages either stay in the encounter log or go to a popup.
static std::string encHead;
static int encSeq0 = -1;
static void afterTravel() {
    if (game.phase == PH_ENCOUNTER) {
        if (!encHead.empty()) encHist.push_back("> " + encHead);
        for (size_t i = 0; i < game.msgs.size(); i++) encHist.push_back(game.msgs[i]);
        game.msgs.clear();
        if (game.travelSeq != encSeq0) {
            std::string first = game.encounterText();
            const size_t nl = first.find('\n');
            if (nl != std::string::npos) first = first.substr(0, nl);
            encHist.push_back("== " + first);
        }
        if (encHist.size() > 80) encHist.erase(encHist.begin(), encHist.begin() + (encHist.size() - 80));
        encHead.clear();
        encSeq0 = game.travelSeq;
        scr = SC_ENC;
        return;
    }
    encHead.clear();
    if (!game.msgs.empty()) {
        popup = game.msgs;
        game.msgs.clear();
        scr = SC_MSG;
        return;
    }
    gotoPhase();
}

static void afterDocked() {
    toast.clear();
    for (size_t i = 0; i < game.msgs.size(); i++) toast += (i ? "  " : "") + game.msgs[i];
    game.msgs.clear();
    if (game.phase == PH_OVER) {
        gotoPhase();
        return;
    }
    saveGame();
}

static void startNew() {
    game.newGame(nameText.empty() ? "Commander" : nameText, diffSel, sk[0], sk[1], sk[2], sk[3],
                 (unsigned)std::time(nullptr) ^ 0x5bd1e995u);
    deleteSave();
    scoreSaved = false;
    encLog.clear();
    popup.clear();
    toast.clear();
    scr = SC_HOME;
    saveGame();
}

static void openPad(PadKind k, int item, long maxv, const std::string &title, const std::string &info, Screen back) {
    padKind = k;
    padItem = item;
    padMax = maxv;
    padValue = 0;
    padTitle = title;
    padInfo = info;
    padReturn = back;
    scr = SC_PAD;
}

static void askConfirm(Pend p, int a, int b, const std::string &text, Screen back) {
    pend = p;
    pendA = a;
    pendB = b;
    game.confirmText = text;
    confirmBack = back;
    scr = SC_CONFIRM;
}

static int hullPct(const Ship &s, bool mine) {
    const long mx = mine ? game.hullStrength() : Shiptype[s.type].hull;
    if (mx <= 0) return 0;
    long p = s.hull * 100 / mx;
    return p < 0 ? 0 : p > 100 ? 100 : (int)p;
}
static int shieldPct(const Ship &s) {
    long cur = 0, mx = 0;
    for (int i = 0; i < MAXSHIELD; i++) {
        if (s.shield[i] < 0) break;
        cur += s.shieldStrength[i];
        mx += Shieldtype[s.shield[i]].power;
    }
    return mx > 0 ? (int)(cur * 100 / mx) : -1;
}

// ------------------------------------------------------------------ drawing: common
static void drawHeader() {
    FillArea(0, 0, SW, 100, C_NAVY);
    txt(24, 0, SW / 2 - 24, 100, game.commanderName, ALIGN_LEFT | VALIGN_MIDDLE, fMain, C_WHITE);
    const System &c = game.sys[game.merc[0].curSystem];
    txt(SW / 2, 0, SW / 2 - 24, 52, SolarSystemName[c.nameIndex], ALIGN_RIGHT | VALIGN_MIDDLE, fMain, C_WHITE);
    char b[48];
    std::snprintf(b, sizeof b, "Day %d", game.days);
    txt(SW / 2, 50, SW / 2 - 24, 46, b, ALIGN_RIGHT | VALIGN_MIDDLE, fSmall, 0x00C8D8F0);
}

static void statusRow(int x, int y, int w, const char *label, const std::string &value, int color) {
    txt(x, y, w / 2, 60, label, ALIGN_LEFT | VALIGN_MIDDLE, fSmall, C_GREY);
    txt(x + w / 2, y, w / 2, 60, value, ALIGN_RIGHT | VALIGN_MIDDLE, fMain, color);
}

static int drawStatus() {
    const int colW = SW / 2 - 40, lx = 24, rx = SW / 2 + 16, y0 = 108;
    statusRow(lx, y0, colW, "Credits", commas(game.credits), C_BLACK);
    statusRow(lx, y0 + 60, colW, "Debt", commas(game.debt), game.debt > 0 ? C_RED : C_BLACK);
    char b[48];
    std::snprintf(b, sizeof b, "%d/%d", game.fuel(), game.fuelTanks());
    statusRow(rx, y0, colW, "Fuel", b, game.fuel() < 3 ? C_RED : C_BLACK);
    std::snprintf(b, sizeof b, "%d%%", hullPct(game.ship, true));
    statusRow(rx, y0 + 60, colW, "Hull", b, hullPct(game.ship, true) < 40 ? C_RED : C_BLACK);
    FillArea(20, y0 + 126, SW - 40, 4, C_BLACK);
    return y0 + 138;
}

static void drawToast(int y) {
    if (toast.empty()) return;
    para(24, y, SW - 48, toast, 42, fSmall, C_RED, ALIGN_CENTER);
}

// ------------------------------------------------------------------ ship art (flat shapes, no original pictures)
static void tri(int x0, int y0, int x1, int y1, int x2, int y2, int color) {
    int ymin = std::min(y0, std::min(y1, y2)), ymax = std::max(y0, std::max(y1, y2));
    const int xs[3] = {x0, x1, x2}, ys[3] = {y0, y1, y2};
    for (int y = ymin; y <= ymax; y++) {
        int lo = 100000, hi = -100000;
        for (int e = 0; e < 3; e++) {
            const int a = e, b = (e + 1) % 3;
            if ((ys[a] <= y && ys[b] > y) || (ys[b] <= y && ys[a] > y)) {
                const int x = xs[a] + (xs[b] - xs[a]) * (y - ys[a]) / (ys[b] - ys[a]);
                lo = std::min(lo, x);
                hi = std::max(hi, x);
            }
        }
        if (hi >= lo) FillArea(lo, y, hi - lo + 1, 1, color);
    }
}

// 1950s pulp-style rockets: nose cone, banded body, portholes, tail fins, boosters and a flame.
// `accent` (0 = use the ship's own) recolors the nose, fins and stripes, so enemies can be told apart.
struct RocketStyle { int body, accent, fins, pods, ports, nose, bands, wide; };
static const RocketStyle kRockets[10] = {
    // body      accent    fins pods ports nose(0 ogive,1 blunt,2 needle) bands wide%
    {0x00E8DCC0, 0x00C85020, 3, 0, 1, 1, 1, 30},  // Flea: stubby cream/orange
    {0x00D8DCE4, 0x00C03030, 2, 0, 1, 2, 1, 20},  // Gnat: slim silver/red needle
    {0x00F0D860, 0x00B02828, 3, 0, 2, 0, 2, 26},  // Firefly: yellow/red
    {0x00C8D0DC, 0x002860B0, 2, 1, 1, 2, 1, 18},  // Mosquito: long blue dart
    {0x00F0C830, 0x00282828, 3, 2, 2, 0, 3, 28},  // Bumblebee: black-banded
    {0x0070A860, 0x00E0E0D0, 2, 0, 3, 1, 2, 38},  // Beetle: fat green freighter
    {0x00E8E8E8, 0x00C02020, 4, 2, 2, 0, 2, 26},  // Hornet: white/red warship
    {0x0090C060, 0x00506020, 3, 2, 3, 0, 2, 28},  // Grasshopper: green
    {0x00C09870, 0x00F0E8D0, 3, 0, 3, 1, 3, 40},  // Termite: brown hauler
    {0x00F0B820, 0x00181818, 4, 2, 2, 2, 4, 24},  // Wasp: yellow/black striker
};

static void drawRocket(int cx, int cy, int len, int accentOverride, int dir, int type) {
    const RocketStyle &r = kRockets[type < 0 ? 0 : type > 9 ? 9 : type];
    const int accent = accentOverride ? accentOverride : r.accent;
    const int H = len * r.wide / 100 + 8;
    const int tail = -len / 2, bodyEnd = len * 3 / 10 + (r.nose == 1 ? len / 8 : 0), noseLen = len / 2 - bodyEnd;
    auto X = [&](int u) { return cx + dir * u; };
    auto rect = [&](int u0, int u1, int v0, int v1, int col) {
        const int x0 = std::min(X(u0), X(u1)), w = std::abs(X(u1) - X(u0));
        if (w > 0 && v1 > v0) FillArea(x0, cy + v0, w, v1 - v0, col);
    };
    auto tr = [&](int u0, int v0, int u1, int v1, int u2, int v2, int col) {
        tri(X(u0), cy + v0, X(u1), cy + v1, X(u2), cy + v2, col);
    };
    // exhaust flame (behind everything)
    const int fl = len / 4;
    tr(tail, -H / 5, tail, H / 5, tail - fl, 0, C_AMBER);
    tr(tail, -H / 9, tail, H / 9, tail - fl * 2 / 3, 0, 0x00F8F060);
    // boosters (strapped on above and below)
    for (int p = 0; p < r.pods; p++) {
        const int side = (p % 2) ? 1 : -1;
        const int pv = side * (H / 2 + H / 8);
        const int ph = H / 3;
        rect(tail + len / 10, len / 6, pv - ph / 2 - 3, pv + ph / 2 + 3, C_BLACK);
        rect(tail + len / 10 + 3, len / 6 - 3, pv - ph / 2, pv + ph / 2, accent);
        tr(len / 6 - 3, pv - ph / 2, len / 6 - 3, pv + ph / 2, len / 6 + len / 10, pv, accent);
    }
    // tail fins (outline then fill)
    const int finH = H * 7 / 10 + 8;
    for (int sd = -1; sd <= 1; sd += 2) {
        tr(tail + len / 3 + 4, sd * H / 2, tail - 4, sd * H / 2, tail - len / 9 - 4, sd * (H / 2 + finH) + sd * 4, C_BLACK);
        tr(tail + len / 3, sd * (H / 2 - 2), tail, sd * (H / 2 - 2), tail - len / 9, sd * (H / 2 + finH), accent);
        if (r.fins >= 4)
            tr(tail + len / 2, sd * H / 2, tail + len / 4, sd * H / 2, tail + len / 4, sd * (H / 2 + finH / 2), accent);
    }
    if (r.fins == 3) rect(tail - len / 14, tail + len / 5, -H / 5, H / 5, accent);  // centre fin seen end-on
    // body: black outline pass, then colored pass
    for (int pass = 0; pass < 2; pass++) {
        const int g = pass == 0 ? 4 : 0, col = pass == 0 ? C_BLACK : r.body;
        rect(tail - g, bodyEnd, -H / 2 - g, H / 2 + g, col);
        for (int du = 0; du < noseLen; du += 2) {
            const double t = (double)du / noseLen;
            double half = r.nose == 2 ? (H / 2.0) * (1.0 - t) : (H / 2.0) * std::sqrt(1.0 - t * t);
            if (r.nose == 0) half = (H / 2.0) * std::pow(1.0 - t * t, 0.75);
            const int hh = (int)half + g;
            rect(bodyEnd + du, bodyEnd + du + 2, -hh, hh, (pass == 1 && t > 0.62) ? accent : col);
        }
    }
    // stripes
    for (int b = 0; b < r.bands; b++) {
        const int u = tail + len / 7 + b * len / 9;
        rect(u, u + len / 24 + 2, -H / 2, H / 2, accent);
    }
    // portholes
    for (int p = 0; p < r.ports; p++) {
        const int u = bodyEnd - len / 14 - p * len / 7 - (r.bands > 2 ? len / 20 : 0);
        fillCircle(X(u), cy, H / 7 + 3, C_BLACK);
        fillCircle(X(u), cy, H / 7, 0x0090D0F0);
    }
}

static void drawMonster(int cx, int cy, int s, int dir) {
    for (int t = -2; t <= 2; t++)  // tentacles
        for (int k = 0; k < 7; k++) {
            const int x = cx + dir * (s / 3 + k * s / 8), y = cy + t * s / 4 + (int)(std::sin(k * 1.1 + t) * s / 10);
            fillCircle(x, y, std::max(4, s / 14 - k), 0x00603080);
        }
    fillCircle(cx, cy, s / 2, 0x00703898);
    fillCircle(cx - dir * s / 5, cy - s / 8, s / 6, C_WHITE);
    fillCircle(cx - dir * s / 5, cy - s / 8, s / 11, C_BLACK);
    FillArea(cx - s / 3, cy + s / 5, s * 2 / 3, 10, C_BLACK);
}

static void drawBug(int cx, int cy, int len, int dir, int type) {
    const bool dragon = type == 11, mantis = type == 12;
    const int col = dragon ? 0x0030A8B8 : mantis ? 0x0070C040 : 0x00D8A820;
    if (type == 13) {  // scarab: gold dome with legs
        for (int dy = 0; dy < len / 3; dy++) {
            const int half = (int)(len / 2.0 * std::sqrt(1.0 - (double)dy * dy / ((len / 3.0) * (len / 3.0))));
            FillArea(cx - half, cy - dy, 2 * half, 1, col);
        }
        FillArea(cx - len / 2, cy, len, 8, C_BLACK);
        FillArea(cx - 6, cy - len / 3, 12, len / 3, 0x00806010);
        for (int l = 0; l < 3; l++) { FillArea(cx - len / 3 + l * len / 3, cy + 8, 8, len / 6, C_BLACK); }
        return;
    }
    // slim insect-rocket body with wings
    FillArea(cx - len / 2, cy - len / 12 - 4, len, len / 6 + 8, C_BLACK);
    FillArea(cx - len / 2 + 4, cy - len / 12, len - 8, len / 6, col);
    fillCircle(cx + dir * len / 2, cy, len / 9, col);
    fillCircle(cx + dir * (len / 2 + len / 20), cy - len / 30, len / 22, C_WHITE);
    tri(cx - len / 6, cy - len / 12, cx + len / 6, cy - len / 12, cx - len / 3, cy - len / 2, dragon ? 0x00A0E0F0 : 0x00507030);
    tri(cx - len / 6, cy + len / 12, cx + len / 6, cy + len / 12, cx - len / 3, cy + len / 2, dragon ? 0x00A0E0F0 : 0x00507030);
    if (mantis) {
        FillArea(cx + dir * len / 3 - 6, cy + len / 12, 12, len / 4, col);
        FillArea(cx + dir * len / 3 - 6, cy + len / 3, len / 6, 10, col);
    }
}

// Facing right (dir=1) or left (dir=-1). `accent` recolors rockets (0 = their own).
static void drawShip(int cx, int cy, int len, int accent, int dir, int shipType) {
    if (shipType <= 9) drawRocket(cx, cy, len, accent, dir, shipType);
    else if (shipType == 10) drawMonster(cx, cy, len * 2 / 3, dir);
    else if (shipType == 14) {  // the bottle
        FillArea(cx - 40, cy - 30, 80, 90, 0x0060B070);
        FillArea(cx - 14, cy - 80, 28, 55, 0x0060B070);
        FillArea(cx - 18, cy - 94, 36, 16, 0x00B08040);
        FillArea(cx - 24, cy - 6, 48, 40, C_PARCH);
    } else drawBug(cx, cy, len, dir, shipType);
}

static int oppColor() {
    const int e = game.encounterType;
    if (encPolice(e) || e == POSTMARIEPOLICEENCOUNTER) return 0x004070D0;
    if (encPirate(e)) return C_RED;
    if (encTrader(e)) return 0x00409040;
    if (e == MARIECELESTEENCOUNTER || e == BOTTLEOLDENCOUNTER || e == BOTTLEGOODENCOUNTER) return 0x00909090;
    return 0x00A040C0;
}

// ------------------------------------------------------------------ screens
static void drawTitle() {
    FillArea(0, 0, SW, 760, C_SPACE);
    unsigned s = 12345;
    for (int i = 0; i < 90; i++) {
        s = s * 1103515245u + 12345u;
        const int x = (int)((s >> 8) % (unsigned)SW);
        s = s * 1103515245u + 12345u;
        const int y = (int)((s >> 8) % 740u);
        FillArea(x, y, 4, 4, C_WHITE);
    }
    fillCircle(1000, 250, 150, 0x00C07030);
    fillCircle(1040, 220, 100, 0x00D89040);
    FillArea(840, 300, 330, 10, 0x00808890);
    drawShip(420, 470, 480, 0, 1, 6);
    txt(0, 40, SW, 130, "SPACE TRADER", ALIGN_CENTER | VALIGN_MIDDLE, fBig, C_GOLD);
    txt(0, 160, SW, 60, "for the PocketBook Era Color", ALIGN_CENTER | VALIGN_MIDDLE, fSmall, 0x00C8D8F0);

    int y = 790;
    const std::string credits =
        "Space Trader 1.2.2 by Pieter Spronck. Copyright 2000-2002 Pieter Spronck. Additional coding by "
        "Sam Anderson and Samuel Goldstein. Based on Dope Wars by Matt Lee. Free software under the GNU GPL "
        "v2 or later. This is an unofficial port; all pictures here are new.";
    y = para(40, y, SW - 80, credits, 42, fSmall, C_GREY);
    y += 20;
    if (haveSave()) button(ID(K_CONTINUE, 0), 20, y, SW - 40, 170, "Continue game", C_GOOD, true, fBig);
    y += 190;
    navButton(SC_NAME, 20, y, SW - 40, 170, "New game", C_GOLD, true, fBig);
    y += 190;
    navButton(SC_SCORES, 20, y, SW - 40, 150, "High scores", C_BTN, true, fMain);
}

static void drawName() {
    txt(0, 60, SW, 90, "Commander,", ALIGN_CENTER | VALIGN_MIDDLE, fBig, C_NAVY);
    txt(0, 150, SW, 70, "what is your name?", ALIGN_CENTER | VALIGN_MIDDLE, fMain, C_BLACK);
    box(20, 250, SW - 40, 140, C_PARCH, 6);
    txt(40, 250, SW - 80, 140, nameText.empty() ? std::string("Commander") : nameText, ALIGN_CENTER | VALIGN_MIDDLE, fBig,
        nameText.empty() ? 0x00A0A0B0 : C_BLACK);
    static const char *rows[4] = {"1234567890", "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM"};
    const int gap = 8, kh = 130;
    const int kw = (SW - 40 - 9 * gap) / 10;
    int y = 430;
    for (int r = 0; r < 4; r++) {
        const int n = (int)std::string(rows[r]).size();
        const int rowW = n * kw + (n - 1) * gap;
        int x = (SW - rowW) / 2;
        for (int c = 0; c < n; c++) {
            char label[2] = {rows[r][c], 0};
            button(ID(K_CH, (unsigned char)rows[r][c]), x, y, kw, kh, label, C_BTN);
            x += kw + gap;
        }
        y += kh + gap;
    }
    y += 10;
    const int bw = (SW - 40 - 2 * gap) / 3;
    button(ID(K_CH, ' '), 20, y, bw, 140, "Space", C_BTN);
    button(ID(K_NAMEDEL, 0), 20 + bw + gap, y, bw, 140, "Del", C_OFF);
    button(ID(K_NAMECLR, 0), 20 + 2 * (bw + gap), y, bw, 140, "Clear", C_BAD);
    y += 160;
    button(ID(K_NAMEDONE, 0), 20, y, SW - 40, 170, "Next", C_GOOD, true, fBig);
}

static void drawSkills() {
    txt(0, 40, SW, 90, "Your skills", ALIGN_CENTER | VALIGN_MIDDLE, fBig, C_NAVY);
    txt(0, 130, SW, 60, "Difficulty", ALIGN_CENTER | VALIGN_MIDDLE, fMain, C_BLACK);
    const int bw = (SW - 40 - 4 * 10) / 5;
    for (int d = 0; d < MAXDIFFICULTY; d++) {
        std::string label = DifficultyLevel[d];
        button(ID(K_DIFF, d), 20 + d * (bw + 10), 200, bw, 120, label, d == diffSel ? C_GOLD : C_BTN, true, fSmall);
    }
    char b[96];
    std::snprintf(b, sizeof b, "Skill points left: %d", skPool);
    txt(0, 350, SW, 70, b, ALIGN_CENTER | VALIGN_MIDDLE, fMain, skPool ? C_RED : C_GREEN);
    static const char *names[4] = {"Pilot", "Fighter", "Trader", "Engineer"};
    for (int i = 0; i < 4; i++) {
        const int y = 440 + i * 170;
        box(20, y, SW - 40, 150, C_PARCH, 4);
        txt(50, y, 400, 150, names[i], ALIGN_LEFT | VALIGN_MIDDLE, fMain, C_BLACK);
        button(ID(K_SKMINUS, i), 520, y + 15, 200, 120, "-", C_BAD, sk[i] > 1, fBig);
        std::snprintf(b, sizeof b, "%d", sk[i]);
        txt(720, y, 160, 150, b, ALIGN_CENTER | VALIGN_MIDDLE, fBig, C_BLACK);
        button(ID(K_SKPLUS, i), 880, y + 15, 200, 120, "+", C_GOOD, sk[i] < MAXSKILL && skPool > 0, fBig);
    }
    para(40, 1130, SW - 80, "Pilot: flying and escaping. Fighter: combat accuracy. Trader: better prices. Engineer: repairs and weapon strength.",
         42, fSmall, C_GREY);
    button(ID(K_START, 0), 20, SH - 230, SW - 40, 170, "Start game", C_GOOD, skPool == 0, fBig);
}

static std::string statusText(const System &c) {
    return c.status == UNEVENTFUL ? "no particular event" : StatusName[c.status];
}

static void drawHome() {
    drawHeader();
    int y = drawStatus();
    const System &c = game.sys[game.merc[0].curSystem];
    const PoliticsInfo &pol = Politics[c.politics];
    box(20, y, SW - 40, 350, C_PARCH, 4);
    char b[160];
    std::snprintf(b, sizeof b, "Size %s    Tech %s", SystemSizeName[c.size], TechLevelName[c.tech]);
    txt(40, y + 6, SW - 80, 48, b, ALIGN_LEFT | VALIGN_MIDDLE, fSmall, C_BLACK);
    std::snprintf(b, sizeof b, "Government: %s", pol.name);
    txt(40, y + 54, SW - 80, 48, b, ALIGN_LEFT | VALIGN_MIDDLE, fSmall, C_BLACK);
    std::snprintf(b, sizeof b, "Resources: %s", SpecialResourceName[c.resources]);
    txt(40, y + 102, SW - 80, 48, b, ALIGN_LEFT | VALIGN_MIDDLE, fSmall, C_BLACK);
    std::snprintf(b, sizeof b, "Status: %s", statusText(c).c_str());
    txt(40, y + 150, SW - 80, 48, b, ALIGN_LEFT | VALIGN_MIDDLE, fSmall, C_BLACK);
    std::snprintf(b, sizeof b, "Police %s, pirates %s, traders %s", ActivityName[pol.strengthPolice],
                  ActivityName[pol.strengthPirates], ActivityName[pol.strengthTraders]);
    txt(40, y + 198, SW - 80, 48, b, ALIGN_LEFT | VALIGN_MIDDLE, fSmall, C_BLACK);
    std::snprintf(b, sizeof b, "Cargo %d/%d    Worth %s", game.filledCargoBays(), game.totalCargoBays(), cr(game.currentWorth()).c_str());
    txt(40, y + 246, SW - 80, 48, b, ALIGN_LEFT | VALIGN_MIDDLE, fSmall, C_BLACK);
    if (game.specialAvailable())
        txt(40, y + 294, SW - 80, 48, std::string("! ") + SpecialEvent[c.special].title, ALIGN_LEFT | VALIGN_MIDDLE, fSmall, C_RED);
    y += 365;
    drawToast(y - 4);
    y += 30;
    const int bw = (SW - 60) / 2, bh = 150;
    navButton(SC_MARKET, 20, y, bw, bh, "Buy / sell\ncargo", C_GOOD);
    navButton(SC_YARD, 40 + bw, y, bw, bh, "Shipyard", C_BTN);
    y += bh + 12;
    navButton(SC_CREW, 20, y, bw, bh, "Personnel", C_BTN);
    navButton(SC_BANK, 40 + bw, y, bw, bh, "Bank &\ninsurance", C_BTN);
    y += bh + 12;
    char nb[48];
    std::snprintf(nb, sizeof nb, "Newspaper\n(%d cr.)", game.difficulty + 1);
    button(ID(K_NEWSPAPER, 0), 20, y, bw, bh, nb, C_BTN);
    navButton(SC_STATUS, 40 + bw, y, bw, bh, "Commander\n& quests", C_BTN);
    y += bh + 12;
    button(ID(K_SPECIAL, 0), 20, y, bw, bh, "Special\nevent", C_GOLD, game.specialAvailable());
    button(ID(K_RETIRE, 0), 40 + bw, y, bw, bh, "Retire", C_BAD);
    y += bh + 12;
    navButton(SC_CHART, 20, y, SW - 40, 170, "Star chart / Warp", C_GOLD, true, fBig);
}

static void drawMarket() {
    drawHeader();
    int y = drawStatus() - 6;
    txt(20, y, 270, 44, "Good", ALIGN_LEFT | VALIGN_MIDDLE, fSmall, C_GREY);
    txt(260, y, 130, 44, "Buy", ALIGN_RIGHT | VALIGN_MIDDLE, fSmall, C_GREY);
    txt(400, y, 130, 44, "Sell", ALIGN_RIGHT | VALIGN_MIDDLE, fSmall, C_GREY);
    txt(530, y, 100, 44, "Qty", ALIGN_RIGHT | VALIGN_MIDDLE, fSmall, C_GREY);
    txt(630, y, 110, 44, "Hold", ALIGN_RIGHT | VALIGN_MIDDLE, fSmall, C_GREY);
    y += 46;
    const System &c = game.sys[game.merc[0].curSystem];
    for (int i = 0; i < MAXTRADEITEM; i++) {
        const int ry = y + i * 106;
        FillArea(16, ry, SW - 32, 100, (i % 2) ? 0x00F4F4F8 : C_PARCH);
        txt(24, ry, 240, 100, Tradeitem[i].name, ALIGN_LEFT | VALIGN_MIDDLE, fSmall, C_BLACK);
        const bool canBuy = c.qty[i] > 0 && game.buyPrice[i] > 0;
        txt(240, ry, 150, 100, canBuy ? commas(game.buyPrice[i]) : "-", ALIGN_RIGHT | VALIGN_MIDDLE, fSmall, C_BLACK);
        txt(390, ry, 140, 100, game.sellPrice[i] > 0 ? commas(game.sellPrice[i]) : "-", ALIGN_RIGHT | VALIGN_MIDDLE, fSmall, C_BLACK);
        txt(530, ry, 100, 100, canBuy ? commas(c.qty[i]) : "0", ALIGN_RIGHT | VALIGN_MIDDLE, fSmall, C_GREY);
        txt(630, ry, 100, 100, commas(game.ship.cargo[i]), ALIGN_RIGHT | VALIGN_MIDDLE, fMain, C_BLACK);
        button(ID(K_BUY, i), 760, ry + 7, 220, 86, "Buy", C_GOOD, canBuy, fMain);
        const bool sellable = game.ship.cargo[i] > 0;
        button(ID(K_SELL, i), 996, ry + 7, 252, 86, game.sellPrice[i] > 0 ? "Sell" : "Dump", C_GOLD, sellable, fMain);
    }
    y += MAXTRADEITEM * 106;
    drawToast(y);
    backButton();
}

static void drawPad() {
    drawHeader();
    txt(20, 120, SW - 40, 80, padTitle, ALIGN_CENTER | VALIGN_MIDDLE, fMain, C_NAVY);
    int y = para(40, 200, SW - 80, padInfo, 44, fSmall, C_GREY, ALIGN_CENTER);
    y = std::max(y, 330) + 10;
    box(20, y, SW - 40, 150, C_PARCH, 6);
    txt(40, y, SW - 80, 150, commas(padValue), ALIGN_RIGHT | VALIGN_MIDDLE, fBig, padValue > padMax ? C_RED : C_BLACK);
    y += 170;
    drawToast(y - 10);
    y += 40;
    const int kw = (SW - 40 - 40) / 3, kh = 150;
    const int keys[4][3] = {{1, 2, 3}, {4, 5, 6}, {7, 8, 9}, {-1, 0, -2}};
    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 3; c++) {
            const int v = keys[r][c];
            const int kx = 20 + c * (kw + 20), ky = y + r * (kh + 14);
            if (v >= 0) {
                char b[4];
                std::snprintf(b, sizeof b, "%d", v);
                button(ID(K_KEY, v), kx, ky, kw, kh, b, C_BTN, true, fBig);
            } else if (v == -1) {
                button(ID(K_CLR, 0), kx, ky, kw, kh, "Clear", C_OFF);
            } else {
                button(ID(K_DEL, 0), kx, ky, kw, kh, "Del", C_OFF);
            }
        }
    }
    y += 4 * (kh + 14) + 10;
    button(ID(K_MAX, 0), 20, y, kw, 150, "Max", C_GOLD);
    button(ID(K_PADCANCEL, 0), 20 + kw + 20, y, kw, 150, "Cancel", C_BAD);
    button(ID(K_OK, 0), 20 + 2 * (kw + 20), y, kw, 150, "OK", C_GOOD, true, fBig);
}

static void drawYard() {
    drawHeader();
    int y = drawStatus() + 4;
    const ShipTypeInfo &st = Shiptype[game.ship.type];
    char b[200];
    box(20, y, SW - 40, 330, C_PARCH, 4);
    std::snprintf(b, sizeof b, "Your ship: %s", st.name);
    txt(40, y + 6, SW - 80, 52, b, ALIGN_LEFT | VALIGN_MIDDLE, fMain, C_NAVY);
    std::snprintf(b, sizeof b, "Cargo bays %d/%d   Crew quarters %d", game.filledCargoBays(), game.totalCargoBays(), st.crewQuarters);
    txt(40, y + 62, SW - 80, 46, b, ALIGN_LEFT | VALIGN_MIDDLE, fSmall, C_BLACK);
    std::string w = "Weapons:", sh = "Shields:", g = "Gadgets:";
    for (int i = 0; i < st.weaponSlots; i++) w += std::string(" ") + (game.ship.weapon[i] >= 0 ? Weapontype[game.ship.weapon[i]].name : "-") + (i + 1 < st.weaponSlots ? "," : "");
    for (int i = 0; i < st.shieldSlots; i++) sh += std::string(" ") + (game.ship.shield[i] >= 0 ? Shieldtype[game.ship.shield[i]].name : "-") + (i + 1 < st.shieldSlots ? "," : "");
    for (int i = 0; i < st.gadgetSlots; i++) g += std::string(" ") + (game.ship.gadget[i] >= 0 ? Gadgettype[game.ship.gadget[i]].name : "-") + (i + 1 < st.gadgetSlots ? "," : "");
    int yy = y + 108;
    if (st.weaponSlots) yy = para(40, yy, SW - 80, w, 40, fTiny, C_BLACK);
    if (st.shieldSlots) yy = para(40, yy, SW - 80, sh, 40, fTiny, C_BLACK);
    if (st.gadgetSlots) yy = para(40, yy, SW - 80, g, 40, fTiny, C_BLACK);
    std::snprintf(b, sizeof b, "Escape pod: %s", game.escapePod ? "yes" : "no");
    txt(40, y + 280, SW - 80, 44, b, ALIGN_LEFT | VALIGN_MIDDLE, fSmall, C_BLACK);
    y += 345;
    const int bw = (SW - 60) / 2, bh = 160;
    const long fuelCost = (long)(game.fuelTanks() - game.fuel()) * st.costOfFuel;
    const long repCost = (game.hullStrength() - game.ship.hull) * st.repairCosts;
    std::snprintf(b, sizeof b, "Fill fuel tank\n%s", fuelCost > 0 ? cr(fuelCost).c_str() : "full");
    button(ID(K_FUEL, 0), 20, y, bw, bh, b, C_GOOD, fuelCost > 0);
    std::snprintf(b, sizeof b, "Repair hull\n%s", repCost > 0 ? cr(repCost).c_str() : "undamaged");
    button(ID(K_REPAIR, 0), 40 + bw, y, bw, bh, b, C_GOOD, repCost > 0);
    y += bh + 12;
    button(ID(K_POD, 0), 20, y, bw, bh, game.escapePod ? "Escape pod\n(owned)" : "Escape pod\n2,000 cr.", C_GOLD, !game.escapePod);
    navButton(SC_EQUIP, 40 + bw, y, bw, bh, "Equipment");
    y += bh + 12;
    navButton(SC_SHIPS, 20, y, SW - 40, bh, "Buy a different ship", C_BTN, true, fMain);
    y += bh + 12;
    button(ID(K_AUTOFUEL, 0), 20, y, bw, 130, game.autoFuel ? "Auto-refuel on\narrival: ON" : "Auto-refuel on\narrival: off", game.autoFuel ? C_GOOD : C_BTN, true, fMain);
    button(ID(K_AUTOREPAIR, 0), 40 + bw, y, bw, 130, game.autoRepair ? "Auto-repair on\narrival: ON" : "Auto-repair on\narrival: off", game.autoRepair ? C_GOOD : C_BTN, true, fMain);
    y += 140;
    drawToast(y);
    backButton();
}

static void drawEquip() {
    drawHeader();
    int y = drawStatus();
    const int bw = (SW - 50) / 2;
    button(ID(K_EQTAB, 0), 20, y, bw, 100, "Buy", eqTab == 0 ? C_GOLD : C_BTN);
    button(ID(K_EQTAB, 1), 30 + bw, y, bw, 100, "Sell", eqTab == 1 ? C_GOLD : C_BTN);
    y += 112;
    const ShipTypeInfo &st = game.ship.type >= 0 ? Shiptype[game.ship.type] : Shiptype[0];
    char b[120];
    if (eqTab == 0) {
        std::snprintf(b, sizeof b, "Slots: weapons %d, shields %d, gadgets %d", st.weaponSlots, st.shieldSlots, st.gadgetSlots);
        txt(24, y, SW - 48, 46, b, ALIGN_LEFT | VALIGN_MIDDLE, fSmall, C_GREY);
        y += 50;
        int row = 0;
        for (int kind = 0; kind < 3; kind++) {
            const int n = kind == 0 ? 3 : kind == 1 ? 2 : 5;
            for (int i = 0; i < n; i++, row++) {
                const long p = game.equipPrice(kind, i);
                const int ry = y + row * 100;
                FillArea(16, ry, SW - 32, 92, (row % 2) ? 0x00F4F4F8 : C_PARCH);
                std::string nm = kind == 0 ? Weapontype[i].name : kind == 1 ? Shieldtype[i].name : Gadgettype[i].name;
                if (kind == 0) nm += " (" + std::to_string(Weapontype[i].power) + ")";
                if (kind == 1) nm += " (" + std::to_string(Shieldtype[i].power) + ")";
                txt(24, ry, 640, 92, nm, ALIGN_LEFT | VALIGN_MIDDLE, fSmall, C_BLACK);
                txt(560, ry, 360, 92, p > 0 ? commas(p) : "n/a", ALIGN_RIGHT | VALIGN_MIDDLE, fSmall, C_BLACK);
                button(ID(K_EQBUY, kind * 8 + i), 940, ry + 6, 300, 80, "Buy", C_GOOD, p > 0, fSmall);
            }
        }
        y += row * 100;
    } else {
        int row = 0;
        for (int kind = 0; kind < 3; kind++) {
            const int slots = kind == 0 ? st.weaponSlots : kind == 1 ? st.shieldSlots : st.gadgetSlots;
            for (int i = 0; i < slots; i++, row++) {
                const int item = kind == 0 ? game.ship.weapon[i] : kind == 1 ? game.ship.shield[i] : game.ship.gadget[i];
                const int ry = y + row * 100;
                FillArea(16, ry, SW - 32, 92, (row % 2) ? 0x00F4F4F8 : C_PARCH);
                std::string nm = item < 0 ? "(empty slot)" : kind == 0 ? Weapontype[item].name : kind == 1 ? Shieldtype[item].name : Gadgettype[item].name;
                txt(24, ry, 640, 92, nm, ALIGN_LEFT | VALIGN_MIDDLE, fSmall, item < 0 ? C_GREY : C_BLACK);
                const long p = item < 0 ? 0 : game.equipSellPrice(kind, i);
                txt(560, ry, 360, 92, item < 0 ? "" : commas(p), ALIGN_RIGHT | VALIGN_MIDDLE, fSmall, C_BLACK);
                button(ID(K_EQSELL, kind * 4 + i), 940, ry + 6, 300, 80, "Sell", C_GOLD, item >= 0, fSmall);
            }
        }
        y += row * 100;
    }
    drawToast(y + 4);
    button(ID(K_NAV, SC_YARD), 20, SH - 165, SW - 40, 140, "Back", C_BTN, true, fBig);
}

static void drawShips() {
    drawHeader();
    int y = drawStatus();
    game.determineShipPrices();
    txt(24, y, SW - 48, 46, "Prices include trade-in of your ship.", ALIGN_LEFT | VALIGN_MIDDLE, fSmall, C_GREY);
    y += 50;
    for (int i = 0; i < MAXSHIPTYPE; i++) {
        const ShipTypeInfo &s = Shiptype[i];
        const int ry = y + i * 106;
        const long p = game.shipPrice[i];
        FillArea(16, ry, SW - 32, 100, (i % 2) ? 0x00F4F4F8 : C_PARCH);
        txt(24, ry + 0, 560, 50, s.name, ALIGN_LEFT | VALIGN_MIDDLE, fMain, i == game.ship.type ? C_RED : C_BLACK);
        char b[160];
        std::snprintf(b, sizeof b, "Bays %d  Fuel %d  W%d S%d G%d  Crew %d", s.cargoBays, s.fuelTanks, s.weaponSlots, s.shieldSlots, s.gadgetSlots, s.crewQuarters);
        txt(24, ry + 50, 800, 48, b, ALIGN_LEFT | VALIGN_MIDDLE, fTiny, C_GREY);
        txt(640, ry + 0, 300, 50, p > 0 ? commas(p) : "n/a", ALIGN_RIGHT | VALIGN_MIDDLE, fSmall, C_BLACK);
        button(ID(K_SHIP, i), 960, ry + 7, 280, 86, i == game.ship.type ? "Yours" : "Buy", C_GOOD, p != 0 && i != game.ship.type, fMain);
    }
    y += MAXSHIPTYPE * 106;
    drawToast(y);
    button(ID(K_NAV, SC_YARD), 20, SH - 165, SW - 40, 140, "Back", C_BTN, true, fBig);
}

static void skillLine(int x, int y, int w, const char *label, int base, int eff) {
    char b[64];
    std::snprintf(b, sizeof b, "%s %d", label, eff);
    (void)base;
    txt(x, y, w, 46, b, ALIGN_LEFT | VALIGN_MIDDLE, fSmall, C_BLACK);
}

static void drawCrew() {
    drawHeader();
    int y = drawStatus();
    const ShipTypeInfo &st = Shiptype[game.ship.type];
    char b[160];
    std::snprintf(b, sizeof b, "Daily mercenary pay: %s", cr(game.mercenaryMoney()).c_str());
    txt(24, y, SW - 48, 50, b, ALIGN_LEFT | VALIGN_MIDDLE, fSmall, C_GREY);
    y += 56;
    for (int slot = 0; slot < MAXCREW; slot++) {
        const int ry = y + slot * 190;
        if (slot >= st.crewQuarters) {
            box(20, ry, SW - 40, 176, C_OFF, 4);
            txt(40, ry, SW - 80, 176, "(no crew quarters)", ALIGN_LEFT | VALIGN_MIDDLE, fSmall, C_GREY);
            continue;
        }
        box(20, ry, SW - 40, 176, C_PARCH, 4);
        const int m = game.ship.crew[slot];
        if (m < 0) {
            txt(40, ry, SW - 80, 176, "(empty quarters)", ALIGN_LEFT | VALIGN_MIDDLE, fSmall, C_GREY);
            continue;
        }
        const Crew &c = game.merc[m];
        txt(40, ry + 6, 700, 52, slot == 0 ? game.commanderName + " (you)" : MercenaryName[m], ALIGN_LEFT | VALIGN_MIDDLE, fMain, C_NAVY);
        std::snprintf(b, sizeof b, "Pilot %d  Fighter %d  Trader %d  Engineer %d", c.pilot, c.fighter, c.trader, c.engineer);
        txt(40, ry + 66, SW - 80, 48, b, ALIGN_LEFT | VALIGN_MIDDLE, fSmall, C_BLACK);
        if (slot > 0) {
            std::snprintf(b, sizeof b, "%s per day", cr(game.mercHirePrice(m)).c_str());
            txt(40, ry + 118, 600, 48, b, ALIGN_LEFT | VALIGN_MIDDLE, fSmall, C_GREY);
            button(ID(K_FIRE, slot), SW - 340, ry + 106, 290, 60, "Fire", C_BAD, true, fSmall);
        }
    }
    y += MAXCREW * 190 + 6;
    const int hire = game.mercForHire();
    box(20, y, SW - 40, 260, hire >= 0 ? C_GOOD : C_OFF, 4);
    if (hire >= 0) {
        const Crew &c = game.merc[hire];
        txt(40, y + 8, SW - 80, 52, std::string("For hire here: ") + MercenaryName[hire], ALIGN_LEFT | VALIGN_MIDDLE, fMain, C_NAVY);
        std::snprintf(b, sizeof b, "Pilot %d  Fighter %d  Trader %d  Engineer %d", c.pilot, c.fighter, c.trader, c.engineer);
        txt(40, y + 66, SW - 80, 48, b, ALIGN_LEFT | VALIGN_MIDDLE, fSmall, C_BLACK);
        std::snprintf(b, sizeof b, "%s per day", cr(game.mercHirePrice(hire)).c_str());
        txt(40, y + 118, 600, 48, b, ALIGN_LEFT | VALIGN_MIDDLE, fSmall, C_GREY);
        button(ID(K_HIRE, 0), 40, y + 170, SW - 80, 80, "Hire", C_GOLD, true, fSmall);
    } else {
        txt(40, y, SW - 80, 260, "No mercenary is for hire here.", ALIGN_CENTER | VALIGN_MIDDLE, fSmall, C_GREY);
    }
    y += 270;
    drawToast(y);
    backButton();
}

static void drawBank() {
    drawHeader();
    int y = drawStatus() + 6;
    char b[160];
    box(20, y, SW - 40, 260, C_PARCH, 4);
    txt(40, y + 6, SW - 80, 56, "Intergalactic Bank", ALIGN_LEFT | VALIGN_MIDDLE, fMain, C_NAVY);
    std::snprintf(b, sizeof b, "Debt: %s", cr(game.debt).c_str());
    txt(40, y + 66, SW - 80, 50, b, ALIGN_LEFT | VALIGN_MIDDLE, fSmall, game.debt > 0 ? C_RED : C_BLACK);
    std::snprintf(b, sizeof b, "Credit limit: %s", cr(game.maxLoan()).c_str());
    txt(40, y + 116, SW - 80, 50, b, ALIGN_LEFT | VALIGN_MIDDLE, fSmall, C_BLACK);
    txt(40, y + 166, SW - 80, 50, "Interest: ten percent of the debt per day.", ALIGN_LEFT | VALIGN_MIDDLE, fSmall, C_GREY);
    y += 275;
    const int bw = (SW - 60) / 2;
    button(ID(K_LOAN, 0), 20, y, bw, 180, "Borrow", C_GOLD, game.debt < game.maxLoan(), fBig);
    button(ID(K_PAYBACK, 0), 40 + bw, y, bw, 180, "Pay back", C_GOOD, game.debt > 0 && game.credits > 0, fBig);
    y += 205;
    box(20, y, SW - 40, 260, C_PARCH, 4);
    txt(40, y + 6, SW - 80, 56, "Ship insurance", ALIGN_LEFT | VALIGN_MIDDLE, fMain, C_NAVY);
    std::snprintf(b, sizeof b, "Insured: %s    No-claim days: %d", game.insurance ? "yes" : "no", game.noClaim);
    txt(40, y + 66, SW - 80, 50, b, ALIGN_LEFT | VALIGN_MIDDLE, fSmall, C_BLACK);
    std::snprintf(b, sizeof b, "Daily premium: %s", cr(game.insuranceMoney()).c_str());
    txt(40, y + 116, SW - 80, 50, b, ALIGN_LEFT | VALIGN_MIDDLE, fSmall, C_BLACK);
    txt(40, y + 166, SW - 80, 50, game.escapePod ? "Insurance pays for a new ship if your pod saves you." : "You need an escape pod to buy insurance.",
        ALIGN_LEFT | VALIGN_MIDDLE, fTiny, C_GREY);
    y += 275;
    button(ID(K_INSURE, 0), 20, y, SW - 40, 150, game.insurance ? "Cancel insurance" : "Buy insurance", game.insurance ? C_BAD : C_GOOD,
           game.insurance || game.escapePod, fMain);
    y += 160;
    drawToast(y);
    backButton();
}

// ---- star chart
static const int CH_X = 32, CH_Y = 150, CH_S = 8;
static int chartX(int i) { return CH_X + game.sys[i].x * CH_S; }
static int chartY(int i) { return CH_Y + game.sys[i].y * CH_S; }

static void drawChart() {
    drawHeader();
    const int cur = game.merc[0].curSystem;
    FillArea(CH_X - 8, CH_Y - 8, GALAXYWIDTH * CH_S + 16, GALAXYHEIGHT * CH_S + 16, C_SPACE);
    // fuel range
    const int R = game.fuel() * CH_S;
    for (int dy = -R; dy <= R; dy++) {
        const int half = (int)std::sqrt((double)(R * R - dy * dy));
        const int yy = chartY(cur) + dy;
        if (yy < CH_Y - 8 || yy > CH_Y + GALAXYHEIGHT * CH_S + 8) continue;
        int x0 = std::max(chartX(cur) - half, CH_X - 8), x1 = std::min(chartX(cur) + half, CH_X + GALAXYWIDTH * CH_S + 8);
        if (x1 > x0) FillArea(x0, yy, x1 - x0, 1, 0x00182E54);
    }
    // wormholes
    for (int i = 0; i < MAXSYSTEMS; i++) {
        bool wh = false;
        for (int k = 0; k < MAXWORMHOLE; k++) if (game.wormhole[k] == i) wh = true;
        const int x = chartX(i), y = chartY(i);
        const bool reach = i != cur && game.inRange(i);
        int col = reach ? C_WHITE : 0x00707890;
        if (game.sys[i].visited) col = reach ? C_GOLD : 0x00A0A8C0;
        fillCircle(x, y, reach ? 7 : 5, col);
        if (wh) FillArea(x - 11, y - 11, 22, 4, 0x00C060E0), FillArea(x - 11, y + 7, 22, 4, 0x00C060E0);
    }
    // labels: systems in range and the selection, or all of them when the toggle is on
    for (int i = 0; i < MAXSYSTEMS; i++) {
        if (i == cur || (!showNames && !game.inRange(i) && i != selSys)) continue;
        txt(chartX(i) - 70, chartY(i) + 8, 140, 30, SolarSystemName[game.sys[i].nameIndex], ALIGN_CENTER | VALIGN_MIDDLE, fTiny,
            i == selSys ? C_GOLD : game.inRange(i) ? 0x00C8D8F0 : 0x009098B0);
    }
    fillCircle(chartX(cur), chartY(cur), 12, C_RED);
    fillCircle(chartX(cur), chartY(cur), 7, C_WHITE);
    if (selSys >= 0) {
        const int x = chartX(selSys), y = chartY(selSys);
        FillArea(x - 18, y - 18, 36, 3, C_GOLD);
        FillArea(x - 18, y + 15, 36, 3, C_GOLD);
        FillArea(x - 18, y - 18, 3, 36, C_GOLD);
        FillArea(x + 15, y - 18, 3, 36, C_GOLD);
    }
    Btn cb = {CH_X, CH_Y, GALAXYWIDTH * CH_S, GALAXYHEIGHT * CH_S, ID(K_CHART, 0)};
    btns.push_back(cb);

    int y = CH_Y + GALAXYHEIGHT * CH_S + 20;
    char b[200];
    if (selSys >= 0) {
        const System &s = game.sys[selSys];
        std::snprintf(b, sizeof b, "%s   %ld parsecs", SolarSystemName[s.nameIndex], game.realDistance(cur, selSys));
        txt(24, y, SW - 48, 50, b, ALIGN_LEFT | VALIGN_MIDDLE, fMain, C_NAVY);
        std::snprintf(b, sizeof b, "%s, %s, %s, %s", TechLevelName[s.tech], Politics[s.politics].name, SystemSizeName[s.size],
                      s.visited ? statusText(s).c_str() : "unvisited");
        y = para(24, y + 50, SW - 48, b, 36, fTiny, C_BLACK);
        const long cost = selSys == cur ? 0 : game.warpCosts(selSys);
        std::string wh;
        for (int j = 0; j < MAXSYSTEMS; j++)
            if (j != selSys && game.wormholeExists(selSys, j)) wh = std::string("   Wormhole to ") + SolarSystemName[game.sys[j].nameIndex];
        std::snprintf(b, sizeof b, "Trip costs %s%s%s", cr(cost).c_str(), game.inRange(selSys) ? "" : "   (out of range)", wh.c_str());
        txt(24, y, SW - 48, 36, b, ALIGN_LEFT | VALIGN_MIDDLE, fTiny, game.inRange(selSys) ? C_GREY : C_RED);
        y += 40;
        const Seen &sn = game.seen[selSys];
        if (selSys == cur) {
            txt(24, y, SW - 48, 36, "You are here. See Buy / sell for current prices.", ALIGN_LEFT | VALIGN_MIDDLE, fTiny, C_GREY);
        } else if (sn.day < 0) {
            txt(24, y, SW - 48, 36, "Market not seen yet.", ALIGN_LEFT | VALIGN_MIDDLE, fTiny, C_GREY);
        } else {
            const int ago = game.days - sn.day;
            std::snprintf(b, sizeof b, "Last visited %d day%s ago. Buy / sell when you left. Green = sells there above your buy price here.", ago, ago == 1 ? "" : "s");
            txt(24, y, SW - 48, 36, b, ALIGN_LEFT | VALIGN_MIDDLE, fTiny, C_NAVY);
            y += 38;
            for (int i = 0; i < MAXTRADEITEM; i++) {
                const int cx = (i < 5) ? 24 : SW / 2 + 12, cy = y + (i % 5) * 34;
                const int cw = SW / 2 - 36;
                txt(cx, cy, cw / 2, 34, Tradeitem[i].name, ALIGN_LEFT | VALIGN_MIDDLE, fTiny, C_BLACK);
                std::string bs = sn.buy[i] > 0 ? commas(sn.buy[i]) : "-", ss = sn.sell[i] > 0 ? commas(sn.sell[i]) : "-";
                // compare what it sells for there with what it costs to buy here today
                int col = C_BLACK;
                std::string delta;
                const System &here = game.sys[cur];
                if (sn.sell[i] > 0 && game.buyPrice[i] > 0 && here.qty[i] > 0) {
                    const long diff = sn.sell[i] - game.buyPrice[i];
                    col = diff > 0 ? C_GREEN : diff < 0 ? C_RED : C_BLACK;
                    delta = std::string("  (") + (diff > 0 ? "+" : diff < 0 ? "-" : "") + commas(diff < 0 ? -diff : diff) + ")";
                }
                txt(cx + cw / 2 - 60, cy, cw / 2 + 60, 34, bs + " / " + ss + delta, ALIGN_RIGHT | VALIGN_MIDDLE, fTiny, col);
            }
        }
    } else {
        txt(24, y, SW - 48, 52, "Tap a system. Lit area is your fuel range.", ALIGN_LEFT | VALIGN_MIDDLE, fSmall, C_GREY);
    }
    {   // legend
        const int ly = SH - 196;
        int lx = 24;
        auto item = [&](const char *label, int w) {
            txt(lx + 34, ly, w, 34, label, ALIGN_LEFT | VALIGN_MIDDLE, fTiny, C_GREY);
            lx += 34 + w + 10;
        };
        fillCircle(lx + 12, ly + 17, 9, C_RED);
        fillCircle(lx + 12, ly + 17, 5, C_WHITE);
        item("You", 60);
        fillCircle(lx + 12, ly + 17, 8, C_GOLD);
        item("In range, visited", 210);
        fillCircle(lx + 12, ly + 17, 8, C_BLACK);
        fillCircle(lx + 12, ly + 17, 6, C_WHITE);
        item("In range", 110);
        fillCircle(lx + 12, ly + 17, 5, 0x00707890);
        item("Out of range", 150);
        FillArea(lx + 1, ly + 4, 22, 4, 0x00C060E0);
        FillArea(lx + 1, ly + 26, 22, 4, 0x00C060E0);
        fillCircle(lx + 12, ly + 17, 5, 0x00707890);
        item("Wormhole end", 190);
    }
    drawToast(SH - 235);
    const int by = SH - 150, bh = 130;
    const bool canGo = selSys >= 0 && selSys != cur && game.inRange(selSys);
    const int n = game.canSuperWarp ? 4 : 3;
    const int bw = (SW - 20 - 20 * n) / n;
    int bx = 20;
    button(ID(K_WARP, 0), bx, by, bw, bh, "Warp", C_GOLD, canGo, fBig);
    bx += bw + 20;
    if (game.canSuperWarp) {
        button(ID(K_SING, 0), bx, by, bw, bh, "Singular-\nity jump", C_GOOD, selSys >= 0 && selSys != cur, fSmall);
        bx += bw + 20;
    }
    button(ID(K_NAMES, 0), bx, by, bw, bh, showNames ? "Names:\nON" : "Names:\noff", showNames ? C_GOOD : C_BTN, true, fMain);
    bx += bw + 20;
    button(ID(K_HOME, 0), bx, by, bw, bh, "Back", C_BTN, true, fBig);
}

static void drawStatusScreen() {
    drawHeader();
    int y = 110;
    char b[200];
    box(20, y, SW - 40, 640, C_PARCH, 4);
    int yy = y + 8;
    std::snprintf(b, sizeof b, "%s - %s", game.commanderName.c_str(), DifficultyLevel[game.difficulty]);
    txt(40, yy, SW - 80, 52, b, ALIGN_LEFT | VALIGN_MIDDLE, fMain, C_NAVY);
    yy += 58;
    const Crew &c = game.merc[0];
    std::snprintf(b, sizeof b, "Pilot %d (%d)   Fighter %d (%d)", c.pilot, game.pilotSkill(game.ship), c.fighter, game.fighterSkill(game.ship));
    txt(40, yy, SW - 80, 46, b, ALIGN_LEFT | VALIGN_MIDDLE, fSmall, C_BLACK);
    yy += 46;
    std::snprintf(b, sizeof b, "Trader %d (%d)   Engineer %d (%d)", c.trader, game.traderSkill(game.ship), c.engineer, game.engineerSkill(game.ship));
    txt(40, yy, SW - 80, 46, b, ALIGN_LEFT | VALIGN_MIDDLE, fSmall, C_BLACK);
    yy += 46;
    txt(40, yy, SW - 80, 30, "(effective skill, including crew, in brackets)", ALIGN_LEFT | VALIGN_MIDDLE, fTiny, C_GREY);
    yy += 40;
    std::snprintf(b, sizeof b, "Police record: %s (%ld)", PoliceRecordName(game.policeRecordScore), game.policeRecordScore);
    txt(40, yy, SW - 80, 46, b, ALIGN_LEFT | VALIGN_MIDDLE, fSmall, C_BLACK);
    yy += 46;
    std::snprintf(b, sizeof b, "Reputation: %s (%ld)", ReputationName(game.reputationScore), game.reputationScore);
    txt(40, yy, SW - 80, 46, b, ALIGN_LEFT | VALIGN_MIDDLE, fSmall, C_BLACK);
    yy += 46;
    std::snprintf(b, sizeof b, "Kills: %ld police, %ld pirates, %ld traders", game.policeKills, game.pirateKills, game.traderKills);
    txt(40, yy, SW - 80, 46, b, ALIGN_LEFT | VALIGN_MIDDLE, fSmall, C_BLACK);
    yy += 46;
    std::snprintf(b, sizeof b, "Days played: %d", game.days);
    txt(40, yy, SW - 80, 46, b, ALIGN_LEFT | VALIGN_MIDDLE, fSmall, C_BLACK);
    yy += 46;
    std::snprintf(b, sizeof b, "Net worth: %s", cr(game.currentWorth()).c_str());
    txt(40, yy, SW - 80, 46, b, ALIGN_LEFT | VALIGN_MIDDLE, fSmall, C_BLACK);
    yy += 46;
    std::snprintf(b, sizeof b, "Cash %s,  Debt %s", cr(game.credits).c_str(), cr(game.debt).c_str());
    txt(40, yy, SW - 80, 46, b, ALIGN_LEFT | VALIGN_MIDDLE, fSmall, C_BLACK);
    y += 660;
    box(20, y, SW - 40, 640, C_PARCH, 4);
    txt(40, y + 6, SW - 80, 52, "Quests", ALIGN_LEFT | VALIGN_MIDDLE, fMain, C_NAVY);
    yy = y + 62;
    std::vector<std::string> q = game.questLines();
    for (size_t i = 0; i < q.size() && yy < y + 600; i++) yy = para(40, yy, SW - 80, "- " + q[i], 40, fSmall, C_BLACK);
    backButton();
}

static void drawNews() {
    drawHeader();
    std::vector<std::string> n = game.newspaper();
    box(20, 120, SW - 40, 1100, C_PARCH, 6);
    txt(40, 130, SW - 80, 90, n.empty() ? "" : n[0], ALIGN_CENTER | VALIGN_MIDDLE, fBig, C_NAVY);
    FillArea(60, 225, SW - 120, 4, C_NAVY);
    int y = 245;
    for (size_t i = 1; i < n.size(); i++) {
        y = para(50, y, SW - 100, n[i], 46, fSmall, C_BLACK);
        y += 22;
    }
    backButton();
}

static void drawSpecial() {
    drawHeader();
    const System &c = game.sys[game.merc[0].curSystem];
    if (c.special < 0) {
        scr = SC_HOME;
        return;
    }
    const int sp = c.special;
    box(20, 130, SW - 40, 900, C_PARCH, 6);
    para(40, 140, SW - 80, SpecialEvent[sp].title, 80, fBig, C_NAVY, ALIGN_CENTER);
    FillArea(60, 240, SW - 120, 4, C_NAVY);
    int y = para(50, 260, SW - 100, specialText(sp), 50, fSmall, C_BLACK);
    if (SpecialEvent[sp].price != 0) {
        y += 20;
        txt(50, y, SW - 100, 60, (SpecialEvent[sp].price > 0 ? "Cost: " : "Reward: ") + cr(std::labs(SpecialEvent[sp].price)), ALIGN_LEFT | VALIGN_MIDDLE, fMain, C_NAVY);
    }
    drawToast(1040);
    const char *yes = specialYesLabel(sp);
    const bool msgOnly = SpecialEvent[sp].justAMessage;
    const int bw = (SW - 60) / 2;
    button(ID(K_SPECYES, 0), 20, SH - 450, SW - 40, 170, (yes && *yes) ? yes : "OK", C_GOOD, true, fBig);
    (void)bw;
    (void)msgOnly;
    backButton("Not now");
}

static void drawMsg() {
    drawHeader();
    box(20, 130, SW - 40, 1200, C_PARCH, 6);
    int y = 150;
    for (size_t i = 0; i < popup.size() && y < 1280; i++) {
        y = para(50, y, SW - 100, popup[i], 46, fSmall, C_BLACK);
        y += 12;
    }
    button(ID(K_CONT, 0), 20, SH - 230, SW - 40, 170, "Continue", C_BTN, true, fBig);
}

static void bar(int x, int y, int w, int pct, int color) {
    box(x, y, w, 36, C_WHITE, 4);
    if (pct > 0) FillArea(x + 4, y + 4, (w - 8) * pct / 100, 28, color);
}

static void drawEnc() {
    drawHeader();
    FillArea(0, 100, SW, 380, C_SPACE);
    unsigned s = 777;
    for (int i = 0; i < 50; i++) {
        s = s * 1103515245u + 12345u;
        const int x = (int)((s >> 8) % (unsigned)SW);
        s = s * 1103515245u + 12345u;
        const int y = 105 + (int)((s >> 8) % 370u);
        FillArea(x, y, 3, 3, C_WHITE);
    }
    {   // journey tracker: origin ... ship ... destination
        const int tx0 = 110, tx1 = SW - 110, ty = 140;
        const int from = game.merc[0].curSystem, to = game.warpSystem;
        FillArea(tx0, ty - 2, tx1 - tx0, 4, 0x00607090);
        for (int x = tx0; x < tx1; x += 40) FillArea(x, ty - 3, 4, 6, C_WHITE);
        fillCircle(tx0, ty, 22, 0x006090D0);
        fillCircle(tx1, ty, 22, 0x00606060);
        txt(tx0 - 100, ty + 26, 200, 30, SolarSystemName[game.sys[from].nameIndex], ALIGN_CENTER | VALIGN_MIDDLE, fTiny, C_WHITE);
        txt(tx1 - 100, ty + 26, 200, 30, SolarSystemName[game.sys[to].nameIndex], ALIGN_CENTER | VALIGN_MIDDLE, fTiny, C_WHITE);
        int done = 21 - game.clicks;
        if (done < 0) done = 0;
        if (done > 21) done = 21;
        const int sx = tx0 + (tx1 - tx0) * done / 21;
        FillArea(sx - 34, ty - 20, 68, 40, C_SPACE);
        drawShip(sx, ty, 60, 0, 1, game.ship.type);
        char cb[48];
        std::snprintf(cb, sizeof cb, "%d clicks to go", game.clicks);
        txt(SW / 2 - 150, ty + 26, 300, 30, cb, ALIGN_CENTER | VALIGN_MIDDLE, fTiny, 0x00C8D8F0);
    }
    drawShip(330, 330, 300, 0, 1, game.ship.type);
    const int et = game.encounterType;
    const bool hideOpp = (et == BOTTLEOLDENCOUNTER || et == BOTTLEGOODENCOUNTER);
    if (hideOpp)
        drawShip(930, 350, 0, 0, -1, 14);
    else
        drawShip(930, 330, 230 + (game.opponent.type > 9 ? 80 : game.opponent.type * 8), oppColor(), -1, game.opponent.type);
    txt(40, 215, 560, 40, Shiptype[game.ship.type].name, ALIGN_LEFT | VALIGN_MIDDLE, fSmall, C_WHITE);
    txt(660, 215, 580, 40, hideOpp ? "Bottle" : Shiptype[game.opponent.type].name, ALIGN_RIGHT | VALIGN_MIDDLE, fSmall, C_WHITE);
    // status bars
    bar(40, 430, 520, hullPct(game.ship, true), C_GREEN);
    txt(40, 394, 300, 34, "Your hull", ALIGN_LEFT | VALIGN_MIDDLE, fTiny, C_WHITE);
    const int sp = shieldPct(game.ship);
    if (sp >= 0) {
        bar(40, 392 + 0, 0, 0, C_WHITE);
        txt(360, 394, 200, 34, "shields " + std::to_string(sp) + "%", ALIGN_RIGHT | VALIGN_MIDDLE, fTiny, 0x0090D0FF);
    }
    if (!hideOpp && et != MARIECELESTEENCOUNTER) {
        bar(700, 430, 520, hullPct(game.opponent, false), C_RED);
        txt(700, 394, 300, 34, "Enemy hull", ALIGN_LEFT | VALIGN_MIDDLE, fTiny, C_WHITE);
        const int op = shieldPct(game.opponent);
        if (op >= 0) txt(1000, 394, 220, 34, "shields " + std::to_string(op) + "%", ALIGN_RIGHT | VALIGN_MIDDLE, fTiny, 0x0090D0FF);
    }
    // situation box (what is happening now) and a running log (newest at the bottom)
    box(20, 500, SW - 40, 250, C_GOLD, 4);
    para(40, 508, SW - 80, game.encounterText(), 44, fSmall, C_BLACK);
    box(20, 764, SW - 40, 560, C_PARCH, 4);
    std::vector<std::pair<std::string, int>> lines;
    for (size_t i = 0; i < encHist.size(); i++) {
        const std::string &e = encHist[i];
        const int col = e.compare(0, 2, "> ") == 0 ? C_NAVY : e.compare(0, 2, "==") == 0 ? C_RED : C_BLACK;
        std::vector<std::string> w = wrap(e, SW - 100, fTiny);
        for (size_t k = 0; k < w.size(); k++) lines.push_back(std::make_pair(k ? "   " + w[k] : w[k], col));
    }
    const size_t cap = 14;
    const size_t from = lines.size() > cap ? lines.size() - cap : 0;
    int ly = 774;
    for (size_t i = from; i < lines.size(); i++, ly += 38) txt(40, ly, SW - 80, 38, lines[i].first, ALIGN_LEFT | VALIGN_MIDDLE, fTiny, lines[i].second);
    int y = SH - 350;
    std::vector<int> acts = game.encounterActions();
    const int bh = 150;
    for (size_t i = 0; i < acts.size(); i++) {
        const int col = (int)(i % 2), row = (int)(i / 2);
        const int bw = (SW - 60) / 2;
        const int act = acts[i];
        const int fill = act == ACT_ATTACK ? C_BAD : act == ACT_FLEE ? C_GOLD : act == ACT_IGNORE ? C_BTN : C_GOOD;
        const bool last = (i + 1 == acts.size()) && acts.size() % 2 == 1;
        button(ID(K_ACT, act), last ? 20 : 20 + col * (bw + 20), y + row * (bh + 14), last ? SW - 40 : bw, bh, game.actionLabel(act), fill, true, fBig);
    }
}

static void drawPlunder() {
    drawHeader();
    int y = drawStatus();
    char b[96];
    std::snprintf(b, sizeof b, "Free bays: %d", game.totalCargoBays() - game.filledCargoBays());
    txt(24, y, SW - 48, 56, "Take what you can carry.   " + std::string(b), ALIGN_LEFT | VALIGN_MIDDLE, fSmall, C_NAVY);
    y += 64;
    int shown = 0;
    for (int i = 0; i < MAXTRADEITEM; i++) {
        if (game.opponent.cargo[i] <= 0) continue;
        const int ry = y + shown * 130;
        FillArea(16, ry, SW - 32, 120, (shown % 2) ? 0x00F4F4F8 : C_PARCH);
        txt(30, ry, 420, 120, Tradeitem[i].name, ALIGN_LEFT | VALIGN_MIDDLE, fMain, C_BLACK);
        txt(430, ry, 200, 120, commas(game.opponent.cargo[i]), ALIGN_RIGHT | VALIGN_MIDDLE, fMain, C_BLACK);
        button(ID(K_PLUNDER, i), 680, ry + 10, 560, 100, "Take as many as fit", C_GOOD, game.totalCargoBays() > game.filledCargoBays(), fSmall);
        shown++;
    }
    if (!shown) txt(24, y, SW - 48, 100, "Nothing worth taking.", ALIGN_CENTER | VALIGN_MIDDLE, fMain, C_GREY);
    drawToast(y + shown * 130 + 10);
    button(ID(K_PLUNDERDONE, 0), 20, SH - 230, SW - 40, 170, "Done", C_BTN, true, fBig);
}

static void drawConfirm() {
    drawHeader();
    box(20, 200, SW - 40, 700, C_PARCH, 6);
    para(50, 230, SW - 100, game.confirmText, 54, fMain, C_BLACK, ALIGN_CENTER);
    const int bw = (SW - 60) / 2;
    button(ID(K_YES, 0), 20, 960, bw, 220, "Yes", C_GOOD, true, fBig);
    button(ID(K_NO, 0), 40 + bw, 960, bw, 220, "No", C_BAD, true, fBig);
}

static void drawOver() {
    int y = 80;
    const char *head = game.endStatus == KILLED ? "You have been killed" : game.endStatus == RETIRED ? "You retire" : "You move to your moon";
    txt(0, y, SW, 100, head, ALIGN_CENTER | VALIGN_MIDDLE, fBig, C_NAVY);
    y += 130;
    FillArea(20, y, SW - 40, 4, C_BLACK);
    y += 30;
    const char *line = game.endStatus == KILLED ? "Your ship is lost, Commander." :
                       game.endStatus == RETIRED ? "You hang up your flight gloves and live off your savings." :
                                                   "You buy a moon in Utopia and settle down in luxury.";
    y = para(40, y, SW - 80, line, 56, fMain, C_BLACK);
    y += 20;
    char b[160];
    std::snprintf(b, sizeof b, "Net worth: %s", cr(game.currentWorth()).c_str());
    txt(40, y, SW - 80, 66, b, ALIGN_LEFT | VALIGN_MIDDLE, fMain, C_BLACK);
    y += 70;
    std::snprintf(b, sizeof b, "Days played: %d    Difficulty: %s", game.days, DifficultyLevel[game.difficulty]);
    txt(40, y, SW - 80, 66, b, ALIGN_LEFT | VALIGN_MIDDLE, fMain, C_BLACK);
    y += 100;
    box(40, y, SW - 80, 120, C_GOLD, 4);
    txt(40, y, SW - 80, 120, game.finalScoreText(), ALIGN_CENTER | VALIGN_MIDDLE, fMain, C_BLACK);
    y += 160;
    navButton(SC_SCORES, 20, y, SW - 40, 150, "High scores", C_BTN);
    navButton(SC_TITLE, 20, SH - 230, SW - 40, 170, "Play again", C_GOOD, true, fBig);
}

static void drawScores() {
    txt(0, 60, SW, 100, "High scores", ALIGN_CENTER | VALIGN_MIDDLE, fBig, C_NAVY);
    std::vector<Score> v = loadScores();
    int y = 200;
    if (v.empty()) txt(0, y, SW, 80, "No games finished yet.", ALIGN_CENTER | VALIGN_MIDDLE, fMain, C_GREY);
    for (size_t i = 0; i < v.size(); i++) {
        box(20, y, SW - 40, 170, i == 0 ? C_GOLD : C_PARCH, 4);
        char b[200];
        std::snprintf(b, sizeof b, "%d. %s", (int)i + 1, v[i].name.c_str());
        txt(40, y + 6, 760, 60, b, ALIGN_LEFT | VALIGN_MIDDLE, fMain, C_BLACK);
        std::snprintf(b, sizeof b, "%ld.%ld%%", v[i].score / 50, (v[i].score % 50) / 5);
        txt(800, y + 6, SW - 840, 60, b, ALIGN_RIGHT | VALIGN_MIDDLE, fMain, C_BLACK);
        const char *how = v[i].status == KILLED ? "killed" : v[i].status == RETIRED ? "retired" : "moon";
        std::snprintf(b, sizeof b, "%s, %d days, %s, worth %s", how, v[i].days, DifficultyLevel[v[i].diff], cr(v[i].worth).c_str());
        txt(40, y + 76, SW - 80, 80, b, ALIGN_LEFT | VALIGN_MIDDLE, fSmall, C_BLACK);
        y += 186;
    }
    navButton(SC_TITLE, 20, SH - 230, SW - 40, 170, "Back", C_BTN, true, fBig);
}

static void render() {
    btns.clear();
    computeScale();
    openFonts();
    ClearScreen();
    switch (scr) {
    case SC_TITLE: drawTitle(); break;
    case SC_NAME: drawName(); break;
    case SC_SKILLS: drawSkills(); break;
    case SC_HOME: drawHome(); break;
    case SC_MARKET: drawMarket(); break;
    case SC_PAD: drawPad(); break;
    case SC_YARD: drawYard(); break;
    case SC_EQUIP: drawEquip(); break;
    case SC_SHIPS: drawShips(); break;
    case SC_CREW: drawCrew(); break;
    case SC_BANK: drawBank(); break;
    case SC_CHART: drawChart(); break;
    case SC_STATUS: drawStatusScreen(); break;
    case SC_NEWS: drawNews(); break;
    case SC_SPECIAL: drawSpecial(); break;
    case SC_MSG: drawMsg(); break;
    case SC_ENC: drawEnc(); break;
    case SC_PLUNDER: drawPlunder(); break;
    case SC_CONFIRM: drawConfirm(); break;
    case SC_OVER: drawOver(); break;
    case SC_SCORES: drawScores(); break;
    }
    const bool chartRefresh = (scr == SC_CHART);  // chart redraws often; keep it clean
    if (scr != lastScr || ++partials >= 10 || chartRefresh) {
        FullUpdate();
        partials = 0;
    } else {
        PartialUpdate(0, 0, gRW, gRH);
    }
    lastScr = scr;
}

// ------------------------------------------------------------------ actions
static void typeChar(char ch) {
    if (nameText.size() >= kMaxName) return;
    if (ch == ' ' && (nameText.empty() || nameText[nameText.size() - 1] == ' ')) return;
    const bool word = nameText.empty() || nameText[nameText.size() - 1] == ' ';
    if (ch >= 'A' && ch <= 'Z' && !word) ch = (char)(ch - 'A' + 'a');
    nameText += ch;
}

static void padOk() {
    if (padValue > padMax) {
        toast = "Too many! The most you can do is " + commas(padMax) + ".";
        return;
    }
    if (padKind == PK_ORBIT) {
        game.orbitFinish((int)padValue);
        afterTravel();
        return;
    }
    if (padValue <= 0) {
        scr = padReturn;
        return;
    }
    Result r = RS_FAIL;
    switch (padKind) {
    case PK_BUY: r = game.buyCargo(padItem, (int)padValue); break;
    case PK_SELL: r = game.sellCargo(padItem, (int)padValue, OP_SELL); break;
    case PK_DUMP: r = game.sellCargo(padItem, (int)padValue, OP_DUMP); break;
    case PK_LOAN: r = game.getLoan(padValue); break;
    case PK_PAYBACK: r = game.payBack(padValue); break;
    case PK_ORBIT: break;
    }
    (void)r;
    scr = padReturn;
    afterDocked();
}

static void tapChart() {
    const int cur = game.merc[0].curSystem;
    int best = -1;
    long bd = 40L * 40L;
    for (int i = 0; i < MAXSYSTEMS; i++) {
        const long dx = chartX(i) - tapX, dy = chartY(i) - tapY;
        const long d = dx * dx + dy * dy;
        if (d < bd) {
            bd = d;
            best = i;
        }
    }
    (void)cur;
    selSys = best;
}

static void doConfirmed() {
    const Pend p = pend;
    pend = PD_NONE;
    switch (p) {
    case PD_ENC:
        encHead = game.actionLabel(pendA);
        encSeq0 = game.travelSeq;
        game.encounterAction(pendA, true);
        afterTravel();
        break;
    case PD_WARP:
        game.warp(pendA, pendB != 0, true);
        afterTravel();
        break;
    case PD_SPECIAL:
        game.acceptSpecial(true);
        afterDocked();
        scr = (game.phase == PH_OVER) ? SC_OVER : SC_HOME;
        break;
    case PD_SHIP:
        game.buyShip(pendA, true, true, true);
        scr = SC_SHIPS;
        afterDocked();
        break;
    case PD_RETIRE:
        game.retire();
        afterDocked();
        break;
    case PD_NONE: break;
    }
}

static void onButton(int id) {
    toast.clear();
    const int k = id >> 8, a = id & 255;
    switch (k) {
    case K_NAV:
        scr = (Screen)a;
        if (scr == SC_NAME) nameText.clear();
        if (scr == SC_CHART) selSys = -1;
        if (scr == SC_TITLE) break;
        break;
    case K_HOME: scr = SC_HOME; break;
    case K_KEY:
        padValue = padValue * 10 + a;
        if (padValue > 999999999L) padValue = 999999999L;
        break;
    case K_CLR: padValue = 0; break;
    case K_DEL: padValue /= 10; break;
    case K_MAX: padValue = padMax; break;
    case K_OK: padOk(); break;
    case K_PADCANCEL: scr = (padKind == PK_ORBIT) ? SC_ENC : padReturn; break;
    case K_CH: typeChar((char)a); break;
    case K_NAMEDEL:
        if (!nameText.empty()) nameText.erase(nameText.size() - 1);
        break;
    case K_NAMECLR: nameText.clear(); break;
    case K_NAMEDONE:
        while (!nameText.empty() && nameText[nameText.size() - 1] == ' ') nameText.erase(nameText.size() - 1);
        for (int i = 0; i < 4; i++) sk[i] = 1;
        skPool = 12;
        scr = SC_SKILLS;
        break;
    case K_DIFF: diffSel = a; break;
    case K_SKPLUS:
        if (sk[a] < MAXSKILL && skPool > 0) { sk[a]++; skPool--; }
        break;
    case K_SKMINUS:
        if (sk[a] > 1) { sk[a]--; skPool++; }
        break;
    case K_START:
        if (skPool == 0) startNew();
        break;
    case K_CONTINUE:
        if (loadInto(game)) {
            scoreSaved = false;
            encLog.clear();
            toast = "Game resumed.";
            scr = SC_HOME;
        }
        break;
    case K_BUY: {
        const System &c = game.sys[game.merc[0].curSystem];
        long m = std::min<long>(c.qty[a], game.totalCargoBays() - game.filledCargoBays() - game.leaveEmpty);
        if (game.buyPrice[a] > 0) m = std::min<long>(m, game.toSpend() / game.buyPrice[a]);
        if (m <= 0) {
            toast = "You can't buy any " + std::string(Tradeitem[a].name) + " (money, space or stock).";
            break;
        }
        openPad(PK_BUY, a, m, std::string("Buy ") + Tradeitem[a].name,
                "Price " + cr(game.buyPrice[a]) + " each. You can buy up to " + commas(m) + ".", SC_MARKET);
        break;
    }
    case K_SELL:
        if (game.sellPrice[a] > 0)
            openPad(PK_SELL, a, game.ship.cargo[a], std::string("Sell ") + Tradeitem[a].name,
                    "Price " + cr(game.sellPrice[a]) + " each. You have " + commas(game.ship.cargo[a]) + ".", SC_MARKET);
        else
            openPad(PK_DUMP, a, game.ship.cargo[a], std::string("Dump ") + Tradeitem[a].name,
                    "Nobody buys this here. Dumping costs " + cr(5 * (game.difficulty + 1)) + " each.", SC_MARKET);
        break;
    case K_FUEL: game.buyFuel(99999999L); afterDocked(); break;
    case K_REPAIR: game.buyRepairs(99999999L); afterDocked(); break;
    case K_POD: game.buyEscapePod(); afterDocked(); break;
    case K_EQTAB: eqTab = a; break;
    case K_EQBUY: game.buyEquipment(a / 8, a % 8); afterDocked(); break;
    case K_EQSELL: game.sellEquipment(a / 4, a % 4); afterDocked(); break;
    case K_SHIP:
        game.determineShipPrices();
        askConfirm(PD_SHIP, a, 0,
                   std::string("Buy a ") + Shiptype[a].name + " for " + cr(game.shipPrice[a]) +
                       "? Your cargo is lost. Special equipment (lightning shield, fuel compactor, Morgan's laser) can be moved for an extra fee if you can afford it.",
                   SC_SHIPS);
        break;
    case K_HIRE: game.hireMerc(); afterDocked(); break;
    case K_FIRE: game.fireMerc(a); afterDocked(); break;
    case K_LOAN:
        openPad(PK_LOAN, 0, game.maxLoan() - game.debt, "Borrow credits", "You can borrow up to " + cr(game.maxLoan() - game.debt) + ".", SC_BANK);
        break;
    case K_PAYBACK: {
        const long m = std::min(game.debt, game.credits);
        openPad(PK_PAYBACK, 0, m, "Pay back", "You owe " + cr(game.debt) + " and have " + cr(game.credits) + ".", SC_BANK);
        break;
    }
    case K_INSURE: game.setInsurance(!game.insurance); afterDocked(); break;
    case K_NEWSPAPER:
        if (game.buyNewspaper() == RS_OK) {
            game.msgs.clear();
            scr = SC_NEWS;
        } else {
            afterDocked();
        }
        break;
    case K_SPECIAL:
        if (game.specialAvailable()) scr = SC_SPECIAL;
        break;
    case K_SPECYES: {
        Result r = game.acceptSpecial(false);
        if (r == RS_NEEDCONFIRM)
            askConfirm(PD_SPECIAL, 0, 0, game.confirmText, SC_SPECIAL);
        else {
            if (!game.msgs.empty()) {
                popup = game.msgs;
                game.msgs.clear();
                scr = SC_MSG;
            } else {
                scr = SC_HOME;
            }
            if (game.phase == PH_OVER) gotoPhase();
            else saveGame();
        }
        break;
    }
    case K_RETIRE:
        askConfirm(PD_RETIRE, 0, 0, "Retire now? Your final score is based on your net worth of " + cr(game.currentWorth()) + ".", SC_HOME);
        break;
    case K_CHART: tapChart(); break;
    case K_NAMES: showNames = !showNames; break;
    case K_AUTOFUEL: game.autoFuel = !game.autoFuel; saveGame(); break;
    case K_AUTOREPAIR: game.autoRepair = !game.autoRepair; saveGame(); break;
    case K_WARP:
    case K_SING:
        if (selSys >= 0) {
            const bool sing = (k == K_SING);
            encHist.clear();
            encSeq0 = game.travelSeq;
            encHead.clear();
            Result r = game.warp(selSys, sing, false);
            if (r == RS_NEEDCONFIRM)
                askConfirm(PD_WARP, selSys, sing ? 1 : 0, game.confirmText, SC_CHART);
            else if (r == RS_OK)
                afterTravel();
            else
                afterDocked();
        }
        break;
    case K_ACT: {
        encHead = game.actionLabel(a);
        encSeq0 = game.travelSeq;
        Result r = game.encounterAction(a, false);
        if (r == RS_NEEDCONFIRM) {
            askConfirm(PD_ENC, a, 0, game.confirmText, SC_ENC);
        } else if (r == RS_OK && a == ACT_TRADE && game.phase == PH_ENCOUNTER && game.orbitItem >= 0) {
            const bool buying = game.encounterType == TRADERBUY;
            openPad(PK_ORBIT, game.orbitItem, game.orbitMax,
                    std::string(buying ? "Sell " : "Buy ") + Tradeitem[game.orbitItem].name,
                    "Offer: " + cr(game.orbitPrice) + " each. You can trade up to " + commas(game.orbitMax) + ".", SC_ENC);
        } else if (r == RS_OK) {
            afterTravel();
        } else {
            encHist.push_back("> " + encHead);
            for (size_t i = 0; i < game.msgs.size(); i++) encHist.push_back(game.msgs[i]);
            game.msgs.clear();
            encHead.clear();
        }
        break;
    }
    case K_PLUNDER:
        game.plunder(a, 99999);
        afterDocked();
        break;
    case K_PLUNDERDONE:
        game.plunderDone();
        afterTravel();
        break;
    case K_YES: doConfirmed(); break;
    case K_NO:
        pend = PD_NONE;
        scr = confirmBack;
        break;
    case K_CONT: gotoPhase(); break;
    }
}

static int handler(int type, int par1, int par2) {
    switch (type) {
    case EVT_INIT:
        SetOrientation(0);
        SetPanelType(PANEL_DISABLED);
        computeScale();
        openFonts();
        scr = SC_TITLE;
        break;
    case EVT_ORIENTATION:
    case EVT_SHOW:
        lastScr = (Screen)-1;
        render();
        break;
    case EVT_POINTERUP:
        tapX = (int)(par1 / gScale);  // back to base units
        tapY = (int)(par2 / gScale);
        for (size_t i = btns.size(); i-- > 0;) {
            const Btn &b = btns[i];
            if (tapX >= b.x && tapX < b.x + b.w && tapY >= b.y && tapY < b.y + b.h) {
                onButton(b.id);
                render();
                break;
            }
        }
        break;
    case EVT_KEYPRESS:
        if (par1 == IV_KEY_PREV || par1 == IV_KEY_HOME || par1 == IV_KEY_BACK) CloseApp();
        break;
    case EVT_EXIT:
        saveGame();
        if (fMain) CloseFont(fMain);
        if (fSmall) CloseFont(fSmall);
        if (fBig) CloseFont(fBig);
        if (fTiny) CloseFont(fTiny);
        break;
    }
    return 0;
}

int main(int, char **) {
    InkViewMain(handler);
    return 0;
}
