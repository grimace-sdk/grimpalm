import argparse
import struct
import sys

MAGIC = 0x6C615047
VERSION = 1
HEADER_OFFSET = 4
HEADER_FIELDS_FORMAT = "16I"
HEADER_SIZE = struct.calcsize("<" + HEADER_FIELDS_FORMAT)
LITTLE_ENDIAN = "<"
BIG_ENDIAN = ">"
RELOCATION_IN_CODE = 0x80000000
DEFAULT_CHUNK_SIZE = 64000
MAXIMUM_CHUNK_SIZE = 65000
MAXIMUM_FEATURE_SIZE = 65536
FIELDS = (
    "magic", "version", "image_size", "code_size", "data_offset", "data_size", "bss_size", "relocation_offset",
    "relocation_count", "chunk_count", "chunk_size", "resource_type", "first_resource_id", "creator",
    "data_link_base", "flags",
)
FLAG_STARTUP_ALERTS = 0x00000001
FLAG_SEGMENTED = 0x00000002
SEGMENT_TABLE_OFFSET = HEADER_OFFSET + HEADER_SIZE
SEGMENT_TABLE_SIZE = 64
MAXIMUM_SEGMENTS = 15
STARTUP_ALERT = 1002


class Header:
    def __init__(self, byte_order=LITTLE_ENDIAN, **fields):
        self.byte_order = byte_order
        for name in FIELDS:
            setattr(self, name, fields[name])

    def pack(self):
        return struct.pack(self.byte_order + HEADER_FIELDS_FORMAT, *(getattr(self, name) for name in FIELDS))

    @classmethod
    def unpack(cls, image):
        if len(image) < HEADER_OFFSET + HEADER_SIZE:
            raise ValueError("%d bytes is too short for a grimpalm image" % len(image))
        for byte_order in (LITTLE_ENDIAN, BIG_ENDIAN):
            values = struct.unpack_from(byte_order + HEADER_FIELDS_FORMAT, image, HEADER_OFFSET)
            header = cls(byte_order, **dict(zip(FIELDS, values)))
            if header.magic == MAGIC:
                break
        else:
            raise ValueError("no grimpalm image header")
        if header.version != VERSION:
            raise ValueError("image format %d, not %d" % (header.version, VERSION))
        return header


def code(value):
    return struct.pack(">I", value).decode("latin-1")


def relocations(image, header):
    for index in range(header.relocation_count):
        yield struct.unpack_from(header.byte_order + "II", image, header.relocation_offset + index * 8)


def segments(image, header):
    if not header.flags & FLAG_SEGMENTED:
        return []
    count = struct.unpack_from(header.byte_order + "I", image, SEGMENT_TABLE_OFFSET)[0]
    if not 1 <= count <= MAXIMUM_SEGMENTS:
        raise ValueError("%d code segments, not 1 to %d" % (count, MAXIMUM_SEGMENTS))
    starts = struct.unpack_from(header.byte_order + "%dI" % count, image, SEGMENT_TABLE_OFFSET + 4)
    return [(start, starts[index + 1] if index + 1 < count else header.code_size) for index, start in enumerate(starts)]


