# Order path benchmarks: monadic chain against pipes, with the imperative baseline

Measured on 2026-12-09, with the programs of this directory, on the toolchain and the machine that "How it is measured" lists.

## Summary

- `always_inline` and `flatten` on the composition library's call operators make clang inline the whole pipeline, with the stages unchanged. Without result work, the pipeline then compiles to the baseline's code up to the price check. After it, the pipeline holds two copies of the rest of the path where the baseline holds one, a copy for each place where `round_to_tick` calls its continuation. The two execute the same instructions on five outcomes and 1 to 3 more on the other three, and no difference between them exceeds what code placement alone moves either of them.
- The pipeline without `ALWAYS_INLINE` is the slowest formulation on every outcome that gets past stage 2. There it is 13.2 to 22.3 cycles per call slower than the same pipeline inlined. Clang leaves three of its composition and stage functions out of line.
- Without result work, the inlined pipeline is faster than the monadic chain on seven of eight outcomes, by 4.4 to 10.9 cycles. On the repaired off-tick price, the two differ by less than code placement moves them. The monadic chain executes 15 to 34 more instructions per call.
- With 25 rounds of result work, no formulation is the fastest on every outcome. The inlined pipeline is the fastest on the accepted order and on `risk_breach`, 5.9 and 6.8 cycles faster than the baseline, and ties the baseline on three more outcomes. On `unknown_symbol` and `bad_lot_size`, it is slower than both the baseline and the monadic chain, 7.3 and 5.5 cycles slower than the baseline, while the monadic chain ties the baseline.
- The work is one dependency chain of about 75 cycles, so consecutive calls overlap and the core's out-of-order buffers fill. How often they fill depends on the order of the instructions around the chain, not on their number. The pipeline's wins and losses against the baseline with result work are mostly cycles stalled on full buffers: on `unknown_symbol`, it issues 3 fewer micro-operations than the baseline and stalls 6.2 cycles more. With 8 rounds, the stalls almost disappear, the cycles follow the instruction counts, and the baseline is the fastest formulation or tied with the fastest on every outcome.
- Keeping the sink's error overloads out of line does not make the expected path faster. The accepted order takes 2.9 more cycles without result work and 7.0 more with it. With result work, two rejections become faster: `unknown_symbol` by 3.3 cycles and `bad_lot_size` by 4.3.

While the results were measured, the clock ran at 4.53 to 4.70 GHz, so one nanosecond is about 4.6 cycles.

## What is measured

The benchmark runs the complete order path, nine stages and the sink, in five formulations. The formulations are those of `examples/order_gateway/src/` (`imperative/`, `monadic/` and `piped/`, each an `order_path.hpp`). They are templates on their collaborators: `src/main.cpp` runs them against the collaborators of `src/domain/collaborators.hpp`, and the benchmark runs them against those of `opaque_collaborators.hpp`. Each benchmark is a file in `examples/order_gateway/benchmarks/` that does nothing but connect a gateway formulation to those collaborators. The exception is `pipeline_error_handlers_out_of_line.cpp`, which composes the gateway's pipes stages with a sink of its own. The three pipelines use the library in `include/pipes/`, whose call operators carry `ALWAYS_INLINE` (`[[gnu::always_inline, gnu::flatten]]`) unless it is built with `-DPIPES_ALWAYS_INLINE=0`:

| Program | File in `examples/order_gateway/benchmarks/` | Formulation |
| --- | --- | --- |
| `imperative` | `imperative.cpp`, running `src/imperative/order_path.hpp` | one function with one test per condition the problem requires, and no wrapper, package or composition |
| `monadic_chain` | `monadic_chain.cpp`, running `src/monadic/order_path.hpp` | `std::expected` with `and_then`, `transform` and `or_else`, and one `std::variant` of all errors |
| `pipeline` | `pipeline.cpp`, running `src/piped/order_path.hpp` | the pipeline with the library's `ALWAYS_INLINE` on, its default. Of the library's operators, this path goes through `bind_first` (which `bind_continuation` and `pipeline` are), `compose_two` and `forwards_rejections`; the stages are unchanged |
| `pipeline_error_handlers_out_of_line` | `pipeline_error_handlers_out_of_line.cpp`, composing the stages of `src/piped/order_path.hpp` | the line above, with the sink's three error overloads marked `noinline`; the repair in `round_to_tick` stays in line |
| `pipeline_no_inline` | `pipeline.cpp`, built with `-DPIPES_ALWAYS_INLINE=0` | the pipeline of pipes, each stage inheriting `forwards_rejections`, without annotations |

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

