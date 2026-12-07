#!/usr/bin/env python3
"""Check that two FPDL protocols have the same decision tree.

    tools/compare_trees.py A.fpdl B.fpdl [--verifier build/ftec-verify]

Two protocols can spell the same protocol differently -- a while (!tc) loop
with tc:/ta: sections, or a straight-line af with if/else -- so their trees
differ in guard text, round numbers and phases even when they behave alike.
This compares behaviour instead: starting at the root, for every possible
outcome of every circuit, both trees must run the same circuit next, and end
in the same way (decode() of the same record, or end()).

Outcomes are enumerated per variable (id_k.s, id_k.f) over the constants the
guards compare it with plus one value equal to none of them; for a single
syndrome bit the domain is {0, 1}. This is a superset of the real outcomes,
so "same" is sound. Prints the path correspondence and exits 0 when the trees
agree, 1 with the first difference otherwise.
"""

import argparse
import itertools
import json
import re
import subprocess
import sys

OTHER = "<other>"


def load_tree(verifier, fpdl):
    out = subprocess.run([verifier, fpdl, "--tree=1000000"], capture_output=True, text=True)
    if out.returncode != 0:
        sys.exit(f"{fpdl}: ftec-verify --tree failed:\n{out.stderr}")
    tree = json.loads(out.stdout)
    nodes = {n["id"]: n for n in tree["nodes"]}
    children = {}
    for e in tree["edges"]:
        children.setdefault(e["from"], []).append((e["to"], e["guards"]))
    return tree, nodes, children


# --- guard expressions -------------------------------------------------------
# Guards are rendered by the parser in a small fixed grammar:
#   expr := expr or expr | expr and expr | (expr) | term == term | term != term
#           | true | false
#   term := (term) | id_K.s | id_K.f | integer | ⊥ | [..] | {..}

TOKEN = re.compile(r"\s*(==|!=|\(|\)|\band\b|\bor\b|true\b|false\b|id_\d+\.[sf]|⊥|\d+|\[[^\]]*\]|\{[^}]*\})")


def tokenize(text):
    pos, out = 0, []
    text = text.strip()
    while pos < len(text):
        m = TOKEN.match(text, pos)
        if not m:
            raise ValueError(f"cannot read guard {text!r} at {text[pos:]!r}")
        out.append(m.group(1))
        pos = m.end()
    return out


def parse_guard(text):
    toks = tokenize(text)
    i = 0

    def peek():
        return toks[i] if i < len(toks) else None

    def take(t=None):
        nonlocal i
        tok = toks[i]
        if t is not None and tok != t:
            raise ValueError(f"expected {t} in {text!r}")
        i += 1
        return tok

    def p_or():
        a = p_and()
        while peek() == "or":
            take()
            a = ("or", a, p_and())
        return a

    def p_and():
        a = p_cmp()
        while peek() == "and":
            take()
            a = ("and", a, p_cmp())
        return a

    def p_cmp():
        a = p_atom()
        if peek() in ("==", "!="):
            op = take()
            b = p_atom()
            return (op, a, b)
        return a

    def p_atom():
        tok = peek()
        if tok == "(":
            take()
            a = p_or()
            take(")")
            return a
        take()
        if tok in ("true", "false"):
            return ("bool", tok == "true")
        if tok.startswith("id_"):
            return ("var", tok)
        return ("const", normalize_constant(tok))

    tree = p_or()
    if i != len(toks):
        raise ValueError(f"trailing text in guard {text!r}")
    return tree


def normalize_constant(tok):
    # A bit-vector literal of zeros compares like 0.
    inner = tok.strip("[]{}").replace(" ", "")
    if tok[0] in "[{" and inner and set(inner.split(",")) == {"0"}:
        return "0"
    return tok


def constants_of(expr, out):
    if expr[0] in ("==", "!="):
        a, b = expr[1], expr[2]
        if a[0] == "var" and b[0] == "const":
            out.setdefault(a[1], set()).add(b[1])
        if b[0] == "var" and a[0] == "const":
            out.setdefault(b[1], set()).add(a[1])
    for part in expr[1:]:
        if isinstance(part, tuple):
            constants_of(part, out)


def value(term, env):
    if term[0] == "var":
        return env[term[1]]
    if term[0] == "const":
        return term[1]
    raise ValueError(f"not a term: {term}")


