import argparse
import ctypes
import os
import struct
import sys
import zlib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))

import armres
import prc

from unicorn import (UC_ARCH_ARM, UC_ARCH_M68K, UC_HOOK_CODE, UC_HOOK_INTR, UC_HOOK_MEM_READ, UC_HOOK_MEM_WRITE,
                     UC_MODE_ARM, UC_MODE_BIG_ENDIAN, UC_PROT_ALL, UC_PROT_EXEC, UC_PROT_READ, Uc, UcError)
from unicorn.m68k_const import (UC_CPU_M68K_M68000, UC_M68K_REG_A0, UC_M68K_REG_A7, UC_M68K_REG_D0,
                                UC_M68K_REG_D2, UC_M68K_REG_PC, UC_M68K_REG_SR)
from unicorn.arm_const import (UC_ARM_REG_CPSR, UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1,
                               UC_ARM_REG_R2, UC_ARM_REG_R3, UC_ARM_REG_R9, UC_ARM_REG_SP, UC_CPU_ARM_926)

HOOK_PAGE = 0x00100000
CALL_68K = HOOK_PAGE
FINISHED = HOOK_PAGE + 0x100
EMULATION_STATE = HOOK_PAGE + 0x800
RESOURCES = 0x10000000
RESOURCE_SLOT = 0x10000
DYNAMIC_HEAP = 0x20000000
CHUNK_GUARD = b"\xa5"
DYNAMIC_HEAP_SIZE = 0x01000000
STORAGE_HEAP = 0x30000000
STORAGE_HEAP_SIZE = 0x00400000
FRAMEBUFFER = 0x50000000
STACK_TOP = 0x7F100000
STACK_SIZE = 0x00100000
M68K_STACK_TOP = 0x60010000
M68K_STACK_SIZE = 0x00010000
M68K_FINISHED = 0x60020000
APP_INFO = 0x00200400
APP_OWNER = 3
SYSTEM_STATIC_BASE = 0xC0FFEE00
SCREEN_WIDTH = 320
SCREEN_HEIGHT = 480
WANT_A0 = 0x10000000
FORM = 0x00200000
FORM_WINDOW = 0x00200100
DISPLAY_WINDOW = 0x00200200
SCREEN_BITMAP = 0x00200300
ROM_VERSION = 0x05213000
PINS_VERSION = 0x01000000
APP_STOP_EVENT = 22
NIL_EVENT = 0
PEN_DOWN_EVENT = 1
PEN_UP_EVENT = 2
WIN_ENTER_EVENT = 5
PEN_MOVE_EVENT = 3
KEY_DOWN_EVENT = 4

SYSTEM_USE_ONLY_TRAPS = {
    0xA000, 0xA001, 0xA003, 0xA006, 0xA00F, 0xA010, 0xA011, 0xA012, 0xA015, 0xA017, 0xA01D, 0xA01F,
    0xA02A, 0xA02C, 0xA02E, 0xA034, 0xA03C, 0xA03D, 0xA040, 0xA04D, 0xA08A, 0xA08B, 0xA08D, 0xA08F,
    0xA090, 0xA091, 0xA094, 0xA095, 0xA096, 0xA097, 0xA098, 0xA099, 0xA09A, 0xA09B, 0xA09C, 0xA09D,
    0xA09E, 0xA0A1, 0xA0A2, 0xA0A3, 0xA0A4, 0xA0A5, 0xA0A6, 0xA0AA, 0xA0AE, 0xA0AF, 0xA0B0, 0xA0B1,
    0xA0B2, 0xA0B5, 0xA0B7, 0xA0B9, 0xA0BB, 0xA0BD, 0xA0BE, 0xA0BF, 0xA0C3, 0xA0C4, 0xA0D0, 0xA0DB,
    0xA0DC, 0xA0EB, 0xA0EC, 0xA0ED, 0xA0EE, 0xA0EF, 0xA0F0, 0xA0F1, 0xA0F2, 0xA0F3, 0xA0F4, 0xA0F8,
    0xA11A, 0xA11F, 0xA120, 0xA123, 0xA126, 0xA12A, 0xA12E, 0xA176, 0xA177, 0xA1A6, 0xA1A7, 0xA1A8,
    0xA1AF, 0xA1F9, 0xA1FA, 0xA1FB, 0xA202, 0xA203, 0xA205, 0xA230, 0xA231, 0xA269, 0xA26E, 0xA26F,
    0xA270, 0xA272, 0xA273, 0xA275, 0xA276, 0xA279, 0xA27E, 0xA27F, 0xA293, 0xA2B9, 0xA2BA, 0xA2BB,
    0xA2BC, 0xA2BD, 0xA2BE, 0xA2BF, 0xA2C0, 0xA2C1, 0xA2C2, 0xA2C8, 0xA2C9, 0xA2CA, 0xA2CB, 0xA304,
    0xA307, 0xA310, 0xA325, 0xA329, 0xA32A, 0xA335, 0xA33B, 0xA344, 0xA34B, 0xA359, 0xA365, 0xA37D,
    0xA3A7, 0xA3A8, 0xA438, 0xA439, 0xA43A, 0xA43B, 0xA43C, 0xA43E, 0xA43F, 0xA440, 0xA441, 0xA442,
}
ALLOWED_SYSTEM_USE_ONLY_TRAPS = {0xA011, 0xA012}
MAXIMUM_FEATURE_CHUNK = 65536
SELECTOR_TRAPS = {0xA3EC, 0xA470}
LAUNCHER_INSTRUCTION_LIMIT = 100000
MEM_ERR_INVALID_PARAM = 0x0103


