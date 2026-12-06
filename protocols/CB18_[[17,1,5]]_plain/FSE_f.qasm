OPENQASM 3.0;
include "stdgates.inc";

qubit[17] data;
qubit syn;
qubit[3] flag;

bit[16] m;
bit[20] f;

// Z1 Z2 Z3 Z4
reset syn;
h syn;
reset flag[0];
cz syn, data[0];
cx syn, flag[0];
cz syn, data[1];
cz syn, data[2];
cx syn, flag[0];
cz syn, data[3];
h syn;
m[0] = measure syn;
f[0] = measure flag[0];
barrier data, syn, flag;

// X1 X2 X3 X4
reset syn;
h syn;
reset flag[0];
cx syn, data[0];
cx syn, flag[0];
cx syn, data[1];
cx syn, data[2];
cx syn, flag[0];
cx syn, data[3];
h syn;
m[1] = measure syn;
f[1] = measure flag[0];
barrier data, syn, flag;

// Z1 Z3 Z5 Z6
reset syn;
h syn;
reset flag[0];
cz syn, data[0];
cx syn, flag[0];
cz syn, data[2];
cz syn, data[4];
cx syn, flag[0];
cz syn, data[5];
h syn;
m[2] = measure syn;
f[2] = measure flag[0];
barrier data, syn, flag;

// X1 X3 X5 X6
reset syn;
h syn;
reset flag[0];
cx syn, data[0];
cx syn, flag[0];
cx syn, data[2];
cx syn, data[4];
cx syn, flag[0];
cx syn, data[5];
h syn;
m[3] = measure syn;
f[3] = measure flag[0];
barrier data, syn, flag;

// Z5 Z6 Z9 Z10
reset syn;
h syn;
reset flag[0];
cz syn, data[4];
cx syn, flag[0];
cz syn, data[5];
cz syn, data[8];
cx syn, flag[0];
cz syn, data[9];
h syn;
m[4] = measure syn;
f[4] = measure flag[0];
barrier data, syn, flag;

// X5 X6 X9 X10
reset syn;
h syn;
reset flag[0];
cx syn, data[4];
cx syn, flag[0];
cx syn, data[5];
cx syn, data[8];
cx syn, flag[0];
cx syn, data[9];
h syn;
m[5] = measure syn;
f[5] = measure flag[0];
barrier data, syn, flag;

// Z7 Z8 Z11 Z12
reset syn;
h syn;
reset flag[0];
cz syn, data[6];
cx syn, flag[0];
cz syn, data[7];
cz syn, data[10];
cx syn, flag[0];
cz syn, data[11];
h syn;
m[6] = measure syn;
f[6] = measure flag[0];
barrier data, syn, flag;

// X7 X8 X11 X12
reset syn;
h syn;
reset flag[0];
cx syn, data[6];
cx syn, flag[0];
cx syn, data[7];
cx syn, data[10];
cx syn, flag[0];
cx syn, data[11];
h syn;
m[7] = measure syn;
f[7] = measure flag[0];
barrier data, syn, flag;

// Z9 Z10 Z13 Z14
reset syn;
h syn;
reset flag[0];
cz syn, data[8];
cx syn, flag[0];
cz syn, data[9];
cz syn, data[12];
cx syn, flag[0];
cz syn, data[13];
h syn;
m[8] = measure syn;
f[8] = measure flag[0];
barrier data, syn, flag;

// X9 X10 X13 X14
reset syn;
h syn;
reset flag[0];
cx syn, data[8];
cx syn, flag[0];
cx syn, data[9];
cx syn, data[12];
cx syn, flag[0];
cx syn, data[13];
h syn;
m[9] = measure syn;
f[9] = measure flag[0];
barrier data, syn, flag;

// Z11 Z12 Z15 Z16
reset syn;
h syn;
reset flag[0];
cz syn, data[10];
cx syn, flag[0];
cz syn, data[11];
cz syn, data[14];
cx syn, flag[0];
cz syn, data[15];
h syn;
m[10] = measure syn;
f[10] = measure flag[0];
barrier data, syn, flag;

// X11 X12 X15 X16
reset syn;
h syn;
reset flag[0];
cx syn, data[10];
cx syn, flag[0];
cx syn, data[11];
cx syn, data[14];
cx syn, flag[0];
cx syn, data[15];
h syn;
m[11] = measure syn;
f[11] = measure flag[0];
barrier data, syn, flag;

// Z8 Z12 Z16 Z17
reset syn;
h syn;
reset flag[0];
cz syn, data[7];
cx syn, flag[0];
cz syn, data[11];
cz syn, data[15];
cx syn, flag[0];
cz syn, data[16];
h syn;
m[12] = measure syn;
f[12] = measure flag[0];
barrier data, syn, flag;

// X8 X12 X16 X17
reset syn;
h syn;
reset flag[0];
cx syn, data[7];
cx syn, flag[0];
cx syn, data[11];
cx syn, data[15];
cx syn, flag[0];
cx syn, data[16];
h syn;
m[13] = measure syn;
f[13] = measure flag[0];
barrier data, syn, flag;

// Z3 Z4 Z6 Z7 Z10 Z11 Z14 Z15
reset syn;
h syn;
reset flag[0];
reset flag[1];
reset flag[2];
cz syn, data[2];
cx syn, flag[0];
cz syn, data[3];
cx syn, flag[1];
cz syn, data[5];
cz syn, data[6];
cx syn, flag[2];
cz syn, data[9];
cz syn, data[10];
cx syn, flag[0];
cz syn, data[13];
cx syn, flag[2];
cx syn, flag[1];
cz syn, data[14];
h syn;
m[14] = measure syn;
f[14] = measure flag[0];
f[15] = measure flag[1];
f[16] = measure flag[2];
barrier data, syn, flag;

// X3 X4 X6 X7 X10 X11 X14 X15
reset syn;
h syn;
reset flag[0];
reset flag[1];
reset flag[2];
cx syn, data[2];
cx syn, flag[0];
cx syn, data[3];
cx syn, flag[1];
cx syn, data[5];
cx syn, data[6];
cx syn, flag[2];
cx syn, data[9];
cx syn, data[10];
cx syn, flag[0];
cx syn, data[13];
cx syn, flag[2];
cx syn, flag[1];
cx syn, data[14];
h syn;
m[15] = measure syn;
f[17] = measure flag[0];
f[18] = measure flag[1];
f[19] = measure flag[2];
barrier data, syn, flag;
