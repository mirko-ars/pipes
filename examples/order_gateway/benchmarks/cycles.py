#!/usr/bin/env python3
"""Core cycles and instructions per call for every benchmark of an order path benchmark.

Times measured on a machine whose frequency governor moves the clock from one benchmark
to the next are not comparable; core cycles are. Each benchmark runs under perf in a
process of its own, for a fixed number of iterations and then for more, and the
difference between the two counts is divided by the difference in iterations, so that
start-up and calibration cancel.

The core a run is pinned to shares its execution units with its hyper-thread siblings,
and whatever the scheduler runs on a sibling makes every call slower (by about half on
the machine this was written on). So does a sibling that waits in the POLL idle state,
which spins on the core although the kernel counts it as idle. A run during which a
sibling was busy or polling for more than MAX_SIBLING_BUSY of the time is therefore
repeated.

Where the code lands in memory also changes its cost, by a few cycles, with no
instruction changed. The benchmark is therefore built in several layouts, each moving
every function of the benchmark by another LAYOUT_STEP bytes, and the report gives the
mean over the layouts of each layout's median, with the lowest and the highest.

Usage, from the repository root:
    python3 examples/order_gateway/benchmarks/cycles.py [--target order_path_result_work]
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
SOURCE = r"examples/order_gateway/benchmarks/order_path_benchmark\.cpp"
TICK = 1 / os.sysconf("SC_CLK_TCK")


def build(target: str, copts: list[str], destination: Path) -> str:
    """Builds the target with the given options for the benchmark source, and copies it out."""
    label = f"{PACKAGE}:{target}"
    flags = ["-c", "opt"] + [f"--per_file_copt={SOURCE}@{copt}" for copt in copts]
    subprocess.run(["bazel", "build", *flags, label], check=True, capture_output=True)
    root = subprocess.run(["bazel", "info", "-c", "opt", "execution_root"], check=True, capture_output=True, text=True)
    files = subprocess.run(["bazel", "cquery", *flags, "--output=files", label],
                           check=True, capture_output=True, text=True)
    shutil.copy(Path(root.stdout.strip()) / files.stdout.strip(), destination)
    return str(destination)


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

    def count(self, binary: str, name: str, iterations: int) -> tuple[int, int]:
        for _ in range(MAX_ATTEMPTS):
            self.runs += 1
            busy_before, start = busy_time(self.quiet), time.monotonic()
            result = subprocess.run(
                ["perf", "stat", "-x,", "-e", "cycles:u,instructions:u", "taskset", "-c", str(self.core),
                 binary, f"--benchmark_filter=^{name}$", f"--benchmark_min_time={iterations}x"],
                capture_output=True, text=True, check=True)
            busy = busy_time(self.quiet) - busy_before
            if busy <= MAX_SIBLING_BUSY * (time.monotonic() - start):
                break
            self.repeated += 1
        else:
            raise RuntimeError(f"CPU {self.quiet} stayed busy through {MAX_ATTEMPTS} runs of {name}")

        counts = {}
        for line in result.stderr.splitlines():
            fields = line.split(",")
            if len(fields) > 2 and fields[2] in ("cycles:u", "instructions:u"):
                counts[fields[2]] = int(fields[0])
        return counts["cycles:u"], counts["instructions:u"]

    def per_call(self, binary: str, name: str) -> tuple[float, float]:
        short_cycles, short_instructions = self.count(binary, name, SHORT)
        long_cycles, long_instructions = self.count(binary, name, LONG)
        return ((long_cycles - short_cycles) / (LONG - SHORT),
                (long_instructions - short_instructions) / (LONG - SHORT))


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--target", default="order_path", choices=["order_path", "order_path_result_work"],
                        help=f"the benchmark in {PACKAGE} to measure")
    parser.add_argument("--layouts", type=int, default=4, help="code layouts to average over")
    parser.add_argument("--runs", type=int, default=2, help="measurements per benchmark and layout")
    parser.add_argument("--avoid-branch-boundaries", action="store_true",
                        help="build with -mbranches-within-32B-boundaries in every layout")
    parser.add_argument("--core", type=int, default=3, help="the core to pin each run to")
    args = parser.parse_args()

    extra = ["-mbranches-within-32B-boundaries"] if args.avoid_branch_boundaries else []
    scratch = Path(tempfile.mkdtemp(prefix="order_path_layouts_"))
    try:
        binaries = [build(args.target, [f"-DLAYOUT_SHIFT={layout * LAYOUT_STEP}"] + extra, scratch / f"layout{layout}")
                    for layout in range(args.layouts)]

        listed = subprocess.run([binaries[0], "--benchmark_list_tests=true"], check=True, capture_output=True, text=True)
        names = listed.stdout.split()
        outcomes = list(dict.fromkeys(name.split("/")[0] for name in names))
        formulations = list(dict.fromkeys(name.split("/")[1] for name in names))

        # Interleave the measurements, so that a slow stretch of the machine does not land on one benchmark.
        jobs = [(layout, name) for layout in range(args.layouts) for name in names] * args.runs
        random.shuffle(jobs)
        counter = Counter(args.core)
        cycles, instructions = {}, {}
        for layout, name in jobs:
            per_call_cycles, per_call_instructions = counter.per_call(binaries[layout], name)
            cycles.setdefault((name, layout), []).append(per_call_cycles)
            instructions.setdefault(name, []).append(per_call_instructions)
    finally:
        shutil.rmtree(scratch)

    within = max(max(values) - min(values) for values in cycles.values())
    print(f"{PACKAGE}:{args.target}{' with -mbranches-within-32B-boundaries' if extra else ''}:"
          f" cycles per call, mean over {args.layouts} code layouts [lowest - highest layout]"
          " (instructions per call)")
    print(f"core {args.core}; {args.runs} measurements per benchmark and layout, which differed by at most"
          f" {within:.1f} cycles; {counter.repeated} of {counter.runs} runs were repeated because"
          f" CPU {', '.join(map(str, counter.quiet))} was busy or polling\n")
    print(f"{'':20}" + "".join(f"{f:>38}" for f in formulations))
    for outcome in outcomes:
        cells = []
        for formulation in formulations:
            name = f"{outcome}/{formulation}"
            layouts = [statistics.median(cycles[(name, layout)]) for layout in range(args.layouts)]
            cells.append(f"{statistics.mean(layouts):.1f} [{min(layouts):.1f}-{max(layouts):.1f}]"
                         f" ({statistics.median(instructions[name]):.0f})")
        print(f"{outcome:20}" + "".join(f"{cell:>38}" for cell in cells))


if __name__ == "__main__":
    main()
