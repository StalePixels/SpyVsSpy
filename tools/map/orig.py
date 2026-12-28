"""The memory of the original as it runs, from the tape in original/."""
import os

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
TAPE = os.path.join(ROOT, 'original', 'SPYVSPY1.TAP')
# the first address, the offset in the file, the length
BLOCKS = [(0xB000, 116, 80), (0x4000, 221, 7168), (0x5DC0, 7414, 41535)]
file = open(TAPE, 'rb').read()
mem = bytearray(65536)
for at, offset, length in BLOCKS[1:]:
    mem[at:at + length] = file[offset:offset + length]


def word(a):
    return mem[a] | mem[a + 1] << 8


def offset_of(a):
    """The place of an address in the file."""
    for at, offset, length in BLOCKS[1:]:
        if at <= a < at + length:
            return offset + a - at
    raise ValueError('0x%04X is not on the tape' % a)
