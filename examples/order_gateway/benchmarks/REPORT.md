# Order path benchmarks: monadic chain against pipes, with the imperative baseline

Measured on 2026-11-02, when the benchmark lived in `benchmarks/` and each formulation was a self-contained file with its own copy of the data, the wire format, the stages and the dummy collaborators. In that version, each pipeline file also carried its own copy of the library, and the benchmark included all five formulations in one translation unit. Since then the annotations have moved into the library as `ALWAYS_INLINE`, and each formulation has become a translation unit of its own. The benchmark now runs the formulations of `examples/order_gateway/` itself, against opaque collaborators like the old dummies (see "What is measured"). Its wire format and its `nearest_tick` and `build_wire_order` are now the gateway's, which differ a little from the old copies. The numbers and the analysis below describe the old files and have not been measured again.

## Summary

- `always_inline` and `flatten` on three call operators of the composition library make clang inline the whole chain, with the stages unchanged. Without result work, this pipeline then compiles to the imperative baseline. The two execute the same instructions on every outcome and differ by at most 0.5 cycles, less than code placement moves either of them. Their machine code differs only in two registers that swap roles.
- The pipeline without annotations is the slowest formulation on every outcome that gets past stage 2. It is 11 to 31 cycles per call slower than the same pipeline with the library inlined. Clang leaves three of its stage and composition functions out of line.
- Without result work, the inlined pipeline is faster than the monadic chain on six of eight outcomes, by 2.9 to 9.0 cycles. On the accepted order and on the repaired off-tick price, the two differ by less than code placement alone moves them. The monadic chain executes 12 more instructions on these two outcomes and 20 to 27 more on each rejection.
- With 25 rounds of result work, the baseline is the fastest formulation or tied with the fastest on every outcome. The inlined pipeline ties it on the accepted order and the three header and body rejections. On the other four outcomes it is 4.6 to 6.1 cycles slower, and the monadic chain beats it on `unknown_symbol` and `risk_breach` by 2.4 and 3.4 cycles, and on the repaired price by 0.6.
- The work is one dependency chain of about 75 cycles, so consecutive calls overlap and the core's out-of-order buffers fill. How often they fill depends on the order of the instructions around the chain, not on their number. On `unknown_symbol`, the baseline and the inlined pipeline issue the same micro-operations, and the pipeline's 6 extra cycles are cycles stalled on full buffers. With 8 rounds the stalls disappear and the cycles follow the instruction counts.
- Keeping the sink's error overloads out of line does not make the expected path faster. With result work, it makes the accepted order 9.0 cycles slower.

In a timed check run the clock ran at about 4.7 GHz, so one nanosecond is about 4.7 cycles.

## What is measured

The benchmark runs the complete order path, nine stages and the sink, in five formulations. The formulations are those of `examples/order_gateway/src/` (`imperative/`, `monadic/` and `piped/`, each an `order_path.hpp`). They are templates on their collaborators: the tests run them against the collaborators of `src/domain/collaborators.hpp`, and the benchmark runs them against those of `opaque_collaborators.hpp`. Each benchmark formulation is a file in `examples/order_gateway/benchmarks/` that does nothing but connect a gateway formulation to those collaborators. The exception is `pipeline_error_handlers_out_of_line.cpp`, which composes the gateway's pipes stages with a sink of its own. The three pipelines use the library in `include/pipes/`, whose call operators carry `ALWAYS_INLINE` (`[[gnu::always_inline, gnu::flatten]]`) unless it is built with `-DPIPES_ALWAYS_INLINE=0`:

