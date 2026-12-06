OPENQASM 3.0;
include "stdgates.inc";

qubit[5] data;
qubit[4] syn;
qubit[2] flag;
bit[4] m;
bit[2] f;

// syn[0]: XZZXI
// syn[1]: XIXZZ
// syn[2]: ZZXIX
// syn[3]: ZXIXZ
reset syn[0];
h syn[0];
reset syn[1];
h syn[1];
reset syn[2];
h syn[2];
reset syn[3];
h syn[3];
reset flag[0];
reset flag[1];
cz syn[2], data[0];
cz syn[0], data[1];
cx syn[1], data[2];
cx syn[3], data[3];
cx syn[0], flag[0];
cx syn[2], flag[1];
cz syn[2], data[1];
cz syn[0], data[2];
cx syn[1], flag[0];
cx syn[3], flag[1];
cz syn[3], data[0];
cx syn[2], data[2];
cx syn[0], data[3];
cz syn[1], data[4];
cx syn[1], data[0];
cx syn[3], data[1];
cx syn[0], flag[0];
cx syn[2], flag[1];
cx syn[0], data[0];
cx syn[2], data[4];
cx syn[1], flag[0];
cx syn[3], flag[1];
cz syn[1], data[3];
cz syn[3], data[4];
h syn[0];
m[0] = measure syn[0];
h syn[2];
m[1] = measure syn[2];
h syn[1];
m[2] = measure syn[1];
h syn[3];
m[3] = measure syn[3];
f[0] = measure flag[0];
f[1] = measure flag[1];
