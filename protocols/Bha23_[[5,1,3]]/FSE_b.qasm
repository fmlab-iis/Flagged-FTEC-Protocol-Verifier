OPENQASM 3.0;
include "stdgates.inc";

qubit[5] data;
qubit syn;

bit[4] m;

gate meas_z_component d, a {
    cz d, a;
}

gate meas_x_component d, a {
    cx a, d;
}

// XZZXI
reset syn;
h syn;
meas_x_component data[0], syn;
meas_z_component data[1], syn;
meas_z_component data[2], syn;
meas_x_component data[3], syn;
h syn;
m[0] = measure syn;
barrier data, syn;

// IXZZX
reset syn;
h syn;
meas_x_component data[1], syn;
meas_z_component data[2], syn;
meas_z_component data[3], syn;
meas_x_component data[4], syn;
h syn;
m[1] = measure syn;
barrier data, syn;

// XIXZZ
reset syn;
h syn;
meas_x_component data[0], syn;
meas_x_component data[2], syn;
meas_z_component data[3], syn;
meas_z_component data[4], syn;
h syn;
m[2] = measure syn;
barrier data, syn;

// ZXIXZ
reset syn;
h syn;
meas_z_component data[0], syn;
meas_x_component data[1], syn;
meas_x_component data[3], syn;
meas_z_component data[4], syn;
h syn;
m[3] = measure syn;
