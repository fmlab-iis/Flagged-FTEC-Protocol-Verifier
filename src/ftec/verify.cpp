#include "ftec/verify.hpp"

#include "ftec/circuit_check.hpp"
#include "ftec/qasm.hpp"
#include "ftec/rounds.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <map>
#include <set>
#include <stdexcept>

namespace ftec {

namespace {

std::uint64_t pack(const std::vector<bool>& bits) {
    std::uint64_t value = 0;
    for (std::size_t i = 0; i < bits.size() && i < 64; ++i) {
        if (bits[i]) value |= (std::uint64_t{1} << i);
    }
    return value;
}

} // namespace

std::uint64_t Outcome::syndrome_value() const { return pack(syndrome); }
std::uint64_t Outcome::flag_value() const { return pack(flag); }

std::string Outcome::to_string() const {
    std::string out = "s=";
    for (const bool bit : syndrome) out += bit ? '1' : '0';
    if (syndrome.empty()) out += '-';
    if (!flag.empty()) {
        out += " f=";
        for (const bool bit : flag) out += bit ? '1' : '0';
    }
    return out;
}

namespace {
std::string record_text(const std::vector<RecordEntry>& record) {
    std::string out;
    for (std::size_t i = 0; i < record.size(); ++i) {
        if (i != 0) out += '|';
        for (const bool bit : record[i].read_syndrome()) out += bit ? '1' : '0';
        if (!record[i].outcome.flag.empty()) {
            out += ',';
            for (const bool bit : record[i].outcome.flag) out += bit ? '1' : '0';
        }
    }
    return out;
}
} // namespace

std::string PathFailure::record_string() const { return record_text(record); }
std::string ValidityFailure::record_string() const { return record_text(record); }
std::string FlagFailure::record_string() const { return record_text(record); }

namespace {

// ---------------------------------------------------------------------------
// Evaluating a branch guard against what has actually been measured.
//
// Terms are not just references and literals. Protocols that repeat a round
// and compare the two compare whole measurement records, so the grammar is
//
//   term := integer | true | false
//         | id_N ( .s | .f ) ( [ i ] )?      the Nth SE's cm / cf register
//         | [] | mr[]                        an empty record
//         | push( term , term )              a record with one more entry
//         | { term , ... }                   a concatenation, e.g. {s, f}
//
// Everything evaluates to a Value, which is either a scalar or a list, and
// equality is structural. That is what makes "the syndromes of rounds 17..32
// match those of rounds 1..16" -- CB18's branch condition -- decidable here
// rather than something the driver has to give up on.
// ---------------------------------------------------------------------------

struct Value {
    bool               is_list = false;
    std::uint64_t      scalar  = 0;
    std::vector<Value> items;

    bool operator==(const Value& other) const {
        if (is_list != other.is_list) return false;
        if (!is_list) return scalar == other.scalar;
        if (items.size() != other.items.size()) return false;
        for (std::size_t i = 0; i < items.size(); ++i) {
            if (!(items[i] == other.items[i])) return false;
        }
        return true;
    }
};

class TermReader {
public:
    TermReader(const std::string& text, const std::vector<RecordEntry>& record)
        : text_(text), record_(record) {}

    // Nullopt means "this driver cannot resolve the term", never "false".
    std::optional<Value> read_all() {
        auto value = read();
        if (!value) return std::nullopt;
        skip_space();
        if (position_ != text_.size()) return std::nullopt;
        return value;
    }

private:
    void skip_space() {
        while (position_ < text_.size() && (text_[position_] == ' ' || text_[position_] == '\t')) {
            ++position_;
        }
    }

    bool consume(char c) {
        skip_space();
        if (position_ < text_.size() && text_[position_] == c) { ++position_; return true; }
        return false;
    }

    bool consume_word(const std::string& word) {
        skip_space();
        if (text_.compare(position_, word.size(), word) != 0) return false;
        position_ += word.size();
        return true;
    }

    std::optional<std::size_t> read_index() {
        skip_space();
        const std::size_t begin = position_;
        while (position_ < text_.size() && std::isdigit(static_cast<unsigned char>(text_[position_]))) {
            ++position_;
        }
        if (position_ == begin) return std::nullopt;
        return std::stoull(text_.substr(begin, position_ - begin));
    }

