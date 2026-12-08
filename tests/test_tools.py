import glob
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
sys.path.insert(0, os.path.join(ROOT, "tests"))

import armres
import asm68k
import bitmap
import mkarm
import mkprc
import prc


def read_bytes(path):
    with open(path, "rb") as source:
        return source.read()


def read_text(path):
    with open(path) as source:
        return source.read()


def write_bytes(path, data):
    with open(path, "wb") as output:
        output.write(data)


def find_llvm():
    candidates = [os.environ.get("GRIMPALM_LLVM_ROOT"), os.path.join(ROOT, "llvm"),
                  os.path.expanduser("~/Development/misc/grimace/llvm"), "/opt/homebrew/opt/llvm"]
    for candidate in candidates:
        if candidate and os.path.exists(os.path.join(candidate, "bin", "clang")):
            return os.path.join(candidate, "bin")
    return None


def find_m68k_objdump():
    for candidate in ("/opt/homebrew/opt/binutils/bin/objdump", shutil.which("m68k-elf-objdump"), shutil.which("objdump")):
        if not candidate or not os.path.exists(candidate):
            continue
        result = subprocess.run([candidate, "--help"], capture_output=True, text=True)
        if "m68k" in result.stdout:
            return candidate
    return None


try:
    import fakepalm
except ImportError:
    fakepalm = None

LLVM = find_llvm()
M68K_OBJDUMP = find_m68k_objdump()
TARGET_FLAGS = ["--target=armv4t-none-eabi", "-marm", "-mfloat-abi=soft"]
C_FLAGS = TARGET_FLAGS + ["-fropi", "-frwpi", "-ffreestanding", "-nostdlibinc", "-ffunction-sections",
                          "-fdata-sections", "-fno-unwind-tables", "-fno-asynchronous-unwind-tables", "-Os",
                          "-fno-builtin", "-w", "-I", os.path.join(ROOT, "include")]
RUNTIME_SOURCES = (
    glob.glob(os.path.join(ROOT, "runtime", "*.c")) + glob.glob(os.path.join(ROOT, "runtime", "arm", "*.S"))
    + glob.glob(os.path.join(ROOT, "runtime", "palm", "*.c")) + glob.glob(os.path.join(ROOT, "runtime", "libc", "*.c"))
    + glob.glob(os.path.join(ROOT, "runtime", "compiler-rt", "*.c"))
    + glob.glob(os.path.join(ROOT, "runtime", "compiler-rt", "arm", "*.c"))
    + glob.glob(os.path.join(ROOT, "runtime", "compiler-rt", "arm", "*.S"))
)


def find_m68k_llvm():
    candidates = [os.environ.get("GRIMPALM_M68K_LLVM_ROOT"), os.path.expanduser("~/Development/misc/llvm-m68k")]
    for candidate in candidates:
        clang = candidate and os.path.join(candidate, "bin", "clang")
        if clang and os.path.exists(clang) and shutil.which("m68k-elf-ld"):
            result = subprocess.run([clang, "-print-targets"], capture_output=True, text=True)
            if "m68k" in result.stdout:
                return os.path.join(candidate, "bin")
    return None


M68K_LLVM = find_m68k_llvm()
M68K_C_FLAGS = ["--target=m68k-unknown-none-elf", "-mcpu=68000", "-ffixed-a5", "-mcmodel=medium", "-fno-pic",
                "-fno-vectorize", "-fno-slp-vectorize", "-ffreestanding", "-nostdlibinc", "-ffunction-sections",
                "-fdata-sections", "-Os", "-fno-builtin", "-w", "-I", os.path.join(ROOT, "include")]
M68K_ASM_FLAGS = ["--target=m68k-elf", "-fno-integrated-as", "-Wa,-m68000", "-I", os.path.join(ROOT, "include")]
M68K_LOADER_FLAGS = ["-fpic", "-mcmodel=small"]
M68K_RUNTIME_SOURCES = (
    glob.glob(os.path.join(ROOT, "runtime", "*.c")) + glob.glob(os.path.join(ROOT, "runtime", "m68k", "*.S"))
    + glob.glob(os.path.join(ROOT, "runtime", "palm", "*.c")) + glob.glob(os.path.join(ROOT, "runtime", "libc", "*.c"))
    + glob.glob(os.path.join(ROOT, "runtime", "compiler-rt", "*.c"))
    + glob.glob(os.path.join(ROOT, "runtime", "compiler-rt", "m68k", "*.S"))
)
M68K_RUNTIME_SOURCES = [source for source in M68K_RUNTIME_SOURCES if not os.path.basename(source).startswith("launcher")]


