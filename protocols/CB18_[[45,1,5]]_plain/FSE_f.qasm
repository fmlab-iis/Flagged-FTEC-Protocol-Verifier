OPENQASM 3.0;
include "stdgates.inc";

qubit[45] data;
qubit syn;
qubit flag;
bit[44] m;
bit[32] f;

// Z1 Z10
reset syn; h syn;
cz syn,data[0]; cz syn,data[9];
h syn; m[0]=measure syn;
barrier data,syn,flag;

// Z2 Z3 Z11 Z12
reset syn; h syn; reset flag;
cz syn,data[1]; cx syn,flag; cz syn,data[2];
cz syn,data[10]; cx syn,flag; cz syn,data[11];
h syn; m[1]=measure syn; f[0]=measure flag;
barrier data,syn,flag;

// Z4 Z5 Z13 Z14
reset syn; h syn; reset flag;
cz syn,data[3]; cx syn,flag; cz syn,data[4];
cz syn,data[12]; cx syn,flag; cz syn,data[13];
h syn; m[2]=measure syn; f[1]=measure flag;
barrier data,syn,flag;

// Z6 Z7 Z15 Z16
reset syn; h syn; reset flag;
cz syn,data[5]; cx syn,flag; cz syn,data[6];
cz syn,data[14]; cx syn,flag; cz syn,data[15];
h syn; m[3]=measure syn; f[2]=measure flag;
barrier data,syn,flag;

// Z8 Z9 Z17 Z18
reset syn; h syn; reset flag;
cz syn,data[7]; cx syn,flag; cz syn,data[8];
cz syn,data[16]; cx syn,flag; cz syn,data[17];
h syn; m[4]=measure syn; f[3]=measure flag;
barrier data,syn,flag;

// Z10 Z11 Z19 Z20
reset syn; h syn; reset flag;
cz syn,data[9]; cx syn,flag; cz syn,data[10];
cz syn,data[18]; cx syn,flag; cz syn,data[19];
h syn; m[5]=measure syn; f[4]=measure flag;
barrier data,syn,flag;

// Z12 Z13 Z21 Z22
reset syn; h syn; reset flag;
cz syn,data[11]; cx syn,flag; cz syn,data[12];
cz syn,data[20]; cx syn,flag; cz syn,data[21];
h syn; m[6]=measure syn; f[5]=measure flag;
barrier data,syn,flag;

// Z14 Z15 Z23 Z24
reset syn; h syn; reset flag;
cz syn,data[13]; cx syn,flag; cz syn,data[14];
cz syn,data[22]; cx syn,flag; cz syn,data[23];
h syn; m[7]=measure syn; f[6]=measure flag;
barrier data,syn,flag;

// Z16 Z17 Z25 Z26
reset syn; h syn; reset flag;
cz syn,data[15]; cx syn,flag; cz syn,data[16];
cz syn,data[24]; cx syn,flag; cz syn,data[25];
h syn; m[8]=measure syn; f[7]=measure flag;
barrier data,syn,flag;

// Z18 Z27
reset syn; h syn;
cz syn,data[17]; cz syn,data[26];
h syn; m[9]=measure syn;
barrier data,syn,flag;

// Z19 Z28
reset syn; h syn;
cz syn,data[18]; cz syn,data[27];
h syn; m[10]=measure syn;
barrier data,syn,flag;

// Z20 Z21 Z29 Z30
reset syn; h syn; reset flag;
cz syn,data[19]; cx syn,flag; cz syn,data[20];
cz syn,data[28]; cx syn,flag; cz syn,data[29];
h syn; m[11]=measure syn; f[8]=measure flag;
barrier data,syn,flag;

// Z22 Z23 Z31 Z32
reset syn; h syn; reset flag;
cz syn,data[21]; cx syn,flag; cz syn,data[22];
cz syn,data[30]; cx syn,flag; cz syn,data[31];
h syn; m[12]=measure syn; f[9]=measure flag;
barrier data,syn,flag;

