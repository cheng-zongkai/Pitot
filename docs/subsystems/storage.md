# Storage Metrics

[`src/sensors/storage.cpp`](../../src/sensors/storage.cpp) collects rates on each [basic round](sampling.md#cadence), rescans disk models, volumes, and capacity every 30 s, and checks NVMe temperature every 10 s. Disk model, volume mapping, and temperature queries run in the elevated monitor. [`DetailSampler`](../../src/sampler/detail.cpp) supplies the per-process read and write list from `NtQuerySystemInformation(SystemExtendedProcessInformation)` (`PROCESS_DISK_COUNTERS`, [D-092](../decisions/D-092.md)).

## Collection

- **Storage (`src/sensors/storage.cpp`):** PDH `\PhysicalDisk(*)` read/write/idle (`active = 100 - idle`); `StorageDeviceProperty` (`BusTypeNvme == 17`); `IOCTL_STORAGE_GET_DEVICE_NUMBER` + `GetDiskFreeSpaceExW` (the flyout's all-disk capacity bar sums these per-disk volume totals, so it counts only fixed lettered volumes that map to one of the listed disks; spanned dynamic volumes are skipped); `StorageDeviceTemperatureProperty` (`TemperatureInfo[0].Temperature`) queried **only for NVMe** so sleeping HDDs do not wake. **Measured:** NV7400 `44 °C`, aigo P3500 `48 °C`.
- **Per-process disk I/O (`src/sampler/detail.cpp`, `src/sampler/process_stats.cpp`):** `SystemExtendedProcessInformation` (57) appends `SYSTEM_PROCESS_INFORMATION_EXTENSION` (`PROCESS_DISK_COUNTERS` at offset 0) after each process's `SYSTEM_EXTENDED_THREAD_INFORMATION` array. Deltas over QPC elapsed time produce per-process read and write rates, attributing buffered writes, write-through writes, cold disk reads, and memory-mapped writes to the originating process while excluding RAM cache reads, pipes, and sockets. Recently active rows are retained at zero for 5 s.

## Flyout Storage Panel

The top of the card shows used (or remaining) and total space across all disks, a `Used` / `Free` (`已用` / `剩余`) toggle on the right of the header row (saved to `[flyout] storage_space`), and a bar with one accent-colored segment per disk at decreasing opacity. It hides when no disk reports capacity. Hovering a disk row shows that disk's totals and bar in the selected mode. Below it, each disk shows its segment swatch, volumes, model, and fixed Read, Write, and Active time columns. The Temp column appears only when at least one disk reports a temperature.

Use `tests/storage_test.cpp` for capacity aggregation and `tests/process_stats_test.cpp` for disk counter parsing, rate calculation, and row retention. For physical validation, compare disk rates and per-process disk activity against Task Manager and NVMe temperatures against CrystalDiskInfo. Check that temperature polling leaves non-NVMe disks alone.