    std::optional<Value> read() {
        skip_space();
        if (position_ >= text_.size()) return std::nullopt;

        if (consume('(')) {
            auto inner = read();
            if (!inner || !consume(')')) return std::nullopt;
            return inner;
        }
        if (consume_word("push")) {
            if (!consume('(')) return std::nullopt;
            auto base = read();
            if (!base || !consume(',')) return std::nullopt;
            auto item = read();
            if (!item || !consume(')')) return std::nullopt;
            if (!base->is_list) return std::nullopt;
            base->items.push_back(*item);
            return base;
        }
        if (consume_word("mr[]") || consume_word("[]")) {
            Value empty;
            empty.is_list = true;
            return empty;
        }
        if (consume('{')) {
            Value list;
            list.is_list = true;
            if (!consume('}')) {
                do {
                    auto item = read();
                    if (!item) return std::nullopt;
                    list.items.push_back(*item);
                } while (consume(','));
                if (!consume('}')) return std::nullopt;
            }
            return list;
        }
        if (consume_word("true"))  { Value v; v.scalar = 1; return v; }
        if (consume_word("false")) { Value v; v.scalar = 0; return v; }

        if (consume_word("id_")) {
            const auto event = read_index();
            if (!event || !consume('.')) return std::nullopt;
            const bool is_flag = consume_word("f");
            if (!is_flag && !consume_word("s")) return std::nullopt;

            std::optional<std::size_t> bit;
            if (consume('[')) {
                bit = read_index();
                if (!bit || !consume(']')) return std::nullopt;
            }
            return resolve(*event, is_flag, bit);
        }

        skip_space();
        if (position_ < text_.size() && std::isdigit(static_cast<unsigned char>(text_[position_]))) {
            const auto literal = read_index();
            if (!literal) return std::nullopt;
            Value v;
            v.scalar = *literal;
            return v;
        }
        return std::nullopt;
    }

    std::optional<Value> resolve(std::size_t event, bool is_flag,
                                 std::optional<std::size_t> bit) const {
        if (event == 0 || event > record_.size()) return std::nullopt;
        // Guards see the bits as the circuit reads them, so a -[...] row in
        // g: reads 1 when nothing happened.
        const RecordEntry& entry = record_[event - 1];
        const std::vector<bool> bits = is_flag ? entry.outcome.flag : entry.read_syndrome();
        Value value;
        if (bit) {
            if (*bit >= bits.size()) return std::nullopt;
            value.scalar = bits[*bit] ? 1u : 0u;
            return value;
        }
        value.scalar = pack(bits);
        return value;
    }

    const std::string&              text_;
    const std::vector<RecordEntry>& record_;
    std::size_t                     position_ = 0;
};

std::optional<Value> evaluate_term(const std::string& text,
                                   const std::vector<RecordEntry>& record) {
    TermReader reader(text, record);
    return reader.read_all();
}

std::optional<bool> evaluate(const fpdl::Condition& condition,
                             const std::vector<RecordEntry>& record) {
    using Kind = fpdl::Condition::Kind;
    switch (condition.kind) {
        case Kind::Constant:
            return condition.constant;
        case Kind::Equals: {
            const auto lhs = evaluate_term(condition.lhs, record);
            const auto rhs = evaluate_term(condition.rhs, record);
            if (!lhs || !rhs) return std::nullopt;
            return *lhs == *rhs;
        }
        case Kind::And: {
            if (condition.operands.size() != 2) return std::nullopt;
            const auto a = evaluate(condition.operands[0], record);
            const auto b = evaluate(condition.operands[1], record);
            // Short-circuit on a decided false even if the other side is not
            // resolvable: the conjunction is false either way.
            if (a && !*a) return false;
            if (b && !*b) return false;
            if (!a || !b) return std::nullopt;
            return *a && *b;
        }
        case Kind::Or: {
            if (condition.operands.size() != 2) return std::nullopt;
            const auto a = evaluate(condition.operands[0], record);
            const auto b = evaluate(condition.operands[1], record);
            if (a && *a) return true;
            if (b && *b) return true;
            if (!a || !b) return std::nullopt;
            return *a || *b;
        }
        case Kind::Not: {
            if (condition.operands.size() != 1) return std::nullopt;
            const auto inner = evaluate(condition.operands[0], record);
            if (!inner) return std::nullopt;
            return !*inner;
        }
    }
    return std::nullopt;
}

bool edge_admits(const DagEdge& edge, const std::vector<RecordEntry>& record) {
    for (const auto& guard : edge.guards) {
        const auto held = evaluate(guard.condition, record);
        if (!held) {
            throw std::runtime_error(
                "ftec::verify: cannot evaluate branch guard '" + guard.expression +
                "' against the measurement record; the protocol branches on something "
                "this driver does not know how to resolve");
        }
        if (*held != guard.expected) return false;
    }
    return true;
}

// ---------------------------------------------------------------------------

class Walker {
public:
    Walker(const Dag& dag, Backend& backend, const VerifyOptions& options,
           VerifyResult& result)
        : dag_(dag), backend_(backend), options_(options), result_(result) {}