def holds(expr, env):
    kind = expr[0]
    if kind == "bool":
        return expr[1]
    if kind == "or":
        return holds(expr[1], env) or holds(expr[2], env)
    if kind == "and":
        return holds(expr[1], env) and holds(expr[2], env)
    if kind in ("==", "!="):
        a, b = value(expr[1], env), value(expr[2], env)
        # A circuit outcome is never ⊥; OTHER equals no constant.
        same = a == b and a != OTHER
        return same if kind == "==" else not same
    raise ValueError(f"cannot evaluate {expr}")


# --- comparison --------------------------------------------------------------

class Tree:
    def __init__(self, verifier, fpdl):
        self.name = fpdl
        self.raw, self.nodes, self.children = load_tree(verifier, fpdl)
        self.guards = {}
        self.consts = {}
        for src, outs in self.children.items():
            for dst, guards in outs:
                parsed = [(parse_guard(g["expr"]), g["expected"]) for g in guards]
                self.guards[(src, dst)] = parsed
                for expr, _ in parsed:
                    constants_of(expr, self.consts)

    def root(self):
        return next(n for n in self.nodes.values() if n["kind"] == "start")["id"]

    def step(self, node, env):
        """The unique child taken from `node` under `env`."""
        taken = [dst for dst, _ in self.children.get(node, [])
                 if all(holds(e, env) == want for e, want in self.guards[(node, dst)])]
        return taken


def domain(var, consts, nodes_by_var):
    values = set(consts.get(var, set())) - {"⊥"}
    node = nodes_by_var.get(var)
    one_bit = var.endswith(".s") and node is not None and len(node.get("g", [])) == 1
    if one_bit:
        return ["0", "1"]
    return sorted(values) + [OTHER]


def compare(a, b):
    consts = {}
    for t in (a, b):
        for k, v in t.consts.items():
            consts.setdefault(k, set()).update(v)
    mapping = {}
    problems = []

    def walk(na, nb, depth, env, nodes_by_var, trail):
        A, B = a.nodes[na], b.nodes[nb]
        if A["kind"] != B["kind"]:
            problems.append(f"{trail}: {A['kind']} vs {B['kind']}")
            return
        if A["kind"] == "terminal":
            if A["action"] != B["action"] or A.get("record") != B.get("record"):
                problems.append(f"{trail}: {A['action']}({A.get('record', '')}) vs "
                                f"{B['action']}({B.get('record', '')})")
                return
            mapping.setdefault(A["path"], set()).add(B["path"])
            return
        new_vars = []
        if A["kind"] == "se":
            if A["name"] != B["name"]:
                problems.append(f"{trail}: circuit {A['name']} vs {B['name']}")
                return
            depth += 1
            nodes_by_var = dict(nodes_by_var)
            nodes_by_var[f"id_{depth}.s"] = A
            new_vars = [f"id_{depth}.s"] + ([f"id_{depth}.f"] if A.get("flagged") else [])
            trail = f"{trail} -> {A['name']}"
        domains = [domain(v, consts, nodes_by_var) for v in new_vars]
        for combo in itertools.product(*domains):
            env2 = dict(env)
            env2.update(zip(new_vars, combo))
            ca, cb = a.step(na, env2), b.step(nb, env2)
            where = trail + (f" [{', '.join(f'{v}={x}' for v, x in zip(new_vars, combo))}]"
                             if new_vars else "")
            if len(ca) != 1 or len(cb) != 1:
                problems.append(f"{where}: {len(ca)} branch(es) in {a.name}, "
                                f"{len(cb)} in {b.name}")
                continue
            walk(ca[0], cb[0], depth, env2, nodes_by_var, where)
            if len(problems) > 20:
                return

    walk(a.root(), b.root(), 0, {}, {}, "start")
    return mapping, problems


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("a")
    ap.add_argument("b")
    ap.add_argument("--verifier", default="build/ftec-verify")
    args = ap.parse_args()
    a, b = Tree(args.verifier, args.a), Tree(args.verifier, args.b)
    mapping, problems = compare(a, b)
    if problems:
        print(f"DIFFERENT: {args.a} vs {args.b}")
        for p in problems[:20]:
            print("  " + p)
        return 1
    one_to_one = all(len(v) == 1 for v in mapping.values()) and \
        len({next(iter(v)) for v in mapping.values()}) == len(mapping)
    pa, pb = a.raw["paths"], b.raw["paths"]
    print(f"SAME: {pa} paths / {pb} paths, "
          f"{len(a.nodes)} / {len(b.nodes)} nodes; "
          f"path map {'one-to-one' if one_to_one else 'not one-to-one'}: " +
          " ".join(f"{k}->{','.join(map(str, sorted(v)))}" for k, v in sorted(mapping.items())))
    return 0 if one_to_one and pa == pb else 1


if __name__ == "__main__":
    sys.exit(main())
