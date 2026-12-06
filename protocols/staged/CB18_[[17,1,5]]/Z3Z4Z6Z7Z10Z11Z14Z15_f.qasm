OPENQASM 3.0;
include "stdgates.inc";

qubit[17] data;
qubit syn;
qubit[3] flag;

bit m;
bit[3] f;

// Z3 Z4 Z6 Z7 Z10 Z11 Z14 Z15
reset syn;
reset flag[0];
h flag[0];
reset flag[1];
h flag[1];
reset flag[2];
h flag[2];
cx data[2], syn;
cx flag[0], syn;
cx data[3], syn;
cx flag[1], syn;
cx data[5], syn;
cx flag[2], syn;
cx data[6], syn;
cx data[9], syn;
cx flag[0], syn;
cx data[10], syn;
cx flag[1], syn;
cx data[13], syn;
cx flag[2], syn;
cx data[14], syn;
m = measure syn;
h flag[0];
f[0] = measure flag[0];
h flag[1];
f[1] = measure flag[1];
h flag[2];
f[2] = measure flag[2];