| Name | File in `examples/order_gateway/benchmarks/` | Formulation |
| --- | --- | --- |
| `imperative` | `imperative.cpp`, running `src/imperative/order_path.hpp` | one function with one test per condition the problem requires, and no wrapper, package or composition |
| `monadic_chain` | `monadic_chain.cpp`, running `src/monadic/order_path.hpp` | `std::expected` with `and_then`, `transform` and `or_else`, and one `std::variant` of all errors |
| `pipeline_library_inlining` | `pipeline.cpp`, running `src/piped/order_path.hpp` | the pipeline with the library's `ALWAYS_INLINE` on, its default. Of the library's operators, this path goes through `bind_first` (which `bind_continuation` and `pipeline` are), `compose_two` and `forwards_rejections`; the stages are unchanged |
| `pipeline_error_handlers_out_of_line` | `pipeline_error_handlers_out_of_line.cpp`, composing the stages of `src/piped/order_path.hpp` | the line above, with the sink's three error overloads marked `noinline`; the repair in `round_to_tick` stays in line |
| `pipeline` | `pipeline.cpp`, built with `-DPIPES_ALWAYS_INLINE=0` | the pipeline of pipes, each stage inheriting `forwards_rejections`, without annotations |

The imperative baseline is a reference, not a contender. It is the code a programmer writes by hand when composition is not a concern, so the gap between a formulation and the baseline is what that formulation's composition costs.

The three pipeline formulations share their stage and sink code. A stage that derives from `forwards_rejections` and has members is initialized with `{}` for its base, as in `resolve_instrument{{}, symbols}` (see `README.md`, "Notes").

Each formulation handles one message per outcome:

| Outcome | Message | Decided by |
| --- | --- | --- |
| `accepted` | a valid order | all nine stages, then `session::write` |
| `truncated` | 4 bytes | stage 1 |
| `bad_version` | protocol version 2 | stage 1 |
| `malformed` | a body one byte short | stage 2 |
| `unknown_symbol` | the symbol `UNLISTED` | stage 3 |
| `off_tick_repaired` | price 101 against a tick of 5 | stage 4 rejects it, stage 5 repairs it, and the order is accepted |
| `bad_lot_size` | quantity 7 against a lot of 10 | stage 6 |
| `risk_breach` | quantity 2,000,000 against a limit of 1,000,000 | stage 7 |

The collaborators are the dummies of `opaque_collaborators.hpp`: the symbol table, position book, identifier generator, session and log. Each one is `noinline` (`noipa` on GCC), and empty `asm` statements hide its result and its effects from the optimizer. Each collaborator therefore costs one real call and does nothing else. `build_wire_order` and `nearest_tick` are the gateway's own inline functions (`src/domain/output_format.hpp`, `src/domain/data.hpp`), the same in every formulation. When these numbers were measured, they were dummies as well.

The result handlers can do work of their own. In `opaque_collaborators.hpp`, `session::write` and the log functions are inline, and before their out-of-line call they run `RESULT_WORK` rounds of `x = x * 31 + i`, with an empty `asm` after each round. `//examples/order_gateway/benchmarks:order_path` builds with 0 rounds and `:order_path_result_work` with 25. Clang compiles a round to three dependent one-cycle instructions (`shl`, `sub`, `add`), so 25 rounds are one chain of 75 instructions and about 75 cycles. With 25 rounds, clang inlines these functions into no formulation. Every formulation calls them, and the linker (`--icf=safe`) folds the identical copies of all five formulations into one function, so every formulation runs the same work at the same address. Twenty-five rounds add 102 to 116 instructions and 27 to 46 cycles per call. The core overlaps part of the chain with the calls around it, so the cycles grow less than the chain is long.

## How it is measured

`BUILD.bazel` compiles each formulation file as a translation unit of its own, and names in `FORMULATION_NAMESPACE` a namespace of its own for that unit's collaborators, so that the five share one binary built with Google Benchmark 1.10.0. Each formulation is a translation unit of its own because the annotations are chosen per translation unit, and `pipeline.cpp` is built both with and without them. Every library template a formulation instantiates involves its own collaborators, so the linker never merges an annotated and an unannotated copy. `order_path_benchmark.cpp` declares the entry points and is linked ahead of the formulations, so its `LAYOUT_SHIFT` padding moves them all. Each iteration calls the formulation's entry point through a function pointer on a fixed message. A `DoNotOptimize` barrier on the message keeps any work from leaving the loop. Before timing, each benchmark checks that its message is accepted or rejected as its name says.

