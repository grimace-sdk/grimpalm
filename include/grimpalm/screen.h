#ifndef GRIMPALM_SCREEN_H
#define GRIMPALM_SCREEN_H

#include "palm/types.h"
#include "palm/event.h"

#ifdef __cplusplus
extern "C" {
#endif

#define GRIMPALM_INPUT_AREA_NONE 0
#define GRIMPALM_INPUT_AREA_PINS 1
#define GRIMPALM_INPUT_AREA_PALMONE 2

typedef struct grimpalm_screen {
    UInt16 *pixels;
    int width;
    int height;
    int stride;
    int scale;
    int big_endian;
    Coord extent_x;
    Coord extent_y;
    int input_area_api;
    UInt32 pins_version;
    Err input_area_error;
    Err status_bar_error;
    FormType *form;
    UInt16 pin_library;
    UInt16 status_library;
    Boolean pin_library_loaded;
    Boolean status_library_loaded;
    Boolean status_library_open;
    Boolean stale;
} grimpalm_screen;

int grimpalm_screen_open(grimpalm_screen *screen, UInt16 formID, int closeInputArea);
void grimpalm_screen_refresh(grimpalm_screen *screen);
int grimpalm_screen_changed(grimpalm_screen *screen);
void grimpalm_screen_set_input_area(grimpalm_screen *screen, int open);
int grimpalm_screen_input_area_open(grimpalm_screen *screen);
int grimpalm_screen_handle_event(grimpalm_screen *screen, const EventType *event, int *active);
void grimpalm_screen_close(grimpalm_screen *screen);

#ifdef __cplusplus
}
#endif

#endif
