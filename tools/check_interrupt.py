"""Checks that the interrupt of the tubes works while the flash is written: all its code has to be in the RAM or ROM, and it
must not read data from the flash. Otherwise the clock crashes the first time it saves something.

Usage: check_interrupt.py <ELF file> <riscv32-esp-elf-objdump>"""
import re
import subprocess
import sys

START = "NixieTubes::on_timer("
# The ESP32-C3's ROM and internal RAM for code
SAFE_CODE = (range(0x40000000, 0x40060000), range(0x4037C000, 0x403E0000))
# The upper 20 bits of an address in the flash (0x3C000000-0x3C7FFFFF for data, 0x42000000-0x427FFFFF for code)
FLASH_PAGES = (range(0x3C000, 0x3C800), range(0x42000, 0x42800))

FUNCTION = re.compile(r"^([0-9a-f]+) <(.+)>:$")
CALL = re.compile(r"\t(?:jal|j|jalr|call|tail)\t.*?\b([0-9a-f]{8}) <([^+]+?)(?:\+0x[0-9a-f]+)?>$")
# The drivers of ESP-IDF only call it for the message of an error that would be a bug here
IGNORED = {"esp_log"}
LOAD_UPPER = re.compile(r"\tlui\t\w+,0x([0-9a-f]+)$")


def read_functions(disassembly: str) -> dict[int, tuple[str, list[str]]]:
    """The name and the instructions of each function, by its address"""
    functions: dict[int, tuple[str, list[str]]] = {}
    instructions: list[str] = []
    for line in disassembly.splitlines():
        if match := FUNCTION.match(line):
            instructions = []
            functions[int(match[1], 16)] = (match[2], instructions)
        elif line:
            instructions.append(line)
    return functions


def find_problems(disassembly: str) -> list[str]:
    functions = read_functions(disassembly)
    starts = [address for address, (name, _) in functions.items() if START in name]
    if len(starts) != 1:
        return [f"{len(starts)} functions are called {START}...), expected one"]
    problems = []
    seen = set(starts)
    queue = [(starts[0], "the interrupt")]
    while queue:
        address, caller = queue.pop()
        name, instructions = functions.get(address, (hex(address), []))
        if not any(address in area for area in SAFE_CODE):
            problems.append(f"{name} at {address:#x} is in the flash, called by {caller}")
            continue
        for line in instructions:
            # not for the drivers, again because of the messages
            match = LOAD_UPPER.search(line) if address == starts[0] else None
            if match and any(int(match[1], 16) in area for area in FLASH_PAGES):
                problems.append(f"{name} uses the flash:{line}")
            if (match := CALL.search(line)) and match[2] not in {name, *IGNORED} and int(match[1], 16) not in seen:
                seen.add(int(match[1], 16))
                queue.append((int(match[1], 16), name))
    return problems


def main(elf: str, objdump: str) -> int:
    result = subprocess.run([objdump, "-dC", "--no-show-raw-insn", elf], check=True, capture_output=True, text=True)
    problems = find_problems(result.stdout)
    print(*problems or ["The interrupt doesn't use the flash"], sep="\n")
    return 1 if problems else 0


if __name__ == "__main__":  # pragma: no cover
    sys.exit(main(*sys.argv[1:]))
