import argparse
import struct
import sys
import time

HEADER_FORMAT = ">32sHHIIIIII4s4sIIH"
HEADER_SIZE = struct.calcsize(HEADER_FORMAT)
RESOURCE_ENTRY_FORMAT = ">4sHI"
RESOURCE_ENTRY_SIZE = struct.calcsize(RESOURCE_ENTRY_FORMAT)
RECORD_ENTRY_FORMAT = ">IB3s"
RECORD_ENTRY_SIZE = struct.calcsize(RECORD_ENTRY_FORMAT)
PALM_EPOCH_OFFSET = 2082844800

ATTRIBUTE_RESOURCE_DATABASE = 0x0001
ATTRIBUTE_READ_ONLY = 0x0002
ATTRIBUTE_APP_INFO_DIRTY = 0x0004
ATTRIBUTE_BACKUP = 0x0008
ATTRIBUTE_OK_TO_INSTALL_NEWER = 0x0010
ATTRIBUTE_RESET_AFTER_INSTALL = 0x0020
ATTRIBUTE_COPY_PREVENTION = 0x0040
ATTRIBUTE_STREAM = 0x0080
ATTRIBUTE_HIDDEN = 0x0100
ATTRIBUTE_LAUNCHABLE_DATA = 0x0200
ATTRIBUTE_BUNDLE = 0x0800
ATTRIBUTE_OPEN = 0x8000

ATTRIBUTE_NAMES = {
    ATTRIBUTE_RESOURCE_DATABASE: "resource",
    ATTRIBUTE_READ_ONLY: "read-only",
    ATTRIBUTE_APP_INFO_DIRTY: "app-info-dirty",
    ATTRIBUTE_BACKUP: "backup",
    ATTRIBUTE_OK_TO_INSTALL_NEWER: "ok-to-install-newer",
    ATTRIBUTE_RESET_AFTER_INSTALL: "reset-after-install",
    ATTRIBUTE_COPY_PREVENTION: "copy-prevention",
    ATTRIBUTE_STREAM: "stream",
    ATTRIBUTE_HIDDEN: "hidden",
    ATTRIBUTE_LAUNCHABLE_DATA: "launchable-data",
    ATTRIBUTE_BUNDLE: "bundle",
    ATTRIBUTE_OPEN: "open",
}


def four_character_code(value):
    if isinstance(value, bytes):
        encoded = value
    else:
        encoded = value.encode("latin-1")
    if len(encoded) != 4:
        raise ValueError("%r is not a four character code" % value)
    return encoded


def palm_time(unix_time=None):
    if unix_time is None:
        unix_time = int(time.time())
    return (int(unix_time) + PALM_EPOCH_OFFSET) & 0xFFFFFFFF


class Resource:
    def __init__(self, kind, identifier, data):
        self.kind = four_character_code(kind)
        self.identifier = identifier
        self.data = bytes(data)

    def __repr__(self):
        return "Resource(%r, %d, %d bytes)" % (self.kind.decode("latin-1"), self.identifier, len(self.data))


