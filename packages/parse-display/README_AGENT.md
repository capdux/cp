# parse-display@0.11.0 (Agent Quickref)

> Format-template Display/FromStr parser and formatter with case-style conversion and FromStrRegex type inference (migrated from crates.io/parse-display) | License: MIT OR Apache-2.0
> Import: `import { ... } from "parse-display";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum SegmentKind`

## Functions
- `export fn formatTemplate(allocator: std.mem.Allocator, fmt_str: &[]u8, bindings: &[]FieldBinding): ![]u8;`
- `export fn parseTemplate(allocator: std.mem.Allocator, fmt_str: &[]u8, input: &[]u8): !std.ArrayListUnmanaged(FieldBinding);`
- `export fn parseBindingInt(comptime T: type, bindings: &[]FieldBinding, field_name: &[]u8): !T;`
- `export fn parseBindingFloat(comptime T: type, bindings: &[]FieldBinding, field_name: &[]u8): !T;`
- `export fn parseBindingBool(bindings: &[]FieldBinding, field_name: &[]u8): !bool;`
- `export fn lookupBindingByName(bindings: &[]FieldBinding, name: &[]u8): (&[]u8)?;`
- `export fn lookupBinding(bindings: &[]FieldBinding, key: &[]u8, pos_idx: usize): (&[]u8)?;`
