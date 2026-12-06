OPENQASM 3.0;
include "stdgates.inc";

qubit[19] data; qubit[3] syn; qubit[2] flag;
bit[18] m; bit[12] f;

// syn[0]: Z1 Z2 Z5 Z6 Z8 Z9
// syn[1]: Z1 Z2 Z3 Z4
// syn[2]: Z1 Z3 Z5 Z7
reset syn; reset flag; h flag[0]; h flag[1];
cx data[1],syn[0]; cx flag[1],syn[0];
cx data[8],syn[0]; cx flag[0],syn[0]; cx data[7],syn[0];
cx data[1],syn[1]; cx data[4],syn[2];
cx flag[1],syn[1]; cx flag[0],syn[2];
cx data[5],syn[0]; cx data[3],syn[1]; cx data[0],syn[2];
cx data[2],syn[1]; cx data[2],syn[2];
cx flag[1],syn[1]; cx flag[0],syn[2];
cx data[0],syn[1]; cx flag[1],syn[0];
cx data[6],syn[2]; cx data[4],syn[0];
cx flag[0],syn[0]; cx data[0],syn[0];
m[6]=measure syn[0]; m[0]=measure syn[1]; m[1]=measure syn[2];
h flag[0]; h flag[1];
f[0]=measure flag[0]; f[1]=measure flag[1];
barrier data,syn,flag;

// syn[0]: Z8 Z9 Z10 Z11 Z16 Z17
// syn[1]: Z16 Z17 Z18 Z19
// syn[2]: Z6 Z9 Z16 Z19
reset syn; reset flag; h flag[0]; h flag[1];
cx data[16],syn[0]; cx flag[1],syn[0];
cx data[10],syn[0]; cx flag[0],syn[0]; cx data[9],syn[0];
cx data[16],syn[1]; cx data[8],syn[2];
cx flag[1],syn[1]; cx flag[0],syn[2];
cx data[7],syn[0]; cx data[17],syn[1]; cx data[15],syn[2];
cx data[18],syn[1]; cx data[18],syn[2];
cx flag[1],syn[1]; cx flag[0],syn[2];
cx data[15],syn[1]; cx flag[1],syn[0];
cx data[5],syn[2]; cx data[8],syn[0];
cx flag[0],syn[0]; cx data[15],syn[0];
m[7]=measure syn[0]; m[4]=measure syn[1]; m[3]=measure syn[2];
h flag[0]; h flag[1];
f[2]=measure flag[0]; f[3]=measure flag[1];
barrier data,syn,flag;

// syn[0]: Z5 Z7 Z8 Z11 Z12 Z13
// syn[1]: Z12 Z13 Z14 Z15
// syn[2]: Z10 Z11 Z12 Z15
reset syn; reset flag; h flag[0]; h flag[1];
cx data[12],syn[0]; cx flag[1],syn[0];
cx data[7],syn[0]; cx flag[0],syn[0]; cx data[4],syn[0];
cx data[12],syn[1]; cx data[10],syn[2];
cx flag[1],syn[1]; cx flag[0],syn[2];
cx data[6],syn[0]; cx data[13],syn[1]; cx data[11],syn[2];
cx data[14],syn[1]; cx data[14],syn[2];
cx flag[1],syn[1]; cx flag[0],syn[2];
cx data[11],syn[1]; cx flag[1],syn[0];
cx data[9],syn[2]; cx data[10],syn[0];
cx flag[0],syn[0]; cx data[11],syn[0];
m[8]=measure syn[0]; m[2]=measure syn[1]; m[5]=measure syn[2];
h flag[0]; h flag[1];
f[4]=measure flag[0]; f[5]=measure flag[1];
barrier data,syn,flag;

// syn[0]: X1 X2 X5 X6 X8 X9
// syn[1]: X1 X2 X3 X4
// syn[2]: X1 X3 X5 X7
reset syn; h syn[0]; h syn[1]; h syn[2]; reset flag;
cx syn[0],data[1]; cx syn[0],flag[1];
cx syn[0],data[8]; cx syn[0],flag[0]; cx syn[0],data[7];
cx syn[1],data[1]; cx syn[2],data[4];
cx syn[1],flag[1]; cx syn[2],flag[0];
cx syn[0],data[5]; cx syn[1],data[3]; cx syn[2],data[0];
cx syn[1],data[2]; cx syn[2],data[2];
cx syn[1],flag[1]; cx syn[2],flag[0];
cx syn[1],data[0]; cx syn[0],flag[1];
cx syn[2],data[6]; cx syn[0],data[4];
cx syn[0],flag[0]; cx syn[0],data[0];
h syn[0]; h syn[1]; h syn[2];
m[15]=measure syn[0]; m[9]=measure syn[1]; m[10]=measure syn[2];
f[6]=measure flag[0]; f[7]=measure flag[1];
barrier data,syn,flag;

// syn[0]: X8 X9 X10 X11 X16 X17
// syn[1]: X16 X17 X18 X19
// syn[2]: X6 X9 X16 X19
reset syn; h syn[0]; h syn[1]; h syn[2]; reset flag;
cx syn[0],data[16]; cx syn[0],flag[1];
cx syn[0],data[10]; cx syn[0],flag[0]; cx syn[0],data[9];
cx syn[1],data[16]; cx syn[2],data[8];
cx syn[1],flag[1]; cx syn[2],flag[0];
cx syn[0],data[7]; cx syn[1],data[17]; cx syn[2],data[15];
cx syn[1],data[18]; cx syn[2],data[18];
cx syn[1],flag[1]; cx syn[2],flag[0];
cx syn[1],data[15]; cx syn[0],flag[1];
cx syn[2],data[5]; cx syn[0],data[8];
cx syn[0],flag[0]; cx syn[0],data[15];
h syn[0]; h syn[1]; h syn[2];
m[16]=measure syn[0]; m[13]=measure syn[1]; m[12]=measure syn[2];
f[8]=measure flag[0]; f[9]=measure flag[1];
barrier data,syn,flag;

// syn[0]: X5 X7 X8 X11 X12 X13
// syn[1]: X12 X13 X14 X15
// syn[2]: X10 X11 X12 X15
reset syn; h syn[0]; h syn[1]; h syn[2]; reset flag;
cx syn[0],data[12]; cx syn[0],flag[1];
cx syn[0],data[7]; cx syn[0],flag[0]; cx syn[0],data[4];
cx syn[1],data[12]; cx syn[2],data[10];
cx syn[1],flag[1]; cx syn[2],flag[0];
cx syn[0],data[6]; cx syn[1],data[13]; cx syn[2],data[11];
cx syn[1],data[14]; cx syn[2],data[14];
cx syn[1],flag[1]; cx syn[2],flag[0];
cx syn[1],data[11]; cx syn[0],flag[1];
cx syn[2],data[9]; cx syn[0],data[10];
cx syn[0],flag[0]; cx syn[0],data[11];
h syn[0]; h syn[1]; h syn[2];
m[17]=measure syn[0]; m[11]=measure syn[1]; m[14]=measure syn[2];
f[10]=measure flag[0]; f[11]=measure flag[1];