`cycles.py` counts user-mode core cycles and instructions with `perf stat` instead of measuring time. The `powersave` governor changed the clock between benchmarks. Across separate processes, the monadic chain's accepted order measured anywhere from 11.7 to 15.1 ns, and the unannotated pipeline's from 14.8 to 19.9 ns. An interleaved run also ranked the formulations in a different order from runs in isolation. Core cycles do not depend on the clock. Each measurement runs the benchmark in a fresh process pinned to CPU 3, once for 10 million iterations and once for 50 million, and divides the difference by 40 million. Start-up and warm-up cancel in the difference.

`cycles.py` repeats any run during which the hyper-thread sibling disturbed the core. CPU 3 shares its execution units with CPU 11, and work on CPU 11 slowed a call by about half: `truncated` on the inlined pipeline with result work went from 47.8 to 71.8 cycles. A sibling spinning in the `POLL` idle state slows a call in the same way, although the kernel counts the time as idle. Two runs that took 105 to 108 cycles instead of 79 had each spent more than 600 ms of about 700 ms polling on CPU 11. The script reads CPU 11's busy time from `/proc/stat` and its polling time from `cpuidle`, and repeats a run when the two add up to more than 5% of it.

`cycles.py` also averages over four code layouts. Moving every function by 16 bytes, with no instruction changed, moved single results by up to 6 cycles. Aligning every function to 64 bytes reversed the order of the monadic chain and the inlined pipeline on the accepted order. The script builds the benchmark with 0, 16, 32 and 48 bytes of padding ahead of all its functions (`LAYOUT_SHIFT`). This places each function at every 16-byte offset from a 64-byte boundary. It measures each benchmark twice per layout, and two measurements in one layout differed by at most 1.4 cycles. Each result below is the mean over the layouts of each layout's median, followed by the lowest and the highest layout. A difference between two formulations whose ranges do not overlap holds in every layout.

Address-space randomization had no effect: slow runs occurred with it switched on and off.

Build and machine:
- Clang 22.1.8 with libc++, from the `llvm` module (hermetic-llvm 0.8.26), with the module's glibc 2.28 headers and stubs. No compiler, header or library of the host takes part.
- `-O2`, with the toolchain's `-fPIC`, `-fstack-protector` and `-fno-omit-frame-pointer`.
- Bazel 9.1.1.
- Intel Core i7-10700 (Comet Lake), Linux 6.8, frequency governor `powersave`.

## Results

Cycles per call: mean over four layouts, with the lowest and the highest layout in brackets. The last two columns compare the monadic chain with the inlined pipeline, and the inlined pipeline with the baseline. "Undecided" means their ranges overlap.

Without result work (`:order_path`):

