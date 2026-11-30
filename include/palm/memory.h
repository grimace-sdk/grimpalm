#ifndef PALM_MEMORY_H
#define PALM_MEMORY_H

#include "palm/types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define memErrorClass 0x0100
#define memErrChunkLocked (memErrorClass | 1)
#define memErrNotEnoughSpace (memErrorClass | 2)
#define memErrInvalidParam (memErrorClass | 3)

#define memNewChunkFlagPreLock 0x0100
#define memNewChunkFlagNonMovable 0x0200
#define memNewChunkFlagAtStart 0x0400
#define memNewChunkFlagAtEnd 0x0800
#define memNewChunkFlagAllowLarge 0x1000

MemPtr MemPtrNew(UInt32 size);
MemPtr MemChunkNew(UInt16 heapID, UInt32 size, UInt16 attributes);
Err MemChunkFree(MemPtr chunk);
#define MemPtrFree(pointer) MemChunkFree(pointer)
UInt32 MemPtrSize(MemPtr pointer);
Err MemPtrResize(MemPtr pointer, UInt32 newSize);
UInt16 MemPtrOwner(MemPtr pointer);
MemHandle MemHandleNew(UInt32 size);
Err MemHandleFree(MemHandle handle);
MemPtr MemHandleLock(MemHandle handle);
Err MemHandleUnlock(MemHandle handle);
UInt32 MemHandleSize(MemHandle handle);
Err MemMove(void *destination, const void *source, Int32 numBytes);
Err MemSet(void *destination, Int32 numBytes, UInt8 value);
Err MemHeapFreeBytes(UInt16 heapID, UInt32 *freeP, UInt32 *maxP);

#ifdef __cplusplus
}
#endif

#endif