The collaborators are the dummies of `opaque_collaborators.hpp`: the symbol table, position book, identifier generator, session and log. Each one is defined in `opaque_collaborators.cpp`, a translation unit of its own, and the build has no link-time optimization, so the optimizer cannot see its result or its effects. Each collaborator therefore costs one real call and does nothing else, the least that a collaborator in a library of its own costs. `build_wire_order` and `nearest_tick` are the gateway's own inline functions (`src/domain/output_format.hpp`, `src/domain/data.hpp`), the same in every formulation, and the symbol is read as the message carries it, 8 bytes padded with NUL, as the symbol table's keys are.

The result handlers can do work of their own. In `opaque_collaborators.hpp`, `session::write` and the log functions are inline, and before their out-of-line call they run `RESULT_WORK` rounds of `x = x * 31 + i`, with an empty `asm` after each round. Each program `:<name>` builds with 0 rounds and `:<name>_result_work` with 25. Clang unrolls the rounds and compiles each to a register copy and three dependent one-cycle instructions (`shl`, `sub`, `add`), so 25 rounds are 100 instructions on one chain of about 75 cycles. With 25 rounds, clang inlines these functions into no formulation, and every formulation calls them. Twenty-five rounds add 101 to 110 instructions and 28 to 52 cycles per call. The core overlaps part of the chain with the calls around it, so the cycles grow less than the chain is long.

## How it is measured

Each formulation is a program of its own, built from one self-contained file and `opaque_collaborators.cpp`, its only two translation units. `BUILD.bazel` builds each program with the library's annotations and without them (`_no_inline`), each of these with and without result work (`_result_work`), every file of one program with the same defines, so no program holds both an annotated and an unannotated copy of a library template. The program takes an outcome and an iteration count. It first checks that the outcome's message is accepted or rejected as the outcome's name says. Each iteration then calls the formulation's entry point, a `noinline` function, on that message. A `DoNotOptimize` barrier on the message keeps any work from leaving the loop. Each file carries its own `LAYOUT_SHIFT` padding, which moves all of its functions.

`cycles.py` counts user-mode core cycles and instructions with `perf stat` instead of measuring time. The `powersave` governor changes the clock from one run to the next: across the runs of the tables below, it ranged from 4.53 to 4.70 GHz. Core cycles do not depend on the clock. Each measurement runs the program in a fresh process pinned to CPU 3, once for 10 million iterations and once for 50 million, and divides the difference by 40 million. Start-up and warm-up cancel in the difference.

`cycles.py` repeats any run during which the hyper-thread sibling disturbed the core. CPU 3 shares its execution units with CPU 11, and work on CPU 11 slows a call by about half: `truncated` on the inlined pipeline with result work went from 48.0 to 73.9 cycles while a busy loop ran on CPU 11. A sibling spinning in the `POLL` idle state slows a call in the same way, although the kernel counts the time as idle. The script reads CPU 11's busy time from `/proc/stat` and its polling time from `cpuidle`, and repeats a run when the two add up to more than 5% of it. It repeated between a fifth and a quarter of the runs of the tables below.

`cycles.py` also averages over four code layouts. Moving every function by 16 bytes, with no instruction changed, moved single results by up to 5.4 cycles. The script builds each program with 0, 16, 32 and 48 bytes of padding ahead of all the functions of its formulation's file (`LAYOUT_SHIFT`). This places each function at every 16-byte offset from a 64-byte boundary. It measures each benchmark twice per layout, and two measurements in one layout differed by at most 1.2 cycles without result work and 2.2 with it. Each result below is the mean over the layouts of each layout's median, followed by the lowest and the highest layout. A difference between two formulations whose ranges do not overlap holds in every layout.