| Outcome | Baseline | Monadic chain | Pipeline, inlined | Error handlers out of line | Pipeline | Monadic against inlined | Inlined against baseline |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `accepted` | 52.2 [50.9–53.6] | 53.3 [52.6–54.4] | 51.8 [50.3–53.4] | 53.7 [51.8–55.7] | 72.5 [68.5–75.1] | undecided (inlined 1.5 lower on average) | undecided (inlined 0.4 lower on average) |
| `truncated` | 11.1 [11.0–11.1] | 20.1 [20.0–20.1] | 11.1 [11.0–11.1] | 21.2 [21.1–21.2] | 18.1 [18.0–18.1] | inlined faster by 9.0 | undecided (equal means) |
| `bad_version` | 12.8 [12.0–13.1] | 20.1 [20.0–20.1] | 12.8 [12.0–13.1] | 21.0 [21.0–21.1] | 18.8 [18.0–20.0] | inlined faster by 7.3 | undecided (equal means) |
| `malformed` | 13.3 [12.1–14.1] | 20.1 [20.0–20.1] | 13.3 [12.0–14.1] | 22.1 [22.0–22.2] | 18.5 [17.9–19.4] | inlined faster by 6.8 | undecided (equal means) |
| `unknown_symbol` | 24.3 [22.3–25.5] | 29.8 [28.6–31.7] | 24.3 [22.4–25.6] | 29.4 [27.2–31.2] | 35.4 [34.3–36.3] | inlined faster by 5.5 | undecided (equal means) |
| `off_tick_repaired` | 55.2 [53.8–56.2] | 55.5 [54.5–56.3] | 54.7 [52.9–56.5] | 57.0 [55.6–58.6] | 77.8 [75.4–80.3] | undecided (inlined 0.8 lower on average) | undecided (inlined 0.5 lower on average) |
| `bad_lot_size` | 36.6 [36.0–37.2] | 41.8 [40.1–44.0] | 36.5 [35.9–37.1] | 42.1 [40.4–43.8] | 57.3 [55.7–58.4] | inlined faster by 5.3 | undecided (inlined 0.1 lower on average) |
| `risk_breach` | 41.3 [40.5–42.7] | 44.4 [43.7–45.6] | 41.5 [40.5–42.7] | 45.0 [44.7–45.2] | 61.7 [60.7–62.4] | inlined faster by 2.9 | undecided (inlined 0.2 higher on average) |

With 25 rounds of result work (`:order_path_result_work`):

| Outcome | Baseline | Monadic chain | Pipeline, inlined | Error handlers out of line | Pipeline | Monadic against inlined | Inlined against baseline |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `accepted` | 79.4 [78.0–80.5] | 85.3 [84.3–86.1] | 78.3 [77.8–78.7] | 87.3 [87.0–87.8] | 107.4 [107.2–107.6] | inlined faster by 7.0 | undecided (inlined 1.1 lower on average) |
| `truncated` | 47.3 [46.9–48.2] | 50.8 [50.4–51.2] | 47.4 [47.2–47.7] | 52.4 [52.3–52.5] | 51.4 [51.3–51.6] | inlined faster by 3.4 | undecided (inlined 0.1 higher on average) |
| `bad_version` | 47.5 [47.2–48.2] | 51.1 [51.0–51.2] | 47.7 [47.4–48.3] | 52.8 [52.7–53.0] | 52.0 [51.9–52.2] | inlined faster by 3.4 | undecided (inlined 0.2 higher on average) |
| `malformed` | 48.7 [48.3–49.3] | 52.4 [52.1–52.6] | 49.0 [48.7–49.7] | 53.7 [53.6–53.9] | 53.0 [53.0–53.1] | inlined faster by 3.4 | undecided (inlined 0.3 higher on average) |
| `unknown_symbol` | 54.4 [54.3–54.5] | 58.1 [58.0–58.2] | 60.5 [59.5–62.2] | 60.0 [60.0–60.1] | 80.9 [80.4–81.4] | monadic faster by 2.4 | baseline faster by 6.1 |
| `off_tick_repaired` | 82.0 [79.3–84.1] | 86.2 [85.9–86.4] | 86.8 [86.5–87.3] | 89.3 [89.0–89.5] | 117.6 [116.2–120.8] | monadic faster by 0.6 | baseline faster by 4.8 |
| `bad_lot_size` | 72.3 [72.0–72.5] | 80.5 [79.8–81.4] | 78.2 [78.1–78.3] | 80.9 [80.5–81.3] | 103.0 [102.8–103.3] | inlined faster by 2.3 | baseline faster by 5.9 |
| `risk_breach` | 73.9 [73.4–74.5] | 75.1 [74.9–75.5] | 78.5 [78.1–79.1] | 78.0 [77.1–80.4] | 98.3 [96.8–99.8] | monadic faster by 3.4 | baseline faster by 4.6 |

