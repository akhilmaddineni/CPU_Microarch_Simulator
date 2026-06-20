.name compression
.reg R1 0
.reg R2 256
.reg R4 0
.reg R10 8

.mem 0 1
.mem 8 1
.mem 16 1
.mem 24 2
.mem 32 2
.mem 40 3
.mem 48 3
.mem 56 3

loop:
LOAD R5, [R1 + 0]
BEQ R5, R4, same
STORE R4, [R2 + 0]
ADDI R2, R2, 8
ADDI R6, R0, 1
ADD R4, R5, R0
JMP advance

same:
ADDI R6, R6, 1

advance:
ADDI R1, R1, 8
ADDI R10, R10, -1
BNE R10, R0, loop
STORE R4, [R2 + 0]
HALT
