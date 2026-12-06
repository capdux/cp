# dlv@1.1.3 (Agent Quickref)

> Safely get a dot-notated path within a nested object, with ability to return a default if the full key path does not exist or the value is undefined (npm dlv 1:1 port in pure CP) | License: MIT
> Import: `import { ... } from "dlv";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum ValueKind`

## Functions
- `export fn dlvStrEq(a: string, b: string): bool;`
- `export fn parseIndex(seg: string): usize?;`
- `export fn stepProperty(cur: Value, segment: string): Value;`
- `export fn dlv(obj: Value?, key: string, def: Value?): Value?;`
- `export fn dlvPath(obj: Value?, path: &[]string, def: Value?): Value?;`
- `export fn dlvString(obj: Value?, key: string, def: string): string;`
- `export fn dlvInt(obj: Value?, key: string, def: i64): i64;`
- `export fn dlvFloat(obj: Value?, key: string, def: f64): f64;`
- `export fn dlvBool(obj: Value?, key: string, def: bool): bool;`
