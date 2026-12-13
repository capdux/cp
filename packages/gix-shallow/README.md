[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# gix-shallow

> Version: `0.16.0` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Handle Git shallow boundary files (read, write, Update) — 1:1 port of crates.io/gix-shallow

## Install & Import

```bash
cap add gix-shallow
```

```cp
import { sortObjectIds } from "gix-shallow";
```

## Core Exported API

- `export enum ShallowErrorKind`
- `export enum UpdateKind`
- `export class Update`
- `export class ReadResult`
- `export fn sortObjectIds(list: &mut []ObjectId);`
- `export fn readFromBytes(buf: &[]u8): ReadResult;`
- `export fn read(shallow_file: string): ReadResult;`
- `export fn applyUpdates(shallow_commits: &[]ObjectId, updates: &[]Update): []ObjectId;`
- `export fn write(shallow_file: string, shallow_commits: &[]ObjectId, updates: &[]Update): ShallowErrorKind;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`gix-shallow@0.16.0`) (https://github.com/GitoxideLabs/gitoxide), License: MIT OR Apache-2.0
