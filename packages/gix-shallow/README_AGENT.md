# gix-shallow@0.16.0 (Agent Quickref)

> Handle Git shallow boundary files (read, write, Update) — 1:1 port of crates.io/gix-shallow | License: MIT OR Apache-2.0
> Import: `import { ... } from "gix-shallow";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum ShallowErrorKind`
- `export enum UpdateKind`

## Functions
- `export fn sortObjectIds(list: &mut []ObjectId);`
- `export fn readFromBytes(buf: &[]u8): ReadResult;`
- `export fn read(shallow_file: string): ReadResult;`
- `export fn applyUpdates(shallow_commits: &[]ObjectId, updates: &[]Update): []ObjectId;`
- `export fn write(shallow_file: string, shallow_commits: &[]ObjectId, updates: &[]Update): ShallowErrorKind;`
