OPENQASM 3.0;
include "stdgates.inc";

qubit[17] data;
qubit syn;
qubit[1] flag;

bit m;
bit[1] f;

// X5 X6 X9 X10
reset syn;
reset flag[0];
h flag[0];
h data[4];
h data[5];
h data[8];
h data[9];
cx data[4], syn;
cx flag[0], syn;
cx data[5], syn;
cx data[8], syn;
cx flag[0], syn;
cx data[9], syn;
h data[4];
h data[5];
h data[8];
h data[9];
m = measure syn;
h flag[0];
f[0] = measure flag[0];