The 0.6 cycles on `off_tick_repaired` rest on ranges that lie 0.1 cycles apart.

Instructions per call do not depend on the layout:

| Outcome | Baseline | Monadic chain | Pipeline, inlined | Error handlers out of line | Pipeline |
| --- | --- | --- | --- | --- | --- |
| `accepted` | 114 / 224 | 126 / 230 | 114 / 227 | 139 / 243 | 191 / 307 |
| `truncated` | 35 / 141 | 55 / 157 | 35 / 142 | 59 / 161 | 52 / 160 |
| `bad_version` | 37 / 144 | 58 / 160 | 37 / 145 | 62 / 164 | 55 / 163 |
| `malformed` | 39 / 147 | 60 / 162 | 39 / 149 | 66 / 168 | 56 / 166 |
| `unknown_symbol` | 65 / 175 | 90 / 192 | 65 / 175 | 94 / 196 | 114 / 227 |
| `off_tick_repaired` | 120 / 230 | 132 / 236 | 120 / 234 | 146 / 250 | 201 / 317 |
| `bad_lot_size` | 86 / 197 | 113 / 215 | 86 / 199 | 118 / 220 | 163 / 279 |
| `risk_breach` | 95 / 206 | 121 / 223 | 95 / 207 | 127 / 229 | 172 / 287 |

Each cell gives the count without result work, then with it.

Without result work, the inlined pipeline and the baseline execute the same number of instructions on every outcome, the fewest of the five formulations. With result work, the inlined pipeline executes 0 to 4 more than the baseline, for the reason the next section gives.

The pipeline with the error handlers out of line is not faster than the inlined pipeline on any outcome in every layout. Its error exits call the sink's out-of-line overloads, and setting up those calls adds instructions to the expected path. With result work, its accepted order executes 16 more instructions than the inlined pipeline's and takes 9.0 more cycles.

## The inlined pipeline against the baseline

Without result work, the inlined pipeline is the baseline. Its handler, `piped_inlined::gateway::on_message`, and the baseline's `imperative::gateway::handle` compile to the same instructions in the same order. The only difference is that `rbx` and `r14` swap roles, which makes one instruction a byte longer. Clang inlines the composition machinery, the stages and the sink, and no trace of the pipeline is left in the code. What a call costs is the work itself: the benchmark loop, one call to each collaborator the path reaches, the two 64-bit divisions of the tick and lot checks, and the stack protector. No change to the pipeline can make this path faster. Only a change to that work can, and it would speed up every formulation alike.

With result work, the two compile differently. The log functions are no longer inlined, and they take their arguments by reference. The baseline's log takes one failure struct (`rejected(const auto& failure)`), while the pipeline's sink passes the tag and each value separately (`rejected(const auto&... failure)`). To pass references to the version and the quantity, the pipeline stores both to the stack on its expected path, before any stage has decided to reject. It also orders its blocks differently. That accounts for its 0 to 4 extra instructions.

The extra instructions do not explain the extra cycles. On `unknown_symbol`, the two execute the same 175 instructions and issue the same micro-operations, and the pipeline still takes 6 more cycles. A second run, with the same method and two more `perf` events, finds the difference in `resource_stalls.any`, the cycles in which the core could not issue because a buffer of its out-of-order engine was full. With 25 rounds, mean over four layouts:

