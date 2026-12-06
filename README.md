# Flagged FTEC Protocol Verifier

Checks whether a flagged fault-tolerant quantum error-correction protocol is
actually fault tolerant, following the paper *Formal Verification of Flagged
Fault-Tolerant Error Correction Protocols*.

**Browser playground:** <https://jtsai1120.github.io/Flagged-FTEC-Protocol-Verifier/>

## What it verifies

The verifier takes a protocol written in [FPDL](docs/FPDL.md) (Flagged Protocol
Description Language) and the syndrome-extraction circuits it uses, written in
OpenQASM 3.0. It walks every execution path of the protocol, injects faults at
circuit locations, and checks the following properties:

1. **Circuit validity:** Each circuit measures the generators it declares,
   passes data errors through unchanged, and gives deterministic outcomes.
2. **Protocol validity:** Along every path the decoder gets enough information
   to decode (no *control-flow bugs*), and the flag circuits satisfy the flag
   condition (no *flag bugs*).
3. **Correctability:** No measurement record leaves two errors with the same
   syndrome whose product is a logical operator. Executions may start from an
   input error of weight r and suffer s faults, with r + s ≤ t.

If all three properties hold, there exists a decoder with which the protocol
satisfies the weak FTEC condition, and the protocol is accepted. Otherwise, the
verifier rejects the protocol and gives counterexamples as witnesses.

There are two verifier backends:

1. **BDD backend:** uses [SPBDD](https://github.com/fmlab-iis/spbdd) to represent
   and manipulate error sets (sets of multi-qubit Pauli operators).
2. **SAT backend:** uses the paper's SAT encodings with the
   [CaDiCaL](https://github.com/arminbiere/cadical) solver.

## Build

> Requirement: a C++20 compiler

```bash
git clone https://github.com/jtsai1120/Flagged-FTEC-Protocol-Verifier
cd Flagged-FTEC-Protocol-Verifier
make          # fetches and builds SPBDD and CaDiCaL, then build/ftec-verify
make check    # builds and runs the tests
```

## Usage

```bash
./build/ftec-verify <protocol.fpdl> [options]

./build/ftec-verify "protocols/CR17_[[5,1,3]]/CR17_[[5,1,3]].fpdl" --explain
```

| Option | Description |
|---|---|
| `--backend=bdd\|sat` | `bdd` (default) / `sat` |
| `--fqcv=METHOD` | BDD backend correctability solving method: `image` (default), `table`, `square` or `bruteforce` |
| `--no-input-errors` | Start every execution from an error-free input (r = 0) |
| `--first` | Stop at the first failure |
| `--explain` | Trace each counterexample back to the input error and circuit faults behind it |
| `--export-qasm=FILE` | Write the whole protocol as one OpenQASM 3 program and exit |

The output reports circuit validity bugs, protocol validity bugs (control-flow
and flag bugs) and correctability bugs, each with a counterexample, and the
verdict `FTEC : accepted` or `rejected`.

## Results

Verdicts on several published flag protocols.

| Protocol | Circuit validity bug | Protocol validity bug | Correctability bug | FTEC |
|---|---|---|---|---|
| CR17 [[5,1,3]] | 0 | 0 | 0 | accepted |
| LL25 [[5,1,3]] [1,1,1,1]^T | 0 | 0 | 0 | accepted |
| LL25 [[5,1,3]] [2,2] | 7 (5 determinism, 2 correctness) | 0 | 1 path | rejected |
| LL25 [[5,1,3]] [2,2]^T | 8 (8 determinism) | 0 | 1 path | rejected |
| Bha23 [[5,1,3]] | 0 | 8 paths (control-flow) | 0 | rejected |
| Bha23 [[7,1,3]] fig5 | 0 | 6 paths (control-flow) | 0 | rejected |
| Bha23 [[7,1,3]] fig6 | 0 | 0 | 0 | accepted |
| CB18 [[17,1,5]] | 0 | 0 | 0 | accepted |
| CB18 [[25,1,5]] | 0 | 0 | 0 | accepted |
| CB18 [[30,1,5]] | 0 | 0 | 0 | accepted |
| CB18 [[35,1,5]] | 0 | 0 | 0 | accepted |
| CB18 [[45,1,5]] | 0 | 0 | 0 | accepted |
| CB18 [[49,1,7]] | — | — | — | out of memory |
| Du24 [[17,1,5]] plain | 0 | 1 circuit (flag) | 3 paths | rejected |
| Du24 [[17,1,5]] (parallel flags) | 0 | 2 circuits (flag) | 6 paths | rejected |
| Du24 [[19,1,5]] | 0 | 1 circuit (flag) | 0 | rejected |
| LL25 [[17,1,5]] [1,1,1,1,1,...]^T | 0 | 1 path (control-flow) | 0 | rejected |
| LL25 [[17,1,5]] [2,2,2,1,1]^T | 0 | 1 path (control-flow) | 0 | rejected |
| LL25 [[19,1,5]] [1,1,1,...]^T | 0 | 1 path (control-flow) | 0 | rejected |
| LL25 [[19,1,5]] [2,2,2,1,1,1]^T | 0 | 1 path (control-flow) | 0 | rejected |

For the two protocols with invalid circuits, the other columns come from
verifying the circuits as written (`--skip-circuit-check`).

The full table, with run times and memory use, is on the [results page](https://jtsai1120.github.io/Flagged-FTEC-Protocol-Verifier/results/).

## Contact

Please [create an issue](https://github.com/jtsai1120/Flagged-FTEC-Protocol-Verifier/issues)
for bug reports and feature requests, or contact us directly at *jtsai1120@gmail.com*.
