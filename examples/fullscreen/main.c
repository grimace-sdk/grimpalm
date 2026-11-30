#include <PalmOS.h>
#include <stdlib.h>
#include <string.h>

#define FORM_ID 1000
#define CURSOR_SIZE 16
#define CURSOR_STEP 8
#define EXIT_BUTTON_SIZE 40
#define FRAME_TICKS 3

typedef struct screen {
    UInt16 *pixels;
    int width;
    int height;
    int stride;
    int scale;
    int big_endian;
} screen;

static screen display;
static FormType *form;
static UInt32 pins_version;
static UInt32 rom_version;
static int cursor_x;
static int cursor_y;
static int pen_x = -1;
static int pen_y = -1;
static int last_key;
static int last_key_code;
static UInt32 frames;
static int active = 1;

#ifdef FULLSCREEN_POINTER_TABLE
static const char *const navigator_names[] = {"up", "down", "left", "right", "select"};

static void append_navigator(char *text, UInt16 code) {
    for (int bit = 0; bit < 5; bit++) {
        if (code & (1 << bit)) {
            strcat(text, " ");
            strcat(text, navigator_names[bit]);
        }
    }
}
#endif

#ifdef FULLSCREEN_PROBE
#define PROBE(step) FrmCustomAlert(1002, step, "", "")
#else
#define PROBE(step)
#endif

static UInt16 rgb(int red, int green, int blue) {
    UInt16 value = (UInt16)(((red >> 3) << 11) | ((green >> 2) << 5) | (blue >> 3));
    if (display.big_endian) {
        value = (UInt16)((value >> 8) | (value << 8));
    }
    return value;
}

static void fill_rectangle(int left, int top, int width, int height, UInt16 colour) {
    if (left < 0) {
        width += left;
        left = 0;
    }
    if (top < 0) {
        height += top;
        top = 0;
    }
    if (left + width > display.width) {
        width = display.width - left;
    }
    if (top + height > display.height) {
        height = display.height - top;
    }
    for (int y = top; y < top + height; y++) {
        UInt16 *row = display.pixels + y * display.stride + left;
        for (int x = 0; x < width; x++) {
            row[x] = colour;
        }
    }
}

static void draw_background(void) {
    UInt8 reds[480];
    for (int x = 0; x < display.width && x < 480; x++) {
        reds[x] = (UInt8)(x * 255 / display.width);
    }
    for (int y = 0; y < display.height; y++) {
        UInt16 *row = display.pixels + y * display.stride;
        int green = y * 255 / display.height;
        int band = y / 20 + (int)(frames / 4);
        for (int x = 0; x < display.width && x < 480; x++) {
            int blue = ((x / 20 + band) & 1) ? 160 : 64;
            row[x] = rgb(reds[x], green, blue);
        }
    }
}

static void append_number(char *text, long value) {
    char digits[12];
    int count = 0;
    int negative = value < 0;
    unsigned long magnitude = negative ? (unsigned long)-value : (unsigned long)value;
    do {
        digits[count++] = (char)('0' + magnitude % 10);
        magnitude /= 10;
    } while (magnitude);
    text += strlen(text);
    if (negative) {
        *text++ = '-';
    }
    while (count) {
        *text++ = digits[--count];
    }
    *text = 0;
}

static void append_hex(char *text, UInt32 value) {
    text += strlen(text);
    for (int shift = 28; shift >= 0; shift -= 4) {
        *text++ = "0123456789ABCDEF"[(value >> shift) & 0xF];
    }
    *text = 0;
}

static void draw_text(const char *text, int line) {
    WinDrawChars(text, (Int16)strlen(text), 4, (Coord)(4 + line * 12));
}

