[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# chrono-tz-build

> Version: `0.5.0` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

IANA timezone database parser and static timezone table code generator in pure CP (1:1 port of crates.io/chrono-tz-build)

## Install & Import

```bash
cap add chrono-tz-build
```

```cp
import { stripComments } from "chrono-tz-build";
```

## Core Exported API

- `export class FixedTimespan`
- `export class Transition`
- `export class ZoneRecord`
- `export class LinkRecord`
- `export class TzTable`
- `export fn stripComments(line: &[]u8): &[]u8;`
- `export fn convertBadChars(allocator: std.mem.Allocator, name: &[]u8): ![]u8;`
- `export fn parseOffsetSeconds(raw: &[]u8): !i32;`
- `export fn formatRest(allocator: std.mem.Allocator, rest: &[]Transition): ![]u8;`
- `export fn filterZones(allocator: std.mem.Allocator, table: &TzTable, prefix: &[]u8): ![]&[]u8;`
- `export fn extractTopLevelRegions(allocator: std.mem.Allocator, table: &TzTable): ![]&[]u8;`
- `export fn formatUtcOffset(allocator: std.mem.Allocator, total_seconds: i32): ![]u8;`
- `export fn validateLinks(table: &TzTable): !void;`
- `export fn generateDirectorySource(allocator: std.mem.Allocator, table: &TzTable): ![]u8;`
- `export fn sortedZoneNames(allocator: std.mem.Allocator, table: &TzTable): ![]&[]u8;`
- `export fn countZonesWithTransitions(table: &TzTable): usize;`
- `export fn timespanAt(zone: &ZoneRecord, timestamp: i64): FixedTimespan;`
- `export fn isCanonicalZone(table: &TzTable, name: &[]u8): bool;`
- `export fn isLinkAlias(table: &TzTable, name: &[]u8): bool;`
- `export fn countZonesInRegion(table: &TzTable, prefix: &[]u8): usize;`
- `export fn normalizeOffsetString(allocator: std.mem.Allocator, raw: &[]u8): ![]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`chrono-tz-build@0.5.0`) (https://github.com/chronotope/chrono-tz), License: MIT OR Apache-2.0
