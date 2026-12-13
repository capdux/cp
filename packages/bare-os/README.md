[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# bare-os

> Version: `3.9.4` | License: `Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Low-level operating system utilities for Bare / CP

## Install & Import

```bash
cap add bare-os
```

```cp
import { platform } from "bare-os";
```

## Core Exported API

- `export class OSErrorInfo`
- `export class CpuUsage`
- `export fn platform(): &[]u8;`
- `export fn arch(): &[]u8;`
- `export fn endianness(): &[]u8;`
- `export fn osType(allocator: std.mem.Allocator): ![]u8;`
- `export fn release(allocator: std.mem.Allocator): ![]u8;`
- `export fn version(allocator: std.mem.Allocator): ![]u8;`
- `export fn machine(allocator: std.mem.Allocator): ![]u8;`
- `export fn hostname(allocator: std.mem.Allocator): ![]u8;`
- `export fn pid(): i32;`
- `export fn ppid(): i32;`
- `export fn uid(): u32;`
- `export fn gid(): u32;`
- `export fn availableParallelism(): usize;`
- `export fn memPageSize(): usize;`
- `export fn tmpdir(allocator: std.mem.Allocator): ![]u8;`
- `export fn homedir(allocator: std.mem.Allocator): ![]u8;`
- `export fn cwd(allocator: std.mem.Allocator): ![]u8;`
- `export fn chdir(dir: &[]u8): !void;`
- `export fn signalFromName(name: &[]u8): i32?;`
- `export fn kill(target_pid: i32, sig: i32): !void;`
- `export fn killByName(target_pid: i32, sig_name: &[]u8): !void;`
- `export fn cpuUsageDiff(current: CpuUsage, previous: CpuUsage?): CpuUsage;`
- `export fn validateNoNullBytes(value: &[]u8): !void;`
- `export fn validateProcessTitle(title: &[]u8): !void;`
- `export fn validatePriority(priority: i32): !void;`
- `export fn getEnv(allocator: std.mem.Allocator, name: &[]u8): !([]u8)?;`
- `export fn hasEnv(name: &[]u8): !bool;`
- `export fn setenv(name: [*:0]&u8!, value: [*:0]&u8!, overwrite: c_int): c_int;`
- `export fn unsetenv(name: [*:0]&u8!): c_int;`
- `export fn setEnv(name: &[]u8, value: &[]u8): !void;`
- `export fn unsetEnv(name: &[]u8): !void;`
