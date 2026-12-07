# superjson@2.2.7 (Agent Quickref)

> Safely serialize JavaScript expressions to a superset of JSON, which includes Dates, BigInts, Maps, Sets, RegExps, Errors, URLs, TypedArrays, and more | License: MIT
> Import: `import { ... } from "superjson";` | Full types: `src/index.d.cp`

## Functions
- `export fn materializePending(arena: std.mem.Allocator, pending: PendingAnnotations, prefix: &[]u8, out: &mut std.json.ObjectMap): !void;`
- `export fn makeJsonArray1(arena: std.mem.Allocator, a: std.json.Value): !std.json.Value;`
- `export fn makeJsonArray2(arena: std.mem.Allocator, a: std.json.Value, b: std.json.Value): !std.json.Value;`
- `export fn makeCompositeTag(arena: std.mem.Allocator, kind: &[]u8, name: &[]u8): !std.json.Value;`
- `export fn setSimpleLeaf(arena: std.mem.Allocator, out_ann: &mut (&mut PendingNode)?, tag: &[]u8): !void;`
- `export fn setCompositeLeaf(arena: std.mem.Allocator, out_ann: &mut (&mut PendingNode)?, kind: &[]u8, name: &[]u8): !void;`
- `export fn setContainerAnn(arena: std.mem.Allocator, out_ann: &mut (&mut PendingNode)?, tag: std.json.Value, inner: PendingAnnotations, has_inner: bool): !void;`
- `export fn formatFloatForJson(arena: std.mem.Allocator, f: f64): !std.json.Value;`
- `export fn parseSpecialFloat(jv: std.json.Value): f64;`
- `export fn superToSimpleJson(arena: std.mem.Allocator, val: SuperValue): !std.json.Value;`
- `export fn stringify(allocator: std.mem.Allocator, val: SuperValue): ![]u8;`
- `export fn parse(allocator: std.mem.Allocator, input: &[]u8): !ParsedSuperValue;`
