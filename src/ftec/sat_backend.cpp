#include "ftec/sat_backend.hpp"

#include "ftec/circuit_check.hpp"
#include "ftec/qasm.hpp"
#include "ftec/rounds.hpp"

#include <cadical.hpp>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <unordered_map>

namespace ftec {

namespace {

using Clock = std::chrono::steady_clock;

double seconds_since(Clock::time_point start) {
    return std::chrono::duration<double>(Clock::now() - start).count();
}

// ---------------------------------------------------------------------------
// A XOR of variables plus a constant: every Pauli label, measured bit and
// residual component is one, since Clifford gates only permute and XOR.
// ---------------------------------------------------------------------------

struct Lin {
    std::vector<int> v;   // sorted, distinct
    bool             c = false;
};

Lin lin_var(int var) { return Lin{{var}, false}; }

void lin_xor(Lin& a, const Lin& b) {
    if (b.v.empty()) { a.c ^= b.c; return; }
    std::vector<int> out;
    out.reserve(a.v.size() + b.v.size());
    std::size_t i = 0, j = 0;
    while (i < a.v.size() || j < b.v.size()) {
        if (j == b.v.size() || (i < a.v.size() && a.v[i] < b.v[j])) out.push_back(a.v[i++]);
        else if (i == a.v.size() || b.v[j] < a.v[i]) out.push_back(b.v[j++]);
        else { ++i; ++j; }
    }
    a.v = std::move(out);
    a.c ^= b.c;
}

Lin lin_sum(Lin a, const Lin& b) { lin_xor(a, b); return a; }

struct VecHash {
    std::size_t operator()(const std::vector<int>& v) const {
        std::size_t h = v.size();
        for (const int x : v) h ^= static_cast<std::size_t>(x) + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2);
        return h;
    }
};

// ---------------------------------------------------------------------------
// A CNF under construction in CaDiCaL, with the gates the encodings need.
// ---------------------------------------------------------------------------

class Cnf {
public:
    explicit Cnf(SatStatistics& stats) : solver_(std::make_unique<CaDiCaL::Solver>()), stats_(stats) {
        if (const char* config = std::getenv("FTEC_SAT_CONFIG")) solver_->configure(config);
        true_ = fresh();
        add({true_});
    }

    int fresh() { return ++vars_; }
    int T() const { return true_; }
    int F() const { return -true_; }
    int constant(bool b) const { return b ? true_ : -true_; }

    void add(std::initializer_list<int> clause) { add(std::vector<int>(clause)); }
    void add(const std::vector<int>& clause) {
        for (const int lit : clause) {
            if (lit == true_) return;   // satisfied
        }
        for (const int lit : clause) {
            if (lit != -true_) solver_->add(lit);
        }
        solver_->add(0);
        ++clauses_;
    }

    int x2(int a, int b) {
        if (a == true_) return -b;
        if (a == -true_) return b;
        if (b == true_) return -a;
        if (b == -true_) return a;
        if (a == b) return -true_;
        if (a == -b) return true_;
        const int r = fresh();
        add({-r, a, b});
        add({-r, -a, -b});
        add({r, -a, b});
        add({r, a, -b});
        return r;
    }

    int lit(const Lin& f) {
        if (f.v.empty()) return constant(f.c);
        int r;
        if (f.v.size() == 1) {
            r = f.v[0];
        } else if (const auto found = xors_.find(f.v); found != xors_.end()) {
            r = found->second;
        } else {
            r = f.v[0];
            for (std::size_t i = 1; i < f.v.size(); ++i) r = x2(r, f.v[i]);
            xors_.emplace(f.v, r);
        }
        return f.c ? -r : r;
    }

    int conj(std::vector<int> in) {
        std::vector<int> keep;
        for (const int a : in) {
            if (a == -true_) return -true_;
            if (a != true_) keep.push_back(a);
        }
        if (keep.empty()) return true_;
        if (keep.size() == 1) return keep[0];
        const int r = fresh();
        std::vector<int> back{r};
        for (const int a : keep) { add({-r, a}); back.push_back(-a); }
        add(back);
        return r;
    }
    int disj(std::vector<int> in) {
        for (int& a : in) a = -a;
        return -conj(std::move(in));
    }

    // out[j] <=> (number of true inputs) >= j + 1, for j < K (a totalizer).
    std::vector<int> count(const std::vector<int>& in, int K) {
        if (K <= 0) return {};
        if (in.empty()) return std::vector<int>(static_cast<std::size_t>(K), -true_);
        return count_range(in, 0, in.size(), K);
    }

    bool solve(const std::vector<int>& assumptions) {
        for (const int a : assumptions) {
            if (a == true_) continue;
            if (a == -true_) { ++stats_.queries; return false; }
            solver_->assume(a);
        }
        const auto started = Clock::now();
        const int answer = solver_->solve();
        stats_.solve_seconds += seconds_since(started);
        if (std::getenv("FTEC_SAT_TRACE")) {
            std::fprintf(stderr, "[sat]   query: %d vars, %zu clauses, %zu assumptions -> %s in %.3f s\n", vars_,
                         clauses_, assumptions.size(), answer == 10 ? "sat" : "unsat", seconds_since(started));
        }
        ++stats_.queries;
        stats_.max_vars = std::max(stats_.max_vars, static_cast<std::size_t>(vars_));
        stats_.max_clauses = std::max(stats_.max_clauses, clauses_);
        if (answer == 10) ++stats_.satisfied;
        if (answer != 10 && answer != 20) throw std::runtime_error("sat backend: the solver gave up");
        return answer == 10;
    }

    bool value(int lit) const {
        if (lit == true_) return true;
        if (lit == -true_) return false;
        return solver_->val(lit) == lit;   // val() gives lit when lit is true, -lit when false
    }
    bool value(const Lin& f) const {
        bool b = f.c;
        for (const int v : f.v) b ^= solver_->val(v) > 0;
        return b;
    }

private:
    std::vector<int> count_range(const std::vector<int>& in, std::size_t lo, std::size_t hi, int K) {
        if (hi - lo == 1) {
            std::vector<int> out(static_cast<std::size_t>(K), -true_);
            out[0] = in[lo];
            return out;
        }
        const std::size_t mid = (lo + hi) / 2;
        const auto a = count_range(in, lo, mid, K);
        const auto b = count_range(in, mid, hi, K);
        const auto at = [&](const std::vector<int>& v, int i) {   // v_0 = true, beyond = false
            if (i == 0) return true_;
            if (i > static_cast<int>(v.size())) return -true_;
            return v[static_cast<std::size_t>(i - 1)];
        };
        std::vector<int> c(static_cast<std::size_t>(K));
        for (int k = 0; k < K; ++k) c[static_cast<std::size_t>(k)] = fresh();
        for (int i = 0; i <= K; ++i) {
            for (int j = 0; i + j <= K; ++j) {
                if (i + j >= 1) {   // a_i and b_j -> c_{i+j}
                    std::vector<int> cl;
                    if (i > 0) cl.push_back(-at(a, i));
                    if (j > 0) cl.push_back(-at(b, j));
                    cl.push_back(c[static_cast<std::size_t>(std::min(i + j, K) - 1)]);
                    add(cl);
                }
                if (i + j + 1 <= K) {   // not a_{i+1} and not b_{j+1} -> not c_{i+j+1}
                    add({at(a, i + 1), at(b, j + 1), -c[static_cast<std::size_t>(i + j)]});
                }
            }
        }
        return c;
    }

    std::unique_ptr<CaDiCaL::Solver> solver_;
    SatStatistics&                   stats_;
    int                              vars_ = 0;
    int                              true_ = 0;
    std::size_t                      clauses_ = 0;
    std::unordered_map<std::vector<int>, int, VecHash> xors_;
};

// ---------------------------------------------------------------------------
// Circuits, laid out as the BDD backend lays them out: data qubits first,
// then the qm register, then qf.
// ---------------------------------------------------------------------------

struct Layout {
    std::map<std::string, int> base;
    std::vector<int>           ancillas;
    int                        total = 0;
};

struct Circuit {
    const CircuitRef*          ref = nullptr;
    QasmProgram                program;
    Layout                     layout;
    std::string                syndrome_reg;
    std::optional<std::string> flag_reg;
    std::size_t                syndrome_width = 0, flag_width = 0;
};

class Circuits {
public:
    explicit Circuits(int data) : data_(data) {}

