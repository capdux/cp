# p-event@8.0.2 (Agent Quickref)

> Promisify an event by waiting for it to be emitted with filter, rejection events, multiArgs, timeout, abort signal, and iterator limit (npm p-event 1:1 port in pure CP) | License: MIT
> Import: `import { ... } from "p-event";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum PEventError`
- `export enum HandlerRole`
- `export enum EmitterFamily`

## Functions
- `export fn buildListenerHandlers(main_events: &[]&[]u8, rejection_events: &[]&[]u8, resolution_events: &[]&[]u8): HandlerMap;`
- `export fn isValidTimeout(timeout_ms: i64?): bool;`
- `export fn shapePayload(payload: EventPayload, multi_args: bool): EventPayload;`
- `export fn dispatchMultiple(ctx: &mut anyopaque, role: HandlerRole, payload: EventPayload);`
- `export fn dispatchIterator(ctx: &mut anyopaque, role: HandlerRole, payload: EventPayload);`
