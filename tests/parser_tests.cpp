#include "fpdl/parser.hpp"

#include <iostream>
#include <set>
#include <string>
#include <vector>

namespace {

bool rejects(const std::string& source) {
    fpdl::ParseOptions options;
    options.inspect_qasm_registers = false;
    options.bmc_bound = 32;
    options.max_paths = 1000;
    try {
        (void)fpdl::Parser::parse_string(source, "invalid.fpdl", options);
    } catch (const fpdl::ParseError&) {
        return true;
    }
    return false;
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "expected at least one .fpdl example\n";
        return 2;
    }

    for (int i = 1; i < argc; ++i) {
        try {
            fpdl::ParseOptions options;
            options.bmc_bound = 48;
            options.max_paths = 5000;
            const auto result = fpdl::Parser::parse_file(argv[i], options);
            if (result.protocol_name.empty() || result.paths.empty()) {
                std::cerr << argv[i] << ": parser did not produce symbolic paths\n";
                return 1;
            }
            const auto json = result.to_json();
            if (json.find("\"protocol\"") == std::string::npos ||
                json.find("\"paths\"") == std::string::npos ||
                json.find("\"events\"") == std::string::npos) {
                std::cerr << argv[i] << ": invalid symbolic-path JSON\n";
                return 1;
            }
            // The code: block feeds a verifier backend directly, so every
            // example must yield a usable one: sane [[n,k,d]], generators that
            // are n qubits wide however they were written (dense letters or
            // indexed Z1/X12 form), and a fault budget of floor((d-1)/2).
            const auto& code = result.code;
            if (code.n <= 0 || code.k <= 0 || code.d <= 0 || code.k >= code.n) {
                std::cerr << argv[i] << ": implausible code parameters [["
                          << code.n << ',' << code.k << ',' << code.d << "]]\n";
                return 1;
            }
            if (code.fault_budget() != (code.d - 1) / 2) {
                std::cerr << argv[i] << ": fault budget disagrees with the distance\n";
                return 1;
            }
            if (code.generators.empty()) {
                std::cerr << argv[i] << ": code block produced no generators\n";
                return 1;
            }
            for (const auto& generator : code.generators) {
                if (static_cast<int>(generator.size()) != code.n) {
                    std::cerr << argv[i] << ": generator '" << generator << "' is "
                              << generator.size() << " wide, expected " << code.n << '\n';
                    return 1;
                }
                if (generator.find_first_not_of("IXYZ") != std::string::npos) {
                    std::cerr << argv[i] << ": generator '" << generator
                              << "' has a non-Pauli character\n";
                    return 1;
                }
            }
            // Every SE must name the quantum registers a backend needs, and a
            // flagged SE must expose both the flag qubits and the flag bits.
            for (const auto& path : result.paths) {
                for (const auto& event : path.events) {
                    if (event.data_qubits.empty() || event.syndrome_qubits.empty()) {
                        std::cerr << argv[i] << ": SE '" << event.se_name
                                  << "' does not name its qd/qm registers\n";
                        return 1;
                    }
                    for (const auto& measured : event.measures) {
                        if (static_cast<int>(measured.size()) != code.n) {
                            std::cerr << argv[i] << ": SE '" << event.se_name
                                      << "' measures a generator of the wrong width\n";
                            return 1;
                        }
                    }
                }
            }

            // Every constraint must arrive in a form a backend can evaluate.
            // The failure this guards against is silent: an atom that was not
            // recognised as a comparison degrades into Equals(whole text, "true"),
            // which still renders correctly but cannot be resolved against a
            // measurement outcome.
            {
                const auto check_condition = [&](const fpdl::Condition& condition,
                                                 const auto& self) -> bool {
                    switch (condition.kind) {
                        case fpdl::Condition::Kind::Constant:
                            return true;
                        case fpdl::Condition::Kind::Equals:
                            if (condition.lhs.empty()) return false;
                            // The degenerate shape: an unparsed comparison
                            // wrapped as "<text> == true".
                            return !(condition.rhs == "true" &&
                                     condition.lhs.find("==") != std::string::npos);
                        case fpdl::Condition::Kind::And:
                        case fpdl::Condition::Kind::Or:
                            return condition.operands.size() == 2 &&
                                   self(condition.operands[0], self) &&
                                   self(condition.operands[1], self);
                        case fpdl::Condition::Kind::Not:
                            return condition.operands.size() == 1 &&
                                   self(condition.operands[0], self);
                    }
                    return false;
                };
                for (const auto& path : result.paths) {
                    for (const auto& constraint : path.constraints) {
                        if (!check_condition(constraint.condition, check_condition)) {
                            std::cerr << argv[i] << ": constraint '" << constraint.expression
                                      << "' did not survive into an evaluable condition\n";
                            return 1;
                        }
                    }
                }
            }

            if (std::string(argv[i]).find("CB18_[[17,1,5]]_plain") != std::string::npos) {
                for (const auto& path : result.paths) {
                    for (const auto& constraint : path.constraints) {
                        if (constraint.expression.find(".f[") != std::string::npos) {
                            std::cerr << argv[i]
                                      << ": record-only flag-index search became a path branch\n";
                            return 1;
                        }
                    }
                }
                if (result.truncated || result.paths.size() >= 100) {
                    std::cerr << argv[i]
                              << ": record-only control flow caused path explosion\n";
                    return 1;
                }
            }
        } catch (const std::exception& error) {
            std::cerr << argv[i] << ": " << error.what() << '\n';
            return 1;
        }
    }

