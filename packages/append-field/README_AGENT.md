# append-field@2.0.0 (Agent Quickref)

> A W3C HTML JSON forms spec compliant field appender for form-urlencoded and multipart/form-data parsers. | License: MIT
> Import: `import { ... } from "append-field";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum StepType`
- `export enum ValueKind`

## Functions
- `export fn valueType(val: &FieldValue): ValueKind;`
- `export fn makeFailurePath(alloc: std.mem.Allocator, key: &[]u8): ![]PathStep;`
- `export fn parsePath(alloc: std.mem.Allocator, key: &[]u8): ![]PathStep;`
- `export fn ensureSlot(alloc: std.mem.Allocator, context: &mut FieldValue, step: PathStep): !&mut FieldValue;`
- `export fn setLastValue(alloc: std.mem.Allocator, context: &mut FieldValue, step: PathStep, entry_value: &[]u8): !&mut FieldValue;`
- `export fn setValue(alloc: std.mem.Allocator, context: &mut FieldValue, step: PathStep, entry_value: &[]u8): !&mut FieldValue;`
- `export fn appendField(alloc: std.mem.Allocator, store: &mut FieldValue, key: &[]u8, value: &[]u8): !void;`