`cycles.py` runs every program without address space randomization (`setarch -R`). With randomization, a process lands at addresses of its own, and now and then a run took 5 to 20% longer from start to end with nothing else changed: in 30 runs each of two programs, 2 and 7 did, and two measurements in one layout differed by up to 12.6 cycles. Without randomization, no run did, and the spread of the same two programs fell from 7.7 and 10.4 cycles to 0.8 and 1.3. Each process then lands at the same addresses, and the layouts alone decide where the code is.

Build and machine:
- Clang 22.1.8 with libc++, from the `llvm` module (hermetic-llvm 0.8.26), with the module's glibc 2.28 headers and stubs. No compiler, header or library of the host takes part.
- `-O2`, with the toolchain's `-fPIC`, `-fstack-protector` and `-fno-omit-frame-pointer`.
- Bazel 9.1.1.
- Intel Core i7-10700 (Comet Lake), Linux 6.8, frequency governor `powersave`.

## Results

Cycles per call: mean over four layouts, with the lowest and the highest layout in brackets. The last two columns compare the inlined pipeline with the monadic chain and with the baseline. "Undecided" means their ranges overlap.

Without result work:

| Outcome             | Baseline         | Monadic chain    | Pipeline         | Error handlers out of line | Pipeline without `ALWAYS_INLINE` | Pipeline against monadic chain | Pipeline against baseline |
| ------------------- | ---------------- | ---------------- | ---------------- | ---------------- | ---------------- | ----------------------------------------- | ------------------------------------------ |
| `accepted`          | 47.8 [47.2–48.3] | 51.4 [50.8–52.0] | 47.0 [46.7–47.3] | 49.9 [49.8–50.1] | 69.0 [68.7–69.6] | pipeline faster by 4.4                    | undecided (pipeline 0.8 lower on average)  |
| `truncated`         | 13.2 [13.1–13.2] | 22.2 [22.1–22.2] | 13.1 [13.0–13.2] | 20.2 [20.1–20.3] | 18.1 [18.0–18.1] | pipeline faster by 9.1                    | undecided (pipeline 0.1 lower on average)  |
| `bad_version`       | 13.4 [13.1–14.1] | 22.4 [22.1–22.5] | 13.3 [13.1–14.1] | 20.2 [20.1–20.2] | 18.3 [18.1–18.5] | pipeline faster by 9.1                    | undecided (pipeline 0.1 lower on average)  |
| `malformed`         | 13.4 [13.1–14.1] | 22.3 [22.2–22.5] | 13.4 [13.1–14.1] | 21.3 [21.2–21.4] | 18.2 [18.1–18.5] | pipeline faster by 8.9                    | undecided (equal means)                    |
| `unknown_symbol`    | 23.2 [23.1–23.3] | 34.4 [34.2–34.5] | 23.5 [23.1–24.5] | 26.9 [26.7–27.2] | 36.7 [36.5–36.9] | pipeline faster by 10.9                   | undecided (pipeline 0.3 higher on average) |
| `off_tick_repaired` | 54.3 [53.3–54.9] | 58.5 [57.0–60.5] | 56.9 [54.3–59.7] | 58.2 [56.6–60.2] | 76.6 [74.4–79.1] | undecided (pipeline 1.6 lower on average) | undecided (pipeline 2.6 higher on average) |
| `bad_lot_size`      | 36.2 [35.5–37.1] | 43.7 [43.0–44.8] | 35.3 [34.6–35.9] | 39.9 [39.8–40.0] | 57.6 [56.7–58.8] | pipeline faster by 8.4                    | undecided (pipeline 0.9 lower on average)  |
| `risk_breach`       | 41.8 [41.5–42.0] | 50.2 [49.2–51.2] | 41.5 [41.1–41.9] | 42.9 [42.6–43.4] | 62.7 [61.5–64.4] | pipeline faster by 8.7                    | undecided (pipeline 0.3 lower on average)  |