    // Returns false to unwind when the caller asked to stop at the first failure.
    bool visit(std::size_t node, Backend::StateId state, std::vector<RecordEntry>& record) {
        ++result_.states_explored;
        const DagNode& current = dag_.nodes[node];

        if (current.kind == DagNode::Kind::Terminal) {
            ++result_.records_reached;
            if (reached_.insert(current.path_id).second) ++result_.paths_reached;
            if (auto failure = backend_.check(state)) {
                note_failure(current, record, *failure);
                if (options_.stop_at_first_failure) { result_.stopped_early = true; return false; }
            }
            if (options_.check_validity) {
                const auto started = std::chrono::steady_clock::now();
                check_validity(current, state, record);
                result_.validity_seconds += std::chrono::duration<double>(
                    std::chrono::steady_clock::now() - started).count();
                if (result_.stopped_early) return false;
            }
            return true;
        }

        // Start carries no circuit; its single child runs the first SE.
        if (current.kind == DagNode::Kind::Start) {
            return descend(node, state, record);
        }

        // An Se node runs its circuit, then each outcome picks a branch.
        ++result_.se_applications;
        auto outcomes = backend_.step(state, current.circuit);

        // Each outcome descends on its own and nothing is merged across them.
        // Two outcomes may well satisfy the same guard -- "s != 0 or f != 0"
        // accepts three of the four -- but they are different measurement
        // records: later guards read them, and so does the decoder, so they
        // stay apart. Merging happens inside a state instead, between fault
        // counts and between branches of a circuit whose measured bits agree.
        for (auto& [outcome, next_state] : outcomes) {
            record.push_back(RecordEntry{node, current.circuit.se_name, outcome, current.circuit.negated});
            const auto child = route(node, record);
            if (child) {
                if (!visit(*child, next_state, record)) {
                    record.pop_back();
                    return false;
                }
            }
            record.pop_back();
        }
        return true;
    }

private:
    bool descend(std::size_t node, Backend::StateId state, std::vector<RecordEntry>& record) {
        for (const auto& edge : dag_.edges) {
            if (edge.from != node) continue;
            if (!edge_admits(edge, record)) continue;
            if (!visit(edge.to, state, record)) return false;
        }
        return true;
    }

    std::optional<std::size_t> route(std::size_t node, const std::vector<RecordEntry>& record) {
        for (const auto& edge : dag_.edges) {
            if (edge.from != node) continue;
            if (edge_admits(edge, record)) return edge.to;
        }
        return std::nullopt;
    }

    void note_failure(const DagNode& terminal, const std::vector<RecordEntry>& record,
                      const Failure& failure) {
        if (result_.min_fault_count < 0 || failure.fault_count < result_.min_fault_count) {
            result_.min_fault_count = failure.fault_count;
        }
        result_.failures.push_back(PathFailure{terminal.path_id, terminal.terminal_action, record, failure, {}});
    }

  public:
    // The first counterexample of every path (in the reported order), traced.
    void explain_failures() {
        std::set<std::size_t> done;
        for (auto& f : result_.failures) {
            if (!done.insert(f.path_id).second) continue;
            const int budget = f.failure.fault_count;
            for (const auto& w : f.failure.witnesses) {
                f.explained.push_back(backend_.explain(
                    steps_of(f.record), w, [budget](int r, int s) { return r + s <= budget; }));
            }
        }
    }

