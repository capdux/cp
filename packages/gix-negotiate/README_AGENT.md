# gix-negotiate@0.39.0 (Agent Quickref)

> Git fetch pack negotiation algorithms: Consecutive, Skipping, Noop, Algorithm, Action, Negotiator (1:1 port of crates.io/gix-negotiate) | License: MIT OR Apache-2.0
> Import: `import { ... } from "gix-negotiate";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum Algorithm`
- `export enum Action`

## Functions
- `export fn getOrInsertCommit(graph: &mut Graph, alloc: std.mem.Allocator, id: ObjectId): !(&mut NegotiateCommit)?;`
- `export fn window_size(transport_is_stateless: bool, current_window: usize?): usize;`
- `export fn windowSize(transport_is_stateless: bool, current_window: usize?): usize;`
