OPENQASM 3.0;
include "stdgates.inc";

qubit[17] data;
qubit syn;
qubit[1] flag;

bit m;
bit[1] f;

// X8 X12 X16 X17
reset syn;
reset flag[0];
h flag[0];
h data[7];
h data[11];
h data[15];
h data[16];
cx data[7], syn;
cx flag[0], syn;
cx data[11], syn;
cx data[15], syn;
cx flag[0], syn;
cx data[16], syn;
h data[7];
h data[11];
h data[15];
h data[16];
m = measure syn;
h flag[0];
f[0] = measure flag[0];
