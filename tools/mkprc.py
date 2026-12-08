import argparse
import os
import struct
import sys

import armres
import bitmap
import prc

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEFAULT_LAUNCHER = os.path.join(ROOT, "runtime", "m68k", "launcher.bin")
CODE_ZERO = bytes.fromhex("00000030" "00000018" "00000008" "00000020" "0000" "3f3c" "0001" "a9f0")
DATA_ZERO = bytes.fromhex(
    "0000001f" "00000000" "00" "00000028" "00" "00000028" "00" "000000000000000000000000" "000000000000000000000000"
)
ALERT_INFORMATION = 0
ALERT_ERROR = 3
ALERT_REQUIRES_ARM = 1000
ALERT_NO_MEMORY = 1001
APPLICATION_ICON = 1000
SMALL_ICON = 1001
SMART_AIA_AWARE = 1
MESSAGE_ALERT = 1003
LARGE_ICON_SIZE = (32, 22)
SMALL_ICON_SIZE = (15, 9)


def alert(title, message, button="OK", kind=ALERT_ERROR):
    return struct.pack(">HHHH", kind, 0, 1, 0) + b"\0".join(
        text.encode("latin-1") for text in (title, message, button)
    ) + b"\0"


def string_resource(text):
    return text.encode("latin-1") + b"\0"


def preferences(stack_size, heap_size, priority=30):
    return struct.pack(">HII", priority, stack_size, heap_size)


def default_icon_pixels(width, height):
    pixels = []
    for y in range(height):
        row = []
        for x in range(width):
            border = x < 2 or y < 2 or x >= width - 2 or y >= height - 2
            if border:
                row.append((24, 32, 64, 255))
            else:
                row.append((40 + 180 * x // width, 90 + 120 * y // height, 200, 255))
        pixels.append(row)
    return pixels


def icon_family(path, size):
    width, height = size
    if path:
        pixels = bitmap.read_png(path)
    else:
        pixels = default_icon_pixels(width * 4, height * 4)
    return bitmap.build_family(pixels, width, height)


def build(arguments):
    image = open(arguments.arm, "rb").read()
    header, problems = armres.check(image)
    if problems:
        raise ValueError("%s: %s" % (arguments.arm, "; ".join(problems)))
    if armres.code(header.creator) != arguments.creator:
        raise ValueError("%s was made for creator %s, not %s" % (
            arguments.arm, armres.code(header.creator), arguments.creator))
    m68k = header.byte_order == armres.BIG_ENDIAN
    expected_type = "code" if m68k else "ARMC"
    if armres.code(header.resource_type) != expected_type or header.first_resource_id != 1:
        raise ValueError("the image must be in %s 1 onwards, not %s %d" % (
            expected_type, armres.code(header.resource_type), header.first_resource_id))
    resources = [
        prc.Resource("code", 0, CODE_ZERO),
        prc.Resource("data", 0, DATA_ZERO),
        prc.Resource("pref", 0, preferences(arguments.stack_size, arguments.heap_size)),
    ]
    if not m68k:
        resources.insert(1, prc.Resource("code", 1, open(arguments.launcher, "rb").read()))
    for index, chunk in enumerate(armres.chunks(image)):
        resources.append(prc.Resource(expected_type, header.first_resource_id + index, chunk))
    resources += [
        prc.Resource("tAIN", 1000, string_resource(arguments.name)),
        prc.Resource("tver", 1000, string_resource(arguments.version)),
        prc.Resource("tAIB", APPLICATION_ICON, icon_family(arguments.icon, LARGE_ICON_SIZE)),
        prc.Resource("tAIB", SMALL_ICON, icon_family(arguments.small_icon or arguments.icon, SMALL_ICON_SIZE)),
    ]
    if not m68k:
        resources.append(prc.Resource("Talt", ALERT_REQUIRES_ARM,
                                      alert(arguments.name, "%s needs Palm OS 5 on an ARM processor." % arguments.name)))
    resources.append(prc.Resource("Talt", ALERT_NO_MEMORY,
                                  alert(arguments.name, "There is not enough memory to start %s." % arguments.name)))
    resources.append(prc.Resource("Talt", MESSAGE_ALERT, alert(arguments.name, "^1^2^3", kind=ALERT_INFORMATION)))
    if not arguments.legacy_input_area and not m68k:
        resources.append(prc.Resource("Smrt", 1000, struct.pack(">I", SMART_AIA_AWARE)))
    if header.flags & armres.FLAG_STARTUP_ALERTS:
        resources.append(prc.Resource("Talt", armres.STARTUP_ALERT, alert(arguments.name, "Step: ^1", kind=ALERT_INFORMATION)))
    for kind, identifier, path in arguments.resource or []:
        resources.append(prc.Resource(kind, int(identifier), open(path, "rb").read()))
    seen = set()
    for resource in resources:
        key = (resource.kind, resource.identifier)
        if key in seen:
            raise ValueError("two %s %d resources" % (resource.kind.decode("latin-1"), resource.identifier))
        seen.add(key)
    database = prc.Database(
        arguments.database_name or arguments.name, arguments.type, arguments.creator, resources=resources,
        attributes=prc.ATTRIBUTE_RESOURCE_DATABASE | prc.ATTRIBUTE_BACKUP, created=arguments.timestamp,
    )
    return database


def main():
    parser = argparse.ArgumentParser(description="Package a grimpalm ARM or m68k image as a Palm OS application (.prc)")
    parser.add_argument("output")
    parser.add_argument("--arm", "--image", dest="arm", required=True, help="the code image from tools/mkarm.py")
    parser.add_argument("--name", required=True, help="the name the launcher shows")
    parser.add_argument("--creator", required=True)
    parser.add_argument("--type", default="appl")
    parser.add_argument("--database-name", help="the database name, the launcher name by default")
    parser.add_argument("--version", default="1.0")
    parser.add_argument("--icon", help="PNG for the launcher icon, scaled to 32x22 and 64x44")
    parser.add_argument("--small-icon", help="PNG for the list view icon, scaled to 15x9 and 30x18")
    parser.add_argument("--launcher", default=DEFAULT_LAUNCHER)
    parser.add_argument("--legacy-input-area", action="store_true",
                        help="leave out the 'Smrt' resource, so palmOne devices keep the input area open and locked")
    parser.add_argument("--stack-size", type=int, default=4096)
    parser.add_argument("--heap-size", type=int, default=4096)
    parser.add_argument("--timestamp", type=int, help="creation time as a Palm OS timestamp, for reproducible output")
    parser.add_argument("--resource", nargs=3, action="append", metavar=("TYPE", "ID", "FILE"),
                        help="add a resource from a file")
    arguments = parser.parse_args()
    if len(arguments.creator) != 4 or len(arguments.type) != 4:
        sys.exit("creator and type are four characters")
    try:
        database = build(arguments)
    except (ValueError, OSError) as error:
        sys.exit(str(error))
    database.write(arguments.output)
    print("%s: %d resources, %d bytes" % (arguments.output, len(database.resources), len(database.serialise())))


if __name__ == "__main__":
    main()
