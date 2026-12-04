#include "ftec/qasm_export.hpp"

#include "ftec/qasm.hpp"

#include <cctype>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>

namespace ftec {

namespace {

std::string ident(std::string s) {
    for (char& c : s) {
        if (!std::isalnum(static_cast<unsigned char>(c)) && c != '_') c = '_';
    }
    if (s.empty() || std::isdigit(static_cast<unsigned char>(s[0]))) s = "_" + s;
    return s;
}

// One syndrome-extraction circuit as a subroutine.
struct Subroutine {
    std::string                         name;
    QasmProgram                         program;
    std::vector<RegisterDecl>           qubit_params;   // in parameter order
    std::string                         syndrome_reg, flag_reg;
    std::size_t                         syndrome_width = 0, flag_width = 0;
};

// The measured bits of one SE step, as names usable in conditions.
struct Step {
    std::string syndrome, flag;   // bit registers (empty name: none)
    std::size_t syndrome_width = 0, flag_width = 0;
};

// A guard term with the step registers substituted (the BDD walk's grammar:
// integers, true/false, id_N.s / id_N.f with an optional [i], [] / mr[],
// push(a, b), {a, ...}).
struct Value {
    bool                     is_list = false;
    std::vector<Value>       items;
    std::vector<std::string> bits;                       // "0", "1" or a bit reference; LSB first
    std::optional<std::pair<std::string, std::size_t>> whole;   // a whole register
};

class Terms {
public:
    explicit Terms(const std::vector<Step>& steps) : steps_(steps) {}

    std::string condition(const fpdl::Condition& c) {
        using Kind = fpdl::Condition::Kind;
        switch (c.kind) {
            case Kind::Constant: return c.constant ? "true" : "false";
            case Kind::Equals:   return equal(term(c.lhs), term(c.rhs));
            case Kind::And:      return "(" + condition(c.operands.at(0)) + " && " + condition(c.operands.at(1)) + ")";
            case Kind::Or:       return "(" + condition(c.operands.at(0)) + " || " + condition(c.operands.at(1)) + ")";
            case Kind::Not:      return "!(" + condition(c.operands.at(0)) + ")";
        }
        return "false";
    }

private:
    static bool constant(const std::string& b) { return b == "0" || b == "1"; }

    static std::string conj(const std::vector<std::string>& parts) {
        if (parts.empty()) return "true";
        if (parts.size() == 1) return parts[0];
        std::string out = "(";
        for (std::size_t i = 0; i < parts.size(); ++i) out += (i ? " && " : "") + parts[i];
        return out + ")";
    }

    std::string equal(const Value& a, const Value& b) {
        if (a.is_list != b.is_list) return "false";
        if (a.is_list) {
            if (a.items.size() != b.items.size()) return "false";
            std::vector<std::string> parts;
            for (std::size_t i = 0; i < a.items.size(); ++i) {
                const std::string e = equal(a.items[i], b.items[i]);
                if (e == "false") return "false";
                if (e != "true") parts.push_back(e);
            }
            return conj(parts);
        }
        const auto all_constant = [](const Value& v) {
            for (const auto& b : v.bits) if (!constant(b)) return false;
            return true;
        };
        // A whole register against a number, or two whole registers.
        for (const auto* p : {&a, &b}) {
            const Value& reg = *p;
            const Value& other = p == &a ? b : a;
            if (!reg.whole || !all_constant(other)) continue;
            unsigned long long value = 0;
            for (std::size_t i = 0; i < other.bits.size(); ++i) {
                if (other.bits[i] != "1") continue;
                if (i >= reg.whole->second || i >= 64) return "false";
                value |= 1ULL << i;
            }
            return reg.whole->first + " == " + std::to_string(value);
        }
        if (a.whole && b.whole && a.whole->second == b.whole->second) return a.whole->first + " == " + b.whole->first;
        std::vector<std::string> parts;
        const std::size_t w = std::max(a.bits.size(), b.bits.size());
        for (std::size_t i = 0; i < w; ++i) {
            const std::string x = i < a.bits.size() ? a.bits[i] : "0";
            const std::string y = i < b.bits.size() ? b.bits[i] : "0";
            if (constant(x) && constant(y)) {
                if (x != y) return "false";
            } else if (constant(y) || constant(x)) {
                parts.push_back(constant(y) ? x + " == " + y : y + " == " + x);
            } else {
                parts.push_back(x + " == " + y);
            }
        }
        return conj(parts);
    }