    if (!rejects("protocol bad: code: [[1,1,1]] [[I]] se: gvar: "
                 "bit x = 0 tc: 1: true af: while(!tc) {} ta: 1: { end(); }")) {
        std::cerr << "invalid declaration without semicolon was accepted\n";
        return 1;
    }

    const std::string prefix =
        "protocol bad: code: [[1,1,1]] [[I]] se: "
        "g { file: \"x.qasm\" qd: q qm: q g: [[I]] } ";
    if (!rejects(prefix +
                 "gvar: bit s = 0; tc: 1: true "
                 "af: while(!tc) { (s) = g(); } ta: 1: { end(); }")) {
        std::cerr << "old singleton tuple syntax was accepted\n";
        return 1;
    }

    if (!rejects("protocol bad: code: [[1,1,1]] [[I]] se: gvar: bit x = 0; "
                 "tc: 1: local == 0 af: while(!tc) {} ta: 1: { end(); }")) {
        std::cerr << "terminal condition referencing a nonglobal was accepted\n";
        return 1;
    }

    if (!rejects("protocol bad: code: [[1,1,1]] [[I]] se: gvar: bit x = 0; "
                 "tc: 1: true af: while(!tc) {} ta: 1: { check(); }")) {
        std::cerr << "check() in terminal action was accepted\n";
        return 1;
    }

