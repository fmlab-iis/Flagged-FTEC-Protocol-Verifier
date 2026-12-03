#pragma once

// Faults a measurement record detects (a lower bound, after CB18 Secs. 2.2
// and 3.1), shared by the BDD walk and the SAT backend.
//
// The measurements are grouped into rounds (a round ends when a generator is
// about to be measured again). Each SE circuit of a round that raises a flag
// is one detected fault (one fault sits in one circuit, and data errors raise
// no flag); afterwards nothing measured earlier is trusted. An unflagged round
// that disagrees with what is known of the syndrome is one detected fault,
// except the disagreement right after a counted one, which may be the same
// fault seen twice (CB18's rule for consecutive rounds); after a disagreement
// only the new round is trusted. Before anything is measured the syndrome is
// known to be trivial (the input is a codeword up to the input error), so a
// first nontrivial measurement is one detected fault, whether an input error
// or a circuit fault caused it (r + s). Knowledge is kept as GF(2) equations
// over the generators, so a bit that measures a product of generators is
// compared too.

#include "fpdl/parser.hpp"
#include "ftec/backend.hpp"
#include "ftec/dag.hpp"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace ftec {

struct Exposure {
    int w = 0;
    struct Round {
        std::vector<std::pair<std::uint64_t, bool>> bits;   // generator mask, flip
        bool                     flagged     = false;
        int                      flagged_ses = 0;   // SEs of the round that raised a flag
        bool                     full        = false;   // spans every generator
        std::vector<std::size_t> entries;           // record entries (0-based)
    };
    std::vector<Round> rounds;
    bool               readable = true;   // every bit is a product of generators
    std::vector<int>   w_upto;            // detected faults in the first i rounds
};

class RoundModel {
public:
    explicit RoundModel(const fpdl::CodeSpec& code) : code_(code) {}

    // Each syndrome bit of an SE as a product of the code's generators (a bit
    // mask over them), or nullopt if it is not in the stabilizer group (up to
    // sign).
    const std::vector<std::optional<std::uint64_t>>& masks_of(const CircuitRef& circuit);

    // Which entries form which round depends only on the circuits.
    struct Grouping {
        std::vector<std::vector<std::size_t>> rounds;   // entries of each round
        std::vector<bool>                     full;     // round spans every generator
        bool                                  readable = true;
    };
    Grouping group(const std::vector<const CircuitRef*>& circuits);

    // The count for one concrete record.
    Exposure exposure(const std::vector<std::pair<const CircuitRef*, const Outcome*>>& steps);

    // Trailing rounds that are full, unflagged and identical to the last one
    // (0 if a bit is not a product of generators).
    static std::size_t repeated_suffix(const Exposure& ex);

    // GF(2) helpers over generator masks: rows reduced to distinct leading bits.
    static int rank(std::vector<std::uint64_t> rows);
    static std::optional<bool> predict(const std::vector<std::pair<std::uint64_t, bool>>& known,
                                       std::uint64_t mask);
    static void learn(std::vector<std::pair<std::uint64_t, bool>>& known, std::uint64_t mask, bool value);

    [[nodiscard]] std::size_t generators() const { return code_.generators.size(); }

private:
    const fpdl::CodeSpec&                                             code_;
    std::map<std::string, std::vector<std::optional<std::uint64_t>>> masks_;
};

} // namespace ftec
