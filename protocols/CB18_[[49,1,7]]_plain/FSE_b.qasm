OPENQASM 3.0;
include "stdgates.inc";

qubit[49] data;
qubit syn;
bit[48] m;

// Z1 Z8
reset syn; h syn;
cz syn,data[0]; cz syn,data[7];
h syn; m[0]=measure syn;
barrier data,syn;

// Z2 Z3 Z9 Z10
reset syn; h syn;
cz syn,data[1]; cz syn,data[2]; cz syn,data[8]; cz syn,data[9];
h syn; m[1]=measure syn;
barrier data,syn;

// Z4 Z5 Z11 Z12
reset syn; h syn;
cz syn,data[3]; cz syn,data[4]; cz syn,data[10]; cz syn,data[11];
h syn; m[2]=measure syn;
barrier data,syn;

// Z6 Z7 Z13 Z14
reset syn; h syn;
cz syn,data[5]; cz syn,data[6]; cz syn,data[12]; cz syn,data[13];
h syn; m[3]=measure syn;
barrier data,syn;

// Z8 Z9 Z15 Z16
reset syn; h syn;
cz syn,data[7]; cz syn,data[8]; cz syn,data[14]; cz syn,data[15];
h syn; m[4]=measure syn;
barrier data,syn;

// Z10 Z11 Z17 Z18
reset syn; h syn;
cz syn,data[9]; cz syn,data[10]; cz syn,data[16]; cz syn,data[17];
h syn; m[5]=measure syn;
barrier data,syn;

// Z12 Z13 Z19 Z20
reset syn; h syn;
cz syn,data[11]; cz syn,data[12]; cz syn,data[18]; cz syn,data[19];
h syn; m[6]=measure syn;
barrier data,syn;

// Z14 Z21
reset syn; h syn;
cz syn,data[13]; cz syn,data[20];
h syn; m[7]=measure syn;
barrier data,syn;

// Z15 Z22
reset syn; h syn;
cz syn,data[14]; cz syn,data[21];
h syn; m[8]=measure syn;
barrier data,syn;

// Z16 Z17 Z23 Z24
reset syn; h syn;
cz syn,data[15]; cz syn,data[16]; cz syn,data[22]; cz syn,data[23];
h syn; m[9]=measure syn;
barrier data,syn;

// Z18 Z19 Z25 Z26
reset syn; h syn;
cz syn,data[17]; cz syn,data[18]; cz syn,data[24]; cz syn,data[25];
h syn; m[10]=measure syn;
barrier data,syn;

// Z20 Z21 Z27 Z28
reset syn; h syn;
cz syn,data[19]; cz syn,data[20]; cz syn,data[26]; cz syn,data[27];
h syn; m[11]=measure syn;
barrier data,syn;

// Z22 Z23 Z29 Z30
reset syn; h syn;
cz syn,data[21]; cz syn,data[22]; cz syn,data[28]; cz syn,data[29];
h syn; m[12]=measure syn;
barrier data,syn;

// Z24 Z25 Z31 Z32
reset syn; h syn;
cz syn,data[23]; cz syn,data[24]; cz syn,data[30]; cz syn,data[31];
h syn; m[13]=measure syn;
barrier data,syn;

// Z26 Z27 Z33 Z34
reset syn; h syn;
cz syn,data[25]; cz syn,data[26]; cz syn,data[32]; cz syn,data[33];
h syn; m[14]=measure syn;
barrier data,syn;

// Z28 Z35
reset syn; h syn;
cz syn,data[27]; cz syn,data[34];
h syn; m[15]=measure syn;
barrier data,syn;

// Z29 Z36
reset syn; h syn;
cz syn,data[28]; cz syn,data[35];
h syn; m[16]=measure syn;
barrier data,syn;

// Z30 Z31 Z37 Z38
reset syn; h syn;
cz syn,data[29]; cz syn,data[30]; cz syn,data[36]; cz syn,data[37];
h syn; m[17]=measure syn;
barrier data,syn;

// Z32 Z33 Z39 Z40
reset syn; h syn;
cz syn,data[31]; cz syn,data[32]; cz syn,data[38]; cz syn,data[39];
h syn; m[18]=measure syn;
barrier data,syn;

// Z34 Z35 Z41 Z42
reset syn; h syn;
cz syn,data[33]; cz syn,data[34]; cz syn,data[40]; cz syn,data[41];
h syn; m[19]=measure syn;
barrier data,syn;

// Z36 Z37 Z43 Z44
reset syn; h syn;
cz syn,data[35]; cz syn,data[36]; cz syn,data[42]; cz syn,data[43];
h syn; m[20]=measure syn;
barrier data,syn;

// Z38 Z39 Z45 Z46
reset syn; h syn;
cz syn,data[37]; cz syn,data[38]; cz syn,data[44]; cz syn,data[45];
h syn; m[21]=measure syn;
barrier data,syn;

// Z40 Z41 Z47 Z48
reset syn; h syn;
cz syn,data[39]; cz syn,data[40]; cz syn,data[46]; cz syn,data[47];
h syn; m[22]=measure syn;
barrier data,syn;

