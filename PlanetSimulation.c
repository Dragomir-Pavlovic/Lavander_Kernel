#define _DEFAULT_SOURCE
#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>

#ifdef _WIN32
    #include <windows.h>
    #include <conio.h>
#else
    #include <unistd.h>
    #include <termios.h>
    #include <fcntl.h>
#endif

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// CONFIG
#define WIDTH 150
#define HEIGHT 42
#define MAX_BODIES 9
#define STAR_COUNT 140
#define TRAIL_MAX 100
#define ASTEROID_COUNT 90
#define MAX_MOONS_DRAW 4

// UNIVERZALNE BOJE (radi i na Windows i na Linux ANSI)
typedef enum {
    COL_BG_BLACK = 0,
    COL_STAR,
    COL_SUN,
    COL_BLUE,
    COL_CYAN,
    COL_WHITE,
    COL_RED,
    COL_ORANGE,
    COL_GREEN,
    COL_TEXT,
    COL_TITLE,
    COL_SELECTED,
    COL_ORBIT,
    COL_DIM,
    COL_ASTEROID
} ColorID;

// STRUCTS
typedef struct {
    const char* name;
    double orbitRadius;
    double angle;
    double speed;
    char symbol;
    ColorID color;

    int moonCount;
    const char* moons[16];

    const char* type;
    const char* description;
    const char* distanceFromSun;
    const char* diameter;
    const char* dayLength;
    const char* yearLength;
    const char* avgTemp;
    int discoveredYear;

    int x, y;
    int trailX[TRAIL_MAX];
    int trailY[TRAIL_MAX];
    int trailIndex;
} Body;

typedef struct {
    int x, y;
    char c;
    int twinkle;
} Star;

typedef struct {
    double angle;
    double radius;
    double speed;
} Asteroid;

typedef struct {
    char ch;
    ColorID color;
} CellPixel;

// GLOBALS
static CellPixel virtualScreen[WIDTH * HEIGHT];

#ifdef _WIN32
static HANDLE hOut;
static CHAR_INFO winBuffer[WIDTH * HEIGHT];
#else
static struct termios origTermios;
#endif

static Body bodies[MAX_BODIES];
static Star stars[STAR_COUNT];
static Asteroid asteroids[ASTEROID_COUNT];

static int centerX = 40;
static int centerY = HEIGHT / 2;

static int selectedBody = 2;
static int running = 1;
static int paused = 0;
static int showInfo = 1;
static int showTrail = 1;
static int showOrbits = 1;
static int showAsteroids = 1;
static int detailMode = 0;
static int frameDelay = 35;
static unsigned long long frameCounter = 0;

// PLATFORM HELPERS

#ifdef _WIN32
static WORD mapWinColor(ColorID c) {
    switch (c) {
        case COL_STAR:     return FOREGROUND_BLUE | FOREGROUND_GREEN;
        case COL_SUN:      return FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_INTENSITY;
        case COL_BLUE:     return FOREGROUND_BLUE | FOREGROUND_INTENSITY;
        case COL_CYAN:     return FOREGROUND_BLUE | FOREGROUND_GREEN | FOREGROUND_INTENSITY;
        case COL_WHITE:    return FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE | FOREGROUND_INTENSITY;
        case COL_RED:      return FOREGROUND_RED | FOREGROUND_INTENSITY;
        case COL_ORANGE:   return FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_INTENSITY;
        case COL_GREEN:    return FOREGROUND_GREEN | FOREGROUND_INTENSITY;
        case COL_TEXT:     return FOREGROUND_BLUE | FOREGROUND_GREEN | FOREGROUND_INTENSITY;
        case COL_TITLE:    return FOREGROUND_BLUE | FOREGROUND_INTENSITY;
        case COL_SELECTED: return FOREGROUND_GREEN | FOREGROUND_BLUE | FOREGROUND_INTENSITY;
        case COL_ORBIT:    return FOREGROUND_BLUE;
        case COL_DIM:      return FOREGROUND_BLUE;
        case COL_ASTEROID: return FOREGROUND_RED | FOREGROUND_GREEN;
        default:           return 0;
    }
}
#else
static const char* mapAnsiColor(ColorID c) {
    switch (c) {
        case COL_STAR:     return "\033[36m";
        case COL_SUN:      return "\033[93m";
        case COL_BLUE:     return "\033[94m";
        case COL_CYAN:     return "\033[96m";
        case COL_WHITE:    return "\033[97m";
        case COL_RED:      return "\033[91m";
        case COL_ORANGE:   return "\033[33m";
        case COL_GREEN:    return "\033[92m";
        case COL_TEXT:     return "\033[96m";
        case COL_TITLE:    return "\033[94m";
        case COL_SELECTED: return "\033[96;1m";
        case COL_ORBIT:    return "\033[34m";
        case COL_DIM:      return "\033[34m";
        case COL_ASTEROID: return "\033[33m";
        default:           return "\033[0m";
    }
}

