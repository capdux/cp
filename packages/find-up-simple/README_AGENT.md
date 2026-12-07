# find-up-simple@1.0.1 (Agent Quickref)

> Find a file or directory by walking up parent directories | License: MIT
> Import: `import { ... } from "find-up-simple";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum EntryType`

## Functions
- `export fn toPath(url_or_path: &[]u8): &[]u8;`
- `export fn pathRoot(directory: &[]u8): &[]u8;`
- `export fn matchesEntry(file_path: &[]u8, entry_type: EntryType): bool;`
- `export fn findUpSync(alloc: std.mem.Allocator, name: &[]u8, opts: FindUpOptions): !([]u8)?;`
- `export fn findUp(alloc: std.mem.Allocator, name: &[]u8, opts: FindUpOptions): !([]u8)?;`