  private:

    std::vector<ExplainStep> steps_of(const std::vector<RecordEntry>& record) const {
        std::vector<ExplainStep> steps;
        for (const auto& entry : record) steps.push_back(ExplainStep{&dag_.nodes[entry.node].circuit, entry.outcome});
        return steps;
    }


    // ---- protocol validity (Def. 3.9) ---------------------------------------
    //
    // Every record that reaches a terminal must satisfy one of:
    //   Cond 1  the record shows t detected faults, input errors counted as
    //           faults (r + s = t), and the residual errors of the levels with
    //           r + s = t have one ideal syndrome (phi_CF1 of Eq. 14 is unsat);
    //   Cond 2  at least m < t detected faults, then t - m + 1 consecutive
    //           identical, unflagged full rounds (structural, no faults searched);
    //   Cond 3  every residual error from input weight r and s faults,
    //           r + s <= t, has minimum weight <= s.
    // A decode() terminal may use any of them (Thm. 3.10 builds the decoder;
    // under Cond 3 it applies no correction). An end() terminal applies no
    // correction by construction, so only Cond 3 can justify it (Sec. 4.1.3).
    // Part (2): wherever the path's guards force the form of Cond 2, the
    // repeated suffix must satisfy the (t - m)-flag condition, whichever
    // condition settles the records.

    // Faults the record detects: see RoundModel (ftec/rounds.hpp).
    Exposure exposure(const std::vector<RecordEntry>& record) {
        std::vector<std::pair<const CircuitRef*, const Outcome*>> steps;
        for (const auto& e : record) steps.emplace_back(&dag_.nodes[e.node].circuit, &e.outcome);
        return rounds_.exposure(steps);
    }
    static std::size_t repeated_suffix(const Exposure& ex) { return RoundModel::repeated_suffix(ex); }

    // Fill the per-condition fields of a validity counterexample.
    void explain_validity(ValidityFailure& failure, const Backend::TerminalFacts& facts,
                          const Exposure& ex) {
        failure.detected = ex.w;
        for (std::size_t i = 0; i < ex.rounds.size(); ++i) {
            RoundSummary round;
            for (const std::size_t e : ex.rounds[i].entries) round.steps.push_back(e + 1);
            round.flagged = ex.rounds[i].flagged;
            round.counted = ex.w_upto[i + 1] - ex.w_upto[i];
            failure.rounds.push_back(std::move(round));
        }
        if (!options_.explain) return;
        const int t = dag_.code.fault_budget();
        const auto steps = steps_of(failure.record);
        if (!facts.same_syndrome) {
            for (const auto& w : facts.syndrome_witnesses) {
                failure.split.push_back(backend_.explain(steps, w, [t](int r, int s) { return r + s == t; }));
            }
        }
        if (!facts.weight_bounded) {
            const int wr = facts.weight_r, ws = facts.weight_s;
            failure.heavy = backend_.explain(steps, facts.weight_witness,
                                             [wr, ws](int r, int s) { return r == wr && s == ws; });
        }
    }

    static ValidityFailure validity_failure(std::size_t path, const std::string& action,
                                            const std::vector<RecordEntry>& record, std::string reason) {
        ValidityFailure failure;
        failure.path_id = path;
        failure.terminal_action = action;
        failure.record = record;
        failure.reason = std::move(reason);
        return failure;
    }

