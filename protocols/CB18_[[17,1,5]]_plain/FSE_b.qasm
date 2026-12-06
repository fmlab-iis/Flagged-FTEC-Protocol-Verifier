OPENQASM 3.0;
include "stdgates.inc";

qubit[17] data;
qubit syn;

bit[16] m;

// Z1 Z2 Z3 Z4
reset syn;
h syn;
cz syn, data[0];
cz syn, data[1];
cz syn, data[2];
cz syn, data[3];
h syn;
m[0] = measure syn;
barrier data, syn;

// X1 X2 X3 X4
reset syn;
h syn;
cx syn, data[0];
cx syn, data[1];
cx syn, data[2];
cx syn, data[3];
h syn;
m[1] = measure syn;
barrier data, syn;

// Z1 Z3 Z5 Z6
reset syn;
h syn;
cz syn, data[0];
cz syn, data[2];
cz syn, data[4];
cz syn, data[5];
h syn;
m[2] = measure syn;
barrier data, syn;

// X1 X3 X5 X6
reset syn;
h syn;
cx syn, data[0];
cx syn, data[2];
cx syn, data[4];
cx syn, data[5];
h syn;
m[3] = measure syn;
barrier data, syn;

// Z5 Z6 Z9 Z10
reset syn;
h syn;
cz syn, data[4];
cz syn, data[5];
cz syn, data[8];
cz syn, data[9];
h syn;
m[4] = measure syn;
barrier data, syn;

// X5 X6 X9 X10
reset syn;
h syn;
cx syn, data[4];
cx syn, data[5];
cx syn, data[8];
cx syn, data[9];
h syn;
m[5] = measure syn;
barrier data, syn;

// Z7 Z8 Z11 Z12
reset syn;
h syn;
cz syn, data[6];
cz syn, data[7];
cz syn, data[10];
cz syn, data[11];
h syn;
m[6] = measure syn;
barrier data, syn;

// X7 X8 X11 X12
reset syn;
h syn;
cx syn, data[6];
cx syn, data[7];
cx syn, data[10];
cx syn, data[11];
h syn;
m[7] = measure syn;
barrier data, syn;

// Z9 Z10 Z13 Z14
reset syn;
h syn;
cz syn, data[8];
cz syn, data[9];
cz syn, data[12];
cz syn, data[13];
h syn;
m[8] = measure syn;
barrier data, syn;

// X9 X10 X13 X14
reset syn;
h syn;
cx syn, data[8];
cx syn, data[9];
cx syn, data[12];
cx syn, data[13];
h syn;
m[9] = measure syn;
barrier data, syn;

// Z11 Z12 Z15 Z16
reset syn;
h syn;
cz syn, data[10];
cz syn, data[11];
cz syn, data[14];
cz syn, data[15];
h syn;
m[10] = measure syn;
barrier data, syn;

// X11 X12 X15 X16
reset syn;
h syn;
cx syn, data[10];
cx syn, data[11];
cx syn, data[14];
cx syn, data[15];
h syn;
m[11] = measure syn;
barrier data, syn;

// Z8 Z12 Z16 Z17
reset syn;
h syn;
cz syn, data[7];
cz syn, data[11];
cz syn, data[15];
cz syn, data[16];
h syn;
m[12] = measure syn;
barrier data, syn;

// X8 X12 X16 X17
reset syn;
h syn;
cx syn, data[7];
cx syn, data[11];
cx syn, data[15];
cx syn, data[16];
h syn;
m[13] = measure syn;
barrier data, syn;

// Z3 Z4 Z6 Z7 Z10 Z11 Z14 Z15
reset syn;
h syn;
cz syn, data[2];
cz syn, data[3];
cz syn, data[5];
cz syn, data[6];
cz syn, data[9];
cz syn, data[10];
cz syn, data[13];
cz syn, data[14];
h syn;
m[14] = measure syn;
barrier data, syn;

// X3 X4 X6 X7 X10 X11 X14 X15
reset syn;
h syn;
cx syn, data[2];
cx syn, data[3];
cx syn, data[5];
cx syn, data[6];
cx syn, data[9];
cx syn, data[10];
cx syn, data[13];
cx syn, data[14];
h syn;
m[15] = measure syn;