static void disableRawMode(void) {
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &origTermios);
    printf("\033[?25h\033[0m\n");
}

static void enableRawMode(void) {
    tcgetattr(STDIN_FILENO, &origTermios);
    struct termios raw = origTermios;
    raw.c_lflag &= ~(ECHO | ICANON);
    raw.c_cc[VMIN] = 0;
    raw.c_cc[VTIME] = 0;
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw);
    printf("\033[?25l\033[2J");
}
#endif

static void sleepMs(int ms) {
#ifdef _WIN32
    Sleep(ms);
#else
    usleep(ms * 1000);
#endif
}

static void setupConsole(void) {
#ifdef _WIN32
    hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    COORD bufferSize = { WIDTH, HEIGHT };
    SetConsoleScreenBufferSize(hOut, bufferSize);
    SMALL_RECT windowSize = { 0, 0, WIDTH - 1, HEIGHT - 1 };
    SetConsoleWindowInfo(hOut, TRUE, &windowSize);
    CONSOLE_CURSOR_INFO cci = { 1, FALSE };
    SetConsoleCursorInfo(hOut, &cci);
    SetConsoleOutputCP(65001);
#else
    enableRawMode();
#endif
}

// BUFFER DRAW
static void clearBuffer(void) {
    for (int i = 0; i < WIDTH * HEIGHT; i++) {
        virtualScreen[i].ch = ' ';
        virtualScreen[i].color = COL_BG_BLACK;
    }
}

static void putCharSafe(int x, int y, char c, ColorID color) {
    if (x < 0 || x >= WIDTH || y < 0 || y >= HEIGHT) return;
    int idx = y * WIDTH + x;
    virtualScreen[idx].ch = c;
    virtualScreen[idx].color = color;
}

static void drawText(int x, int y, const char* text, ColorID color) {
    while (*text && x < WIDTH) putCharSafe(x++, y, *text++, color);
}

static void drawTextLimited(int x, int y, const char* text, ColorID color, int maxWidth) {
    int i = 0;
    while (*text && x < WIDTH && i < maxWidth) {
        putCharSafe(x++, y, *text++, color);
        i++;
    }
}

static void presentBuffer(void) {
#ifdef _WIN32
    for (int i = 0; i < WIDTH * HEIGHT; i++) {
        winBuffer[i].Char.AsciiChar = virtualScreen[i].ch;
        winBuffer[i].Attributes = mapWinColor(virtualScreen[i].color);
    }
    COORD bufferSize = { WIDTH, HEIGHT };
    COORD bufferCoord = { 0, 0 };
    SMALL_RECT writeRegion = { 0, 0, WIDTH - 1, HEIGHT - 1 };
    WriteConsoleOutputA(hOut, winBuffer, bufferSize, bufferCoord, &writeRegion);
#else
    static char outBuf[WIDTH * HEIGHT * 16];
    int pos = 0;
    ColorID lastColor = (ColorID)-1;

    pos += sprintf(outBuf + pos, "\033[H");
    for (int y = 0; y < HEIGHT; y++) {
        for (int x = 0; x < WIDTH; x++) {
            CellPixel p = virtualScreen[y * WIDTH + x];
            if (p.color != lastColor) {
                pos += sprintf(outBuf + pos, "%s", mapAnsiColor(p.color));
                lastColor = p.color;
            }
            outBuf[pos++] = p.ch;
        }
        if (y < HEIGHT - 1) outBuf[pos++] = '\n';
    }
    fwrite(outBuf, 1, pos, stdout);
    fflush(stdout);
#endif
}

