OPENQASM 3.0;
include "stdgates.inc";

qubit[17] data; qubit[4] syn; qubit[3] flag;
bit[4] m; bit[3] f;

// syn[0]: Z3 Z4 Z6 Z7 Z10 Z11 Z14 Z15
// syn[1]: Z1 Z2 Z3 Z4
// syn[2]: Z5 Z6 Z9 Z10
// syn[3]: Z1 Z3 Z5 Z6
reset syn; reset flag; h flag[0]; h flag[1]; h flag[2];
cx data[2],syn[0]; cx data[8],syn[2]; cx data[5],syn[3]; cx data[2],syn[1];
cx flag[1],syn[2]; cx flag[0],syn[0]; cx flag[2],syn[3]; cx data[3],syn[0];
cx flag[0],syn[1]; cx data[9],syn[2]; cx data[2],syn[3]; cx data[3],syn[1];
cx flag[1],syn[0]; cx data[5],syn[2]; cx data[0],syn[3]; cx data[14],syn[0];
cx flag[1],syn[2]; cx data[1],syn[1]; cx flag[2],syn[3]; cx data[13],syn[0];
cx flag[0],syn[1]; cx data[4],syn[2]; cx data[4],syn[3]; cx flag[2],syn[0];
cx data[0],syn[1]; cx data[10],syn[0]; cx data[6],syn[0]; cx flag[0],syn[0];
cx data[9],syn[0]; cx flag[2],syn[0]; cx flag[1],syn[0]; cx data[5],syn[0];
m=measure syn; h flag[0]; h flag[1]; h flag[2]; f=measure flag;