static void draw_frame(void) {
    draw_background();
    fill_rectangle(display.width - EXIT_BUTTON_SIZE, 0, EXIT_BUTTON_SIZE, EXIT_BUTTON_SIZE, rgb(200, 0, 0));
    fill_rectangle(display.width - EXIT_BUTTON_SIZE + 8, 8, EXIT_BUTTON_SIZE - 16, EXIT_BUTTON_SIZE - 16,
                   rgb(255, 255, 255));
    fill_rectangle(cursor_x - CURSOR_SIZE / 2, cursor_y - CURSOR_SIZE / 2, CURSOR_SIZE, CURSOR_SIZE,
                   rgb(255, 255, 0));
    if (pen_x >= 0) {
        fill_rectangle(pen_x - 3, pen_y - 3, 7, 7, rgb(0, 0, 0));
    }
    char text[64];
    strcpy(text, "grimpalm ");
    append_number(text, display.width);
    strcat(text, "x");
    append_number(text, display.height);
    strcat(text, " stride ");
    append_number(text, display.stride);
    strcat(text, display.big_endian ? " BE" : " LE");
    draw_text(text, 0);
    strcpy(text, "ROM ");
    append_hex(text, rom_version);
    strcat(text, " PINS ");
    append_hex(text, pins_version);
    draw_text(text, 1);
    strcpy(text, "key ");
    append_hex(text, (UInt32)last_key);
    strcat(text, " code ");
    append_hex(text, (UInt32)last_key_code);
    draw_text(text, 2);
    strcpy(text, "pen ");
    append_number(text, pen_x);
    strcat(text, ",");
    append_number(text, pen_y);
    draw_text(text, 3);
#ifdef FULLSCREEN_POINTER_TABLE
    strcpy(text, "held");
    append_navigator(text, (UInt16)last_key_code);
    draw_text(text, 4);
#endif
}

static void open_full_screen(void) {
    UInt32 depth = 16;
    PROBE("WinScreenMode");
    WinScreenMode(winScreenModeSet, 0, 0, &depth, 0);
    PROBE("FtrGet pins");
    if (FtrGet(pinCreator, pinFtrAPIVersion, &pins_version)) {
        pins_version = 0;
    }
    PROBE("FrmNewForm");
    form = FrmNewForm(FORM_ID, "", 0, 0, 160, 160, false, 0, 0, 0);
    if (form) {
        FrmSetActiveForm(form);
        if (pins_version) {
            PROBE("WinSetConstraintsSize");
            WinSetConstraintsSize(FrmGetWindowHandle(form), 160, 240, pinMaxConstraintSize, 160, 160,
                                  pinMaxConstraintSize);
            PROBE("FrmSetDIAPolicyAttr");
            FrmSetDIAPolicyAttr(form, frmDIAPolicyCustom);
            PROBE("PINSetInputTriggerState");
            PINSetInputTriggerState(pinInputTriggerDisabled);
            PROBE("PINSetInputAreaState");
            PINSetInputAreaState(pinInputAreaClosed);
            if (pins_version >= pinAPIVersion1_1) {
                StatHide();
            }
        }
    }
}

static void find_screen(void) {
    Coord extent_x = 160;
    Coord extent_y = 160;
    PROBE("WinGetDisplayExtent");
    WinGetDisplayExtent(&extent_x, &extent_y);
    if (form) {
        RectangleType bounds = {{0, 0}, {extent_x, extent_y}};
        WinSetBounds(FrmGetWindowHandle(form), &bounds);
        PROBE("FrmDrawForm");
        FrmDrawForm(form);
    }
    PROBE("WinGetBitmap");
    BitmapType *bitmap = WinGetBitmap(WinGetDisplayWindow());
    Coord width = 0;
    Coord height = 0;
    UInt16 row_bytes = 0;
    BmpGetDimensions(bitmap, &width, &height, &row_bytes);
    UInt32 density = kDensityLow;
    UInt32 format = pixelFormat565LE;
    PROBE("WinScreenGetAttribute");
    WinScreenGetAttribute(winScreenDensity, &density);
    WinScreenGetAttribute(winScreenPixelFormat, &format);
    PROBE("BmpGetBits");
    display.pixels = BmpGetBits(bitmap);
    display.scale = density >= kDensityDouble ? 2 : 1;
    display.width = extent_x * display.scale < width ? extent_x * display.scale : width;
    display.height = extent_y * display.scale < height ? extent_y * display.scale : height;
    display.stride = row_bytes / 2;
    display.big_endian = format == pixelFormat565;
    if (cursor_x == 0) {
        cursor_x = display.width / 2;
        cursor_y = display.height / 2;
    }
}

