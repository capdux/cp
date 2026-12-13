# os-paths@7.4.0 (Agent Quickref)

> Cross-platform OS standard directory paths (home and temp) | License: MIT
> Import: `import { ... } from "os-paths";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum Platform`
- `export class EnvEntry`
- `export class OsPaths`

## Functions
- `export fn home(alloc: std.mem.Allocator): !([]u8)?;`
- `export fn temp(alloc: std.mem.Allocator): ![]u8;`
