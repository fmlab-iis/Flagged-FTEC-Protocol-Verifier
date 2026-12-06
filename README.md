# Flagged FTEC Protocol Verifier

Checks whether a flag fault-tolerant error-correction protocol is actually
fault tolerant.

Given a protocol written in FPDL and the OpenQASM circuits it uses, the
verifier enumerates every execution path, injects every fault at every fault
location, and checks the three things that together make a protocol fault
tolerant, following *Formal Verification of Flagged Fault-Tolerant Error
Correction Protocols* (FTEC ⇔ protocol valid ∧ correctable):

1. **Circuit validity.** Every syndrome-extraction circuit is correct (it
   measures the generators it declares, and lets data errors through
   unchanged) and deterministic (no outcome is random, and the encoded state
   is left alone).
2. **Protocol validity.** At every terminal, what can have happened along the
   measurement record is something the decoder can act on (no control-flow
   bugs), and the flag circuits that a repeated final round relies on satisfy
   the flag condition (no flag bugs).
3. **Correctability.** No record leaves two errors with the same syndrome
   whose product lies in `N(S)\S`; correcting one of them would damage the
   encoded state under the other. Executions may start from a data error of
   weight r as well as suffer s faults, with r + s ≤ t.

See [What is checked](#what-is-checked) for the details.

All Pauli-set representation and arithmetic is done by
[SPBDD](https://github.com/fmlab-iis/spbdd), a library that represents sets of
multi-qubit Pauli operators as BuDDy BDDs.

Two backends answer correctability and protocol validity. The default, `bdd`,
walks the decision tree with SPBDD sets of errors, one measurement record at a
time. `--backend=sat` uses the SAT encodings of the paper (Sec. 4.1) and
checks every terminating path as Algorithm 1 does, one
[CaDiCaL](https://github.com/arminbiere/cadical) query at a time; see
[The SAT backend](#4-the-sat-backend).

**Website and browser playground:** <https://jtsai1120.github.io/Flagged-FTEC-Protocol-Verifier/>

```
.fpdl ──► fpdl::Parser ──┬─► code: [[n,k,d]] + generators ──► tau = ⌊(d−1)/2⌋
                          ├─► SE declarations (qd/qm/qf, file)
                          └─► SymbolicPaths ──► ftec::build_dag ──► trie
                                                                     │
                                                       DFS + guard routing
                                                                     ▼
                                                           spbdd backend
                                              (state propagation, fault injection,
                                               measurement splitting, final E1E2 query)
```

## Building

You need `g++` (C++20), `make` and `git`.

```bash
make          # fetch SPBDD and CaDiCaL → build both → build build/ftec-verify
make check    # also build and run the tests
```

What `make` does:

1. Fetches `fmlab-iis/spbdd` into `third_party/spbdd-src`, pinned to
   `SPBDD_REF` in the `Makefile`.
2. Builds `libspbdd.a` with SPBDD's own Makefile. That fetches BuDDy and bundles
   it into the same archive.
3. Keeps only the archive and the public headers:
   ```
   third_party/spbdd/lib/libspbdd.a
   third_party/spbdd/include/spbdd/{spbdd,code,context,pset}.hpp, bdd.h
   ```
4. Fetches CaDiCaL (MIT) into `third_party/cadical-src`, pinned to
   `CADICAL_REF` (rel-3.1.0), and compiles its library sources straight into
   `third_party/cadical/lib/libcadical.a` (no configure step).
5. Links the verifier against those two archives.

| Command | Purpose |
|---|---|
| `make SPBDD_REF=<branch/tag/commit>` | Use another SPBDD version (run `make distclean` first) |
| `make SPBDD_SRC=/path/to/spbdd` | Use an SPBDD checkout you already have, without fetching |
| `make site` | Build the website's WebAssembly playground (needs Emscripten) |
| `make clean` | Remove `build/` |
| `make distclean` | Also remove `third_party/` |

## Usage

```bash
./build/ftec-verify <protocol.fpdl> [options]

./build/ftec-verify "protocols/CR17_[[5,1,3]]/CR17_[[5,1,3]].fpdl"
./build/ftec-verify "protocols/CB18_[[17,1,5]]_plain/CB18_[[17,1,5]]_plain.fpdl" --fqcv=table
```

| Option | Default | Description |
|---|---|---|
| `--by-record` | off | BDD backend: settle each record by a condition of its own, not each path (see [Protocol validity](#3-protocol-validity)) |
| `--export-qasm=FILE` | — | Write the protocol as one OpenQASM 3 program and stop (see [Exporting to OpenQASM 3](#exporting-to-openqasm-3)) |
| `--backend=NAME` | `bdd` | `bdd`: SPBDD sets of errors along the decision tree; `sat`: the paper's SAT encodings, path by path, with CaDiCaL (see [The SAT backend](#4-the-sat-backend)) |
| `--fqcv=METHOD` | `image` | BDD backend: how the final E1E2 query is answered: `bruteforce`, `table`, `image` or `square` (see below) |
| `--bound=N` | searched | Fix the BMC bound; without it the bound doubles from 16 until the expansion is complete (up to 65536) |
| `--max-paths=N` | `5000` | Give up past this many symbolic paths |
| `--first` | off | Stop at the first failure: an unprotected record, or a record no condition of Def. 3.9 can settle. Circuit validity already stops the run before the walk; flag bugs, and control-flow bugs that turn on whether Condition 2 is forced, need the whole walk and are not reported after an early stop |
| `--tree[=N]` | off | Print the decision tree (the merged symbolic paths, with their guards) as JSON and exit without verifying; past N nodes (default 2000) print only its size. The playground draws it |
| `--explain` | off | Trace every counterexample back to one execution behind it: an input error and the circuit faults (gate, qubits, Pauli) that produce it |
| `--json-out=FILE` | off | Also write the decision tree and every counterexample, traced, as JSON (implies `--explain`). The playground uses it |
| `--no-input-errors` | off | Start every execution from an error-free input (r = 0) |
| `--no-validity` | off | Skip the protocol validity check |
| `--skip-circuit-check` | off | Verify the circuits as written even when they are not valid |

The output lists:

- the number of paths, records and circuits reached;
- correctability: `no unprotected path found`, or each unprotected path with
  its fault count and measurement record;
- protocol validity: how many terminal records each control-flow condition
  settled, then the control-flow bugs (paths) and the flag bugs (circuits),
  each with a counterexample;
- with `--explain`, under each counterexample, where its errors come from:
  for correctability the two errors E1 and E2, for a control-flow bug the
  errors that break Conditions 1 and 3, for a flag bug the faults that raise
  no flag but leave too heavy an error;
- the overall verdict, `FTEC : accepted` or `rejected`;
- backend statistics: cache hit rates, and the time and BDD sizes of the final
  query;
- expansion time, traversal time and peak memory.

Dynamic BDD variable reordering is always off. It never paid off on any
protocol large enough to time.

### Where a counterexample comes from

The traversal keeps only the set of errors still possible, not how each arose,
so a counterexample is at first just a residual error. `--explain` runs the
failing record's path again with every outcome fixed as recorded, keeps the
error sets before every instruction, and walks the residual error back. Before
a gate, an error of fault level j was either already at level j (it is pulled
back through the gate) or came from level j − 1 with a fault on the gate's
qubits (an error of level j − 1 agrees with it off those qubits). Both are
membership queries on the stored sets, so the walk never guesses and never
gets stuck. A forward simulation with a plain Pauli frame reproduces the
record and the residual of every traced execution on the distance-3 protocols,
on 120 mutants of them (a two-qubit gate dropped or reversed) and on the flag
bug of Du24 [[17,1,5]].

### The four methods of the final E1E2 query

All four are SPBDD's `code::find_qec_cond_violation`. They answer the same
question and always give the same verdict; only the cost differs.

| Method | How |
|---|---|
| `bruteforce` | Enumerate the error set and multiply every pair |
| `table` | Enumerate the error set once, keyed by syndrome |
| `image` | Dynamic programming over the layers of the set's BDD, computing the image of the label set |
| `square` | Build E·E and ask whether it meets N(S)−S (built once per code) |

### Benchmarking

`tools/bench_fqcv.py` runs every protocol once per method, each in its own
process, so each method's peak memory is its own. Results go to JSON, CSV or
Excel. The statistics keep the final query apart from everything before it:
`before E1E2 = traversal − fqcv − diagnostics`.

```bash
tools/bench_fqcv.py --xlsx fqcv.xlsx
tools/bench_fqcv.py --protocol 25,1,5 --methods table,image,square --timeout 2000 --json out.json
```

### Generating larger CB18 protocols

`tools/gen_cb18_surface.py` implements the general t-FTEC algorithm of
Chamberland & Beverland, *Flag fault-tolerant error correction with arbitrary
distance codes* (Quantum 2, 53, 2018), Section 3. It writes the FPDL file and
the `FSE_f` / `FSE_b` circuits for a rotated surface code.

- Weight-4 checks use the single-flag circuit of Fig. 2(b). Weight-2 checks
  are unflagged.
- The lattice can be square (d×d) or rectangular (d×C: distance d, d·C qubits).
- The generated d=5 protocol is identical to the hand-written
  `CB18_[[25,1,5]]_plain`.

```bash
tools/gen_cb18_surface.py 5 --out protocols            # [[25,1,5]]
tools/gen_cb18_surface.py 5 --cols 6 --out protocols   # [[30,1,5]], 5×6
tools/gen_cb18_surface.py 5 --cols 7 --out protocols   # [[35,1,5]], 5×7
tools/gen_cb18_surface.py 5 --cols 9 --out protocols   # [[45,1,5]], 5×9
tools/gen_cb18_surface.py 7 --out protocols            # [[49,1,7]]
```

Full check (input errors, protocol validity, correctability), `table`
method, 2 vCPU with two runs in parallel:

| Protocol | Records | Time | Peak memory | Verdict |
|---|---|---|---|---|
| CB18 [[25,1,5]] 5×5 | 1,938,025 | 291 s | 387 MiB | accepted |
| CB18 [[30,1,5]] 5×6 | 2,997,132 | 599 s | 512 MiB | accepted |
| CB18 [[35,1,5]] 5×7 | 4,286,296 | 1,103 s | 659 MiB | accepted |
| CB18 [[45,1,5]] 5×9 | 7,554,651 | 3,083 s | 1,126 MiB | accepted |
| CB18 [[49,1,7]] 7×7 | — | killed after 6,791 s | over 5.7 GiB | out of memory |

The bottleneck is state propagation and fault injection before the final
query. The query itself is about 0.5% of the total.

Condition 3 compares each residual set with the errors within weight s of
the code space, (weight ≤ s) · S. That diagram grows quickly with the width
of the lattice: for s = 2 it has 43,743 nodes at 5×5, 116,097 at 5×6,
387,079 at 5×7 and 2,790,471 at 5×9. Two things keep it usable:

- The check is `set − (set ∩ bound)` rather than `set − bound`. A plain
  difference rebuilds the complement of the bound's subgraphs and, on
  [[35,1,5]], did not finish in 18 hours.
- BuDDy's operation cache has 2^20 entries instead of spbdd's default 2^16.
  With 2^16, building the bound for [[45,1,5]] did not finish in 25 minutes;
  with 2^20 it takes about 100 s.

## What is checked

### 1. Circuit validity

Before anything else, `ftec-verify` checks every extraction circuit once
(`src/ftec/circuit_check.cpp`, no BDDs). It propagates signed Pauli operators
backwards through the ideal circuit to its start (the Heisenberg picture of a
stabilizer simulation). Ancillas start in |0>, and so does any qubit after a
reset; the data start in the code space.

- **Correct** (Eq. 18). An input data error E, propagated forward through the
  circuit, flips syndrome bit i exactly when it anticommutes with the
  generator `g:` lists at index i, and leaves the circuit as E' with E'E in
  the stabilizer group. Both are linear in E, so the 2n errors X_j and Z_j
  decide them; a bit that fails is reported with the operator its flips
  actually detect, even when its outcome is random (which the determinism
  check reports on its own). The SAT backend asks the same questions as SAT
  queries and reports the same problems.
- **Deterministic.** Every measurement, of any ancilla, observes a stabilizer:
  its error-free outcome is fixed whatever the encoded state, and does not
  depend on an earlier measurement of a reused qubit. Every logical operator
  comes out as itself times a stabilizer and never touches a qubit while that
  qubit is measured or reset.

Signs count, as in Thm. 3.4 (stabilizer equality and membership keep their
signs): a measurement that deterministically reads 1, or a logical operator
that comes out with a minus sign, makes the circuit invalid. One extension of
the paper: a syndrome bit that reads 1 by design is declared with a minus sign
in `g:`, as `-[...]`, which means its readout is inverted (a classical NOT),
so it reads 0 in the paper's sense; the declaration must match the circuit
(a `-[...]` row whose bit reads 0 is an error too). The protocol's branch
guards see that bit as the circuit reads it, 1 when nothing happened;
validity and correctability work with the flips.
Bha23 [[7,1,3]] fig6 does this for its three weight-6 flag circuits: with
`Y = iXZ`, IIIXXXX · IZZIIZZ = −IZZXXYY, so a circuit that measures +IZZXXYY
reads 1, and the protocol starts with `s = 1` and stops on `s != 1`. Circuits that fail are
reported with the line and what they measure instead, and the protocol is
rejected without being verified; `--skip-circuit-check` verifies them anyway.

The two LL25 [[5,1,3]] [2,2] protocols fail: their parallel schedules make
some syndrome bits random, and one of them measures the fifth cyclic generator
instead of the declared one. An independent simulation with
[stim](https://github.com/quantumlib/Stim) agrees with the checker on 240
mutated circuits (757 measurements, no disagreement).

### 2. Correctability with input errors

The backend keeps one error set per level (r, s): executions that started from
a data error of weight r and suffered s faults, with r + s ≤ t (Def. 3.8). At
each terminal the union of all levels is E_m, and no two errors in it may
differ by a non-trivial logical operator, E1·E2 ∉ N(S)∖S (Thm. 3.10, Eq. 8).
Failures are counted by path, as in the paper's Table 1, and every failing
record is listed. `--no-input-errors` keeps only r = 0.

### 3. Protocol validity

Protocol validity (Def. 3.9) is checked for every terminating path, as in
Algorithm 1 of the paper. Each
measurement record is regrouped into rounds (a round ends where a generator
is about to be measured again), and the **faults it detects** are counted
after CB18 (Secs. 2.2 and 3.1), an input error counting like a circuit fault
(r + s): every SE circuit of a round that raises a flag is one, and an
unflagged round that disagrees with what is known of the syndrome is one,
except right after another counted disagreement (it may be the same fault
seen twice). Before anything is measured the syndrome is known to be trivial,
so a first nontrivial measurement is one detected fault, whether an input
error or a circuit fault caused it. What is known of the syndrome is kept
as GF(2) equations over the generators, so a bit that measures a product of
generators (fig6) is compared too; after a flag nothing earlier is trusted,
after a disagreement only the new round.

| Condition | Holds for a path when |
|---|---|
| 1 | every record of the path detects w ≥ t faults (input errors counted), and every error of the levels with r + s = t has the same ideal syndrome (no generator splits it; φ_CF1 of Eq. 14) |
| 2 | for some m < t, every record detects at least m faults before its last t − m + 1 rounds, one detects exactly m (m is the inferred lower bound, Sec. 4.2.2), and every record ends in t − m + 1 identical, unflagged full rounds: the guards force them |
| 3 | on every record, every error from input weight r and s faults, r + s ≤ t, is within weight s of the code space |

A `decode(...)` terminal may be settled by any condition: Thm. 3.10 builds the
decoder, and under Condition 3 it applies no correction. An `end()` terminal
applies no correction by construction, so only Condition 3 can settle it
(Sec. 4.1.3). `--decode-needs-cond12` keeps Condition 3 away from decoding
terminals, and the report always shows that count too. A path is a
**control-flow bug** when no condition holds for all of it, even if each of
its records satisfies some condition (Bha23 fig5: paths 0, 1, 4, 7, 10 and 13
mix records only Condition 1 settles with records only Condition 3 settles).
`--by-record` instead lets each record be settled by a condition of its own
(an FPDL path can merge executions a finer decision tree keeps apart, and
then each record is a path of that tree); it was the default before.
`--by-path` lists, for every path, how many of its records satisfy each
condition.

Condition 1 counts an input error as faults (r + s = t). Counting only circuit
faults (k = t, so only level (0, t)) was tried too: a first nontrivial
syndrome then proves nothing, since an input error alone explains it, and
every protocol that decodes after one nontrivial syndrome fails (fig5 6
paths, fig6 3, CR17 4, the four LL25 d = 3 one each), against the paper's
Table 1.

**Flag bugs** (Def. 3.9 (2)), counted in circuits. Wherever Condition 2 holds,
the circuits of the repeated suffix must satisfy the (t − m)-flag condition
(Def. 3.7), whichever condition settles the path. The k-flag condition of
a circuit is checked by running it alone with up to k faults: whenever no
flag is raised, s faults must leave an error within weight s of the code
space, and a fault-free run must never raise a flag.

Each bug is reported with a counterexample: two residual errors the record
cannot tell apart, an error heavier than its faults allow, or the faults that
break the flag condition.

### 4. The SAT backend

`--backend=sat` (`src/ftec/sat_backend.cpp`) follows Sec. 4.1 of the paper
literally. For every terminating path π it builds the fault assignment
F = (F_in, F_circ): two variables per data qubit for the input error and four
per two-qubit gate for the fault after it (Eqs. 9, 10), with activity
variables and totalizer cardinality constraints for wt(F_in) and wt(F_circ).
Every Pauli label is propagated symbolically through the circuits of π (the
rules of Fig. 1 and Fig. 7); a label is an XOR of fault variables, so the
measured flips, the residual W_π(F) and the record ρ_π(F) are XOR forms. The
path constraint φ_π(F) is the branch guards of π with those flips substituted
(as read: a `-[...]` row is inverted), over the same term grammar as the BDD
walk (`id_N.s`, `push`, `{...}`, ...).

| Check | Query (unsat = holds) |
|---|---|
| Circuit correctness (Eq. 18) | per circuit, no faults: some syndrome bit differs from E_in·g_i, or E_out·E_in ∉ S. Determinism stays with the Pauli propagation of [Circuit validity](#1-circuit-validity) |
| Correctability (Eq. 11) | two executions with the same record, wt ≤ t each, W1·W2 ∈ N(S)∖S (Eqs. 12, 13); tried at budget t, then at 0..t to report the fewest faults |
| Condition 1 | every execution detects t faults (the round counter below, as a circuit), and φ_CF1 (Eq. 14): the same record, different ideal syndromes |
| Condition 2 | some m < t, largest first: every execution detects at least m faults before the last t − m + 1 rounds, one detects exactly m, and the guards force those rounds to be full, unflagged and identical |
| Condition 3 | for each s ≤ t, no execution with wt(F_in) ≤ t − s and wt(F_circ) = s leaves wt_min(W) > s (Eqs. 15, 16); wt_min(W) > s is one clause per syndrome of a weight-≤ s Pauli, over generators and logicals |
| Flag condition (Eq. 17) | per circuit of a Condition 2 suffix and T = t − m: a flag without faults, or 1 ≤ k ≤ T faults, no input error, no flag and wt_min > k |

A path passes when Condition 1, 2 or 3 holds for the whole path (an `end()`
path: Condition 3); the flag check runs for every path that satisfies
Condition 2. The BDD backend asks the same of each path (unless `--by-record`),
so the two report the same control-flow bugs. On Bha23 [[7,1,3]] fig5 it
reports the six paths that the paper and the other tool report (0, 1, 4, 7,
10, 13), each with a record only Condition 3 settles; on Bha23 [[5,1,3]] it
reports 8 paths (4 under `--by-record`).

The detected-fault count is the one of [Protocol validity](#3-protocol-validity)
built as a circuit over the flips: the start of what is known of the syndrome
is a one-hot choice among the earlier rounds, whether a round can be compared
and whether it disagrees are XOR forms fixed by GF(2) elimination for each
choice, and a flagged round adds its raised flags.

The second execution of Eqs. 11 and 14 is written F2 = F1 ⊕ D: every label
is linear, so ρ(F2) = ρ(F1) ⊕ ρ(D) and W1·W2 = W(D). Equal records become
ρ(D) = 0, and the guards need only F1, since F2 reads the same record. The
formula is the same, but CaDiCaL proves it far faster this way (no XOR
reasoning ties two executions together). Counterexamples are read off the
model: an input error, the faults (circuit, gate, qubits, Pauli) and the
record, each condition with a record of its own (`record1`, `record3` in
`--json-out`). A forward Pauli-frame simulation reproduces every one on the
distance-3 protocols.

On the bundled protocols (input errors included, [[49,1,7]] not run) the SAT
backend agrees with the BDD backend on circuit validity, correctability (the
same failing paths and t), control-flow bugs, flag bugs and every verdict. It is
slower on most d = 5 protocols (CB18 [[17,1,5]] 786 s against 218 s, Du24
[[17,1,5]] 2513 s against 300 s) but grows more gently with n: CB18
[[45,1,5]] takes 1808 s against 3082 s. The results page has it as the
"SAT backend" column.

### Exporting to OpenQASM 3

`--export-qasm=FILE` (the playground's **Export QASM** button) writes the whole
protocol as one OpenQASM 3 program and stops. Each syndrome-extraction circuit
becomes a subroutine that takes the data register and its own ancilla
registers and returns its syndrome bits, then its flag bits; the decision tree
of the FPDL program becomes nested `if` / `else if` on those bits, read as the
guards read them (the outcomes as measured), with the FPDL guard as a comment.
A terminating path ends in a comment with its action (`decode(mr[...])` needs
a classical decoder, which OpenQASM cannot express). Every bundled protocol's
export parses with the reference `openqasm3` parser.

### Results on the bundled protocols

Input errors included; `--fqcv=table` (all four methods, and the SAT
backend, give the same results). Conditions are asked of each whole path. Control-flow bugs and correctability failures count paths, flag
bugs count circuits, as in the paper's Table 1. When circuit validity fails,
the other checks are not evaluated (Algorithm 1).

| Protocol | Circuits | Control-flow bugs | without Cond 3 at `decode` | Flag bugs | Correctability failures | FTEC |
|---|---|---|---|---|---|---|
| CR17 [[5,1,3]] | valid | 0 | 0 | 0 | 0 | accepted |
| LL25 [[5,1,3]] [1,1,1,1]^T | valid | 0 | 0 | 0 | 0 | accepted |
| LL25 [[5,1,3]] [2,2] | 7 problems | — | — | — | — | rejected |
| LL25 [[5,1,3]] [2,2]^T | 8 problems | — | — | — | — | rejected |
| LL25 [[5,1,3]] [2,2]^T fix 2 | valid | 0 | 0 | 0 | 1 path (t = 1) | rejected |
| Bha23 [[5,1,3]] | valid | 8 | 8 | 0 | 0 | rejected |
| Bha23 [[7,1,3]] fig5 | valid | 6 | 6 | 0 | 0 | rejected |
| Bha23 [[7,1,3]] fig6 | valid | 0 | 0 | 0 | 0 | accepted |
| CB18 [[17,1,5]] | valid | 0 | 0 | 0 | 0 | accepted |
| CB18 [[25,1,5]] | valid | 0 | 0 | 0 | 0 | accepted |
| CB18 [[30,1,5]] | valid | 0 | 0 | 0 | 0 | accepted |
| CB18 [[35,1,5]] | valid | 0 | 0 | 0 | 0 | accepted |
| Du24 [[17,1,5]] | valid | 0 | 0 | 2 | 6 paths (t = 2) | rejected |
| Du24 [[17,1,5]] plain | valid | 0 | 0 | 1 | 3 paths (t = 2) | rejected |
| Du24 [[19,1,5]] | valid | 0 | 0 | 1 | 0 | rejected |
| LL25 [[17,1,5]] [1,1,1,1,1,...]^T | valid | 1 | 1 | 0 | 0 | rejected |
| LL25 [[17,1,5]] [2,2,2,1,1]^T | valid | 1 | 1 | 0 | 0 | rejected |
| LL25 [[19,1,5]] [1,1,1,...]^T | valid | 1 | 1 | 0 | 0 | rejected |
| LL25 [[19,1,5]] [2,2,2,1,1,1]^T | valid | 1 | 1 | 0 | 0 | rejected |
| CB18 [[45,1,5]] | valid | 0 | 0 | 0 | 0 | accepted |
| CB18 [[49,1,7]] | | | | | | out of memory (earlier run) |

Compared with the paper's Table 1:

- Bha23 [[7,1,3]] fig5 (Low-depth2): 6 paths, as in the paper. Each mixes
  records only Condition 1 settles with records only Condition 3 settles
  (after `IIIXXXX` reads 1, the errors left have weight 1), so no condition
  holds for the whole path. Per record (`--by-record`) every record is
  settled and fig5 is accepted.
- Bha23 [[5,1,3]] (Low-depth): 8 paths; the paper reports 4, which is our
  per-record count (paths 3, 6, 10, 12, where a record fails all three
  conditions: after a flag, one fault can leave an error of weight 2 the
  adaptive measurements do not pin down). The other four mix Condition 1 and
  Condition 3 records like fig5's six, so the paper's two Bha23 numbers do
  not follow from one reading, unless its [[5,1,3]] protocol differs from ours.
- LL25 distance 5: the paper reports a control-flow bug only for
  [[19,1,5]] [2,2,2,1,1,1]^T. All four protocols end after one trivial round,
  where an input error of weight 1 plus one fault can leave a weight-2 error;
  Condition 3 includes input errors (r + s ≤ t, weight ≤ s), so this is a bug
  by Def. 3.9. In [2,2,2,1,1,1]^T two faults alone suffice. With
  `--no-input-errors` the four counts are exactly the paper's (0, 0, 0, 1).
- Du24 [[17,1,5]]: `Du24_[[17,1,5]]_plain` matches the paper's column (one
  flag bug, three correctability paths). The parallel-flag variant has two
  flag circuits, `F6X_f` and `F6Z_f`, each counted, and six paths.
- CB18 [[45,1,5]] is accepted (about 52 minutes and 1.1 GiB per method);
  [[49,1,7]] ran out of memory in an earlier run.

The full table, with times and memory for all four methods, is on the
website's results page.

## Tests

`make check` runs four test programs:

- `parser_tests` parses every FPDL file under `protocols/`.
- `qasm_tests` parses every QASM circuit.
- `circuit_check_tests` runs the circuit check on every protocol (the two
  LL25 [2,2] protocols must fail it, the rest must pass) and on fourteen
  deliberately broken circuits.
- `fqcv_tests` verifies every distance-3 protocol once with each of the four
  methods. The four results must agree with each other and with the verdicts
  recorded in `tests/expected.txt`, correctability and protocol validity both.
  The correctability verdicts were cross-checked against an independent,
  hand-written BuDDy backend for error-free inputs.

## Website

`site/` is the static website: a landing page and a playground that runs the
verifier in the browser as WebAssembly, on the bundled protocols or on your
own `.fpdl` and `.qasm` files. The playground draws the decision tree ("Show
decision tree only"), and after a run lists the counterexamples: picking one
lights up its path in the tree, with every outcome, and spells out the input
errors and faults behind it, drawn on the circuits. A flag bug shows its
circuit with the faults that break the flag condition.

`make site` compiles the verifier with Emscripten and bundles the protocols into
`site/playground/protocols.json`.

The results page (`site/results/`) lists every bundled protocol with the
columns the reader picks: verdicts, the time of each check (circuit validity,
protocol validity, correctability), peak memory and sizes, for each E1E2
method and for a run without the validity check. Its data come from
`tools/site_bench.py`, which runs each protocol natively in its own process and
merges the parsed statistics into `web/results.json`; `make site` publishes
that file.

```bash
tools/site_bench.py --configs table --jobs 2 --skip 35,1,5 --skip 45,1,5 --skip 49,1,7
tools/site_bench.py --configs image,square,bruteforce --resume --skip 35,1,5 --skip 45,1,5 --skip 49,1,7
``` The build outputs are not committed to
`main`; the published copy lives on the `gh-pages` branch. To preview locally,
serve the directory: `python3 -m http.server -d site`.

A second playground, for SPBDD itself, is parked in `web/spbdd-playground/` and
not published for now. It interprets a subset of C++17 (`cpp.js`) on top of
SPBDD's WebAssembly build; `make check-spbdd-playground` builds it and checks
that each of its examples prints the same as when compiled with g++.

## Layout

```
Makefile
include/fpdl/parser.hpp      FPDL front end
include/ftec/                verifier core: qasm, dag (path trie), verify (walk),
                             backend (interface), spbdd_backend, rounds (detected
                             faults), sat_backend (Sec. 4.1, CaDiCaL)
src/                         implementations; ftec_verify_main.cpp is the CLI
tests/                       parser, qasm and fqcv tests, expected.txt
tools/bench_fqcv.py          batch measurements
tools/gen_cb18_surface.py    CB18 protocol generator
protocols/                   test protocols, one directory each (.fpdl + the .qasm it uses)
docs/FPDL.md                 the FPDL language
web/                         WebAssembly builds for the website; the parked SPBDD playground
site/                        the website
```

## Known limitations

- `Outcome` packs the syndrome into a `uint64`. Codes whose syndrome is longer
  than 64 bits (rotated surface codes above 65 qubits) need this changed first.
- `--max-paths` defaults to 5000.
- The browser build runs about 2.6× slower than the native one, and its memory
  is capped at 4 GiB.