    fpdl::ParseOptions symbolic_options;
    symbolic_options.inspect_qasm_registers = false;
    symbolic_options.bmc_bound = 40;
    const auto symbolic = fpdl::Parser::parse_string(
        "protocol branching: code: [[1,1,1]] [[I]] se: "
        "first { file: \"first.qasm\" qd: q qm: q qf: qf g: [[I]] #-flag: 1 } "
        "left { file: \"left.qasm\" qd: q qm: q g: [[I]] } "
        "right { file: \"right.qasm\" qd: q qm: q g: [[I]] } "
        "gvar: cnt n = 0; bit s = 0; bit f = 0; bit x = 0; "
        "tc: 1: n == 2 "
        "af: while(!tc) { "
        "  if (n == 0) { (s, f) = first(); } "
        "  else if (s == 0) { (x,) = left(); } "
        "  else { (x,) = right(); } "
        "  n++; "
        "} "
        "ta: 1: { end(); }",
        "branching.fpdl", symbolic_options);
    std::set<std::string> second_calls;
    for (const auto& path : symbolic.paths) {
        if (path.events.size() >= 2) second_calls.insert(path.events[1].se_name);
    }
    if (!second_calls.contains("left") || !second_calls.contains("right")) {
        std::cerr << "symbolic SE result did not select both downstream SE paths\n";
        return 1;
    }
    for (const auto& path : symbolic.paths) {
        for (std::size_t i = 0; i < path.events.size(); ++i) {
            const auto& event = path.events[i];
            const std::string expected = event.se_name + ".qasm";
            if (event.qasm_file != expected) {
                std::cerr << "SE event did not retain its declared QASM filename\n";
                return 1;
            }
            const std::string symbolic_id = "id_" + std::to_string(i + 1);
            if (event.syndrome != symbolic_id + ".s" ||
                (event.flag && *event.flag != symbolic_id + ".f")) {
                std::cerr << "SE result did not use sequential id_N symbolic names\n";
                return 1;
            }
            // Only the quantum registers are declared now; a classical one is
            // read off the circuit's measure statements instead.
            if (event.data_qubits != "q" || event.syndrome_qubits != "q" ||
                (event.se_name == "first" && event.flag_qubits != "qf") ||
                (event.se_name != "first" && event.flag_qubits)) {
                std::cerr << "SE event did not retain its QASM quantum registers\n";
                return 1;
            }
        }
    }
    const auto symbolic_json = symbolic.to_json();
    if (symbolic_json.find("\"qasm_sequence\": [\"first.qasm\"") ==
            std::string::npos ||
        symbolic_json.find("\"qasm_file\": \"left.qasm\"") ==
            std::string::npos ||
        symbolic_json.find("\"qasm_file\": \"right.qasm\"") ==
            std::string::npos) {
        std::cerr << "symbolic-path JSON did not contain ordered QASM output\n";
        return 1;
    }

    const auto continue_control = fpdl::Parser::parse_string(
        "protocol continue_control: code: [[1,1,1]] [[I]] se: "
        "flagged { file: \"flagged.qasm\" qd: q qm: q qf: qf g: [[I]] #-flag: 1 } "
        "plain { file: \"plain.qasm\" qd: q qm: q g: [[I]] } "
        "gvar: cnt n = 0; bit s = ⊥; bit f = ⊥; bit other = ⊥; "
        "tc: 1: n == 2 "
        "af: while(!tc) { "
        "  (s, f) = flagged(); "
        "  n++; "
        "  if (f != 0) { continue; } "
        "  (other,) = plain(); "
        "} "
        "ta: 1: { end(); }",
        "continue-control.fpdl", symbolic_options);
    bool saw_continue_skip = false;
    bool saw_continue_fallthrough = false;
    for (const auto& path : continue_control.paths) {
        if (path.events.size() < 2) continue;
        if (path.events[0].se_name == "flagged" &&
            path.events[1].se_name == "flagged") {
            saw_continue_skip = true;
        }
        if (path.events[0].se_name == "flagged" &&
            path.events[1].se_name == "plain") {
            saw_continue_fallthrough = true;
        }
    }
    if (!saw_continue_skip || !saw_continue_fallthrough) {
        std::cerr << "continue did not control whether later path-relevant work executes\n";
        return 1;
    }

    const auto compound = fpdl::Parser::parse_string(
        "protocol compound: code: [[1,1,1]] [[I]] se: "
        "flagged { file: \"flagged.qasm\" qd: q qm: q qf: qf g: [[I]] #-flag: 1 } "
        "plain { file: \"plain.qasm\" qd: q qm: q g: [[I]] } "
        "gvar: bit s = ⊥; bit f = ⊥; bit other = ⊥; "
        "tc: 1: (s == 0) and (f == 0) "
        "af: while(!tc) { "
        "  if (s == ⊥) { (s, f) = flagged(); } "
        "  else { (other,) = plain(); } "
        "} "
        "ta: 1: { end(); }",
        "compound.fpdl", symbolic_options);
    if (compound.paths.size() != 2) {
        std::cerr << "one compound false outcome was expanded into multiple control-flow paths\n";
        return 1;
    }
    for (const auto& path : compound.paths) {
        if (path.terminal_condition == 1 && path.rounds > 1) {
            std::cerr << "infeasible !(A and B) then (A and B) path was retained\n";
            return 1;
        }
    }