    // Def. 3.9 speaks of the paths of a decision tree that branches on the
    // outcomes, and of conditions those paths' guards guarantee. An FPDL path
    // can merge executions such a tree keeps apart (a guard on a counter), so:
    //   * Cond 1 and Cond 3 are checked record by record (Eq. 14 and the
    //     Cond 3 query quantify over the executions of one record anyway);
    //   * Cond 2 is checked for the class of records of the path whose rounds
    //     before the last t - m + 1 detect exactly m < t faults: m is the
    //     detected-fault lower bound the record gives (Sec. 4.2.2), not a
    //     number to choose, so a record that has detected t faults before
    //     those rounds is not a Cond 2 record at all. The class is what a guard on
    //     the faults detected so far can tell apart; Cond 2 holds for it when
    //     EVERY record in it ends in t - m + 1 identical, unflagged full
    //     rounds, so the guards, not chance, force the repetition.
    // A path is a control-flow bug when one of its records satisfies none.
    struct ClassState {
        bool                     form = true;
        std::size_t              records = 0;
        std::map<std::string, std::pair<const CircuitRef*, std::size_t>> flags;
        std::vector<RecordEntry> flags_example;
    };
    struct Needing {                    // a record only Cond 2 could settle
        std::uint32_t            classes = 0;   // classes it has the form in
        bool                     strict  = false;   // needs it only if Cond 3 may not settle decode()
    };
    struct PathState {
        bool                     decode = true;
        std::size_t              records = 0, c1 = 0, c3 = 0;
        std::vector<RecordEntry> first;
        std::size_t              failing = 0;   // records nothing settles (end paths)
        std::optional<ValidityFailure> example;
        std::map<int, ClassState> classes;
        std::vector<Needing>     needing;
        std::vector<ValidityFailure> needing_examples;   // parallel to needing, first few kept
    };
    std::map<std::size_t, PathState> paths_;

    // ---- per path (Algorithm 1), the default ------------------------------
    struct PathAll {
        bool                     decode = true;
        std::size_t              records = 0, c1 = 0, c3 = 0;
        std::vector<RecordEntry> first;
        std::optional<ValidityFailure> fail1, fail3;   // a record Cond 1 / Cond 3 fails on
        // For each m < t: the fewest faults any record detects before its
        // last t - m + 1 rounds, whether every record ends in those rounds
        // repeated, and the circuits of those rounds (for the flag condition).
        std::vector<int>         least;
        std::vector<bool>        form;
        std::vector<std::map<std::string, std::pair<const CircuitRef*, std::size_t>>> suffix;
        std::vector<std::vector<RecordEntry>> least_example;
    };
    std::map<std::size_t, PathAll> whole_;

    void check_path_record(const DagNode& terminal, Backend::StateId state, const std::vector<RecordEntry>& record) {
        const auto facts = backend_.terminal_facts(state);
        const Exposure ex = exposure(record);
        const int t = dag_.code.fault_budget();
        PathAll& path = whole_[terminal.path_id];
        if (path.records++ == 0) {
            path.first = record;
            path.decode = terminal.terminal_action != "end";
            path.least.assign(static_cast<std::size_t>(t), t + 1);
            path.form.assign(static_cast<std::size_t>(t), true);
            path.suffix.resize(static_cast<std::size_t>(t));
            path.least_example.resize(static_cast<std::size_t>(t));
        }
        const bool c1 = ex.w >= t && facts.same_syndrome;
        const bool c3 = facts.weight_bounded;
        path.c1 += c1;
        path.c3 += c3;
        if (!c1 && !path.fail1 && path.decode) {
            path.fail1 = validity_failure(terminal.path_id, terminal.terminal_action, record, "");
            path.fail1->why1 = !facts.same_syndrome ? facts.syndrome_detail
                : "an execution of this path detects " + std::to_string(ex.w) + " fault(s), fewer than t = " +
                  std::to_string(t) + " (record " + PathFailure{0, {}, record, {}, {}}.record_string() + ")";
            explain_validity(*path.fail1, facts, ex);
        }
        if (!c3 && !path.fail3) {
            path.fail3 = validity_failure(terminal.path_id, terminal.terminal_action, record, "");
            path.fail3->why3 = facts.weight_detail;
            explain_validity(*path.fail3, facts, ex);
            if (!path.decode && options_.stop_at_first_failure) result_.stopped_early = true;   // settled: a bug
        }
        if (!path.decode) return;
        const std::size_t n = ex.rounds.size();
        const std::size_t have = repeated_suffix(ex);
        for (int m = 0; m < t; ++m) {
            const auto i = static_cast<std::size_t>(m);
            const std::size_t need = static_cast<std::size_t>(t - m + 1);
            if (n < need) { path.form[i] = false; continue; }
            const int wp = ex.w_upto[n - need];
            if (wp < path.least[i]) { path.least[i] = wp; path.least_example[i] = record; }
            if (!(ex.readable && have >= need)) path.form[i] = false;
            if (!path.form[i]) continue;
            for (std::size_t r = n - need; r < n; ++r) {
                for (const std::size_t e : ex.rounds[r].entries) {
                    const CircuitRef& circuit = dag_.nodes[record[e].node].circuit;
                    auto& slot = path.suffix[i][circuit.qasm.string() + "\n" + circuit.se_name];
                    slot.first = &circuit;
                    ++slot.second;
                }
            }
        }
    }