    const Circuit& of(const CircuitRef& ref) {
        const std::string key = ref.qasm.string() + "|" + ref.se_name;
        if (const auto found = cache_.find(key); found != cache_.end()) return *found->second;
        auto c = std::make_unique<Circuit>();
        c->ref = &ref;
        c->program = parse_qasm_file(ref.qasm);
        const auto width = [&](const std::string& name, const char* role) {
            if (!c->program.has_qubit_register(name)) {
                throw std::runtime_error("sat backend: " + ref.qasm.string() + " has no " + role +
                                         " register '" + name + "'");
            }
            return static_cast<int>(c->program.qubit_width(name));
        };
        if (width(ref.data_qubits, "qd") != data_) {
            throw std::runtime_error("sat backend: " + ref.qasm.string() +
                                     " does not have as many data qubits as the code");
        }
        c->layout.base[ref.data_qubits] = 0;
        int next = data_;
        const auto place = [&](const std::string& name, const char* role) {
            const int n = width(name, role);
            c->layout.base[name] = next;
            for (int i = 0; i < n; ++i) c->layout.ancillas.push_back(next + i);
            next += n;
        };
        place(ref.syndrome_qubits, "qm");
        if (ref.flag_qubits) place(*ref.flag_qubits, "qf");
        c->layout.total = next;

        const auto target_of = [&](const std::string& qubits) {
            std::optional<std::string> found;
            for (const auto& in : c->program.instructions) {
                if (in.kind != QasmInstruction::Kind::Measure || in.qubits.at(0).reg != qubits) continue;
                if (found && *found != in.target.reg) {
                    throw std::runtime_error("sat backend: " + ref.qasm.string() + " measures register '" +
                                             qubits + "' into two classical registers");
                }
                found = in.target.reg;
            }
            return found;
        };
        const auto syndrome = target_of(ref.syndrome_qubits);
        if (!syndrome) throw std::runtime_error("sat backend: " + ref.qasm.string() + " never measures qm");
        c->syndrome_reg = *syndrome;
        if (ref.flag_qubits) c->flag_reg = target_of(*ref.flag_qubits);
        for (const auto& reg : c->program.bits) {
            if (reg.name == c->syndrome_reg) c->syndrome_width = reg.width;
            if (c->flag_reg && reg.name == *c->flag_reg) c->flag_width = reg.width;
        }
        return *cache_.emplace(key, std::move(c)).first->second;
    }

    static int qubit(const QubitRef& ref, const Layout& layout) {
        const auto found = layout.base.find(ref.reg);
        if (found == layout.base.end()) {
            throw std::runtime_error("sat backend: register '" + ref.reg + "' has no role in this circuit");
        }
        return found->second + static_cast<int>(ref.index);
    }

private:
    int data_;
    std::map<std::string, std::unique_ptr<Circuit>> cache_;
};

// ---------------------------------------------------------------------------
// One execution: a fault assignment and what it does along a list of circuits.
// ---------------------------------------------------------------------------

struct Location {
    std::size_t              step = 0, instruction = 0;
    std::string              gate;
    std::vector<std::string> names;
    int                      x[2] = {0, 0}, z[2] = {0, 0};
    int                      active = 0;
};

struct Exec {
    std::vector<int>              in_x, in_z, in_active;
    std::vector<Location>         locations;
    std::vector<std::vector<Lin>> syndrome, flag;   // per step: flips
    std::vector<Lin>              res_x, res_z;     // data qubits at the end
    std::vector<int>              raised;           // per step: some flag bit flipped
};

void conjugate(std::vector<Lin>& fx, std::vector<Lin>& fz, const std::string& gate, const std::vector<int>& q) {
    if (gate == "x" || gate == "y" || gate == "z" || gate == "i" || gate == "id") return;
    if (gate == "h") { std::swap(fx[q[0]], fz[q[0]]); return; }
    if (gate == "s" || gate == "sdg") { lin_xor(fz[q[0]], fx[q[0]]); return; }
    if (q.size() != 2) throw std::runtime_error("sat backend: unsupported gate '" + gate + "'");
    const int a = q[0], b = q[1];
    if (gate == "cx") {
        lin_xor(fx[b], fx[a]);
        lin_xor(fz[a], fz[b]);
    } else if (gate == "cz") {
        lin_xor(fz[a], fx[b]);
        lin_xor(fz[b], fx[a]);
    } else if (gate == "cy") {
        // X_a -> X_a Y_b, Z_b -> Z_a Z_b, X_b -> Z_a X_b, Z_a -> Z_a.
        const Lin xb = fx[b], zb = fz[b];
        lin_xor(fz[a], xb);
        lin_xor(fz[a], zb);
        lin_xor(fx[b], fx[a]);
        lin_xor(fz[b], fx[a]);
    } else {
        throw std::runtime_error("sat backend: unsupported gate '" + gate + "'");
    }
}

Exec execute(Cnf& cnf, const std::vector<const Circuit*>& steps, int n, bool input, bool faults) {
    Exec ex;
    int total = n;
    for (const auto* c : steps) total = std::max(total, c->layout.total);
    std::vector<Lin> fx(static_cast<std::size_t>(total)), fz(static_cast<std::size_t>(total));
    if (input) {
        for (int j = 0; j < n; ++j) {
            const int x = cnf.fresh(), z = cnf.fresh();
            ex.in_x.push_back(x);
            ex.in_z.push_back(z);
            ex.in_active.push_back(cnf.disj({x, z}));   // Eq. 9
            fx[static_cast<std::size_t>(j)] = lin_var(x);
            fz[static_cast<std::size_t>(j)] = lin_var(z);
        }
    }
    for (std::size_t k = 0; k < steps.size(); ++k) {
        const Circuit& c = *steps[k];
        for (const int a : c.layout.ancillas) fx[static_cast<std::size_t>(a)] = fz[static_cast<std::size_t>(a)] = Lin{};
        std::map<std::string, std::vector<Lin>> bits;
        for (const auto& reg : c.program.bits) bits[reg.name].assign(reg.width, Lin{});
        for (std::size_t i = 0; i < c.program.instructions.size(); ++i) {
            const auto& in = c.program.instructions[i];
            switch (in.kind) {
                case QasmInstruction::Kind::Barrier:
                    break;
                case QasmInstruction::Kind::Reset: {
                    const auto q = static_cast<std::size_t>(Circuits::qubit(in.qubits[0], c.layout));
                    fx[q] = fz[q] = Lin{};
                    break;
                }
                case QasmInstruction::Kind::Measure: {
                    const auto q = static_cast<std::size_t>(Circuits::qubit(in.qubits[0], c.layout));
                    auto& reg = bits[in.target.reg];
                    if (in.target.index >= reg.size()) reg.resize(in.target.index + 1);
                    reg[in.target.index] = fx[q];   // a Z measurement flips on X and Y
                    break;
                }
                case QasmInstruction::Kind::Gate: {
                    std::vector<int> q;
                    for (const auto& ref : in.qubits) q.push_back(Circuits::qubit(ref, c.layout));
                    conjugate(fx, fz, in.gate, q);
                    if (faults && q.size() == 2) {   // Eq. 10: a fault after every two-qubit gate
                        Location loc;
                        loc.step = k;
                        loc.instruction = i;
                        loc.gate = in.gate;
                        for (const auto& ref : in.qubits) loc.names.push_back(ref.reg + "[" + std::to_string(ref.index) + "]");
                        for (int j = 0; j < 2; ++j) {
                            loc.x[j] = cnf.fresh();
                            loc.z[j] = cnf.fresh();
                            lin_xor(fx[static_cast<std::size_t>(q[static_cast<std::size_t>(j)])], lin_var(loc.x[j]));
                            lin_xor(fz[static_cast<std::size_t>(q[static_cast<std::size_t>(j)])], lin_var(loc.z[j]));
                        }
                        loc.active = cnf.disj({loc.x[0], loc.z[0], loc.x[1], loc.z[1]});
                        ex.locations.push_back(std::move(loc));
                    }
                    break;
                }
            }
        }
        std::vector<Lin> syn = bits[c.syndrome_reg], flg;
        syn.resize(c.syndrome_width);
        if (c.flag_reg) { flg = bits[*c.flag_reg]; flg.resize(c.flag_width); }
        std::vector<int> up;
        for (const auto& f : flg) up.push_back(cnf.lit(f));
        ex.raised.push_back(cnf.disj(up));
        ex.syndrome.push_back(std::move(syn));
        ex.flag.push_back(std::move(flg));
        for (const int a : c.layout.ancillas) fx[static_cast<std::size_t>(a)] = fz[static_cast<std::size_t>(a)] = Lin{};
    }
    for (int j = 0; j < n; ++j) {
        ex.res_x.push_back(fx[static_cast<std::size_t>(j)]);
        ex.res_z.push_back(fz[static_cast<std::size_t>(j)]);
    }
    return ex;
}

std::vector<int> all_active(const Exec& ex) {
    std::vector<int> out = ex.in_active;
    for (const auto& loc : ex.locations) out.push_back(loc.active);
    return out;
}
std::vector<int> fault_active(const Exec& ex) {
    std::vector<int> out;
    for (const auto& loc : ex.locations) out.push_back(loc.active);
    return out;
}

// The execution with fault assignment F xor D, from those of F and D.
Exec shifted(Cnf& cnf, const Exec& f, const Exec& d) {
    Exec out;
    for (std::size_t j = 0; j < f.in_x.size(); ++j) {
        out.in_x.push_back(cnf.x2(f.in_x[j], d.in_x[j]));
        out.in_z.push_back(cnf.x2(f.in_z[j], d.in_z[j]));
        out.in_active.push_back(cnf.disj({out.in_x.back(), out.in_z.back()}));
    }
    for (std::size_t i = 0; i < f.locations.size(); ++i) {
        Location loc = f.locations[i];
        for (int j = 0; j < 2; ++j) {
            loc.x[j] = cnf.x2(f.locations[i].x[j], d.locations[i].x[j]);
            loc.z[j] = cnf.x2(f.locations[i].z[j], d.locations[i].z[j]);
        }
        loc.active = cnf.disj({loc.x[0], loc.z[0], loc.x[1], loc.z[1]});
        out.locations.push_back(std::move(loc));
    }
    const auto add = [](const std::vector<std::vector<Lin>>& p, const std::vector<std::vector<Lin>>& q) {
        auto r = p;
        for (std::size_t k = 0; k < r.size(); ++k) for (std::size_t i = 0; i < r[k].size(); ++i) lin_xor(r[k][i], q[k][i]);
        return r;
    };
    out.syndrome = add(f.syndrome, d.syndrome);
    out.flag = add(f.flag, d.flag);
    for (std::size_t j = 0; j < f.res_x.size(); ++j) {
        out.res_x.push_back(lin_sum(f.res_x[j], d.res_x[j]));
        out.res_z.push_back(lin_sum(f.res_z[j], d.res_z[j]));
    }
    return out;
}

// Symplectic product of a data error (x, z) with a Pauli string.
Lin product(const std::vector<Lin>& x, const std::vector<Lin>& z, const std::string& p) {
    Lin out;
    for (std::size_t j = 0; j < p.size() && j < x.size(); ++j) {
        if (p[j] == 'Z' || p[j] == 'Y') lin_xor(out, x[j]);
        if (p[j] == 'X' || p[j] == 'Y') lin_xor(out, z[j]);
    }
    return out;
}

bool product(const std::string& e, const std::string& p) {
    bool out = false;
    for (std::size_t j = 0; j < p.size() && j < e.size(); ++j) {
        const bool ex = e[j] == 'X' || e[j] == 'Y', ez = e[j] == 'Z' || e[j] == 'Y';
        const bool px = p[j] == 'X' || p[j] == 'Y', pz = p[j] == 'Z' || p[j] == 'Y';
        out ^= (ex && pz) != (ez && px);
    }
    return out;
}

char pauli(bool x, bool z) { return x ? (z ? 'Y' : 'X') : (z ? 'Z' : 'I'); }

// ---------------------------------------------------------------------------
// The code: generators, logicals, and the minimum-weight test of Eq. 16.
// ---------------------------------------------------------------------------

struct CodeModel {
    int                      n = 0, t = 0;
    std::vector<std::string> generators, logicals;
    // Syndromes (generators, then logicals) of every Pauli of weight <= s.
    std::map<int, std::vector<std::vector<bool>>> light;

