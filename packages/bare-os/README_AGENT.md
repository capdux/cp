# bare-os@3.9.4 (Agent Quickref)

> Low-level operating system utilities for Bare / CP | License: Apache-2.0
> Import: `import { ... } from "bare-os";` | Full types: `src/index.d.cp`

## Functions
- `export fn platform(): &[]u8;`
- `export fn arch(): &[]u8;`
- `export fn endianness(): &[]u8;`
- `export fn osType(allocator: std.mem.Allocator): ![]u8;`
- `export fn release(allocator: std.mem.Allocator): ![]u8;`
- `export fn version(allocator: std.mem.Allocator): ![]u8;`
- `export fn machine(allocator: std.mem.Allocator): ![]u8;`
- `export fn hostname(allocator: std.mem.Allocator): ![]u8;`
- `export fn pid(): i32;`
- `export fn ppid(): i32;`
- `export fn uid(): u32;`
- `export fn gid(): u32;`
- `export fn availableParallelism(): usize;`
- `export fn memPageSize(): usize;`
- `export fn tmpdir(allocator: std.mem.Allocator): ![]u8;`
- `export fn homedir(allocator: std.mem.Allocator): ![]u8;`
- `export fn cwd(allocator: std.mem.Allocator): ![]u8;`
- `export fn chdir(dir: &[]u8): !void;`
- `export fn signalFromName(name: &[]u8): i32?;`
- `export fn kill(target_pid: i32, sig: i32): !void;`
- `export fn killByName(target_pid: i32, sig_name: &[]u8): !void;`
- `export fn cpuUsageDiff(current: CpuUsage, previous: CpuUsage?): CpuUsage;`
- `export fn validateNoNullBytes(value: &[]u8): !void;`
- `export fn validateProcessTitle(title: &[]u8): !void;`
- *(+7 more in `src/index.d.cp`)*
