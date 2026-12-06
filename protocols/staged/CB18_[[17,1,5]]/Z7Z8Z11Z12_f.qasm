OPENQASM 3.0;
include "stdgates.inc";

qubit[17] data;
qubit syn;
qubit[1] flag;

bit m;
bit[1] f;

// Z7 Z8 Z11 Z12
reset syn;
reset flag[0];
h flag[0];
cx data[6], syn;
cx flag[0], syn;
cx data[7], syn;
cx data[10], syn;
cx flag[0], syn;
cx data[11], syn;
m = measure syn;
h flag[0];
f[0] = measure flag[0];
