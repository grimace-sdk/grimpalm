#ifndef PALMOS_H
#define PALMOS_H

#include "palm/types.h"
#include "palm/system.h"
#include "palm/memory.h"
#include "palm/data.h"
#include "palm/time.h"
#include "palm/event.h"
#include "palm/window.h"
#include "palm/bitmap.h"
#include "palm/form.h"
#include "palm/pins.h"
#include "palm/preferences.h"
#include "palm/sound.h"
#include "palm/palmone.h"

#ifdef __cplusplus
extern "C" {
#endif

UInt32 PilotMain(UInt16 command, MemPtr commandParameters, UInt16 launchFlags);

#ifdef __cplusplus
}
#endif

#endif
