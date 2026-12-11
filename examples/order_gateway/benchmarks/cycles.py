#!/usr/bin/env python3
"""Core cycles and instructions per call for every formulation and outcome of the order path.

Each formulation is a program of its own in the package, built in several variants, which
takes the outcome whose message it runs and the number of iterations. The script measures
several programs in one run, by default the five formulations the report compares, and
prints them side by side. Times measured on a machine whose frequency governor moves the
clock from one run to the next are not comparable; core cycles are. Each program and
outcome runs under perf in a process of its own, for a fixed number of iterations and then
for more, and the difference between the two counts is divided by the difference in
iterations, so that start-up cancels. The same difference in task-clock gives the clock
the calls ran at, which the script reports as a check, not as a result.

The core a run is pinned to shares its execution units with its hyper-thread siblings,
and whatever the scheduler runs on a sibling makes every call slower (by about half on
the machine this was written on). So does a sibling that waits in the POLL idle state,
which spins on the core although the kernel counts it as idle. A run during which a
sibling was busy or polling for more than MAX_SIBLING_BUSY of the time is therefore
repeated.

Where the code lands in memory also changes its cost, by a few cycles, with no
instruction changed. The programs are therefore built in several layouts, each moving
every function of a formulation's file by another LAYOUT_STEP bytes, and the report gives
the mean over the layouts of each layout's median, with the lowest and the highest.
Address space randomization would also move each process to addresses of its own, and
then and again a run would take 5 to 20% longer from start to end with nothing else
changed. Each run is therefore made without it (setarch -R), so that a build of a program
always runs at the same addresses and the layouts alone decide where its code lands.

Usage, from the repository root:
    python3 examples/order_gateway/benchmarks/cycles.py [--result-work] [--programs P ...]
        [--layouts L] [--runs R] [--avoid-branch-boundaries] [--core N]
Needs perf, and perf_event_paranoid at most 2.
"""

import argparse
import os
import random
import shutil
import statistics
import subprocess
import tempfile
import time
from pathlib import Path

SHORT, LONG = 10_000_000, 50_000_000

# The share of a run during which a sibling may be busy. A busy sibling adds roughly half
# to the cost of a call, so this bounds the error at a few percent; background activity
# on an idle desktop stays below it.
MAX_SIBLING_BUSY = 0.05
MAX_ATTEMPTS = 50

# Functions start at multiples of 16 bytes, so four steps of 16 place each of them at
# every offset from the 32- and 64-byte boundaries that matter to the front end.
LAYOUT_STEP = 16

PACKAGE = "//examples/order_gateway/benchmarks"

# The formulations, each a file of the package that its programs are built from, and the
# outcomes each program runs, in the order of the stages that decide them.
FORMULATIONS = ["imperative", "monadic_chain", "pipeline", "pipeline_error_handlers_out_of_line"]
OUTCOMES = ["accepted", "truncated", "bad_version", "malformed", "unknown_symbol", "off_tick_repaired",
            "bad_lot_size", "risk_breach"]

# The programs measured by default: the four formulations with the library inlined, and
# the pipeline without the library's annotations. The baseline and the monadic chain do not
# use the library, so their _no_inline programs run the same code.
PROGRAMS = ["imperative", "monadic_chain", "pipeline", "pipeline_error_handlers_out_of_line", "pipeline_no_inline"]
RESULT_WORK_SUFFIX = "_result_work"

# The formulations' files, which the layout padding goes into; the collaborators keep
# their place.
SOURCES = r"examples/order_gateway/benchmarks/(" + "|".join(FORMULATIONS) + r")\.cpp"
TICK = 1 / os.sysconf("SC_CLK_TCK")


def build(programs: list[str], copts: list[str], destination: Path) -> dict[str, str]:
    """Builds the programs with the given options for the formulations' files, and copies them out."""
    labels = [f"{PACKAGE}:{program}" for program in programs]
    flags = ["-c", "opt"] + [f"--per_file_copt={SOURCES}@{copt}" for copt in copts]
    subprocess.run(["bazel", "build", *flags, *labels], check=True, capture_output=True)
    root = Path(subprocess.run(["bazel", "info", "-c", "opt", "execution_root"],
                               check=True, capture_output=True, text=True).stdout.strip())
    files = subprocess.run(["bazel", "cquery", *flags, "--output=files", f"set({' '.join(labels)})"],
                           check=True, capture_output=True, text=True).stdout.split()
    # A program's file is named after its target.
    built = {Path(file).name: root / file for file in files}
    destination.mkdir()
    return {program: str(shutil.copy(built[program], destination / program)) for program in programs}


def siblings(core: int) -> list[int]:
    listed = Path(f"/sys/devices/system/cpu/cpu{core}/topology/thread_siblings_list").read_text().strip()
    cpus = set()
    for part in listed.split(","):
        first, _, last = part.partition("-")
        cpus.update(range(int(first), int(last or first) + 1))
    cpus.discard(core)
    return sorted(cpus)


def busy_time(cpus: list[int]) -> float:
    """Seconds the CPUs have spent running anything or polling in the idle loop."""
    names = {f"cpu{cpu}" for cpu in cpus}
    ticks = 0
    for line in Path("/proc/stat").read_text().splitlines():
        fields = line.split()
        if fields[0] in names:
            user, nice, system, idle, iowait, irq, softirq, steal = map(int, fields[1:9])
            ticks += user + nice + system + irq + softirq + steal

    polling_us = 0
    for cpu in cpus:
        for state in Path(f"/sys/devices/system/cpu/cpu{cpu}/cpuidle").glob("state*"):
            if (state / "name").read_text().strip() == "POLL":
                polling_us += int((state / "time").read_text())

    return ticks * TICK + polling_us / 1e6


