# core-affinity@0.8.3 (Agent Quickref)

> Manages CPU core affinities for threads across Linux, macOS, Windows, FreeBSD, and NetBSD | License: MIT/Apache-2.0
> Import: `import { ... } from "core-affinity";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum PlatformBackend`

## Functions
- `export fn activeBackend(): PlatformBackend;`
- `export fn getCoreIds(allocator: std.mem.Allocator): ([]CoreId)?;`
- `export fn setForCurrent(core_id: CoreId): bool;`
- `export fn getAffinityMask(): CpuSet?;`
- `export fn setMaskForCurrent(mask: CpuSet): bool;`
- `export fn getAffinityMaskForPid(pid: i32): CpuSet?;`
- `export fn setAffinityMaskForPid(pid: i32, mask: CpuSet): bool;`
- `export fn getNumCpus(): usize;`
- `export fn parseCpuList(text: &[]u8): CpuSet?;`
- `export fn formatCpuList(allocator: std.mem.Allocator, set: CpuSet): ![]u8;`
- `export fn getCoreIdsHelper(allocator: std.mem.Allocator): ([]CoreId)?;`
- `export fn setForCurrentHelper(core_id: CoreId): bool;`
- `export fn linuxGetCoreIds(allocator: std.mem.Allocator): ([]CoreId)?;`
- `export fn linuxSetForCurrent(core_id: CoreId): bool;`
- `export fn linuxGetAffinityMask(pid: i32): CpuSet?;`
- `export fn linuxSetAffinityMask(pid: i32, mask: CpuSet): bool;`
- `export fn windowsGetAffinityMask(): CpuSet?;`
- `export fn windowsGetCoreIds(allocator: std.mem.Allocator): ([]CoreId)?;`
- `export fn windowsSetAffinityMask(mask: CpuSet): bool;`
- `export fn windowsSetForCurrent(core_id: CoreId): bool;`
- `export fn macosGetAffinityMask(): CpuSet?;`
- `export fn macosGetCoreIds(allocator: std.mem.Allocator): ([]CoreId)?;`
- `export fn macosSetForCurrent(core_id: CoreId): bool;`
- `export fn freebsdGetAffinityMask(): CpuSet?;`
- *(+7 more in `src/index.d.cp`)*