With 25 rounds of result work (the `_result_work` programs):

| Outcome             | Baseline         | Monadic chain       | Pipeline         | Error handlers out of line | Pipeline without `ALWAYS_INLINE` | Pipeline against monadic chain | Pipeline against baseline |
| ------------------- | ---------------- | ------------------- | ---------------- | ---------------- | ------------------- | --------------------------- | ----------------------------------------- |
| `accepted`          | 85.0 [84.2–86.5] | 94.2 [94.0–94.3]    | 79.1 [78.7–79.6] | 86.1 [85.8–87.0] | 111.8 [111.5–112.2] | pipeline faster by 15.1     | pipeline faster by 5.9                    |
| `truncated`         | 48.2 [48.1–48.3] | 53.0 [52.6–53.1]    | 48.2 [48.0–48.4] | 51.7 [51.4–52.2] | 51.3 [51.0–51.5]    | pipeline faster by 4.8      | undecided (equal means)                   |
| `bad_version`       | 48.3 [48.2–48.6] | 52.9 [52.7–53.5]    | 49.1 [48.9–49.7] | 52.0 [51.7–52.5] | 51.6 [51.2–52.3]    | pipeline faster by 3.8      | baseline faster by 0.8                    |
| `malformed`         | 49.7 [49.5–50.0] | 53.6 [53.4–54.0]    | 49.5 [49.4–49.5] | 52.9 [52.7–53.2] | 52.6 [52.4–52.9]    | pipeline faster by 4.1      | undecided (pipeline 0.2 lower on average) |
| `unknown_symbol`    | 63.2 [62.9–63.5] | 62.6 [62.3–63.2]    | 70.5 [70.3–70.7] | 67.2 [67.0–67.5] | 81.0 [80.6–81.8]    | monadic chain faster by 7.9 | baseline faster by 7.3                    |
| `off_tick_repaired` | 92.9 [92.1–94.2] | 103.3 [102.9–103.6] | 92.3 [91.3–93.5] | 97.0 [96.1–97.7] | 113.4 [112.7–114.6] | pipeline faster by 11.0     | undecided (pipeline 0.6 lower on average) |
| `bad_lot_size`      | 81.4 [80.1–84.0] | 82.8 [82.3–83.1]    | 86.9 [86.7–87.2] | 82.6 [82.2–83.3] | 106.5 [106.3–106.7] | monadic chain faster by 4.1 | baseline faster by 5.5                    |
| `risk_breach`       | 83.3 [82.1–85.2] | 86.0 [85.8–86.2]    | 76.5 [76.2–76.8] | 77.9 [77.6–78.0] | 93.5 [92.8–94.7]    | pipeline faster by 9.5      | pipeline faster by 6.8                    |

The 0.8 cycles on `bad_version` rest on ranges that lie 0.3 cycles apart.

Instructions per call do not depend on the layout:

| Outcome             | Baseline  | Monadic chain | Pipeline | Error handlers out of line | Pipeline without `ALWAYS_INLINE` |
| ------------------- | --------- | --------- | --------- | --------- | --------- |
| `accepted`          | 131 / 232 | 149 / 250 | 132 / 235 | 146 / 248 | 213 / 319 |
| `truncated`         | 41 / 145  | 65 / 166  | 41 / 146  | 59 / 161  | 54 / 161  |
| `bad_version`       | 45 / 148  | 68 / 169  | 45 / 149  | 62 / 164  | 58 / 164  |
| `malformed`         | 47 / 151  | 70 / 171  | 47 / 153  | 66 / 168  | 60 / 167  |
| `unknown_symbol`    | 80 / 185  | 106 / 207 | 80 / 182  | 96 / 198  | 124 / 229 |
| `off_tick_repaired` | 145 / 246 | 163 / 264 | 148 / 251 | 162 / 264 | 224 / 330 |
| `bad_lot_size`      | 103 / 208 | 133 / 234 | 103 / 210 | 121 / 226 | 181 / 291 |
| `risk_breach`       | 114 / 220 | 149 / 250 | 115 / 218 | 133 / 235 | 196 / 302 |