    const std::vector<std::vector<bool>>& light_syndromes(int s) {
        if (const auto found = light.find(s); found != light.end()) return found->second;
        std::set<std::vector<bool>> seen;
        std::string r(static_cast<std::size_t>(n), 'I');
        const auto add = [&]() {
            std::vector<bool> sigma;
            for (const auto& g : generators) sigma.push_back(product(r, g));
            for (const auto& l : logicals) sigma.push_back(product(r, l));
            seen.insert(sigma);
        };
        // Every R of weight <= s, by choosing positions in increasing order.
        const auto rec = [&](auto&& self, int from, int left) -> void {
            add();
            if (left == 0) return;
            for (int j = from; j < n; ++j) {
                for (const char c : std::string("XYZ")) {
                    r[static_cast<std::size_t>(j)] = c;
                    self(self, j + 1, left - 1);
                }
                r[static_cast<std::size_t>(j)] = 'I';
            }
        };
        rec(rec, 0, s);
        return light.emplace(s, std::vector<std::vector<bool>>(seen.begin(), seen.end())).first->second;
    }

    // sigma(W): the syndrome of W against every generator and logical.
    std::vector<int> sigma(Cnf& cnf, const std::vector<Lin>& x, const std::vector<Lin>& z) const {
        std::vector<int> out;
        for (const auto& g : generators) out.push_back(cnf.lit(product(x, z, g)));
        for (const auto& l : logicals) out.push_back(cnf.lit(product(x, z, l)));
        return out;
    }

    // Clauses, each guarded by `guard`, that say wt_min(W) > s: W R is in
    // no coset of S with R of weight <= s, i.e. sigma(W) differs from every
    // sigma(R) (Eq. 16).
    void heavier_than(Cnf& cnf, const std::vector<int>& sig, int s, int guard) {
        for (const auto& v : light_syndromes(s)) {
            std::vector<int> clause{-guard};
            for (std::size_t j = 0; j < v.size(); ++j) clause.push_back(v[j] ? -sig[j] : sig[j]);
            cnf.add(clause);
        }
    }
};

// ---------------------------------------------------------------------------
// Branch guards with the measured bits substituted (the path constraint).
// The term grammar is the BDD walk's (verify.cpp): integers, true/false,
// id_N.s / id_N.f with an optional [i], [] / mr[], push(a, b), {a, ...}.
// ---------------------------------------------------------------------------

struct SymValue {
    bool                  is_list = false;
    std::vector<int>      bits;    // scalar, least significant first
    std::vector<SymValue> items;
};

class SymTerms {
public:
    SymTerms(Cnf& cnf, const std::vector<std::vector<int>>& read, const std::vector<std::vector<int>>& flags)
        : cnf_(cnf), read_(read), flags_(flags) {}

    int condition(const fpdl::Condition& c) {
        using Kind = fpdl::Condition::Kind;
        switch (c.kind) {
            case Kind::Constant: return cnf_.constant(c.constant);
            case Kind::Equals:   return equal(term(c.lhs), term(c.rhs));
            case Kind::And:      return cnf_.conj({condition(c.operands.at(0)), condition(c.operands.at(1))});
            case Kind::Or:       return cnf_.disj({condition(c.operands.at(0)), condition(c.operands.at(1))});
            case Kind::Not:      return -condition(c.operands.at(0));
        }
        return cnf_.F();
    }

private:
    int equal(const SymValue& a, const SymValue& b) {
        if (a.is_list != b.is_list) return cnf_.F();
        if (a.is_list) {
            if (a.items.size() != b.items.size()) return cnf_.F();
            std::vector<int> all;
            for (std::size_t i = 0; i < a.items.size(); ++i) all.push_back(equal(a.items[i], b.items[i]));
            return cnf_.conj(all);
        }
        std::vector<int> all;
        const std::size_t w = std::max(a.bits.size(), b.bits.size());
        for (std::size_t i = 0; i < w; ++i) {
            const int x = i < a.bits.size() ? a.bits[i] : cnf_.F();
            const int y = i < b.bits.size() ? b.bits[i] : cnf_.F();
            all.push_back(-cnf_.x2(x, y));
        }
        return cnf_.conj(all);
    }

    SymValue term(const std::string& text) {
        text_ = &text;
        pos_ = 0;
        SymValue v = read();
        skip();
        if (pos_ != text.size()) fail();
        return v;
    }

