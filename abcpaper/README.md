# abcpaper: OpenAI's abc paper as a C program

`abcp` (command line) and `abcview` (an XCB window drawn with cairo) implement the data
types and processes of **"The abc conjecture"** (OpenAI, dated 11 Dec 2026, 82 pages,
not peer reviewed), the preprint published at
`openai/math/preprints/The-abc-conjecture-December-11-2026/paper.pdf`.

Everything the paper constructs from finite data is computed here, exactly where it can
be (bignums and rationals, no floating point in the algebra), and every hypothesis the
paper imposes is reported as holding or failing for the parameters you give. The paper
also quotes theorems from three companion preprints; those are named, never simulated.
`abcp status` prints the table at the end of this file.

This directory is standalone: it uses nothing from `src/`, `explorer/` or `abc/` and needs
only a C11 compiler and libm (plus libxcb and cairo for the viewer).

## Build and test

```sh
make -C abcpaper            # ./abcp
make -C abcpaper view       # ./abcview (pkg-config xcb cairo)
make -C abcpaper check      # self-tests and known values (44 checks, 45 with abcview built)
abcpaper/abcp tour          # every stage once, in the order of the proof (about 1 s)
```

## The commands, in proof order

| command | paper | what it does |
|---|---|---|
| `abcp triple A B [C]` | §1, §4.2–4.3 | a triple with its radical, H, R, quality and range I_j; the E-grouping (4.3), digit coordinates in base b = ⌈c^(1/k)⌉, digit polynomials a_l and h_l, the probe shapes (4.6) and the balance of local norms; reports whether the local saving (2.1) holds. Numbers may be given factored (`2^5*3*7^2`); `--hypothetical` accepts A + B ≠ C so that the paper's regime (H ≫ k U0) can be run on sizes alone; `--materialize` writes small probe matrices entry by entry and checks ranks and the pairing of Lemma 4.2 |
| `abcp saving A B [C]` | §4.1–4.3, (2.1) | the local saving at one triple, exactly (J0 = 0, where the probes have one column): the sum over places split into the paper's heuristic (R − log B)/2 plus named overheads, the paper's recipe, the best free E and base b, the margin as E, b, T and η move, and the height at which the same shape scaled up satisfies (2.1); `--json F` for the report and the movie |
| `abcp sweep [N]` | §4.3, (2.1) | the same at the 13 record triples of quality > 1.5 and every abc hit with c ≤ N (default 10⁶, `--q` sets the least quality), with the crossover heights; `--csv`, `--json` |
| `abcp witt` | §2 | Witt vectors over F_p: the integer map Z/p^s ≅ W_s(F_p), ghost components, the ring laws slot by slot, Witt jets of z + Δ with weights and energies; `--selftest` checks Lemma 2.2, (2.3) and pX = V(X^p) for seven (p, s) |
| `abcp vanish` | §3 | the exact counts behind Lemma 3.2 (dim V, the extractions for conditions (a) and (b), the concentration (3.1)) and the zero estimate (3.3) of Lemma 3.4 |
| `abcp signs` | §5 | the BCH sign matrix of Lemma 5.2 with the moment conditions (5.1) checked exactly, the σ_d translation identity, and Koszul freeness (Lemma 5.4) tested degree by degree |
| `abcp unitri` | §6 | UT_{s+1}(W_s(F_p)): the normal form g = N(g) h of Lemma 6.1 and its properties, packet counts against (6.1) |
| `abcp hermite` | §7 | the transport R_t = Φ τ_t Φ⁻¹ as exact rationals, Lemma 7.3's height bound, the box (7.3), words of first-superdiagonal moves against U_s = 3 s³ 2^s |
| `abcp tensor` | §9–12 | the stated rules of the tensor functional (wire, shared label W(S), soft_w), the four points of §11.1 with (11.1)–(11.2) computed without cancellation, the Figure 5 grouping, Corollary 10.3 on small tensors |
| `abcp params` | §8, §12, App. A | every constant in the order the paper fixes it, the least B for which (12.1) and the final contradiction (12.6) hold, and the sizes at the paper's own s = 2^⌈10⁹/η⌉ |
| `abcp search [N]`, `abcp least [X]` | §13 | all abc hits with c ≤ N and a census of exceptional ranges j (Theorem D); the least multiplier search of §13.2 with exact comparisons |
| `abcp form F` | §1.1 | Theorem B over Q: h(P), the truncated count N^(1)(F, P) and the defect; `--box` gives a lower bound for the (non-effective) constant; `abc` is F = XY(X + Y) |
| `abcp mason`, `abcp frey`, `abcp family` | §1.4 | Mason–Stothers with the Wronskian argument, the Frey–Hellegouarch curve (a_p = ±1 at odd p ∣ abc by point counting), 1 + (3^m − 1) = 3^m |
| `abcp belyi`, `abcp rh` | §1, §17.1 | Riemann–Hurwitz for Belyi maps given by permutations (n − (2g − 2) points over 0, 1, ∞, the Elkies margin) and the identity (17.1) |
| `abcp status` | | the table below |

