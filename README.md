# xosview-large

A Linux-focused fork of [xosview](https://github.com/hills/xosview) for machines
with many CPUs and NVIDIA GPUs. It keeps the classic X11 display and adds:

- A hostname header inside the window.
- A scrolling CPU utilization heat map with one row per logical CPU and an
  aggregate percentage label. Automatic mode uses it above 20 CPUs.
- Utilization history and VRAM bars for each supported physical NVIDIA GPU.
- Green/yellow/red GPU activity thresholds, per-process VRAM colors, and a
  dedicated display-server/compositor memory segment.

The executable is still named `xosview`. This repository is independent of
the [Darwin port](https://github.com/jesnow-src/xosview-mac); it contains no
Darwin backend. Other upstream platform sources are retained, but the new
GPU collector and CPU heat-map integration target Linux.

## Build and install

Requirements: a C++11 compiler with GNU extensions, Make, awk, and X11/XPM development headers and
libraries. NVIDIA meters dynamically load the installed driver's NVML library;
building does not require CUDA or NVIDIA development headers. Machines without
NVML continue to display their ordinary system meters.

```sh
make PLATFORM=linux
./xosview
make PLATFORM=linux install PREFIX="$HOME/.local"
```

The installation includes the executable, man page, desktop entry and icon.
Add `~/.local/bin` to your shell and desktop PATH, or use the absolute executable
path in the installed user desktop entry. `DESTDIR` is supported for staging.
No elevated privileges are needed for a user-prefix installation or ordinary
monitoring, subject to the driver's device permissions.

```sh
~/.local/bin/xosview &
man ~/.local/share/man/man1/xosview.1
```

This is an X11 application. Wayland sessions require Xwayland. For remote
monitoring, forward X11 over SSH and run xosview on the machine to be monitored.
On a cluster, run it on the allocated compute node, not the login node.

## Configuration

Preferences belong in `~/.Xdefaults` on the machine running xosview:

```text
xosview*hostname: True
xosview*cpuFormat: auto
xosview*cpuHeatPixels: auto
xosview*gpu: True
xosview*gpuDevices: all
```

The heat map uses a 64-color scale from aquamarine through yellow to red.
Automatic row height is two pixels through 40 logical CPUs and one pixel above
40; an explicit `cpuHeatPixels` value overrides this choice. `cpuFormat: heat`
forces the heat map even on a smaller machine.

GPU activity is green below 30%, yellow at 30–70%, and red above 70%. Each VRAM
bar groups display servers/compositors in royal blue, then up to four largest
application users occupying at least 1% of total card memory, other allocation,
and free memory. Colors, thresholds, device selection and polling are resources.
See [README.linux](README.linux), the [NVIDIA guide](docs/nvidia-meters.md), and
`man xosview` for the complete settings and memory semantics.

Display-server X resources can override compiled defaults. The running user's
`~/.Xdefaults` overrides those display resources; `XENVIRONMENT` and `-xrm`
options override it in turn. For example:

```sh
xosview -xrm '*cpuFormat: heat' &
```

NVML enumerates physical cards independently of `CUDA_VISIBLE_DEVICES`; select
allocated cards explicitly with `gpuDevices` when necessary. MIG instances are
not separately enumerated. Unsupported readings are omitted at startup; later
read failures show unavailable samples. Process attribution falls back to
aggregate memory when its optional API is unavailable.

## Tests and load helper

```sh
sh tests/test-nvidia.sh
```

These tests use a simulated four-GPU NVML library and cover process queries,
unsupported readings and initialization failure. Hardware checks have passed
on single-GPU GeForce GT 1030 and RTX 3070 systems. Real four-A100 validation
remains pending; simulated four-card collection and rendering have passed.

The optional Python 3 helper `tools/stressy` provides bounded CPU load for
visual testing. It defaults to 50% for 10 seconds on all logical CPUs, with
small jitter and two-second ramps up/down (shorter runs divide their time
between the ramps). Arguments independently override the defaults:

```sh
tools/stressy 80% 5c
tools/stressy 50% 10s allc
```

It is installed separately from the application, for example with
`install -m 755 tools/stressy "$HOME/.local/bin/stressy"`.

## Upstream and license

Upstream is [Mark Hills's xosview repository](https://github.com/hills/xosview).
Its original authorship, licenses, sources and Git history are preserved.
See [COPYING](COPYING), [COPYING.GPL](COPYING.GPL) and
[COPYING.BSD](COPYING.BSD) for the applicable terms. The original README and
historical Linux notes remain available alongside the current user guide.