def compile_m68k_sources(directory, sources, loader_flags=M68K_LOADER_FLAGS):
    objects = []
    for index, source in enumerate(sources):
        output = os.path.join(directory, "%03d-%s.o" % (index, os.path.basename(source)))
        if source.endswith(".S"):
            flags = M68K_ASM_FLAGS
        elif os.path.basename(source) == "loader.c":
            flags = M68K_C_FLAGS + list(loader_flags)
        else:
            flags = M68K_C_FLAGS
        subprocess.run([os.path.join(M68K_LLVM, "clang")] + flags + ["-c", source, "-o", output], check=True)
        objects.append(output)
    return objects


def link_m68k(directory, objects, name, code_base=0, data_base=0x40000000):
    output = os.path.join(directory, name)
    command = ["m68k-elf-ld", "-q", "--gc-sections", "-z", "noexecstack", "--no-warn-rwx-segments",
               "--defsym=GRIMPALM_DATA_BASE=0x%x" % data_base]
    if code_base:
        command.append("--defsym=GRIMPALM_CODE_BASE=0x%x" % code_base)
    subprocess.run(command + ["-T", os.path.join(ROOT, "ld", "m68k.ld")] + objects + ["-o", output], check=True)
    return output


def compile_sources(directory, sources, extra_flags=(), position_flags=("-fropi", "-frwpi")):
    objects = []
    for index, source in enumerate(sources):
        output = os.path.join(directory, "%03d-%s.o" % (index, os.path.basename(source)))
        if source.endswith(".S"):
            flags = TARGET_FLAGS + ["-I", os.path.join(ROOT, "include")]
        else:
            flags = [flag for flag in C_FLAGS if flag not in ("-fropi", "-frwpi")] + list(position_flags) + list(extra_flags)
        subprocess.run([os.path.join(LLVM, "clang")] + flags + ["-c", source, "-o", output], check=True)
        objects.append(output)
    return objects


def link(directory, objects, name, code_base=0, data_base=0x40000000):
    output = os.path.join(directory, name)
    command = [os.path.join(LLVM, "ld.lld"), "-static", "--emit-relocs", "--gc-sections", "-T",
               os.path.join(ROOT, "ld", "arm.ld"), "--defsym=GRIMPALM_DATA_BASE=0x%x" % data_base]
    if code_base:
        command.append("--defsym=GRIMPALM_CODE_BASE=0x%x" % code_base)
    subprocess.run(command + objects + ["-o", output], check=True)
    return output


class PrcTests(unittest.TestCase):
    def test_round_trip(self):
        database = prc.Database("Round Trip", "appl", "Test", resources=[
            prc.Resource("code", 0, b"\0" * 24), prc.Resource("tAIN", 1000, b"Name\0"),
            prc.Resource("ARMC", 1, bytes(range(256)) * 3), prc.Resource("tver", 1000, b"1.0\0"),
        ], created=prc.palm_time(0))
        data = database.serialise()
        parsed = prc.parse(data)
        self.assertEqual(parsed.serialise(), data)
        self.assertEqual(parsed.name, "Round Trip")
        self.assertEqual(parsed.creator, b"Test")
        self.assertEqual([(r.kind, r.identifier, r.data) for r in parsed.resources],
                         [(r.kind, r.identifier, r.data) for r in database.resources])

    def test_header_layout(self):
        data = prc.Database("Layout", "appl", "Lay1", resources=[prc.Resource("tAIN", 1000, b"x\0")]).serialise()
        self.assertEqual(prc.HEADER_SIZE, 78)
        self.assertEqual(data[0x3C:0x40], b"appl")
        self.assertEqual(data[0x40:0x44], b"Lay1")
        self.assertEqual(struct.unpack_from(">H", data, 0x4C)[0], 1)
        kind, identifier, offset = struct.unpack_from(">4sHI", data, 0x4E)
        self.assertEqual((kind, identifier, offset), (b"tAIN", 1000, 0x4E + 10 + 2))

    def test_records_round_trip(self):
        database = prc.Database("Records", "DATA", "Test", records=[(0x40, 1, b"one"), (0, 2, b"two")],
                                app_info=b"info")
        data = database.serialise()
        self.assertEqual(prc.parse(data).serialise(), data)


