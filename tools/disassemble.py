#!/usr/bin/env python3
"""Reads the game's code. Needs: pip install capstone

  disassemble.py game.nes 0 F3E1 F46F     lists bank 0 from $F3E1 to $F46F
  disassemble.py game.nes find 0452       finds the instructions that use $0452, in every bank
"""
import sys
from capstone import CS_ARCH_MOS65XX, CS_MODE_LITTLE_ENDIAN, CS_MODE_MOS65XX_6502, Cs

BANK = 0x8000
CPU = Cs(CS_ARCH_MOS65XX, CS_MODE_LITTLE_ENDIAN | CS_MODE_MOS65XX_6502)

# every instruction with a 16-bit address, but for jumps
ABSOLUTE = bytes.fromhex('0d0e191d1e2c2d2e393d3e4d4e595d5e6d6e797d7e8c8d8e999dacadaebcbdbeb9cccdced9dddeecedeef9fdfe')


def instruction(code, addr):
    """(length, text) of the instruction at addr; anything else is shown as data."""
    at = addr - BANK
    for i in CPU.disasm(code[at:at + 3], addr, 1):
        return i.size, f'{i.bytes.hex():8} {i.mnemonic} {i.op_str}'
    return 1, f'{code[at]:02x}       .byte'


def show(code, start, end):
    while start < end:
        size, text = instruction(code, start)
        print(f'{start:04X}  {text}')
        start += size


def find(banks, address):
    want = address.to_bytes(2, 'little')
    for number, code in enumerate(banks):
        for at in range(len(code) - 2):
            if code[at] in ABSOLUTE and code[at + 1:at + 3] == want:
                print(f'bank {number}  {BANK + at:04X}  {instruction(code, BANK + at)[1]}')


def main():
    if len(sys.argv) not in (4, 5):
        sys.exit(__doc__)
    with open(sys.argv[1], 'rb') as f:
        prg = f.read()[16:]
    banks = [prg[i:i + BANK] for i in range(0, len(prg) - BANK + 1, BANK)]
    if sys.argv[2] == 'find':
        find(banks, int(sys.argv[3], 16))
    else:
        show(banks[int(sys.argv[2])], int(sys.argv[3], 16), int(sys.argv[4], 16))


if __name__ == '__main__':
    main()
