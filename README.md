# Flagged FTEC Protocol Verifier

Checks whether a flagged fault-tolerant quantum error-correction protocol is
actually fault tolerant, following the paper *Formal Verification of Flagged
Fault-Tolerant Error Correction Protocols*.

**Browser playground:** <https://jtsai1120.github.io/Flagged-FTEC-Protocol-Verifier/>

## What it verifies

Given a protocol written in [FPDL](docs/FPDL.md) (Flagged Protocol Description Language) and the
syndrome-extraction circuits it uses written in OpenQASM 3.0. 
The verifier walks every execution path of the flag protocol, 
injects faults at circuit locations, and checks the following properties:

1. **Circuit validity :** Each circuit measures the generators it declares,
   passes data errors through unchanged, and gives deterministic outcomes.
2. **Protocol validity :** Along every path the decoder gets enough information
   to decode (no *control-flow bugs*), and the flag circuits satisfy the flag
   condition (no *flag bugs*).
3. **Correctability :** No measurement record leaves two errors with the same
   syndrome whose product is a logical operator. Executions may start from an
   input error of weight r and suffer s faults, with r + s ≤ t.

If these properties are all met, then there exists decoder that make the protocol achieve weak FTEC condition, 
which is succesfully verified. Otherwise, the verifier will reject the protocol and give witnesses of counterexamples.

There're two verifier backend:

1. **BDD-backend :** Uses [SPBDD](https://github.com/fmlab-iis/spbdd) to represent and handle error sets (multi-qubit Pauli operator sets)

2. **SAT-backend :** Uses the paper's SAT encodings with [CaDiCaL](https://github.com/arminbiere/cadical) solver

## Build

> Requirement : `C++20`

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

The output reports circuit validity, control-flow and flag bugs,
correctability failures (each with a counterexample), and the verdict
`FTEC : accepted` or `rejected`.

## Results

Verdicts on several published flag protocols.

| Protocol | Control-flow bugs | Flag bugs | Correctability failures | FTEC |
|---|---|---|---|---|
| CR17 [[5,1,3]] | 0 | 0 | 0 | accepted |
| LL25 [[5,1,3]] [1,1,1,1]^T | 0 | 0 | 0 | accepted |
| LL25 [[5,1,3]] [2,2], [2,2]^T | 7/8 | 0 | 1 | rejected |
| Bha23 [[5,1,3]] | 8 | 0 | 0 | rejected |
| Bha23 [[7,1,3]] fig5 | 6 | 0 | 0 | rejected |
| Bha23 [[7,1,3]] fig6 | 0 | 0 | 0 | accepted |
| CB18 [[17,1,5]], [[25,1,5]], [[30,1,5]], [[35,1,5]], [[45,1,5]] | 0 | 0 | 0 | accepted |
| Du24 [[17,1,5]] plain | 0 | 1 | 3 | rejected |
| Du24 [[17,1,5]] (parallel flags) | 0 | 2 | 6 | rejected |
| Du24 [[19,1,5]] | 0 | 1 | 0 | rejected |
| LL25 [[17,1,5]], [[19,1,5]] (four protocols) | 1 each | 0 | 0 | rejected |

The full table are on the [results page](https://jtsai1120.github.io/Flagged-FTEC-Protocol-Verifier/results/).

## Contact

Please [create an issue](https://github.com/jtsai1120/Flagged-FTEC-Protocol-Verifier/issues)
for bug reports and feature requests, or contact us directly at *jtsai1120@gmail.com*.
