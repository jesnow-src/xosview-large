#!/bin/sh
# Exercise the collector without NVIDIA hardware or an X server.
set -eu
cd "$(dirname "$0")/.."
testdir=$(mktemp -d /tmp/xosview-nvml.XXXXXX)
trap 'rm -rf "$testdir"' EXIT HUP INT TERM
${CXX:-c++} -Wall -O2 tools/nvidia-probe.cc linux/nvidiamonitor.cc -ldl -o "$testdir/probe"
${CXX:-c++} -Wall -shared -fPIC tests/nvml-fake.cc -o "$testdir/libnvidia-ml.so.1"
LD_LIBRARY_PATH="$testdir" "$testdir/probe" > "$testdir/output"
test "$(wc -l < "$testdir/output")" -eq 4
grep -q '^0 GPU-fake-1 Fake A100 GPU=20/100 VRAM=' "$testdir/output"
grep -q '^3 GPU-fake-4 Fake A100 GPU=80/100 VRAM=' "$testdir/output"
test "$(grep -c 'processes=6 101:5368709120 102:4294967296' "$testdir/output")" -eq 4
! grep -q '999:' "$testdir/output"
NVML_TEST_PROCESS_FAIL=1 LD_LIBRARY_PATH="$testdir" "$testdir/probe" > "$testdir/output"
test "$(grep -c 'processes=unavailable' "$testdir/output")" -eq 4
NVML_TEST_UNSUPPORTED=1 LD_LIBRARY_PATH="$testdir" "$testdir/probe" > "$testdir/output"
test "$(grep -c 'GPU=unavailable VRAM=[0-9]' "$testdir/output")" -eq 4
NVML_TEST_INIT_FAIL=1 LD_LIBRARY_PATH="$testdir" "$testdir/probe" > "$testdir/output"
test ! -s "$testdir/output"
echo 'NVML collector tests passed'