class Database:
    def __init__(self, name, kind, creator, resources=None, records=None, attributes=None, version=1,
                 created=None, modified=None, backed_up=0, modification_number=0, app_info=None,
                 sort_info=None, unique_id_seed=0):
        self.name = name
        self.kind = four_character_code(kind)
        self.creator = four_character_code(creator)
        self.resources = list(resources or [])
        self.records = list(records or [])
        if attributes is None:
            attributes = ATTRIBUTE_RESOURCE_DATABASE if records is None else 0
        self.attributes = attributes
        self.version = version
        self.created = palm_time() if created is None else created
        self.modified = self.created if modified is None else modified
        self.backed_up = backed_up
        self.modification_number = modification_number
        self.app_info = app_info
        self.sort_info = sort_info
        self.unique_id_seed = unique_id_seed

    @property
    def is_resource_database(self):
        return bool(self.attributes & ATTRIBUTE_RESOURCE_DATABASE)

    def resource(self, kind, identifier):
        kind = four_character_code(kind)
        for resource in self.resources:
            if resource.kind == kind and resource.identifier == identifier:
                return resource
        return None

    def serialise(self):
        name = self.name.encode("latin-1")
        if len(name) > 31:
            raise ValueError("database name %r is longer than 31 bytes" % self.name)
        if self.is_resource_database:
            entries = self.resources
            entry_size = RESOURCE_ENTRY_SIZE
        else:
            entries = self.records
            entry_size = RECORD_ENTRY_SIZE
        offset = HEADER_SIZE + entry_size * len(entries) + 2
        app_info_offset = 0
        sort_info_offset = 0
        blocks = []
        if self.app_info is not None:
            app_info_offset = offset
            blocks.append(self.app_info)
            offset += len(self.app_info)
        if self.sort_info is not None:
            sort_info_offset = offset
            blocks.append(self.sort_info)
            offset += len(self.sort_info)
        table = bytearray()
        for entry in entries:
            if self.is_resource_database:
                table += struct.pack(RESOURCE_ENTRY_FORMAT, entry.kind, entry.identifier, offset)
                blocks.append(entry.data)
                offset += len(entry.data)
            else:
                attributes, unique_id, data = entry
                table += struct.pack(RECORD_ENTRY_FORMAT, offset, attributes, unique_id.to_bytes(3, "big"))
                blocks.append(data)
                offset += len(data)
        header = struct.pack(
            HEADER_FORMAT, name.ljust(32, b"\0"), self.attributes, self.version, self.created, self.modified,
            self.backed_up, self.modification_number, app_info_offset, sort_info_offset, self.kind,
            self.creator, self.unique_id_seed, 0, len(entries),
        )
        return header + bytes(table) + b"\0\0" + b"".join(blocks)

    def write(self, path):
        with open(path, "wb") as output:
            output.write(self.serialise())


def parse(data):
    if len(data) < HEADER_SIZE:
        raise ValueError("%d bytes is too short for a database header" % len(data))
    (name, attributes, version, created, modified, backed_up, modification_number, app_info_offset,
     sort_info_offset, kind, creator, unique_id_seed, next_list, count) = struct.unpack_from(HEADER_FORMAT, data, 0)
    if next_list:
        raise ValueError("chained record lists are not supported")
    database = Database(
        name.split(b"\0", 1)[0].decode("latin-1"), kind, creator, attributes=attributes, version=version,
        created=created, modified=modified, backed_up=backed_up, modification_number=modification_number,
        unique_id_seed=unique_id_seed,
    )
    offsets = []
    position = HEADER_SIZE
    if database.is_resource_database:
        for index in range(count):
            entry_kind, identifier, offset = struct.unpack_from(RESOURCE_ENTRY_FORMAT, data, position)
            offsets.append((offset, ("resource", entry_kind, identifier)))
            position += RESOURCE_ENTRY_SIZE
    else:
        for index in range(count):
            offset, record_attributes, unique_id = struct.unpack_from(RECORD_ENTRY_FORMAT, data, position)
            offsets.append((offset, ("record", record_attributes, int.from_bytes(unique_id, "big"))))
            position += RECORD_ENTRY_SIZE
    if app_info_offset:
        offsets.append((app_info_offset, ("app_info",)))
    if sort_info_offset:
        offsets.append((sort_info_offset, ("sort_info",)))
    boundaries = sorted({offset for offset, _ in offsets} | {len(data)})
    for offset, entry in offsets:
        if offset > len(data):
            raise ValueError("%s at offset %d is past the end of the file" % (entry, offset))
        end = next(boundary for boundary in boundaries if boundary > offset) if offset < len(data) else offset
        block = data[offset:end]
        if entry[0] == "resource":
            database.resources.append(Resource(entry[1], entry[2], block))
        elif entry[0] == "record":
            database.records.append((entry[1], entry[2], block))
        elif entry[0] == "app_info":
            database.app_info = block
        else:
            database.sort_info = block
    return database


def read(path):
    with open(path, "rb") as source:
        return parse(source.read())


def describe_attributes(attributes):
    names = [name for flag, name in ATTRIBUTE_NAMES.items() if attributes & flag]
    return ", ".join(names) if names else "none"


def describe_time(value):
    if value == 0:
        return "never"
    unix_time = value - PALM_EPOCH_OFFSET
    if unix_time < 0:
        return "0x%08x" % value
    return time.strftime("%Y-%m-%d %H:%M:%S", time.gmtime(unix_time))