class BitmapTests(unittest.TestCase):
    def test_family(self):
        pixels = [[(x * 8, y * 8, 128, 255 if (x + y) % 5 else 0) for x in range(32)] for y in range(22)]
        family = bitmap.build_family(pixels, 32, 22)
        entries = bitmap.parse_family(family)
        self.assertEqual([(e.version, e.width, e.height, e.pixel_size, e.density) for e in entries], [
            (1, 32, 22, 1, 72), (2, 32, 22, 16, 72), (3, 64, 44, 16, 144),
        ])
        self.assertTrue(entries[1].flags & bitmap.FLAG_DIRECT_COLOR)
        self.assertTrue(entries[2].flags & bitmap.FLAG_HAS_TRANSPARENCY)
        self.assertEqual(entries[2].offset - entries[1].offset - 16, len(bitmap.version_2_direct(
            bitmap.scale(pixels, 32, 22), 0)))

    def test_mono_row_bytes(self):
        row_bytes, data = bitmap.mono_bits([[(0, 0, 0, 255)] * 15] * 9)
        self.assertEqual(row_bytes, 2)
        self.assertEqual(data[:2], b"\xff\xfe")


class LauncherTests(unittest.TestCase):
    source = os.path.join(ROOT, "runtime", "m68k", "launcher.s")
    binary = os.path.join(ROOT, "runtime", "m68k", "launcher.bin")

    def test_binary_matches_source(self):
        code, _ = asm68k.assemble(read_text(self.source))
        self.assertEqual(code, read_bytes(self.binary))

    def test_variant_binaries_match_sources(self):
        for name in ("launcher_reset", "launcher_panel"):
            code, _ = asm68k.assemble(read_text(os.path.join(ROOT, "runtime", "m68k", name + ".s")))
            self.assertEqual(code, read_bytes(os.path.join(ROOT, "runtime", "m68k", name + ".bin")))

    @unittest.skipUnless(M68K_OBJDUMP, "needs an objdump with m68k")
    def test_disassembly_matches_source(self):
        result = subprocess.run([M68K_OBJDUMP, "-D", "-b", "binary", "-m", "m68k:68000", self.binary],
                                capture_output=True, text=True, check=True)
        disassembled = {}
        for line in result.stdout.splitlines():
            match = re.match(r"^\s*([0-9a-f]+):\t[0-9a-f ]+\t(.+)$", line)
            if match:
                disassembled[int(match.group(1), 16)] = " ".join(match.group(2).split())
        _, labels = asm68k.assemble(read_text(self.source))
        position = 0
        for statement in asm68k.statements(read_text(self.source)):
            if statement.endswith(":"):
                continue
            expected = statement
            mnemonic, _, operand = statement.partition(" ")
            if mnemonic in asm68k.WORD_BRANCHES:
                expected = "%s 0x%x" % (mnemonic, labels[operand])
            self.assertEqual(disassembled.get(position), expected, "at 0x%x" % position)
            position += asm68k.instruction_size(statement)

    def test_traps(self):
        code = read_bytes(self.binary)
        traps = [struct.unpack_from(">H", code, index + 2)[0] for index in range(0, len(code) - 2, 2)
                 if code[index:index + 2] == b"\x4e\x4f"]
        self.assertEqual(traps, [0xA08F, 0xA27B, 0xA27B, 0xA05F, 0xA021, 0xA45A, 0xA022, 0xA061, 0xA192, 0xA192,
                                 0xA090])


