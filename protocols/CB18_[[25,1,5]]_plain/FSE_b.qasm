OPENQASM 3.0;
include "stdgates.inc";

qubit[25] data;
qubit syn;
bit[24] m;

// Z1 Z6
reset syn; h syn; cz syn,data[0]; cz syn,data[5]; h syn; m[0]=measure syn; barrier data,syn;

// Z2 Z3 Z7 Z8
reset syn; h syn; cz syn,data[1]; cz syn,data[2]; cz syn,data[6]; cz syn,data[7];
h syn; m[1]=measure syn; barrier data,syn;

// Z4 Z5 Z9 Z10
reset syn; h syn; cz syn,data[3]; cz syn,data[4]; cz syn,data[8]; cz syn,data[9];
h syn; m[2]=measure syn; barrier data,syn;

// Z6 Z7 Z11 Z12
reset syn; h syn; cz syn,data[5]; cz syn,data[6]; cz syn,data[10]; cz syn,data[11];
h syn; m[3]=measure syn; barrier data,syn;

// Z8 Z9 Z13 Z14
reset syn; h syn; cz syn,data[7]; cz syn,data[8]; cz syn,data[12]; cz syn,data[13];
h syn; m[4]=measure syn; barrier data,syn;

// Z10 Z15
reset syn; h syn; cz syn,data[9]; cz syn,data[14]; h syn; m[5]=measure syn; barrier data,syn;

// Z11 Z16
reset syn; h syn; cz syn,data[10]; cz syn,data[15]; h syn; m[6]=measure syn; barrier data,syn;

// Z12 Z13 Z17 Z18
reset syn; h syn; cz syn,data[11]; cz syn,data[12]; cz syn,data[16]; cz syn,data[17];
h syn; m[7]=measure syn; barrier data,syn;

// Z14 Z15 Z19 Z20
reset syn; h syn; cz syn,data[13]; cz syn,data[14]; cz syn,data[18]; cz syn,data[19];
h syn; m[8]=measure syn; barrier data,syn;

// Z16 Z17 Z21 Z22
reset syn; h syn; cz syn,data[15]; cz syn,data[16]; cz syn,data[20]; cz syn,data[21];
h syn; m[9]=measure syn; barrier data,syn;

// Z18 Z19 Z23 Z24
reset syn; h syn; cz syn,data[17]; cz syn,data[18]; cz syn,data[22]; cz syn,data[23];
h syn; m[10]=measure syn; barrier data,syn;

// Z20 Z25
reset syn; h syn; cz syn,data[19]; cz syn,data[24]; h syn; m[11]=measure syn; barrier data,syn;

// X2 X3
reset syn; h syn; cx syn,data[1]; cx syn,data[2];
h syn; m[12]=measure syn; barrier data,syn;

// X4 X5
reset syn; h syn; cx syn,data[3]; cx syn,data[4];
h syn; m[13]=measure syn; barrier data,syn;

// X1 X2 X6 X7
reset syn; h syn; cx syn,data[0]; cx syn,data[1]; cx syn,data[5]; cx syn,data[6];
h syn; m[14]=measure syn; barrier data,syn;

// X3 X4 X8 X9
reset syn; h syn; cx syn,data[2]; cx syn,data[3]; cx syn,data[7]; cx syn,data[8];
h syn; m[15]=measure syn; barrier data,syn;

// X7 X8 X12 X13
reset syn; h syn; cx syn,data[6]; cx syn,data[7]; cx syn,data[11]; cx syn,data[12];
h syn; m[16]=measure syn; barrier data,syn;

// X9 X10 X14 X15
reset syn; h syn; cx syn,data[8]; cx syn,data[9]; cx syn,data[13]; cx syn,data[14];
h syn; m[17]=measure syn; barrier data,syn;

// X11 X12 X16 X17
reset syn; h syn; cx syn,data[10]; cx syn,data[11]; cx syn,data[15]; cx syn,data[16];
h syn; m[18]=measure syn; barrier data,syn;

// X13 X14 X18 X19
reset syn; h syn; cx syn,data[12]; cx syn,data[13]; cx syn,data[17]; cx syn,data[18];
h syn; m[19]=measure syn; barrier data,syn;

// X17 X18 X22 X23
reset syn; h syn; cx syn,data[16]; cx syn,data[17]; cx syn,data[21]; cx syn,data[22];
h syn; m[20]=measure syn; barrier data,syn;

// X19 X20 X24 X25
reset syn; h syn; cx syn,data[18]; cx syn,data[19]; cx syn,data[23]; cx syn,data[24];
h syn; m[21]=measure syn; barrier data,syn;

// X21 X22
reset syn; h syn; cx syn,data[20]; cx syn,data[21];
h syn; m[22]=measure syn; barrier data,syn;

// X23 X24
reset syn; h syn; cx syn,data[22]; cx syn,data[23];
h syn; m[23]=measure syn;
