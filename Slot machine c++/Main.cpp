#include <SDL.h>
#include <SDL_image.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <map>
#include <random>
#include <string>
#include <vector>


// Settings that you could change but you shouldnt probably?
static const int WIN_W = 800;
static const int WIN_H = 900;

static const std::vector<int> BET_LEVELS = { 1, 5, 10, 25, 100, 500, 2500, 10000, 25000, 100000, 500000, 2500000 };
static const long long START_MONEY = 100;

static const int CELL = 170;
static const int REEL_W = 220;
static const int REEL_H = CELL * 3;
static const int REEL_Y = 90;
static const int REEL_GAP = 20;
static const int REEL_X0 = (WIN_W - (3 * REEL_W + 2 * REEL_GAP)) / 2;

static const int BTN_CX = WIN_W / 2, BTN_CY = 705, BTN_R = 58;
static const int BET_Y = 850;
static const int ARROW_L_X = 250, ARROW_R_X = 550;


// Symbols (order position in the 3x4 sheet, left to right, top to bottom)
enum Symbol {
    SYM_777 = 0, SYM_WATERMELON, SYM_BAR,
    SYM_APPLE, SYM_SUITS, SYM_CROWN,
    SYM_BONUS, SYM_CHERRY, SYM_COIN,
    SYM_WILD, SYM_LEMON, SYM_SEVEN,
    SYM_COUNT
};

// Payout multiplier (x bet)
static const int PAYOUT[SYM_COUNT] = {
    /*777*/ 50, /*watermelon*/ 3, /*bar*/ 15,
    /*apple*/ 4, /*suits*/ 6, /*crown*/ 10,
    /*bonus*/ 8, /*cherry*/ 5, /*coin*/ 7,
    /*wild*/ 25, /*lemon*/ 3, /*seven*/ 20
};
static const int TWO_CHERRY_PAYOUT = 2;
static const double NATURAL_WIN_RATE = 0.46;  // how often the reels would naturally line up for a payout
static const double BASE_WIN_RATE = 0.5;     // base is 28% 
static const int PAIR_PAYOUT = 2;

// Shop upgrades
static const int    LUCK_MAX = 30, SPEED_MAX = 35;
static const double LUCK_PER = 1.10, SPEED_PER = 1.05;
static const double LUCK_BASE_COST = 40, LUCK_GROWTH = 1.6;
static const double SPEED_BASE_COST = 30, SPEED_GROWTH = 1.45;

static const int PANEL_W = 340, PANEL_Y = 85, PANEL_H = 520;
static const int SHOP_BTN_X = 130, SHOP_BTN_Y = 705;
static const int END_BTN_X = 670, END_BTN_Y = 705;

// Payout multiplier
static int calcMult(const int s[3]) {
    int base = -1;
    for (int i = 0; i < 3; ++i) if (s[i] != SYM_WILD) { base = s[i]; break; }

    int mult = 0;
    if (base == -1) {
        mult = PAYOUT[SYM_WILD];
    }
    else {
        bool all = true;
        for (int i = 0; i < 3; ++i) if (s[i] != base && s[i] != SYM_WILD) all = false;
        if (all) mult = PAYOUT[base];
    }
    if (mult == 0) {
        int cherries = 0, cherryOnly = 0;
        for (int i = 0; i < 3; ++i) {
            if (s[i] == SYM_CHERRY) { ++cherries; ++cherryOnly; }
            else if (s[i] == SYM_WILD) ++cherries;
        }
        if (cherries >= 2 && cherryOnly >= 1) mult = TWO_CHERRY_PAYOUT;
    }
    if (mult == 0 && (s[0] == s[1] || s[0] == SYM_WILD || s[1] == SYM_WILD))
        mult = PAIR_PAYOUT;
    return mult;
}