    void finish_paths() {
        const int t = dag_.code.fault_budget();
        for (auto& [path_id, path] : whole_) {
            const bool all1 = path.decode && path.c1 == path.records;
            const bool all3 = path.c3 == path.records;
            // Cond 2: the largest m < t that every record's rounds before the
            // last t - m + 1 reach and one meets exactly, with those rounds
            // repeated on every record.
            std::optional<int> m2;
            for (int m = t - 1; m >= 0 && path.decode && !m2; --m) {
                const auto i = static_cast<std::size_t>(m);
                if (path.least[i] == m && path.form[i]) m2 = m;
            }
            const bool use3 = !path.decode || options_.decode_may_use_cond3;
            const bool ok = path.decode ? (all1 || m2 || (use3 && all3)) : all3;
            const bool ok_strict = path.decode ? (all1 || m2) : all3;
            if (ok) ++result_.by_condition[all1 ? 0 : m2 ? 1 : 2];
            if (!ok_strict) ++result_.invalid_paths_strict;
            PathValidity pv{path_id, path.decode ? "decode" : "end", path.records, path.c1,
                            m2 ? path.records : 0, path.c3, ok ? 0u : 1u, path.first};
            pv.cond1 = path.decode ? path.c1 : 0;
            result_.by_path.push_back(pv);

            if (!ok) {
                const std::string end = "does not apply: an end() terminal applies no correction";
                ValidityFailure v = path.fail3 ? *path.fail3 : *path.fail1;
                v.why1 = path.decode ? (all1 ? "holds" : path.fail1->why1) : end;
                v.why2 = path.decode ? "the guards force no t - m + 1 identical, unflagged full rounds after a "
                                       "detected-fault lower bound m < t"
                                     : end;
                v.why3 = all3 ? "holds" : path.fail3->why3;
                v.reason = path.decode ? "Cond 1: " + v.why1 + "; Cond 2: " + v.why2 + "; Cond 3: " + v.why3
                                       : "ends without decoding, so only Cond 3 applies, but " + v.why3;
                if (path.fail1) {
                    v.record1 = path.fail1->record;
                    v.split = path.fail1->split;
                    v.detected = path.fail1->detected;
                    v.rounds = path.fail1->rounds;
                }
                if (path.fail3) {
                    v.record3 = path.fail3->record;
                    v.heavy = path.fail3->heavy;
                }
                result_.validity_failures.push_back(std::move(v));
            }

            // Def. 3.9 (2): the repeated suffix of a Cond 2 path satisfies the
            // (t - m)-flag condition.
            if (!m2 || result_.stopped_early) continue;
            const int k = t - *m2;
            for (const auto& [key, slot] : path.suffix[static_cast<std::size_t>(*m2)]) {
                const CircuitRef& circuit = *slot.first;
                std::optional<std::string> problem;
                if (k > 0) problem = backend_.flag_condition(circuit, k);
                if (!problem && !flags_ignore(circuit)) problem = std::string("raises a flag without any fault");
                if (!problem) continue;
                FlagFailure* entry = nullptr;
                for (auto& f : result_.flag_failures) {
                    if (f.se_name == circuit.se_name && f.k == k) entry = &f;
                }
                if (!entry) {
                    result_.flag_failures.push_back(FlagFailure{circuit.se_name, k, *problem, {}, 0, path_id,
                                                                path.least_example[static_cast<std::size_t>(*m2)], circuit, {}});
                    entry = &result_.flag_failures.back();
                    if (options_.explain && k > 0) entry->witness = backend_.explain_flag(circuit, k);
                }
                entry->paths.insert(path_id);
                entry->records += slot.second;
            }
        }
        result_.invalid_records = result_.validity_failures.size();
    }

