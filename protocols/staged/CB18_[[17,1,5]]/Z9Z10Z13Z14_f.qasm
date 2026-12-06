OPENQASM 3.0;
include "stdgates.inc";

qubit[17] data;
qubit syn;
qubit[1] flag;

bit m;
bit[1] f;

// Z9 Z10 Z13 Z14
reset syn;
reset flag[0];
h flag[0];
cx data[8], syn;
cx flag[0], syn;
cx data[9], syn;
cx data[12], syn;
cx flag[0], syn;
cx data[13], syn;
m = measure syn;
h flag[0];
f[0] = measure flag[0];