## What the numbers show

- **At real triples the local saving fails, for every choice of parameters.** At J0 = 0 the
  sum in (2.1) is exactly min_l (log h_l(z) + L_l log b) − Σ_l log h_l(z) (`abcp saving`
  checks this against the bignum probes). With the paper's own E = ⌈3000/η⌉ it is about
  10⁶ H at 2 + 3¹⁰·109 = 23⁵: each of 29 996 factors G_le = 1 still takes a whole digit.
  With E and the base b free (E ≤ 40, J0 = 0, T → ∞, the most favourable case) the best is
  +0.199 H against the needed −0.075 H, and `abcp sweep` finds the same at all 113 triples
  (13 records, every hit with c ≤ 10⁶ and q ≥ 1.2): (2.1) holds at none, and the sum is not
  even negative at any. The overheads are fixed in nats (log b for the T spare degrees,
  part-empty top digits, whole digits for empty factors, the E-grouping loss) while the
  saving grows like H.
- **Scaled up, the same shapes start to save.** Multiplying every log p by λ keeps the
  quality: the record shapes satisfy (2.1) from H ≈ 66 to 1 950 with E and b free
  (c ≈ 10²⁸ to 10⁸⁴⁵), from H ≈ 1.5·10⁸ to 3·10⁹ with the paper's recipe, and the
  paper's own sufficient condition (4.2) asks for H ≥ 6.1·10¹⁴. Failure at real triples is
  what the construction predicts; it is not evidence against the proof.
- **In the paper's regime it holds.** Run on sizes alone (a = 1, b = 2^(10¹⁵),
  c = 3^630929753571457, η = 0.3, ε = η/1000, E = 10000, k = 1.7·10¹¹), every hypothesis
  of §4.1 holds and the total is −0.498 H per unit T, below −ζH = −0.075 H and within the
  paper's bound (4.7).
- **Lemma 3.2 needs its huge s.** At s = 2 or 3 the conditions outnumber the unknowns
  (about 40 times dim V per coordinate system); the paper takes s ≥ 2^⌈10⁶/ε⌉.
- **The constants.** With s = 2 the final contradiction (12.6) needs B > 1.3·10¹⁰⁷, so
  e^(2·10¹¹¹) labels; at the paper's s the Theorem D bound is e^e^e^(2·10¹²) and the
  Theorem A threshold is a tower of six exponentials.

## The viewer

`abcview` opens a 1280×800 window with thirteen views (keys 1–9 and 0, then s, m and l for
views 11–13, arrows or space to step, r for new random data, t for the next record triple
in views 12 and 13, q to quit). `abcview --png FILE --view K --scale 2` and
`abcview --all DIR` render the same pictures without an X server; `docs/` holds them at
scale 1.

| | |
|---|---|
| ![](docs/view-01.png) triples and the ranges I_j | ![](docs/view-02.png) probes and the local saving |
| ![](docs/view-03.png) Witt vectors W_3(F_2) | ![](docs/view-04.png) Lemma 3.2 counts |
| ![](docs/view-05.png) sign matrix and Koszul freeness | ![](docs/view-06.png) normal form g = N(g) h |
| ![](docs/view-07.png) Hermite transport | ![](docs/view-08.png) four points and Figure 5 |
| ![](docs/view-09.png) sizes of the constants | ![](docs/view-10.png) computed or described |
| ![](docs/view-11.png) (2.1) at real triples | ![](docs/view-12.png) the margin over E and b |
| ![](docs/view-13.png) the crossover heights | |

## Files

| file | contents |
|---|---|
| `src/bn.c` | bignums and rationals (Knuth division), enough for probes, Hermite matrices and exact comparisons |
| `src/nt.c` | 64-bit number theory: Miller–Rabin, Pollard rho, radicals |
| `src/triple.c` | `fint`, `triple`, `probe_run`; Section 4, the abc search, the least multiplier |
| `src/witt.c` | `wnum`, `wpoly`, `wvec`; Section 2 |
| `src/vanish.c` | `vanish_count`, `zero_est`; Section 3 |
| `src/polar.c`, `src/linalg.c` | `signmat`, Koszul test, ranks mod p; Section 5 |
| `src/unitri.c` | `utmat`, `packet_res`; Section 6 |
| `src/transport.c` | `hermite`, `mword`; Section 7 |
| `src/tensor.c` | `fourpts`, `tensor4`, positions; Sections 9–12 |
| `src/params.c` | `chain`, `huge` (iterated exponentials); Sections 8, 12, Appendix A |
| `src/saving.c` | `shape`, `sv_res`; the exact sum in (2.1) at J0 = 0, its decomposition, the best E and b, the recipe, the crossover |
| `src/curves.c` | `zpoly`, `bform`, permutations; Sections 1, 17 |
| `src/abcp.c`, `src/abcview.c` | the command line and the viewer |
| `tests/run.sh` | `make check` |