@unittest.skipUnless(LLVM, "needs clang and ld.lld")
class ArmImageTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.directory = tempfile.mkdtemp(prefix="grimpalm-test-")
        sources = RUNTIME_SOURCES + [os.path.join(ROOT, "tests", "relocations", "program.c")]
        cls.objects = compile_sources(cls.directory, sources)
        cls.elf = link(cls.directory, cls.objects, "program.elf")
        cls.image = mkarm.link_image(mkarm.Elf(read_bytes(cls.elf)), b"Test", b"ARMC", 1, 64000)

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.directory)

    def test_image_checks(self):
        header, problems = armres.check(self.image)
        self.assertEqual(problems, [])
        self.assertEqual(header.chunk_count, 1)
        self.assertEqual(armres.code(header.creator), "Test")

    def test_relocations_in_both_regions(self):
        header = armres.Header.unpack(self.image)
        locations = [location for location, _ in armres.relocations(self.image, header)]
        in_code = [location for location in locations if location & armres.RELOCATION_IN_CODE]
        self.assertGreaterEqual(len(in_code), 8)
        self.assertGreaterEqual(len(locations) - len(in_code), 5)

    def test_relocated_image_matches_a_link_at_other_bases(self):
        code_base = 0x00123400
        data_base = 0x00987650
        moved = link(self.directory, self.objects, "moved.elf", code_base=code_base, data_base=data_base)
        elf = mkarm.Elf(read_bytes(moved))
        expected_code = elf.contents(elf.section(".text"))
        expected_data = elf.contents(elf.section(".data")) + bytes(elf.section(".bss").size)
        code, data = armres.load(self.image, code_base, data_base)
        header_end = armres.HEADER_OFFSET + armres.HEADER_SIZE
        self.assertEqual(code[:armres.HEADER_OFFSET], expected_code[:armres.HEADER_OFFSET])
        self.assertEqual(code[header_end:], expected_code[header_end:])
        self.assertEqual(data, expected_data)

    def test_chunks(self):
        image = mkarm.link_image(mkarm.Elf(read_bytes(self.elf)), b"Test", b"ARMC", 1, 4096)
        header, problems = armres.check(image)
        self.assertEqual(problems, [])
        self.assertGreater(header.chunk_count, 2)
        self.assertEqual(b"".join(armres.chunks(image)), image)
        self.assertTrue(all(len(chunk) == 4096 for chunk in armres.chunks(image)[:-1]))
        with self.assertRaisesRegex(ValueError, "past the first"):
            mkarm.link_image(mkarm.Elf(read_bytes(self.elf)), b"Test", b"ARMC", 1, 1024)

    def test_loader_comes_first(self):
        elf = mkarm.Elf(read_bytes(self.elf))
        loader_end = elf.symbol("__grimpalm_loader_end").value
        for name in ("__grimpalm_load", "__grimpalm_unload", "__grimpalm_call_68k", "_start"):
            symbol = elf.symbol(name)
            self.assertLessEqual(symbol.value + symbol.size, loader_end, name)
        self.assertLess(loader_end, 4096)

    def test_position_dependent_code_is_rejected(self):
        directory = tempfile.mkdtemp(prefix="grimpalm-pic-", dir=self.directory)
        objects = compile_sources(directory, [os.path.join(ROOT, "tests", "relocations", "program.c")],
                                  position_flags=["-fPIC"])
        elf = link(directory, self.objects[:-1] + objects, "pic.elf")
        with self.assertRaisesRegex(ValueError, "not position independent"):
            mkarm.link_image(mkarm.Elf(read_bytes(elf)), b"Test", b"ARMC", 1, 64000)

    def test_prc(self):
        output = os.path.join(self.directory, "program.prc")
        image = os.path.join(self.directory, "program.arm")
        write_bytes(image, self.image)
        subprocess.run([sys.executable, os.path.join(ROOT, "tools", "mkprc.py"), output, "--arm", image,
                        "--name", "Program", "--creator", "Test", "--timestamp", str(prc.palm_time(0))],
                       check=True, capture_output=True)
        data = read_bytes(output)
        database = prc.parse(data)
        self.assertEqual(database.serialise(), data)
        self.assertEqual(database.resource("ARMC", 1).data, self.image)
        self.assertEqual(database.resource("code", 0).data, mkprc.CODE_ZERO)
        self.assertEqual(database.resource("code", 1).data, read_bytes(LauncherTests.binary))
        self.assertEqual(database.resource("tAIN", 1000).data, b"Program\0")
        self.assertEqual(database.kind, b"appl")
        self.assertEqual(database.resource("Smrt", 1000).data, b"\0\0\0\1")
        legacy = os.path.join(self.directory, "legacy.prc")
        subprocess.run([sys.executable, os.path.join(ROOT, "tools", "mkprc.py"), legacy, "--arm", image,
                        "--name", "Program", "--creator", "Test", "--legacy-input-area"],
                       check=True, capture_output=True)
        self.assertIsNone(prc.read(legacy).resource("Smrt", 1000))