| Outcome | Formulation | Cycles | Micro-operations issued | Stall cycles |
| --- | --- | --- | --- | --- |
| `accepted` | baseline | 79.6 | 251.0 | 12.5 |
| | monadic chain | 85.4 | 256.2 | 14.6 |
| | pipeline, inlined | 78.4 | 255.0 | 11.5 |
| `unknown_symbol` | baseline | 54.5 | 179.1 | 8.1 |
| | monadic chain | 58.3 | 197.8 | 6.1 |
| | pipeline, inlined | 60.5 | 179.1 | 13.4 |
| `off_tick_repaired` | baseline | 82.3 | 258.9 | 13.2 |
| | monadic chain | 86.5 | 264.0 | 14.9 |
| | pipeline, inlined | 86.6 | 263.9 | 16.0 |
| `bad_lot_size` | baseline | 72.0 | 218.4 | 12.3 |
| | monadic chain | 80.7 | 237.9 | 15.2 |
| | pipeline, inlined | 78.5 | 219.8 | 17.4 |
| `risk_breach` | baseline | 74.0 | 228.0 | 11.7 |
| | monadic chain | 75.1 | 247.0 | 9.2 |
| | pipeline, inlined | 78.6 | 229.3 | 16.4 |

On the four outcomes where the baseline wins, the pipeline stalls 2.8 to 5.3 cycles more than the baseline, which covers most of its 4.3 to 6.5 extra cycles. On `unknown_symbol` and `risk_breach`, the monadic chain issues about 19 more micro-operations than the baseline but stalls less than both, and that is why it beats the pipeline there.

The stalls follow from the shape of the work. Its chain of about 75 cycles is longer than a whole call on `unknown_symbol` (54 cycles), so the core must start the next call before the previous chain has finished, and it holds the waiting micro-operations in its buffers. How often the buffers fill then depends on the order and placement of the instructions around the chain, not on how many there are.

With 8 rounds, the chain is about 24 cycles long. The same second run, with `-DRESULT_WORK=8` passed to `:order_path`, measured at most 0.5 stall cycles per call in any of the three formulations, and the cycles follow the instruction counts:

| Outcome | Baseline | Monadic chain | Pipeline, inlined |
| --- | --- | --- | --- |
| `accepted` | 55.0 [54.3–56.6] (153) | 56.1 [55.4–56.4] (155) | 57.4 [57.1–57.8] (166) |
| `unknown_symbol` | 26.2 [26.1–26.3] (95) | 32.3 [32.3–32.4] (119) | 29.1 [29.1–29.2] (107) |
| `off_tick_repaired` | 57.3 [56.4–58.8] (159) | 58.2 [58.0–58.6] (161) | 59.9 [59.6–60.2] (172) |
| `bad_lot_size` | 42.8 [40.8–44.4] (116) | 48.4 [47.3–49.1] (142) | 44.8 [44.2–45.5] (140) |
| `risk_breach` | 47.5 [46.7–48.3] (134) | 50.7 [49.8–51.6] (150) | 47.5 [46.2–48.8] (147) |

Each cell gives the cycles per call, the lowest and the highest layout, and the instructions per call.

With 8 rounds, clang inlines the work into every handler except the baseline's `session::write` and its log's `risk_breach` overload, and the instruction counts change with it. The baseline is the fastest or tied with the fastest on every outcome. The monadic chain is the slowest on the three rejections. The inlined pipeline executes 11 more instructions than the monadic chain on the accepted order and the repaired price, and is 1.3 and 1.7 cycles slower there.

## Variants measured earlier and dropped

These variants were measured with clang 20, before the cycle counts, the sibling check and the layout averaging existed. Their numbers come from single runs of one layout, and the first two are in nanoseconds.

- **Tagged rejections.** One class template `error_tag<Reason>` named every error, and the tags were passed by value. With the library inlined, it measured within 0.7 ns of the inlined pipeline on every outcome. Without the annotations, it was 1.4 to 1.9 ns faster than the unannotated pipeline on the three header and body rejections and within about 1 ns elsewhere. The files were removed.
- **`noinline` on `forwards_rejections`.** Every error then passed through a chain of out-of-line forwarding functions, one per remaining stage, at about 1 ns per stage. `truncated` took 12.1 ns against 2.9 ns, and the expected path did not change.
- **`noinline` on the repair in `round_to_tick` as well.** This was the first version of the error-handlers-out-of-line variant. The repaired off-tick price took 63.4 cycles without result work and 100.4 with it, against 58.0 and 88.9 with the repair in line. It also executed 33 to 34 more instructions, so the difference is not a layout effect.

