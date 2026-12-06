OPENQASM 3.0;
include "stdgates.inc";

qubit[5] data;
qubit[2] syn;
qubit[1] flag;
bit[4] m;
bit[2] f;

// syn[0]: XZZXI
// syn[1]: XIXZZ
reset syn[0];
h syn[0];
reset syn[1];
h syn[1];
reset flag[0];
cz syn[0], data[1];
cx syn[1], data[2];
cx syn[0], flag[0];
cz syn[0], data[2];
cx syn[1], flag[0];
cx syn[0], data[3];
cz syn[1], data[4];
cx syn[0], flag[0];
cx syn[1], data[0];
cx syn[0], data[0];
cx syn[1], flag[0];
cz syn[1], data[3];
h syn[0];
m[0] = measure syn[0];
h syn[1];
m[2] = measure syn[1];
f[0] = measure flag[0];

// syn[0]: IXZZX
// syn[1]: ZXIXZ
reset syn[0];
h syn[0];
reset syn[1];
h syn[1];
reset flag[0];
cz syn[0], data[0];
cx syn[1], data[3];
cx syn[0], flag[0];
cz syn[0], data[1];
cx syn[1], flag[0];
cx syn[0], data[2];
cz syn[1], data[0];
cx syn[0], flag[0];
cx syn[1], data[1];
cx syn[0], data[4];
cx syn[1], flag[0];
cz syn[1], data[4];
h syn[0];
m[1] = measure syn[0];
h syn[1];
m[3] = measure syn[1];
f[1] = measure flag[0];
