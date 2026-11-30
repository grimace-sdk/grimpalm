#include <PalmOS.h>
#include <grimpalm/call.h>
#include <string.h>

#define TEST_SIZE 102400
#define TEST_FEATURE 0x7001
#define EVICTION_BYTES 131072
#define ANSWER 42

typedef int answer_function(void);

static const UInt32 answer_code[2] = {0xE3A00000u | ANSWER, 0xE12FFF1Eu};
static const UInt8 *eviction_source;
static UInt32 eviction_size;

static void append(char *line, const char *text, int capacity) {
    size_t length = strlen(line);
    size_t count = strlen(text);
    if (length + count >= (size_t)capacity) {
        count = (size_t)capacity - 1 - length;
    }
    memcpy(line + length, text, count);
    line[length + count] = 0;
}

static void append_hex(char *line, UInt32 value, int capacity) {
    char digits[9];
    for (int index = 0; index < 8; index++) {
        digits[index] = "0123456789ABCDEF"[(value >> ((7 - index) * 4)) & 0xF];
    }
    digits[8] = 0;
    append(line, digits, capacity);
}

static UInt32 evict_data_cache(void) {
    UInt32 sum = 0;
    for (UInt32 offset = 0; offset + 4 <= eviction_size; offset += 32) {
        sum += *(const volatile UInt32 *)(eviction_source + offset);
    }
    return sum;
}

static int run_answer(void *block) {
    volatile UInt32 sum = evict_data_cache();
    (void)sum;
    answer_function *function = (answer_function *)block;
    return function();
}

static void report(const char *test, const char *outcome, UInt32 value) {
    char line[64] = "";
    append(line, outcome, sizeof(line));
    append(line, " ", sizeof(line));
    append_hex(line, value, sizeof(line));
    FrmCustomAlert(grimpalmMessageAlert, test, ": ", line);
}

static void report_run(const char *test, void *block) {
    if (!block) {
        report(test, "failed", 0);
        return;
    }
    int answer = run_answer(block);
    report(test, answer == ANSWER ? "ran, address" : "wrong answer, address", (UInt32)block);
}

static void test_heap(void) {
    UInt32 free_bytes = 0;
    UInt32 largest = 0;
    MemHeapFreeBytes(0, &free_bytes, &largest);
    char line[64] = "free ";
    append_hex(line, free_bytes, sizeof(line));
    append(line, " largest ", sizeof(line));
    append_hex(line, largest, sizeof(line));
    FrmCustomAlert(grimpalmMessageAlert, "Dynamic heap", ": ", line);
}

static BitmapType *test_bitmap(void) {
    UInt16 error = 0;
    BitmapType *bitmap = BmpCreate(320, 480, 16, 0, &error);
    if (!bitmap) {
        report("BmpCreate 320x480x16", "failed, error", error);
        return 0;
    }
    eviction_source = BmpGetBits(bitmap);
    eviction_size = EVICTION_BYTES;
    report("BmpCreate 320x480x16", "bits at", (UInt32)eviction_source);
    return bitmap;
}

static void test_feature(UInt32 creator) {
    void *block = 0;
    FtrPtrFree(creator, TEST_FEATURE);
    Err error = FtrPtrNew(creator, TEST_FEATURE, TEST_SIZE, &block);
    if (error || !block) {
        report("FtrPtrNew 100 KB", "failed, error", error);
        return;
    }
    error = DmWrite(block, TEST_SIZE - sizeof(answer_code), answer_code, sizeof(answer_code));
    if (error) {
        report("FtrPtrNew 100 KB", "DmWrite failed, error", error);
    } else {
        report_run("FtrPtrNew 100 KB", (UInt8 *)block + TEST_SIZE - sizeof(answer_code));
    }
    FtrPtrFree(creator, TEST_FEATURE);
}

static void test_pointer(void) {
    UInt8 *block = MemPtrNew(TEST_SIZE);
    if (!block) {
        report("MemPtrNew 100 KB", "failed", 0);
        return;
    }
    memcpy(block + TEST_SIZE - sizeof(answer_code), answer_code, sizeof(answer_code));
    report_run("MemPtrNew 100 KB", block + TEST_SIZE - sizeof(answer_code));
    MemPtrFree(block);
}

static void test_chunk(void) {
    UInt8 *block = MemChunkNew(0, TEST_SIZE, memNewChunkFlagNonMovable | memNewChunkFlagAllowLarge |
                                                 (grimpalm_memory_owner() & 0x0F));
    if (!block) {
        report("MemChunkNew 100 KB", "failed", 0);
        return;
    }
    memcpy(block + TEST_SIZE - sizeof(answer_code), answer_code, sizeof(answer_code));
    report_run("MemChunkNew 100 KB", block + TEST_SIZE - sizeof(answer_code));
    MemPtrFree(block);
}

UInt32 PilotMain(UInt16 command, MemPtr commandParameters, UInt16 launchFlags) {
    (void)commandParameters;
    (void)launchFlags;
    if (command != sysAppLaunchCmdNormalLaunch) {
        return 0;
    }
    char location[32] = "";
    append_hex(location, grimpalm_code_location(), sizeof(location));
    FrmCustomAlert(grimpalmMessageAlert, "Code location", ": ", location);
    test_heap();
    BitmapType *bitmap = test_bitmap();
    test_feature(PALM_CODE('G', 'P', 'm', 'm'));
    test_chunk();
    test_pointer();
    test_heap();
    if (bitmap) {
        BmpDelete(bitmap);
    }
    FrmCustomAlert(grimpalmMessageAlert, "Done", "", "");
    return 0;
}
