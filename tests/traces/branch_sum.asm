.name branch_sum
.reg R1 0
.reg R2 1
.reg R3 5

loop:
ADD R1, R1, R2
ADDI R2, R2, 1
BLT R2, R3, loop
HALT
