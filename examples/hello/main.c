#include <PalmOS.h>
#include <string.h>

#define LEFT 4
#define LINE_HEIGHT 12

typedef struct {
    Int32 dividend;
    Int32 divisor;
    Int32 quotient;
    Int32 remainder;
} DivisionCase;

typedef void painter_function(void);

static const DivisionCase division_cases[] = {
    {1000, 7, 142, 6},
    {-1000, 7, -142, -6},
    {123456789, -1000, -123456, 789},
    {-2147483647, 65536, -32767, -65535},
};

static volatile UInt32 multiply_left = 2654435761u;
static volatile UInt32 multiply_right = 40503;
static UInt32 taps;
static Int16 last_x = -1;
static Int16 last_y = -1;
static UInt32 rom_version;
static char line[40];

static char *append_text(char *cursor, const char *text) {
    while (*text) {
        *cursor++ = *text++;
    }
    *cursor = 0;
    return cursor;
}

static char *append_number(char *cursor, Int32 value) {
    char digits[12];
    int count = 0;
    UInt32 magnitude = value < 0 ? 0u - (UInt32)value : (UInt32)value;
    if (value < 0) {
        *cursor++ = '-';
    }
    do {
        digits[count++] = (char)('0' + magnitude % 10);
        magnitude /= 10;
    } while (magnitude);
    while (count) {
        *cursor++ = digits[--count];
    }
    *cursor = 0;
    return cursor;
}

static void draw_line(int row) {
    char *end = line + strlen(line);
    while (end < line + sizeof(line) - 1) {
        *end++ = ' ';
    }
    *end = 0;
    WinDrawChars(line, (Int16)strlen(line), LEFT, (Coord)(LEFT + row * LINE_HEIGHT));
}

static void draw_heading(void) {
    append_text(line, "grimpalm hello");
    draw_line(0);
    char *cursor = append_text(line, "ROM ");
    cursor = append_number(cursor, (Int32)(rom_version >> 24));
    cursor = append_text(cursor, ".");
    append_number(cursor, (Int32)((rom_version >> 20) & 0xF));
    draw_line(1);
    append_text(line, "Tap to count, Home to quit");
    draw_line(2);
}

static void draw_arithmetic(void) {
    int passed = 0;
    for (unsigned index = 0; index < sizeof(division_cases) / sizeof(division_cases[0]); index++) {
        volatile Int32 dividend = division_cases[index].dividend;
        volatile Int32 divisor = division_cases[index].divisor;
        if (dividend / divisor == division_cases[index].quotient &&
            dividend % divisor == division_cases[index].remainder) {
            passed++;
        }
    }
    char *cursor = append_text(line, "div ");
    cursor = append_number(cursor, passed);
    cursor = append_text(cursor, "/4 mul ");
    append_text(cursor, multiply_left * multiply_right == 2654435761u * 40503u ? "ok" : "FAIL");
    draw_line(4);
}

static void draw_taps(void) {
    char *cursor = append_text(line, "taps ");
    cursor = append_number(cursor, (Int32)taps);
    cursor = append_text(cursor, " at ");
    cursor = append_number(cursor, last_x);
    cursor = append_text(cursor, ",");
    append_number(cursor, last_y);
    draw_line(5);
}

static void draw_ticks(void) {
    char *cursor = append_text(line, "seconds ");
    append_number(cursor, (Int32)(TimGetTicks() / SysTicksPerSecond()));
    draw_line(6);
}

static painter_function *const painters[] = {draw_heading, draw_arithmetic, draw_taps, draw_ticks};

UInt32 PilotMain(UInt16 command, MemPtr commandParameters, UInt16 launchFlags) {
    (void)commandParameters;
    (void)launchFlags;
    if (command != sysAppLaunchCmdNormalLaunch) {
        return 0;
    }
    FtrGet(sysFtrCreator, sysFtrNumROMVersion, &rom_version);
    WinEraseWindow();
    for (unsigned index = 0; index < sizeof(painters) / sizeof(painters[0]); index++) {
        painters[index]();
    }
    EventType event;
    do {
        EvtGetEvent(&event, SysTicksPerSecond());
        if (SysHandleEvent(&event)) {
            continue;
        }
        if (event.eType == penDownEvent) {
            taps++;
            last_x = event.screenX;
            last_y = event.screenY;
            draw_taps();
        } else if (event.eType == nilEvent) {
            draw_ticks();
        }
    } while (event.eType != appStopEvent);
    return 0;
}
