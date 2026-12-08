# youch-core@0.3.3 (Agent Quickref)

> Headless error parser that parses stack traces and reads source file chunks around error frames | License: MIT
> Import: `import { ... } from "youch-core";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum FrameType`
- `export enum FileType`

## Functions
- `export fn fsSourceLoader(allocator: std.mem.Allocator, frame: StackFrame): SourceContent?;`
- `export fn toUnixSlash(allocator: std.mem.Allocator, file_name: &[]u8): ![]u8;`
- `export fn fileUrlToPath(allocator: std.mem.Allocator, raw_url: &[]u8): ![]u8;`
- `export fn hexVal(c: u8): u8?;`
- `export fn getFrameType(file_name: &[]u8): FrameType;`
- `export fn getFrameSourceType(file_name: &[]u8): FileType;`
