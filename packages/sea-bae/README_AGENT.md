# sea-bae@0.2.2 (Agent Quickref)

> #[derive(FromAttributes)] attribute parser codegen and runtime key-value/switch parser (CP port of crates.io/sea-bae) | License: MIT
> Import: `import { ... } from "sea-bae";` | Full types: `src/index.d.cp`

## Types & Constants
- `export class FieldSpec`
- `export class StructSpec`
- `export class ParsedArg`

## Functions
- `export fn toSnakeCase(allocator: std.mem.Allocator, name: &[]u8): ![]u8;`
- `export fn extractOptionInnerType(ty: &[]u8): (&[]u8)?;`
- `export fn fieldIsOptional(field: FieldSpec): bool;`
- `export fn fieldIsSwitch(field: FieldSpec): bool;`
- `export fn formatSupportedArgs(allocator: std.mem.Allocator, fields: &[]FieldSpec): ![]u8;`
- `export fn deriveFromAttributes(allocator: std.mem.Allocator, spec: StructSpec): ![]u8;`
- `export fn parseAttributeBody(allocator: std.mem.Allocator, spec: StructSpec, body: &[]u8): ![]ParsedArg;`
- `export fn findArgValue(args: &[]ParsedArg, key: &[]u8): (&[]u8)?;`
- `export fn hasArg(args: &[]ParsedArg, key: &[]u8): bool;`
- `export fn tryFromAttributes(allocator: std.mem.Allocator, spec: StructSpec, attrs: &[]&[]u8): !([]ParsedArg)?;`
- `export fn fromAttributes(allocator: std.mem.Allocator, spec: StructSpec, attrs: &[]&[]u8): ![]ParsedArg;`