def describe_resource(resource):
    data = resource.data
    kind = resource.kind
    if kind in (b"tAIN", b"tver", b"tSTR") and data.endswith(b"\0"):
        return repr(data[:-1].decode("latin-1"))
    if kind == b"pref" and len(data) == 10:
        priority, stack, heap = struct.unpack(">HII", data)
        return "priority %d, stack %d, heap %d" % (priority, stack, heap)
    if kind == b"code" and resource.identifier == 0 and len(data) >= 16:
        above, below, table_size, table_offset = struct.unpack_from(">IIII", data)
        return "above A5 %d, below A5 %d, jump table %d at %d" % (above, below, table_size, table_offset)
    if kind in (b"Tbmp", b"tAIB") and len(data) >= 16:
        return "; ".join(describe_bitmap_family(data))
    if kind == b"ARMC" and resource.identifier == 1 and data[4:8] == b"GPal":
        return describe_arm_header(data)
    return data[:16].hex(" ") + (" ..." if len(data) > 16 else "")


def describe_bitmap_family(data):
    import bitmap
    return [entry.describe() for entry in bitmap.parse_family(data)]


def describe_arm_header(data):
    import armres
    return armres.describe(data)


def dump(database, output=sys.stdout, show_hex=False):
    output.write("name        %s\n" % database.name)
    output.write("type        %s\n" % database.kind.decode("latin-1"))
    output.write("creator     %s\n" % database.creator.decode("latin-1"))
    output.write("attributes  0x%04x (%s)\n" % (database.attributes, describe_attributes(database.attributes)))
    output.write("version     %d\n" % database.version)
    output.write("created     %s\n" % describe_time(database.created))
    output.write("modified    %s\n" % describe_time(database.modified))
    output.write("backed up   %s\n" % describe_time(database.backed_up))
    if database.app_info is not None:
        output.write("app info    %d bytes\n" % len(database.app_info))
    if database.sort_info is not None:
        output.write("sort info   %d bytes\n" % len(database.sort_info))
    if database.is_resource_database:
        output.write("resources   %d\n" % len(database.resources))
        for resource in database.resources:
            output.write("  %s %5d %7d  %s\n" % (
                resource.kind.decode("latin-1"), resource.identifier, len(resource.data), describe_resource(resource)
            ))
            if show_hex:
                write_hex(resource.data, output)
    else:
        output.write("records     %d\n" % len(database.records))
        for attributes, unique_id, data in database.records:
            output.write("  id %06x attributes 0x%02x %7d bytes\n" % (unique_id, attributes, len(data)))
            if show_hex:
                write_hex(data, output)


def write_hex(data, output):
    for offset in range(0, len(data), 16):
        line = data[offset:offset + 16]
        output.write("    %06x  %-48s %s\n" % (
            offset, line.hex(" "), "".join(chr(byte) if 32 <= byte < 127 else "." for byte in line)
        ))


def main():
    parser = argparse.ArgumentParser(description="Dump, extract or check a Palm OS .prc or .pdb")
    commands = parser.add_subparsers(dest="command", required=True)
    dump_command = commands.add_parser("dump", help="list the header and resources")
    dump_command.add_argument("database")
    dump_command.add_argument("--hex", action="store_true", help="hex dump each resource")
    extract_command = commands.add_parser("extract", help="write one resource's bytes to a file")
    extract_command.add_argument("database")
    extract_command.add_argument("kind")
    extract_command.add_argument("identifier", type=int)
    extract_command.add_argument("output")
    check_command = commands.add_parser("check", help="parse and rewrite, and fail unless the bytes match")
    check_command.add_argument("database")
    arguments = parser.parse_args()
    if arguments.command == "dump":
        dump(read(arguments.database), show_hex=arguments.hex)
    elif arguments.command == "extract":
        resource = read(arguments.database).resource(arguments.kind, arguments.identifier)
        if resource is None:
            sys.exit("%s has no %s %d" % (arguments.database, arguments.kind, arguments.identifier))
        with open(arguments.output, "wb") as output:
            output.write(resource.data)
    else:
        original = open(arguments.database, "rb").read()
        rewritten = parse(original).serialise()
        if rewritten != original:
            mismatch = next(
                (index for index, (left, right) in enumerate(zip(original, rewritten)) if left != right),
                min(len(original), len(rewritten)),
            )
            sys.exit("%s: rewrite differs at byte %d (%d bytes, rewritten %d)" % (
                arguments.database, mismatch, len(original), len(rewritten)
            ))
        print("%s: %d bytes round-trip" % (arguments.database, len(original)))


if __name__ == "__main__":
    main()