    Value term(const std::string& text) {
        text_ = &text;
        pos_ = 0;
        Value v = read();
        skip();
        if (pos_ != text.size()) fail();
        return v;
    }

    [[noreturn]] void fail() const {
        throw std::runtime_error("qasm export: cannot read the guard term '" + *text_ + "'");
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
    static Value number_value(unsigned long long n) {
        Value v;
        do { v.bits.push_back(n & 1 ? "1" : "0"); n >>= 1; } while (n);
        return v;
    }

    Value read() {
        skip();
        if (eat('(')) { Value v = read(); if (!eat(')')) fail(); return v; }
        if (word("push")) {
            if (!eat('(')) fail();
            Value base = read();
            if (!eat(',')) fail();
            Value item = read();
            if (!eat(')') || !base.is_list) fail();
            base.items.push_back(std::move(item));
            return base;
        }
        if (word("mr[]") || word("[]")) { Value v; v.is_list = true; return v; }
        if (eat('{')) {
            Value v;
            v.is_list = true;
            if (!eat('}')) {
                do { v.items.push_back(read()); } while (eat(','));
                if (!eat('}')) fail();
            }
            return v;
        }
        if (word("true"))  return number_value(1);
        if (word("false")) return number_value(0);
        if (word("id_")) {
            const std::size_t event = number();
            if (!eat('.')) fail();
            const bool is_flag = word("f");
            if (!is_flag && !word("s")) fail();
            if (event == 0 || event > steps_.size()) fail();
            const Step& step = steps_[event - 1];
            const std::string& reg = is_flag ? step.flag : step.syndrome;
            const std::size_t width = is_flag ? step.flag_width : step.syndrome_width;
            Value v;
            if (eat('[')) {
                const std::size_t bit = number();
                if (!eat(']')) fail();
                v.bits = {bit < width ? reg + "[" + std::to_string(bit) + "]" : "0"};
            } else {
                for (std::size_t i = 0; i < width; ++i) v.bits.push_back(reg + "[" + std::to_string(i) + "]");
                if (width) v.whole = std::make_pair(reg, width);
            }
            return v;
        }
        return number_value(number());
    }

    const std::vector<Step>& steps_;
    const std::string*       text_ = nullptr;
    std::size_t              pos_ = 0;
};

class Exporter {
public:
    explicit Exporter(const Dag& dag) : dag_(dag) {}

