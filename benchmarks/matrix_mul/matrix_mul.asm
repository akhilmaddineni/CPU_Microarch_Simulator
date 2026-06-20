.name matrix_mul
.reg R1 0
.reg R2 64
.reg R3 128
.reg R10 4

.mem 0 1
.mem 8 2
.mem 16 3
.mem 24 4
.mem 64 5
.mem 72 6
.mem 80 7
.mem 88 8

loop:
LOAD R4, [R1 + 0]
LOAD R5, [R2 + 0]
MUL R6, R4, R5
STORE R6, [R3 + 0]
ADDI R1, R1, 8
ADDI R2, R2, 8
ADDI R3, R3, 8
ADDI R10, R10, -1
BNE R10, R0, loop
HALT