    // A g: row may carry a minus sign; the code's generators may not.
    const auto signed_g = fpdl::Parser::parse_string(
        "protocol signed: code: [[2,0,1]] [[Z,Z],[X,X]] se: "
        "e { file: \"e.qasm\" qd: q qm: a g: [-[Z,Z],[X,X]] } "
        "gvar: cnt n = 0; bit s = 0; "
        "tc: 1: n == 1 "
        "af: while(!tc) { (s,) = e(); n++; } "
        "ta: 1: { end(); }",
        "signed.fpdl", symbolic_options);
    if (signed_g.paths.empty() || signed_g.paths[0].events.empty()) {
        std::cerr << "signed g: produced no SE event\n";
        return 1;
    }
    const auto& signed_event = signed_g.paths[0].events[0];
    if (signed_event.measures != std::vector<std::string>{"ZZ", "XX"} ||
        signed_event.negated != std::vector<bool>{true, false}) {
        std::cerr << "g: [-[Z,Z],[X,X]] was not read as -ZZ, +XX\n";
        return 1;
    }
    if (!rejects("protocol bad: code: [[1,0,1]] [-[Z]] se: gvar: bit x = 0; "
                 "tc: 1: true af: while(!tc) {} ta: 1: { end(); }")) {
        std::cerr << "a signed code generator was accepted\n";
        return 1;
    }

    // mod(a, b) cycles through circuits inside the af loop.
    const std::string three_se =
        "protocol cyc: code: [[1,1,1]] [[I]] se: "
        "a { file: \"a.qasm\" qd: q qm: q g: [[I]] } "
        "b { file: \"b.qasm\" qd: q qm: q g: [[I]] } "
        "c { file: \"c.qasm\" qd: q qm: q g: [[I]] } ";
    for (const std::string divisor : {"3", "p"}) {
        const auto cycled = fpdl::Parser::parse_string(
            three_se +
            "gvar: const cnt p = 3; cnt n = 0; bit x = 0; "
            "tc: 1: n == 6 "
            "af: while(!tc) { "
            "  switch(mod(n, " + divisor + ")) { "
            "    0: { (x,) = a(); } 1: { (x,) = b(); } 2: { (x,) = c(); } "
            "  } "
            "  n++; "
            "} "
            "ta: 1: { end(); }",
            "cyc.fpdl", symbolic_options);
        std::string order;
        if (cycled.paths.size() == 1) {
            for (const auto& event : cycled.paths[0].events) order += event.se_name;
        }
        if (order != "abcabc") {
            std::cerr << "switch(mod(n, " << divisor << ")) ran '" << order
                      << "', expected 'abcabc'\n";
            return 1;
        }
    }
    const auto mod_af = [&](const std::string& extra_gvar, const std::string& selector) {
        return three_se + "gvar: cnt n = 0; bit x = 0; " + extra_gvar +
               " tc: 1: n == 3 af: while(!tc) { switch(" + selector +
               ") { default: { (x,) = a(); } } n++; } ta: 1: { end(); }";
    };
    if (!rejects(mod_af("", "mod(n, 0)"))) {
        std::cerr << "mod() by zero was accepted\n";
        return 1;
    }
    if (!rejects(mod_af("cnt k = 2;", "mod(n, k)"))) {
        std::cerr << "mod() by a variable (not a constant) was accepted\n";
        return 1;
    }

