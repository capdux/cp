# difference@2.0.0 (Agent Quickref)

> Text diffing and assertion library using LCS (Changeset, Difference, lcs, merge, ANSI display) — 1:1 port of crates.io/difference | License: MIT
> Import: `import { ... } from "difference";` | Full types: `src/index.d.cp`

## Functions
- `export fn appendBytes(out: &mut []u8, s: &[]u8);`
- `export fn diff(orig: &[]u8, edit: &[]u8, split: &[]u8): Changeset;`
- `export fn checkDiffDistance(orig: &[]u8, edit: &[]u8, split: &[]u8, expected: i32): bool;`
- `export fn splitFromMode(mode: &[]u8): &[]u8;`
