#include "ftec/rounds.hpp"

#include <algorithm>
#include <stdexcept>

namespace ftec {

const std::vector<std::optional<std::uint64_t>>& RoundModel::masks_of(const CircuitRef& circuit) {
    const std::string key = circuit.qasm.string() + "\n" + circuit.se_name;
    if (const auto found = masks_.find(key); found != masks_.end()) return found->second;
    const auto& gens = code_.generators;
    const auto vec = [](const std::string& p) {
        std::vector<bool> v(2 * p.size());
        for (std::size_t q = 0; q < p.size(); ++q) {
            v[2 * q]     = p[q] == 'X' || p[q] == 'Y';
            v[2 * q + 1] = p[q] == 'Z' || p[q] == 'Y';
        }
        return v;
    };
    // Row-reduce the generators, remembering each row as a combination.
    std::vector<std::pair<std::vector<bool>, std::uint64_t>> rows;
    for (std::size_t g = 0; g < gens.size(); ++g) rows.emplace_back(vec(gens[g]), std::uint64_t{1} << g);
    std::vector<std::size_t> pivots;
    std::size_t rk = 0;
    const std::size_t width = rows.empty() ? 0 : rows[0].first.size();
    for (std::size_t c = 0; c < width && rk < rows.size(); ++c) {
        std::size_t p = rk;
        while (p < rows.size() && !rows[p].first[c]) ++p;
        if (p == rows.size()) continue;
        std::swap(rows[p], rows[rk]);
        for (std::size_t i = 0; i < rows.size(); ++i) {
            if (i == rk || !rows[i].first[c]) continue;
            for (std::size_t j = 0; j < width; ++j) rows[i].first[j] = rows[i].first[j] ^ rows[rk].first[j];
            rows[i].second ^= rows[rk].second;
        }
        pivots.push_back(c);
        ++rk;
    }
    std::vector<std::optional<std::uint64_t>> out;
    for (const auto& m : circuit.measures) {
        auto v = vec(m);
        if (v.size() != width) { out.push_back(std::nullopt); continue; }
        std::uint64_t mask = 0;
        for (std::size_t i = 0; i < pivots.size(); ++i) {
            if (!v[pivots[i]]) continue;
            for (std::size_t j = 0; j < width; ++j) v[j] = v[j] ^ rows[i].first[j];
            mask ^= rows[i].second;
        }
        const bool zero = std::none_of(v.begin(), v.end(), [](bool b) { return b; });
        out.push_back(zero ? std::optional<std::uint64_t>(mask) : std::nullopt);
    }
    return masks_.emplace(key, std::move(out)).first->second;
}

Exposure RoundModel::exposure(const std::vector<std::pair<const CircuitRef*, const Outcome*>>& record) {
    Exposure ex;
    const std::size_t r = code_.generators.size();
    if (r > 64) throw std::runtime_error("protocol validity supports at most 64 stabilizer generators");
    // rounds
    for (std::size_t i = 0; i < record.size(); ++i) {
        const auto& masks = masks_of(*record[i].first);
        std::uint64_t seen = 0;
        for (const auto& b : ex.rounds.empty() ? std::vector<std::pair<std::uint64_t, bool>>{}
                                               : ex.rounds.back().bits) seen |= b.first;
        bool overlap = ex.rounds.empty();
        for (const auto& m : masks) {
            if (!m) { ex.readable = false; continue; }
            if (!ex.rounds.empty() && (seen & *m)) overlap = true;
        }
        if (overlap) ex.rounds.emplace_back();
        auto& round = ex.rounds.back();
        for (std::size_t j = 0; j < masks.size() && j < record[i].second->syndrome.size(); ++j) {
            if (masks[j]) round.bits.emplace_back(*masks[j], record[i].second->syndrome[j]);
        }
        bool raised = false;
        for (const bool f : record[i].second->flag) raised = raised || f;
        if (raised) { round.flagged = true; ++round.flagged_ses; }
        round.entries.push_back(i);
    }
    for (auto& round : ex.rounds) {
        std::vector<std::uint64_t> masks;
        for (const auto& b : round.bits) masks.push_back(b.first);
        round.full = static_cast<std::size_t>(rank(masks)) == r;
    }
    // count
    std::vector<std::pair<std::uint64_t, bool>> known;   // reduced rows
    for (std::size_t g = 0; g < r; ++g) known.emplace_back(std::uint64_t{1} << g, false);
    bool skip = false;
    ex.w_upto.push_back(0);
    for (const auto& round : ex.rounds) {
        struct Push { Exposure& e; ~Push() { e.w_upto.push_back(e.w); } } push{ex};
        if (round.flagged) { ex.w += round.flagged_ses; known.clear(); skip = false; continue; }
        bool compared = false, changed = false;
        for (const auto& [mask, value] : round.bits) {
            if (const auto p = predict(known, mask)) {
                compared = true;
                if (*p != value) changed = true;
            }
        }
        if (compared) {
            if (changed) { if (!skip) ++ex.w; skip = !skip; }
            else skip = false;
        }
        if (changed) known.clear();
        for (const auto& b : round.bits) learn(known, b.first, b.second);
    }
    return ex;
}

RoundModel::Grouping RoundModel::group(const std::vector<const CircuitRef*>& circuits) {
    // The grouping of exposure(), without the outcomes.
    Grouping out;
    std::uint64_t seen = 0;
    for (std::size_t i = 0; i < circuits.size(); ++i) {
        const auto& masks = masks_of(*circuits[i]);
        bool overlap = out.rounds.empty();
        for (const auto& m : masks) {
            if (!m) { out.readable = false; continue; }
            if (!out.rounds.empty() && (seen & *m)) overlap = true;
        }
        if (overlap) { out.rounds.emplace_back(); seen = 0; }
        out.rounds.back().push_back(i);
        for (const auto& m : masks) if (m) seen |= *m;
    }
    for (const auto& round : out.rounds) {
        std::vector<std::uint64_t> masks;
        for (const std::size_t e : round) {
            for (const auto& m : masks_of(*circuits[e])) if (m) masks.push_back(*m);
        }
        out.full.push_back(static_cast<std::size_t>(rank(masks)) == code_.generators.size());
    }
    return out;
}

int RoundModel::rank(std::vector<std::uint64_t> rows) {
    int rk = 0;
    for (int bit = 63; bit >= 0; --bit) {
        const std::uint64_t m = std::uint64_t{1} << bit;
        auto pivot = std::find_if(rows.begin() + rk, rows.end(), [&](std::uint64_t v) { return v & m; });
        if (pivot == rows.end()) continue;
        std::swap(*pivot, rows[static_cast<std::size_t>(rk)]);
        for (std::size_t i = 0; i < rows.size(); ++i) {
            if (i != static_cast<std::size_t>(rk) && (rows[i] & m)) rows[i] ^= rows[static_cast<std::size_t>(rk)];
        }
        ++rk;
    }
    return rk;
}
// Value of the product `mask` if the known equations fix it.
std::optional<bool> RoundModel::predict(const std::vector<std::pair<std::uint64_t, bool>>& known,
                                   std::uint64_t mask) {
    bool value = false;
    for (const auto& [row, v] : known) {   // rows are reduced: distinct leading bits
        const std::uint64_t lead = std::uint64_t{1} << (63 - __builtin_clzll(row));
        if (mask & lead) { mask ^= row; value ^= v; }
    }
    if (mask) return std::nullopt;
    return value;
}
void RoundModel::learn(std::vector<std::pair<std::uint64_t, bool>>& known, std::uint64_t mask, bool value) {
    for (const auto& [row, v] : known) {
        const std::uint64_t lead = std::uint64_t{1} << (63 - __builtin_clzll(row));
        if (mask & lead) { mask ^= row; value ^= v; }
    }
    if (!mask) return;   // already implied
    const std::uint64_t lead = std::uint64_t{1} << (63 - __builtin_clzll(mask));
    for (auto& [row, v] : known) {
        if (row & lead) { row ^= mask; v ^= value; }
    }
    known.emplace_back(mask, value);
}

std::size_t RoundModel::repeated_suffix(const Exposure& ex) {
    if (!ex.readable || ex.rounds.empty()) return 0;
    const auto& last = ex.rounds.back();
    std::size_t n = 0;
    for (auto it = ex.rounds.rbegin(); it != ex.rounds.rend(); ++it) {
        if (!it->full || it->flagged || it->bits != last.bits) break;
        ++n;
    }
    return n;
}

} // namespace ftec
