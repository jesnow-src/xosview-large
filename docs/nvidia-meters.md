# Linux NVIDIA meters

Each supported physical NVIDIA card gets a utilization history meter (`GPU0`,
`GPU1`, ...) and a VRAM allocation bar (`VRAM0`, `VRAM1`, ...). The numbers
match NVML device indices, as shown by `nvidia-smi`; captions show model names.
The collector retains each device handle and UUID for the life of the process.
Indices can change after restarting the driver or rebooting. Use UUIDs for
persistent selection.

The Linux target dynamically loads `libnvidia-ml.so.1` from the installed
NVIDIA driver. No CUDA SDK, NVML headers, subprocess polling, or privileged
access is required by this implementation. Driver permissions still apply.
The small ABI declarations in `linux/nvidiamonitor.h` correspond to NVIDIA's
stable v1 utilization and memory structures and their unversioned functions.
Reference: <https://docs.nvidia.com/deploy/nvml-api/latest/index.html>.

Resources (ordinary X resource precedence applies):

```
xosview*gpu: True
xosview*gpuDevices: all
xosview*gpuPriority: 10
xosview*gpuGraph: True
xosview*gpuMemGraph: False
xosview*gpuDecay: False
xosview*gpuBusyColor: green
xosview*gpuWarnColor: yellow
xosview*gpuCriticalColor: red
xosview*gpuWarnThreshold: 30
xosview*gpuCriticalThreshold: 70
xosview*gpuMemUsedColor: seagreen
xosview*gpuMemDisplay: True
xosview*gpuMemDisplayColor: royalblue
xosview*gpuMemProcesses: 4
xosview*gpuMemProcessMin: 1
xosview*gpuMemProcessColor1: SkyBlue
xosview*gpuMemProcessColor2: yellow
xosview*gpuMemProcessColor3: orange
xosview*gpuMemProcessColor4: orchid
xosview*gpuFreeColor: aquamarine
```

`gpuDevices` accepts `all` or comma-separated indices and/or complete UUIDs,
without spaces; for example `0,2` or `GPU-48790eae-2a3c-ac24-54c9-c2fb07657243`.
An empty selection displays no cards. `gpu: False` bypasses NVML entirely.
Priority 10 requests one update per second at the standard ten samples/second;
NVML utilization itself is averaged over a driver-defined sampling interval.

The GPU busy segment is green below 30%, yellow from 30% through 70%, and red
above 70%. Idle remains aquamarine. History samples retain the color applicable
at the time they were recorded. Thresholds are percentages clamped to 0--100,
with the critical threshold at least the warning threshold.

VRAM first groups recognized display servers and compositors into a fixed
royal-blue DISPLAY segment, outside the four application slots and independent
of the 1% cutoff. `gpuMemDisplayNames` is a comma-separated list of exact
executable basenames. Defaults include X/Xorg/Xwayland, KWin, GNOME Shell,
Sway, Weston, Hyprland, Wayfire, Labwc, Cage, River, Picom and Compton. This
is a name-based classification of GPU memory, not an OS-wide memory category;
unrecognized compositors remain ordinary processes. Set `gpuMemDisplay: False`
to disable this grouping.

After DISPLAY, VRAM displays up to four largest application processes occupying
at least 1% of the card's total VRAM, then other allocated memory and free
memory. Set `gpuMemProcesses` to 0 to omit application segments, or 1--4 to
limit them. To return to aggregate memory only, also disable `gpuMemDisplay`;
`gpuMemProcessMin` is the cutoff percentage of total VRAM. Process colors stay
assigned while a PID remains in the selected group, regardless of rank changes.
Released color slots can be reused by new processes. Captions identify process
names and PIDs in segment order, preceded by DISPLAY when present and followed
by OTHER/FREE; enable captions to see
them. In memory history mode, a slot's older samples can belong to a process
that has left, so the default is an ordinary memory bar.

The optional NVML v3 graphics and compute process APIs are queried separately
and merged by PID, taking the maximum reported size instead of counting a PID
twice. Unknown memory values are ignored. If process APIs are unavailable or a
query fails, all allocated VRAM remains in OTHER; the aggregate number stays
valid. Memory and process snapshots are not atomic, so process segments are
capped to the independently reported total used. Smaller users, driver use,
and any unaccounted allocation stay in OTHER. Under MIG/MPS, shared or multiple
contexts may not be attributable to individual applications; this is not
per-job accounting.

GPU utilization means the percentage of the sample interval during which GPU
work was executing, not percentage of theoretical FLOPS. VRAM means allocated
framebuffer bytes, not memory-interface activity. Its denominator is NVML's
reported total; the meter does not infer application memory from free memory.
NVIDIA-reserved memory is not separately visualized.

Missing libraries, failed initialization, and unsupported startup queries omit
the affected meters. Later read failures produce gray/unavailable samples and
hide the current numeric value; successful subsequent queries recover. No
failure exits the application. Discovery occurs at startup; restart xosview
after adding/removing cards or resetting the driver.

This version enumerates physical cards, including multi-card A100 systems.
MIG instances are not enumerated separately; if MIG makes physical utilization
unsupported, the GPU utilization meter is omitted while supported physical
memory readings remain. Values describe the whole visible physical device,
not just the current user's processes or Slurm allocation. Select allocated
devices explicitly where needed; `CUDA_VISIBLE_DEVICES` is not an NVML filter.

## Testing

Run `sh tests/test-nvidia.sh` to check the collector using four simulated GPUs,
including unsupported queries and process-memory deduplication. Build a console
probe without an X server using:

```sh
c++ -std=c++11 tools/nvidia-probe.cc linux/nvidiamonitor.cc -ldl -o nvidia-probe
./nvidia-probe
```

Single-GPU hardware checks passed on GeForce GT 1030 and RTX 3070 devices with
NVIDIA driver 535.309.01. Multi-card collection and rendering have been tested
with simulated devices; a real four-A100 test remains pending.
