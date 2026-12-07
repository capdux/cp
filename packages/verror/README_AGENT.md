# verror@1.10.1 (Agent Quickref)

> Joyent structured and chained errors (VError, WError, SError, MultiError) with sprintf formatting, info merging, findCauseByName, and fullStack | License: MIT
> Import: `import { ... } from "verror";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum VErrorKind`

## Functions
- `export fn appendEscapedJsonString(a: std.mem.Allocator, out: &mut std.ArrayList(u8), s: &[]u8): !void;`
- `export fn formatArgString(a: std.mem.Allocator, out: &mut std.ArrayList(u8), arg: SprintfArg, strict: bool): !void;`
- `export fn formatArgInt(a: std.mem.Allocator, out: &mut std.ArrayList(u8), arg: SprintfArg, hex: bool, upper: bool): !void;`
- `export fn formatArgJson(a: std.mem.Allocator, out: &mut std.ArrayList(u8), arg: SprintfArg): !void;`
- `export fn sprintf(allocator: std.mem.Allocator, fmt: &[]u8, args: &[]SprintfArg, strict: bool): ![]u8;`
- `export fn defaultNameForKind(kind: VErrorKind): &[]u8;`
- `export fn cause(err: &VError): (&VError)?;`
- `export fn info(allocator: std.mem.Allocator, err: &VError): ![]InfoEntry;`
- `export fn collectInfoRecursive(allocator: std.mem.Allocator, entries: &mut std.ArrayList(InfoEntry), err: &VError): !void;`
- `export fn infoGet(entries: &[]InfoEntry, key: &[]u8): (&[]u8)?;`
- `export fn findCauseByName(err: &VError, targetName: &[]u8): (&VError)?;`
- `export fn hasCauseWithName(err: &VError, targetName: &[]u8): bool;`
- `export fn fullStack(allocator: std.mem.Allocator, err: &VError): ![]u8;`
- `export fn errorFromList(allocator: std.mem.Allocator, errs: &[]&VError): !ErrorListResult;`
- `export fn errorForEach(comptime Ctx: type, err: &VError, ctx: &mut Ctx, visitor: &(&mut Ctx, &VError) => void);`
