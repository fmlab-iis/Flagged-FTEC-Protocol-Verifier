OPENQASM 3.0;
include "stdgates.inc";

qubit[17] data;
qubit syn;
qubit[1] flag;

bit m;
bit[1] f;

// Z1 Z2 Z3 Z4
reset syn;
reset flag[0];
h flag[0];
cx data[0], syn;
cx flag[0], syn;
cx data[1], syn;
cx data[2], syn;
cx flag[0], syn;
cx data[3], syn;
m = measure syn;
h flag[0];
f[0] = measure flag[0];
