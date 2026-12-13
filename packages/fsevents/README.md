[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# fsevents

> Version: `2.3.3` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

macOS FSEvents flag decoder, event classifier, and watcher handle API in pure CP (1:1 port of npm/fsevents)

## Install & Import

```bash
cap add fsevents
```

```cp
import { getFileType } from "fsevents";
```

## Core Exported API

- `export class FileChanges`
- `export class EventInfo`
- `export class WatchHandle`
- `export fn getFileType(flags: u32): (&[]u8)?;`
- `export fn getEventType(flags: u32): &[]u8;`
- `export fn getFileChanges(flags: u32): FileChanges;`
- `export fn getInfo(path: &[]u8, flags: u32): EventInfo;`
- `export fn watch(path: &[]u8, since: u64): !WatchHandle;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`fsevents@2.3.3`) (https://github.com/fsevents/fsevents), License: MIT