Each cell gives the count without result work, then with it.

Without result work, the inlined pipeline executes the same instructions as the baseline on five outcomes, and 1 to 3 more on the other three; the two execute the fewest of the five formulations. With result work, the pipeline executes 3 fewer to 5 more than the baseline, and the cycles no longer follow the counts: on `unknown_symbol` the pipeline executes 3 fewer instructions and takes 7.3 more cycles, on the accepted order 3 more and 5.9 fewer. The next section explains both.

The pipeline without `ALWAYS_INLINE` leaves the outermost composition step and the stages `resolve_instrument` and `validate_quantity` out of line, each with the stages that follow it up to the next. A message that gets past stage 2 pays for two or three more calls than in the inlined pipeline, and 13.2 to 22.3 more cycles without result work (10.5 to 32.7 with it). On the three header and body rejections, it pays for one more call, and 4.8 to 5.0 more cycles (2.5 to 3.1).

The pipeline with the error handlers out of line is not faster than the inlined pipeline on the expected path. Its error exits call the sink's out-of-line overloads, and setting up those calls adds 13 to 19 instructions to every path. Without result work, it is slower on every outcome in every layout but the repaired price. With result work, the accepted order takes 7.0 more cycles, and `unknown_symbol` and `bad_lot_size` take 3.3 and 4.3 fewer.

## The inlined pipeline against the baseline

Without result work, the inlined pipeline is the baseline up to the price check. Its entry point and the baseline's compile to the same instructions in the same order, apart from which registers hold which values. Clang inlines the composition machinery, the stages and the sink, and no trace of the pipeline is left in the code. Then the two part. In the baseline, a price off the tick is rounded and both paths join before the lot check. In the pipeline, `validate_price` passes an off-tick price to `round_to_tick` with a rejection tag, and `round_to_tick` calls its continuation from two overloads, one for a price on the tick and one for a repaired price. Clang inlines the rest of the path into both, so the pipeline's code holds the lot check, the risk check, the identifier and the write twice. On the repaired path, it keeps the repair's remainder on the stack and subtracts it only after the risk check, 3 instructions more than the baseline; on the path of a price on the tick, a register copy adds one instruction to the accepted order and `risk_breach`. What a call costs on either path is the work itself: the benchmark loop, one call to each collaborator the path reaches, the two 64-bit divisions of the tick and lot checks, and the stack protector. No change to the pipeline can make this path faster. Only a change to that work can, and it would speed up every formulation alike.

With result work, the two compile differently in one more way. The log functions are no longer inlined, and they take their arguments by reference. The baseline's log takes one failure struct (`rejected(const auto &failure)`), while the pipeline's sink passes the tag and each value separately (`rejected(const auto &failure, const auto &...payload)`). To pass references to the version and the quantity, the pipeline stores both to the stack on its expected path, before any stage has decided to reject.

The instruction counts do not explain the cycles. On `unknown_symbol`, the pipeline executes 3 fewer instructions than the baseline and issues 3 fewer micro-operations, and it still takes 7 more cycles. A second run, with the same method and two more `perf` events, finds the difference in `resource_stalls.any`, the cycles in which the core could not issue because a buffer of its out-of-order engine was full. With 25 rounds, mean over four layouts:

