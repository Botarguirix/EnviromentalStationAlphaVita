"""Tablas comunes de x64c.py y x64opt.py: registros, tamanos y condiciones."""
R64 = ['rax', 'rcx', 'rdx', 'rbx', 'rsp', 'rbp', 'rsi', 'rdi'] + ['r%d' % i for i in range(8, 16)]
REG = {}
for i, r in enumerate(R64):
    REG[r] = (r, 64, 0)
for r32, r in zip(['eax', 'ecx', 'edx', 'ebx', 'esp', 'ebp', 'esi', 'edi'], R64): REG[r32] = (r, 32, 0)
for r16, r in zip(['ax', 'cx', 'dx', 'bx', 'sp', 'bp', 'si', 'di'], R64): REG[r16] = (r, 16, 0)
for r8, r in zip(['al', 'cl', 'dl', 'bl', 'spl', 'bpl', 'sil', 'dil'], R64): REG[r8] = (r, 8, 0)
for r8, r in zip(['ah', 'ch', 'dh', 'bh'], R64[:4]): REG[r8] = (r, 8, 8)
for i in range(8, 16):
    REG['r%dd' % i] = ('r%d' % i, 32, 0); REG['r%dw' % i] = ('r%d' % i, 16, 0); REG['r%db' % i] = ('r%d' % i, 8, 0)
SZ = {'BYTE': 8, 'WORD': 16, 'DWORD': 32, 'QWORD': 64, 'XMMWORD': 128, 'TBYTE': 80, 'YMMWORD': 256}
U = {8: 'uint8_t', 16: 'uint16_t', 32: 'uint32_t', 64: 'uint64_t'}
S = {8: 'int8_t', 16: 'int16_t', 32: 'int32_t', 64: 'int64_t'}
MASK = {8: '0xffu', 16: '0xffffu', 32: '0xffffffffu', 64: '0xffffffffffffffffull'}
CC = {'e': 'zf', 'z': 'zf', 'ne': '!zf', 'nz': '!zf', 'b': 'cf', 'c': 'cf', 'nae': 'cf', 'ae': '!cf', 'nb': '!cf', 'nc': '!cf',
      'be': '(cf|zf)', 'na': '(cf|zf)', 'a': '!(cf|zf)', 'nbe': '!(cf|zf)', 'l': '(sf!=of)', 'nge': '(sf!=of)',
      'ge': '(sf==of)', 'nl': '(sf==of)', 'le': '(zf|(sf!=of))', 'ng': '(zf|(sf!=of))', 'g': '(!zf&&sf==of)', 'nle': '(!zf&&sf==of)',
      's': 'sf', 'ns': '!sf', 'p': 'pf', 'pe': 'pf', 'np': '!pf', 'po': '!pf', 'o': 'of', 'no': '!of'}
