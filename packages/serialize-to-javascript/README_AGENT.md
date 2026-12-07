# serialize-to-javascript@0.1.2 (Agent Quickref)

> XSS-safe JavaScript literal serializer and template renderer (Serialized, Options, RawValue, serialize, raw, jsonEscape, renderTemplate) — 1:1 port of crates.io/serialize-to-javascript | License: MIT OR Apache-2.0
> Import: `import { ... } from "serialize-to-javascript";` | Full types: `src/index.d.cp`

## Functions
- `export fn estimatedCapacity(json_val: RawValue, options: Options): usize;`
- `export fn escapeJsonParse(alloc: std.mem.Allocator, json_val: RawValue, options: Options): Serialized ! SerializeError;`
- `export fn jsonEscape(alloc: std.mem.Allocator, input: &[]u8): []u8 ! SerializeError;`
- `export fn raw(alloc: std.mem.Allocator, js_code: &[]u8): Serialized ! SerializeError;`
- `export fn serialize(alloc: std.mem.Allocator, value: auto, options: Options): Serialized ! SerializeError;`
- `export fn toJsonString(alloc: std.mem.Allocator, value: auto): []u8 ! SerializeError;`
- `export fn quoteToOwnedJson(alloc: std.mem.Allocator, s: &[]u8): []u8 ! SerializeError;`
- `export fn renderTemplate(alloc: std.mem.Allocator, template: &[]u8, fields: &[]TemplateField, options: Options): Serialized ! SerializeError;`
- `export fn replaceAllAlloc(alloc: std.mem.Allocator, haystack: &[]u8, needle: &[]u8, repl: &[]u8): []u8 ! SerializeError;`