| Outcome | Formulation | Cycles | Micro-operations issued | Stall cycles |
| --- | --- | --- | --- | --- |
| `accepted` | baseline | 85.1 | 258.3 | 15.4 |
| | monadic chain | 94.9 | 275.7 | 18.6 |
| | pipeline | 79.7 | 261.3 | 11.3 |
| `unknown_symbol` | baseline | 63.7 | 188.9 | 13.4 |
| | monadic chain | 63.1 | 213.2 | 6.6 |
| | pipeline | 70.9 | 186.0 | 19.6 |
| `off_tick_repaired` | baseline | 93.6 | 281.8 | 16.4 |
| | monadic chain | 104.2 | 299.5 | 20.0 |
| | pipeline | 93.2 | 287.1 | 16.1 |
| `bad_lot_size` | baseline | 81.7 | 230.5 | 17.8 |
| | monadic chain | 83.6 | 258.7 | 13.4 |
| | pipeline | 87.5 | 233.0 | 23.0 |
| `risk_breach` | baseline | 83.1 | 244.0 | 17.2 |
| | monadic chain | 86.6 | 275.5 | 12.2 |
| | pipeline | 77.1 | 242.1 | 12.9 |

The cycles of this run lie within 0.9 cycles of the table's. On the three header and body rejections, the three formulations stall 7.9 to 9.4 cycles each.

On `unknown_symbol` and `bad_lot_size`, the pipeline stalls 6.2 and 5.2 cycles more than the baseline, which covers most of its 7.2 and 5.8 extra cycles. On the accepted order and `risk_breach`, it stalls 4.1 and 4.3 cycles less, most of its 5.4 and 6.0 fewer cycles. On the repaired price, the two stall alike and tie. The monadic chain issues 17 to 32 more micro-operations than the baseline, but on `unknown_symbol` and `bad_lot_size` it stalls the least of the three, and that is why it ties the baseline there and beats the pipeline.

The stalls follow from the shape of the work. Its chain of about 75 cycles is longer than a whole call on `unknown_symbol` (63 to 71 cycles), so the core must start the next call before the previous chain has finished, and it holds the waiting micro-operations in its buffers. How often the buffers fill then depends on the order and placement of the instructions around the chain, not on how many there are.

With 8 rounds, the chain is about 24 cycles long. The same second run, with `-DRESULT_WORK=8` passed to the files of the programs without result work, measured at most 3.1 stall cycles per call in any of the three formulations, and the cycles follow the instruction counts:

| Outcome | Baseline | Monadic chain | Pipeline |
| --- | --- | --- | --- |
| `accepted` | 52.6 [51.9–52.8] (169) | 57.8 [56.5–58.8] (175) | 55.9 [55.6–56.3] (183) |
| `truncated` | 19.2 [19.1–19.3] (71) | 27.7 [27.5–27.9] (94) | 21.4 [21.2–21.6] (80) |
| `bad_version` | 20.1 [20.1–20.3] (75) | 26.9 [26.7–27.2] (97) | 22.4 [22.2–22.7] (84) |
| `malformed` | 20.3 [20.2–20.6] (77) | 26.9 [26.4–27.2] (99) | 22.5 [22.3–22.7] (86) |
| `unknown_symbol` | 29.2 [29.1–29.3] (110) | 37.1 [36.8–37.8] (135) | 32.3 [32.3–32.4] (121) |
| `off_tick_repaired` | 63.6 [62.0–65.5] (183) | 67.3 [65.9–69.3] (189) | 64.9 [63.6–65.9] (197) |
| `bad_lot_size` | 44.1 [43.2–44.9] (134) | 53.1 [51.5–54.2] (163) | 47.4 [47.1–47.6] (154) |
| `risk_breach` | 48.6 [48.2–49.0] (156) | 57.0 [55.6–58.0] (177) | 48.7 [48.4–49.0] (164) |

Each cell gives the cycles per call, the lowest and the highest layout, and the instructions per call.

With 8 rounds, clang inlines the work into every handler except the baseline's `session::write` and its log's `risk_breach` overload, and the pipeline's log for `bad_lot_size` and `breach`. The instruction counts change with it. The baseline is the fastest formulation or tied with the fastest on every outcome. The pipeline executes 8 to 20 more instructions than the baseline; it is 2.2 to 3.3 cycles slower on six outcomes and ties it on the repaired price and `risk_breach`. As without result work, it is faster than the monadic chain on seven outcomes and ties it on the repaired price.

## Limits of these results

