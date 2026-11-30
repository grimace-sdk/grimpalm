#include <PalmOS.h>
#include <stdlib.h>
#include <string.h>

#define FORM_ID 1000
#define CURSOR_SIZE 16
#define CURSOR_STEP 8
#define EXIT_BUTTON_SIZE 40
#define FRAME_TICKS 3
#define MAXIMUM_WIDTH 480
#define TEXT_LINES 7
#define TEXT_LENGTH 40
#define GLYPH_SCALE 2
#define GLYPH_WIDTH 3
#define GLYPH_HEIGHT 5
#define GLYPH_ADVANCE ((GLYPH_WIDTH + 1) * GLYPH_SCALE)
#define LINE_HEIGHT ((GLYPH_HEIGHT + 2) * GLYPH_SCALE)
#define TEXT_LEFT 4
#define TEXT_TOP 4

#ifdef FULLSCREEN_PROBE
#define PROBE(step) FrmCustomAlert(1002, step, "", "")
#else
#define PROBE(step)
#endif

typedef struct screen {
    UInt16 *pixels;
    int width;
    int height;
    int stride;
    int scale;
    int big_endian;
    Coord extent_x;
    Coord extent_y;
} screen;

typedef struct glyph {
    char character;
    UInt16 rows;
} glyph;

static const glyph glyphs[] = {
    {'0', 0x7B6F}, {'1', 0x2C97}, {'2', 0x73E7}, {'3', 0x73CF}, {'4', 0x5BC9}, {'5', 0x79CF}, {'6', 0x79EF},
    {'7', 0x7249}, {'8', 0x7BEF}, {'9', 0x7BCF}, {'A', 0x2BED}, {'B', 0x6BAE}, {'C', 0x3923}, {'D', 0x6B6E},
    {'E', 0x79A7}, {'F', 0x79A4}, {'G', 0x396B}, {'H', 0x5BED}, {'I', 0x7497}, {'J', 0x126A}, {'K', 0x5BAD},
    {'L', 0x4927}, {'M', 0x5FED}, {'N', 0x6B6D}, {'O', 0x2B6A}, {'P', 0x6BA4}, {'Q', 0x2B73}, {'R', 0x6BAD},
    {'S', 0x388E}, {'T', 0x7492}, {'U', 0x5B6F}, {'V', 0x5B6A}, {'W', 0x5BFD}, {'X', 0x5AAD}, {'Y', 0x5A92},
    {'Z', 0x72A7}, {'-', 0x01C0}, {',', 0x0014}, {'.', 0x0002}, {':', 0x0410}, {'=', 0x0E38}, {'/', 0x12A4},
};

#ifdef FULLSCREEN_POINTER_TABLE
static const char *const navigator_names[] = {"up", "down", "left", "right", "select"};
#endif

static screen display;
static FormType *form;
static UInt32 pins_version;
static UInt32 input_area_flags;
static UInt32 rom_version;
static int has_pins;
static int has_palmone_pins;
static int has_status_library;
static UInt16 pin_library;
static UInt16 status_library;
static Boolean pin_library_loaded;
static Boolean status_library_loaded;
static Err last_status_error;
static int cursor_x;
static int cursor_y;
static int pen_x = -1;
static int pen_y = -1;
static int last_key;
static int last_key_code;
static UInt32 frames;
static int active = 1;
static Err last_area_error;
static Err last_trigger_error;
static int requested_area_state = -1;
static char text[TEXT_LINES][TEXT_LENGTH];
static UInt16 glyph_rows[128];

static UInt16 rgb(int red, int green, int blue) {
    UInt16 value = (UInt16)(((red >> 3) << 11) | ((green >> 2) << 5) | (blue >> 3));
    if (display.big_endian) {
        value = (UInt16)((value >> 8) | (value << 8));
    }
    return value;
}

static void prepare_font(void) {
    for (unsigned index = 0; index < sizeof(glyphs) / sizeof(glyphs[0]); index++) {
        glyph_rows[(int)glyphs[index].character] = glyphs[index].rows;
    }
}

static void append(char *line, const char *addition) {
    size_t length = strlen(line);
    size_t room = TEXT_LENGTH - 1 - length;
    size_t count = strlen(addition);
    if (count > room) {
        count = room;
    }
    memcpy(line + length, addition, count);
    line[length + count] = 0;
}