class Counter:
    def __init__(self, core: int):
        self.core = core
        self.quiet = siblings(core)
        self.runs = 0
        self.repeated = 0

    def count(self, binary: str, outcome: str, iterations: int) -> tuple[int, int, float]:
        """User-mode cycles and instructions, and milliseconds of task-clock, of one run."""
        for _ in range(MAX_ATTEMPTS):
            self.runs += 1
            busy_before, start = busy_time(self.quiet), time.monotonic()
            result = subprocess.run(
                ["perf", "stat", "-x,", "-e", "cycles:u,instructions:u,task-clock", "setarch", "-R",
                 "taskset", "-c", str(self.core), binary, outcome, str(iterations)],
                capture_output=True, text=True, check=True, env={**os.environ, "LC_ALL": "C"})
            busy = busy_time(self.quiet) - busy_before
            if busy <= MAX_SIBLING_BUSY * (time.monotonic() - start):
                break
            self.repeated += 1
        else:
            raise RuntimeError(f"CPU {self.quiet} stayed busy through {MAX_ATTEMPTS} runs of {binary} {outcome}")

        counts = {}
        for line in result.stderr.splitlines():
            fields = line.split(",")
            if len(fields) > 2 and fields[2] in ("cycles:u", "instructions:u", "task-clock"):
                counts[fields[2]] = float(fields[0])
        return int(counts["cycles:u"]), int(counts["instructions:u"]), counts["task-clock"]

    def per_call(self, binary: str, outcome: str) -> tuple[float, float, float]:
        """Cycles and instructions per call, and the clock in GHz that the calls ran at."""
        short_cycles, short_instructions, short_ms = self.count(binary, outcome, SHORT)
        long_cycles, long_instructions, long_ms = self.count(binary, outcome, LONG)
        return ((long_cycles - short_cycles) / (LONG - SHORT),
                (long_instructions - short_instructions) / (LONG - SHORT),
                (long_cycles - short_cycles) / ((long_ms - short_ms) * 1e6))


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--programs", nargs="+", default=PROGRAMS, metavar="PROGRAM",
                        help=f"the programs of {PACKAGE} to measure, one column each (default: %(default)s)")
    parser.add_argument("--result-work", action="store_true",
                        help=f"measure each program's {RESULT_WORK_SUFFIX} build, with work in the session and the log")
    parser.add_argument("--layouts", type=int, default=4, help="code layouts to average over")
    parser.add_argument("--runs", type=int, default=2, help="measurements per benchmark and layout")
    parser.add_argument("--avoid-branch-boundaries", action="store_true",
                        help="build with -mbranches-within-32B-boundaries in every layout")
    parser.add_argument("--core", type=int, default=3, help="the core to pin each run to")
    args = parser.parse_args()

    programs = [program + (RESULT_WORK_SUFFIX if args.result_work else "") for program in args.programs]
    extra = ["-mbranches-within-32B-boundaries"] if args.avoid_branch_boundaries else []
    scratch = Path(tempfile.mkdtemp(prefix="order_path_layouts_"))
    try:
        binaries = [build(programs, [f"-DLAYOUT_SHIFT={layout * LAYOUT_STEP}"] + extra, scratch / f"layout{layout}")
                    for layout in range(args.layouts)]

        # Interleave the measurements, so that a slow stretch of the machine does not land on one benchmark.
        names = [(program, outcome) for program in programs for outcome in OUTCOMES]
        jobs = [(layout, name) for layout in range(args.layouts) for name in names] * args.runs
        random.shuffle(jobs)
        counter = Counter(args.core)
        cycles, instructions, clocks = {}, {}, []
        for layout, (program, outcome) in jobs:
            per_call_cycles, per_call_instructions, clock = counter.per_call(binaries[layout][program], outcome)
            cycles.setdefault((program, outcome, layout), []).append(per_call_cycles)
            instructions.setdefault((program, outcome), []).append(per_call_instructions)
            clocks.append(clock)
    finally:
        shutil.rmtree(scratch)

    def spread(program: str) -> float:
        """The largest difference between two measurements of the program in one layout."""
        return max(max(values) - min(values) for (p, _, _), values in cycles.items() if p == program)

    width = max(38, *(len(program) + 2 for program in programs))
    print(f"{PACKAGE}: cycles per call{' with -mbranches-within-32B-boundaries' if extra else ''},"
          f" mean over {args.layouts} code layouts [lowest - highest layout] (instructions per call)")
    print(f"core {args.core}; {args.runs} measurements per benchmark and layout, which differed by at most"
          f" {max(map(spread, programs)):.1f} cycles; {counter.repeated} of {counter.runs} runs were repeated"
          f" because CPU {', '.join(map(str, counter.quiet))} was busy or polling")
    print(f"clock while measuring: median {statistics.median(clocks):.2f} GHz,"
          f" lowest {min(clocks):.2f}, highest {max(clocks):.2f}\n")
    print(f"{'':20}" + "".join(f"{program:>{width}}" for program in programs))
    for outcome in OUTCOMES:
        cells = []
        for program in programs:
            layouts = [statistics.median(cycles[(program, outcome, layout)]) for layout in range(args.layouts)]
            cells.append(f"{statistics.mean(layouts):.1f} [{min(layouts):.1f}-{max(layouts):.1f}]"
                         f" ({statistics.median(instructions[(program, outcome)]):.0f})")
        print(f"{outcome:20}" + "".join(f"{cell:>{width}}" for cell in cells))
    print(f"{'within one layout':20}" + "".join(f"{f'differed by at most {spread(program):.1f}':>{width}}"
                                                 for program in programs))


if __name__ == "__main__":
    main()
