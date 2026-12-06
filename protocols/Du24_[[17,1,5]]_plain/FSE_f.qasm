OPENQASM 3.0;
include "stdgates.inc";

qubit[17] data; qubit[4] syn; qubit[3] flag;
bit[16] m; bit[10] f;

// syn[0]: Z3 Z4 Z6 Z7 Z10 Z11 Z14 Z15
// syn[1]: Z1 Z2 Z3 Z4
// syn[2]: Z5 Z6 Z9 Z10
// syn[3]: Z1 Z3 Z5 Z6
reset syn; reset flag; h flag[0]; h flag[1]; h flag[2];
cx data[2],syn[0]; cx data[8],syn[2]; cx data[5],syn[3]; cx data[2],syn[1];
cx flag[1],syn[2]; cx flag[0],syn[0]; cx flag[2],syn[3]; cx data[3],syn[0];
cx flag[0],syn[1]; cx data[9],syn[2]; cx data[2],syn[3]; cx data[3],syn[1];
cx flag[1],syn[0]; cx data[5],syn[2]; cx data[0],syn[3]; cx data[14],syn[0];
cx flag[1],syn[2]; cx data[1],syn[1]; cx flag[2],syn[3]; cx data[13],syn[0];
cx flag[0],syn[1]; cx data[4],syn[2]; cx data[4],syn[3]; cx flag[2],syn[0];
cx data[0],syn[1]; cx data[10],syn[0]; cx data[6],syn[0]; cx flag[0],syn[0];
cx data[9],syn[0]; cx flag[2],syn[0]; cx flag[1],syn[0]; cx data[5],syn[0];
m[7]=measure syn[0]; m[0]=measure syn[1]; m[2]=measure syn[2]; m[1]=measure syn[3];
h flag[0]; h flag[1]; h flag[2];
f[0]=measure flag[0]; f[1]=measure flag[1]; f[2]=measure flag[2];
barrier data,syn,flag;

// syn[0]: Z11 Z12 Z15 Z16
// syn[1]: Z7 Z8 Z11 Z12
// syn[2]: Z8 Z12 Z16 Z17
// syn[3]: Z9 Z10 Z13 Z14
reset syn; reset flag[0]; reset flag[1]; h flag[0]; h flag[1];
cx data[10],syn[0]; cx data[7],syn[1]; cx data[15],syn[2]; cx data[12],syn[3];
cx flag[0],syn[0]; cx flag[1],syn[3]; cx data[11],syn[0]; cx flag[0],syn[1];
cx data[8],syn[3]; cx data[14],syn[0]; cx flag[0],syn[2]; cx data[6],syn[1];
cx data[13],syn[3]; cx flag[0],syn[0]; cx data[11],syn[2]; cx flag[1],syn[3];
cx data[11],syn[1]; cx data[15],syn[0]; cx data[16],syn[2]; cx data[9],syn[3];
cx flag[0],syn[1]; cx data[10],syn[1]; cx flag[0],syn[2]; cx data[7],syn[2];
m[5]=measure syn[0]; m[3]=measure syn[1]; m[6]=measure syn[2]; m[4]=measure syn[3];
h flag[0]; h flag[1];
f[3]=measure flag[0]; f[4]=measure flag[1];
barrier data,syn,flag;

// syn[0]: X3 X4 X6 X7 X10 X11 X14 X15
// syn[1]: X1 X2 X3 X4
// syn[2]: X5 X6 X9 X10
// syn[3]: X1 X3 X5 X6
reset syn; h syn[0]; h syn[1]; h syn[2]; h syn[3]; reset flag;
cx syn[0],data[2]; cx syn[2],data[8]; cx syn[3],data[5]; cx syn[1],data[2];
cx syn[2],flag[1]; cx syn[0],flag[0]; cx syn[3],flag[2]; cx syn[0],data[3];
cx syn[1],flag[0]; cx syn[2],data[9]; cx syn[3],data[2]; cx syn[1],data[3];
cx syn[0],flag[1]; cx syn[2],data[5]; cx syn[3],data[0]; cx syn[0],data[14];
cx syn[2],flag[1]; cx syn[1],data[1]; cx syn[3],flag[2]; cx syn[0],data[13];
cx syn[1],flag[0]; cx syn[2],data[4]; cx syn[3],data[4]; cx syn[0],flag[2];
cx syn[1],data[0]; cx syn[0],data[10]; cx syn[0],data[6]; cx syn[0],flag[0];
cx syn[0],data[9]; cx syn[0],flag[2]; cx syn[0],flag[1]; cx syn[0],data[5];
h syn[0]; h syn[1]; h syn[2]; h syn[3];
m[15]=measure syn[0]; m[8]=measure syn[1]; m[10]=measure syn[2]; m[9]=measure syn[3];
f[5]=measure flag[0]; f[6]=measure flag[1]; f[7]=measure flag[2];
barrier data,syn,flag;

// syn[0]: X11 X12 X15 X16
// syn[1]: X7 X8 X11 X12
// syn[2]: X8 X12 X16 X17
// syn[3]: X9 X10 X13 X14
reset syn; h syn[0]; h syn[1]; h syn[2]; h syn[3]; reset flag[0]; reset flag[1];
cx syn[0],data[10]; cx syn[1],data[7]; cx syn[2],data[15]; cx syn[3],data[12];
cx syn[0],flag[0]; cx syn[3],flag[1]; cx syn[0],data[11]; cx syn[1],flag[0];
cx syn[3],data[8]; cx syn[0],data[14]; cx syn[2],flag[0]; cx syn[1],data[6];
cx syn[3],data[13]; cx syn[0],flag[0]; cx syn[2],data[11]; cx syn[3],flag[1];
cx syn[1],data[11]; cx syn[0],data[15]; cx syn[2],data[16]; cx syn[3],data[9];
cx syn[1],flag[0]; cx syn[1],data[10]; cx syn[2],flag[0]; cx syn[2],data[7];
h syn[0]; h syn[1]; h syn[2]; h syn[3];
m[13]=measure syn[0]; m[11]=measure syn[1]; m[14]=measure syn[2]; m[12]=measure syn[3];
f[8]=measure flag[0]; f[9]=measure flag[1];
barrier data,syn,flag;