    [[noreturn]] void fail() const {
        throw std::runtime_error("sat backend: cannot read the guard term '" + *text_ + "'");
    }
    void skip() { while (pos_ < text_->size() && std::isspace(static_cast<unsigned char>((*text_)[pos_]))) ++pos_; }
    bool eat(char c) { skip(); if (pos_ < text_->size() && (*text_)[pos_] == c) { ++pos_; return true; } return false; }
    bool word(const std::string& w) {
        skip();
        if (text_->compare(pos_, w.size(), w) != 0) return false;
        pos_ += w.size();
        return true;
    }
    std::size_t number() {
        skip();
        const std::size_t begin = pos_;
        while (pos_ < text_->size() && std::isdigit(static_cast<unsigned char>((*text_)[pos_]))) ++pos_;
        if (pos_ == begin) fail();
        return std::stoull(text_->substr(begin, pos_ - begin));
    }

    SymValue read() {
        skip();
        if (eat('(')) { SymValue v = read(); if (!eat(')')) fail(); return v; }
        if (word("push")) {
            if (!eat('(')) fail();
            SymValue base = read();
            if (!eat(',')) fail();
            SymValue item = read();
            if (!eat(')') || !base.is_list) fail();
            base.items.push_back(std::move(item));
            return base;
        }
        if (word("mr[]") || word("[]")) { SymValue v; v.is_list = true; return v; }
        if (eat('{')) {
            SymValue v;
            v.is_list = true;
            if (!eat('}')) {
                do { v.items.push_back(read()); } while (eat(','));
                if (!eat('}')) fail();
            }
            return v;
        }
        if (word("true"))  return constant(1);
        if (word("false")) return constant(0);
        if (word("id_")) {
            const std::size_t event = number();
            if (!eat('.')) fail();
            const bool is_flag = word("f");
            if (!is_flag && !word("s")) fail();
            if (event == 0 || event > read_.size()) fail();
            const auto& bits = is_flag ? flags_[event - 1] : read_[event - 1];
            SymValue v;
            if (eat('[')) {
                const std::size_t bit = number();
                if (!eat(']') || bit >= bits.size()) fail();
                v.bits = {bits[bit]};
            } else {
                v.bits = bits;
            }
            return v;
        }
        return constant(number());
    }

    SymValue constant(std::uint64_t value) {
        SymValue v;
        do { v.bits.push_back(cnf_.constant(value & 1)); value >>= 1; } while (value);
        return v;
    }

    Cnf&                                 cnf_;
    const std::vector<std::vector<int>>& read_;
    const std::vector<std::vector<int>>& flags_;
    const std::string*                   text_ = nullptr;
    std::size_t                          pos_ = 0;
};

// ---------------------------------------------------------------------------
// One terminating path: its circuits, guards and round structure.
// ---------------------------------------------------------------------------

struct PathModel {
    std::size_t                      path_id = 0, terminal = 0;
    std::string                      action;
    std::vector<std::size_t>         nodes;      // Se nodes, in order
    std::vector<const Circuit*>      circuits;
    std::vector<const fpdl::SymbolicConstraint*> guards;
    RoundModel::Grouping             grouping;
};

// The path constraint of one execution.
int path_constraint(Cnf& cnf, const PathModel& path, const Dag& dag, const Exec& ex) {
    std::vector<std::vector<int>> read, flags;
    for (std::size_t k = 0; k < path.nodes.size(); ++k) {
        const auto& ref = dag.nodes[path.nodes[k]].circuit;
        std::vector<int> r, f;
        for (std::size_t i = 0; i < ex.syndrome[k].size(); ++i) {
            Lin bit = ex.syndrome[k][i];
            if (i < ref.negated.size() && ref.negated[i]) bit.c = !bit.c;   // a -[...] row reads inverted
            r.push_back(cnf.lit(bit));
        }
        for (const auto& b : ex.flag[k]) f.push_back(cnf.lit(b));
        read.push_back(std::move(r));
        flags.push_back(std::move(f));
    }
    SymTerms terms(cnf, read, flags);
    std::vector<int> all;
    for (const auto* g : path.guards) {
        const int held = terms.condition(g->condition);
        all.push_back(g->expected ? held : -held);
    }
    return cnf.conj(all);
}

// Detected faults (ftec/rounds.hpp) as a circuit over one execution's bits:
// per round, the literals that each count one fault.
struct Counter {
    std::vector<std::vector<int>> increments;   // per round
    std::vector<int>              flagged;      // per round
};

Counter detected_faults(Cnf& cnf, const PathModel& path, const Dag& dag, const Exec& ex, RoundModel& rounds) {
    const auto& groups = path.grouping.rounds;
    const std::size_t R = groups.size();
    const std::size_t gens = rounds.generators();
    // Each round's bits: (generator mask, flip).
    std::vector<std::vector<std::pair<std::uint64_t, Lin>>> bits(R);
    for (std::size_t i = 0; i < R; ++i) {
        for (const std::size_t e : groups[i]) {
            const auto& masks = rounds.masks_of(dag.nodes[path.nodes[e]].circuit);
            for (std::size_t j = 0; j < masks.size() && j < ex.syndrome[e].size(); ++j) {
                if (masks[j]) bits[i].emplace_back(*masks[j], ex.syndrome[e][j]);
            }
        }
    }
    // Knowledge of rounds [s, i) (s = -1: the trivial syndrome first) as
    // reduced GF(2) rows with XOR-form values.
    using Row = std::pair<std::uint64_t, Lin>;
    const auto lead = [](std::uint64_t m) { return std::uint64_t{1} << (63 - __builtin_clzll(m)); };
    const auto learn = [&](std::vector<Row>& known, std::uint64_t mask, Lin value) {
        for (const auto& [row, v] : known) if (mask & lead(row)) { mask ^= row; lin_xor(value, v); }
        if (!mask) return;
        for (auto& [row, v] : known) if (row & lead(mask)) { row ^= mask; lin_xor(v, value); }
        known.emplace_back(mask, std::move(value));
    };
    const auto predict = [&](const std::vector<Row>& known, std::uint64_t mask) -> std::optional<Lin> {
        Lin value;
        for (const auto& [row, v] : known) if (mask & lead(row)) { mask ^= row; lin_xor(value, v); }
        if (mask) return std::nullopt;
        return value;
    };

    Counter out;
    // S[s + 1], s = -1..i: what is known of the syndrome before round i is
    // rounds [s, i) (one-hot); s = -1 adds the trivial syndrome first, and
    // s = i (right after a flag) knows nothing.
    std::vector<int> S{cnf.T(), cnf.F()};
    int skip = cnf.F();
    for (std::size_t i = 0; i < R; ++i) {
        std::vector<int> raised;
        for (const std::size_t e : groups[i]) raised.push_back(ex.raised[e]);
        const int flagged = cnf.disj(raised);
        out.flagged.push_back(flagged);

        std::vector<int> compared_if, changed_if;
        for (std::size_t s1 = 0; s1 < S.size(); ++s1) {   // s = s1 - 1
            std::vector<Row> known;
            if (s1 == 0) for (std::size_t g = 0; g < gens; ++g) known.emplace_back(std::uint64_t{1} << g, Lin{});
            const std::size_t from = s1 == 0 ? 0 : s1 - 1;
            for (std::size_t r = from; r < i; ++r) for (const auto& [m, v] : bits[r]) learn(known, m, v);
            bool compared = false;
            std::vector<int> diff;
            for (const auto& [m, v] : bits[i]) {
                if (const auto p = predict(known, m)) {
                    compared = true;
                    diff.push_back(cnf.lit(lin_sum(*p, v)));
                }
            }
            if (compared) compared_if.push_back(S[s1]);
            changed_if.push_back(cnf.conj({S[s1], cnf.disj(diff)}));
        }
        const int compared = cnf.disj(compared_if);
        const int changed = cnf.disj(changed_if);

        std::vector<int> inc;
        for (const int r : raised) inc.push_back(r);   // a flagged circuit is one fault
        inc.push_back(cnf.conj({-flagged, changed, -skip}));
        out.increments.push_back(inc);

        const int next_skip = cnf.conj({-flagged, cnf.disj({cnf.conj({changed, -skip}), cnf.conj({-compared, skip})})});
        std::vector<int> next(i + 3);
        for (std::size_t s1 = 0; s1 <= i; ++s1) next[s1] = cnf.conj({-flagged, -changed, S[s1]});   // s < i: keep
        next[i + 1] = cnf.conj({-flagged, cnf.disj({changed, S[i + 1]})});   // s = i: round i alone
        next[i + 2] = flagged;                                                // s = i + 1: nothing known
        S = std::move(next);
        skip = next_skip;
    }
    return out;
}

// The last `need` rounds are full, unflagged and identical (literal).
int repeated_form(Cnf& cnf, const PathModel& path, const Dag& dag, const Exec& ex, const Counter& counter,
                  RoundModel& rounds, std::size_t need) {
    const auto& g = path.grouping;
    const std::size_t R = g.rounds.size();
    if (!g.readable || need == 0 || R < need) return cnf.F();
    const auto round_bits = [&](std::size_t i) {
        std::vector<std::pair<std::uint64_t, Lin>> out;
        for (const std::size_t e : g.rounds[i]) {
            const auto& masks = rounds.masks_of(dag.nodes[path.nodes[e]].circuit);
            for (std::size_t j = 0; j < masks.size() && j < ex.syndrome[e].size(); ++j) {
                if (masks[j]) out.emplace_back(*masks[j], ex.syndrome[e][j]);
            }
        }
        return out;
    };
    const auto last = round_bits(R - 1);
    std::vector<int> all;
    for (std::size_t i = R - need; i < R; ++i) {
        if (!g.full[i]) return cnf.F();
        all.push_back(-counter.flagged[i]);
        const auto b = round_bits(i);
        if (b.size() != last.size()) return cnf.F();
        for (std::size_t j = 0; j < b.size(); ++j) {
            if (b[j].first != last[j].first) return cnf.F();
            all.push_back(-cnf.lit(lin_sum(b[j].second, last[j].second)));
        }
    }
    return cnf.conj(all);
}

// ---------------------------------------------------------------------------
// Reading a satisfying assignment back.
// ---------------------------------------------------------------------------

std::string data_string(const Cnf& cnf, const std::vector<Lin>& x, const std::vector<Lin>& z) {
    std::string out;
    for (std::size_t j = 0; j < x.size(); ++j) out += pauli(cnf.value(x[j]), cnf.value(z[j]));
    return out;
}

Provenance provenance(const Cnf& cnf, const Exec& ex, int n) {
    Provenance p;
    p.found = true;
    std::string input(static_cast<std::size_t>(n), 'I');
    for (std::size_t j = 0; j < ex.in_x.size(); ++j) input[j] = pauli(cnf.value(ex.in_x[j]), cnf.value(ex.in_z[j]));
    p.input_error = input;
    p.r = static_cast<int>(std::count_if(input.begin(), input.end(), [](char c) { return c != 'I'; }));
    for (const auto& loc : ex.locations) {
        std::string pl;
        for (int j = 0; j < 2; ++j) pl += pauli(cnf.value(loc.x[j]), cnf.value(loc.z[j]));
        if (pl == "II") continue;
        FaultSite site;
        site.step = loc.step + 1;
        site.instruction = loc.instruction;
        site.gate = loc.gate;
        site.qubits = loc.names;
        site.pauli = pl;
        p.faults.push_back(std::move(site));
    }
    p.s = static_cast<int>(p.faults.size());
    p.residual = data_string(cnf, ex.res_x, ex.res_z);
    return p;
}

std::vector<RecordEntry> record_of(const Cnf& cnf, const Exec& ex, const PathModel& path, const Dag& dag) {
    std::vector<RecordEntry> record;
    for (std::size_t k = 0; k < path.nodes.size(); ++k) {
        RecordEntry e;
        e.node = path.nodes[k];
        e.se_name = dag.nodes[e.node].circuit.se_name;
        e.negated = dag.nodes[e.node].circuit.negated;
        for (const auto& b : ex.syndrome[k]) e.outcome.syndrome.push_back(cnf.value(b));
        for (const auto& b : ex.flag[k]) e.outcome.flag.push_back(cnf.value(b));
        record.push_back(std::move(e));
    }
    return record;
}

std::string first_differing_generator(const Cnf& cnf, const Exec& a, const Exec& b, const CodeModel& code) {
    for (const auto& g : code.generators) {
        if (cnf.value(product(a.res_x, a.res_z, g)) != cnf.value(product(b.res_x, b.res_z, g))) return g;
    }
    return "?";
}

// ---------------------------------------------------------------------------
// Algorithm 1.
// ---------------------------------------------------------------------------

class SatVerifier {
public:
    SatVerifier(const Dag& dag, const VerifyOptions& options, const SatOptions& sat, SatStatistics& stats)
        : dag_(dag), options_(options), sat_(sat), stats_(stats), circuits_(dag.code.n), rounds_(dag.code) {
        code_.n = dag.code.n;
        code_.t = dag.code.fault_budget();
        code_.generators = dag.code.generators;
        code_.logicals = logical_operators(dag.code);
    }