// Z42 Z49
reset syn; h syn;
cz syn,data[41]; cz syn,data[48];
h syn; m[23]=measure syn;
barrier data,syn;

// X2 X3
reset syn; h syn;
cx syn,data[1]; cx syn,data[2];
h syn; m[24]=measure syn;
barrier data,syn;

// X4 X5
reset syn; h syn;
cx syn,data[3]; cx syn,data[4];
h syn; m[25]=measure syn;
barrier data,syn;

// X6 X7
reset syn; h syn;
cx syn,data[5]; cx syn,data[6];
h syn; m[26]=measure syn;
barrier data,syn;

// X1 X2 X8 X9
reset syn; h syn;
cx syn,data[0]; cx syn,data[1]; cx syn,data[7]; cx syn,data[8];
h syn; m[27]=measure syn;
barrier data,syn;

// X3 X4 X10 X11
reset syn; h syn;
cx syn,data[2]; cx syn,data[3]; cx syn,data[9]; cx syn,data[10];
h syn; m[28]=measure syn;
barrier data,syn;

// X5 X6 X12 X13
reset syn; h syn;
cx syn,data[4]; cx syn,data[5]; cx syn,data[11]; cx syn,data[12];
h syn; m[29]=measure syn;
barrier data,syn;

// X9 X10 X16 X17
reset syn; h syn;
cx syn,data[8]; cx syn,data[9]; cx syn,data[15]; cx syn,data[16];
h syn; m[30]=measure syn;
barrier data,syn;

// X11 X12 X18 X19
reset syn; h syn;
cx syn,data[10]; cx syn,data[11]; cx syn,data[17]; cx syn,data[18];
h syn; m[31]=measure syn;
barrier data,syn;

// X13 X14 X20 X21
reset syn; h syn;
cx syn,data[12]; cx syn,data[13]; cx syn,data[19]; cx syn,data[20];
h syn; m[32]=measure syn;
barrier data,syn;

// X15 X16 X22 X23
reset syn; h syn;
cx syn,data[14]; cx syn,data[15]; cx syn,data[21]; cx syn,data[22];
h syn; m[33]=measure syn;
barrier data,syn;

// X17 X18 X24 X25
reset syn; h syn;
cx syn,data[16]; cx syn,data[17]; cx syn,data[23]; cx syn,data[24];
h syn; m[34]=measure syn;
barrier data,syn;

// X19 X20 X26 X27
reset syn; h syn;
cx syn,data[18]; cx syn,data[19]; cx syn,data[25]; cx syn,data[26];
h syn; m[35]=measure syn;
barrier data,syn;

// X23 X24 X30 X31
reset syn; h syn;
cx syn,data[22]; cx syn,data[23]; cx syn,data[29]; cx syn,data[30];
h syn; m[36]=measure syn;
barrier data,syn;

// X25 X26 X32 X33
reset syn; h syn;
cx syn,data[24]; cx syn,data[25]; cx syn,data[31]; cx syn,data[32];
h syn; m[37]=measure syn;
barrier data,syn;

// X27 X28 X34 X35
reset syn; h syn;
cx syn,data[26]; cx syn,data[27]; cx syn,data[33]; cx syn,data[34];
h syn; m[38]=measure syn;
barrier data,syn;

// X29 X30 X36 X37
reset syn; h syn;
cx syn,data[28]; cx syn,data[29]; cx syn,data[35]; cx syn,data[36];
h syn; m[39]=measure syn;
barrier data,syn;

// X31 X32 X38 X39
reset syn; h syn;
cx syn,data[30]; cx syn,data[31]; cx syn,data[37]; cx syn,data[38];
h syn; m[40]=measure syn;
barrier data,syn;

// X33 X34 X40 X41
reset syn; h syn;
cx syn,data[32]; cx syn,data[33]; cx syn,data[39]; cx syn,data[40];
h syn; m[41]=measure syn;
barrier data,syn;

// X37 X38 X44 X45
reset syn; h syn;
cx syn,data[36]; cx syn,data[37]; cx syn,data[43]; cx syn,data[44];
h syn; m[42]=measure syn;
barrier data,syn;

// X39 X40 X46 X47
reset syn; h syn;
cx syn,data[38]; cx syn,data[39]; cx syn,data[45]; cx syn,data[46];
h syn; m[43]=measure syn;
barrier data,syn;

// X41 X42 X48 X49
reset syn; h syn;
cx syn,data[40]; cx syn,data[41]; cx syn,data[47]; cx syn,data[48];
h syn; m[44]=measure syn;
barrier data,syn;

// X43 X44
reset syn; h syn;
cx syn,data[42]; cx syn,data[43];
h syn; m[45]=measure syn;
barrier data,syn;

// X45 X46
reset syn; h syn;
cx syn,data[44]; cx syn,data[45];
h syn; m[46]=measure syn;
barrier data,syn;

// X47 X48
reset syn; h syn;
cx syn,data[46]; cx syn,data[47];
h syn; m[47]=measure syn;
barrier data,syn;
