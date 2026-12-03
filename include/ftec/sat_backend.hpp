#pragma once

// The SAT backend: Algorithm 1 of the verification paper, terminating path
// by terminating path, with the SAT encodings of its Sec. 4.1 solved by
// CaDiCaL.
//
// A fault assignment is an input data error (two variables per data qubit,
// Eq. 9) and a Pauli fault after every two-qubit gate on the path (four
// variables per location, Eq. 10); activity variables count them. Every
// Pauli label is propagated through the circuits symbolically: Clifford gates
// only permute and XOR the labels, so each label, measured bit and residual
// data error is a XOR of fault variables (Fig. 7). The path constraint
// substitutes the measured bits into the FPDL branch guards along the path.
//
// Per terminating path:
//   correctability       Eq. 11: two executions, same record, residual errors
//                        differing by a nontrivial logical operator
//                        (normalizer membership Eq. 12, stabilizer
//                        nonmembership Eq. 13); tried for budgets 0..t to find
//                        the fewest faults that break the path;
//   Condition 1          every execution of the path detects t faults (the
//                        counting rule of ftec/rounds.hpp, encoded over the
//                        measured bits) and Eq. 14 is unsatisfiable;
//   Condition 2          some m < t is the detected-fault lower bound of the
//                        rounds before the last t - m + 1, and every execution
//                        of the path ends in t - m + 1 identical, unflagged
//                        full rounds (the guards force them; Sec. 4.2.2);
//   Condition 3          Eq. 15 is unsatisfiable for every s = 0..t
//                        (minimum weight via Eq. 16);
//   flag condition       Eq. 17 for every circuit of the repeated suffix of a
//                        path that satisfies Condition 2, with T = t - m.
// A path is a control-flow bug when it satisfies none of the three
// conditions (an end() path applies no correction: Condition 3 only). Each
// condition has to hold for the whole path, as in Algorithm 1; the BDD walk
// instead asks it of every measurement record separately.
//
// Circuit correctness (Def. 3.1) has its own query, Eq. 18.

#include "ftec/dag.hpp"
#include "ftec/verify.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace ftec {

struct SatOptions {
    bool input_errors = true;   // false: r = 0
};

struct SatStatistics {
    std::size_t queries   = 0;   // solver calls
    std::size_t satisfied = 0;
    std::size_t max_vars = 0, max_clauses = 0;   // largest formula
    double      encode_seconds = 0, solve_seconds = 0;

    [[nodiscard]] std::string to_string() const;
};

[[nodiscard]] VerifyResult verify_sat(const Dag& dag, const VerifyOptions& options,
                                      const SatOptions& sat_options, SatStatistics& stats);

// Eq. 18 for every distinct circuit: an input data error that leaves the
// circuit as an inequivalent error, or that flips a syndrome bit other than
// by its commutation with the declared generator. One problem per circuit.
[[nodiscard]] std::vector<std::string> sat_circuit_correctness(const Dag& dag, SatStatistics& stats);

} // namespace ftec
