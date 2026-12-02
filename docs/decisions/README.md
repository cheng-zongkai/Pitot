# Architecture Decision Records

These records describe the rationale for lasting architectural, licensing, concurrency, and Win32 interoperability decisions. Use the [documentation map](../README.md) for current architecture, subsystem behavior, UI rules, and configuration.

## Adding an entry

1. Create `D-NNN.md` numbered after the highest existing ID:

   ```text
   # D-NNN Title

   Accepted · YYYY-MM-DD
   Decision: one sentence.
   Reason: why.
   Rejected: alternatives considered and why they were dropped.
   ```

2. Add a row to the Active ADRs table below.
3. When superseding an earlier ADR, keep the file, note `Superseded by D-NNN` at the top, and update the Relation column.

`scripts/check-docs.ps1` verifies that `D-*.md` files and table rows match one-to-one.

## Active ADRs

| ID | Title | Status | Date | Relation |
| --- | --- | --- | --- | --- |
| [D-001](D-001.md) | Tech stack: C++20 + Win32 + Direct2D/DirectWrite + DWM | Accepted | 2026-11-04 | |
| [D-002](D-002.md) | Run as administrator, autostart through a scheduled task | Accepted | 2026-11-04 | |
| [D-003](D-003.md) | Coexisting with FanControl via shared mutexes | Accepted | 2026-11-04 | Read-only rule lifted by D-085 |
| [D-004](D-004.md) | PawnIO is called directly through DeviceIoControl | Accepted | 2026-11-04 | |
| [D-006](D-006.md) | One process, three threads, lock-free triple-buffer snapshots | Accepted | 2026-11-04 | |
| [D-007](D-007.md) | ETW uses a private system logger | Accepted | 2026-11-04 | Refined by D-063, D-092 |
| [D-013](D-013.md) | Taskbar strip attached as a child window of `Shell_TrayWnd` | Accepted | 2026-11-04 | |
| [D-018](D-018.md) | Taskbar strip uses Direct2D software rendering | Accepted | 2026-11-04 | |
| [D-024](D-024.md) | Flyout implementation: software D2D, factory release, timer animation | Accepted | 2026-11-04 | Backdrop fixed by D-049 |
| [D-033](D-033.md) | GPU data sources and ADLX proprietary license isolation | Accepted | 2026-11-04 | Extended to NVIDIA by D-081 |
| [D-034](D-034.md) | Project license: MIT | Accepted | 2026-11-04 | |
| [D-042](D-042.md) | Separate-process Settings window with native Mica | Accepted | 2026-11-04 | |
| [D-049](D-049.md) | Flyout Acrylic via `WS_POPUP | WS_CAPTION` and collapsed non-client area | Accepted | 2026-11-05 | Refines D-024 |
| [D-063](D-063.md) | ETW shared buffer (`NO_PER_PROCESSOR_BUFFERING`) and QPC round splitting | Accepted | 2026-11-06 | Refines D-007 |
| [D-081](D-081.md) | NVIDIA extended GPU metrics through the driver's NVML and public NVAPI | Accepted | 2026-11-10 | Extends D-033 |
| [D-084](D-084.md) | Intel CPU sensors through the PawnIO `IntelMSR` module | Accepted | 2026-11-11 | |
| [D-085](D-085.md) | Common motherboard Super I/O chips and explicit write policy | Accepted | 2026-11-11 | Updates D-003 |
| [D-091](D-091.md) | Windows installer built with Inno Setup | Accepted | 2026-11-16 | Packages D-033's DLL |
| [D-092](D-092.md) | Per-process disk I/O uses `SystemExtendedProcessInformation` disk counters | Accepted | 2026-11-30 | Refines D-007; refined by D-093 |
| [D-093](D-093.md) | Reconcile per-process disk counters against physical disk rates | Accepted | 2026-12-02 | Refines D-092 |

## Folded decisions

Smaller UI, feature, and implementation notes were folded into the specifications. This table routes historical IDs used in code or earlier documentation.

| Former IDs | Where documented now |
| --- | --- |
| `D-005` | Superseded by [D-033](D-033.md) |
| `D-008`, `D-031`, `D-038`, `D-044`, `D-048`, `D-051`, `D-058`, `D-065`, `D-072`, `D-087` | [Flyout](../subsystems/flyout.md). For strip click routing, see [Taskbar strip](../subsystems/taskbar-strip.md#items-and-interaction) |
| `D-010`, `D-022`, `D-059`, `D-071`, `D-076`, `D-079` | [Configuration](../configuration.md), including storage, migration, and setting defaults |
| `D-011`, `D-021`, `D-041` | [Network](../subsystems/network.md) for adapter selection and traffic. For accent color, see [Configuration](../configuration.md#settings-reference) |
| `D-012` | [CPU metrics](../subsystems/cpu.md) |
| `D-023`, `D-053`, `D-070` | [Settings](../subsystems/settings.md), [Design](../design.md), and [sensor keys](../configuration.md#settings-reference) |
| `D-027`, `D-046`, `D-083` | [Sampling](../subsystems/sampling.md#collector-lifetimes) |
| `D-028` | [CPU metrics](../subsystems/cpu.md#amd-zen) and [motherboard sensors](../subsystems/board-sensors.md) |
| `D-029`, `D-032`, `D-035`, `D-043`, `D-052` | [UI and copy rules](../design.md) and the [UI subsystem pages](../README.md#subsystems) |
| `D-030` | [Flyout process lists](../subsystems/flyout.md#process-lists) |
| `D-036`, `D-057`, `D-066`–`D-069`, `D-073`–`D-075`, `D-077` | [Taskbar strip](../subsystems/taskbar-strip.md) |
| `D-037`, `D-050`, `D-060`–`D-061` | [ETW sampling boundary](../subsystems/etw.md#sampling-boundary-and-startup) and [flyout process lists](../subsystems/flyout.md#process-lists) |
| `D-045` | [Elevation and autostart](D-002.md) |
| `D-078` | [Milestone history](../progress.md#status) and [diagnostics environment](../environment.md) |
| `D-014`–`D-017`, `D-019`, `D-025`, `D-026`, `D-064`, `D-080`, `D-082`, `D-088` | [docs/environment.md](../environment.md) and [CONTRIBUTING.md](../../CONTRIBUTING.md) |
| `D-020` | Folded into [D-006](D-006.md) |
| `D-089` | [Flyout verification](../subsystems/flyout.md#verification), [D-024](D-024.md), and [known pitfalls](../gotchas.md) |
| `D-009`, `D-039`–`D-040`, `D-047`, `D-054`–`D-056`, `D-062`, `D-086`, `D-090` | The earlier index grouped these IDs under architecture and hardware. Use the [subsystem map](../README.md#subsystems) to locate the current specification |
