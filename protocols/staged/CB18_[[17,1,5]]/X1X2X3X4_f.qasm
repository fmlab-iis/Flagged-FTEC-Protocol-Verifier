OPENQASM 3.0;
include "stdgates.inc";

qubit[17] data;
qubit syn;
qubit[1] flag;

bit m;
bit[1] f;

// X1 X2 X3 X4
reset syn;
reset flag[0];
h flag[0];
h data[0];
h data[1];
h data[2];
h data[3];
cx data[0], syn;
cx flag[0], syn;
cx data[1], syn;
cx data[2], syn;
cx flag[0], syn;
cx data[3], syn;
h data[0];
h data[1];
h data[2];
h data[3];
m = measure syn;
h flag[0];
f[0] = measure flag[0];