static void append_number(char *line, long value) {
    char digits[12];
    char number[14];
    int count = 0;
    int position = 0;
    unsigned long magnitude = value < 0 ? (unsigned long)-value : (unsigned long)value;
    do {
        digits[count++] = (char)('0' + magnitude % 10);
        magnitude /= 10;
    } while (magnitude);
    if (value < 0) {
        number[position++] = '-';
    }
    while (count) {
        number[position++] = digits[--count];
    }
    number[position] = 0;
    append(line, number);
}

static void append_hex(char *line, UInt32 value, int digits) {
    char number[9];
    for (int index = 0; index < digits; index++) {
        number[index] = "0123456789ABCDEF"[(value >> ((digits - 1 - index) * 4)) & 0xF];
    }
    number[digits] = 0;
    append(line, number);
}

static void compose_text(void) {
    for (int line = 0; line < TEXT_LINES; line++) {
        text[line][0] = 0;
    }
    append(text[0], "GRIMPALM ");
    append_number(text[0], display.width);
    append(text[0], "X");
    append_number(text[0], display.height);
    append(text[0], display.big_endian ? " BE" : " LE");
    append(text[1], "ROM ");
    append_hex(text[1], rom_version, 8);
    append(text[1], " PINS ");
    append_hex(text[1], pins_version, 8);
    append(text[2], "AREA FLAGS ");
    append_hex(text[2], input_area_flags, 2);
    append(text[2], " EXTENT ");
    append_number(text[2], display.extent_x);
    append(text[2], "X");
    append_number(text[2], display.extent_y);
    append(text[3], "AREA ");
    if (has_palmone_pins) {
        append(text[3], "PALMONE ");
        append_number(text[3], PinGetInputAreaState(pin_library));
        append(text[3], " SET ");
        append_number(text[3], requested_area_state);
        append(text[3], " ERR ");
        append_hex(text[3], last_area_error, 4);
        append(text[3], has_status_library ? " BAR " : " NOBAR ");
        append_hex(text[3], last_status_error, 4);
    } else if (has_pins) {
        append(text[3], "PINS ");
        append_number(text[3], PINGetInputAreaState());
        append(text[3], " TRIGGER ");
        append_number(text[3], PINGetInputTriggerState());
        append(text[3], " SET ");
        append_number(text[3], requested_area_state);
        append(text[3], " ERR ");
        append_hex(text[3], last_area_error, 4);
        append(text[3], "/");
        append_hex(text[3], last_trigger_error, 4);
    } else {
        append(text[3], "NONE");
    }
    append(text[4], "KEY ");
    append_hex(text[4], (UInt32)last_key, 4);
    append(text[4], " CODE ");
    append_hex(text[4], (UInt32)last_key_code, 4);
    append(text[5], "PEN ");
    append_number(text[5], pen_x);
    append(text[5], ",");
    append_number(text[5], pen_y);
#ifdef FULLSCREEN_POINTER_TABLE
    append(text[6], "HELD");
    for (int bit = 0; bit < 5; bit++) {
        if (last_key_code & (1 << bit)) {
            append(text[6], " ");
            append(text[6], navigator_names[bit]);
        }
    }
#else
    append(text[6], "SELECT: INPUT AREA");
#endif
}

static void fill_span(UInt16 *row, int left, int right, UInt16 colour) {
    if (left < 0) {
        left = 0;
    }
    if (right > display.width) {
        right = display.width;
    }
    for (int x = left; x < right; x++) {
        row[x] = colour;
    }
}

static void draw_text_row(UInt16 *row, int y, UInt16 colour) {
    int line = (y - TEXT_TOP) / LINE_HEIGHT;
    int glyph_y = ((y - TEXT_TOP) % LINE_HEIGHT) / GLYPH_SCALE;
    if (y < TEXT_TOP || line >= TEXT_LINES || glyph_y >= GLYPH_HEIGHT) {
        return;
    }
    const char *characters = text[line];
    for (int index = 0; characters[index]; index++) {
        int character = characters[index];
        if (character >= 'a' && character <= 'z') {
            character -= 'a' - 'A';
        }
        UInt16 bits = character > 0 && character < 128 ? glyph_rows[character] : 0;
        int pattern = (bits >> ((GLYPH_HEIGHT - 1 - glyph_y) * GLYPH_WIDTH)) & 7;
        int left = TEXT_LEFT + index * GLYPH_ADVANCE;
        for (int column = 0; column < GLYPH_WIDTH; column++) {
            if (pattern & (4 >> column)) {
                fill_span(row, left + column * GLYPH_SCALE, left + (column + 1) * GLYPH_SCALE, colour);
            }
        }
    }
}