- **Compiler.** Only clang 22.1.8 was measured. `include/pipes/core/language.hpp` notes that GCC flattens the chain without the annotations. Nobody has measured that: GCC 14 is not installed, and GCC 13 lacks deducing `this`.
- **Machine.** All results come from one Skylake-derived core. Other cores weigh code placement and hyper-threading differently.
- **Collaborators.** The collaborators are dummies. A real symbol table, position book and session cost far more than the chain does, so these results show the cost of the chain plus one opaque call per collaborator.
- **Result work.** The work is a single dependency chain, and its length changes both what clang inlines and how often the core's buffers fill. The results with work describe this work, not the work of a real handler.
- **Branch prediction.** Each benchmark repeats one message, so the branch predictor predicts every branch. A mixed stream of outcomes would add misprediction costs, and that has not been measured.
- **Untested option.** `cycles.py --avoid-branch-boundaries` builds every layout with `-mbranches-within-32B-boundaries`, but it has not been run.

## Reproducing

From the repository root, with `perf` installed and `perf_event_paranoid` at most 2:

```sh
python3 -B examples/order_gateway/benchmarks/cycles.py                 # without result work
python3 -B examples/order_gateway/benchmarks/cycles.py --result-work   # with 25 rounds of result work
```

Each command measures the five programs of the tables side by side (`--programs` picks others), and takes about 10 minutes on a quiet machine, longer when the script has to repeat many runs. `RESULT_WORK` in `examples/order_gateway/benchmarks/BUILD.bazel` sets the number of rounds. `--layouts` and `--runs` set how many layouts and measurements per layout the script takes.

`cycles.py` counts cycles and instructions, and reports the clock the calls ran at, from the difference in `task-clock`. The stall counts and the 8-round results came from a one-off script that used the same method with the events `uops_issued.any` and `resource_stalls.any` added, and it is not in the repository.

The programs time nothing themselves. `bazel run -c opt //examples/order_gateway/benchmarks:pipeline -- accepted 1000000` runs one formulation on one outcome, and checks that the outcome's message takes the path it is named for.

The files involved, in `examples/order_gateway/` unless the path says otherwise:
- `src/imperative/`, `src/monadic/` and `src/piped/order_path.hpp`: the formulations, and `src/domain/`: the data, the wire formats and the failure types they share.
- `benchmarks/imperative.cpp`, `monadic_chain.cpp`, `pipeline.cpp` and `pipeline_error_handlers_out_of_line.cpp`: one program per formulation, each with its entry point, its table of outcomes, the loop and the `LAYOUT_SHIFT` padding.
- `benchmarks/opaque_collaborators.hpp` and `opaque_collaborators.cpp`: the dummy collaborators, and the result work in line in the session and the log.
- `benchmarks/BUILD.bazel`: each program, with and without `ALWAYS_INLINE`, and with and without result work.
- `include/pipes/` at the repository root: the library, with `ALWAYS_INLINE` in `core/language.hpp`.
- `benchmarks/cycles.py`: the measurement.
- `MODULE.bazel`: the toolchain, and Google Benchmark for `DoNotOptimize`.

## Raw output

