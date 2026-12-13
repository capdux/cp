[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# touch

> Version: `3.1.1` | License: `ISC` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

POSIX touch(1) implementation in pure CP (touch, touchSync, ftouch, ftouchSync, force, nocreate, time, ref, CLI parser) — pure CP port of npm/touch

## Install & Import

```bash
cap add touch
```

```cp
import { currentTimeMs } from "touch";
```

## Core Exported API

- `export class TouchOptions`
- `export class ResolvedTouchOptions`
- `export class CliParseResult`
- `export fn currentTimeMs(): i64;`
- `export fn msToTimespec(ms: i64): std.os.linux.timespec;`
- `export fn statAtimeMs(st: Stat): i64;`
- `export fn statMtimeMs(st: Stat): i64;`
- `export fn validOpts(options: TouchOptions, path: (&[]u8)?, fd: FD?): ResolvedTouchOptions;`
- `export fn applyUtimesFd(fd: FD, atime_ms: i64, mtime_ms: i64): void ! TouchError;`
- `export fn applyUtimesPath(path: &[]u8, atime_ms: i64, mtime_ms: i64): void ! TouchError;`
- `export fn runTouch(resolved: ResolvedTouchOptions): void ! TouchError;`
- `export fn touch(path: &[]u8, options: TouchOptions): void ! TouchError;`
- `export fn touchSync(path: &[]u8, options: TouchOptions): void ! TouchError;`
- `export fn ftouch(fd: FD, options: TouchOptions): void ! TouchError;`
- `export fn ftouchSync(fd: FD, options: TouchOptions): void ! TouchError;`
- `export fn parseTwoDigits(s: &[]u8, idx: usize): i64 ! TouchError;`
- `export fn isLeapYear(y: i64): bool;`
- `export fn daysFromCivil(year: i64, month: i64, day: i64): i64;`
- `export fn parseTimeSpec(spec: &[]u8): i64 ! TouchError;`
- `export fn parseCliArgs(allocator: std.mem.Allocator, args: &[]&[]u8): CliParseResult ! TouchError;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`touch@3.1.1`) (https://github.com/isaacs/node-touch), License: ISC
