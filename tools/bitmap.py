import argparse
import struct
import sys
import zlib

DENSITY_LOW = 72
DENSITY_DOUBLE = 144
FLAG_COMPRESSED = 0x8000
FLAG_HAS_COLOR_TABLE = 0x4000
FLAG_HAS_TRANSPARENCY = 0x2000
FLAG_DIRECT_COLOR = 0x0400
PIXEL_FORMAT_INDEXED = 0
PIXEL_FORMAT_565 = 1
PIXEL_FORMAT_565_LITTLE_ENDIAN = 2
PIXEL_FORMAT_INDEXED_LITTLE_ENDIAN = 3
PIXEL_FORMAT_NAMES = {0: "indexed", 1: "565", 2: "565le", 3: "indexed-le"}
SEPARATOR_PIXEL_SIZE = 0xFF
VERSION_3_HEADER_SIZE = 24
TRANSPARENT_565 = 0xF81F


class Entry:
    def __init__(self, offset, version, width, height, row_bytes, flags, pixel_size, density, pixel_format):
        self.offset = offset
        self.version = version
        self.width = width
        self.height = height
        self.row_bytes = row_bytes
        self.flags = flags
        self.pixel_size = pixel_size
        self.density = density
        self.pixel_format = pixel_format

    def describe(self):
        text = "v%d %dx%d %dbpp" % (self.version, self.width, self.height, self.pixel_size)
        if self.version == 3:
            text += " density %d %s" % (self.density, PIXEL_FORMAT_NAMES.get(self.pixel_format, "?"))
        if self.flags & FLAG_COMPRESSED:
            text += " compressed"
        if self.flags & FLAG_HAS_TRANSPARENCY:
            text += " transparent"
        return text


def parse_family(data):
    entries = []
    offset = 0
    while offset + 16 <= len(data):
        width, height, row_bytes, flags, pixel_size, version = struct.unpack_from(">hhHHBB", data, offset)
        if version == 3:
            size, pixel_format, _, _, density, _, next_offset = struct.unpack_from(">BBBBHII", data, offset + 10)
            entries.append(Entry(offset, 3, width, height, row_bytes, flags, pixel_size, density, pixel_format))
            if not next_offset:
                break
            offset += next_offset
            continue
        next_words = struct.unpack_from(">H", data, offset + 10)[0] if version else 0
        if version == 1 and pixel_size == SEPARATOR_PIXEL_SIZE:
            offset += 16
            continue
        entries.append(Entry(offset, version, width, height, row_bytes, flags, pixel_size or 1, DENSITY_LOW, 0))
        if not next_words:
            break
        offset += next_words * 4
    return entries


