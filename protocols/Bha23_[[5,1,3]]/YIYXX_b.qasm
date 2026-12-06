OPENQASM 3.0;
include "stdgates.inc";

qubit[5] data;
qubit syn;

bit m;

gate meas_z_component d, a {
    cz d, a;
}

gate meas_x_component d, a {
    cx a, d;
}

gate meas_y_component d, a {
    cy a, d;
}

// YIYXX
reset syn;
h syn;
meas_y_component data[0], syn;
meas_y_component data[2], syn;
meas_x_component data[3], syn;
meas_x_component data[4], syn;
h syn;
m = measure syn;
