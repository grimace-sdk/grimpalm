import argparse
import struct
import sys

import armres

SHT_SYMTAB = 2
SHT_NOBITS = 8
SHT_REL = 9
SHT_RELA = 4
SHF_ALLOC = 0x2
SHN_UNDEF = 0
SHN_ABS = 0xFFF1
EM_68K = 4
EM_ARM = 40

R_ARM_ABS32 = 2
R_ARM_SBREL32 = 9
R_ARM_TARGET1 = 38
ABSOLUTE_TYPES = {R_ARM_ABS32, R_ARM_TARGET1}
POSITION_INDEPENDENT_TYPES = {0, 1, 3, 4, 10, 11, 28, 29, 30, 40, 42, 102, 103} | set(range(57, 71))
RELOCATION_NAMES = {
    2: "R_ARM_ABS32", 9: "R_ARM_SBREL32", 38: "R_ARM_TARGET1", 25: "R_ARM_BASE_PREL", 26: "R_ARM_GOT_BREL",
    96: "R_ARM_GOT_PREL", 43: "R_ARM_MOVW_ABS_NC", 44: "R_ARM_MOVT_ABS", 47: "R_ARM_THM_MOVW_ABS_NC",
    48: "R_ARM_THM_MOVT_ABS",
}

R_68K_32 = 1
M68K_ABSOLUTE_TYPES = {R_68K_32}
M68K_PC_RELATIVE_TYPES = {4, 5, 6, 13, 14, 15}
M68K_PC_OPERAND_TYPES = {5, 6, 14, 15}
STT_OBJECT = 1
STT_FUNC = 2
STT_SECTION = 3
M68K_POSITION_INDEPENDENT_TYPES = {0} | M68K_PC_RELATIVE_TYPES
M68K_RELOCATION_NAMES = {
    2: "R_68K_16", 3: "R_68K_8", 7: "R_68K_GOT32", 8: "R_68K_GOT16", 9: "R_68K_GOT8", 10: "R_68K_GOT32O",
    11: "R_68K_GOT16O", 12: "R_68K_GOT8O",
}


class Section:
    def __init__(self, index, name, kind, flags, address, offset, size, link, info, entry_size):
        self.index = index
        self.name = name
        self.kind = kind
        self.flags = flags
        self.address = address
        self.offset = offset
        self.size = size
        self.link = link
        self.info = info
        self.entry_size = entry_size

    @property
    def allocated(self):
        return bool(self.flags & SHF_ALLOC)


class Symbol:
    def __init__(self, name, value, size, info, section_index):
        self.name = name
        self.value = value
        self.size = size
        self.info = info
        self.section_index = section_index


