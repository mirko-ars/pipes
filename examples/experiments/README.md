# Experiments

Each file here is a self-contained program to paste into Compiler Explorer (godbolt.org) and read as assembly. It carries its own copy of the library code it needs, so it compiles on its own. Its first comment says what it shows and which flags to compile it with.

Bazel builds none of these files. Some of them only compile and cannot link, because they declare collaborators without defining them, so that the optimizer cannot see through them.

| File | Shows |
| --- | --- |
| `inline cost dial.cpp` | How much code each pipe of a pipeline can carry before the inliner stops flattening the chain. Every pipe states its cost in machine instructions where it is written, so editing a number and recompiling shows where inlining gives up. |