    VerifyResult run() {
        VerifyResult result;
        result.protocol = dag_.protocol;
        result.tau = code_.t;
        result.validity_checked = options_.check_validity;
        auto paths = build_paths();
        if (const char* only = std::getenv("FTEC_SAT_ONLY")) {   // for profiling: one path
            const std::size_t id = std::stoull(only);
            paths.erase(std::remove_if(paths.begin(), paths.end(), [&](const PathModel& p) { return p.path_id != id; }),
                        paths.end());
        }

        // Correctability first, for every path (Algorithm 1, lines 4-5).
        std::vector<bool> reached(paths.size(), false);
        const bool progress = std::getenv("FTEC_SAT_PROGRESS") != nullptr;
        const auto began = Clock::now();
        for (std::size_t p = 0; p < paths.size(); ++p) {
            if (progress) {
                std::fprintf(stderr, "[sat] correctability %zu/%zu, %.1f s, %zu queries\n", p, paths.size(),
                             seconds_since(began), stats_.queries);
            }
            // FTEC_SAT_VALIDITY_ONLY (development): skip correctability.
            reached[p] = std::getenv("FTEC_SAT_VALIDITY_ONLY") ? true : check_correctability(paths[p], result);
            if (reached[p]) { ++result.paths_reached; ++result.records_reached; }
            result.se_applications += paths[p].nodes.size();
            if (options_.stop_at_first_failure && !result.failures.empty()) {
                result.stopped_early = true;
                return result;
            }
        }
        if (!options_.check_validity) return result;

        const auto started = Clock::now();
        for (std::size_t p = 0; p < paths.size(); ++p) {
            if (progress) {
                std::fprintf(stderr, "[sat] validity %zu/%zu, %.1f s, %zu queries\n", p, paths.size(),
                             seconds_since(began), stats_.queries);
            }
            if (!reached[p]) continue;
            check_validity(paths[p], result);
            if (options_.stop_at_first_failure && !result.validity_failures.empty()) {
                result.stopped_early = true;
                result.flag_failures.clear();
                break;
            }
        }
        result.invalid_records = result.validity_failures.size();
        result.validity_seconds = seconds_since(started);
        return result;
    }

private:
    std::vector<PathModel> build_paths() {
        std::map<std::size_t, std::size_t> parent;
        std::map<std::size_t, const DagEdge*> into;
        for (const auto& e : dag_.edges) { parent[e.to] = e.from; into[e.to] = &e; }
        std::vector<PathModel> out;
        for (const auto& node : dag_.nodes) {
            if (node.kind != DagNode::Kind::Terminal) continue;
            PathModel path;
            path.path_id = node.path_id;
            path.terminal = node.id;
            path.action = node.terminal_action;
            std::vector<std::size_t> chain;
            std::vector<const DagEdge*> edges;
            for (std::size_t at = node.id; parent.count(at); at = parent[at]) {
                edges.push_back(into[at]);
                chain.push_back(parent[at]);
            }
            std::reverse(chain.begin(), chain.end());
            std::reverse(edges.begin(), edges.end());
            for (const std::size_t id : chain) {
                if (dag_.nodes[id].kind != DagNode::Kind::Se) continue;
                path.nodes.push_back(id);
                path.circuits.push_back(&circuits_.of(dag_.nodes[id].circuit));
            }
            for (const auto* e : edges) for (const auto& g : e->guards) path.guards.push_back(&g);
            std::vector<const CircuitRef*> refs;
            for (const std::size_t id : path.nodes) refs.push_back(&dag_.nodes[id].circuit);
            path.grouping = rounds_.group(refs);
            out.push_back(std::move(path));
        }
        std::sort(out.begin(), out.end(), [](const PathModel& a, const PathModel& b) { return a.path_id < b.path_id; });
        return out;
    }