class Elf:
    def __init__(self, data):
        if data[:4] != b"\x7fELF" or data[4] != 1 or data[5] not in (1, 2):
            raise ValueError("not a 32-bit ELF")
        self.byte_order = armres.LITTLE_ENDIAN if data[5] == 1 else armres.BIG_ENDIAN
        order = self.byte_order
        self.machine = struct.unpack_from(order + "H", data, 0x12)[0]
        if (self.machine, order) not in ((EM_ARM, armres.LITTLE_ENDIAN), (EM_68K, armres.BIG_ENDIAN)):
            raise ValueError("ELF machine %d is not little-endian ARM or m68k" % self.machine)
        self.data = data
        section_offset = struct.unpack_from(order + "I", data, 0x20)[0]
        entry_size, count, names_index = struct.unpack_from(order + "HHH", data, 0x2E)
        raw = [struct.unpack_from(order + "IIIIIIIIII", data, section_offset + entry_size * index)
               for index in range(count)]
        names_offset = raw[names_index][4]
        self.sections = []
        for index, header in enumerate(raw):
            name = self.string_at(names_offset, header[0])
            self.sections.append(Section(index, name, header[1], header[2], header[3], header[4], header[5],
                                         header[6], header[7], header[9]))
        self.symbols = []
        for section in self.sections:
            if section.kind != SHT_SYMTAB:
                continue
            strings = self.sections[section.link].offset
            for position in range(section.offset, section.offset + section.size, 16):
                name_offset, value, size, info, _, section_index = struct.unpack_from(order + "IIIBBH", data, position)
                self.symbols.append(Symbol(self.string_at(strings, name_offset), value, size, info, section_index))

    def string_at(self, table_offset, offset):
        end = self.data.index(b"\0", table_offset + offset)
        return self.data[table_offset + offset:end].decode()

    def section(self, name):
        for section in self.sections:
            if section.name == name:
                return section
        return None

    def symbol(self, name):
        for symbol in self.symbols:
            if symbol.name == name:
                return symbol
        return None

    def contents(self, section):
        if section.kind == SHT_NOBITS:
            return bytes(section.size)
        return self.data[section.offset:section.offset + section.size]

    @property
    def is_m68k(self):
        return self.machine == EM_68K

    def relocations(self):
        for section in self.sections:
            if section.kind == SHT_RELA and not self.is_m68k:
                raise ValueError("%s: RELA relocations are not supported" % section.name)
            if section.kind not in (SHT_REL, SHT_RELA):
                continue
            target = self.sections[section.info]
            if not target.allocated:
                continue
            if section.kind == SHT_RELA:
                for position in range(section.offset, section.offset + section.size, 12):
                    offset, info, addend = struct.unpack_from(self.byte_order + "IIi", self.data, position)
                    yield target, offset, info & 0xFF, info >> 8, addend
            else:
                for position in range(section.offset, section.offset + section.size, 8):
                    offset, info = struct.unpack_from(self.byte_order + "II", self.data, position)
                    yield target, offset, info & 0xFF, info >> 8, 0


def symbol_description(elf, symbol_index):
    if not elf.symbols or symbol_index >= len(elf.symbols):
        return "symbol %d" % symbol_index
    symbol = elf.symbols[symbol_index]
    if symbol.name:
        return symbol.name
    if 0 < symbol.section_index < len(elf.sections):
        return elf.sections[symbol.section_index].name
    return "symbol %d" % symbol_index


def segment_starts(elf, code_size, limit, loader_end, references):
    text_index = elf.section(".text").index
    candidates = set()
    for symbol in elf.symbols:
        if (symbol.section_index == text_index and symbol.info & 0xF in (STT_OBJECT, STT_FUNC)
                and symbol.value % 2 == 0 and loader_end <= symbol.value < code_size):
            candidates.add(symbol.value)
    for location, kind, symbol, target in references:
        if kind in M68K_PC_RELATIVE_TYPES:
            low, high = min(location, target), max(location, target)
            candidates = {candidate for candidate in candidates if not low < candidate <= high}
        elif symbol.info & 0xF == STT_SECTION:
            candidates.discard(target)
        else:
            candidates = {candidate for candidate in candidates if not symbol.value < candidate <= target}
    candidates = sorted(candidates)
    starts = [0]
    while code_size - starts[-1] > limit:
        options = [candidate for candidate in candidates if starts[-1] < candidate <= starts[-1] + limit]
        if not options:
            raise ValueError("no place to split the code into segments of %d bytes after 0x%x" % (limit, starts[-1]))
        starts.append(options[-1])
    if len(starts) > armres.MAXIMUM_SEGMENTS:
        raise ValueError("the code needs %d segments, over %d" % (len(starts), armres.MAXIMUM_SEGMENTS))
    return starts