    void check_validity(const DagNode& terminal, Backend::StateId state,
                        const std::vector<RecordEntry>& record) {
        if (!options_.by_record) { check_path_record(terminal, state, record); return; }
        const auto facts = backend_.terminal_facts(state);
        const Exposure ex = exposure(record);
        const int t = dag_.code.fault_budget();
        PathState& path = paths_[terminal.path_id];
        path.decode = terminal.terminal_action != "end";
        if (path.records++ == 0) path.first = record;

        const bool c1 = ex.w >= t && facts.same_syndrome;
        const bool c3 = facts.weight_bounded;
        if (c1) ++path.c1;
        if (c3) ++path.c3;
        if (!path.decode) {
            if (c3) { ++result_.by_condition[2]; return; }
            if (!path.example) {
                path.example = validity_failure(terminal.path_id, terminal.terminal_action, record,
                    "ends without decoding, so only Cond 3 applies, but " + facts.weight_detail);
                path.example->why1 = path.example->why2 = "does not apply: an end() terminal applies no correction";
                path.example->why3 = facts.weight_detail;
                explain_validity(*path.example, facts, ex);
            }
            ++path.failing;
            // Nothing can settle this record later: a control-flow bug now.
            if (options_.stop_at_first_failure) result_.stopped_early = true;
            return;
        }

        // Classes and the form of Cond 2.
        std::uint32_t with_form = 0;
        const std::size_t n = ex.rounds.size();
        const std::size_t have = repeated_suffix(ex);
        for (int c = 0; c < t; ++c) {
            const int m = c;
            const std::size_t need = static_cast<std::size_t>(t - m + 1);
            const std::size_t prefix = n >= need ? n - need : n;
            const int wp = ex.w_upto[prefix];
            if (wp != c) continue;
            ClassState& cls = path.classes[c];
            ++cls.records;
            const bool form = ex.readable && n >= need && have >= need;
            if (!form) { cls.form = false; cls.flags.clear(); continue; }
            with_form |= std::uint32_t{1} << c;
            if (!cls.form) continue;
            if (cls.flags_example.empty()) cls.flags_example = record;
            for (std::size_t r = n - need; r < n; ++r) {
                for (const std::size_t e : ex.rounds[r].entries) {
                    const CircuitRef& circuit = dag_.nodes[record[e].node].circuit;
                    auto& slot = cls.flags[circuit.qasm.string() + "\n" + circuit.se_name];
                    slot.first = &circuit;
                    ++slot.second;
                }
            }
        }

        if (c1) { ++result_.by_condition[0]; return; }
        const bool by3 = c3 && options_.decode_may_use_cond3;
        if (by3) ++result_.by_condition[2];
        path.needing.push_back(Needing{with_form, by3});
        // A record that is not settled now and has the form of Cond 2 in no
        // class can never be settled: it is a control-flow bug already. Only
        // whether Cond 2 is forced has to wait for the rest of the path.
        const bool definite = !by3 && with_form == 0;
        const bool stop = definite && options_.stop_at_first_failure;
        if (stop) path.needing_examples.clear();
        if (path.needing_examples.size() < 1 && !by3) {
            const std::string why1 = !facts.same_syndrome ? facts.syndrome_detail
                : "the record detects " + std::to_string(ex.w) + " fault(s), fewer than t = " + std::to_string(t);
            const std::string why2 = !ex.readable
                ? std::string("an SE measures something that is not a product of the code's generators")
                : with_form ? std::string("the guards do not force the repeated rounds (other records of this path in the same class do not repeat)")
                            : "the record does not end in t - m + 1 identical unflagged full rounds (it has " + std::to_string(have) + ")";
            path.needing_examples.push_back(validity_failure(terminal.path_id, terminal.terminal_action, record,
                "Cond 1: " + why1 + "; Cond 2: " + why2 + "; Cond 3: " + facts.weight_detail));
            auto& example = path.needing_examples.back();
            example.why1 = why1;
            example.why2 = why2;
            example.why3 = facts.weight_detail;
            explain_validity(example, facts, ex);
        }
        if (stop) result_.stopped_early = true;
    }