static long long upgradeCost(double base, double growth, int level) {
    return (long long)std::llround(base * std::pow(growth, level));
}
// font from internet THANK GOD I DONT HAVE TO MAKE MY OWN FONT
static const std::map<char, std::array<uint8_t, 7>> FONT = {
    {' ', {0,0,0,0,0,0,0}},
    {'0', {0b01110,0b10001,0b10011,0b10101,0b11001,0b10001,0b01110}},
    {'1', {0b00100,0b01100,0b00100,0b00100,0b00100,0b00100,0b01110}},
    {'2', {0b01110,0b10001,0b00001,0b00010,0b00100,0b01000,0b11111}},
    {'3', {0b11110,0b00001,0b00001,0b01110,0b00001,0b00001,0b11110}},
    {'4', {0b00010,0b00110,0b01010,0b10010,0b11111,0b00010,0b00010}},
    {'5', {0b11111,0b10000,0b11110,0b00001,0b00001,0b10001,0b01110}},
    {'6', {0b00110,0b01000,0b10000,0b11110,0b10001,0b10001,0b01110}},
    {'7', {0b11111,0b00001,0b00010,0b00100,0b01000,0b01000,0b01000}},
    {'8', {0b01110,0b10001,0b10001,0b01110,0b10001,0b10001,0b01110}},
    {'9', {0b01110,0b10001,0b10001,0b01111,0b00001,0b00010,0b01100}},
    {'$', {0b00100,0b01111,0b10100,0b01110,0b00101,0b11110,0b00100}},
    {'!', {0b00100,0b00100,0b00100,0b00100,0b00100,0b00000,0b00100}},
    {'?', {0b01110,0b10001,0b00001,0b00010,0b00100,0b00000,0b00100}},
    {'A', {0b01110,0b10001,0b10001,0b11111,0b10001,0b10001,0b10001}},
    {'B', {0b11110,0b10001,0b10001,0b11110,0b10001,0b10001,0b11110}},
    {'C', {0b01110,0b10001,0b10000,0b10000,0b10000,0b10001,0b01110}},
    {'E', {0b11111,0b10000,0b10000,0b11110,0b10000,0b10000,0b11111}},
    {'F', {0b11111,0b10000,0b10000,0b11110,0b10000,0b10000,0b10000}},
    {'G', {0b01110,0b10001,0b10000,0b10111,0b10001,0b10001,0b01111}},
    {'H', {0b10001,0b10001,0b10001,0b11111,0b10001,0b10001,0b10001}},
    {'I', {0b01110,0b00100,0b00100,0b00100,0b00100,0b00100,0b01110}},
    {'L', {0b10000,0b10000,0b10000,0b10000,0b10000,0b10000,0b11111}},
    {'M', {0b10001,0b11011,0b10101,0b10101,0b10001,0b10001,0b10001}},
    {'N', {0b10001,0b11001,0b10101,0b10011,0b10001,0b10001,0b10001}},
    {'O', {0b01110,0b10001,0b10001,0b10001,0b10001,0b10001,0b01110}},
    {'P', {0b11110,0b10001,0b10001,0b11110,0b10000,0b10000,0b10000}},
    {'R', {0b11110,0b10001,0b10001,0b11110,0b10100,0b10010,0b10001}},
    {'S', {0b01111,0b10000,0b10000,0b01110,0b00001,0b00001,0b11110}},
    {'T', {0b11111,0b00100,0b00100,0b00100,0b00100,0b00100,0b00100}},
    {'U', {0b10001,0b10001,0b10001,0b10001,0b10001,0b10001,0b01110}},
    {'W', {0b10001,0b10001,0b10001,0b10101,0b10101,0b11011,0b10001}},
    {'Y', {0b10001,0b10001,0b01010,0b00100,0b00100,0b00100,0b00100}},
    {'X', {0b10001,0b10001,0b01010,0b00100,0b01010,0b10001,0b10001}},
    {'.', {0,0,0,0,0,0b00110,0b00110}},
    {'/', {0b00001,0b00010,0b00010,0b00100,0b01000,0b01000,0b10000}},
    {'D', {0b11110,0b10001,0b10001,0b10001,0b10001,0b10001,0b11110}},
    {'K', {0b10001,0b10010,0b10100,0b11000,0b10100,0b10010,0b10001}},
    {'V', {0b10001,0b10001,0b10001,0b10001,0b10001,0b01010,0b00100}},
};

static int textWidth(const std::string& s, int scale) {
    return s.empty() ? 0 : (int)s.size() * 6 * scale - scale;
}

static void drawText(SDL_Renderer* r, const std::string& s, int x, int y, int scale,
    SDL_Color col, bool centered = false) {
    if (centered) x -= textWidth(s, scale) / 2;
    SDL_SetRenderDrawColor(r, col.r, col.g, col.b, col.a);
    for (char c : s) {
        auto it = FONT.find(c);
        if (it != FONT.end()) {
            for (int row = 0; row < 7; ++row)
                for (int colbit = 0; colbit < 5; ++colbit)
                    if (it->second[row] & (1 << (4 - colbit))) {
                        SDL_Rect px = { x + colbit * scale, y + row * scale, scale, scale };
                        SDL_RenderFillRect(r, &px);
                    }
        }
        x += 6 * scale;
    }
}

// Drawing helpers probably you shouldnt touch this
static void fillCircle(SDL_Renderer* r, int cx, int cy, int radius, SDL_Color c) {
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
    for (int dy = -radius; dy <= radius; ++dy) {
        int dx = (int)std::sqrt((double)(radius * radius - dy * dy));
        SDL_RenderDrawLine(r, cx - dx, cy + dy, cx + dx, cy + dy);
    }
}

