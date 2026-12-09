import argparse
import re
import subprocess
import sys

import mkarm

STT_FUNC = 2
INSTRUCTION = re.compile(r"^\s*([0-9a-f]+):\s+((?:[0-9a-f]{4} ?)+)\s+(.*)$")
BRANCH = re.compile(r"^(?:b[a-z]{2}|bra|bsr)[sw]? ([0-9a-f]+)")


def functions(elf_path):
    elf = mkarm.Elf(open(elf_path, "rb").read())
    return sorted((symbol.value, symbol.value + symbol.size, symbol.name) for symbol in elf.symbols
                  if symbol.info & 0xF == STT_FUNC and symbol.size)


def problems(elf_path, objdump):
    found = []
    for start, end, name in functions(elf_path):
        result = subprocess.run([objdump, "-d", "--architecture=m68k:68000", "--start-address=%d" % start,
                                 "--stop-address=%d" % end, elf_path], capture_output=True, text=True, check=True)
        previous = ""
        for line in result.stdout.splitlines():
            match = INSTRUCTION.match(line)
            if not match:
                continue
            address, words, text = int(match.group(1), 16), match.group(2).split(), match.group(3).strip()
            opcode = int(words[0], 16)
            branch = BRANCH.match(text)
            if text.startswith(".short") and previous != "trap #15":
                found.append("%s+0x%x (0x%x): %s is not a 68000 instruction" % (name, address - start, address, text))
            elif opcode & 0xF000 == 0x6000 and opcode & 0xFF == 0xFF:
                found.append("%s+0x%x (0x%x): %s is a 68020 branch with a 32-bit displacement" % (
                    name, address - start, address, " ".join(words)))
            elif branch and int(branch.group(1), 16) & 1:
                found.append("%s+0x%x (0x%x): %s branches to an odd address" % (name, address - start, address, text))
            previous = " ".join(text.split())
    return found


def main():
    parser = argparse.ArgumentParser(description="Report instructions in an m68k ELF that the 68000 can't run")
    parser.add_argument("elf", nargs="+")
    parser.add_argument("--objdump", default="m68k-elf-objdump")
    arguments = parser.parse_args()
    failed = False
    for path in arguments.elf:
        found = problems(path, arguments.objdump)
        print("%s: %d functions checked, %d problems" % (path, len(functions(path)), len(found)))
        for problem in found:
            print("  " + problem)
        failed |= bool(found)
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
