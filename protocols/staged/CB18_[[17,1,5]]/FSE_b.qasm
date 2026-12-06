OPENQASM 3.0;
include "stdgates.inc";

qubit[17] data;
qubit syn;

bit[16] m;

// Z1 Z2 Z3 Z4
reset syn;
cx data[0], syn;
cx data[1], syn;
cx data[2], syn;
cx data[3], syn;
m[0] = measure syn;
barrier data, syn;

// X1 X2 X3 X4
reset syn;
h data[0];
h data[1];
h data[2];
h data[3];
cx data[0], syn;
cx data[1], syn;
cx data[2], syn;
cx data[3], syn;
h data[0];
h data[1];
h data[2];
h data[3];
m[1] = measure syn;
barrier data, syn;

// Z1 Z3 Z5 Z6
reset syn;
cx data[0], syn;
cx data[2], syn;
cx data[4], syn;
cx data[5], syn;
m[2] = measure syn;
barrier data, syn;

// X1 X3 X5 X6
reset syn;
h data[0];
h data[2];
h data[4];
h data[5];
cx data[0], syn;
cx data[2], syn;
cx data[4], syn;
cx data[5], syn;
h data[0];
h data[2];
h data[4];
h data[5];
m[3] = measure syn;
barrier data, syn;

// Z5 Z6 Z9 Z10
reset syn;
cx data[4], syn;
cx data[5], syn;
cx data[8], syn;
cx data[9], syn;
m[4] = measure syn;
barrier data, syn;

// X5 X6 X9 X10
reset syn;
h data[4];
h data[5];
h data[8];
h data[9];
cx data[4], syn;
cx data[5], syn;
cx data[8], syn;
cx data[9], syn;
h data[4];
h data[5];
h data[8];
h data[9];
m[5] = measure syn;
barrier data, syn;

// Z7 Z8 Z11 Z12
reset syn;
cx data[6], syn;
cx data[7], syn;
cx data[10], syn;
cx data[11], syn;
m[6] = measure syn;
barrier data, syn;

// X7 X8 X11 X12
reset syn;
h data[6];
h data[7];
h data[10];
h data[11];
cx data[6], syn;
cx data[7], syn;
cx data[10], syn;
cx data[11], syn;
h data[6];
h data[7];
h data[10];
h data[11];
m[7] = measure syn;
barrier data, syn;

// Z9 Z10 Z13 Z14
reset syn;
cx data[8], syn;
cx data[9], syn;
cx data[12], syn;
cx data[13], syn;
m[8] = measure syn;
barrier data, syn;

// X9 X10 X13 X14
reset syn;
h data[8];
h data[9];
h data[12];
h data[13];
cx data[8], syn;
cx data[9], syn;
cx data[12], syn;
cx data[13], syn;
h data[8];
h data[9];
h data[12];
h data[13];
m[9] = measure syn;
barrier data, syn;

// Z11 Z12 Z15 Z16
reset syn;
cx data[10], syn;
cx data[11], syn;
cx data[14], syn;
cx data[15], syn;
m[10] = measure syn;
barrier data, syn;

// X11 X12 X15 X16
reset syn;
h data[10];
h data[11];
h data[14];
h data[15];
cx data[10], syn;
cx data[11], syn;
cx data[14], syn;
cx data[15], syn;
h data[10];
h data[11];
h data[14];
h data[15];
m[11] = measure syn;
barrier data, syn;

// Z8 Z12 Z16 Z17
reset syn;
cx data[7], syn;
cx data[11], syn;
cx data[15], syn;
cx data[16], syn;
m[12] = measure syn;
barrier data, syn;

// X8 X12 X16 X17
reset syn;
h data[7];
h data[11];
h data[15];
h data[16];
cx data[7], syn;
cx data[11], syn;
cx data[15], syn;
cx data[16], syn;
h data[7];
h data[11];
h data[15];
h data[16];
m[13] = measure syn;
barrier data, syn;

// Z3 Z4 Z6 Z7 Z10 Z11 Z14 Z15
reset syn;
cx data[2], syn;
cx data[3], syn;
cx data[5], syn;
cx data[6], syn;
cx data[9], syn;
cx data[10], syn;
cx data[13], syn;
cx data[14], syn;
m[14] = measure syn;
barrier data, syn;

// X3 X4 X6 X7 X10 X11 X14 X15
reset syn;
h data[2];
h data[3];
h data[5];
h data[6];
h data[9];
h data[10];
h data[13];
h data[14];
cx data[2], syn;
cx data[3], syn;
cx data[5], syn;
cx data[6], syn;
cx data[9], syn;
cx data[10], syn;
cx data[13], syn;
cx data[14], syn;
h data[2];
h data[3];
h data[5];
h data[6];
h data[9];
h data[10];
h data[13];
h data[14];
m[15] = measure syn;