static void close_full_screen(void) {
    if (pins_version) {
        if (pins_version >= pinAPIVersion1_1) {
            StatShow();
        }
        PINSetInputTriggerState(pinInputTriggerEnabled);
        PINSetInputAreaState(pinInputAreaUser);
    }
    FrmCloseAllForms();
    WinScreenMode(winScreenModeSetToDefaults, 0, 0, 0, 0);
}

static void move_cursor(int dx, int dy) {
    cursor_x += dx;
    cursor_y += dy;
    if (cursor_x < 0) {
        cursor_x = 0;
    }
    if (cursor_y < 0) {
        cursor_y = 0;
    }
    if (cursor_x >= display.width) {
        cursor_x = display.width - 1;
    }
    if (cursor_y >= display.height) {
        cursor_y = display.height - 1;
    }
}

static int handle_key(const EventType *event) {
    WChar character = event->data.keyDown.chr;
    UInt16 code = event->data.keyDown.keyCode;
    last_key = character;
    last_key_code = code;
    if (character == vchrPageUp || character == vchrRockerUp) {
        move_cursor(0, -CURSOR_STEP);
        return 1;
    }
    if (character == vchrPageDown || character == vchrRockerDown) {
        move_cursor(0, CURSOR_STEP);
        return 1;
    }
    if (character == vchrRockerLeft) {
        move_cursor(-CURSOR_STEP, 0);
        return 1;
    }
    if (character == vchrRockerRight) {
        move_cursor(CURSOR_STEP, 0);
        return 1;
    }
    if (character == vchrNavChange) {
        if ((code & navChangeLeft) && (code & navBitLeft)) {
            move_cursor(-CURSOR_STEP, 0);
        }
        if ((code & navChangeRight) && (code & navBitRight)) {
            move_cursor(CURSOR_STEP, 0);
        }
        if ((code & navChangeSelect) && (code & navBitSelect)) {
            cursor_x = display.width / 2;
            cursor_y = display.height / 2;
        }
        return 1;
    }
    if (character == vchrRockerCenter) {
        cursor_x = display.width / 2;
        cursor_y = display.height / 2;
        return 1;
    }
    return 0;
}

static void quit(void) {
    EventType event;
    memset(&event, 0, sizeof(event));
    event.eType = appStopEvent;
    EvtAddEventToQueue(&event);
}

static void handle_pen(const EventType *event) {
    pen_x = event->screenX * display.scale;
    pen_y = event->screenY * display.scale;
    if (event->eType == penDownEvent && pen_x >= display.width - EXIT_BUTTON_SIZE && pen_y < EXIT_BUTTON_SIZE) {
        quit();
    }
}

static void run(void) {
    EventType event;
    UInt32 last_frame = TimGetTicks();
    for (;;) {
        EvtGetEvent(&event, FRAME_TICKS);
        if (event.eType == appStopEvent) {
            return;
        }
        int handled = 0;
        if (event.eType == keyDownEvent) {
            handled = handle_key(&event);
        } else if ((event.eType == penDownEvent || event.eType == penMoveEvent) &&
                   event.screenY * display.scale < display.height) {
            handle_pen(&event);
            handled = 1;
        }
        if (event.eType == winExitEvent && form && EvtGetPointer(&event, 2) == FrmGetWindowHandle(form)) {
            active = 0;
        }
        if (event.eType == winEnterEvent && form && EvtGetPointer(&event, 0) == FrmGetWindowHandle(form)) {
            active = 1;
            find_screen();
        }
        if (!handled && !SysHandleEvent(&event) && event.eType == winDisplayChangedEvent) {
            find_screen();
        }
        UInt32 now = TimGetTicks();
        if (active && now - last_frame >= FRAME_TICKS) {
            last_frame = now;
            frames++;
            draw_frame();
        }
    }
}

UInt32 PilotMain(UInt16 command, MemPtr commandParameters, UInt16 launchFlags) {
    (void)commandParameters;
    (void)launchFlags;
    if (command != sysAppLaunchCmdNormalLaunch) {
        return 0;
    }
    FtrGet(sysFtrCreator, sysFtrNumROMVersion, &rom_version);
    open_full_screen();
    find_screen();
    PROBE("first frame");
    draw_frame();
    PROBE("event loop");
    run();
    close_full_screen();
    return 0;
}
