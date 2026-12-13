[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# p-event

> Version: `8.0.2` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Promisify an event by waiting for it to be emitted with filter, rejection events, multiArgs, timeout, abort signal, and iterator limit (npm p-event 1:1 port in pure CP)

## Install & Import

```bash
cap add p-event
```

```cp
import { buildListenerHandlers } from "p-event";
```

## Core Exported API

- `export enum PEventError`
- `export class TimeoutError`
- `export class EventPayload`
- `export class AbortSignal`
- `export enum HandlerRole`
- `export enum EmitterFamily`
- `export class ListenerSlot`
- `export class EventEmitter`
- `export class HandlerSpec`
- `export class HandlerMap`
- `export class PEventOptions`
- `export class PEventMultiple`
- `export class PEvent`
- `export class IteratorStep`
- `export class PEventIterator`
- `export fn buildListenerHandlers(main_events: &[]&[]u8, rejection_events: &[]&[]u8, resolution_events: &[]&[]u8): HandlerMap;`
- `export fn isValidTimeout(timeout_ms: i64?): bool;`
- `export fn shapePayload(payload: EventPayload, multi_args: bool): EventPayload;`
- `export fn dispatchMultiple(ctx: &mut anyopaque, role: HandlerRole, payload: EventPayload);`
- `export fn dispatchIterator(ctx: &mut anyopaque, role: HandlerRole, payload: EventPayload);`