def link_image(elf, creator, resource_type, first_resource_id, chunk_size, flags=0):
    data_section = elf.section(".data")
    text_section = elf.section(".text")
    if not text_section or not data_section:
        raise ValueError("the ELF needs .text and .data, as ld/arm.ld and ld/m68k.ld lay them out")
    if text_section.address != 0:
        raise ValueError(".text is linked at 0x%x, not 0" % text_section.address)
    data_base = data_section.address
    header_symbol = elf.symbol("__grimpalm_header")
    if not header_symbol or header_symbol.value != armres.HEADER_OFFSET:
        raise ValueError("__grimpalm_header is missing or not at offset %d" % armres.HEADER_OFFSET)

    code = bytearray()
    data = bytearray()
    bss_size = 0
    for section in elf.sections:
        if not section.allocated or section.size == 0:
            continue
        if section.address < data_base:
            end = section.address + section.size
            if section.kind == SHT_NOBITS:
                raise ValueError("%s is uninitialised but linked with the code" % section.name)
            if len(code) < end:
                code.extend(bytes(end - len(code)))
            code[section.address:end] = elf.contents(section)
        elif section.kind == SHT_NOBITS:
            continue
        else:
            end = section.address - data_base + section.size
            if len(data) < end:
                data.extend(bytes(end - len(data)))
            data[section.address - data_base:end] = elf.contents(section)

    order = elf.byte_order
    loader_end = elf.symbol("__grimpalm_loader_end")
    if not loader_end:
        raise ValueError("__grimpalm_loader_end is missing: link with ld/arm.ld or ld/m68k.ld")
    if elf.is_m68k:
        absolute_types, position_independent_types, names = (
            M68K_ABSOLUTE_TYPES, M68K_POSITION_INDEPENDENT_TYPES, M68K_RELOCATION_NAMES)
        unsupported = "can't be relocated: build with -mcmodel=medium"
    else:
        absolute_types, position_independent_types, names = (
            ABSOLUTE_TYPES, POSITION_INDEPENDENT_TYPES, RELOCATION_NAMES)
        unsupported = "is not position independent: build with -fropi -frwpi"
    relocations = []
    references = []
    for target, offset, kind, symbol_index, addend in elf.relocations():
        if elf.is_m68k and kind in absolute_types | M68K_PC_RELATIVE_TYPES:
            symbol = elf.symbols[symbol_index]
            if symbol.section_index not in (SHN_UNDEF, SHN_ABS):
                references.append((offset, kind, symbol, symbol.value + addend))
        if elf.is_m68k and kind in M68K_PC_OPERAND_TYPES and offset < loader_end.value:
            destination = elf.symbols[symbol_index].value + addend
            if destination >= loader_end.value:
                raise ValueError("the loader at 0x%x refers to %s at 0x%x, past the loader's end at 0x%x" % (
                    offset, symbol_description(elf, symbol_index), destination, loader_end.value))
        if kind in position_independent_types:
            continue
        if kind == R_ARM_SBREL32 and not elf.is_m68k:
            symbol = elf.symbols[symbol_index]
            if symbol.section_index not in (SHN_UNDEF, SHN_ABS) and symbol.value < data_base:
                raise ValueError("R_ARM_SBREL32 at 0x%x refers to %s, which is not in .data or .bss" % (
                    offset, symbol_description(elf, symbol_index)))
            continue
        if kind not in absolute_types:
            raise ValueError("%s at 0x%x in %s, against %s, %s" % (
                names.get(kind, "relocation type %d" % kind), offset, target.name,
                symbol_description(elf, symbol_index), unsupported))
        if elf.is_m68k and offset < loader_end.value:
            raise ValueError("the loader has an absolute relocation at 0x%x, against %s: build it with -fpic" % (
                offset, symbol_description(elf, symbol_index)))
        symbol = elf.symbols[symbol_index]
        if symbol.section_index in (SHN_UNDEF, SHN_ABS):
            continue
        if offset < data_base:
            value = struct.unpack_from(order + "I", code, offset)[0]
            relocations.append((offset | armres.RELOCATION_IN_CODE, value))
        else:
            value = struct.unpack_from(order + "I", data, offset - data_base)[0]
            relocations.append((offset - data_base, value))
    relocations.sort()
    for section in elf.sections:
        if section.allocated and section.kind == SHT_NOBITS and section.size and section.address >= data_base:
            if section.address - data_base < len(data):
                raise ValueError("%s overlaps .data" % section.name)
            bss_size = max(bss_size, section.address + section.size - data_base - len(data))

    image = bytearray(code)
    image.extend(bytes(-len(image) % 4))
    data_offset = len(image)
    image.extend(data)
    image.extend(bytes(-len(image) % 4))
    relocation_offset = len(image)
    for location, value in relocations:
        image.extend(struct.pack(order + "II", location, value))
    if loader_end.value > chunk_size:
        raise ValueError("the loader ends at %d, past the first %d byte chunk" % (loader_end.value, chunk_size))
    chunk_count = max(1, (len(image) + chunk_size - 1) // chunk_size)
    if elf.is_m68k:
        starts = segment_starts(elf, len(code), chunk_size, loader_end.value, references)
        if len(image) - data_offset > chunk_size:
            raise ValueError("the data and relocations are %d bytes, over the %d byte limit for one resource" % (
                len(image) - data_offset, chunk_size))
        table = struct.pack(order + "I", len(starts)) + b"".join(struct.pack(order + "I", start) for start in starts)
        area = image[armres.SEGMENT_TABLE_OFFSET:armres.SEGMENT_TABLE_OFFSET + armres.SEGMENT_TABLE_SIZE]
        if len(area) < armres.SEGMENT_TABLE_SIZE or any(area):
            raise ValueError("the segment table space after the header is missing or not empty")
        image[armres.SEGMENT_TABLE_OFFSET:armres.SEGMENT_TABLE_OFFSET + len(table)] = table
        flags |= armres.FLAG_SEGMENTED
        chunk_count = len(starts) + 1
    header = armres.Header(
        byte_order=order, magic=armres.MAGIC, version=armres.VERSION, image_size=len(image), code_size=len(code),
        data_offset=data_offset, data_size=len(data), bss_size=bss_size, relocation_offset=relocation_offset,
        relocation_count=len(relocations), chunk_count=chunk_count, chunk_size=chunk_size,
        resource_type=struct.unpack(">I", resource_type)[0], first_resource_id=first_resource_id,
        creator=struct.unpack(">I", creator)[0], data_link_base=data_base, flags=flags,
    )
    if any(image[armres.HEADER_OFFSET:armres.HEADER_OFFSET + armres.HEADER_SIZE]):
        raise ValueError("the header space after _start is not empty")
    image[armres.HEADER_OFFSET:armres.HEADER_OFFSET + armres.HEADER_SIZE] = header.pack()
    return bytes(image)


def main():
    parser = argparse.ArgumentParser(description="Turn a linked ARM or m68k ELF into a grimpalm code image")
    parser.add_argument("elf")
    parser.add_argument("output")
    parser.add_argument("--creator", required=True, help="the application's creator code")
    parser.add_argument("--resource-type", default="ARMC")
    parser.add_argument("--first-id", type=int, default=1)
    parser.add_argument("--chunk-size", type=int, default=armres.DEFAULT_CHUNK_SIZE)
    parser.add_argument("--startup-alerts", action="store_true",
                        help="show an alert at each step of starting up, to find where a launch fails")
    parser.add_argument("--quiet", action="store_true")
    arguments = parser.parse_args()
    creator = arguments.creator.encode("latin-1")
    resource_type = arguments.resource_type.encode("latin-1")
    if len(creator) != 4 or len(resource_type) != 4:
        sys.exit("creator and resource type are four characters")
    if arguments.chunk_size % 4 or not 1024 <= arguments.chunk_size <= armres.MAXIMUM_CHUNK_SIZE:
        sys.exit("chunk size must be a multiple of 4 from 1024 to %d" % armres.MAXIMUM_CHUNK_SIZE)
    try:
        image = link_image(Elf(open(arguments.elf, "rb").read()), creator, resource_type, arguments.first_id,
                           arguments.chunk_size, armres.FLAG_STARTUP_ALERTS if arguments.startup_alerts else 0)
    except ValueError as error:
        sys.exit("%s: %s" % (arguments.elf, error))
    with open(arguments.output, "wb") as output:
        output.write(image)
    header = armres.Header.unpack(image)
    in_code = any(location & armres.RELOCATION_IN_CODE for location, _ in armres.relocations(image, header))
    segmented = header.flags & armres.FLAG_SEGMENTED
    if not segmented and (header.chunk_count > 1 or in_code) and header.image_size > armres.MAXIMUM_FEATURE_SIZE:
        sys.stderr.write("%s: warning: this %d byte image is over the %d bytes Palm OS documents for a feature memory "
                         "chunk, so it may be copied into the dynamic heap instead\n" % (arguments.output, header.image_size,
                                                                  armres.MAXIMUM_FEATURE_SIZE))
    if not arguments.quiet:
        print(armres.describe(image))


if __name__ == "__main__":
    main()
