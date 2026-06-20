.name sorting
.reg R1 0
.reg R10 3

.mem 0 9
.mem 8 3
.mem 16 7
.mem 24 1

outer:
LOAD R2, [R1 + 0]
LOAD R3, [R1 + 8]
BLT R3, R2, swap01

after01:
LOAD R4, [R1 + 8]
LOAD R5, [R1 + 16]
BLT R5, R4, swap12

after12:
LOAD R6, [R1 + 16]
LOAD R7, [R1 + 24]
BLT R7, R6, swap23

after23:
ADDI R10, R10, -1
BNE R10, R0, outer
HALT

swap01:
STORE R3, [R1 + 0]
STORE R2, [R1 + 8]
JMP after01

swap12:
STORE R5, [R1 + 8]
STORE R4, [R1 + 16]
JMP after12

swap23:
STORE R7, [R1 + 16]
STORE R6, [R1 + 24]
JMP after23
