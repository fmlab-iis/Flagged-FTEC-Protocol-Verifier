OPENQASM 3.0;
include "stdgates.inc";

qubit[7] qd;
qubit[1] qm;
qubit[1] qf;
bit[1] cm;
bit[1] cf;

// IZZXXYY
h qm[0];
cz qm[0], qd[1];
cx qm[0], qf[0];
cz qm[0], qd[2];
cx qm[0], qd[3];
cx qm[0], qd[4];
cy qm[0], qd[5];
cx qm[0], qf[0];
cy qm[0], qd[6];
h qm[0];
cm[0] = measure qm[0];
cf[0] = measure qf[0];
