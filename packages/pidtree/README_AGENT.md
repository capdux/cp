# pidtree@1.0.0 (Agent Quickref)

> Get all children of a pid | License: MIT
> Import: `import { ... } from "pidtree";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum BackendKind`
- `export enum CliMode`

## Functions
- `export fn platformBackend(platform_name: &[]u8): BackendKind?;`
- `export fn parse(alloc: std.mem.Allocator, stdout: &[]u8): []PidPair ! PidTreeError;`
- `export fn runBin(alloc: std.mem.Allocator, argv: &[]&[]u8): CommandResult ! PidTreeError;`
- `export fn ps(alloc: std.mem.Allocator): []PidPair ! PidTreeError;`
- `export fn wmic(alloc: std.mem.Allocator): []PidPair ! PidTreeError;`
- `export fn encodePowerShellCommand(alloc: std.mem.Allocator, cmd: &[]u8): []u8 ! PidTreeError;`
- `export fn powershell(alloc: std.mem.Allocator): []PidPair ! PidTreeError;`
- `export fn getWindows(alloc: std.mem.Allocator): []PidPair ! PidTreeError;`
- `export fn get(alloc: std.mem.Allocator): []PidPair ! PidTreeError;`
- `export fn pidtreeFromPairs(alloc: std.mem.Allocator, pairs: &[]PidPair, pid: i32, opts: PidTreeOptions): []PidEntry ! PidTreeError;`
- `export fn pidtreePidsFromPairs(alloc: std.mem.Allocator, pairs: &[]PidPair, pid: i32, include_root: bool): []i32 ! PidTreeError;`
- `export fn pidtree(alloc: std.mem.Allocator, pid: i32, opts: PidTreeOptions): []PidEntry ! PidTreeError;`
- `export fn pidtreePids(alloc: std.mem.Allocator, pid: i32, include_root: bool): []i32 ! PidTreeError;`
- `export fn pidtreeStr(alloc: std.mem.Allocator, pid_str: &[]u8, opts: PidTreeOptions): []PidEntry ! PidTreeError;`
- `export fn formatHelp(): &[]u8;`
- `export fn parseCliArgs(args: &[]&[]u8): CliConfig ! PidTreeError;`
- `export fn formatList(alloc: std.mem.Allocator, pids: &[]i32): []u8 ! PidTreeError;`
- `export fn formatBranchRec(alloc: std.mem.Allocator, tree: &std.AutoHashMapUnmanaged(i32, std.ArrayListUnmanaged(i32)), node: i32, branch: &[]u8, out: &mut std.ArrayListUnmanaged(u8)): void ! PidTreeError;`
- `export fn formatTree(alloc: std.mem.Allocator, entries: &[]PidEntry, root_pid: i32): []u8 ! PidTreeError;`