## Limits of these results

- **Compiler.** Only clang was measured, first 20.1.3 and now 22.1.8. `include/pipes/core/language.hpp` notes that GCC flattens the chain without the annotations. Nobody has measured that: GCC 14 is not installed, and GCC 13 lacks deducing `this`.
- **Machine.** All results come from one Skylake-derived core. Other cores weigh code placement and hyper-threading differently.
- **Collaborators.** The collaborators are dummies. A real symbol table, position book and session cost far more than the chain does, so these results show the cost of the chain plus one opaque call per collaborator.
- **Result work.** The work is a single dependency chain, and its length changes both what clang inlines and how often the core's buffers fill. The results with work describe this work, not the work of a real handler.
- **Branch prediction.** Each benchmark repeats one message, so the branch predictor predicts every branch. A mixed stream of outcomes would add misprediction costs, and that has not been measured.
- **Untested option.** `cycles.py --avoid-branch-boundaries` builds every layout with `-mbranches-within-32B-boundaries`, but it has not been run.

## Reproducing

From the repository root, with `perf` installed and `perf_event_paranoid` at most 2:

```sh
python3 examples/order_gateway/benchmarks/cycles.py                                  # without result work
python3 examples/order_gateway/benchmarks/cycles.py --target order_path_result_work   # with 25 rounds of result work
```

Each command takes about 20 minutes on a quiet machine, and longer when the script has to repeat many runs. `RESULT_WORK` in `examples/order_gateway/benchmarks/BUILD.bazel` sets the number of rounds. `--layouts` and `--runs` set how many layouts and measurements per layout the script takes.

`cycles.py` counts only cycles and instructions. The stall counts and the 8-round results came from a one-off script that used the same method with the events `uops_issued.any` and `resource_stalls.any` added, and it is not in the repository.

`bazel run -c opt //examples/order_gateway/benchmarks:order_path` prints Google Benchmark's own times. They follow the clock, so do not compare formulations by them.

The files involved, in `examples/order_gateway/` unless the path says otherwise:
- `src/imperative/`, `src/monadic/` and `src/piped/order_path.hpp`: the formulations, and `src/domain/`: the data, the wire formats and the failure types they share.
- `benchmarks/imperative.cpp`, `monadic_chain.cpp`, `pipeline.cpp` and `pipeline_error_handlers_out_of_line.cpp`: one entry point per formulation.
- `benchmarks/opaque_collaborators.hpp`: the dummy collaborators and `RESULT_WORK`, in the namespace `FORMULATION_NAMESPACE` names.
- `benchmarks/order_path_benchmark.cpp`: the harness and the `LAYOUT_SHIFT` padding.
- `benchmarks/BUILD.bazel`: one library per formulation and target, and the two targets.
- `include/pipes/` at the repository root: the library, with `ALWAYS_INLINE` in `core/language.hpp`.
- `benchmarks/cycles.py`: the measurement.
- `MODULE.bazel`: the toolchain and the Google Benchmark dependency.

## Raw output

