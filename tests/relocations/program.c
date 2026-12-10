#include <PalmOS.h>
#include <stdlib.h>
#include <string.h>

typedef struct entry {
    const char *name;
    int *counter;
    void (*action)(void);
} entry;

static int first_counter;
int second_counter = 5;
static int table[4] = {1, 2, 3, 4};

static void first_action(void) {
    first_counter++;
}

static void second_action(void) {
    second_counter++;
}

static const char *const names[] = {"zero", "one", "two"};
static const entry constant_entries[] = {
    {"first", &first_counter, first_action},
    {"second", &second_counter, second_action},
};
entry mutable_entries[] = {
    {"third", &first_counter, second_action},
};
int *table_end = &table[4];
const char *greeting = "hello";
static const int *const constant_table = table;

static const UInt8 filler[12000] = {1, 2, 3};

volatile UInt32 sink;

UInt32 PilotMain(UInt16 command, MemPtr commandParameters, UInt16 launchFlags) {
    (void)commandParameters;
    (void)launchFlags;
    const entry *chosen = &constant_entries[command & 1];
    chosen->action();
    mutable_entries[0].action();
    UInt8 *buffer = malloc(338 + command);
    memset(buffer, 0x5a, 338 + command);
    sink = buffer[command];
    free(buffer);
    sink += filler[command] + (UInt32)names[command % 3] + (UInt32)greeting + (UInt32)table_end + (UInt32)constant_table[1];
    return (UInt32)*chosen->counter + (UInt32)mutable_entries[0].name[0];
}