static void drawArrow(SDL_Renderer* r, int cx, int cy, int size, int dir, SDL_Color c) {
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
    for (int k = 0; k <= size; ++k) {
        int x = (dir < 0) ? (cx - size / 2 + k) : (cx + size / 2 - k);
        int hh = (int)(k * 0.9);
        SDL_RenderDrawLine(r, x, cy - hh, x, cy + hh);
    }
}

static bool inRect(int x, int y, int cx, int cy, int halfW, int halfH) {
    return x >= cx - halfW && x <= cx + halfW && y >= cy - halfH && y <= cy + halfH;
}


struct Reel {
    enum State { Idle, Spinning, Stopping };

    std::vector<int> strip;
    float pos = 0.0f;
    State state = Idle;
    float stopTimer = 0.0f;
    float startPos = 0.0f, target = 0.0f, t = 0.0f, dur = 0.9f;

    int stopAt = 0;

    int n() const { return (int)strip.size(); }
    int at(int idx) const { int m = n(); return strip[((idx % m) + m) % m]; }
    int centerSymbol() const { return at((int)std::llround(pos)); }
};


// Game initialization and main loop wow such an advance words for me
int main(int, char**) {
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Error", SDL_GetError(), nullptr);
        return 1;
    }
    if (!(IMG_Init(IMG_INIT_PNG) & IMG_INIT_PNG)) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Error", IMG_GetError(), nullptr);
        return 1;
    }

    SDL_Window* window = SDL_CreateWindow("Slot Machine", SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED, WIN_W, WIN_H, SDL_WINDOW_SHOWN | SDL_WINDOW_BORDERLESS);
    SDL_Renderer* renderer = SDL_CreateRenderer(window, -1,
        SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND); // it works okay...

    SDL_Texture* symbols = IMG_LoadTexture(renderer, "assets/symbols.png");
    if (!symbols) {
        std::string msg = std::string("Could not load assets/symbols.png\n") + IMG_GetError() +
            "\n\nBrawo theres no assets folders i think";
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Missing image", msg.c_str(), window);
        return 1;
    }
    SDL_SetTextureScaleMode(symbols, SDL_ScaleModeLinear);

    std::mt19937 rng((unsigned)SDL_GetTicks() ^ std::random_device{}());


    Reel reels[3];
    for (auto& rl : reels) {
        for (int s = 0; s < SYM_COUNT; ++s) { rl.strip.push_back(s); rl.strip.push_back(s); }
        std::shuffle(rl.strip.begin(), rl.strip.end(), rng);
        rl.pos = (float)(rng() % rl.strip.size());
    }

    long long money = START_MONEY;
    int betIndex = 0;
    bool spinning = false;
    long long lastWin = 0;
    Uint32 winTime = 0;
    std::string message = "PUSH TO PLAY";

    // CHEATER
    int runNumber = 1;
    int spins = 0;
    long long biggestWin = 0;
    long long peak = START_MONEY;
    long long bestPeak = START_MONEY;
    bool newRecord = false;
    bool gameOver = false;
    float gameOverTimer = 0.0f;

    // save file: line 1 = best peak, line 2 = how many runs you lost
    int runsPlayed = 0;
    {
        std::ifstream f("best.txt");
        if (f) { f >> bestPeak; f >> runsPlayed; }
    }
    runNumber = runsPlayed + 1;         // keep counting where you left off

    // shop stuff ig
    int luckLevel = 0, speedLevel = 0;
    bool shopOpen = false;
    float shopSlide = 0.0f;             // 0 = hidden, 1 = fully out
    int extraW = 0;                     // wider is not better  
    SDL_Color gold = { 255, 210, 80, 255 };
    SDL_Color white = { 255, 255, 255, 255 };

    float endConfirmTimer = 0.0f;       // > 0 means END RUN was clicked once and waits for the second click

    auto newRun = [&]() {
        money = START_MONEY;
        betIndex = 0;
        spins = 0;
        biggestWin = 0;
        peak = START_MONEY;
        lastWin = 0;
        newRecord = false;
        gameOver = false;
        gameOverTimer = 0.0f;
        luckLevel = 0;
        speedLevel = 0;
        endConfirmTimer = 0.0f;
        ++runNumber;
        message = "NEW RUN PUSH TO PLAY";
        };

    // run is lost: count it, check the record and save everything (used when broke AND by the END RUN button)
    auto endRun = [&]() {
        gameOver = true;
        gameOverTimer = 0.0f;
        endConfirmTimer = 0.0f;
        ++runsPlayed;
        if (peak > bestPeak) {
            bestPeak = peak;
            newRecord = true;
        }
        std::ofstream f("best.txt");
        if (f) f << bestPeak << "\n" << runsPlayed;
        };

    auto startSpin = [&]() {
        if (gameOver) { newRun(); return; }
        if (spinning || gameOverTimer > 0.0f) return;
        long long bet = BET_LEVELS[betIndex];
        if (money < bet) { message = "NOT ENOUGH MONEY"; return; }
        money -= bet;
        ++spins;
        lastWin = 0;
        message = "";
        spinning = true;
        endConfirmTimer = 0.0f;

        // random maths to randomize the reels and make it fair
        auto rollStops = [&](int out[3]) {
            for (int i = 0; i < 3; ++i) out[i] = (int)(rng() % reels[i].strip.size());
            };
        int st[3];
        rollStops(st);
        double luck = std::pow(LUCK_PER, luckLevel);
        double target = std::min(BASE_WIN_RATE * luck, 0.95);   // win chance we want this spin
        if (target > NATURAL_WIN_RATE) {
            double attempts = std::log(1.0 - target) / std::log(1.0 - NATURAL_WIN_RATE);
            double extra = attempts - 1.0;
            int tries = (int)extra;
            if ((rng() % 1000) / 1000.0 < extra - tries) ++tries;
            for (int k = 0; k < tries; ++k) {
                int sym[3] = { reels[0].at(st[0]), reels[1].at(st[1]), reels[2].at(st[2]) };
                if (calcMult(sym) > 0) break;
                rollStops(st);
            }
        }

        float speedMult = (float)std::pow(SPEED_PER, speedLevel);
        for (int i = 0; i < 3; ++i) {
            reels[i].state = Reel::Spinning;
            reels[i].stopAt = st[i];
            reels[i].stopTimer = (1.0f + i * 0.6f) / speedMult;
            reels[i].dur = 0.9f / speedMult;
        }
        };

    auto changeBet = [&](int d) {
        if (spinning || gameOver || gameOverTimer > 0.0f) return;
        betIndex = std::max(0, std::min((int)BET_LEVELS.size() - 1, betIndex + d));
        };

    auto evaluate = [&]() {
        int s[3] = { reels[0].centerSymbol(), reels[1].centerSymbol(), reels[2].centerSymbol() };
        int mult = calcMult(s);

        long long bet = BET_LEVELS[betIndex];
        if (mult > 0) {
            lastWin = mult * bet;
            money += lastWin;
            winTime = SDL_GetTicks();
            message = "YOU WIN $" + std::to_string(lastWin);
        }
        else {
            message = "NO WIN TRY AGAIN";
        }
        if (lastWin > biggestWin) biggestWin = lastWin;
        if (money > peak) peak = money;
        if (money <= 0) {                       // self explanatory
            gameOverTimer = 1.4f;
            message = "BROKE BOY!";
        }
        else {
            while (betIndex > 0 && BET_LEVELS[betIndex] > money) --betIndex;
        }
        };

    // Thank stackoverflow guy lost 2 hours of my life trying to figure out how to make the shop slide in and out
    auto panelX = [&]() { return WIN_W; };
    auto itemTop = [&](int i) { return PANEL_Y + 85 + i * 205; };

    auto buyUpgrade = [&](int i) {
        int& lvl = (i == 0) ? luckLevel : speedLevel;
        int maxLvl = (i == 0) ? LUCK_MAX : SPEED_MAX;
        if (lvl >= maxLvl) return;
        long long cost = (i == 0) ? upgradeCost(LUCK_BASE_COST, LUCK_GROWTH, lvl)
            : upgradeCost(SPEED_BASE_COST, SPEED_GROWTH, lvl);
        if (spinning) { message = "WAIT FOR THE SPIN"; return; }
        if (money < cost + 1) { message = "NOT ENOUGH MONEY"; return; }   // never buy yourself broke
        money -= cost;
        ++lvl;
        message = (i == 0) ? "BOUGHT BETTER LUCK" : "BOUGHT FAST SPINS";
        while (betIndex > 0 && BET_LEVELS[betIndex] > money) --betIndex;
        };

    // self explanatory
    auto shopClick = [&](int mx, int my) {
        int px = panelX();
        if (shopSlide <= 0.05f || mx < px || my < 0 || my > WIN_H) return false;
        for (int i = 0; i < 2; ++i)
            if (inRect(mx, my, px + 20 + 70, itemTop(i) + 124 + 23, 70, 23)) buyUpgrade(i);
        return true;
        };

    // END RUN needs two clicks: first click arms it (3 seconds), second click really ends the run
    auto canEndRun = [&]() { return !spinning && !gameOver && gameOverTimer <= 0.0f; };

    bool running = true;
    Uint64 prev = SDL_GetPerformanceCounter();

    while (running) {
        // input of literally everything
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) running = false;
            else if (e.type == SDL_KEYDOWN && !e.key.repeat) {
                switch (e.key.keysym.sym) {
                case SDLK_ESCAPE: running = false; break;
                case SDLK_SPACE:
                case SDLK_RETURN: startSpin(); break;
                case SDLK_LEFT:   changeBet(-1); break;
                case SDLK_RIGHT:  changeBet(+1); break;
                }
            }
            else if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT) {
                int mx = e.button.x, my = e.button.y;
                int dx = mx - BTN_CX, dy = my - BTN_CY;
                bool onEnd = inRect(mx, my, END_BTN_X, END_BTN_Y, 75, 28);
                if (!onEnd) endConfirmTimer = 0.0f;      // clicking anywhere else cancels the confirm

                if (inRect(mx, my, WIN_W + extraW - 24, 24, 18, 18)) running = false;   // close [X]
                else if (gameOver) { if (inRect(mx, my, WIN_W / 2, 620, 150, 30)) newRun(); }
                else if (inRect(mx, my, SHOP_BTN_X, SHOP_BTN_Y, 75, 28)) shopOpen = !shopOpen;
                else if (onEnd) {
                    if (canEndRun()) {
                        if (endConfirmTimer > 0.0f) endRun();     // second click -> run ends
                        else endConfirmTimer = 3.0f;              // first click -> ask to confirm
                    }
                }
                else if (shopClick(mx, my)) { /* handled by the shop */ }
                else if (dx * dx + dy * dy <= BTN_R * BTN_R) startSpin();
                else if (inRect(mx, my, ARROW_L_X, BET_Y, 40, 40)) changeBet(-1);
                else if (inRect(mx, my, ARROW_R_X, BET_Y, 40, 40)) changeBet(+1);
            }
        }

        // update
        Uint64 now = SDL_GetPerformanceCounter();
        float dt = (float)((now - prev) / (double)SDL_GetPerformanceFrequency());
        prev = now;
        if (dt > 0.05f) dt = 0.05f;

        if (endConfirmTimer > 0.0f) endConfirmTimer = std::max(0.0f, endConfirmTimer - dt);

        {   // slide the shop in/out again thanks stackoverflow guy
            float goal = shopOpen ? 1.0f : 0.0f;
            if (shopSlide < goal) shopSlide = std::min(goal, shopSlide + dt * 4.0f);
            else                  shopSlide = std::max(goal, shopSlide - dt * 4.0f);
        }
        {   // grow / shrink the window so the shop slides out of it
            float e = shopSlide * shopSlide * (3.0f - 2.0f * shopSlide);
            int want = (int)std::lround(PANEL_W * e);
            if (want != extraW) {
                extraW = want;
                SDL_SetWindowSize(window, WIN_W + extraW, WIN_H);
            }
        }
        float speedMult = (float)std::pow(SPEED_PER, speedLevel);

        for (auto& rl : reels) {
            const float N = (float)rl.n();
            if (rl.state == Reel::Spinning) {
                rl.pos += 18.0f * speedMult * dt;                         // symbols per second
                if (rl.pos >= N) rl.pos -= N;
                rl.stopTimer -= dt;
                if (rl.stopTimer <= 0.0f) {
                    int stopAt = rl.stopAt;
                    long long tgt = (long long)std::ceil(rl.pos) + 8;
                    tgt += ((stopAt - tgt % rl.n()) + rl.n()) % rl.n();
                    rl.startPos = rl.pos;
                    rl.target = (float)tgt;
                    rl.t = 0.0f;
                    rl.state = Reel::Stopping;
                }
            }
            else if (rl.state == Reel::Stopping) {
                rl.t += dt;
                float u = std::min(1.0f, rl.t / rl.dur);
                float ease = 1.0f - (1.0f - u) * (1.0f - u) * (1.0f - u);
                rl.pos = rl.startPos + (rl.target - rl.startPos) * ease;
                if (u >= 1.0f) {
                    rl.pos = std::fmod(rl.target, N);
                    rl.state = Reel::Idle;
                }
            }
        }
        if (gameOverTimer > 0.0f && !spinning && !gameOver) {
            gameOverTimer -= dt;
            if (gameOverTimer <= 0.0f) endRun();     // broke run lost, saved
        }
        if (spinning && reels[0].state == Reel::Idle && reels[1].state == Reel::Idle &&
            reels[2].state == Reel::Idle) {
            spinning = false;
            evaluate();
        }


        SDL_SetRenderDrawColor(renderer, 40, 14, 56, 255);
        SDL_RenderClear(renderer);

        // Money on top i like this quote
        drawText(renderer, "BALANCE", WIN_W / 2, 18, 3, { 190, 170, 220, 255 }, true);
        drawText(renderer, "$" + std::to_string(money), WIN_W / 2, 44, 5, gold, true);
        drawText(renderer, "RUN " + std::to_string(runNumber), 20, 18, 3, white);
        drawText(renderer, "BEST $" + std::to_string(std::max(bestPeak, peak)), 20, 48, 2, { 190, 170, 220, 255 });


        for (int i = 0; i < 3; ++i) {
            int rx = REEL_X0 + i * (REEL_W + REEL_GAP);
            SDL_Rect window_rect = { rx, REEL_Y, REEL_W, REEL_H };

            SDL_SetRenderDrawColor(renderer, 26, 26, 26, 255);
            SDL_RenderFillRect(renderer, &window_rect);

            SDL_RenderSetClipRect(renderer, &window_rect);
            const Reel& rl = reels[i];
            int base = (int)std::floor(rl.pos);
            for (int m = base - 2; m <= base + 2; ++m) {
                float y = REEL_Y + REEL_H / 2.0f + (rl.pos - (float)m) * CELL;
                int sym = rl.at(m);
                SDL_Rect src = { (sym % 3) * 256, (sym / 3) * 256, 256, 256 };
                SDL_Rect dst = { rx + (REEL_W - CELL) / 2, (int)std::lround(y - CELL / 2.0f), CELL, CELL };
                SDL_RenderCopy(renderer, symbols, &src, &dst);
            }

            SDL_SetRenderDrawColor(renderer, 0, 0, 0, 110);
            SDL_Rect topShade = { rx, REEL_Y, REEL_W, CELL };
            SDL_Rect botShade = { rx, REEL_Y + 2 * CELL, REEL_W, CELL };
            SDL_RenderFillRect(renderer, &topShade);
            SDL_RenderFillRect(renderer, &botShade);
            SDL_RenderSetClipRect(renderer, nullptr);


            SDL_SetRenderDrawColor(renderer, 212, 160, 40, 255);
            for (int k = 0; k < 4; ++k) {
                SDL_Rect fr = { rx - k, REEL_Y - k, REEL_W + 2 * k, REEL_H + 2 * k };
                SDL_RenderDrawRect(renderer, &fr);
            }
        }


        int lineY = REEL_Y + REEL_H / 2;
        SDL_SetRenderDrawColor(renderer, 255, 40, 40, 200);
        SDL_Rect pl = { REEL_X0 - 15, lineY - 1, 3 * REEL_W + 2 * REEL_GAP + 30, 3 };
        SDL_RenderFillRect(renderer, &pl);


        if (!spinning && lastWin > 0 && SDL_GetTicks() - winTime < 4000) {
            if (((SDL_GetTicks() - winTime) / 250) % 2 == 0) {
                SDL_SetRenderDrawColor(renderer, 255, 230, 100, 255);
                for (int k = 0; k < 5; ++k) {
                    SDL_Rect fr = { REEL_X0 - 6 - k, REEL_Y + CELL - k,
                                    3 * REEL_W + 2 * REEL_GAP + 12 + 2 * k, CELL + 2 * k };
                    SDL_RenderDrawRect(renderer, &fr);
                }
            }
        }

        drawText(renderer, message, WIN_W / 2, REEL_Y + REEL_H + 12, 3,
            lastWin > 0 ? gold : white, true);

        bool disabled = spinning || gameOver || gameOverTimer > 0.0f;
        int mx, my;
        Uint32 mb = SDL_GetMouseState(&mx, &my);
        bool hover = ((mx - BTN_CX) * (mx - BTN_CX) + (my - BTN_CY) * (my - BTN_CY)) <= BTN_R * BTN_R;
        bool pressed = hover && (mb & SDL_BUTTON(SDL_BUTTON_LEFT)) && !disabled;
        int off = pressed ? 5 : 0;
        if (!pressed) fillCircle(renderer, BTN_CX, BTN_CY + 6, BTN_R + 3, { 90, 0, 0, 255 });
        fillCircle(renderer, BTN_CX, BTN_CY + off, BTN_R + 3, { 212, 160, 40, 255 });
        SDL_Color face = disabled ? SDL_Color{ 120, 30, 30, 255 }
        : (hover ? SDL_Color{ 255, 60, 60, 255 } : SDL_Color{ 220, 30, 30, 255 });
        fillCircle(renderer, BTN_CX, BTN_CY + off, BTN_R - 4, face);
        fillCircle(renderer, BTN_CX, BTN_CY + off - 12, BTN_R - 22, { 255, 255, 255, 35 });
        drawText(renderer, "PUSH", BTN_CX, BTN_CY + off - 14, 4,
            disabled ? SDL_Color{ 200, 160, 160, 255 } : white, true);


        drawText(renderer, "BET", WIN_W / 2, BET_Y - 58, 3, { 190, 170, 220, 255 }, true);
        SDL_Color arrowCol = spinning ? SDL_Color{ 100, 90, 110, 255 } : SDL_Color{ 255, 210, 80, 255 };
        SDL_Color dimCol = { 100, 90, 110, 255 };
        drawArrow(renderer, ARROW_L_X, BET_Y, 40, -1, (betIndex == 0) ? dimCol : arrowCol);
        drawArrow(renderer, ARROW_R_X, BET_Y, 40, +1,
            (betIndex == (int)BET_LEVELS.size() - 1) ? dimCol : arrowCol);
        std::string betText = "$" + std::to_string(BET_LEVELS[betIndex]);
        int betScale = 6;
        while (betScale > 2 && textWidth(betText, betScale) > 250) --betScale;
        drawText(renderer, betText, WIN_W / 2, BET_Y - betScale * 7 / 2, betScale, white, true);


        {
            bool hov = inRect(mx, my, SHOP_BTN_X, SHOP_BTN_Y, 75, 28);
            SDL_Rect sb = { SHOP_BTN_X - 75, SHOP_BTN_Y - 28, 150, 56 };
            SDL_SetRenderDrawColor(renderer, hov || shopOpen ? 255 : 212, hov || shopOpen ? 200 : 160, 40, 255);
            SDL_RenderFillRect(renderer, &sb);
            SDL_SetRenderDrawColor(renderer, 120, 80, 10, 255);
            SDL_RenderDrawRect(renderer, &sb);
            drawText(renderer, "SHOP", SHOP_BTN_X, SHOP_BTN_Y - 14, 4, { 60, 25, 5, 255 }, true);
        }

        // END RUN button (click once  CONFIRM flashes, click again  run is over)
        {
            bool armed = endConfirmTimer > 0.0f;
            bool usable = canEndRun();
            bool hov = usable && inRect(mx, my, END_BTN_X, END_BTN_Y, 75, 28);
            SDL_Rect eb = { END_BTN_X - 75, END_BTN_Y - 28, 150, 56 };
            SDL_Color fill, txt;
            if (!usable) {
                fill = { 70, 60, 75, 255 };  txt = { 140, 130, 150, 255 };
            }
            else if (armed) {
                bool flash = (SDL_GetTicks() / 200) % 2 == 0;     // blinking so you notice it
                fill = flash ? SDL_Color{ 255, 50, 50, 255 } : SDL_Color{ 190, 20, 20, 255 };
                txt = white;
            }
            else {
                fill = hov ? SDL_Color{ 190, 40, 40, 255 } : SDL_Color{ 140, 25, 30, 255 };
                txt = white;
            }
            SDL_SetRenderDrawColor(renderer, fill.r, fill.g, fill.b, fill.a);
            SDL_RenderFillRect(renderer, &eb);
            SDL_SetRenderDrawColor(renderer, 212, 160, 40, 255);
            SDL_RenderDrawRect(renderer, &eb);
            drawText(renderer, armed ? "CONFIRM?" : "END RUN", END_BTN_X, END_BTN_Y - 10, 3, txt, true);
        }


        if (shopSlide > 0.0f) {
            int px = panelX();
            SDL_Rect pr = { px, 0, PANEL_W, WIN_H };
            SDL_SetRenderDrawColor(renderer, 30, 10, 46, 250);
            SDL_RenderFillRect(renderer, &pr);
            SDL_SetRenderDrawColor(renderer, 212, 160, 40, 255);
            for (int k = 0; k < 3; ++k) {
                SDL_Rect fr = { pr.x + k, pr.y + k, pr.w - 2 * k, pr.h - 2 * k };
                SDL_RenderDrawRect(renderer, &fr);
            }
            drawText(renderer, "SHOP", px + PANEL_W / 2, PANEL_Y + 22, 5, gold, true);

            const char* names[2] = { "BETTER LUCK", "FAST SPINS" };
            const char* descs[2] = { "1.1X PER LEVEL", "1.05X PER LEVEL" };
            for (int i = 0; i < 2; ++i) {
                int lvl = (i == 0) ? luckLevel : speedLevel;
                int maxLvl = (i == 0) ? LUCK_MAX : SPEED_MAX;
                double per = (i == 0) ? LUCK_PER : SPEED_PER;
                long long cost = (i == 0) ? upgradeCost(LUCK_BASE_COST, LUCK_GROWTH, lvl)
                    : upgradeCost(SPEED_BASE_COST, SPEED_GROWTH, lvl);
                bool maxed = lvl >= maxLvl;
                bool canBuy = !maxed && !spinning && money >= cost + 1;
                int top = itemTop(i);
                char buf[32];
                snprintf(buf, sizeof buf, "NOW %.2fX", std::pow(per, lvl));

                SDL_SetRenderDrawColor(renderer, 212, 160, 40, 90);
                SDL_RenderDrawLine(renderer, px + 15, top - 12, px + PANEL_W - 15, top - 12);
                drawText(renderer, names[i], px + 20, top, 3, white);
                drawText(renderer, descs[i], px + 20, top + 26, 2, { 190, 170, 220, 255 });
                drawText(renderer, "LEVEL " + std::to_string(lvl) + "/" + std::to_string(maxLvl),
                    px + 20, top + 48, 2, white);
                drawText(renderer, buf, px + 20, top + 70, 2, gold);
                drawText(renderer, maxed ? std::string("MAX LEVEL") : "COST $" + std::to_string(cost),
                    px + 20, top + 94, 3, maxed ? SDL_Color{ 120, 230, 120, 255 } : gold);

                SDL_Rect bb = { px + 20, top + 124, 140, 46 };
                bool bh = canBuy && inRect(mx, my, bb.x + 70, bb.y + 23, 70, 23);
                SDL_SetRenderDrawColor(renderer, canBuy ? (bh ? 70 : 40) : 70,
                    canBuy ? (bh ? 210 : 170) : 70,
                    canBuy ? 70 : 80, 255);
                SDL_RenderFillRect(renderer, &bb);
                SDL_SetRenderDrawColor(renderer, 212, 160, 40, 255);
                SDL_RenderDrawRect(renderer, &bb);
                drawText(renderer, maxed ? "MAX" : "BUY", bb.x + 70, bb.y + 12, 3,
                    canBuy ? white : SDL_Color{ 150, 150, 150, 255 }, true);
            }
        }

        // GAME OVER overlay 
        if (gameOver) {
            SDL_SetRenderDrawColor(renderer, 0, 0, 0, 200);
            SDL_Rect all = { 0, 0, WIN_W, WIN_H };
            SDL_RenderFillRect(renderer, &all);

            SDL_Rect panel = { 130, 200, 540, 520 };
            SDL_SetRenderDrawColor(renderer, 40, 14, 56, 255);
            SDL_RenderFillRect(renderer, &panel);
            SDL_SetRenderDrawColor(renderer, 212, 160, 40, 255);
            for (int k = 0; k < 4; ++k) {
                SDL_Rect fr = { panel.x - k, panel.y - k, panel.w + 2 * k, panel.h + 2 * k };
                SDL_RenderDrawRect(renderer, &fr);
            }

            drawText(renderer, "GAME OVER", WIN_W / 2, 240, 9, { 230, 40, 40, 255 }, true);
            drawText(renderer, "YOU LOST YOUR RUN", WIN_W / 2, 330, 3, white, true);

            struct Row { const char* label; long long value; };
            Row rows[] = { { "SPINS", spins }, { "BIGGEST WIN", biggestWin },
                           { "PEAK BALANCE", peak }, { "BEST PEAK", bestPeak } };
            int y = 395;
            for (auto& row : rows) {
                std::string v = (std::string(row.label) == "SPINS") ? std::to_string(row.value)
                    : "$" + std::to_string(row.value);
                drawText(renderer, row.label, 170, y, 3, { 190, 170, 220, 255 });
                drawText(renderer, v, 630 - textWidth(v, 3), y, 3, gold);
                y += 42;
            }
            if (newRecord) drawText(renderer, "NEW RECORD!", WIN_W / 2, 548, 3, gold, true);

            bool hov = inRect(mx, my, WIN_W / 2, 620, 150, 30);
            SDL_Rect nb = { WIN_W / 2 - 150, 620 - 30, 300, 60 };
            SDL_SetRenderDrawColor(renderer, hov ? 255 : 220, hov ? 60 : 30, hov ? 60 : 30, 255);
            SDL_RenderFillRect(renderer, &nb);
            SDL_SetRenderDrawColor(renderer, 212, 160, 40, 255);
            SDL_RenderDrawRect(renderer, &nb);
            drawText(renderer, "NEW RUN", WIN_W / 2, 620 - 14, 4, white, true);
        }


        {
            int cx = WIN_W + extraW - 24, cy = 24;
            SDL_Rect cb = { cx - 18, cy - 18, 36, 36 };
            SDL_SetRenderDrawColor(renderer, 120, 20, 30, 255);
            SDL_RenderFillRect(renderer, &cb);
            SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
            SDL_RenderDrawLine(renderer, cx - 8, cy - 8, cx + 8, cy + 8);
            SDL_RenderDrawLine(renderer, cx - 8, cy + 8, cx + 8, cy - 8);
            SDL_RenderDrawLine(renderer, cx - 7, cy - 8, cx + 9, cy + 8);
            SDL_RenderDrawLine(renderer, cx - 7, cy + 8, cx + 9, cy - 8);
        }

        SDL_RenderPresent(renderer);
    }

    SDL_DestroyTexture(symbols);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    IMG_Quit();
    SDL_Quit();
    return 0;
}