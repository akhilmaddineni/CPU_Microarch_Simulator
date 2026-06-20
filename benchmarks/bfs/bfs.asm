.name bfs
.reg R1 256
.reg R2 512
.reg R7 1
.reg R10 4

.mem 256 1000
.mem 264 1008
.mem 272 1016
.mem 280 1024

.mem 1000 2000
.mem 1008 2008
.mem 1016 2016
.mem 1024 2024

.mem 2000 0
.mem 2008 1
.mem 2016 0
.mem 2024 0

loop:
LOAD R3, [R1 + 0]
LOAD R4, [R3 + 0]
LOAD R5, [R4 + 0]
BEQ R5, R0, enqueue
JMP advance

enqueue:
STORE R4, [R2 + 0]
STORE R7, [R4 + 0]
ADDI R2, R2, 8

advance:
ADDI R1, R1, 8
ADDI R10, R10, -1
BNE R10, R0, loop
HALT
