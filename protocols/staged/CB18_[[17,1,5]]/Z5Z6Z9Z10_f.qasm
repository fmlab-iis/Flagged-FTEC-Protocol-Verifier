OPENQASM 3.0;
include "stdgates.inc";

qubit[17] data;
qubit syn;
qubit[1] flag;

bit m;
bit[1] f;

// Z5 Z6 Z9 Z10
reset syn;
reset flag[0];
h flag[0];
cx data[4], syn;
cx flag[0], syn;
cx data[5], syn;
cx data[8], syn;
cx flag[0], syn;
cx data[9], syn;
m = measure syn;
h flag[0];
f[0] = measure flag[0];
