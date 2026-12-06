OPENQASM 3.0;
include "stdgates.inc";

qubit[17] data;
qubit syn;
qubit[1] flag;

bit m;
bit[1] f;

// X1 X3 X5 X6
reset syn;
reset flag[0];
h flag[0];
h data[0];
h data[2];
h data[4];
h data[5];
cx data[0], syn;
cx flag[0], syn;
cx data[2], syn;
cx data[4], syn;
cx flag[0], syn;
cx data[5], syn;
h data[0];
h data[2];
h data[4];
h data[5];
m = measure syn;
h flag[0];
f[0] = measure flag[0];
