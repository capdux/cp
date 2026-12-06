# rc9@3.1.0 (Agent Quickref)

> Read/Write config couldn't be easier! (npm rc9 1:1 port in pure CP) | License: MIT
> Import: `import { ... } from "rc9";` | Full types: `src/index.d.cp`

## Functions
- `export fn withDefaults(options: RCOptions): ResolvedRCOptions;`
- `export fn withDefaultsName(name: &[]u8): ResolvedRCOptions;`
- `export fn trimWhitespace(s: &[]u8): &[]u8;`
- `export fn fromJsonValue(allocator: std.mem.Allocator, jv: std.json.Value): !RcValue;`
- `export fn destr(allocator: std.mem.Allocator, raw: &[]u8): !RcValue;`
- `export fn writeJsonValue(allocator: std.mem.Allocator, val: &RcValue, out: &mut std.ArrayListUnmanaged(u8)): !void;`
- `export fn flattenStep(allocator: std.mem.Allocator, obj: &RcObject, prev: (&[]u8)?, current_depth: usize, opts: FlattenOptions, output: &mut RcObject): !void;`
- `export fn flattenArrayStep(allocator: std.mem.Allocator, arr: &std.ArrayListUnmanaged(RcValue), prev: &[]u8, current_depth: usize, opts: FlattenOptions, output: &mut RcObject): !void;`
- `export fn flatten(allocator: std.mem.Allocator, target: &RcObject, opts: FlattenOptions): !RcObject;`
- `export fn parseArrayIndex(seg: &[]u8): usize?;`
- `export fn ensureArrayLen(allocator: std.mem.Allocator, arr: &mut std.ArrayListUnmanaged(RcValue), idx: usize): !void;`
- `export fn unflatten(allocator: std.mem.Allocator, target: &RcObject, opts: UnflattenOptions): !RcObject;`
- `export fn insertPath(allocator: std.mem.Allocator, obj: &mut RcObject, segs: &[]&[]u8, depth: usize, val: &RcValue, opts: UnflattenOptions): !void;`
- `export fn insertPathArray(allocator: std.mem.Allocator, arr: &mut std.ArrayListUnmanaged(RcValue), segs: &[]&[]u8, depth: usize, val: &RcValue, opts: UnflattenOptions): !void;`
- `export fn defu(allocator: std.mem.Allocator, source: &RcObject, defaults_obj: &RcObject): !RcObject;`
- `export fn parse(allocator: std.mem.Allocator, contents: &[]u8, options: RCOptions): !RcObject;`
- `export fn parseFile(allocator: std.mem.Allocator, path: &[]u8, options: RCOptions): !RcObject;`
- `export fn joinDirName(allocator: std.mem.Allocator, dir: &[]u8, name: &[]u8): ![]u8;`
- `export fn dirnameSlice(path: &[]u8): &[]u8;`
- `export fn getEnvSlice(name: [:0:const]u8): (&[]u8)?;`
- `export fn homeDir(): &[]u8;`
- `export fn userConfigDir(allocator: std.mem.Allocator): ![]u8;`
- `export fn read(allocator: std.mem.Allocator, options: RCOptions): !RcObject;`
- `export fn readUser(allocator: std.mem.Allocator, options: RCOptions): !RcObject;`
- *(+10 more in `src/index.d.cp`)*
