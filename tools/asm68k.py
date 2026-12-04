import argparse
import sys

INSTRUCTIONS = {
    "linkw %fp,#-16": "4e56fff0",
    "moveml %d3/%a2-%a3,%sp@-": "48e71030",
    "moveml %sp@+,%d3/%a2-%a3": "4cdf0c08",
    "pea %fp@(-4)": "486efffc",
    "pea %fp@(-8)": "486efff8",
    "pea %fp@(-12)": "486efff4",
    "pea %fp@(-16)": "486efff0",
    "trap #15": "4e4f",
    "lea %sp@(10),%sp": "4fef000a",
    "lea %sp@(12),%sp": "4fef000c",
    "tstw %d0": "4a40",
    "tstw %a0@": "4a50",
    "cmpiw #5,%a0@": "0c500005",
    "cmpiw #13,%a0@": "0c50000d",
    "moveq #0,%d0": "7000",
    "moveq #0,%d3": "7600",
    "moveq #-1,%d1": "72ff",
    "moveq #-1,%d3": "76ff",
    "moveal %fp@(-4),%a0": "206efffc",
    "moveal %a0,%a2": "2448",
    "moveal %a0,%a3": "2648",
    "movew #1,%sp@-": "3f3c0001",
    "movew #2,%sp@-": "3f3c0002",
    "movew #1000,%sp@-": "3f3c03e8",
    "movew #1001,%sp@-": "3f3c03e9",
    "movel #1886615923,%sp@-": "2f3c70737973",
    "movel #1095912771,%sp@-": "2f3c41524d43",
    "movel #1292,%d3": "263c0000050c",
    "movel %fp@(-4),%sp@-": "2f2efffc",
    "movel %fp@(-8),%sp@-": "2f2efff8",
    "movel %fp@(-12),%sp@-": "2f2efff4",
    "movel %fp@(-16),%d0": "202efff0",
    "movel %a2,%d0": "200a",
    "movel %a2,%sp@-": "2f0a",
    "movel %a3,%sp@-": "2f0b",
    "movel %d0,%d3": "2600",
    "movel %d3,%d0": "2003",
    "cmpil #83886080,%fp@(-16)": "0cae05000000fff0",
    "cmpl %d1,%d3": "b681",
    "andil #15728640,%d0": "028000f00000",
    "addql #2,%sp": "548f",
    "addql #4,%sp": "588f",
    "addql #6,%sp": "5c8f",
    "addql #8,%sp": "508f",
    "unlk %fp": "4e5e",
    "rts": "4e75",
}
WORD_BRANCHES = {"braw": 0x6000, "bcsw": 0x6500, "bnew": 0x6600, "beqw": 0x6700}


def statements(source):
    for line in source.splitlines():
        line = " ".join(line.split())
        if line:
            yield line


def instruction_size(statement):
    mnemonic = statement.split()[0]
    if mnemonic in WORD_BRANCHES:
        return 4
    if mnemonic == ".short":
        return 2
    if statement not in INSTRUCTIONS:
        raise ValueError("%r is not one of the forms this assembler knows" % statement)
    return len(INSTRUCTIONS[statement]) // 2


def assemble(source):
    labels = {}
    position = 0
    for statement in statements(source):
        if statement.endswith(":"):
            labels[statement[:-1]] = position
        else:
            position += instruction_size(statement)
    output = bytearray()
    for statement in statements(source):
        if statement.endswith(":"):
            continue
        mnemonic, _, operand = statement.partition(" ")
        if mnemonic in WORD_BRANCHES:
            displacement = labels[operand] - (len(output) + 2)
            output += WORD_BRANCHES[mnemonic].to_bytes(2, "big") + (displacement & 0xFFFF).to_bytes(2, "big")
        elif mnemonic == ".short":
            output += int(operand, 0).to_bytes(2, "big")
        else:
            output += bytes.fromhex(INSTRUCTIONS[statement])
    return bytes(output), labels


def main():
    parser = argparse.ArgumentParser(description="Assemble runtime/m68k/launcher.s, which uses only the forms listed here")
    parser.add_argument("source")
    parser.add_argument("output")
    parser.add_argument("--check", action="store_true", help="fail unless the output already matches")
    arguments = parser.parse_args()
    code, _ = assemble(open(arguments.source).read())
    if arguments.check:
        if open(arguments.output, "rb").read() != code:
            sys.exit("%s does not match %s" % (arguments.output, arguments.source))
        print("%s matches %s, %d bytes" % (arguments.output, arguments.source, len(code)))
        return
    with open(arguments.output, "wb") as output:
        output.write(code)


if __name__ == "__main__":
    main()