// INIT DATA
static void initBodies(void) {
    bodies[0] = (Body){ "Mercury", 6, 0.0, 0.090, 'o', COL_BLUE, 0, {0}, "Terrestrial",
        "Closest planet to the Sun. Small, rocky and extremely fast in orbit.",
        "57.9 million km", "4,879 km", "58.6 Earth days", "88 Earth days", "167 C", -1,
        0, 0, {0}, {0}, 0 };
    bodies[1] = (Body){ "Venus", 10, 0.7, 0.068, 'O', COL_CYAN, 0, {0}, "Terrestrial",
        "Hottest planet. Thick atmosphere traps heat with a powerful greenhouse effect.",
        "108.2 million km", "12,104 km", "243 Earth days", "225 Earth days", "464 C", -1,
        0, 0, {0}, {0}, 0 };
    bodies[2] = (Body){ "Earth", 14, 1.4, 0.052, '@', COL_CYAN, 1, {"Moon"}, "Terrestrial",
        "Our home world. The only known planet with life and stable surface liquid water.",
        "149.6 million km", "12,742 km", "24 hours", "365.25 days", "15 C", -1,
        0, 0, {0}, {0}, 0 };
    bodies[3] = (Body){ "Mars", 18, 2.1, 0.042, 'o', COL_RED, 2, {"Phobos", "Deimos"}, "Terrestrial",
        "The Red Planet. Cold, dusty and a major target for future exploration.",
        "227.9 million km", "6,779 km", "24.6 hours", "687 days", "-63 C", 1659,
        0, 0, {0}, {0}, 0 };
    bodies[4] = (Body){ "Jupiter", 24, 2.8, 0.024, 'Q', COL_ORANGE, 4, {"Io", "Europa", "Ganymede", "Callisto"}, "Gas Giant",
        "Largest planet in the Solar System. Famous for giant storms and many moons.",
        "778.5 million km", "139,820 km", "9.9 hours", "11.86 years", "-110 C", 1610,
        0, 0, {0}, {0}, 0 };
    bodies[5] = (Body){ "Saturn", 30, 3.5, 0.018, 'S', COL_ORANGE, 5, {"Titan", "Enceladus", "Rhea", "Dione", "Iapetus"}, "Gas Giant",
        "Known for its spectacular rings. Low density and a huge moon system.",
        "1.43 billion km", "116,460 km", "10.7 hours", "29.45 years", "-140 C", 1610,
        0, 0, {0}, {0}, 0 };
    bodies[6] = (Body){ "Uranus", 35, 4.1, 0.013, 'U', COL_CYAN, 5, {"Titania", "Oberon", "Umbriel", "Ariel", "Miranda"}, "Ice Giant",
        "An ice giant that rotates almost on its side. Pale blue from methane.",
        "2.87 billion km", "50,724 km", "17.2 hours", "84 years", "-195 C", 1781,
        0, 0, {0}, {0}, 0 };
    bodies[7] = (Body){ "Neptune", 39, 4.8, 0.010, 'N', COL_BLUE, 3, {"Triton", "Nereid", "Proteus"}, "Ice Giant",
        "Deep blue world with extreme winds. Farthest major planet from the Sun.",
        "4.50 billion km", "49,244 km", "16.1 hours", "164.8 years", "-200 C", 1846,
        0, 0, {0}, {0}, 0 };
    bodies[8] = (Body){ "Pluto", 44, 5.5, 0.007, 'P', COL_WHITE, 3, {"Charon", "Nix", "Hydra"}, "Dwarf Planet",
        "A dwarf planet in the Kuiper Belt. Small, icy and historically beloved.",
        "5.90 billion km", "2,377 km", "6.4 Earth days", "248 years", "-225 C", 1930,
        0, 0, {0}, {0}, 0 };

    for (int i = 0; i < MAX_BODIES; i++) {
        bodies[i].trailIndex = 0;
        bodies[i].x = centerX;
        bodies[i].y = centerY;
for (int t = 0; t < TRAIL_MAX; t++) {
bodies[i].trailX[t] = -1;
bodies[i].trailY[t] = -1;
}
}
}
static void initStars(void) {
srand((unsigned int)time(NULL));
for (int i = 0; i < STAR_COUNT; i++) {
stars[i].x = rand() % 85;
stars[i].y = rand() % HEIGHT;
stars[i].c = (rand() % 4 == 0) ? '+' : '.';
stars[i].twinkle = rand() % 40;
}
}
static void initAsteroids(void) {
for (int i = 0; i < ASTEROID_COUNT; i++) {
asteroids[i].radius = 20.5 + (rand() % 60) / 10.0;
asteroids[i].angle = ((double)rand() / RAND_MAX) * 2.0 * M_PI;
asteroids[i].speed = 0.003 + ((double)(rand() % 10) / 10000.0);
}
}
// DRAW HELPERS
static void drawLineH(int x1, int x2, int y, char c, ColorID color) {
if (y < 0 || y >= HEIGHT) return;
if (x1 > x2) { int t = x1; x1 = x2; x2 = t; }
for (int x = x1; x <= x2; x++) putCharSafe(x, y, c, color);
}
static void drawLineV(int x, int y1, int y2, char c, ColorID color) {
if (x < 0 || x >= WIDTH) return;
if (y1 > y2) { int t = y1; y1 = y2; y2 = t; }
for (int y = y1; y <= y2; y++) putCharSafe(x, y, c, color);
}
static void drawBox(int x, int y, int w, int h, ColorID color) {
drawLineH(x, x + w - 1, y, '-', color);
drawLineH(x, x + w - 1, y + h - 1, '-', color);
drawLineV(x, y, y + h - 1, '|', color);
drawLineV(x + w - 1, y, y + h - 1, '|', color);
putCharSafe(x, y, '+', color);
putCharSafe(x + w - 1, y, '+', color);
putCharSafe(x, y + h - 1, '+', color);
putCharSafe(x + w - 1, y + h - 1, '+', color);
}
static void drawCircleOrbit(int cx, int cy, int radius, ColorID color) {
for (int deg = 0; deg < 360; deg += 7) {
double rad = deg * M_PI / 180.0;
int x = cx + (int)(cos(rad) * radius);
int y = cy + (int)(sin(rad) * radius * 0.45);
putCharSafe(x, y, '.', color);
}
}
static void drawWrappedText(int x, int y, int maxWidth, int maxLines, const char* text, ColorID color) {
char temp[1024];
strncpy(temp, text, sizeof(temp) - 1);
temp[sizeof(temp) - 1] = '\0';
char* token = strtok(temp, " ");
char line[256] = {0};
int lineCount = 0;
while (token && lineCount < maxLines) {
if ((int)(strlen(line) + strlen(token) + 1) < maxWidth) {
if (strlen(line) > 0) strcat(line, " ");
strcat(line, token);
} else {
drawTextLimited(x, y + lineCount, line, color, maxWidth);
line[0] = '\0';
strcat(line, token);
lineCount++;
}
token = strtok(NULL, " ");
}
if (lineCount < maxLines && strlen(line) > 0) {
drawTextLimited(x, y + lineCount, line, color, maxWidth);
}
}
// UPDATE & RENDER
static void updateBodies(void) {
if (!paused) {
for (int i = 0; i < MAX_BODIES; i++) {
bodies[i].angle += bodies[i].speed;
if (bodies[i].angle > 2.0 * M_PI) bodies[i].angle -= 2.0 * M_PI;
bodies[i].x = centerX + (int)(cos(bodies[i].angle) * bodies[i].orbitRadius);
bodies[i].y = centerY + (int)(sin(bodies[i].angle) * bodies[i].orbitRadius * 0.45);
if (showTrail) {
bodies[i].trailX[bodies[i].trailIndex] = bodies[i].x;
bodies[i].trailY[bodies[i].trailIndex] = bodies[i].y;
bodies[i].trailIndex = (bodies[i].trailIndex + 1) % TRAIL_MAX;
}
}
if (showAsteroids) {
for (int i = 0; i < ASTEROID_COUNT; i++) {
asteroids[i].angle += asteroids[i].speed;
if (asteroids[i].angle > 2.0 * M_PI) asteroids[i].angle -= 2.0 * M_PI;
}
}
}
frameCounter++;
}
static void drawStars(void) {
for (int i = 0; i < STAR_COUNT; i++) {
int phase = (int)((frameCounter + stars[i].twinkle) % 40);
char c = (phase < 4) ? '*' : stars[i].c;
ColorID col = (phase < 4) ? COL_WHITE : COL_STAR;
putCharSafe(stars[i].x, stars[i].y, c, col);
}
}
static void drawSun(void) {
putCharSafe(centerX, centerY, '@', COL_SUN);
putCharSafe(centerX - 1, centerY, '@', COL_SUN);
putCharSafe(centerX + 1, centerY, '@', COL_SUN);
putCharSafe(centerX, centerY - 1, '@', COL_SUN);
putCharSafe(centerX, centerY + 1, '*', COL_SUN);
putCharSafe(centerX - 1, centerY - 1, '.', COL_SUN);
putCharSafe(centerX + 1, centerY - 1, '.', COL_SUN);
putCharSafe(centerX - 1, centerY + 1, '.', COL_SUN);
putCharSafe(centerX + 1, centerY + 1, '.', COL_SUN);
}
static void drawTrails(void) {
if (!showTrail) return;
for (int i = 0; i < MAX_BODIES; i++) {
for (int t = 0; t < TRAIL_MAX; t++) {
int tx = bodies[i].trailX[t];
int ty = bodies[i].trailY[t];
if (tx >= 0 && ty >= 0) putCharSafe(tx, ty, '.', COL_DIM);
}
}
}
static void drawAsteroidBelt(void) {
if (!showAsteroids) return;
for (int i = 0; i < ASTEROID_COUNT; i++) {
int x = centerX + (int)(cos(asteroids[i].angle) * asteroids[i].radius);
int y = centerY + (int)(sin(asteroids[i].angle) * asteroids[i].radius * 0.45);
putCharSafe(x, y, '.', COL_ASTEROID);
}
}
static void drawBodyMoons(int bodyIndex) {
Body* b = &bodies[bodyIndex];
if (b->moonCount <= 0) return;
int moonsToDraw = (b->moonCount > MAX_MOONS_DRAW) ? MAX_MOONS_DRAW : b->moonCount;
for (int m = 0; m < moonsToDraw; m++) {
double moonAngle = b->angle * (2.0 + m * 0.7) + (m * 1.7);
double moonRadius = 2.0 + (m % 2);
int mx = b->x + (int)(cos(moonAngle) * moonRadius);
int my = b->y + (int)(sin(moonAngle) * (moonRadius * 0.6));
putCharSafe(mx, my, '.', COL_WHITE);
}
}
static void drawSaturnRings(int x, int y) {
putCharSafe(x - 2, y, '=', COL_DIM);
putCharSafe(x - 1, y, '=', COL_DIM);
putCharSafe(x + 1, y, '=', COL_DIM);
putCharSafe(x + 2, y, '=', COL_DIM);
}
static void drawBodies(void) {
for (int i = 0; i < MAX_BODIES; i++) {
if (showOrbits) drawCircleOrbit(centerX, centerY, (int)bodies[i].orbitRadius, COL_ORBIT);
if (i == selectedBody) {
putCharSafe(bodies[i].x - 1, bodies[i].y, '[', COL_SELECTED);
putCharSafe(bodies[i].x + 1, bodies[i].y, ']', COL_SELECTED);
}
if (i == 5) drawSaturnRings(bodies[i].x, bodies[i].y);
putCharSafe(bodies[i].x, bodies[i].y, bodies[i].symbol, bodies[i].color);
if (i == selectedBody || detailMode) drawBodyMoons(i);
}
}
static void drawHeader(void) {
drawText(2, 1, "SOLAR SYSTEM EXPLORER - ULTIMATE V5 GALAXY EDITION", COL_TITLE);
drawText(2, 2, "Retro educational console | Cross-Platform Win/Linux | No flicker", COL_TEXT);
}
static void drawBodyList(void) {
int x = 2, y = 5;
drawBox(x, y, 24, 14, COL_TEXT);
drawText(x + 2, y + 1, "OBJECT LIST", COL_TITLE);
for (int i = 0; i < MAX_BODIES; i++) {
char line[64];
sprintf(line, "%c %s", (i == selectedBody ? '>' : ' '), bodies[i].name);
drawTextLimited(x + 2, y + 3 + i, line, (i == selectedBody) ? COL_SELECTED : COL_TEXT, 20);
}
}
static void drawStatusBar(void) {
int y = HEIGHT - 4;
char line1[256], line2[256];
sprintf(line1, "[LEFT/RIGHT] Select  [ENTER] Detail  [BACKSPACE] Back  [SPACE] Pause (%s)", paused ? "ON" : "OFF");
drawText(2, y, line1, COL_TEXT);
sprintf(line2, "[T] Trail:%s  [O] Orbits:%s  [I] Info:%s  [A] Asteroids:%s  [ESC/Q] Exit",
showTrail ? "ON" : "OFF", showOrbits ? "ON" : "OFF",
showInfo ? "ON" : "OFF", showAsteroids ? "ON" : "OFF");
drawText(2, y + 1, line2, COL_TEXT);
}
static void drawNormalInfoPanel(void) {
if (!showInfo) return;
int x = 88, y = 1, w = 60, h = HEIGHT - 2;
drawBox(x, y, w, h, COL_TEXT);
Body* b = &bodies[selectedBody];
char line[256];
drawText(x + 2, y + 1, "PLANET / BODY INFORMATION", COL_TITLE);
sprintf(line, "Name: %s", b->name); drawText(x + 2, y + 3, line, COL_TEXT);
sprintf(line, "Type: %s", b->type); drawText(x + 2, y + 4, line, COL_TEXT);
if (b->discoveredYear < 0) sprintf(line, "Known since antiquity");
else sprintf(line, "Known / discovered: %d", b->discoveredYear);
drawText(x + 2, y + 5, line, COL_TEXT);
sprintf(line, "Moons shown / known list: %d", b->moonCount); drawText(x + 2, y + 6, line, COL_TEXT);
sprintf(line, "Distance from Sun: %s", b->distanceFromSun); drawTextLimited(x + 2, y + 8, line, COL_TEXT, w - 4);
sprintf(line, "Diameter: %s", b->diameter); drawTextLimited(x + 2, y + 9, line, COL_TEXT, w - 4);
sprintf(line, "Length of day: %s", b->dayLength); drawTextLimited(x + 2, y + 10, line, COL_TEXT, w - 4);
sprintf(line, "Length of year: %s", b->yearLength); drawTextLimited(x + 2, y + 11, line, COL_TEXT, w - 4);
sprintf(line, "Average temperature: %s", b->avgTemp); drawTextLimited(x + 2, y + 12, line, COL_TEXT, w - 4);
drawText(x + 2, y + 14, "Description:", COL_TITLE);
drawWrappedText(x + 2, y + 15, w - 4, 5, b->description, COL_TEXT);
drawText(x + 2, y + 21, "Moons:", COL_TITLE);
if (b->moonCount == 0) {
drawText(x + 2, y + 22, "None", COL_WHITE);
} else {
int maxShow = (b->moonCount > 8) ? 8 : b->moonCount;
for (int i = 0; i < maxShow; i++) {
sprintf(line, "- %s", b->moons[i]);
drawTextLimited(x + 2, y + 22 + i, line, COL_WHITE, w - 4);
}
}
drawText(x + 2, y + 33, "Tip: Press ENTER for detailed focus mode.", COL_TITLE);
}
static void drawDetailModePanel(void) {
int x = 70, y = 3, w = 76, h = HEIGHT - 8;
drawBox(x, y, w, h, COL_SELECTED);
Body* b = &bodies[selectedBody];
char line[256];
sprintf(line, "DETAILED FOCUS MODE: %s", b->name);
drawText(x + 2, y + 1, line, COL_SELECTED);
drawText(x + 2, y + 3, "Classification:", COL_TITLE); drawText(x + 18, y + 3, b->type, COL_TEXT);
drawText(x + 2, y + 5, "Distance from Sun:", COL_TITLE); drawText(x + 22, y + 5, b->distanceFromSun, COL_TEXT);
drawText(x + 2, y + 6, "Diameter:", COL_TITLE); drawText(x + 22, y + 6, b->diameter, COL_TEXT);
drawText(x + 2, y + 7, "Day Length:", COL_TITLE); drawText(x + 22, y + 7, b->dayLength, COL_TEXT);
drawText(x + 2, y + 8, "Year Length:", COL_TITLE); drawText(x + 22, y + 8, b->yearLength, COL_TEXT);
drawText(x + 2, y + 9, "Average Temp:", COL_TITLE); drawText(x + 22, y + 9, b->avgTemp, COL_TEXT);
drawText(x + 2, y + 11, "Educational Description:", COL_TITLE);
drawWrappedText(x + 2, y + 12, w - 4, 6, b->description, COL_TEXT);
drawText(x + 2, y + 20, "Known moons:", COL_TITLE);
if (b->moonCount == 0) {
drawText(x + 2, y + 21, "No natural moons.", COL_WHITE);
} else {
int rows = (b->moonCount > 10) ? 10 : b->moonCount;
for (int i = 0; i < rows; i++) {
sprintf(line, "- %s", b->moons[i]);
drawTextLimited(x + 2, y + 21 + i, line, COL_WHITE, w - 4);
}
}
drawText(x + 2, y + h - 3, "BACKSPACE = return to normal mode", COL_SELECTED);
}
static void drawMiniPlanetCard(void) {
int x = 28, y = 30, w = 34, h = 8;
drawBox(x, y, w, h, COL_TEXT);
Body* b = &bodies[selectedBody];
char line[128];
sprintf(line, "Selected: %s", b->name); drawText(x + 2, y + 1, line, COL_TITLE);
sprintf(line, "Type: %s", b->type); drawTextLimited(x + 2, y + 3, line, COL_TEXT, w - 4);
sprintf(line, "Moons: %d", b->moonCount); drawTextLimited(x + 2, y + 4, line, COL_TEXT, w - 4);
sprintf(line, "Temp: %s", b->avgTemp); drawTextLimited(x + 2, y + 5, line, COL_TEXT, w - 4);
}
static void renderFrame(void) {
clearBuffer();
drawStars();
drawHeader();
drawBodyList();
drawTrails();
if (showAsteroids) drawAsteroidBelt();
drawSun();
drawBodies();
drawMiniPlanetCard();
if (detailMode) drawDetailModePanel();
else drawNormalInfoPanel();
drawStatusBar();
presentBuffer();
}
// CROSS-PLATFORM INPUT (strelice, Enter, Backspace, ESC)
static void handleInput(void) {
#ifdef _WIN32
if (!_kbhit()) return;
int ch = _getch();
if (ch == 0 || ch == 224) {
int key = _getch();
if (key == 75) selectedBody = (selectedBody - 1 + MAX_BODIES) % MAX_BODIES;
else if (key == 77) selectedBody = (selectedBody + 1) % MAX_BODIES;
return;
}
#else
char seq[3];
int n = read(STDIN_FILENO, &seq[0], 1);
if (n <= 0) return;
int ch = seq[0];
if (ch == 27) {
if (read(STDIN_FILENO, &seq[1], 1) == 1 && seq[1] == '[') {
if (read(STDIN_FILENO, &seq[2], 1) == 1) {
if (seq[2] == 'D') selectedBody = (selectedBody - 1 + MAX_BODIES) % MAX_BODIES;
else if (seq[2] == 'C') selectedBody = (selectedBody + 1) % MAX_BODIES;
}
return;
}
}
#endif
switch (ch) {
case 27: case 'q': case 'Q': running = 0; break;
case ' ': paused = !paused; break;
case 't': case 'T': showTrail = !showTrail; break;
case 'o': case 'O': showOrbits = !showOrbits; break;
case 'i': case 'I': showInfo = !showInfo; break;
case 'a': case 'A': showAsteroids = !showAsteroids; break;
case 13: case 10: detailMode = 1; break;
case 8: case 127: detailMode = 0; break;
}
}
void psfep_start(void) {
running = 1;
paused = 0;
detailMode = 0;
selectedBody = 2;
frameCounter = 0;
setupConsole();
initBodies();
initStars();
initAsteroids();
while (running) {
handleInput();
updateBodies();
renderFrame();
sleepMs(frameDelay);
}
#ifdef _WIN32
CONSOLE_CURSOR_INFO cci = { 25, TRUE };
SetConsoleCursorInfo(hOut, &cci);
#else
disableRawMode();
#endif
}