static void draw_frame(void) {
    UInt16 row[MAXIMUM_WIDTH];
    UInt8 reds[MAXIMUM_WIDTH];
    int width = display.width < MAXIMUM_WIDTH ? display.width : MAXIMUM_WIDTH;
    UInt16 exit_colour = rgb(200, 0, 0);
    UInt16 white = rgb(255, 255, 255);
    UInt16 black = rgb(0, 0, 0);
    UInt16 cursor_colour = rgb(255, 255, 0);
    int text_bottom = TEXT_TOP + TEXT_LINES * LINE_HEIGHT;
    compose_text();
    for (int x = 0; x < width; x++) {
        reds[x] = (UInt8)(x * 255 / width);
    }
    for (int y = 0; y < display.height; y++) {
        int green = y * 255 / display.height;
        int band = y / 20 + (int)(frames / 4);
        for (int x = 0; x < width; x++) {
            int blue = ((x / 20 + band) & 1) ? 160 : 64;
            row[x] = rgb(reds[x], green, blue);
        }
        if (y < text_bottom) {
            fill_span(row, 0, width - EXIT_BUTTON_SIZE, black);
            draw_text_row(row, y, white);
        }
        if (y < EXIT_BUTTON_SIZE) {
            fill_span(row, width - EXIT_BUTTON_SIZE, width, exit_colour);
            if (y >= 8 && y < EXIT_BUTTON_SIZE - 8) {
                fill_span(row, width - EXIT_BUTTON_SIZE + 8, width - 8, white);
            }
        }
        if (y >= cursor_y - CURSOR_SIZE / 2 && y < cursor_y + CURSOR_SIZE / 2) {
            fill_span(row, cursor_x - CURSOR_SIZE / 2, cursor_x + CURSOR_SIZE / 2, cursor_colour);
        }
        if (pen_x >= 0 && y >= pen_y - 3 && y <= pen_y + 3) {
            fill_span(row, pen_x - 3, pen_x + 4, black);
        }
        memcpy(display.pixels + y * display.stride, row, (size_t)width * 2);
    }
}

static void set_palmone_input_area(int closed) {
    if (closed) {
        last_area_error = PinSetInputAreaState(pin_library, aiaInputAreaHide);
        requested_area_state = aiaInputAreaHide;
        if (has_status_library) {
            last_status_error = StatLibHide(status_library);
        }
    } else {
        if (has_status_library) {
            last_status_error = StatLibShow(status_library);
        }
        last_area_error = PinSetInputAreaState(pin_library, aiaInputAreaShow);
        requested_area_state = aiaInputAreaShow;
    }
}

static void open_palmone_libraries(void) {
    UInt32 version = 0;
    if (FtrGet(pinLibCreator, pinFtrNumVersion, &version) == errNone) {
        last_area_error = PalmOneLibraryOpen(pinLibName, pinLibCreator, &pin_library, &pin_library_loaded);
        has_palmone_pins = last_area_error == errNone;
    }
    if (has_palmone_pins && FtrGet(statLibCreator, statFtrNumVersion, &version) == errNone) {
        last_status_error = PalmOneLibraryOpen(statLibName, statLibCreator, &status_library, &status_library_loaded);
        has_status_library = last_status_error == errNone;
    }
}

static void close_palmone_libraries(void) {
    if (has_status_library) {
        StatLibClose(status_library);
        if (status_library_loaded) {
            SysLibRemove(status_library);
        }
    }
    if (has_palmone_pins) {
        PinLibClose(pin_library);
        if (pin_library_loaded) {
            SysLibRemove(pin_library);
        }
    }
}

static void set_input_area(UInt16 state) {
    if (has_palmone_pins) {
        set_palmone_input_area(state == pinInputAreaClosed);
        return;
    }
    if (!has_pins || !form) {
        return;
    }
    FrmSetActiveForm(form);
    last_trigger_error = PINSetInputTriggerState(pinInputTriggerEnabled);
    PROBE("PINSetInputAreaState");
    last_area_error = PINSetInputAreaState(state);
    requested_area_state = state;
}

