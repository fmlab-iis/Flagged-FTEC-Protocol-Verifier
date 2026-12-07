# Flagged FTEC Protocol Verifier

Checks whether a flagged fault-tolerant quantum error-correction protocol is
actually fault tolerant, following the paper *Formal Verification of Flagged
Fault-Tolerant Error Correction Protocols*.

**Browser playground:** <https://fmlab-iis.github.io/Flagged-FTEC-Protocol-Verifier/>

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
git clone https://github.com/fmlab-iis/Flagged-FTEC-Protocol-Verifier
cd Flagged-FTEC-Protocol-Verifier
make          # fetches and builds SPBDD and CaDiCaL, then build/ftec-verify
make check    # builds and runs the tests
```

## Usage

```bash
./build/ftec-verify <protocol.fpdl> [options]

./build/ftec-verify "protocols/CR17_[[5,1,3]]/CR17_[[5,1,3]].fpdl" --explain
```
> Note : `.qasm` files are specified in `.fpdl` using relative paths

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
FTEC verdict.

## Results

Verdicts on several published flag protocols. Full table on [results page](https://fmlab-iis.github.io/Flagged-FTEC-Protocol-Verifier/results/), including run times and memory use.

| Protocol | Circuit validity bug | Protocol validity bug | Correctability bug | FTEC |
|---|---|---|---|---|
| CR17 [[5,1,3]] | 0 | 0 | 0 | ✅ |
| LL25 [[5,1,3]] [1,1,1,1]^T | 0 | 0 | 0 | ✅ |
| LL25 [[5,1,3]] [2,2] | 7 (5 determinism, 2 correctness) | 0 | 1 path | ❌ |
| LL25 [[5,1,3]] [2,2]^T | 8 (8 determinism) | 0 | 1 path | ❌ |
| Bha23 [[5,1,3]] | 0 | 8 paths (control-flow) | 0 | ❌ |
| Bha23 [[7,1,3]] fig5 | 0 | 6 paths (control-flow) | 0 | ❌ |
| Bha23 [[7,1,3]] fig6 | 0 | 0 | 0 | ✅ |
| CB18 [[17,1,5]] | 0 | 0 | 0 | ✅ |
| CB18 [[25,1,5]] | 0 | 0 | 0 | ✅ |
| CB18 [[30,1,5]] | 0 | 0 | 0 | ✅ |
| CB18 [[35,1,5]] | 0 | 0 | 0 | ✅ |
| CB18 [[45,1,5]] | 0 | 0 | 0 | ✅ |
| Du24 [[17,1,5]] plain | 0 | 1 circuit (flag) | 3 paths | ❌ |
| Du24 [[17,1,5]] (parallel flags) | 0 | 2 circuits (flag) | 6 paths | ❌ |
| Du24 [[19,1,5]] plain | 0 | 1 circuit (flag) | 0 | ❌ |
| LL25 [[17,1,5]] [1,1,1,1,1,...]^T | 0 | 1 path (control-flow) | 0 | ❌ |
| LL25 [[17,1,5]] [2,2,2,1,1]^T | 0 | 1 path (control-flow) | 0 | ❌ |
| LL25 [[19,1,5]] [1,1,1,...]^T | 0 | 1 path (control-flow) | 0 | ❌ |
| LL25 [[19,1,5]] [2,2,2,1,1,1]^T | 0 | 1 path (control-flow) | 0 | ❌ |

Protocol sources:

- **CR17:** R. Chao and B. W. Reichardt, "Quantum Error Correction with Only Two Extra Qubits," *Phys. Rev. Lett.* 121, 050502 (2018). [doi:10.1103/PhysRevLett.121.050502](https://doi.org/10.1103/PhysRevLett.121.050502)
- **CB18:** C. Chamberland and M. E. Beverland, "Flag fault-tolerant error correction with arbitrary distance codes," *Quantum* 2, 53 (2018). [doi:10.22331/q-2018-02-08-53](https://doi.org/10.22331/q-2018-02-08-53)
- **Bha23:** D. Bhatnagar, M. Steinberg, D. Elkouss, C. G. Almudever, and S. Feld, "Low-Depth Flag-Style Syndrome Extraction for Small Quantum Error-Correction Codes," *IEEE QCE 2023*, 63–69. [doi:10.1109/QCE57702.2023.00016](https://doi.org/10.1109/QCE57702.2023.00016)
- **Du24:** C. Du, Z. Ma, Y. Liu, Q. Duan, and Y. Fei, "Parallel Flagged Fault-tolerant Error Correction for Stabilizer Codes of Distance 5," *Adv. Quantum Technol.* 7, 2300291 (2024). [doi:10.1002/qute.202300291](https://doi.org/10.1002/qute.202300291)
- **LL25:** P.-H. Liou and C.-Y. Lai, "Reducing Quantum Error Correction Overhead With Versatile Flag-Sharing Syndrome Extraction Circuits," *IEEE Trans. Quantum Eng.* 6, 1–24 (2025). [doi:10.1109/TQE.2025.3572764](https://doi.org/10.1109/TQE.2025.3572764)


## Contact

Please [create an issue](https://github.com/fmlab-iis/Flagged-FTEC-Protocol-Verifier/issues)
for bug reports and feature requests, or contact us directly at *jtsai1120@gmail.com*.
