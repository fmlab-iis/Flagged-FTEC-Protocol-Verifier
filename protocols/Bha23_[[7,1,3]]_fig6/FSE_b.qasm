OPENQASM 3.0;
include "stdgates.inc";

qubit[7] qd;
qubit[6] qm;
bit[6] cm;

// qm[0]: IIIXXXX
// qm[1]: IXXIIXX
// qm[2]: XIXIXIX
// qm[3]: IIIZZZZ
// qm[4]: IZZIIZZ
// qm[5]: ZIZIZIZ
h qm[0];
h qm[1];
h qm[2];
h qm[3];
h qm[4];
h qm[5];
cx qm[0], qd[3];
cx qm[0], qd[4];
cx qm[0], qd[5];
cx qm[0], qd[6];
barrier qd, qm;
cx qm[1], qd[1];
cx qm[1], qd[2];
cx qm[1], qd[5];
cx qm[1], qd[6];
barrier qd, qm;
cx qm[2], qd[0];
cx qm[2], qd[2];
cx qm[2], qd[4];
cx qm[2], qd[6];
barrier qd, qm;
cz qm[3], qd[3];
cz qm[3], qd[4];
cz qm[3], qd[5];
cz qm[3], qd[6];
barrier qd, qm;
cz qm[4], qd[1];
cz qm[4], qd[2];
cz qm[4], qd[5];
cz qm[4], qd[6];
barrier qd, qm;
cz qm[5], qd[0];
cz qm[5], qd[2];
cz qm[5], qd[4];
cz qm[5], qd[6];
barrier qd, qm;
h qm[0];
h qm[1];
h qm[2];
h qm[3];
h qm[4];
h qm[5];
cm[0] = measure qm[0];
cm[1] = measure qm[1];
cm[2] = measure qm[2];
cm[3] = measure qm[3];
cm[4] = measure qm[4];
cm[5] = measure qm[5];
