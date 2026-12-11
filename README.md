# pipes

A C++23 library for composing continuation-passing *pipes*: function objects that pass their results to a continuation instead of returning them, composed into pipelines for performance-critical code. The repository holds:
- the library, in three layers (`core`, `elementary`, `error`);
- tests for every header;
- examples: one small program per pipe, a tour of the core, and an order gateway written three ways, with benchmarks that compare its pipeline of pipes with its monadic `std::expected` chain and its hand-written imperative code.

## Building

The project is a Bazel module. Install [bazelisk](https://github.com/bazelbuild/bazelisk); it reads `.bazelversion` and fetches Bazel itself.

```sh
bazel test //...                                    # every test
bazel run //examples/tour:foundations               # pipes, composition, pipelines
bazel run //examples/order_gateway/src:main         # one order path, three formulations
bazel run //examples/pipes:elementary_select        # one pipe on its own; any core_ or elementary_ name
bazel run -c opt //examples/order_gateway/benchmarks:order_path   # monadic chain against pipes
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
  core.hpp, elementary.hpp, error.hpp, pipes.hpp     umbrella headers
tests/            one test per header, in the same three directories
examples/         small programs that use the library
  pipes/          one program per pipe, in core/, elementary/ and error/ as in include/pipes/
  tour/           a guided tour of the core
  order_gateway/  one order path written imperatively, monadically and with pipes
    src/                            the code of the order gateway: scenarios.hpp, and main.cpp,
                                    which runs all three formulations side by side
      domain/                       what the formulations share: data, input and output formats,
                                    collaborators, failure types
      imperative/, monadic/, piped/ one formulation each, as order_path.hpp
    tests/                          every test of the order gateway
    benchmarks/                     the formulations timed against each other, with the report
  experiments/    self-contained files for Compiler Explorer, not built by Bazel
```

The three directories are also the dependency order. `core` depends on nothing, and `elementary` and `error` depend on `core` but not on each other. `BUILD.bazel` declares one target per layer (`//:core`, `//:elementary`, `//:error`) and `//:pipes` for all three. An include across layers that is not declared fails to build.

The library lives in `namespace pipes`. `FWD` and `RETURNS` are macros, so they stay global.

### Tour and order gateway

| Target | Contents |
| --- | --- |
| `//examples/tour:foundations` | A pipe, composition, pipelines, and compositions with alternative paths, each example printing its result after the call it shows |
| `//examples/order_gateway/src:main` | One order path of nine stages, written imperatively, monadically with `std::expected`, and with pipes, each stage inheriting `forwards_rejections`. Every formulation includes stage 5, which rounds an off-tick price to the nearest tick. Each message is run through every formulation, and the results are printed side by side. |
| `//examples/order_gateway/tests:<formulation>_order_path` | Tests one formulation (`imperative`, `monadic` or `piped`) on its own: it accepts or rejects every message as expected, accepts an off-tick order at the nearest tick, and allocates nothing while handling an order. |
| `//examples/order_gateway/tests:equivalence` | Compares the formulations: on every message, each does exactly what the imperative baseline does. |
| `//examples/order_gateway/tests:domain_collaborators` | Checks that `describe` names a failure by its type without its namespaces, and that the reject log records that name. |
| `//examples/order_gateway/tests:allocations` | Checks the allocation counter that the formulation tests use. |

### One example per pipe

`examples/pipes/` holds one small program for each pipe, in `core/`, `elementary/` and `error/` as in `include/pipes/`. Helpers that are not pipes, such as `bind_first`, `bind_continuation`, `error_tag` and the `rejection` concept, have none of their own. Each file is named after its pipe, shows only how that pipe is used, and is one target, `//examples/pipes:<layer>_<pipe>`:

| Layer | Pipes |
| --- | --- |
| `core` | `compose`, `pipeline` |
| `elementary` | `identity`, `constant`, `construct`, `decompose`, `select`, `drop_first`, `take_first`, `drop_all`, `reverse`, `conditional`, `as_pipe`, `debug`, `debug_both`, `trace` |
| `error` | `forwards_rejections` |

### Benchmarks

`examples/order_gateway/benchmarks/REPORT.md` gives the method and the latest results.

`//examples/order_gateway/benchmarks:order_path` times the complete order path of the order gateway in five formulations. Each is a file in `examples/order_gateway/benchmarks/` that runs one of the gateway's formulations (`src/imperative/`, `src/monadic/`, `src/piped/`) against the opaque collaborators of `opaque_collaborators.hpp`. The gateway's formulations are templates on their collaborators for this reason, and `order_path` in each is the formulation with the collaborators of `src/domain/collaborators.hpp`:

| Benchmark suffix | File | Formulation |
| --- | --- | --- |
| `imperative` | `imperative.cpp` | the baseline: the tests the problem requires and nothing else |
| `monadic_chain` | `monadic_chain.cpp` | `std::expected` and `and_then` |
| `pipeline_library_inlining` | `pipeline.cpp` | pipes, with the library's `ALWAYS_INLINE` (`always_inline` and `flatten`) on, its default |
| `pipeline_error_handlers_out_of_line` | `pipeline_error_handlers_out_of_line.cpp` | the line above, with the sink's three error overloads marked `noinline`; the repair in `round_to_tick` stays in line |
| `pipeline` | `pipeline.cpp`, built with `-DPIPES_ALWAYS_INLINE=0` | pipes, without annotations |

`examples/order_gateway/benchmarks/BUILD.bazel` compiles each file as a translation unit of its own, names in `FORMULATION_NAMESPACE` a namespace of its own for that unit's collaborators, and links all five into one program. Each formulation needs its own translation unit because `ALWAYS_INLINE` is chosen per translation unit, and `pipeline.cpp` is built both with and without it.

Each message is handed to every formulation, one call per iteration, and there is one message per outcome: accepted, each failure in the order of the stage that detects it, and the off-tick price that stage 5 repairs. The collaborators are the dummies of `opaque_collaborators.hpp`. They do no real work and are never inlined, so the time measured is the chain itself plus one call to each collaborator that the path reaches.

A real session and a real log do work with the result they receive, and `:order_path` leaves it out. `:order_path_result_work` puts it in. In `opaque_collaborators.hpp`, `session::write` and the reject log's functions are inline, and before their out-of-line call they do `RESULT_WORK` rounds of a dependent multiply-add. With 25 rounds, clang does not inline them into any formulation. Every formulation calls them, and the linker (`--icf=safe`) folds the identical copies of all five into one function, so every formulation runs the same work at the same address. The macro defaults to 0, which adds nothing. The second target sets it to `RESULT_WORK` in `examples/order_gateway/benchmarks/BUILD.bazel`.

Run it with `-c opt`. Without it, the code is compiled unoptimized and the numbers mean nothing.

The times move with the clock frequency, and a frequency governor such as `powersave` changes the clock from one benchmark to the next. On such a machine the same benchmark has measured anywhere between 11 and 15 ns, which is more than the differences between the formulations. `examples/order_gateway/benchmarks/cycles.py` counts core cycles instead, which do not depend on the clock. It runs each benchmark under `perf` in a process of its own, pinned to one core, and reports cycles and instructions per call:

```sh
python3 examples/order_gateway/benchmarks/cycles.py                                  # needs perf, with perf_event_paranoid at most 2
python3 examples/order_gateway/benchmarks/cycles.py --target order_path_result_work   # with work where results are handled
```

The core shares its execution units with its hyper-thread sibling. Whatever runs on the sibling makes every call slower, by about half on an i7-10700, and so does a sibling waiting in the `POLL` idle state, which the kernel counts as idle. The script reads the sibling's busy time from `/proc/stat` and its polling time from `cpuidle`, and repeats any run during which the sibling was busy or polling for more than 5% of the time. With that check, two measurements of the same binary agree to within a cycle or two.

Where the code lands in memory also changes its cost: moving every function by 16 bytes, with no instruction changed, has moved single benchmarks by up to 6 cycles, more than some of the differences between formulations. The script therefore builds the benchmark in four layouts. `LAYOUT_SHIFT` in `order_path_benchmark.cpp` places 0, 16, 32 or 48 bytes of padding ahead of all of its functions. Each cell of the report is the mean over the layouts, followed by the lowest and the highest layout in brackets. A difference between two formulations whose brackets do not overlap does not depend on the layout. `--layouts` and `--runs` change how many layouts and measurements are taken. `--avoid-branch-boundaries` builds every layout with `-mbranches-within-32B-boundaries`, which keeps branches from ending on a 32-byte boundary, where Skylake-derived cores lose time. A full run of one target takes about 20 minutes.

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
9. The call operators of the composition machinery (`bind_first`, and with it `bind_continuation` and `pipeline`; `compose_two`, and with it `compose`), of the elementary pipes and of `forwards_rejections` carry `ALWAYS_INLINE`, which is `[[gnu::always_inline, gnu::flatten]]`. A pipeline then compiles to its stages and its sink, with nothing of the composition left between them, and clang no longer stops inlining part-way down a long chain. `debug`, `debug_both` and `trace` do not carry it. Build with `-DPIPES_ALWAYS_INLINE=0` to leave inlining to the compiler. A function marked `noinline`, such as an error handler kept off the expected path, stays a call.
10. `debug` and `debug_both` write with `std::print` to the destination they are given: `pipes::debug{stderr}` writes to a `std::FILE *`, `pipes::debug{log}` to a `std::ostream`, held by reference. They print with `{}`: a `double` is printed exactly (`30405.374999999996`), a stream's flags have no effect, and a value `std::format` cannot format, such as a rejection tag, is printed as `<?>`. `debug`, `debug_both` and `trace` return what their continuation returns, a reference or `void` included (`debug_both` then writes `<- void`), and drop out of overload resolution when the continuation does not accept the arguments.
