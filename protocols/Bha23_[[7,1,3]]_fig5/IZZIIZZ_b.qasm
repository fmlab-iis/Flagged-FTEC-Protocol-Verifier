OPENQASM 3.0;
include "stdgates.inc";

qubit[7] qd;
qubit[1] qm;
bit[1] cm;

// IZZIIZZ
h qm[0];
cz qm[0], qd[1];
cz qm[0], qd[2];
cz qm[0], qd[5];
cz qm[0], qd[6];
h qm[0];
cm[0] = measure qm[0];