static void open_full_screen(void) {
    UInt32 depth = 16;
    PROBE("WinScreenMode");
    WinScreenMode(winScreenModeSet, 0, 0, &depth, 0);
    PROBE("FtrGet pins");
    has_pins = FtrGet(pinCreator, pinFtrAPIVersion, &pins_version) == errNone && pins_version != 0;
    if (FtrGet(sysFtrCreator, sysFtrNumInputAreaFlags, &input_area_flags)) {
        input_area_flags = 0;
    }
#ifdef FULLSCREEN_NO_INPUT_AREA_CALLS
    has_pins = 0;
#else
    if (!has_pins) {
        PROBE("palmOne libraries");
        open_palmone_libraries();
    }
#endif
    PROBE("FrmNewForm");
    form = FrmNewForm(FORM_ID, "", 0, 0, 160, 160, false, 0, 0, 0);
    if (!form) {
        return;
    }
    FrmSetActiveForm(form);
    if (has_pins) {
        PROBE("WinSetConstraintsSize");
        WinSetConstraintsSize(FrmGetWindowHandle(form), 160, 240, pinMaxConstraintSize, 160, 160,
                              pinMaxConstraintSize);
        PROBE("FrmSetDIAPolicyAttr");
        FrmSetDIAPolicyAttr(form, frmDIAPolicyCustom);
    }
    PROBE("FrmDrawForm");
    FrmDrawForm(form);
    set_input_area(pinInputAreaClosed);
    if (has_pins && pins_version >= pinAPIVersion1_1) {
        StatHide();
    }
}

static void find_screen(void) {
    Coord extent_x = 160;
    Coord extent_y = 160;
    PROBE("WinGetDisplayExtent");
    WinGetDisplayExtent(&extent_x, &extent_y);
    display.extent_x = extent_x;
    display.extent_y = extent_y;
    if (form) {
        RectangleType bounds = {{0, 0}, {extent_x, extent_y}};
        WinSetBounds(FrmGetWindowHandle(form), &bounds);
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
    if (cursor_x == 0 || cursor_x >= display.width || cursor_y >= display.height) {
        cursor_x = display.width / 2;
        cursor_y = display.height / 2;
    }
}

static int display_changed(void) {
    Coord extent_x = 0;
    Coord extent_y = 0;
    WinGetDisplayExtent(&extent_x, &extent_y);
    return extent_x != display.extent_x || extent_y != display.extent_y;
}

static void close_full_screen(void) {
    if (has_palmone_pins) {
        set_palmone_input_area(0);
        close_palmone_libraries();
    }
    if (has_pins) {
        if (pins_version >= pinAPIVersion1_1) {
            StatShow();
        }
        PINSetInputTriggerState(pinInputTriggerEnabled);
        PINSetInputAreaState(pins_version >= pinAPIVersion1_1 ? pinInputAreaUser : pinInputAreaOpen);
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

static void toggle_input_area(void) {
    if (has_palmone_pins) {
        UInt16 state = PinGetInputAreaState(pin_library);
        set_palmone_input_area(state == aiaInputAreaShow || state == aiaInputAreaLegacyMode);
        return;
    }
    if (has_pins) {
        set_input_area(PINGetInputAreaState() == pinInputAreaOpen ? pinInputAreaClosed : pinInputAreaOpen);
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
            toggle_input_area();
        }
        return 1;
    }
    if (character == vchrRockerCenter) {
        toggle_input_area();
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

static int is_form_window(const EventType *event, unsigned datum) {
    return form && EvtGetPointer(event, datum) == FrmGetWindowHandle(form);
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
        if (event.eType == winExitEvent && is_form_window(&event, 2)) {
            active = 0;
        }
        if (event.eType == winEnterEvent && is_form_window(&event, 0)) {
            active = 1;
            if (has_pins) {
                last_trigger_error = PINSetInputTriggerState(pinInputTriggerEnabled);
            }
            find_screen();
        }
        if (!handled) {
            SysHandleEvent(&event);
        }
        UInt32 now = TimGetTicks();
        if (active && now - last_frame >= FRAME_TICKS) {
            last_frame = now;
            frames++;
            if (display_changed()) {
                find_screen();
            }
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
    prepare_font();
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
