[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# core-affinity

> Version: `0.8.3` | License: `MIT/Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Manages CPU core affinities for threads across Linux, macOS, Windows, FreeBSD, and NetBSD

## Install & Import

```bash
cap add core-affinity
```

```cp
import { activeBackend } from "core-affinity";
```

## Core Exported API

- `export class CoreId`
- `export class CpuSet`
- `export enum PlatformBackend`
- `export class AffinityGuard`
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