// Z24 Z25 Z33 Z34
reset syn; h syn; reset flag;
cz syn,data[23]; cx syn,flag; cz syn,data[24];
cz syn,data[32]; cx syn,flag; cz syn,data[33];
h syn; m[13]=measure syn; f[10]=measure flag;
barrier data,syn,flag;

// Z26 Z27 Z35 Z36
reset syn; h syn; reset flag;
cz syn,data[25]; cx syn,flag; cz syn,data[26];
cz syn,data[34]; cx syn,flag; cz syn,data[35];
h syn; m[14]=measure syn; f[11]=measure flag;
barrier data,syn,flag;

// Z28 Z29 Z37 Z38
reset syn; h syn; reset flag;
cz syn,data[27]; cx syn,flag; cz syn,data[28];
cz syn,data[36]; cx syn,flag; cz syn,data[37];
h syn; m[15]=measure syn; f[12]=measure flag;
barrier data,syn,flag;

// Z30 Z31 Z39 Z40
reset syn; h syn; reset flag;
cz syn,data[29]; cx syn,flag; cz syn,data[30];
cz syn,data[38]; cx syn,flag; cz syn,data[39];
h syn; m[16]=measure syn; f[13]=measure flag;
barrier data,syn,flag;

// Z32 Z33 Z41 Z42
reset syn; h syn; reset flag;
cz syn,data[31]; cx syn,flag; cz syn,data[32];
cz syn,data[40]; cx syn,flag; cz syn,data[41];
h syn; m[17]=measure syn; f[14]=measure flag;
barrier data,syn,flag;

// Z34 Z35 Z43 Z44
reset syn; h syn; reset flag;
cz syn,data[33]; cx syn,flag; cz syn,data[34];
cz syn,data[42]; cx syn,flag; cz syn,data[43];
h syn; m[18]=measure syn; f[15]=measure flag;
barrier data,syn,flag;

// Z36 Z45
reset syn; h syn;
cz syn,data[35]; cz syn,data[44];
h syn; m[19]=measure syn;
barrier data,syn,flag;

// X2 X3
reset syn; h syn;
cx syn,data[1]; cx syn,data[2];
h syn; m[20]=measure syn;
barrier data,syn,flag;

// X4 X5
reset syn; h syn;
cx syn,data[3]; cx syn,data[4];
h syn; m[21]=measure syn;
barrier data,syn,flag;

// X6 X7
reset syn; h syn;
cx syn,data[5]; cx syn,data[6];
h syn; m[22]=measure syn;
barrier data,syn,flag;

// X8 X9
reset syn; h syn;
cx syn,data[7]; cx syn,data[8];
h syn; m[23]=measure syn;
barrier data,syn,flag;

// X1 X2 X10 X11
reset syn; h syn; reset flag;
cx syn,data[0]; cx syn,flag; cx syn,data[1];
cx syn,data[9]; cx syn,flag; cx syn,data[10];
h syn; m[24]=measure syn; f[16]=measure flag;
barrier data,syn,flag;

// X3 X4 X12 X13
reset syn; h syn; reset flag;
cx syn,data[2]; cx syn,flag; cx syn,data[3];
cx syn,data[11]; cx syn,flag; cx syn,data[12];
h syn; m[25]=measure syn; f[17]=measure flag;
barrier data,syn,flag;

// X5 X6 X14 X15
reset syn; h syn; reset flag;
cx syn,data[4]; cx syn,flag; cx syn,data[5];
cx syn,data[13]; cx syn,flag; cx syn,data[14];
h syn; m[26]=measure syn; f[18]=measure flag;
barrier data,syn,flag;

// X7 X8 X16 X17
reset syn; h syn; reset flag;
cx syn,data[6]; cx syn,flag; cx syn,data[7];
cx syn,data[15]; cx syn,flag; cx syn,data[16];
h syn; m[27]=measure syn; f[19]=measure flag;
barrier data,syn,flag;

// X11 X12 X20 X21
reset syn; h syn; reset flag;
cx syn,data[10]; cx syn,flag; cx syn,data[11];
cx syn,data[19]; cx syn,flag; cx syn,data[20];
h syn; m[28]=measure syn; f[20]=measure flag;
barrier data,syn,flag;