    std::string run() {
        // Subroutines, one per SE name, in order of first use.
        for (const auto& node : dag_.nodes) {
            if (node.kind == DagNode::Kind::Se) subroutine(node.circuit);
        }
        std::ostringstream out;
        out << "OPENQASM 3.0;\n"
            << "include \"stdgates.inc\";\n\n"
            << "// " << dag_.protocol << ", exported by ftec-verify --export-qasm.\n"
            << "// The decision tree of the FPDL program: " << dag_.path_count << " terminating path(s).\n"
            << "// Each syndrome-extraction circuit is a subroutine that returns its syndrome bits,\n"
            << "// then its flag bits; every call keeps them in m_<k> and f_<k>, which the branches\n"
            << "// read as the FPDL guards do (the outcomes as measured). A path ends in a comment\n"
            << "// with its terminal action: decode(...) needs a classical decoder, end() none.\n"
            << "// Each circuit keeps its own ancilla registers here.\n\n"
            << "qubit[" << dag_.code.n << "] q;   // data\n";
        for (const auto& [name, sub] : subs_) {
            for (std::size_t i = 1; i < sub.qubit_params.size(); ++i) {
                out << "qubit[" << sub.qubit_params[i].width << "] " << name << "_" << sub.qubit_params[i].name << ";\n";
            }
        }
        out << "\n";
        for (const auto& name : order_) define(out, subs_.at(name));
        std::vector<Step> steps;
        walk(out, dag_.root(), steps, 0);
        return out.str();
    }

private:
    Subroutine& subroutine(const CircuitRef& ref) {
        const std::string name = ident(ref.se_name);
        if (const auto found = subs_.find(name); found != subs_.end()) return found->second;
        Subroutine sub;
        sub.name = name;
        sub.program = parse_qasm_file(ref.qasm);
        const auto width = [&](const std::string& r) { return sub.program.qubit_width(r); };
        sub.qubit_params.push_back({ref.data_qubits, width(ref.data_qubits)});
        for (const auto& reg : sub.program.qubits) {
            if (reg.name != ref.data_qubits) sub.qubit_params.push_back(reg);
        }
        for (const auto& in : sub.program.instructions) {
            if (in.kind != QasmInstruction::Kind::Measure) continue;
            if (in.qubits.at(0).reg == ref.syndrome_qubits) sub.syndrome_reg = in.target.reg;
            if (ref.flag_qubits && in.qubits.at(0).reg == *ref.flag_qubits) sub.flag_reg = in.target.reg;
        }
        for (const auto& reg : sub.program.bits) {
            if (reg.name == sub.syndrome_reg) sub.syndrome_width = reg.width;
            if (!sub.flag_reg.empty() && reg.name == sub.flag_reg) sub.flag_width = reg.width;
        }
        order_.push_back(name);
        return subs_.emplace(name, std::move(sub)).first->second;
    }

    static std::string qubit(const QubitRef& r) { return "_" + ident(r.reg) + "[" + std::to_string(r.index) + "]"; }

    void define(std::ostringstream& out, const Subroutine& sub) {
        const std::size_t width = sub.syndrome_width + sub.flag_width;
        out << "// " << sub.name << ": returns " << sub.syndrome_reg << "[0.." << sub.syndrome_width - 1 << "]";
        if (sub.flag_width) out << ", then " << sub.flag_reg << "[0.." << sub.flag_width - 1 << "]";
        out << "\ndef " << sub.name << "(";
        for (std::size_t i = 0; i < sub.qubit_params.size(); ++i) {
            out << (i ? ", " : "") << "qubit[" << sub.qubit_params[i].width << "] _" << ident(sub.qubit_params[i].name);
        }
        out << ") -> bit[" << width << "] {\n";
        out << "    bit[" << width << "] out;\n";
        for (const auto& reg : sub.program.bits) {
            if (reg.name == sub.syndrome_reg || (!sub.flag_reg.empty() && reg.name == sub.flag_reg)) continue;
            out << "    bit[" << reg.width << "] _" << ident(reg.name) << ";\n";
        }
        for (const auto& in : sub.program.instructions) {
            switch (in.kind) {
                case QasmInstruction::Kind::Gate: {
                    if (in.gate == "i") { out << "    id " << qubit(in.qubits[0]) << ";\n"; break; }
                    out << "    " << in.gate << " ";
                    for (std::size_t i = 0; i < in.qubits.size(); ++i) out << (i ? ", " : "") << qubit(in.qubits[i]);
                    out << ";\n";
                    break;
                }
                case QasmInstruction::Kind::Reset:
                    out << "    reset " << qubit(in.qubits[0]) << ";\n";
                    break;
                case QasmInstruction::Kind::Barrier:
                    if (in.qubits.empty()) break;
                    out << "    barrier ";
                    for (std::size_t i = 0; i < in.qubits.size(); ++i) out << (i ? ", " : "") << qubit(in.qubits[i]);
                    out << ";\n";
                    break;
                case QasmInstruction::Kind::Measure: {
                    std::string target;
                    if (in.target.reg == sub.syndrome_reg) target = "out[" + std::to_string(in.target.index) + "]";
                    else if (!sub.flag_reg.empty() && in.target.reg == sub.flag_reg)
                        target = "out[" + std::to_string(sub.syndrome_width + in.target.index) + "]";
                    else target = "_" + ident(in.target.reg) + "[" + std::to_string(in.target.index) + "]";
                    out << "    " << target << " = measure " << qubit(in.qubits[0]) << ";\n";
                    break;
                }
            }
        }
        out << "    return out;\n}\n\n";
    }

