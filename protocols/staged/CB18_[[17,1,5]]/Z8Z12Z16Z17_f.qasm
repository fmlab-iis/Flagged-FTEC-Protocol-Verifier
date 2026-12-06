OPENQASM 3.0;
include "stdgates.inc";

qubit[17] data;
qubit syn;
qubit[1] flag;

bit m;
bit[1] f;

// Z8 Z12 Z16 Z17
reset syn;
reset flag[0];
h flag[0];
cx data[7], syn;
cx flag[0], syn;
cx data[11], syn;
cx data[15], syn;
cx flag[0], syn;
cx data[16], syn;
m = measure syn;
h flag[0];
f[0] = measure flag[0];
