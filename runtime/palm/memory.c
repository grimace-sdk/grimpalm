#include "PalmOS.h"
#include "grimpalm/call.h"
#include "traps.h"

MemPtr MemPtrNew(UInt32 size) {
    grimpalm_arguments arguments = {0};
    grimpalm_push32(&arguments, size);
    return grimpalm_trap_pointer(sysTrapMemPtrNew, &arguments);
}

MemPtr MemChunkNew(UInt16 heapID, UInt32 size, UInt16 attributes) {
    grimpalm_arguments arguments = {0};
    grimpalm_push16(&arguments, heapID);
    grimpalm_push32(&arguments, size);
    grimpalm_push16(&arguments, attributes);
    return grimpalm_trap_pointer(sysTrapMemChunkNew, &arguments);
}

Err MemChunkFree(MemPtr chunk) {
    grimpalm_arguments arguments = {0};
    grimpalm_push_pointer(&arguments, chunk);
    return (Err)grimpalm_trap(sysTrapMemChunkFree, &arguments);
}

UInt32 MemPtrSize(MemPtr pointer) {
    grimpalm_arguments arguments = {0};
    grimpalm_push_pointer(&arguments, pointer);
    return grimpalm_trap(sysTrapMemPtrSize, &arguments);
}

Err MemPtrResize(MemPtr pointer, UInt32 newSize) {
    grimpalm_arguments arguments = {0};
    grimpalm_push_pointer(&arguments, pointer);
    grimpalm_push32(&arguments, newSize);
    return (Err)grimpalm_trap(sysTrapMemPtrResize, &arguments);
}

UInt16 MemPtrOwner(MemPtr pointer) {
    grimpalm_arguments arguments = {0};
    grimpalm_push_pointer(&arguments, pointer);
    return (UInt16)grimpalm_trap(sysTrapMemPtrOwner, &arguments);
}

MemHandle MemHandleNew(UInt32 size) {
    grimpalm_arguments arguments = {0};
    grimpalm_push32(&arguments, size);
    return (MemHandle)grimpalm_trap_pointer(sysTrapMemHandleNew, &arguments);
}

Err MemHandleFree(MemHandle handle) {
    grimpalm_arguments arguments = {0};
    grimpalm_push_pointer(&arguments, handle);
    return (Err)grimpalm_trap(sysTrapMemHandleFree, &arguments);
}

MemPtr MemHandleLock(MemHandle handle) {
    grimpalm_arguments arguments = {0};
    grimpalm_push_pointer(&arguments, handle);
    return grimpalm_trap_pointer(sysTrapMemHandleLock, &arguments);
}

Err MemHandleUnlock(MemHandle handle) {
    grimpalm_arguments arguments = {0};
    grimpalm_push_pointer(&arguments, handle);
    return (Err)grimpalm_trap(sysTrapMemHandleUnlock, &arguments);
}

UInt32 MemHandleSize(MemHandle handle) {
    grimpalm_arguments arguments = {0};
    grimpalm_push_pointer(&arguments, handle);
    return grimpalm_trap(sysTrapMemHandleSize, &arguments);
}

Err MemMove(void *destination, const void *source, Int32 numBytes) {
    grimpalm_arguments arguments = {0};
    grimpalm_push_pointer(&arguments, destination);
    grimpalm_push_pointer(&arguments, source);
    grimpalm_push32(&arguments, (UInt32)numBytes);
    return (Err)grimpalm_trap(sysTrapMemMove, &arguments);
}

Err MemSet(void *destination, Int32 numBytes, UInt8 value) {
    grimpalm_arguments arguments = {0};
    grimpalm_push_pointer(&arguments, destination);
    grimpalm_push32(&arguments, (UInt32)numBytes);
    grimpalm_push8(&arguments, value);
    return (Err)grimpalm_trap(sysTrapMemSet, &arguments);
}

Err MemHeapFreeBytes(UInt16 heapID, UInt32 *freeP, UInt32 *maxP) {
    UInt8 free_bytes[4] = {0};
    UInt8 largest[4] = {0};
    grimpalm_arguments arguments = {0};
    grimpalm_push16(&arguments, heapID);
    grimpalm_push_pointer(&arguments, free_bytes);
    grimpalm_push_pointer(&arguments, largest);
    Err error = (Err)grimpalm_trap(sysTrapMemHeapFreeBytes, &arguments);
    if (freeP) {
        *freeP = grimpalm_read32(free_bytes);
    }
    if (maxP) {
        *maxP = grimpalm_read32(largest);
    }
    return error;
}

MemHandle DmGetResource(DmResType type, DmResID resID) {
    grimpalm_arguments arguments = {0};
    grimpalm_push32(&arguments, type);
    grimpalm_push16(&arguments, resID);
    return (MemHandle)grimpalm_trap_pointer(sysTrapDmGetResource, &arguments);
}

MemHandle DmGet1Resource(DmResType type, DmResID resID) {
    grimpalm_arguments arguments = {0};
    grimpalm_push32(&arguments, type);
    grimpalm_push16(&arguments, resID);
    return (MemHandle)grimpalm_trap_pointer(sysTrapDmGet1Resource, &arguments);
}

Err DmReleaseResource(MemHandle resourceH) {
    grimpalm_arguments arguments = {0};
    grimpalm_push_pointer(&arguments, resourceH);
    return (Err)grimpalm_trap(sysTrapDmReleaseResource, &arguments);
}

Err DmWrite(void *recordP, UInt32 offset, const void *srcP, UInt32 bytes) {
    grimpalm_arguments arguments = {0};
    grimpalm_push_pointer(&arguments, recordP);
    grimpalm_push32(&arguments, offset);
    grimpalm_push_pointer(&arguments, srcP);
    grimpalm_push32(&arguments, bytes);
    return (Err)grimpalm_trap(sysTrapDmWrite, &arguments);
}

Err DmSet(void *recordP, UInt32 offset, UInt32 bytes, UInt8 value) {
    grimpalm_arguments arguments = {0};
    grimpalm_push_pointer(&arguments, recordP);
    grimpalm_push32(&arguments, offset);
    grimpalm_push32(&arguments, bytes);
    grimpalm_push8(&arguments, value);
    return (Err)grimpalm_trap(sysTrapDmSet, &arguments);
}
