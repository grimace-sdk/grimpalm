#ifndef PALM_DATA_H
#define PALM_DATA_H

#include "palm/types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define dmErrorClass 0x0200

MemHandle DmGetResource(DmResType type, DmResID resID);
MemHandle DmGet1Resource(DmResType type, DmResID resID);
Err DmReleaseResource(MemHandle resourceH);
Err DmWrite(void *recordP, UInt32 offset, const void *srcP, UInt32 bytes);
Err DmSet(void *recordP, UInt32 offset, UInt32 bytes, UInt8 value);

#ifdef __cplusplus
}
#endif

#endif
