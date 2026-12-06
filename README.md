# Flagged FTEC Protocol Verifier

Checks whether a flag fault-tolerant error-correction (FTEC) protocol is
actually fault tolerant, following *Formal Verification of Flagged
Fault-Tolerant Error Correction Protocols*.

**Website and browser playground:** <https://jtsai1120.github.io/Flagged-FTEC-Protocol-Verifier/>

## What it verifies

You give it a protocol written in [FPDL](docs/FPDL.md) and the OpenQASM
syndrome-extraction circuits it uses. The verifier walks every execution path,
injects every fault at every circuit location, and checks that
FTEC ⇔ protocol valid ∧ correctable:

1. **Circuit validity.** Each circuit measures the generators it declares,
   passes data errors through unchanged, and gives deterministic outcomes.
2. **Protocol validity.** Along every path the decoder gets enough information
   to act on (no *control-flow bugs*), and the flag circuits satisfy the flag
   condition (no *flag bugs*).
3. **Correctability.** No measurement record leaves two errors with the same
   syndrome whose product is a logical operator. Executions may start from an
   input error of weight r and suffer s faults, with r + s ≤ t.

Pauli sets are handled by [SPBDD](https://github.com/fmlab-iis/spbdd)
(BDD-based). A second backend uses the paper's SAT encodings with
[CaDiCaL](https://github.com/arminbiere/cadical); both give the same verdicts
on every bundled protocol.

## Build

You need `g++` (C++20), `make` and `git`.

```bash
git clone https://github.com/jtsai1120/Flagged-FTEC-Protocol-Verifier
cd Flagged-FTEC-Protocol-Verifier
make          # fetches and builds SPBDD and CaDiCaL, then build/ftec-verify
make check    # builds and runs the tests
```

`make site` builds the WebAssembly playground (needs Emscripten).

## Usage

```bash
./build/ftec-verify <protocol.fpdl> [options]

./build/ftec-verify "protocols/CR17_[[5,1,3]]/CR17_[[5,1,3]].fpdl" --explain
```

| Option | Description |
|---|---|
| `--backend=bdd\|sat` | `bdd` (default): SPBDD sets of errors along the decision tree. `sat`: the paper's SAT encodings, path by path |
| `--fqcv=METHOD` | BDD backend: how the final correctability query is answered: `image` (default), `table`, `square` or `bruteforce` |
| `--no-input-errors` | Start every execution from an error-free input (r = 0) |
| `--first` | Stop at the first failure |
| `--explain` | Trace each counterexample back to the input error and circuit faults behind it |
| `--export-qasm=FILE` | Write the whole protocol as one OpenQASM 3 program and exit |

The output reports circuit validity, control-flow and flag bugs,
correctability failures (each with a counterexample), and the verdict
`FTEC : accepted` or `rejected`.

## Results

Verdicts on the bundled protocols (input errors included). Control-flow bugs
and correctability failures count paths; flag bugs count circuits.

| Protocol | Control-flow bugs | Flag bugs | Correctability failures | FTEC |
|---|---|---|---|---|
| CR17 [[5,1,3]] | 0 | 0 | 0 | accepted |
| LL25 [[5,1,3]] [1,1,1,1]^T | 0 | 0 | 0 | accepted |
| LL25 [[5,1,3]] [2,2], [2,2]^T | — | — | — | rejected (invalid circuits) |
| LL25 [[5,1,3]] [2,2]^T fix 2 | 0 | 0 | 1 | rejected |
| Bha23 [[5,1,3]] | 8 | 0 | 0 | rejected |
| Bha23 [[7,1,3]] fig5 | 6 | 0 | 0 | rejected |
| Bha23 [[7,1,3]] fig6 | 0 | 0 | 0 | accepted |
| CB18 [[17,1,5]], [[25,1,5]], [[30,1,5]], [[35,1,5]], [[45,1,5]] | 0 | 0 | 0 | accepted |
| Du24 [[17,1,5]] plain | 0 | 1 | 3 | rejected |
| Du24 [[17,1,5]] (parallel flags) | 0 | 2 | 6 | rejected |
| Du24 [[19,1,5]] | 0 | 1 | 0 | rejected |
| LL25 [[17,1,5]], [[19,1,5]] (four protocols) | 1 each | 0 | 0 | rejected |

Differences from the paper's Table 1:

- **LL25 distance 5:** an input error of weight 1 plus one fault on the final
  path leaves a weight-2 error. With `--no-input-errors` the counts are the
  paper's (0, 0, 0, 1).
- **Bha23 [[5,1,3]]:** 8 paths; the paper's 4 is our per-record count.

Times, memory and the full table are on the
[results page](https://jtsai1120.github.io/Flagged-FTEC-Protocol-Verifier/results/).

## Contact

Please [create an issue](https://github.com/jtsai1120/Flagged-FTEC-Protocol-Verifier/issues)
for bug reports and feature requests, or contact us directly at *jtsai1120@gmail.com*.
