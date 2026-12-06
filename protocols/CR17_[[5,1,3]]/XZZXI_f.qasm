OPENQASM 3.0;
include "stdgates.inc";

qubit[5] data;
qubit syn;
qubit flag;

bit m;
bit f;

gate meas_z_component d, a {
    cz a, d;
}

gate meas_x_component d, a {
    cx a, d;
}

// XZZXI
reset syn;
h syn;
reset flag;
meas_x_component data[0], syn;
cx syn, flag;
meas_z_component data[1], syn;
meas_z_component data[2], syn;
cx syn, flag;
meas_x_component data[3], syn;
h syn;
m = measure syn;
f = measure flag;
