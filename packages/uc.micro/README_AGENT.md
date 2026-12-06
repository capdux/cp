# uc.micro@3.0.0 (Agent Quickref)

> Micro subset of Unicode character category matchers Any, Cc, Cf, P, S, Z (npm uc.micro 1:1 port in pure CP) | License: MIT
> Import: `import { ... } from "uc.micro";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum Category`

## Functions
- `export fn inRanges(ranges: &[]CodepointRange, cp: u21): bool;`
- `export fn isAny(cp: u21): bool;`
- `export fn isCc(cp: u21): bool;`
- `export fn isCf(cp: u21): bool;`
- `export fn isP(cp: u21): bool;`
- `export fn isS(cp: u21): bool;`
- `export fn isZ(cp: u21): bool;`
- `export fn classify(cp: u21): Category;`
- `export fn anyCodepointMatches(s: &[]u8, pred: (u21) => bool): bool;`
- `export fn testAny(s: &[]u8): bool;`
- `export fn testCc(s: &[]u8): bool;`
- `export fn testCf(s: &[]u8): bool;`
- `export fn testP(s: &[]u8): bool;`
- `export fn testS(s: &[]u8): bool;`
- `export fn testZ(s: &[]u8): bool;`