def read_png(path):
    data = open(path, "rb").read()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError("%s is not a PNG" % path)
    position = 8
    compressed = bytearray()
    palette = []
    transparency = b""
    width = height = bit_depth = colour_type = interlace = None
    while position < len(data):
        length, kind = struct.unpack_from(">I4s", data, position)
        body = data[position + 8:position + 8 + length]
        position += 12 + length
        if kind == b"IHDR":
            width, height, bit_depth, colour_type, _, _, interlace = struct.unpack(">IIBBBBB", body)
        elif kind == b"PLTE":
            palette = [tuple(body[index:index + 3]) for index in range(0, len(body), 3)]
        elif kind == b"tRNS":
            transparency = body
        elif kind == b"IDAT":
            compressed += body
        elif kind == b"IEND":
            break
    if bit_depth != 8 or interlace:
        raise ValueError("%s: only 8-bit, non-interlaced PNGs are supported" % path)
    channels = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}[colour_type]
    raw = zlib.decompress(bytes(compressed))
    stride = width * channels
    rows = []
    previous = bytearray(stride)
    position = 0
    for _ in range(height):
        filter_type = raw[position]
        line = bytearray(raw[position + 1:position + 1 + stride])
        position += 1 + stride
        for index in range(stride):
            left = line[index - channels] if index >= channels else 0
            up = previous[index]
            upper_left = previous[index - channels] if index >= channels else 0
            if filter_type == 1:
                line[index] = (line[index] + left) & 0xFF
            elif filter_type == 2:
                line[index] = (line[index] + up) & 0xFF
            elif filter_type == 3:
                line[index] = (line[index] + (left + up) // 2) & 0xFF
            elif filter_type == 4:
                estimate = left + up - upper_left
                distances = (abs(estimate - left), abs(estimate - up), abs(estimate - upper_left))
                predictor = (left, up, upper_left)[distances.index(min(distances))]
                line[index] = (line[index] + predictor) & 0xFF
        rows.append(line)
        previous = line
    pixels = []
    for line in rows:
        row = []
        for x in range(width):
            sample = line[x * channels:(x + 1) * channels]
            if colour_type == 0:
                row.append((sample[0], sample[0], sample[0], 255))
            elif colour_type == 2:
                row.append((sample[0], sample[1], sample[2], 255))
            elif colour_type == 3:
                index = sample[0]
                alpha = transparency[index] if index < len(transparency) else 255
                row.append(palette[index] + (alpha,))
            elif colour_type == 4:
                row.append((sample[0], sample[0], sample[0], sample[1]))
            else:
                row.append(tuple(sample))
        pixels.append(row)
    return pixels


def scale(pixels, width, height):
    source_height = len(pixels)
    source_width = len(pixels[0])
    return [
        [pixels[y * source_height // height][x * source_width // width] for x in range(width)]
        for y in range(height)
    ]


def to_565(red, green, blue):
    return ((red >> 3) << 11) | ((green >> 2) << 5) | (blue >> 3)


def is_transparent(pixel):
    return pixel[3] < 128


def has_transparency(pixels):
    return any(is_transparent(pixel) for row in pixels for pixel in row)


def pixel_565(pixel):
    if is_transparent(pixel):
        return TRANSPARENT_565
    value = to_565(pixel[0], pixel[1], pixel[2])
    return value ^ 0x0001 if value == TRANSPARENT_565 else value


def mono_bits(pixels):
    width = len(pixels[0])
    row_bytes = (width + 15) // 16 * 2
    data = bytearray()
    for row in pixels:
        line = bytearray(row_bytes)
        for x, pixel in enumerate(row):
            luminance = (pixel[0] * 299 + pixel[1] * 587 + pixel[2] * 114) // 1000
            if not is_transparent(pixel) and luminance < 128:
                line[x // 8] |= 0x80 >> (x % 8)
        data += line
    return row_bytes, bytes(data)


def direct_bits(pixels):
    width = len(pixels[0])
    row_bytes = width * 2
    data = bytearray()
    for row in pixels:
        for pixel in row:
            data += struct.pack(">H", pixel_565(pixel))
    return row_bytes, bytes(data)


def version_1_mono(pixels, next_words):
    row_bytes, data = mono_bits(pixels)
    header = struct.pack(">hhHHBBHHH", len(pixels[0]), len(pixels), row_bytes, 0, 1, 1, next_words, 0, 0)
    return header + data


def version_2_direct(pixels, next_words):
    row_bytes, data = direct_bits(pixels)
    flags = FLAG_DIRECT_COLOR
    if has_transparency(pixels):
        flags |= FLAG_HAS_TRANSPARENCY
    header = struct.pack(">hhHHBBHBBH", len(pixels[0]), len(pixels), row_bytes, flags, 16, 2, next_words, 0, 0, 0)
    transparent = TRANSPARENT_565
    direct_info = struct.pack(
        ">BBBBBBBB", 5, 6, 5, 0, 0,
        (transparent >> 11) << 3, ((transparent >> 5) & 0x3F) << 2, (transparent & 0x1F) << 3,
    )
    return header + direct_info + data


def version_3_direct(pixels, density, next_bytes):
    row_bytes, data = direct_bits(pixels)
    flags = FLAG_DIRECT_COLOR
    if has_transparency(pixels):
        flags |= FLAG_HAS_TRANSPARENCY
    header = struct.pack(
        ">hhHHBBBBBBHII", len(pixels[0]), len(pixels), row_bytes, flags, 16, 3, VERSION_3_HEADER_SIZE,
        PIXEL_FORMAT_565, 0, 0, density, TRANSPARENT_565, next_bytes,
    )
    return header + data


def pad_to_words(data):
    return data + b"\0" * (-len(data) % 4)


def separator():
    return struct.pack(">hhHHBBHHH", 0, 0, 0, 0, SEPARATOR_PIXEL_SIZE, 1, 0, 0, 0)


def build_family(pixels, width, height):
    low = scale(pixels, width, height)
    high = scale(pixels, width * 2, height * 2)
    direct_low = pad_to_words(version_2_direct(low, 0))
    mono_length = len(pad_to_words(version_1_mono(low, 0)))
    mono = pad_to_words(version_1_mono(low, mono_length // 4))
    direct_low = pad_to_words(version_2_direct(low, len(direct_low) // 4))
    direct_high = version_3_direct(high, DENSITY_DOUBLE, 0)
    return mono + direct_low + separator() + direct_high


def main():
    parser = argparse.ArgumentParser(description="Make a Palm OS bitmap family (Tbmp, tAIB) from a PNG")
    parser.add_argument("png")
    parser.add_argument("output")
    parser.add_argument("--size", required=True, help="low density size, such as 32x22 or 15x9")
    arguments = parser.parse_args()
    width, height = (int(part) for part in arguments.size.lower().split("x"))
    family = build_family(read_png(arguments.png), width, height)
    with open(arguments.output, "wb") as output:
        output.write(family)
    for entry in parse_family(family):
        sys.stdout.write("%s\n" % entry.describe())


if __name__ == "__main__":
    main()
