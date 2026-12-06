OPENQASM 3.0;
include "stdgates.inc";

qubit[7] qd;
qubit[3] qm;
bit[3] cm;

// qm[0]: IIIZZZZ
// qm[1]: IZZIIZZ
// qm[2]: ZIZIZIZ
h qm[0];
cz qm[0], qd[3];
cz qm[0], qd[4];
cz qm[0], qd[5];
cz qm[0], qd[6];
h qm[0];
h qm[1];
cz qm[1], qd[1];
cz qm[1], qd[2];
cz qm[1], qd[5];
cz qm[1], qd[6];
h qm[1];
h qm[2];
cz qm[2], qd[0];
cz qm[2], qd[2];
cz qm[2], qd[4];
cz qm[2], qd[6];
h qm[2];
cm[0] = measure qm[0];
cm[1] = measure qm[1];
cm[2] = measure qm[2];