    // const: a fixed value usable in widths and terminal conditions, and
    // never written.
    const auto constant = fpdl::Parser::parse_string(
        three_se +
        "gvar: const cnt n = 5; const cnt t = (n - 1) - 2; "
        "cnt rounds = 0; bit[n - 1] v = [0, 0, 0, 0]; bit[mod(n, t) + 1] w = [0, 0]; bit x = 0; "
        "tc: 1: rounds == t "
        "af: while(!tc) { (x,) = a(); rounds++; } "
        "ta: 1: { end(); }",
        "const.fpdl", symbolic_options);
    if (constant.paths.size() != 1 || constant.paths[0].events.size() != 2) {
        std::cerr << "tc with a const cnt did not stop after t = 2 rounds\n";
        return 1;
    }
    const auto const_af = [&](const std::string& gvar, const std::string& body) {
        return three_se + "gvar: " + gvar +
               " bit x = 0; tc: 1: true af: while(!tc) { " + body + " } ta: 1: { end(); }";
    };
    const std::vector<std::pair<std::string, std::pair<std::string, std::string>>> const_errors = {
        {"a const written with =", {"const cnt t = 2;", "t = 3;"}},
        {"a const incremented", {"const cnt t = 2;", "t++;"}},
        {"a const added to", {"const cnt t = 2;", "t += 1;"}},
        {"a const as an SE target", {"const bit t = 0;", "(t,) = a();"}},
        {"a const pushed to", {"const mr t = mr[];", "t.push(x);"}},
        {"a const without an initial value", {"const cnt t;", ""}},
        {"a const cnt from a variable", {"cnt k = 2; const cnt t = k;", ""}},
        {"a width from a variable", {"cnt k = 2; bit[k] v = ⊥;", ""}},
        {"a negative width", {"const cnt t = 2; bit[t - 3] v = ⊥;", ""}},
        {"a const declared again", {"const cnt t = 2;", "cnt t = 0;"}},
    };
    for (const auto& [what, source] : const_errors) {
        if (!rejects(const_af(source.first, source.second))) {
            std::cerr << what << " was accepted\n";
            return 1;
        }
    }

    // A straight-line af: no tc:/ta:, decode() and end() in af itself, and
    // an implicit end() at the bottom.
    const std::string two_se =
        "protocol straight: code: [[1,1,1]] [[I]] se: "
        "flagged { file: \"flagged.qasm\" qd: q qm: q qf: qf g: [[I]] #-flag: 1 } "
        "plain { file: \"plain.qasm\" qd: q qm: q g: [[I]] } ";
    const auto straight = fpdl::Parser::parse_string(
        two_se +
        "gvar: bit s = 0; bit f = 0; bit x = ⊥; "
        "af: "
        "  (s, f) = flagged(); "
        "  if ((s == 0) and (f == 0)) { end(); } "
        "  else if (s == 1) { (x,) = plain(); decode(mr[s, f, x]); } "
        "  else { (x,) = plain(); }",
        "straight.fpdl", symbolic_options);
    std::set<std::string> outcomes;
    for (const auto& path : straight.paths) {
        if (!path.terminated || path.terminal_condition || path.assertion_error) {
            std::cerr << "a straight-line af path did not terminate cleanly\n";
            return 1;
        }
        outcomes.insert(path.terminal_action + std::to_string(path.events.size()));
    }
    if (outcomes != std::set<std::string>{"end1", "decode2", "end2"} ||
        straight.paths.size() != 3) {
        std::cerr << "a straight-line af did not give end / decode / implicit end paths\n";
        return 1;
    }
    const std::vector<std::pair<std::string, std::string>> straight_errors = {
        {"a straight-line af with tc:",
         "gvar: bit s = 0; tc: 1: true af: (s,) = plain(); end();"},
        {"a straight-line af with ta:",
         "gvar: bit s = 0; af: (s,) = plain(); ta: 1: { end(); }"},
        {"check() in a straight-line af",
         "gvar: bit s = 0; af: (s,) = plain(); check(); end();"},
        {"a statement after end() in a straight-line af",
         "gvar: bit s = 0; af: end(); (s,) = plain();"},
        {"break outside any loop in a straight-line af",
         "gvar: bit s = 0; af: (s,) = plain(); break;"},
        {"while (!tc) without tc:",
         "gvar: bit s = 0; af: while(!tc) { (s,) = plain(); } ta: 1: { end(); }"},
        {"decode() in a loop af",
         "gvar: bit s = 0; tc: 1: true af: while(!tc) { decode(mr[s]); } ta: 1: { end(); }"},
    };
    for (const auto& [what, source] : straight_errors) {
        if (!rejects(two_se + source)) {
            std::cerr << what << " was accepted\n";
            return 1;
        }
    }

    return 0;
}
