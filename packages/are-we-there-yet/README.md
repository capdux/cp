[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# are-we-there-yet

> Version: `4.0.2` | License: `ISC` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Keep track of the overall completion of many disparate processes

## Install & Import

```bash
cap add are-we-there-yet
```

```cp
import { nextTrackerId } from "are-we-there-yet";
```

## Core Exported API

- `export error TrackerError { CircularTrackerGroup }`
- `export class Listener`
- `export class Tracker`
- `export class TrackerStream`
- `export class GroupEntry`
- `export class TrackerGroup`
- `export fn nextTrackerId(): usize;`
- `export fn emitListeners(listeners: &[]Listener, name: &[]u8, comp: f64, id: usize);`
- `export fn removeListenerFrom(listeners: &mut std.ArrayList(Listener), cb: ChangeFn, ctx: (&mut anyopaque)?);`
- `export fn bubbleChange(ctx: (&mut anyopaque)?, name: &[]u8, comp: f64, tracker_id: usize);`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`are-we-there-yet@4.0.2`) (https://github.com/npm/are-we-there-yet), License: ISC
