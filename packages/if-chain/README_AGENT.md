# if-chain@1.0.3 (Agent Quickref)

> Structured conditional and optional-binding chain combinators mirroring Rust's if_chain! macro | License: MIT/Apache-2.0
> Import: `import { ... } from "if-chain";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum ChainOutcome`
- `export enum ClauseKind`

## Functions
- `export fn chainMap(comptime T: type, comptime U: type, c: Chain<T>, f: (T) => U): Chain<U>;`
- `export fn chainFlatMap(comptime T: type, comptime U: type, c: Chain<T>, f: (T) => U?): Chain<U>;`
- `export fn matchesAny(comptime T: type, val: T, patterns: &[]T): bool;`
- `export fn allGuards(guards: &[]bool): bool;`
- `export fn evalClauses(clauses: &[]ChainClause): ChainOutcome;`
