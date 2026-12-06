OPENQASM 3.0;
include "stdgates.inc";

qubit[17] data; qubit[4] syn; qubit[2] flag;
bit[4] m; bit[2] f;

// syn[0]: X11 X12 X15 X16
// syn[1]: X7 X8 X11 X12
// syn[2]: X8 X12 X16 X17
// syn[3]: X9 X10 X13 X14
reset syn; h syn[0]; h syn[1]; h syn[2]; h syn[3]; reset flag;
cx syn[0],data[10]; cx syn[1],data[7]; cx syn[2],data[15]; cx syn[3],data[12];
cx syn[0],flag[0]; cx syn[3],flag[1]; cx syn[0],data[11]; cx syn[1],flag[0];
cx syn[3],data[8]; cx syn[0],data[14]; cx syn[2],flag[0]; cx syn[1],data[6];
cx syn[3],data[13]; cx syn[0],flag[0]; cx syn[2],data[11]; cx syn[3],flag[1];
cx syn[1],data[11]; cx syn[0],data[15]; cx syn[2],data[16]; cx syn[3],data[9];
cx syn[1],flag[0]; cx syn[1],data[10]; cx syn[2],flag[0]; cx syn[2],data[7];
h syn[0]; h syn[1]; h syn[2]; h syn[3]; m=measure syn; f=measure flag;
