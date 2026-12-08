# util@0.12.5 (Agent Quickref)

> Node.js util module (format, inspect, debuglog, deprecate, types) in pure CP | License: MIT
> Import: `import { ... } from "util";` | Full types: `src/index.d.cp`

## Functions
- `export fn valueToString(allocator: std.mem.Allocator, v: JsValue): ![]u8;`
- `export fn valueToJson(allocator: std.mem.Allocator, v: JsValue, seen: &mut std.ArrayList(usize)): ![]u8;`
- `export fn format(allocator: std.mem.Allocator, args: &[]JsValue): ![]u8;`
- `export fn matchWildcardCI(pattern: &[]u8, text: &[]u8): bool;`
- `export fn debuglogEnabled(node_debug_env: &[]u8, section: &[]u8): bool;`
- `export fn formatDebuglog(allocator: std.mem.Allocator, node_debug_env: &[]u8, section: &[]u8, pid: u32, args: &[]JsValue): !([]u8)?;`
- `export fn timestamp(allocator: std.mem.Allocator, day: u8, month_zero_indexed: u8, hour: u8, minute: u8, second: u8): ![]u8;`
- `export fn extendProps(allocator: std.mem.Allocator, origin: &[]JsProp, add: &[]JsProp): ![]JsProp;`
- `export fn callbackifyWrapReason(reason: (&[]u8)?): &[]u8;`