```
//examples/order_gateway/benchmarks: cycles per call, mean over 4 code layouts [lowest - highest layout] (instructions per call)
core 3; 2 measurements per benchmark and layout, which differed by at most 1.2 cycles; 201 of 841 runs were repeated because CPU 11 was busy or polling
clock while measuring: median 4.58 GHz, lowest 4.53, highest 4.70

                                    imperative                 monadic_chain                     pipeline   pipeline_error_handlers_out_of_line          pipeline_no_inline
accepted                47.8 [47.2-48.3] (131)        51.4 [50.8-52.0] (149)       47.0 [46.7-47.3] (132)                49.9 [49.8-50.1] (146)      69.0 [68.7-69.6] (213)
truncated                13.2 [13.1-13.2] (41)         22.2 [22.1-22.2] (65)        13.1 [13.0-13.2] (41)                 20.2 [20.1-20.3] (59)       18.1 [18.0-18.1] (54)
bad_version              13.4 [13.1-14.1] (45)         22.4 [22.1-22.5] (68)        13.3 [13.1-14.1] (45)                 20.2 [20.1-20.2] (62)       18.3 [18.1-18.5] (58)
malformed                13.4 [13.1-14.1] (47)         22.3 [22.2-22.5] (70)        13.4 [13.1-14.1] (47)                 21.3 [21.2-21.4] (66)       18.2 [18.1-18.5] (60)
unknown_symbol           23.2 [23.1-23.3] (80)        34.4 [34.2-34.5] (106)        23.5 [23.1-24.5] (80)                 26.9 [26.7-27.2] (96)      36.7 [36.5-36.9] (124)
off_tick_repaired       54.3 [53.3-54.9] (145)        58.5 [57.0-60.5] (163)       56.9 [54.3-59.7] (148)                58.2 [56.6-60.2] (162)      76.6 [74.4-79.1] (224)
bad_lot_size            36.2 [35.5-37.1] (103)        43.7 [43.0-44.8] (133)       35.3 [34.6-35.9] (103)                39.9 [39.8-40.0] (121)      57.6 [56.7-58.8] (181)
risk_breach             41.8 [41.5-42.0] (114)        50.2 [49.2-51.2] (149)       41.5 [41.1-41.9] (115)                42.9 [42.6-43.4] (133)      62.7 [61.5-64.4] (196)
within one layout      differed by at most 0.9       differed by at most 0.8      differed by at most 0.7               differed by at most 0.9     differed by at most 1.2
```

```
//examples/order_gateway/benchmarks: cycles per call, mean over 4 code layouts [lowest - highest layout] (instructions per call)
core 3; 2 measurements per benchmark and layout, which differed by at most 2.2 cycles; 174 of 814 runs were repeated because CPU 11 was busy or polling
clock while measuring: median 4.62 GHz, lowest 4.55, highest 4.70

                         imperative_result_work        monadic_chain_result_work          pipeline_result_work  pipeline_error_handlers_out_of_line_result_work      pipeline_no_inline_result_work
accepted                 85.0 [84.2-86.5] (232)           94.2 [94.0-94.3] (250)        79.1 [78.7-79.6] (235)                           86.1 [85.8-87.0] (248)           111.8 [111.5-112.2] (319)
truncated                48.2 [48.1-48.3] (145)           53.0 [52.6-53.1] (166)        48.2 [48.0-48.4] (146)                           51.7 [51.4-52.2] (161)              51.3 [51.0-51.5] (161)
bad_version              48.3 [48.2-48.6] (148)           52.9 [52.7-53.5] (169)        49.1 [48.9-49.7] (149)                           52.0 [51.7-52.5] (164)              51.6 [51.2-52.3] (164)
malformed                49.7 [49.5-50.0] (151)           53.6 [53.4-54.0] (171)        49.5 [49.4-49.5] (153)                           52.9 [52.7-53.2] (168)              52.6 [52.4-52.9] (167)
unknown_symbol           63.2 [62.9-63.5] (185)           62.6 [62.3-63.2] (207)        70.5 [70.3-70.7] (182)                           67.2 [67.0-67.5] (198)              81.0 [80.6-81.8] (229)
off_tick_repaired        92.9 [92.1-94.2] (246)        103.3 [102.9-103.6] (264)        92.3 [91.3-93.5] (251)                           97.0 [96.1-97.7] (264)           113.4 [112.7-114.6] (330)
bad_lot_size             81.4 [80.1-84.0] (208)           82.8 [82.3-83.1] (234)        86.9 [86.7-87.2] (210)                           82.6 [82.2-83.3] (226)           106.5 [106.3-106.7] (291)
risk_breach              83.3 [82.1-85.2] (220)           86.0 [85.8-86.2] (250)        76.5 [76.2-76.8] (218)                           77.9 [77.6-78.0] (235)              93.5 [92.8-94.7] (302)
within one layout       differed by at most 1.8          differed by at most 1.9       differed by at most 2.2                          differed by at most 1.2             differed by at most 1.9
```