```
//benchmarks:order_path: cycles per call, mean over 4 code layouts [lowest - highest layout] (instructions per call)
core 3; 2 measurements per benchmark and layout, which differed by at most 1.1 cycles; 105 of 745 runs were repeated because CPU 11 was busy or polling

                                                imperative                         monadic_chain             pipeline_library_inlining   pipeline_error_handlers_out_of_line                              pipeline
accepted                            52.2 [50.9-53.6] (114)                53.3 [52.6-54.4] (126)                51.8 [50.3-53.4] (114)                53.7 [51.8-55.7] (139)                72.5 [68.5-75.1] (191)
truncated                            11.1 [11.0-11.1] (35)                 20.1 [20.0-20.1] (55)                 11.1 [11.0-11.1] (35)                 21.2 [21.1-21.2] (59)                 18.1 [18.0-18.1] (52)
bad_version                          12.8 [12.0-13.1] (37)                 20.1 [20.0-20.1] (58)                 12.8 [12.0-13.1] (37)                 21.0 [21.0-21.1] (62)                 18.8 [18.0-20.0] (55)
malformed                            13.3 [12.1-14.1] (39)                 20.1 [20.0-20.1] (60)                 13.3 [12.0-14.1] (39)                 22.1 [22.0-22.2] (66)                 18.5 [17.9-19.4] (56)
unknown_symbol                       24.3 [22.3-25.5] (65)                 29.8 [28.6-31.7] (90)                 24.3 [22.4-25.6] (65)                 29.4 [27.2-31.2] (94)                35.4 [34.3-36.3] (114)
off_tick_repaired                   55.2 [53.8-56.2] (120)                55.5 [54.5-56.3] (132)                54.7 [52.9-56.5] (120)                57.0 [55.6-58.6] (146)                77.8 [75.4-80.3] (201)
bad_lot_size                         36.6 [36.0-37.2] (86)                41.8 [40.1-44.0] (113)                 36.5 [35.9-37.1] (86)                42.1 [40.4-43.8] (118)                57.3 [55.7-58.4] (163)
risk_breach                          41.3 [40.5-42.7] (95)                44.4 [43.7-45.6] (121)                 41.5 [40.5-42.7] (95)                45.0 [44.7-45.2] (127)                61.7 [60.7-62.4] (172)
```

```
//benchmarks:order_path_result_work: cycles per call, mean over 4 code layouts [lowest - highest layout] (instructions per call)
core 3; 2 measurements per benchmark and layout, which differed by at most 1.4 cycles; 85 of 725 runs were repeated because CPU 11 was busy or polling

                                                imperative                         monadic_chain             pipeline_library_inlining   pipeline_error_handlers_out_of_line                              pipeline
accepted                            79.4 [78.0-80.5] (224)                85.3 [84.3-86.1] (230)                78.3 [77.8-78.7] (227)                87.3 [87.0-87.8] (243)             107.4 [107.2-107.6] (307)
truncated                           47.3 [46.9-48.2] (141)                50.8 [50.4-51.2] (157)                47.4 [47.2-47.7] (142)                52.4 [52.3-52.5] (161)                51.4 [51.3-51.6] (160)
bad_version                         47.5 [47.2-48.2] (144)                51.1 [51.0-51.2] (160)                47.7 [47.4-48.3] (145)                52.8 [52.7-53.0] (164)                52.0 [51.9-52.2] (163)
malformed                           48.7 [48.3-49.3] (147)                52.4 [52.1-52.6] (162)                49.0 [48.7-49.7] (149)                53.7 [53.6-53.9] (168)                53.0 [53.0-53.1] (166)
unknown_symbol                      54.4 [54.3-54.5] (175)                58.1 [58.0-58.2] (192)                60.5 [59.5-62.2] (175)                60.0 [60.0-60.1] (196)                80.9 [80.4-81.4] (227)
off_tick_repaired                   82.0 [79.3-84.1] (230)                86.2 [85.9-86.4] (236)                86.8 [86.5-87.3] (234)                89.3 [89.0-89.5] (250)             117.6 [116.2-120.8] (317)
bad_lot_size                        72.3 [72.0-72.5] (197)                80.5 [79.8-81.4] (215)                78.2 [78.1-78.3] (199)                80.9 [80.5-81.3] (220)             103.0 [102.8-103.3] (279)
risk_breach                         73.9 [73.4-74.5] (206)                75.1 [74.9-75.5] (223)                78.5 [78.1-79.1] (207)                78.0 [77.1-80.4] (229)                98.3 [96.8-99.8] (287)
```