    Exec execution(Cnf& cnf, const PathModel& path) {
        const auto started = Clock::now();
        Exec ex = execute(cnf, path.circuits, code_.n, sat_.input_errors, true);
        stats_.encode_seconds += seconds_since(started);
        return ex;
    }

    // Eq. 11, for budgets 0..t; returns whether the path is reachable at all.
    bool check_correctability(const PathModel& path, VerifyResult& result) {
        const int t = code_.t;
        Cnf cnf(stats_);
        // The second execution as F2 = F1 xor D: every label is linear in the
        // fault variables, so the record of F2 is that of F1 plus that of D,
        // and Eq. 11's "same record" becomes "D leaves no mark on it". The
        // same formula as two independent executions, re-parameterised; the
        // record constraints then sit on D alone, which CDCL handles far
        // better than XORs that tie two executions together.
        Exec a = execution(cnf, path), d = execution(cnf, path);
        Exec b = shifted(cnf, a, d);
        // b has a's record, so the guards hold for b exactly when they hold
        // for a: its path constraint is implied and left out.
        cnf.add({path_constraint(cnf, path, dag_, a)});
        const auto wa = cnf.count(all_active(a), t + 1), wb = cnf.count(all_active(b), t + 1);
        if (!cnf.solve({-wa[static_cast<std::size_t>(t)]})) return false;   // no execution within t

        for (std::size_t k = 0; k < d.syndrome.size(); ++k) {   // the same record
            for (const auto& bit : d.syndrome[k]) cnf.add({-cnf.lit(bit)});
            for (const auto& bit : d.flag[k]) cnf.add({-cnf.lit(bit)});
        }
        // Implied: D is nontrivial only where F1 or F2 is, so wt(D) <= 2t.
        const auto wd = cnf.count(all_active(d), 2 * t + 1);
        cnf.add({-wd[static_cast<std::size_t>(2 * t)]});
        const std::vector<Lin>& dx = d.res_x;   // W1 W2
        const std::vector<Lin>& dz = d.res_z;
        for (const auto& g : code_.generators) cnf.add({-cnf.lit(product(dx, dz, g))});   // Eq. 12
        std::vector<int> logical;
        for (const auto& l : code_.logicals) logical.push_back(cnf.lit(product(dx, dz, l)));
        cnf.add(logical);   // Eq. 13

        // Budget t first: most paths are protected, and one query settles
        // them. Only a failing path is worth the smaller budgets, which give
        // the fewest faults that break it.
        if (!cnf.solve({-wa[static_cast<std::size_t>(t)], -wb[static_cast<std::size_t>(t)]})) return true;
        for (int budget = 0; budget <= t; ++budget) {
            if (budget < t && !cnf.solve({-wa[static_cast<std::size_t>(budget)], -wb[static_cast<std::size_t>(budget)]})) continue;
            if (budget == t && !cnf.solve({-wa[static_cast<std::size_t>(t)], -wb[static_cast<std::size_t>(t)]})) break;
            PathFailure f;
            f.path_id = path.path_id;
            f.terminal_action = path.action;
            f.record = record_of(cnf, a, path, dag_);
            f.failure.fault_count = budget;
            const Provenance pa = provenance(cnf, a, code_.n), pb = provenance(cnf, b, code_.n);
            f.failure.detail = pa.residual + " and " + pb.residual +
                               " share the record but differ by a logical operator";
            f.failure.witnesses = {pa.residual, pb.residual};
            if (options_.explain) f.explained = {pa, pb};
            if (result.min_fault_count < 0 || budget < result.min_fault_count) result.min_fault_count = budget;
            result.failures.push_back(std::move(f));
            break;
        }
        return true;
    }

    struct Witness {
        Provenance               prov;
        std::vector<RecordEntry> record;
        int                      detected = 0;
    };

