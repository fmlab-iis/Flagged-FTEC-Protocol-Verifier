#pragma once

#include "ftec/dag.hpp"

#include <string>

namespace ftec {

// The whole protocol as one OpenQASM 3 program: every syndrome-extraction
// circuit becomes a subroutine (its data and ancilla registers passed in, its
// syndrome and flag bits returned), and the decision tree becomes nested
// if / else if over the measured bits, as the guards of the FPDL program
// read them. Each terminating path ends in a comment naming its action
// (decode(...) or end()), since OpenQASM has no decoder to call.
[[nodiscard]] std::string export_qasm(const Dag& dag);

} // namespace ftec