@unittest.skipUnless(LLVM and fakepalm, "needs clang, ld.lld and the unicorn module")
class FakePalmTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.directory = tempfile.mkdtemp(prefix="grimpalm-fake-")
        sources = RUNTIME_SOURCES + [os.path.join(ROOT, "tests", "relocations", "program.c")]
        cls.elf = link(cls.directory, compile_sources(cls.directory, sources), "program.elf")

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.directory)

    def package(self, chunk_size, launcher=None):
        image = mkarm.link_image(mkarm.Elf(read_bytes(self.elf)), b"Test", b"ARMC", 1, chunk_size)
        path = os.path.join(self.directory, "program-%d.arm" % chunk_size)
        output = os.path.join(self.directory, "program-%d.prc" % chunk_size)
        write_bytes(path, image)
        options = ["--launcher", launcher] if launcher else []
        subprocess.run([sys.executable, os.path.join(ROOT, "tools", "mkprc.py"), output, "--arm", path,
                        "--name", "Program", "--creator", "Test", *options], check=True, capture_output=True)
        return prc.read(output), armres.Header.unpack(image)

    def test_one_chunk_with_code_relocations(self):
        database, header = self.package(64000)
        self.assertEqual(header.chunk_count, 1)
        for command, expected in ((0, 117), (1, 123)):
            fake = fakepalm.FakePalm(database)
            self.assertEqual(fake.run(command), expected)
            self.assertEqual(fake.feature_allocations, 1)
            self.assertFalse(fake.features)

    def test_system_use_only_traps_are_refused(self):
        self.assertIn(0xA017, fakepalm.SYSTEM_USE_ONLY_TRAPS)
        database, _ = self.package(64000)
        fake = fakepalm.FakePalm(database)
        fake.launch(0)
        used = {trap for trap, _ in fake.calls}
        self.assertFalse(used & (fakepalm.SYSTEM_USE_ONLY_TRAPS - fakepalm.ALLOWED_SYSTEM_USE_ONLY_TRAPS
                                 - {0xA08F, 0xA090}))

    def test_gathered_from_chunks(self):
        database, header = self.package(4096)
        self.assertGreater(header.chunk_count, 2)
        for command, expected in ((0, 117), (1, 123)):
            fake = fakepalm.FakePalm(database)
            self.assertEqual(fake.run(command), expected)
            self.assertFalse(fake.features)

    def test_large_image_falls_back_to_the_heap(self):
        database, header = self.package(4096)
        image = database.resource("ARMC", 1).data
        for large_features, location in ((False, 2), (True, 1)):
            fake = fakepalm.FakePalm(database, large_features=large_features)
            original = fakepalm.MAXIMUM_FEATURE_CHUNK
            fakepalm.MAXIMUM_FEATURE_CHUNK = 8192
            try:
                self.assertEqual(fake.run(0), 117)
            finally:
                fakepalm.MAXIMUM_FEATURE_CHUNK = original
            self.assertEqual(fake.feature_allocations, 1 if large_features else 0)
        self.assertGreater(header.image_size, 8192)

    def test_through_the_launcher(self):
        database, _ = self.package(4096)
        fake = fakepalm.FakePalm(database)
        self.assertEqual(fake.launch(0), 117)
        self.assertEqual(fake.alerts, [])
        traps = [trap for trap, _ in fake.calls]
        self.assertEqual(traps[0], 0xA08F)
        self.assertEqual(traps[-1], 0xA090)
        self.assertIn(0xA45A, traps)

    def test_launcher_ignores_other_launch_codes(self):
        database, _ = self.package(64000)
        fake = fakepalm.FakePalm(database)
        self.assertEqual(fake.launch(3), 0)
        self.assertEqual([trap for trap, _ in fake.calls], [0xA08F, 0xA090])

    def test_reset_launcher_also_runs_at_reset(self):
        database, _ = self.package(64000, os.path.join(ROOT, "runtime", "m68k", "launcher_reset.bin"))
        fake = fakepalm.FakePalm(database)
        fake.launch(5)
        self.assertIn(0xA45A, [trap for trap, _ in fake.calls])
        fake = fakepalm.FakePalm(database)
        self.assertEqual(fake.launch(3), 0)
        self.assertEqual([trap for trap, _ in fake.calls], [0xA08F, 0xA090])
        fake = fakepalm.FakePalm(database)
        self.assertEqual(fake.launch(0), 117)

    def test_panel_launcher_runs_for_panel_launch_codes(self):
        database, _ = self.package(64000, os.path.join(ROOT, "runtime", "m68k", "launcher_panel.bin"))
        for command in (13, 5):
            fake = fakepalm.FakePalm(database)
            fake.launch(command)
            self.assertIn(0xA45A, [trap for trap, _ in fake.calls])
        fake = fakepalm.FakePalm(database)
        self.assertEqual(fake.launch(3), 0)
        self.assertEqual([trap for trap, _ in fake.calls], [0xA08F, 0xA090])

    def test_launcher_refuses_old_systems(self):
        database, _ = self.package(64000)
        for rom_version, processor in ((0x04103000, 0x00030000), (0x05213000, 0x01000000)):
            fake = fakepalm.FakePalm(database, rom_version=rom_version, processor=processor)
            self.assertEqual(fake.launch(0), 0x050C)
            self.assertEqual(fake.alerts, [1000])
            self.assertNotIn(0xA45A, [trap for trap, _ in fake.calls])

    def test_launcher_reports_a_failed_load(self):
        database, _ = self.package(64000)
        fake = fakepalm.FakePalm(database, heap_limit=64)
        self.assertEqual(fake.launch(0), 0xFFFFFFFF)
        self.assertEqual(fake.alerts, [1001])

    def test_runs_twice_after_relocation(self):
        database, header = self.package(64000)
        image = database.resource("ARMC", 1).data
        into_data = sum(1 for location, value in armres.relocations(image, header)
                        if location & armres.RELOCATION_IN_CODE and value >= header.data_link_base)
        fake = fakepalm.FakePalm(database)
        self.assertEqual(fake.run(0), 117)
        writes = fake.storage_writes
        self.assertEqual(fake.run(0), 117)
        self.assertEqual(fake.storage_writes - writes, writes)
        self.assertGreater(into_data, 0)


