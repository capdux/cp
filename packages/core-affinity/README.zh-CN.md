[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# core-affinity

> 版本：`0.8.3` | 许可证：`MIT/Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Manages CPU core affinities for threads across Linux, macOS, Windows, FreeBSD, and NetBSD

## 安装与导入

```bash
cap add core-affinity
```

```cp
import { activeBackend } from "core-affinity";
```

## 核心导出 API

- `export enum PlatformBackend`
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
- `export fn freebsdGetCoreIds(allocator: std.mem.Allocator): ([]CoreId)?;`
- `export fn freebsdSetAffinityMask(mask: CpuSet): bool;`
- `export fn freebsdSetForCurrent(core_id: CoreId): bool;`
- `export fn netbsdGetAffinityMask(): CpuSet?;`
- `export fn netbsdGetCoreIds(allocator: std.mem.Allocator): ([]CoreId)?;`
- `export fn netbsdSetAffinityMask(mask: CpuSet): bool;`
- `export fn netbsdSetForCurrent(core_id: CoreId): bool;`