## Computed or described

| Section | Item | Status |
|---|---|---|
| 1 | Theorem A, explicit threshold tow6(10^15 N) | IMPORTED [35, App. A]; size printed by `params`, small searches by `least` |
| 1 | Theorem B over Q: h(P), N^(1)(F,P), defect | COMPUTED (`form`); the constant is not effective, so only lower bounds |
| 1, 17 | Theorem C: (17.1), Belyi Riemann-Hurwitz | COMPUTED (`belyi`, `rh`); the theorem itself is not |
| 1, 13 | Theorem D: exceptional j for c <= N | COMPUTED census (`search`); the bound exp^3(C/eta) is only printed |
| 1.4 | Frey curve, Mason-Stothers, 3^(2^j) family | COMPUTED (`frey`, `mason`, `family`) |
| 2 | Witt vectors, ring laws, jets, weights | COMPUTED, exhaustive checks for small p, s (`witt`) |
| 2 | Theorem 2.1 (finite obstruction) | DESCRIBED: statement only; the certificates are shown to exist, not built |
| 3 | Lemma 3.2 extraction counts, (3.1) | COUNTED exactly for chosen eps, s, p (`vanish`); the lemma needs s >= 2^ceil(10^6/eps) |
| 3 | Lemma 3.4 zero estimate (3.3) | COMPUTED recursion, in log10 (`vanish`) |
| 3 | Proposition 3.1 (certificate G mod p) | DESCRIBED |
| 4 | E-grouping, digits, a_l, b_e, h_l, probes | COMPUTED (`triple`); local saving (2.1) reported as holding or failing |
| 4 | probe matrices, ranks, Lemma 4.2 pairing | COMPUTED entry by entry at tiny sizes (`triple --materialize`) |
| 4 | local saving (2.1): margin, sweep, crossover | COMPUTED exactly at J0 = 0 (`saving`, `sweep`); fails at real triples, holds scaled up |
| 5 | BCH sign matrix, moments (5.1), sigma_d | COMPUTED exactly (`signs`) |
| 5 | Lemma 5.4 Koszul freeness | TESTED degree by degree via Hilbert series (`signs`) |
| 5 | Lemma 5.1 map T | DESCRIBED |
| 6 | UT_{s+1}(W_s) normal form, packets (6.1) | COMPUTED (`unitri`) |
| 6 | Lemma 6.3 decoding | DESCRIBED |
| 7 | Hermite R_t, Lemma 7.3 heights, box (7.3) | COMPUTED exactly (`hermite`) |
| 7 | move words, U_s = 3 s^3 2^s | COMPUTED and verified over Z (`hermite`) |
| 8 | constants (8.1), (8.7), (8.8) | COMPUTED in the paper's order (`params`) |
| 8 | the two error terms (8.2) | DESCRIBED |
| 9 | Theorem 9.1, tensor functional H | IMPORTED [34, Thm A.1], [36]: not computable here |
| 9 | rules: wire, shared label W(S), soft_w | COMPUTED (`tensor`) |
| 10 | joint convexity, copying lemma | DESCRIBED |
| 10 | Corollary 10.3 rank bound | COMPUTED on small tensors (`tensor`) |
| 11 | four points (11.1), (11.2), X_m, L_c | COMPUTED, cancellation-free (`tensor`, `params`) |
| 12 | Figure 5 grouping, (12.1), (12.6) | COMPUTED: grouping checked, least B found (`tensor`, `params`) |
| 13.2 | least multiplier search | COMPUTED for c <= X (`least`) |
| 14-16 | number fields, proof of Theorem B | DESCRIBED (over Q only `form`) |
| App A | s, k, Z_bad, tow6 sizes | COMPUTED as iterated exponentials (`params`) |

IMPORTED marks a theorem of a companion preprint: [34] *Adelic comparison for tensors and
Hodge filtrations*, [35] *Vojta's conjecture and strong Bombieri–Lang*, [36] *Euclidean
geometry in the asymptotic spectrum of tensors*. DESCRIBED marks a step the paper proves
that is shown in the output but not executed. No part of this program checks the proof.

## The report and the film on the local saving (2.1)

    make -C abcpaper report    # report/local_saving.pdf (US Letter), from abcp's --json output
    make -C abcpaper movie     # movie/local_saving.mp4 (1920x1080, about 4 min, captions burned in) + .srt

Both need Node, Playwright with Chromium, and ffmpeg (the film). `node abcpaper/movie/build.js --stills 20,75,130`
writes single frames to movie/stills/ for a quick look.
