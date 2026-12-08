# node-gyp@13.1.0 (Agent Quickref)

> Node.js native addon build tool (configure, build, install, Python/VS toolchain discovery, config.gypi) in pure CP | License: MIT
> Import: `import { ... } from "node-gyp";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum GypCommand`

## Functions
- `export fn resolveCommand(name: string): GypCommand;`
- `export fn commandName(cmd: GypCommand): string;`
- `export fn parseFlagValue(arg: string, prefix: string): string?;`
- `export fn formatErrorMessage(alloc: std.mem.Allocator, errName: string, detail: string): ![]u8;`
- `export fn formatIssueMessage(alloc: std.mem.Allocator, nodeVersion: string, osName: string): ![]u8;`
