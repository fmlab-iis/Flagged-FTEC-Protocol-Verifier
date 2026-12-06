OPENQASM 3.0;
include "stdgates.inc";

qubit[17] data;
qubit syn;
qubit[1] flag;

bit m;
bit[1] f;

// X7 X8 X11 X12
reset syn;
reset flag[0];
h flag[0];
h data[6];
h data[7];
h data[10];
h data[11];
cx data[6], syn;
cx flag[0], syn;
cx data[7], syn;
cx data[10], syn;
cx flag[0], syn;
cx data[11], syn;
h data[6];
h data[7];
h data[10];
h data[11];
m = measure syn;
h flag[0];
f[0] = measure flag[0];
