OPENQASM 3.0;
include "stdgates.inc";

qubit[19] data;
qubit[9] syn;

bit[18] m;

// syn[0]: Z1 Z2 Z3 Z4
// syn[1]: Z1 Z3 Z5 Z7
// syn[2]: Z12 Z13 Z14 Z15
// syn[3]: Z1 Z2 Z5 Z6 Z8 Z9
// syn[4]: Z6 Z9 Z16 Z19
// syn[5]: Z16 Z17 Z18 Z19
// syn[6]: Z10 Z11 Z12 Z15
// syn[7]: Z8 Z9 Z10 Z11 Z16 Z17
// syn[8]: Z5 Z7 Z8 Z11 Z12 Z13
reset syn[0];
h syn[0];
reset syn[1];
h syn[1];
reset syn[2];
h syn[2];
reset syn[3];
h syn[3];
reset syn[4];
h syn[4];
reset syn[5];
h syn[5];
reset syn[6];
h syn[6];
reset syn[7];
h syn[7];
reset syn[8];
h syn[8];
cz syn[0], data[0];
cz syn[1], data[2];
cz syn[2], data[11];
cz syn[4], data[5];
cz syn[5], data[15];
cz syn[6], data[9];
cz syn[3], data[1];
cz syn[7], data[8];
cz syn[8], data[4];
barrier data, syn;
barrier data, syn;
cz syn[0], data[1];
cz syn[1], data[0];
cz syn[2], data[12];
cz syn[4], data[8];
cz syn[5], data[16];
cz syn[6], data[10];
cz syn[3], data[4];
cz syn[7], data[7];
cz syn[8], data[6];
barrier data, syn;
cz syn[0], data[2];
cz syn[1], data[4];
cz syn[2], data[13];
cz syn[4], data[15];
cz syn[5], data[18];
cz syn[6], data[14];
barrier data, syn;
cz syn[3], data[0];
cz syn[7], data[10];
cz syn[8], data[7];
barrier data, syn;
cz syn[0], data[3];
cz syn[1], data[6];
cz syn[2], data[14];
cz syn[4], data[18];
cz syn[5], data[17];
cz syn[6], data[11];
cz syn[3], data[5];
cz syn[7], data[9];
cz syn[8], data[10];
barrier data, syn;
barrier data, syn;
cz syn[3], data[7];
cz syn[7], data[15];
cz syn[8], data[11];
barrier data, syn;
barrier data, syn;
cz syn[3], data[8];
cz syn[7], data[16];
cz syn[8], data[12];
h syn[0];
m[0] = measure syn[0];
h syn[1];
m[1] = measure syn[1];
h syn[2];
m[2] = measure syn[2];
h syn[3];
m[3] = measure syn[3];
h syn[4];
m[4] = measure syn[4];
h syn[5];
m[5] = measure syn[5];
h syn[6];
m[6] = measure syn[6];
h syn[7];
m[7] = measure syn[7];
h syn[8];
m[8] = measure syn[8];
barrier data, syn;

// syn[0]: X1 X2 X3 X4
// syn[1]: X1 X3 X5 X7
// syn[2]: X12 X13 X14 X15
// syn[3]: X1 X2 X5 X6 X8 X9
// syn[4]: X6 X9 X16 X19
// syn[5]: X16 X17 X18 X19
// syn[6]: X10 X11 X12 X15
// syn[7]: X8 X9 X10 X11 X16 X17
// syn[8]: X5 X7 X8 X11 X12 X13
reset syn[0];
h syn[0];
reset syn[1];
h syn[1];
reset syn[2];
h syn[2];
reset syn[3];
h syn[3];
reset syn[4];
h syn[4];
reset syn[5];
h syn[5];
reset syn[6];
h syn[6];
reset syn[7];
h syn[7];
reset syn[8];
h syn[8];
cx syn[0], data[0];
cx syn[1], data[2];
cx syn[2], data[11];
cx syn[4], data[5];
cx syn[5], data[15];
cx syn[6], data[9];
cx syn[3], data[1];
cx syn[7], data[8];
cx syn[8], data[4];
barrier data, syn;
barrier data, syn;
cx syn[0], data[1];
cx syn[1], data[0];
cx syn[2], data[12];
cx syn[4], data[8];
cx syn[5], data[16];
cx syn[6], data[10];
cx syn[3], data[4];
cx syn[7], data[7];
cx syn[8], data[6];
barrier data, syn;
cx syn[0], data[2];
cx syn[1], data[4];
cx syn[2], data[13];
cx syn[4], data[15];
cx syn[5], data[18];
cx syn[6], data[14];
barrier data, syn;
cx syn[3], data[0];
cx syn[7], data[10];
cx syn[8], data[7];
barrier data, syn;
cx syn[0], data[3];
cx syn[1], data[6];
cx syn[2], data[14];
cx syn[4], data[18];
cx syn[5], data[17];
cx syn[6], data[11];
cx syn[3], data[5];
cx syn[7], data[9];
cx syn[8], data[10];
barrier data, syn;
barrier data, syn;
cx syn[3], data[7];
cx syn[7], data[15];
cx syn[8], data[11];
barrier data, syn;
barrier data, syn;
cx syn[3], data[8];
cx syn[7], data[16];
cx syn[8], data[12];
h syn[0];
m[9] = measure syn[0];
h syn[1];
m[10] = measure syn[1];
h syn[2];
m[11] = measure syn[2];
h syn[3];
m[12] = measure syn[3];
h syn[4];
m[13] = measure syn[4];
h syn[5];
m[14] = measure syn[5];
h syn[6];
m[15] = measure syn[6];
h syn[7];
m[16] = measure syn[7];
h syn[8];
m[17] = measure syn[8];