// X13 X14 X22 X23
reset syn; h syn; reset flag;
cx syn,data[12]; cx syn,flag; cx syn,data[13];
cx syn,data[21]; cx syn,flag; cx syn,data[22];
h syn; m[29]=measure syn; f[21]=measure flag;
barrier data,syn,flag;

// X15 X16 X24 X25
reset syn; h syn; reset flag;
cx syn,data[14]; cx syn,flag; cx syn,data[15];
cx syn,data[23]; cx syn,flag; cx syn,data[24];
h syn; m[30]=measure syn; f[22]=measure flag;
barrier data,syn,flag;

// X17 X18 X26 X27
reset syn; h syn; reset flag;
cx syn,data[16]; cx syn,flag; cx syn,data[17];
cx syn,data[25]; cx syn,flag; cx syn,data[26];
h syn; m[31]=measure syn; f[23]=measure flag;
barrier data,syn,flag;

// X19 X20 X28 X29
reset syn; h syn; reset flag;
cx syn,data[18]; cx syn,flag; cx syn,data[19];
cx syn,data[27]; cx syn,flag; cx syn,data[28];
h syn; m[32]=measure syn; f[24]=measure flag;
barrier data,syn,flag;

// X21 X22 X30 X31
reset syn; h syn; reset flag;
cx syn,data[20]; cx syn,flag; cx syn,data[21];
cx syn,data[29]; cx syn,flag; cx syn,data[30];
h syn; m[33]=measure syn; f[25]=measure flag;
barrier data,syn,flag;

// X23 X24 X32 X33
reset syn; h syn; reset flag;
cx syn,data[22]; cx syn,flag; cx syn,data[23];
cx syn,data[31]; cx syn,flag; cx syn,data[32];
h syn; m[34]=measure syn; f[26]=measure flag;
barrier data,syn,flag;

// X25 X26 X34 X35
reset syn; h syn; reset flag;
cx syn,data[24]; cx syn,flag; cx syn,data[25];
cx syn,data[33]; cx syn,flag; cx syn,data[34];
h syn; m[35]=measure syn; f[27]=measure flag;
barrier data,syn,flag;

// X29 X30 X38 X39
reset syn; h syn; reset flag;
cx syn,data[28]; cx syn,flag; cx syn,data[29];
cx syn,data[37]; cx syn,flag; cx syn,data[38];
h syn; m[36]=measure syn; f[28]=measure flag;
barrier data,syn,flag;

// X31 X32 X40 X41
reset syn; h syn; reset flag;
cx syn,data[30]; cx syn,flag; cx syn,data[31];
cx syn,data[39]; cx syn,flag; cx syn,data[40];
h syn; m[37]=measure syn; f[29]=measure flag;
barrier data,syn,flag;

// X33 X34 X42 X43
reset syn; h syn; reset flag;
cx syn,data[32]; cx syn,flag; cx syn,data[33];
cx syn,data[41]; cx syn,flag; cx syn,data[42];
h syn; m[38]=measure syn; f[30]=measure flag;
barrier data,syn,flag;

// X35 X36 X44 X45
reset syn; h syn; reset flag;
cx syn,data[34]; cx syn,flag; cx syn,data[35];
cx syn,data[43]; cx syn,flag; cx syn,data[44];
h syn; m[39]=measure syn; f[31]=measure flag;
barrier data,syn,flag;

// X37 X38
reset syn; h syn;
cx syn,data[36]; cx syn,data[37];
h syn; m[40]=measure syn;
barrier data,syn,flag;

// X39 X40
reset syn; h syn;
cx syn,data[38]; cx syn,data[39];
h syn; m[41]=measure syn;
barrier data,syn,flag;

// X41 X42
reset syn; h syn;
cx syn,data[40]; cx syn,data[41];
h syn; m[42]=measure syn;
barrier data,syn,flag;

// X43 X44
reset syn; h syn;
cx syn,data[42]; cx syn,data[43];
h syn; m[43]=measure syn;
barrier data,syn,flag;