@unittest.skipUnless(M68K_LLVM, "needs a clang with the M68k target and m68k-elf-ld")
class M68kImageTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.directory = tempfile.mkdtemp(prefix="grimpalm-m68k-")
        sources = M68K_RUNTIME_SOURCES + [os.path.join(ROOT, "tests", "relocations", "program.c")]
        cls.objects = compile_m68k_sources(cls.directory, sources)
        cls.elf = link_m68k(cls.directory, cls.objects, "program.elf")
        cls.image = cls.make_image(64000)

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.directory)

    @classmethod
    def make_image(cls, chunk_size):
        return mkarm.link_image(mkarm.Elf(read_bytes(cls.elf)), b"Test", b"code", 1, chunk_size)

    def package(self, chunk_size):
        path = os.path.join(self.directory, "program-%d.img" % chunk_size)
        output = os.path.join(self.directory, "program-%d.prc" % chunk_size)
        write_bytes(path, self.make_image(chunk_size))
        subprocess.run([sys.executable, os.path.join(ROOT, "tools", "mkprc.py"), output, "--image", path,
                        "--name", "Program", "--creator", "Test"], check=True, capture_output=True)
        return prc.read(output)

    def test_image_checks(self):
        header, problems = armres.check(self.image)
        self.assertEqual(problems, [])
        self.assertEqual(header.byte_order, armres.BIG_ENDIAN)
        self.assertEqual(armres.code(header.resource_type), "code")
        self.assertEqual(self.image[:2], b"\x60\x00")

    def test_relocated_image_matches_a_link_at_other_bases(self):
        code_base = 0x00123400
        data_base = 0x00987650
        moved = link_m68k(self.directory, self.objects, "moved.elf", code_base=code_base, data_base=data_base)
        elf = mkarm.Elf(read_bytes(moved))
        expected_code = elf.contents(elf.section(".text"))
        expected_data = elf.contents(elf.section(".data")) + bytes(elf.section(".bss").size)
        code, data = armres.load(self.image, code_base, data_base)
        table_end = armres.SEGMENT_TABLE_OFFSET + armres.SEGMENT_TABLE_SIZE
        self.assertEqual(code[:armres.HEADER_OFFSET], expected_code[:armres.HEADER_OFFSET])
        self.assertEqual(code[table_end:], expected_code[table_end:])
        self.assertEqual(data, expected_data)

    def test_segments(self):
        header = armres.Header.unpack(self.image)
        self.assertEqual(armres.segments(self.image, header), [(0, header.code_size)])
        image = self.make_image(16384)
        header, problems = armres.check(image)
        self.assertEqual(problems, [])
        spans = armres.segments(image, header)
        self.assertGreater(len(spans), 1)
        self.assertTrue(all(end - start <= 16384 for start, end in spans))
        self.assertEqual(b"".join(armres.chunks(image)[:-1]), image[:header.code_size])
        self.assertEqual(armres.chunks(image)[-1], image[header.data_offset:])

    def test_loader_comes_first(self):
        elf = mkarm.Elf(read_bytes(self.elf))
        loader_end = elf.symbol("__grimpalm_loader_end").value
        for name in ("_start", "__grimpalm_load", "__grimpalm_unload", "__grimpalm_m68k_call", "__grimpalm_call_68k",
                     "__mulsi3"):
            self.assertLess(elf.symbol(name).value, loader_end, name)
        self.assertLess(loader_end, 16384)

    def test_loader_without_fpic_is_rejected(self):
        directory = tempfile.mkdtemp(prefix="grimpalm-nopic-", dir=self.directory)
        loader = [source for source in M68K_RUNTIME_SOURCES if os.path.basename(source) == "loader.c"]
        objects = compile_m68k_sources(directory, loader, loader_flags=[])
        others = [path for path in self.objects if not path.endswith("-loader.c.o")]
        elf = link_m68k(directory, others + objects, "nopic.elf")
        with self.assertRaisesRegex(ValueError, "build it with -fpic"):
            mkarm.link_image(mkarm.Elf(read_bytes(elf)), b"Test", b"code", 1, 64000)

    def test_prc(self):
        database = self.package(64000)
        self.assertEqual([database.resource("code", index + 1).data for index in range(2)], armres.chunks(self.image))
        self.assertIsNone(database.resource("ARMC", 1))
        self.assertIsNone(database.resource("Talt", 1000))
        self.assertIsNone(database.resource("Smrt", 1000))
        self.assertIsNotNone(database.resource("Talt", 1001))

    @unittest.skipUnless(fakepalm, "needs the unicorn module")
    def test_runs_on_palm_os_4(self):
        for chunk_size in (64000, 16384):
            database = self.package(chunk_size)
            for command, expected in ((0, 117), (1, 0)):
                fake = fakepalm.FakePalm(database, rom_version=0x04003000, input_area="none")
                self.assertEqual(fake.launch(command), expected)
                self.assertFalse(fake.features)
                self.assertEqual(fake.alerts, [])

    @unittest.skipUnless(fakepalm, "needs the unicorn module")
    def test_falls_back_to_the_heap(self):
        database = self.package(16384)
        fake = fakepalm.FakePalm(database, rom_version=0x04003000, input_area="none")
        original = fakepalm.MAXIMUM_FEATURE_CHUNK
        fakepalm.MAXIMUM_FEATURE_CHUNK = 4096
        try:
            self.assertEqual(fake.launch(0), 117)
        finally:
            fakepalm.MAXIMUM_FEATURE_CHUNK = original
        self.assertEqual(fake.feature_allocations, 0)

    @unittest.skipUnless(fakepalm, "needs the unicorn module")
    def test_reports_a_failed_load(self):
        fake = fakepalm.FakePalm(self.package(64000), rom_version=0x04003000, heap_limit=64, input_area="none")
        self.assertEqual(fake.launch(0), 0xFFFFFFFF)
        self.assertEqual(fake.alerts, [1001])


if __name__ == "__main__":
    unittest.main()
