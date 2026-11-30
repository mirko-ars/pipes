#!/bin/bash

# Runs @llvm's clang-format, from the compiler's LLVM release, for editors. It runs the
# file in the output base instead of `bazel run`, which would unlink other
# repositories' headers from the exec root.

set -e

exec "$(bazel info output_base)/$(bazel cquery --output=files @llvm//tools:clang-format)" "$@"
