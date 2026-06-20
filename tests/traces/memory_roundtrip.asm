.name memory_roundtrip
.reg R1 64
.reg R2 21
.reg R3 2

STORE R2, [R1 + 0]
LOAD R4, [R1 + 0]
MUL R5, R4, R3
STORE R5, [R1 + 8]
HALT
