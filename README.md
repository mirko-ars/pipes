# pipes

A C++23 library for composing continuation-passing *pipes*: function objects that pass their results to a continuation instead of returning them, composed into pipelines for performance-critical code. The repository holds:
- the library, in four layers (`core`, `elementary`, `error`, `structural`);
- tests for every header;
- examples: one small program per pipe, a tour of the core, and an order gateway written three ways, with benchmarks that compare its pipeline of pipes with its monadic `std::expected` chain and its hand-written imperative code.

## Building

The project is a Bazel module. Install [bazelisk](https://github.com/bazelbuild/bazelisk); it reads `.bazelversion` and fetches Bazel itself.

```sh
bazel test //...                                    # every test
bazel run //examples/tour:foundations               # pipes, composition, pipelines
bazel run //examples/order_gateway/src:main         # one order path, three formulations
bazel run //examples/pipes:elementary_select        # one pipe on its own; any <layer>_<pipe> name
bazel run -c opt //examples/order_gateway/benchmarks:pipeline -- accepted 1000000   # one benchmark, one outcome
```

The build is hermetic: no compiler, header or library of the host takes part in it. The library relies on both deducing `this` and `std::expected`, so `MODULE.bazel` takes clang 22.1.8 from the `llvm` module ([hermetic-llvm](https://github.com/hermeticbuild/hermetic-llvm)), as prime does. The module supplies the compiler, libc++ and the glibc 2.28 headers and stubs as declared inputs. Binaries run on any Linux with glibc 2.28 or later. `.bazelrc` sets `BAZEL_DO_NOT_DETECT_CPP_TOOLCHAIN=1`, so a build fails rather than fall back to a compiler it finds on the host. The first build downloads the toolchain, and later builds reuse it. Catch2 and Google Benchmark come from the Bazel Central Registry.

Everything compiles with `-std=c++23 -Wall -Wextra -Wpedantic -Werror`. Bazel does not create its `bazel-*` convenience symlinks here, so the source tree holds sources only.

## Formatting

The C++ code takes prime's `.clang-format`, with include groups of its own: the standard library, then other libraries, then `<pipes/...>`, then local includes.

```sh
bazel run //tools/cpp:clang_format          # format every C++ file
bazel run //tools/cpp:clang_format.check    # check only
git config core.hooksPath githooks          # format the staged files on every commit
```

Both targets run the `llvm` module's clang-format, the same release as the compiler. Editors can use `tools/cpp/clang-format.sh`. The definitions of `RETURNS` are kept out of formatting, which would otherwise turn their `-> decltype(expr)` into `->decltype(expr)`.

## Layout

```
include/pipes/
  core/         language.hpp (FWD, RETURNS), bind.hpp, composition.hpp, pack.hpp, pipeline.hpp
  elementary/   identity, constant, construct, select, conditional, ctconditional, as_pipe, debug
  error/        rejection.hpp
  structural/   producer, fork_join
  core.hpp, elementary.hpp, error.hpp, structural.hpp, pipes.hpp     umbrella headers
tests/            one test per header, in the same four directories
examples/         small programs that use the library
  pipes/          one program per pipe, in core/, elementary/, error/ and structural/ as in include/pipes/
  tour/           a guided tour of the core
  order_gateway/  one order path written imperatively, monadically and with pipes
    src/                            the code of the order gateway, and main.cpp, which runs
                                    all three formulations side by side
      domain/                       what the formulations share: data, input and output formats,
                                    collaborators, failure types
      imperative/, monadic/, piped/ one formulation each, as order_path.hpp
    benchmarks/                     the formulations timed against each other, with the report
  experiments/    self-contained files for Compiler Explorer, not built by Bazel
```

The four directories are also the dependency order. `core` depends on nothing, and `elementary`, `error` and `structural` depend on `core` but not on each other. `BUILD.bazel` declares one target per layer (`//:core`, `//:elementary`, `//:error`, `//:structural`) and `//:pipes` for all four. An include across layers that is not declared fails to build.

The library lives in `namespace pipes`. `FWD` and `RETURNS` are macros, so they stay global.

### Tour and order gateway

| Target | Contents |
| --- | --- |
| `//examples/tour:foundations` | A pipe, composition, pipelines, and compositions with alternative paths, each example printing its result after the call it shows |
| `//examples/order_gateway/src:main` | One order path of nine stages, written imperatively, monadically with `std::expected`, and with pipes, each stage inheriting `forwards_rejections`. Every formulation includes stage 5, which rounds an off-tick price to the nearest tick. Each message is run through every formulation, and the results are printed side by side. |

### One example per pipe

`examples/pipes/` holds one small program for each pipe, in `core/`, `elementary/`, `error/` and `structural/` as in `include/pipes/`. Helpers that are not pipes, such as `bind_first`, `bind_front`, `bind_continuation`, `producer`, `error_tag` and the `rejection` concept, have none of their own. Each file is named after its pipe, shows only how that pipe is used, and is one target, `//examples/pipes:<layer>_<pipe>`:

| Layer | Pipes |
| --- | --- |
| `core` | `compose`, `pipeline` |
| `elementary` | `identity`, `constant`, `construct`, `decompose`, `select`, `drop_first`, `take_first`, `drop_all`, `reverse`, `conditional`, `as_pipe`, `debug`, `debug_both`, `trace` |
| `error` | `forwards_rejections` |
| `structural` | `fork_join` |

### Benchmarks

`examples/order_gateway/benchmarks/REPORT.md` gives the method and the latest results.

`examples/order_gateway/benchmarks/` times the complete order path of the order gateway in four formulations. Each is a program of its own, built from one self-contained file named after it, whose `handle` runs one of the gateway's formulations (`src/imperative/`, `src/monadic/`, `src/piped/`) against the opaque collaborators of `opaque_collaborators.hpp`. The gateway's formulations are templates on their collaborators for this reason: `src/main.cpp` runs them with the collaborators of `src/domain/collaborators.hpp`, and the benchmarks with the opaque ones:

| Target | File | Formulation |
| --- | --- | --- |
| `:imperative` | `imperative.cpp` | the baseline: the tests the problem requires and nothing else |
| `:monadic_chain` | `monadic_chain.cpp` | `std::expected` and `and_then` |
| `:pipeline` | `pipeline.cpp` | pipes |
| `:pipeline_error_handlers_out_of_line` | `pipeline_error_handlers_out_of_line.cpp` | pipes, with the sink's three error overloads marked `noinline`; the repair in `round_to_tick` stays in line |

`examples/order_gateway/benchmarks/BUILD.bazel` builds each program in several variants, and compiles every file of one program with the same defines. `:<name>` uses the library with its `ALWAYS_INLINE` (`always_inline` and `flatten`) on, its default. `:<name>_no_inline` builds the same files with `-DPIPES_ALWAYS_INLINE=0`, the library without annotations. `pipeline_error_handlers_out_of_line` measures the library inlined, so it has no `_no_inline` build. The baseline and the monadic chain do not use the library, so they are the same in both builds. Each of these is built again as `:<name>_result_work`, in which the session and the log do 25 rounds of constant work with each result (`RESULT_WORK`, in `opaque_collaborators.hpp`) before their out-of-line call, standing in for the work a real handler does.

A program takes the name of an outcome and a number of iterations, builds that outcome's message, and hands it to the formulation once per iteration:

```sh
bazel run -c opt //examples/order_gateway/benchmarks:monadic_chain -- risk_breach 1000000
```

There is one message per outcome, and each file holds its own table of them: accepted, each failure in the order of the stage that detects it, and the off-tick price that stage 5 repairs. The collaborators do no real work. `opaque_collaborators.cpp` defines them in a translation unit of their own, and the build has no link-time optimization, so no formulation can inline them or see what they do, and the cost measured is the chain itself plus one call to each collaborator that the path reaches.

Build them with `-c opt`. Without it, the code is compiled unoptimized and the numbers mean nothing.

Times move with the clock frequency, and a frequency governor such as `powersave` changes the clock from one benchmark to the next. On such a machine the same benchmark has measured anywhere between 11 and 15 ns, which is more than the differences between the formulations. The programs therefore time nothing themselves, and `examples/order_gateway/benchmarks/cycles.py` counts core cycles instead, which do not depend on the clock. It runs each program for each outcome under `perf` in a process of its own, pinned to one core, once for 10 million iterations and once for 50 million, and reports cycles and instructions per call from the difference. By default it measures five programs side by side: the four formulations with the library inlined, and `pipeline_no_inline`. It also reports the clock the calls ran at, from the same difference in `task-clock`, as a check:

```sh
python3 examples/order_gateway/benchmarks/cycles.py                                     # needs perf, with perf_event_paranoid at most 2
python3 examples/order_gateway/benchmarks/cycles.py --result-work                       # the _result_work builds
python3 examples/order_gateway/benchmarks/cycles.py --programs imperative imperative_no_inline   # any programs of the package
```

The core shares its execution units with its hyper-thread sibling. Whatever runs on the sibling makes every call slower, by about half on an i7-10700, and so does a sibling waiting in the `POLL` idle state, which the kernel counts as idle. The script reads the sibling's busy time from `/proc/stat` and its polling time from `cpuidle`, and repeats any run during which the sibling was busy or polling for more than 5% of the time. With that check, two measurements of the same binary agree to within a cycle or two.

Where the code lands in memory also changes its cost: moving every function by 16 bytes, with no instruction changed, has moved single benchmarks by up to 6 cycles, more than some of the differences between formulations. The script therefore builds the programs in four layouts. `LAYOUT_SHIFT`, in each benchmark's file, places 0, 16, 32 or 48 bytes of padding ahead of all of its functions. Each cell of the report is the mean over the layouts, followed by the lowest and the highest layout in brackets. A difference between two formulations whose brackets do not overlap does not depend on the layout. The script runs every program without address space randomization (`setarch -R`): with it, each process lands at addresses of its own, and now and then a whole run of the same program took 5 to 20% longer. `--layouts` and `--runs` change how many layouts and measurements are taken. `--avoid-branch-boundaries` builds every layout with `-mbranches-within-32B-boundaries`, which keeps branches from ending on a 32-byte boundary, where Skylake-derived cores lose time. A full run takes 20 to 30 minutes.

The flags are those of the fetched toolchain (`-O2`, plus `-fPIC`, `-fstack-protector` and `-fno-omit-frame-pointer`), and the compiler is clang 22 only. GCC inlines differently: see the note on `ALWAYS_INLINE` in `include/pipes/core/language.hpp`.

## Notes

1. Every call operator that can run at compile time is `constexpr`, so that tests can check composition with `STATIC_REQUIRE`. The exceptions are `debug`, `debug_both` and `trace`, which write output or read a clock.
2. `compose` and `pipeline` are neutral about ownership: a stage given as an lvalue is held by reference, and one given as an rvalue is held by value (`pipes::pipeline{first, second, return_result{}}` is a `pipeline<compose<add_one &, square &>, return_result>`). To give the composition its own copy of an lvalue, pass `std::move(stage)` or a copy. `compose` takes at least two pipes, and `pipeline` at least one pipe and a sink.
3. `trace` takes its clock as a second template parameter, which defaults to `std::chrono::steady_clock`, so that tests can substitute a clock they control.
4. The build disables `-Wmissing-braces`. `compose` and `pipeline` are aggregates with base classes, and initializing them relies on brace elision.
5. `bind_continuation` is an alias of `bind_first`, declared in `bind.hpp`. A diagnostic names `bind_first<Pipe, Function>`.
6. A stage that derives from `forwards_rejections` and has members is an aggregate with an empty base, so its first initializer belongs to the base: write `resolve_instrument{{}, symbols}`, not `resolve_instrument{symbols}`, which clang and GCC reject. Rejection tags carry no members and are written `truncated{}`.
7. The tests, examples and benchmarks qualify every name of the library (`pipes::pipeline`, `pipes::forwards_rejections`) and never write `using namespace pipes`. For `select` this is necessary: `<sys/select.h>` declares a function `::select`, and the standard library may include it, so an unqualified `select` after `using namespace pipes` is ambiguous.
8. `decompose` passes the elements of a tuple-like value (`std::tuple`, `std::pair`, `std::array`) to its continuation. It undoes `construct<T>` only when `T` is tuple-like; it does not take an aggregate apart. It calls the continuation with `std::get<I>` over an index sequence instead of through `std::apply`, whose deduced return type turns an invalid call into a hard error; so, like every other pipe, it drops out of overload resolution when the call is invalid, and it is `noexcept` exactly when the call is.
9. The call operators of the composition machinery (`bind_first`, and with it `bind_continuation` and `pipeline`; `bind_front`; `compose_two`, and with it `compose`), of the elementary pipes, of `forwards_rejections`, and of `fork_join` and its parts (`producer_one` and with it `producer`, `join_produced`, `fork_join_two`) carry `ALWAYS_INLINE`, which is `[[gnu::always_inline, gnu::flatten]]`. A pipeline then compiles to its stages and its sink, with nothing of the composition left between them, and clang no longer stops inlining part-way down a long chain. `debug`, `debug_both` and `trace` do not carry it. Build with `-DPIPES_ALWAYS_INLINE=0` to leave inlining to the compiler. A function marked `noinline`, such as an error handler kept off the expected path, stays a call.
10. `debug` and `debug_both` write with `std::print` to the destination they are given: `pipes::debug{stderr}` writes to a `std::FILE *`, `pipes::debug{log}` to a `std::ostream`, held by reference. They print with `{}`: a `double` is printed exactly (`30405.374999999996`), a stream's flags have no effect, and a value `std::format` cannot format, such as a rejection tag, is printed as `<?>`. `debug`, `debug_both` and `trace` return what their continuation returns, a reference or `void` included (`debug_both` then writes `<- void`), and drop out of overload resolution when the continuation does not accept the arguments.
11. `fork_join` takes at least two branches, and returns what its first branch returns. The continuation's answer travels back through the branches from the last to the first, so when every branch passes the answer on unchanged, the fork-join returns the continuation's answer, a reference or `void` included. When branches transform the answer, their order shows in the result. Its branches receive the arguments as const lvalues, because each argument has several readers, so a branch that takes a move-only argument by value or a mutable reference is not viable. It is a composition of joins (`join_producers` of `join_produced`) over the branches with their inputs fixed (`producer`), so it stores nothing, and a branch that calls its continuation several times runs the rest of the chain each time. A rejection from the first branch leads the joined arguments, and a stage after the fork-join that inherits `forwards_rejections` passes it on; a rejection from a later branch follows the earlier branches' outputs, and nothing recognizes it.
12. `bind_front` fixes the first arguments of a function, and `producer` all the inputs of a pipe, which leaves a pipe that takes its continuation alone. They nest `bind_first` and `producer_one`, one per fixed argument, and with none fixed, hold the function or pipe as a member: it may be a reference, which a base class may not. They hold each argument as `compose` holds a stage: an lvalue by reference, an rvalue by value. `std::bind_front` would store decayed copies.