class FakePalmError(Exception):
    pass


class Arguments:
    def __init__(self, data):
        self.data = data
        self.position = 0

    def byte(self):
        value = self.data[self.position]
        self.position += 2
        return value

    def word(self):
        value = struct.unpack_from(">H", self.data, self.position)[0]
        self.position += 2
        return value

    def long(self):
        value = struct.unpack_from(">I", self.data, self.position)[0]
        self.position += 4
        return value


class FakePalm:
    def __init__(self, database, events=(), trace=False, rom_version=ROM_VERSION, processor=0x00160000,
                 heap_limit=DYNAMIC_HEAP_SIZE, input_area="pins", large_features=False):
        self.large_features = large_features
        self.input_area = input_area
        self.smart = any(resource.kind == b"Smrt" and resource.identifier == 1000 for resource in database.resources)
        self.aia_state = 1 if self.smart else 3
        self.status_bar_visible = True
        self.open_libraries = {}
        self.rom_version = rom_version
        self.processor = processor
        self.heap_limit = heap_limit
        self.database = database
        self.trace = trace
        self.buffers = []
        self.unicorn = Uc(UC_ARCH_ARM, UC_MODE_ARM)
        self.unicorn.ctl_set_cpu_model(UC_CPU_ARM_926)
        self.m68k = Uc(UC_ARCH_M68K, UC_MODE_BIG_ENDIAN)
        self.m68k.ctl_set_cpu_model(UC_CPU_M68K_M68000)
        self.shared(HOOK_PAGE, 0x1000, UC_PROT_ALL)
        self.unicorn.mem_write(CALL_68K, struct.pack("<I", 0xE12FFF1E))
        self.unicorn.mem_write(FINISHED, struct.pack("<I", 0xEAFFFFFE))
        self.shared(FORM, 0x1000, UC_PROT_ALL)
        self.shared(DYNAMIC_HEAP, DYNAMIC_HEAP_SIZE, UC_PROT_ALL)
        self.shared(STORAGE_HEAP, STORAGE_HEAP_SIZE, UC_PROT_READ | UC_PROT_EXEC)
        self.shared(FRAMEBUFFER, SCREEN_WIDTH * SCREEN_HEIGHT * 2, UC_PROT_ALL)
        self.unicorn.mem_map(STACK_TOP - STACK_SIZE, STACK_SIZE, UC_PROT_ALL)
        self.shared(M68K_STACK_TOP - M68K_STACK_SIZE, M68K_STACK_SIZE, UC_PROT_ALL)
        self.m68k.mem_map(M68K_FINISHED, 0x1000, UC_PROT_ALL)
        self.m68k.mem_write(M68K_FINISHED, bytes.fromhex("4e71"))
        self.alerts = []
        self.resources = {}
        self.handles = {}
        slot = RESOURCES
        self.shared(RESOURCES, RESOURCE_SLOT * max(1, len(database.resources)), UC_PROT_READ | UC_PROT_EXEC)
        for resource in database.resources:
            self.unicorn.mem_write(slot, resource.data)
            self.resources[(resource.kind, resource.identifier)] = slot
            self.handles[slot + RESOURCE_SLOT - 4] = slot
            slot += RESOURCE_SLOT
        self.heap_next = DYNAMIC_HEAP
        self.chunk_offset = 2 if (b"ARMC", 1) not in self.resources else 4
        self.storage_next = STORAGE_HEAP
        self.chunks = {}
        self.features = {}
        self.storage_writes = 0
        self.instruction_limit = 4000000000
        self.seconds = 3847564800
        self.random_state = 1
        self.preferences = {}
        self.sound_streams = {}
        self.sound_rates = (22050, 11025)
        self.bitmaps = {}
        self.area_state = 0
        self.trigger_state = 0
        self.dia_policy = 0
        self.feature_allocations = 0
        self.events = list(events)
        self.queue = []
        self.ticks = 1000
        self.text = []
        self.calls = []
        self.unicorn.hook_add(UC_HOOK_CODE, self.on_call_68k, begin=CALL_68K, end=CALL_68K)
        self.unicorn.hook_add(UC_HOOK_CODE, self.on_finished, begin=FINISHED, end=FINISHED)

    def shared(self, address, size, protection):
        buffer = ctypes.create_string_buffer(size)
        self.buffers.append(buffer)
        self.unicorn.mem_map_ptr(address, size, protection, ctypes.addressof(buffer))
        self.m68k.mem_map_ptr(address, size, protection, ctypes.addressof(buffer))

    def read_string(self, address):
        text = bytearray()
        while True:
            byte = self.read(address + len(text), 1)[0]
            if not byte:
                return text.decode("latin-1")
            text.append(byte)

    def read(self, address, size):
        return bytes(self.unicorn.mem_read(address, size))

    def allocate(self, size, storage=False):
        padded = (size + 7) & ~7
        if storage:
            address = self.storage_next
            self.storage_next += padded + 8
            if self.storage_next > STORAGE_HEAP + STORAGE_HEAP_SIZE:
                return 0
            self.chunks[address] = (padded, storage)
            return address
        address = self.heap_next + self.chunk_offset
        self.heap_next += padded + 8
        if self.heap_next > DYNAMIC_HEAP + self.heap_limit:
            self.heap_next -= padded + 8
            return 0
        guard_size = padded + 8 - self.chunk_offset - size
        self.unicorn.mem_write(address + size, CHUNK_GUARD * guard_size)
        self.chunks[address] = (size, storage, guard_size)
        return address

    def check_guard(self, address):
        size, storage = self.chunks[address][:2]
        if storage:
            return
        guard_size = self.chunks[address][2]
        if self.read(address + size, guard_size) != CHUNK_GUARD * guard_size:
            raise FakePalmError("a write ran past the end of the %d byte chunk at 0x%x" % (size, address))

    def free(self, address):
        if address not in self.chunks:
            raise FakePalmError("MemChunkFree of 0x%x, which is not a chunk" % address)
        self.check_guard(address)
        del self.chunks[address]
        return 0

    def on_finished(self, unicorn, address, size, user_data):
        unicorn.emu_stop()

    def on_call_68k(self, unicorn, address, size, user_data):
        r9 = unicorn.reg_read(UC_ARM_REG_R9)
        if r9 != SYSTEM_STATIC_BASE:
            raise FakePalmError("call68KFunc with r9 0x%x, not the system's" % r9)
        if unicorn.reg_read(UC_ARM_REG_R0) != EMULATION_STATE:
            raise FakePalmError("call68KFunc with the wrong emulation state")
        trap_or_function = unicorn.reg_read(UC_ARM_REG_R1)
        arguments_address = unicorn.reg_read(UC_ARM_REG_R2)
        size_and_flags = unicorn.reg_read(UC_ARM_REG_R3)
        size = size_and_flags & 0xFFFF
        arguments = Arguments(self.read(arguments_address, size) if size else b"")
        selector = None
        if trap_or_function <= 0xFFF:
            trap = 0xA000 | trap_or_function
        else:
            trap, selector = self.decode_trampoline(trap_or_function)
        if selector is None and trap in SYSTEM_USE_ONLY_TRAPS and trap not in ALLOWED_SYSTEM_USE_ONLY_TRAPS:
            raise FakePalmError("Sys 0505 (0, %d): trap 0x%04x is for system use only" % (trap & 0xFFF, trap))
        result = self.dispatch(trap, selector, arguments)
        if arguments.position != size:
            raise FakePalmError("trap 0x%04x selector %s took %d argument bytes, the call passed %d" % (
                trap, selector, arguments.position, size))
        self.calls.append((trap, selector))
        if self.trace:
            print("trap 0x%04x%s -> 0x%x" % (trap, "" if selector is None else " selector %d" % selector, result or 0))
        unicorn.reg_write(UC_ARM_REG_R0, (result or 0) & 0xFFFFFFFF)

    def decode_trampoline(self, address):
        code = self.read(address, 20)
        slot = struct.unpack_from(">I", code, 2)[0]
        if (code[0:2] != b"\x23\xdf" or code[6] != 0x74 or code[8:10] != b"\x4e\x4f" or code[12:14] != b"\x2f\x39"
                or struct.unpack_from(">I", code, 14)[0] != slot or code[18:20] != b"\x4e\x75"):
            raise FakePalmError("unrecognised 68k function at 0x%x: %s" % (address, code.hex()))
        return struct.unpack_from(">H", code, 10)[0], code[7]

    def write_storage(self, chunk, offset, source, size):
        if chunk in self.resources.values():
            raise FakePalmError("DmWrite into resource 0x%x, in a database the system opened read-only" % chunk)
        if chunk not in self.chunks or not self.chunks[chunk][1]:
            raise FakePalmError("DmWrite to 0x%x, which is not the start of a storage chunk" % chunk)
        if offset + size > self.chunks[chunk][0]:
            raise FakePalmError("DmWrite of %d bytes at %d overruns a %d byte chunk" % (size, offset, self.chunks[chunk][0]))
        self.storage_writes += 1
        self.unicorn.mem_write(chunk + offset, self.read(source, size))
        return 0

    def next_event(self, buffer):
        while self.events and isinstance(self.events[0], (str, tuple)):
            action = self.events.pop(0)
            if isinstance(action, tuple):
                self.aia_state = 1 if action[1] == "open" else 2
                self.area_state = 0 if action[1] == "open" else 1
                self.status_bar_visible = action[1] == "open"
            else:
                self.screenshot(action)
        if self.queue:
            event = self.queue.pop(0)
        elif self.events:
            event = self.events.pop(0)
        else:
            event = struct.pack(">HBBhh", APP_STOP_EVENT, 0, 0, 0, 0) + bytes(16)
        self.ticks += 1
        self.unicorn.mem_write(buffer, event)

    def dispatch(self, trap, selector, arguments):
        if trap == 0xA130:
            return 0
        if trap == 0xA013:
            return self.allocate(arguments.long())
        if trap == 0xA011:
            arguments.word()
            size = arguments.long()
            attributes = arguments.word()
            if attributes & 0x0F != APP_OWNER:
                raise FakePalmError("MemChunkNew for owner %d, not the application's %d" % (attributes & 0x0F, APP_OWNER))
            return self.allocate(size)
        if trap == 0xA012:
            return self.free(arguments.long())
        if trap == 0xA026:
            destination, source, size = arguments.long(), arguments.long(), arguments.long()
            self.unicorn.mem_write(destination, self.read(source, size))
            return 0
        if trap == 0xA027:
            destination, size, value = arguments.long(), arguments.long(), arguments.byte()
            self.unicorn.mem_write(destination, bytes([value]) * size)
            return 0
        if trap == 0xA05F:
            kind = struct.pack(">I", arguments.long())
            identifier = arguments.word()
            address = self.resources.get((kind, identifier))
            return address + RESOURCE_SLOT - 4 if address else 0
        if trap == 0xA021:
            return self.handles[arguments.long()]
        if trap in (0xA022, 0xA061):
            arguments.long()
            return 0
        if trap == 0xA076:
            chunk, offset, source, size = arguments.long(), arguments.long(), arguments.long(), arguments.long()
            return self.write_storage(chunk, offset, source, size)
        if trap == 0xA35A:
            creator, number, size, pointer = arguments.long(), arguments.word(), arguments.long(), arguments.long()
            if (creator, number) in self.features:
                return 0x0C03
            if size == 0 or (size > MAXIMUM_FEATURE_CHUNK and not self.large_features):
                return MEM_ERR_INVALID_PARAM
            address = self.allocate(size, storage=True)
            self.features[(creator, number)] = address
            self.feature_allocations += 1
            self.unicorn.mem_write(pointer, struct.pack(">I", address))
            return 0
        if trap == 0xA35B:
            key = (arguments.long(), arguments.word())
            if key not in self.features:
                return 0x0C02
            self.free(self.features.pop(key))
            return 0
        if trap == 0xA27B:
            creator, number, pointer = arguments.long(), arguments.word(), arguments.long()
            values = {(0x70737973, 1): self.rom_version, (0x70737973, 2): self.processor}
            if self.input_area == "pins":
                values[(0x70696E73, 1)] = PINS_VERSION
            if self.input_area == "palmone":
                values[(0x70696E4D, 0)] = 0x01000000
                values[(0x73426172, 0)] = 0x01000000
            if (creator, number) not in values:
                return 0x0C02
            self.unicorn.mem_write(pointer, struct.pack(">I", values[(creator, number)]))
            return 0
        if trap == 0xA33E:
            operation = arguments.byte()
            pointers = [arguments.long() for _ in range(4)]
            if operation == 1 and pointers[2]:
                self.unicorn.mem_write(pointers[2], struct.pack(">I", 16))
            return 0
        if trap == 0xA32B:
            arguments.word()
            arguments.long()
            for _ in range(4):
                arguments.word()
            arguments.byte()
            for _ in range(3):
                arguments.word()
            return FORM
        if trap in (0xA174, 0xA171):
            arguments.long()
            return 0
        if trap == 0xA17C:
            if arguments.long() != FORM:
                raise FakePalmError("FrmGetWindowHandle of something other than the form")
            return FORM_WINDOW
        if trap == 0xA1A1:
            return 0
        if trap == 0xA20B:
            x, y = arguments.long(), arguments.long()
            if self.input_area == "palmone":
                height = 160 if self.aia_state in (1, 3) else 240 if not self.status_bar_visible else 225
            else:
                height = 240 if self.area_state == 1 else 160
            self.unicorn.mem_write(x, struct.pack(">h", 160))
            self.unicorn.mem_write(y, struct.pack(">h", height))
            return 0
        if trap == 0xA0BA:
            name, pointer = self.read_string(arguments.long()), arguments.long()
            references = {"PinLib": 20, "StatusBarMgrLib": 21}
            if self.input_area != "palmone" or name not in references:
                return 0x050A
            self.unicorn.mem_write(pointer, struct.pack(">H", references[name]))
            return 0
        if trap == 0xA2AC:
            arguments.long()
            arguments.long()
            arguments.long()
            return 0x050A
        if trap == 0xA0B8:
            arguments.word()
            return 0
        if 0xA800 <= trap < 0xA900:
            return self.library_call(trap, arguments)
        if trap == 0xA300:
            arguments.long()
            bounds = struct.unpack(">hhhh", self.read(arguments.long(), 8))
            if bounds not in ((0, 0, 160, 240), (0, 0, 160, 160)):
                raise FakePalmError("WinSetBounds to %s" % (bounds,))
            return 0
        if trap == 0xA200:
            return DISPLAY_WINDOW
        if trap == 0xA3A2:
            arguments.long()
            return SCREEN_BITMAP
        if trap == 0xA44E:
            bitmap, width, height, row_bytes = (arguments.long() for _ in range(4))
            dimensions = (SCREEN_WIDTH, SCREEN_HEIGHT, SCREEN_WIDTH * 2)
            if bitmap in self.bitmaps:
                dimensions = struct.unpack(">hhH", self.read(bitmap, 6))
            for pointer, value in zip((width, height, row_bytes), dimensions):
                if pointer:
                    self.unicorn.mem_write(pointer, struct.pack(">H", value))
            return 0
        if trap == 0xA376:
            bitmap = arguments.long()
            if bitmap in self.bitmaps:
                return self.bitmaps[bitmap]
            if bitmap != SCREEN_BITMAP:
                raise FakePalmError("BmpGetBits of something other than the screen bitmap")
            return FRAMEBUFFER
        if trap == 0xA206:
            return 0
        if trap == 0xA220:
            text, length, x, y = arguments.long(), arguments.word(), arguments.word(), arguments.word()
            self.text.append(self.read(text, length).decode("latin-1"))
            return 0
        if trap == 0xA11D:
            buffer = arguments.long()
            arguments.long()
            self.next_event(buffer)
            return 0
        if trap == 0xA11B:
            self.queue.append(self.read(arguments.long(), 24))
            return 0
        if trap == 0xA0A9:
            arguments.long()
            return 0
        if trap == 0xA0F7:
            self.ticks += 1
            return self.ticks
        if trap == 0xA3EC:
            if selector == 14:
                attribute, pointer = arguments.byte(), arguments.long()
                values = {5: 144, 6: 2}
                self.unicorn.mem_write(pointer, struct.pack(">I", values.get(attribute, 0)))
                return 0
            raise FakePalmError("HighDensityDispatch selector %s" % selector)
        if trap == 0xA470:
            if selector == 13:
                arguments.long()
                for _ in range(6):
                    arguments.word()
                return 0
            if selector == 14:
                arguments.long()
                self.dia_policy = arguments.word()
                return 0
            if selector == 0:
                state = arguments.word()
                if state not in (0, 1):
                    return 0x5001
                if state == 1 and (self.dia_policy != 1 or self.trigger_state != 0):
                    return 0
                self.area_state = state
                return 0
            if selector == 1:
                return self.area_state
            if selector == 2:
                self.trigger_state = arguments.word()
                if self.trigger_state == 1:
                    self.area_state = 0
                return 0
            if selector == 3:
                return self.trigger_state
            if selector in (16, 17):
                return 0
            raise FakePalmError("PinsDispatch selector %s" % selector)
        if trap == 0xA2E9:
            return 100
        if trap == 0xA0F5:
            return self.seconds + self.ticks // 100
        if trap == 0xA0C2:
            arguments.long()
            self.random_state = (self.random_state * 1103515245 + 12345) & 0x7FFFFFFF
            return self.random_state >> 16
        if trap == 0xA2CC:
            return 1 if self.queue else 0
        if trap == 0xA2D3:
            creator, identifier, buffer, size_pointer, saved = (arguments.long(), arguments.word(), arguments.long(),
                                                                arguments.long(), arguments.byte())
            stored = self.preferences.get((creator, identifier, saved))
            if stored is None:
                return 0xFFFF
            version, data = stored
            capacity = struct.unpack(">H", self.read(size_pointer, 2))[0]
            if buffer and capacity >= len(data):
                self.unicorn.mem_write(buffer, data)
            self.unicorn.mem_write(size_pointer, struct.pack(">H", len(data)))
            return version
        if trap == 0xA2D4:
            creator, identifier, version, data, size, saved = (arguments.long(), arguments.word(), arguments.word(),
                                                               arguments.long(), arguments.word(), arguments.byte())
            self.preferences[(creator, identifier, saved)] = (version, self.read(data, size))
            return 0
        if trap == 0xA45B:
            pointer, mode, rate, kind, width = (arguments.long(), arguments.byte(), arguments.long(), arguments.word(),
                                                arguments.byte())
            callback, user_data, frames, native = arguments.long(), arguments.long(), arguments.long(), arguments.byte()
            if mode != 1 or kind != 0x12 or width != 0 or not native or rate not in self.sound_rates:
                return 0x0802
            self.sound_streams[0x5500 + len(self.sound_streams)] = (rate, callback, user_data)
            self.unicorn.mem_write(pointer, struct.pack(">I", 0x5500 + len(self.sound_streams) - 1))
            return 0
        if trap in (0xA45C, 0xA45D, 0xA45F):
            stream = arguments.long()
            if stream not in self.sound_streams:
                raise FakePalmError("sound stream call 0x%04x on unknown stream 0x%x" % (trap, stream))
            if trap == 0xA45C:
                del self.sound_streams[stream]
            return 0
        if trap == 0xA460:
            arguments.long()
            arguments.long()
            return 0
        if trap == 0xA00B:
            arguments.word()
            free_pointer, largest_pointer = arguments.long(), arguments.long()
            remaining = DYNAMIC_HEAP + self.heap_limit - self.heap_next
            self.unicorn.mem_write(free_pointer, struct.pack(">I", remaining))
            self.unicorn.mem_write(largest_pointer, struct.pack(">I", remaining))
            return 0
        if trap == 0xA3DD:
            width, height, depth = arguments.word(), arguments.word(), arguments.byte()
            arguments.long()
            error_pointer = arguments.long()
            bitmap = self.allocate(16 + width * height * depth // 8)
            self.unicorn.mem_write(bitmap, struct.pack(">hhHHBB", width, height, width * depth // 8, 0, depth, 2))
            self.bitmaps[bitmap] = bitmap + 16
            if error_pointer:
                self.unicorn.mem_write(error_pointer, bytes(2))
            return bitmap
        if trap == 0xA3DE:
            bitmap = arguments.long()
            del self.bitmaps[bitmap]
            return self.free(bitmap)
        if trap == 0xA192:
            self.alerts.append(arguments.word())
            return 0
        if trap == 0xA194:
            identifier = arguments.word()
            texts = [arguments.long() for _ in range(3)]
            if identifier == 1003:
                self.alerts.append((identifier, "".join(self.read_string(text) for text in texts)))
            else:
                self.alerts.append((identifier, self.read_string(texts[0])))
            return 0
        raise FakePalmError("trap 0x%04x is not faked" % trap)

    def library_call(self, trap, arguments):
        reference = arguments.word()
        if reference not in (20, 21):
            raise FakePalmError("library trap 0x%04x on reference %d, which isn't loaded" % (trap, reference))
        if trap == 0xA801:
            self.open_libraries[reference] = self.open_libraries.get(reference, 0) + 1
            return 0
        if trap == 0xA802:
            self.open_libraries[reference] -= 1
            return 0
        if not self.open_libraries.get(reference):
            raise FakePalmError("library trap 0x%04x on reference %d before it was opened" % (trap, reference))
        index = trap - 0xA805
        if reference == 20 and index == 17:
            return self.aia_state
        if reference == 20 and index == 18:
            state = arguments.word()
            if not self.smart:
                return 0
            if state not in (1, 2, 4):
                return 0x0901 | 0x8000
            if state == 1 and not self.status_bar_visible:
                self.status_bar_visible = True
            self.aia_state = state
            return 0
        if reference == 21 and index == 1:
            if self.aia_state in (1, 3):
                return 0x8903
            self.status_bar_visible = False
            return 0
        if reference == 21 and index == 2:
            self.status_bar_visible = True
            return 0
        raise FakePalmError("library trap 0x%04x on reference %d is not faked" % (trap, reference))

    def on_m68k_trap(self, m68k, number, user_data):
        if number != 47:
            raise FakePalmError("68k exception %d" % number)
        pc = m68k.reg_read(UC_M68K_REG_PC)
        stack = m68k.reg_read(UC_M68K_REG_A7)
        trap = struct.unpack(">H", bytes(m68k.mem_read(pc + 2, 2)))[0]
        arguments = Arguments(bytes(m68k.mem_read(stack, min(64, M68K_STACK_TOP - stack))))
        if trap == 0xA08F:
            pointers = [arguments.long() for _ in range(3)]
            m68k.mem_write(pointers[0], struct.pack(">I", APP_INFO))
            m68k.mem_write(pointers[1], bytes(4))
            m68k.mem_write(pointers[2], bytes(4))
            result = 0
        elif trap == 0xA090:
            info = [arguments.long() for _ in range(3)]
            if info[0] != APP_INFO:
                raise FakePalmError("SysAppExit with the wrong application information")
            self.exited = True
            result = 0
        elif trap == 0xA45A:
            function, user_data_pointer = arguments.long(), arguments.long()
            if user_data_pointer != APP_INFO:
                raise FakePalmError("PceNativeCall passed 0x%x, not the application information" % user_data_pointer)
            result = self.run_native(function, user_data_pointer)
        else:
            if trap in SYSTEM_USE_ONLY_TRAPS and trap not in ALLOWED_SYSTEM_USE_ONLY_TRAPS:
                raise FakePalmError("Sys 0505 (0, %d): trap 0x%04x is for system use only" % (trap & 0xFFF, trap))
            selector = m68k.reg_read(UC_M68K_REG_D2) & 0xFF if trap in SELECTOR_TRAPS else None
            result = self.dispatch(trap, selector, arguments)
        if self.trace:
            print("68k trap 0x%04x -> 0x%x" % (trap, result or 0))
        self.calls.append((trap, None))
        m68k.reg_write(UC_M68K_REG_D0, (result or 0) & 0xFFFFFFFF)
        m68k.reg_write(UC_M68K_REG_A0, (result or 0) & 0xFFFFFFFF)
        m68k.reg_write(UC_M68K_REG_PC, pc + 4)

    def check_alignment(self):
        def on_access(cpu, access, address, size, value, user_data):
            if size > 1 and address & 1:
                self.misaligned = (cpu.reg_read(UC_M68K_REG_PC), address, size)
                cpu.emu_stop()
        self.misaligned = None
        self.m68k.hook_add(UC_HOOK_MEM_READ | UC_HOOK_MEM_WRITE, on_access)

    def launch(self, command=0, launch_flags=0x0E):
        self.unicorn.mem_write(APP_INFO, struct.pack(">hIHIIIIIH", command, 0, launch_flags, 0, 0, 0, 0, 0, APP_OWNER))
        self.exited = False
        self.m68k.hook_add(UC_HOOK_INTR, self.on_m68k_trap)
        self.m68k.reg_write(UC_M68K_REG_SR, 0x0000)
        self.m68k.reg_write(UC_M68K_REG_A7, M68K_STACK_TOP - 16)
        self.m68k.mem_write(M68K_STACK_TOP - 16, struct.pack(">I", M68K_FINISHED))
        entry = self.resources[(b"code", 1)]
        native_68k = (b"ARMC", 1) not in self.resources
        live_before = dict(self.chunks)
        try:
            self.m68k.emu_start(entry, M68K_FINISHED,
                                count=self.instruction_limit if native_68k else LAUNCHER_INSTRUCTION_LIMIT)
        except UcError as error:
            raise FakePalmError("68k code stopped at 0x%x: %s" % (self.m68k.reg_read(UC_M68K_REG_PC), error))
        if getattr(self, "misaligned", None):
            pc, address, size = self.misaligned
            raise FakePalmError("68k code at 0x%x made a %d-byte access at odd address 0x%x, an address error on "
                                "the 68000" % (pc, size, address))
        if self.m68k.reg_read(UC_M68K_REG_PC) != M68K_FINISHED:
            raise FakePalmError("the 68k code did not return")
        if self.m68k.reg_read(UC_M68K_REG_A7) != M68K_STACK_TOP - 12:
            raise FakePalmError("the 68k stack was not balanced")
        if not self.exited:
            raise FakePalmError("the 68k code did not call SysAppExit")
        for address in self.chunks:
            self.check_guard(address)
        leaked = set(self.chunks) - set(live_before)
        if native_68k and leaked:
            raise FakePalmError("%d chunks were not freed" % len(leaked))
        return self.m68k.reg_read(UC_M68K_REG_D0)

    def run(self, command=0, launch_flags=0x0E):
        launch = self.allocate(32)
        self.unicorn.mem_write(launch, struct.pack(">hIHIIIIIH", command, 0, launch_flags, 0, 0, 0, 0, 0, APP_OWNER))
        return self.run_native(self.resources[(b"ARMC", 1)], launch)

    def run_native(self, entry, launch):
        self.unicorn.reg_write(UC_ARM_REG_R0, EMULATION_STATE)
        self.unicorn.reg_write(UC_ARM_REG_R1, launch)
        self.unicorn.reg_write(UC_ARM_REG_R2, CALL_68K)
        self.unicorn.reg_write(UC_ARM_REG_R9, SYSTEM_STATIC_BASE)
        self.unicorn.reg_write(UC_ARM_REG_SP, STACK_TOP - 68)
        self.unicorn.reg_write(UC_ARM_REG_LR, FINISHED)
        live_before = dict(self.chunks)
        try:
            self.unicorn.emu_start(entry, FINISHED, count=self.instruction_limit)
        except UcError as error:
            pc = self.unicorn.reg_read(UC_ARM_REG_PC)
            raise FakePalmError("ARM code stopped at 0x%x: %s" % (pc, error))
        if self.unicorn.reg_read(UC_ARM_REG_PC) != FINISHED:
            raise FakePalmError("ARM code did not return")
        if self.unicorn.reg_read(UC_ARM_REG_R9) != SYSTEM_STATIC_BASE:
            raise FakePalmError("r9 was not restored")
        if self.unicorn.reg_read(UC_ARM_REG_SP) != STACK_TOP - 68:
            raise FakePalmError("the stack was not balanced")
        for address in self.chunks:
            self.check_guard(address)
        leaked = set(self.chunks) - set(live_before)
        if leaked:
            raise FakePalmError("%d chunks were not freed" % len(leaked))
        return self.unicorn.reg_read(UC_ARM_REG_R0)

    def screenshot(self, path, big_endian=False):
        pixels = self.read(FRAMEBUFFER, SCREEN_WIDTH * SCREEN_HEIGHT * 2)
        rows = bytearray()
        for y in range(SCREEN_HEIGHT):
            rows.append(0)
            for x in range(SCREEN_WIDTH):
                value = struct.unpack_from(">H" if big_endian else "<H", pixels, (y * SCREEN_WIDTH + x) * 2)[0]
                red = (value >> 11) & 0x1F
                green = (value >> 5) & 0x3F
                blue = value & 0x1F
                rows += bytes([red << 3 | red >> 2, green << 2 | green >> 4, blue << 3 | blue >> 2])

        def chunk(kind, body):
            return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))

        png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", SCREEN_WIDTH, SCREEN_HEIGHT, 8, 2, 0, 0, 0))
        png += chunk(b"IDAT", zlib.compress(bytes(rows))) + chunk(b"IEND", b"")
        open(path, "wb").write(png)


def event(kind, x=0, y=0, pen_down=0, character=0, key_code=0, modifiers=0):
    return struct.pack(">HBBhh", kind, pen_down, 0, x, y) + struct.pack(">HHH", character, key_code, modifiers) + bytes(10)


def read_script(path):
    events = []
    for line in open(path):
        words = line.split()
        if not words:
            continue
        if words[0] == "nil":
            events += [event(NIL_EVENT)] * (int(words[1]) if len(words) > 1 else 1)
        elif words[0] in ("down", "move", "up"):
            kind = {"down": PEN_DOWN_EVENT, "move": PEN_MOVE_EVENT, "up": PEN_UP_EVENT}[words[0]]
            events.append(event(kind, x=int(words[1]), y=int(words[2]), pen_down=int(words[0] != "up")))
        elif words[0] == "key":
            numbers = [int(word, 0) for word in words[1:]] + [0, 0]
            events.append(event(KEY_DOWN_EVENT, character=numbers[0], key_code=numbers[1], modifiers=numbers[2]))
        elif words[0] == "shot":
            events.append(os.path.join(os.path.dirname(os.path.abspath(path)), words[1]))
        elif words[0] == "enter":
            events.append(event(WIN_ENTER_EVENT, character=FORM_WINDOW >> 16, key_code=FORM_WINDOW & 0xFFFF))
        elif words[0] == "area" and words[1] in ("open", "closed"):
            events.append(("area", words[1]))
        elif words[0] == "stop":
            events.append(event(APP_STOP_EVENT))
        else:
            raise ValueError("%s: unknown script line %r" % (path, line))
    return events


def main():
    parser = argparse.ArgumentParser(description="Run a grimpalm .prc's ARM or 68k code against a fake Palm OS")
    parser.add_argument("prc")
    parser.add_argument("--command", type=int, default=0)
    parser.add_argument("--screenshot")
    parser.add_argument("--trace", action="store_true")
    parser.add_argument("--toggle", action="store_true", help="press the navigator's select before the end")
    parser.add_argument("--input-area", choices=("pins", "palmone", "none"), default="pins",
                        help="which input area API the fake device has: PalmSource's, palmOne's (Tungsten T3) or none")
    parser.add_argument("--native", action="store_true", help="call the ARM code directly, not through the 68k launcher")
    parser.add_argument("--script", help="events to send instead of the default ones: nil [count], down x y, move x y, "
                                         "up x y, key chr [code [modifiers]], area open|closed, enter (the form's window), shot file.png, stop")
    parser.add_argument("--launches", type=int, default=1, help="launch this many times, keeping preferences")
    parser.add_argument("--check-alignment", action="store_true",
                        help="fail on a 68k word or long access at an odd address, as the 68000 does (slow)")
    parser.add_argument("--rom-version", type=lambda value: int(value, 0), default=ROM_VERSION,
                        help="the ROM version FtrGet reports, such as 0x04003000 for Palm OS 4.0")
    arguments = parser.parse_args()
    events = [event(NIL_EVENT)] * 3 + [
        event(KEY_DOWN_EVENT, character=0x000C, key_code=0x0202, modifiers=0x0008),
        event(KEY_DOWN_EVENT, character=0x0503, key_code=0x0808, modifiers=0x0008),
        event(PEN_DOWN_EVENT, x=40, y=60, pen_down=1),
        event(NIL_EVENT), event(NIL_EVENT),
    ]
    if arguments.toggle:
        events += [event(KEY_DOWN_EVENT, character=0x0503, key_code=0x1010, modifiers=0x0008), event(NIL_EVENT),
                   event(NIL_EVENT)]
    if arguments.screenshot:
        events.append(event(NIL_EVENT))
    else:
        events.append(event(PEN_DOWN_EVENT, x=155, y=5, pen_down=1))
    if arguments.script:
        events = read_script(arguments.script)
    preferences = {}
    for launch in range(arguments.launches):
        fake = FakePalm(prc.read(arguments.prc), list(events), trace=arguments.trace, input_area=arguments.input_area,
                        rom_version=arguments.rom_version)
        fake.preferences = preferences
        if arguments.check_alignment:
            fake.check_alignment()
        result = fake.run(arguments.command) if arguments.native else fake.launch(arguments.command)
        print("launch %d returned %d after %d calls, %d storage writes, %d preference bytes" % (
            launch + 1, result, len(fake.calls), fake.storage_writes,
            sum(len(data) for _, data in preferences.values())))
    for alert in fake.alerts:
        print("  alert %s" % (alert,))
    for line in fake.text[-4:]:
        print("  " + line)
    if arguments.screenshot:
        fake.screenshot(arguments.screenshot)


if __name__ == "__main__":
    main()