def check(image):
    header = Header.unpack(image)
    problems = []
    if header.image_size != len(image):
        problems.append("image size %d, header says %d" % (len(image), header.image_size))
    if header.code_size > header.data_offset or header.data_offset % 4:
        problems.append("data at %d overlaps the code or is unaligned" % header.data_offset)
    if header.data_offset + header.data_size > header.relocation_offset or header.relocation_offset % 4:
        problems.append("relocations at %d overlap the data or are unaligned" % header.relocation_offset)
    if header.relocation_offset + header.relocation_count * 8 != len(image):
        problems.append("relocation table does not end the image")
    if header.flags & FLAG_SEGMENTED:
        spans = segments(image, header)
        if header.chunk_count != len(spans) + 1:
            problems.append("%d chunks for %d code segments and the data" % (header.chunk_count, len(spans)))
        previous = 0
        for start, end in spans:
            if start != previous or start % 2 or end <= start or end - start > header.chunk_size:
                problems.append("code segment 0x%x to 0x%x is out of order, odd or over %d bytes" % (
                    start, end, header.chunk_size))
            previous = end
        if len(image) - header.data_offset > header.chunk_size:
            problems.append("the data and relocations are %d bytes, over %d" % (
                len(image) - header.data_offset, header.chunk_size))
    elif header.chunk_count != max(1, -(-len(image) // header.chunk_size)):
        problems.append("%d chunks of %d bytes do not cover %d bytes" % (
            header.chunk_count, header.chunk_size, len(image)))
    if header.data_size < 76:
        problems.append("the data is too small to hold the runtime context")
    for location, value in relocations(image, header):
        if location & RELOCATION_IN_CODE:
            offset = location & ~RELOCATION_IN_CODE
            if offset + 4 > header.code_size:
                problems.append("code relocation at 0x%x is past the code" % offset)
            if offset < HEADER_OFFSET + HEADER_SIZE:
                problems.append("code relocation at 0x%x is inside the header" % offset)
        elif location + 4 > header.data_size:
            problems.append("data relocation at 0x%x is past the initialised data" % location)
        if value >= header.data_link_base:
            if value - header.data_link_base > header.data_size + header.bss_size:
                problems.append("relocation value 0x%x is past the data and bss" % value)
        elif value > header.code_size:
            problems.append("relocation value 0x%x is past the code" % value)
    return header, problems


def load(image, code_base, data_base):
    header = Header.unpack(image)
    code = bytearray(image[:header.code_size])
    data = bytearray(image[header.data_offset:header.data_offset + header.data_size])
    data.extend(bytes(header.bss_size))
    for location, value in relocations(image, header):
        if value >= header.data_link_base:
            value = data_base + value - header.data_link_base
        else:
            value = code_base + value
        if location & RELOCATION_IN_CODE:
            struct.pack_into(header.byte_order + "I", code, location & ~RELOCATION_IN_CODE, value & 0xFFFFFFFF)
        else:
            struct.pack_into(header.byte_order + "I", data, location, value & 0xFFFFFFFF)
    return bytes(code), bytes(data)


def chunks(image):
    header = Header.unpack(image)
    if header.flags & FLAG_SEGMENTED:
        return [image[start:end] for start, end in segments(image, header)] + [image[header.data_offset:]]
    return [image[offset:offset + header.chunk_size] for offset in range(0, len(image), header.chunk_size)]


def describe(image):
    try:
        header, problems = check(image)
    except ValueError as error:
        return "invalid grimpalm image: %s" % error
    in_code = sum(1 for location, _ in relocations(image, header) if location & RELOCATION_IN_CODE)
    text = "grimpalm image: code %d, data %d, bss %d, %d relocations (%d in code), %d %s chunk%s" % (
        header.code_size, header.data_size, header.bss_size, header.relocation_count, in_code, header.chunk_count,
        code(header.resource_type), "" if header.chunk_count == 1 else "s")
    if header.flags & FLAG_SEGMENTED and not problems:
        text += " (%d code segments and the data)" % len(segments(image, header))
    if problems:
        text += "; " + "; ".join(problems)
    return text


def main():
    parser = argparse.ArgumentParser(description="Check a grimpalm code image")
    parser.add_argument("image")
    parser.add_argument("--relocations", action="store_true", help="list the relocations")
    arguments = parser.parse_args()
    image = open(arguments.image, "rb").read()
    header, problems = check(image)
    print(describe(image))
    print("creator %s, resource %s %d" % (code(header.creator), code(header.resource_type), header.first_resource_id))
    if arguments.relocations:
        for location, value in relocations(image, header):
            region = "code" if location & RELOCATION_IN_CODE else "data"
            target = "data+0x%x" % (value - header.data_link_base) if value >= header.data_link_base else "code+0x%x" % value
            print("  %s+0x%06x -> %s" % (region, location & ~RELOCATION_IN_CODE, target))
    if problems:
        sys.exit(1)


if __name__ == "__main__":
    main()