    void walk(std::ostringstream& out, std::size_t node_id, std::vector<Step>& steps, int depth) {
        const DagNode& node = dag_.nodes[node_id];
        const std::string pad(static_cast<std::size_t>(depth) * 4, ' ');
        if (node.kind == DagNode::Kind::Terminal) {
            out << pad << "// path " << node.path_id << ": ";
            if (node.terminal_action == "decode") out << "decode(" << node.decode_record.value_or("") << ")";
            else out << node.terminal_action << "()";
            out << "\n";
            return;
        }
        bool pushed = false;
        if (node.kind == DagNode::Kind::Se) {
            const Subroutine& sub = subs_.at(ident(node.circuit.se_name));
            const std::string k = std::to_string(steps.size() + 1) + "_" + std::to_string(node.id);
            Step step;
            step.syndrome = "m_" + k;
            step.syndrome_width = sub.syndrome_width;
            if (sub.flag_width) { step.flag = "f_" + k; step.flag_width = sub.flag_width; }
            const std::size_t width = sub.syndrome_width + sub.flag_width;
            out << pad << "// step " << steps.size() + 1 << ": " << node.circuit.se_name << "\n";
            out << pad << "bit[" << width << "] r_" << k << " = " << sub.name << "(q";
            for (std::size_t i = 1; i < sub.qubit_params.size(); ++i) out << ", " << sub.name << "_" << sub.qubit_params[i].name;
            out << ");\n";
            out << pad << "bit[" << sub.syndrome_width << "] " << step.syndrome << " = r_" << k << "[0:"
                << sub.syndrome_width - 1 << "];\n";
            if (sub.flag_width) {
                out << pad << "bit[" << sub.flag_width << "] " << step.flag << " = r_" << k << "["
                    << sub.syndrome_width << ":" << width - 1 << "];\n";
            }
            steps.push_back(step);
            pushed = true;
        }
        const auto next = dag_.successors(node_id);
        Terms terms(steps);
        bool first = true;
        for (const std::size_t child : next) {
            const DagEdge& edge = dag_.edge_to(node_id, child);
            std::vector<std::string> parts;
            std::vector<std::string> text;
            for (const auto& g : edge.guards) {
                std::string c = terms.condition(g.condition);
                if (!g.expected) c = c == "true" ? "false" : c == "false" ? "true" : "!" + (c[0] == '(' ? c : "(" + c + ")");
                if (c != "true") parts.push_back(c);
                text.push_back((g.expected ? "" : "not ") + g.expression);
            }
            if (parts.empty() && next.size() == 1) {
                walk(out, child, steps, depth);
                continue;
            }
            std::string cond = parts.empty() ? "true" : parts[0];
            for (std::size_t i = 1; i < parts.size(); ++i) cond += " && " + parts[i];
            out << pad << (first ? "if (" : "else if (") << cond << ") {";
            if (!text.empty()) {
                out << "   //";
                for (std::size_t i = 0; i < text.size(); ++i) out << (i ? "," : "") << " " << text[i];
            }
            out << "\n";
            walk(out, child, steps, depth + 1);
            out << pad << "}\n";
            first = false;
        }
        if (pushed) steps.pop_back();
    }

    const Dag&                        dag_;
    std::map<std::string, Subroutine> subs_;
    std::vector<std::string>          order_;
};

} // namespace

std::string export_qasm(const Dag& dag) { return Exporter(dag).run(); }

} // namespace ftec