    void check_validity(const PathModel& path, VerifyResult& result) {
        const int t = code_.t;
        const bool ends = path.action != "decode";

        // One execution, with selectors for each question.
        Cnf one(stats_);
        Exec ex = execution(one, path);
        one.add({path_constraint(one, path, dag_, ex)});
        const auto in_count = one.count(ex.in_active, t + 1);
        const auto fault_count = one.count(fault_active(ex), t + 1);
        const auto total = one.count(all_active(ex), t + 1);
        one.add({-total[static_cast<std::size_t>(t)]});   // wt(F) <= t
        const Counter counter = detected_faults(one, path, dag_, ex, rounds_);
        std::vector<int> every;
        for (const auto& inc : counter.increments) every.insert(every.end(), inc.begin(), inc.end());
        const auto w = one.count(every, t + 1);
        const auto witness = [&]() {
            Witness wt;
            wt.prov = provenance(one, ex, code_.n);
            wt.record = record_of(one, ex, path, dag_);
            // The counter circuit must agree with the concrete count
            // (ftec/rounds) round by round on every execution it produces.
            const auto concrete = summary(wt.record);
            wt.detected = concrete.first;
            for (std::size_t i = 0; i < counter.increments.size() && i < concrete.second.size(); ++i) {
                int symbolic = 0;
                for (const int lit : counter.increments[i]) symbolic += one.value(lit) ? 1 : 0;
                if (symbolic != concrete.second[i].counted && std::getenv("FTEC_SAT_TRACE")) {
                    for (const int lit : counter.increments[i]) std::fprintf(stderr, "  inc lit %d = %d\n", lit, one.value(lit) ? 1 : 0);
                    std::fprintf(stderr, "  flagged = %d, round entries:", one.value(counter.flagged[i]) ? 1 : 0);
                    for (const std::size_t e : path.grouping.rounds[i]) std::fprintf(stderr, " %zu(raised %d)", e, one.value(ex.raised[e]) ? 1 : 0);
                    std::fprintf(stderr, "\n  concrete steps:");
                    for (const auto st : concrete.second[i].steps) std::fprintf(stderr, " %zu", st);
                    std::fprintf(stderr, " flagged %d\n", concrete.second[i].flagged ? 1 : 0);
                    for (const auto& e : wt.record) { std::fprintf(stderr, "  f="); for (const bool b : e.outcome.flag) std::fprintf(stderr, "%d", b ? 1 : 0); std::fprintf(stderr, "\n"); }
                }
                if (symbolic != concrete.second[i].counted) {
                    throw std::runtime_error("sat backend: the detected-fault circuit counts " + std::to_string(symbolic) +
                                             " in round " + std::to_string(i + 1) + " of path " +
                                             std::to_string(path.path_id) + ", the record " +
                                             std::to_string(concrete.second[i].counted));
                }
            }
            return wt;
        };

        // A self-test of the counter circuit, for development: random
        // executions of this path, each checked against ftec/rounds.
        if (const char* n = std::getenv("FTEC_SAT_SELFTEST")) {
            std::vector<int> vars;
            for (std::size_t j = 0; j < ex.in_x.size(); ++j) { vars.push_back(ex.in_x[j]); vars.push_back(ex.in_z[j]); }
            for (const auto& loc : ex.locations) for (int j = 0; j < 2; ++j) { vars.push_back(loc.x[j]); vars.push_back(loc.z[j]); }
            std::uint64_t seed = 0x9e3779b97f4a7c15ULL ^ path.path_id;
            const auto next = [&]() { seed ^= seed << 13; seed ^= seed >> 7; seed ^= seed << 17; return seed; };
            for (long k = 0, tries = std::atol(n); k < tries && !vars.empty(); ++k) {
                std::vector<int> pick;
                for (int j = 0, c = static_cast<int>(next() % static_cast<std::uint64_t>(2 * t + 1)); j < c; ++j) pick.push_back(vars[next() % vars.size()]);
                if (one.solve(pick)) (void)witness();
            }
        }

        // Condition 1: every execution detects t faults, and Eq. 14 is unsat.
        bool c1 = false;
        std::string why1;
        std::vector<Provenance> split;
        std::vector<RecordEntry> record1;
        std::optional<Witness> few;
        if (!ends) {
            if (t > 0 && one.solve({-w[static_cast<std::size_t>(t - 1)]})) {
                few = witness();
                why1 = "an execution of this path detects " + std::to_string(few->detected) +
                       " fault(s), fewer than t = " + std::to_string(t) + " (record " + record_string(few->record) + ")";
                record1 = few->record;
            } else {
                auto pair = cf1(path);
                if (pair) {
                    why1 = pair->detail;
                    split = {pair->a, pair->b};
                    record1 = pair->record;
                } else {
                    c1 = true;
                }
            }
        } else {
            why1 = "does not apply: an end() terminal applies no correction";
        }

        // Condition 2: the largest m < t that is the lower bound of the
        // rounds before the last t - m + 1, all of which the guards force to
        // be identical, unflagged and full.
        std::optional<int> m2;
        std::optional<Witness> tight;
        std::string why2 = ends ? "does not apply: an end() terminal applies no correction" : "";
        const std::size_t R = path.grouping.rounds.size();
        for (int m = t - 1; m >= 0 && !ends; --m) {
            const std::size_t need = static_cast<std::size_t>(t - m + 1);
            if (R < need) continue;
            std::vector<int> prefix;
            for (std::size_t i = 0; i + need < R; ++i) prefix.insert(prefix.end(), counter.increments[i].begin(), counter.increments[i].end());
            const auto wp = one.count(prefix, m + 1);
            const int form = repeated_form(one, path, dag_, ex, counter, rounds_, need);
            if (m > 0 && one.solve({-wp[static_cast<std::size_t>(m - 1)]})) continue;   // some detect fewer
            if (!one.solve({-wp[static_cast<std::size_t>(m)]})) continue;                // m is not the bound
            const Witness at_bound = witness();
            if (one.solve({-form})) continue;                                           // not forced
            m2 = m;
            tight = at_bound;
            break;
        }
        if (!ends && !m2) {
            why2 = "the guards force no t - m + 1 identical, unflagged full rounds after a detected-fault "
                   "lower bound m < t";
        }

        // Condition 3: Eq. 15 unsat for every s.
        bool c3 = true;
        std::string why3;
        std::optional<Witness> heavy;
        for (int s = 0; s <= t && c3; ++s) {
            const int sel = one.fresh();
            code_.heavier_than(one, code_.sigma(one, ex.res_x, ex.res_z), s, sel);
            std::vector<int> assume{sel};
            if (t - s + 1 <= t + 1 && t - s < static_cast<int>(in_count.size())) assume.push_back(-in_count[static_cast<std::size_t>(t - s)]);
            if (s > 0) assume.push_back(fault_count[static_cast<std::size_t>(s - 1)]);
            assume.push_back(-fault_count[static_cast<std::size_t>(s)]);
            if (one.solve(assume)) {
                c3 = false;
                heavy = witness();
                why3 = heavy->prov.residual + " (input weight " + std::to_string(heavy->prov.r) + ", " +
                       std::to_string(s) + " fault(s)) is not within weight " + std::to_string(s) +
                       " of the code space";
            }
            one.add({-sel});
        }
        if (c3) why3 = "holds";

        // Settled?
        const bool use3 = ends || options_.decode_may_use_cond3;
        const bool ok = ends ? c3 : (c1 || m2.has_value() || (use3 && c3));
        const bool ok_strict = ends ? c3 : (c1 || m2.has_value());
        if (ok) {
            const int which = (!ends && c1) ? 0 : (!ends && m2) ? 1 : 2;
            ++result.by_condition[which];
        }
        if (!ok_strict) ++result.invalid_paths_strict;

        PathValidity pv;
        pv.path_id = path.path_id;
        pv.terminal_action = path.action;
        pv.records = 1;
        pv.cond1 = c1 ? 1 : 0;
        pv.cond2 = m2 ? 1 : 0;
        pv.cond3 = c3 ? 1 : 0;
        pv.failing = ok ? 0 : 1;
        if (tight) pv.example = tight->record;
        else if (heavy) pv.example = heavy->record;
        else if (!record1.empty()) pv.example = record1;
        result.by_path.push_back(pv);

        if (!ok) {
            ValidityFailure v;
            v.path_id = path.path_id;
            v.terminal_action = path.action;
            v.record = heavy ? heavy->record : record1;
            v.why1 = why1;
            v.why2 = why2;
            v.why3 = why3;
            v.reason = ends ? "ends without decoding, so only Cond 3 applies, but " + why3
                            : "Cond 1: " + why1 + "; Cond 2: " + why2 + "; Cond 3: " + why3;
            v.split = split;
            if (heavy) v.heavy = heavy->prov;
            v.record1 = record1;
            v.record3 = heavy ? heavy->record : std::vector<RecordEntry>{};
            const auto ex_summary = summary(record1.empty() ? v.record : record1);   // the rounds behind why1
            v.detected = ex_summary.first;
            v.rounds = ex_summary.second;
            result.validity_failures.push_back(std::move(v));
        }

        // Def. 3.9 (2): a path that satisfies Condition 2 needs its repeated
        // suffix to satisfy the (t - m)-flag condition (Eq. 17).
        if (m2) {
            const int T = t - *m2;
            const std::size_t need = static_cast<std::size_t>(T + 1);
            std::set<std::string> done;
            for (std::size_t i = R - need; i < R; ++i) {
                for (const std::size_t e : path.grouping.rounds[i]) {
                    const CircuitRef& ref = dag_.nodes[path.nodes[e]].circuit;
                    if (!done.insert(ref.se_name).second) continue;
                    const auto problem = flag_condition(ref, T);
                    if (!problem) continue;
                    FlagFailure* entry = nullptr;
                    for (auto& f : result.flag_failures) if (f.se_name == ref.se_name && f.k == T) entry = &f;
                    if (!entry) {
                        FlagFailure f;
                        f.se_name = ref.se_name;
                        f.k = T;
                        f.problem = problem->first;
                        f.path_id = path.path_id;
                        f.record = tight->record;
                        f.circuit = ref;
                        f.witness = problem->second;
                        result.flag_failures.push_back(std::move(f));
                        entry = &result.flag_failures.back();
                    }
                    entry->paths.insert(path.path_id);
                    ++entry->records;
                }
            }
        }
    }

    struct Pair {
        Provenance               a, b;
        std::vector<RecordEntry> record;
        std::string              detail;
    };

    // Eq. 14: two executions, same record, different ideal syndromes.
    std::optional<Pair> cf1(const PathModel& path) {
        const int t = code_.t;
        Cnf cnf(stats_);
        Exec a = execution(cnf, path), d = execution(cnf, path);   // F2 = F1 xor D, as for Eq. 11
        Exec b = shifted(cnf, a, d);
        cnf.add({path_constraint(cnf, path, dag_, a)});   // b: implied by the same record
        cnf.add({-cnf.count(all_active(a), t + 1)[static_cast<std::size_t>(t)]});
        cnf.add({-cnf.count(all_active(b), t + 1)[static_cast<std::size_t>(t)]});
        cnf.add({-cnf.count(all_active(d), 2 * t + 1)[static_cast<std::size_t>(2 * t)]});
        for (std::size_t k = 0; k < d.syndrome.size(); ++k) {
            for (const auto& bit : d.syndrome[k]) cnf.add({-cnf.lit(bit)});
            for (const auto& bit : d.flag[k]) cnf.add({-cnf.lit(bit)});
        }
        std::vector<int> differ;
        for (const auto& g : code_.generators) differ.push_back(cnf.lit(product(d.res_x, d.res_z, g)));
        cnf.add(differ);
        if (!cnf.solve({})) return std::nullopt;
        Pair p;
        p.a = provenance(cnf, a, code_.n);
        p.b = provenance(cnf, b, code_.n);
        p.record = record_of(cnf, a, path, dag_);
        p.detail = p.a.residual + " and " + p.b.residual + " differ on " + first_differing_generator(cnf, a, b, code_);
        return p;
    }

