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
        if data[:4] != b"\x7fELF" or data[4] != 1 or data[5] != 1:
            raise ValueError("not a 32-bit little-endian ELF")
        machine = struct.unpack_from("<H", data, 0x12)[0]
        if machine != EM_ARM:
            raise ValueError("ELF machine %d is not ARM" % machine)
        self.data = data
        section_offset = struct.unpack_from("<I", data, 0x20)[0]
        entry_size, count, names_index = struct.unpack_from("<HHH", data, 0x2E)
        raw = [struct.unpack_from("<IIIIIIIIII", data, section_offset + entry_size * index) for index in range(count)]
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
                name_offset, value, size, info, _, section_index = struct.unpack_from("<IIIBBH", data, position)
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

    def relocations(self):
        for section in self.sections:
            if section.kind == SHT_RELA:
                raise ValueError("%s: RELA relocations are not supported" % section.name)
            if section.kind != SHT_REL:
                continue
            target = self.sections[section.info]
            if not target.allocated:
                continue
            for position in range(section.offset, section.offset + section.size, 8):
                offset, info = struct.unpack_from("<II", self.data, position)
                yield target, offset, info & 0xFF, info >> 8


def symbol_description(elf, symbol_index):
    if not elf.symbols or symbol_index >= len(elf.symbols):
        return "symbol %d" % symbol_index
    symbol = elf.symbols[symbol_index]
    if symbol.name:
        return symbol.name
    if 0 < symbol.section_index < len(elf.sections):
        return elf.sections[symbol.section_index].name
    return "symbol %d" % symbol_index


def link_image(elf, creator, resource_type, first_resource_id, chunk_size, flags=0):
    data_section = elf.section(".data")
    text_section = elf.section(".text")
    if not text_section or not data_section:
        raise ValueError("the ELF needs .text and .data, as ld/arm.ld lays them out")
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

    relocations = []
    for target, offset, kind, symbol_index in elf.relocations():
        if kind in POSITION_INDEPENDENT_TYPES:
            continue
        if kind == R_ARM_SBREL32:
            symbol = elf.symbols[symbol_index]
            if symbol.section_index not in (SHN_UNDEF, SHN_ABS) and symbol.value < data_base:
                raise ValueError("R_ARM_SBREL32 at 0x%x refers to %s, which is not in .data or .bss" % (
                    offset, symbol_description(elf, symbol_index)))
            continue
        if kind not in ABSOLUTE_TYPES:
            raise ValueError("%s at 0x%x in %s, against %s, is not position independent: build with -fropi -frwpi" % (
                RELOCATION_NAMES.get(kind, "relocation type %d" % kind), offset, target.name,
                symbol_description(elf, symbol_index)))
        symbol = elf.symbols[symbol_index]
        if symbol.section_index in (SHN_UNDEF, SHN_ABS):
            continue
        if offset < data_base:
            value = struct.unpack_from("<I", code, offset)[0]
            relocations.append((offset | armres.RELOCATION_IN_CODE, value))
        else:
            value = struct.unpack_from("<I", data, offset - data_base)[0]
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
        image.extend(struct.pack("<II", location, value))
    loader_end = elf.symbol("__grimpalm_loader_end")
    if not loader_end:
        raise ValueError("__grimpalm_loader_end is missing: link with ld/arm.ld")
    if loader_end.value > chunk_size:
        raise ValueError("the loader ends at %d, past the first %d byte chunk" % (loader_end.value, chunk_size))
    chunk_count = max(1, (len(image) + chunk_size - 1) // chunk_size)
    header = armres.Header(
        magic=armres.MAGIC, version=armres.VERSION, image_size=len(image), code_size=len(code),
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
    parser = argparse.ArgumentParser(description="Turn a linked ARM ELF into a grimpalm code image")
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
    if (header.chunk_count > 1 or in_code) and header.image_size > armres.MAXIMUM_FEATURE_SIZE:
        sys.stderr.write("%s: warning: this %d byte image is over the %d bytes Palm OS documents for a feature memory "
                         "chunk, so it may be copied into the dynamic heap instead\n" % (arguments.output, header.image_size,
                                                                  armres.MAXIMUM_FEATURE_SIZE))
    if not arguments.quiet:
        print(armres.describe(image))


if __name__ == "__main__":
    main()