  public:
    // Settle Cond 2 class by class, report the paths with a record nothing
    // settles, and check the flag condition of every class where Cond 2 holds
    // (Def. 3.9 (2)), whichever condition settles its records.
    void finish() {
        if (!options_.by_record) { finish_paths(); return; }
        const int t = dag_.code.fault_budget();
        for (auto& [path_id, path] : paths_) {
            std::uint32_t forced = 0;
            for (const auto& [c, cls] : path.classes) if (cls.form && cls.records) forced |= std::uint32_t{1} << c;
            std::optional<ValidityFailure> example = path.example;
            std::size_t failing = path.failing;
            bool strict_bug = path.failing > 0;
            PathValidity pv{path_id, path.decode ? "decode" : "end", path.records, path.c1, 0, path.c3, 0, {}};
            pv.example = path.first;
            for (const auto& nd : path.needing) {
                const bool by2 = (nd.classes & forced) != 0;
                if (by2) ++pv.cond2;
                if (!by2) strict_bug = true;
                if (by2) { if (!nd.strict) ++result_.by_condition[1]; continue; }
                if (nd.strict) continue;          // settled by Cond 3
                ++failing;
                if (!example && !path.needing_examples.empty()) example = path.needing_examples.front();
            }
            for (auto& [c, cls] : path.classes) {
                // After an early stop the classes are incomplete: whether
                // Cond 2 is forced, and so the flag condition, is not known.
                if (result_.stopped_early) break;
                if (!(forced >> c & 1)) continue;
                const int k = t - c;
                for (const auto& [key, slot] : cls.flags) {
                    const CircuitRef& circuit = *slot.first;
                    std::optional<std::string> problem;
                    if (k > 0) problem = backend_.flag_condition(circuit, k);
                    if (!problem && !flags_ignore(circuit)) problem = std::string("raises a flag without any fault");
                    if (!problem) continue;
                    FlagFailure* entry = nullptr;
                    for (auto& f : result_.flag_failures) {
                        if (f.se_name == circuit.se_name && f.k == k) entry = &f;
                    }
                    if (!entry) {
                        result_.flag_failures.push_back(
                            FlagFailure{circuit.se_name, k, *problem, {}, 0, path_id, cls.flags_example, circuit, {}});
                        entry = &result_.flag_failures.back();
                        if (options_.explain && k > 0) entry->witness = backend_.explain_flag(circuit, k);
                    }
                    entry->paths.insert(path_id);
                    entry->records += slot.second;
                }
            }
            if (strict_bug) ++result_.invalid_paths_strict;
            pv.failing = failing;
            result_.by_path.push_back(std::move(pv));
            if (example && failing) {
                result_.validity_failures.push_back(*example);
                extra_invalid_records_ += failing - 1;
            }
        }
        result_.invalid_records = result_.validity_failures.size() + extra_invalid_records_;
    }

  private:
    std::size_t extra_invalid_records_ = 0;

    bool flags_ignore(const CircuitRef& circuit) {
        const std::string key = circuit.qasm.string();
        if (const auto found = ignore_.find(key); found != ignore_.end()) return found->second;
        const bool ok = flags_ignore_data(parse_qasm_file(circuit.qasm), circuit);
        return ignore_.emplace(key, ok).first->second;
    }

    std::map<std::string, bool>                                    ignore_;

    std::set<std::size_t> reached_;
    const Dag&           dag_;
    Backend&             backend_;
    const VerifyOptions& options_;
    VerifyResult&        result_;
    RoundModel           rounds_{dag_.code};   // after dag_
};

} // namespace

VerifyResult verify(const Dag& dag, Backend& backend, const VerifyOptions& options) {
    VerifyResult result;
    result.protocol = dag.protocol;
    result.tau      = dag.code.fault_budget();

    backend.begin(dag.code, result.tau);
    result.validity_checked = options.check_validity;

    std::vector<RecordEntry> record;
    Walker walker(dag, backend, options, result);
    walker.visit(dag.root(), backend.initial_state(), record);
    if (options.check_validity) {
        const auto started = std::chrono::steady_clock::now();
        walker.finish();
        result.validity_seconds +=
            std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    }

    std::stable_sort(result.failures.begin(), result.failures.end(),
                     [](const PathFailure& a, const PathFailure& b) {
                         if (a.failure.fault_count != b.failure.fault_count) {
                             return a.failure.fault_count < b.failure.fault_count;
                         }
                         return a.path_id < b.path_id;
                     });
    if (options.explain) walker.explain_failures();
    return result;
}

} // namespace ftec
