OPENQASM 3.0;
include "stdgates.inc";

qubit[17] data;
qubit syn;
qubit[1] flag;

bit m;
bit[1] f;

// X11 X12 X15 X16
reset syn;
reset flag[0];
h flag[0];
h data[10];
h data[11];
h data[14];
h data[15];
cx data[10], syn;
cx flag[0], syn;
cx data[11], syn;
cx data[14], syn;
cx flag[0], syn;
cx data[15], syn;
h data[10];
h data[11];
h data[14];
h data[15];
m = measure syn;
h flag[0];
f[0] = measure flag[0];