    // Eq. 17 for one circuit and T; nullopt when it holds.
    std::optional<std::pair<std::string, Provenance>> flag_condition(const CircuitRef& ref, int T) {
        const auto key = std::make_pair(ref.qasm.string() + "|" + ref.se_name, T);
        if (const auto found = flags_.find(key); found != flags_.end()) return found->second;
        const Circuit& c = circuits_.of(ref);
        Cnf cnf(stats_);
        PathModel single;
        single.circuits = {&c};
        Exec ex = execute(cnf, single.circuits, code_.n, true, true);
        const auto faults = cnf.count(fault_active(ex), T + 1);
        std::vector<int> flags;
        for (const auto& f : ex.flag[0]) flags.push_back(cnf.lit(f));
        const int raised = cnf.disj(flags);
        std::optional<std::pair<std::string, Provenance>> answer;
        // (1) no circuit fault, any input error, a flag raised.
        if (cnf.solve({-faults[0], raised})) {
            answer = std::make_pair(std::string("raises a flag without any fault"), provenance(cnf, ex, code_.n));
        }
        // (2) no input error, 1 <= k <= T faults, no flag, wt_min > k.
        std::vector<int> clean;
        for (const int a : ex.in_active) clean.push_back(-a);
        clean.push_back(-raised);
        const auto sig = code_.sigma(cnf, ex.res_x, ex.res_z);
        for (int k = 1; k <= T && !answer; ++k) {
            const int sel = cnf.fresh();
            code_.heavier_than(cnf, sig, k, sel);
            std::vector<int> assume = clean;
            assume.push_back(sel);
            assume.push_back(faults[static_cast<std::size_t>(k - 1)]);
            assume.push_back(-faults[static_cast<std::size_t>(k)]);
            if (cnf.solve(assume)) {
                Provenance p = provenance(cnf, ex, code_.n);
                answer = std::make_pair(std::to_string(k) + " fault(s) raise no flag but leave " + p.residual +
                                            ", of minimum weight above " + std::to_string(k), p);
            }
            cnf.add({-sel});
        }
        flags_.emplace(key, answer);
        return answer;
    }

    std::string record_string(const std::vector<RecordEntry>& record) const {
        PathFailure f;
        f.record = record;
        return f.record_string();
    }

    int detected_of(const std::vector<RecordEntry>& record) { return summary(record).first; }

    std::pair<int, std::vector<RoundSummary>> summary(const std::vector<RecordEntry>& record) {
        std::vector<std::pair<const CircuitRef*, const Outcome*>> steps;
        for (const auto& e : record) steps.emplace_back(&dag_.nodes[e.node].circuit, &e.outcome);
        const Exposure ex = rounds_.exposure(steps);
        std::vector<RoundSummary> out;
        for (std::size_t i = 0; i < ex.rounds.size(); ++i) {
            RoundSummary r;
            for (const std::size_t e : ex.rounds[i].entries) r.steps.push_back(e + 1);
            r.flagged = ex.rounds[i].flagged;
            r.counted = ex.w_upto[i + 1] - ex.w_upto[i];
            out.push_back(std::move(r));
        }
        return {ex.w, out};
    }

    const Dag&           dag_;
    const VerifyOptions& options_;
    SatOptions           sat_;
    SatStatistics&       stats_;
    Circuits             circuits_;
    RoundModel           rounds_;
    CodeModel            code_;
    std::map<std::pair<std::string, int>, std::optional<std::pair<std::string, Provenance>>> flags_;
};

} // namespace

std::string SatStatistics::to_string() const {
    std::ostringstream out;
    out << "sat queries     : " << queries << " (" << satisfied << " satisfiable), largest "
        << max_vars << " variables and " << max_clauses << " clauses; encoding " << std::fixed
        << encode_seconds << " s, solving " << solve_seconds << " s";
    return out.str();
}

VerifyResult verify_sat(const Dag& dag, const VerifyOptions& options, const SatOptions& sat_options,
                        SatStatistics& stats) {
    SatVerifier verifier(dag, options, sat_options, stats);
    return verifier.run();
}

std::vector<std::string> sat_circuit_correctness(const Dag& dag, SatStatistics& stats) {
    const auto logicals = logical_operators(dag.code);
    Circuits circuits(dag.code.n);
    std::vector<std::string> problems;
    std::set<std::string> seen;
    for (const auto& node : dag.nodes) {
        if (node.kind != DagNode::Kind::Se) continue;
        const CircuitRef& ref = node.circuit;
        // The same circuits as the BDD backend's check (ftec/circuit_check).
        std::string key = ref.qasm.string() + '|' + ref.data_qubits + '|' + ref.syndrome_qubits + '|' +
                          ref.flag_qubits.value_or("") + '|';
        for (std::size_t i = 0; i < ref.measures.size(); ++i) {
            key += (i < ref.negated.size() && ref.negated[i] ? "-" : "") + ref.measures[i] + ',';
        }
        if (!seen.insert(key).second) continue;
        const std::string where = ref.se_name + " (" + ref.qasm.filename().string() + ")";
        try {
            const Circuit& c = circuits.of(ref);
            Cnf cnf(stats);
            Exec ex = execute(cnf, {&c}, dag.code.n, true, false);
            const int n = dag.code.n;
            std::vector<Lin> in_x, in_z;
            for (int j = 0; j < n; ++j) { in_x.push_back(lin_var(ex.in_x[static_cast<std::size_t>(j)])); in_z.push_back(lin_var(ex.in_z[static_cast<std::size_t>(j)])); }
            // Eq. 18, one query per syndrome bit (it misreads some input
            // error) and one for the data (E_out E_in is outside S).
            std::vector<int> wrong;
            for (std::size_t i = 0; i < ref.measures.size() && i < ex.syndrome[0].size(); ++i) {
                wrong.push_back(cnf.lit(lin_sum(ex.syndrome[0][i], product(in_x, in_z, ref.measures[i]))));
            }
            std::vector<Lin> dx, dz;
            for (int j = 0; j < n; ++j) {
                dx.push_back(lin_sum(ex.res_x[static_cast<std::size_t>(j)], in_x[static_cast<std::size_t>(j)]));
                dz.push_back(lin_sum(ex.res_z[static_cast<std::size_t>(j)], in_z[static_cast<std::size_t>(j)]));
            }
            std::vector<int> outside;
            for (const auto& g : dag.code.generators) outside.push_back(cnf.lit(product(dx, dz, g)));
            for (const auto& l : logicals) outside.push_back(cnf.lit(product(dx, dz, l)));
            const int leaves = cnf.disj(outside);
            // A failing query is reported with the first single-qubit error
            // (X_0, Z_0, X_1, ...) that shows it, as the BDD backend's check
            // does: the conditions are linear in E, so one always exists.
            const auto single = [&](int j, char p) {
                std::vector<int> assume;
                for (int q = 0; q < n; ++q) {
                    assume.push_back(q == j && p == 'X' ? ex.in_x[static_cast<std::size_t>(q)] : -ex.in_x[static_cast<std::size_t>(q)]);
                    assume.push_back(q == j && p == 'Z' ? ex.in_z[static_cast<std::size_t>(q)] : -ex.in_z[static_cast<std::size_t>(q)]);
                }
                return assume;
            };
            const auto line_of = [&](std::size_t bit) {
                std::size_t line = 0;
                for (const auto& in : c.program.instructions) {
                    if (in.kind == QasmInstruction::Kind::Measure && in.target.reg == c.syndrome_reg && in.target.index == bit) line = in.line;
                }
                return line;
            };
            for (std::size_t i = 0; i < wrong.size(); ++i) {
                if (!cnf.solve({wrong[i]})) continue;
                std::string witness, detects(static_cast<std::size_t>(n), 'I');
                for (int j = 0; j < n; ++j) {
                    for (const char p : {'X', 'Z'}) {
                        if (!cnf.solve(single(j, p))) continue;
                        if (cnf.value(ex.syndrome[0][i])) {
                            char& d = detects[static_cast<std::size_t>(j)];
                            const char other = p == 'X' ? 'Z' : 'X';
                            d = d == 'I' ? other : 'Y';
                        }
                        if (witness.empty() && cnf.value(wrong[i])) {
                            witness.assign(static_cast<std::size_t>(n), 'I');
                            witness[static_cast<std::size_t>(j)] = p;
                        }
                    }
                }
                problems.push_back(where + ", correctness: line " + std::to_string(line_of(i)) + ": " + c.syndrome_reg +
                                   "[" + std::to_string(i) + "] does not read " + ref.measures[i] + " (input error " +
                                   witness + "); it detects " + detects);
            }
            if (cnf.solve({leaves})) {
                for (int j = 0; j < n; ++j) {
                    bool done = false;
                    for (const char p : {'X', 'Z'}) {
                        if (!cnf.solve(single(j, p)) || !cnf.value(leaves)) continue;
                        std::string w(static_cast<std::size_t>(n), 'I');
                        w[static_cast<std::size_t>(j)] = p;
                        problems.push_back(where + ", correctness: input error " + w + " leaves as " +
                                           data_string(cnf, ex.res_x, ex.res_z) +
                                           ", which is not the same error up to a stabilizer");
                        done = true;
                        break;
                    }
                    if (done) break;
                }
            }
        } catch (const std::exception& error) {
            problems.push_back(where + ": " + error.what());
        }
    }
    return problems;
}

} // namespace ftec
