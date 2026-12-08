# getset@0.1.7 (Agent Quickref)

> Code generator for struct getters, copy getters, clone getters, mutable getters, setters, and builder with-setters (migrated from crates.io/getset) | License: MIT
> Import: `import { ... } from "getset";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum GenMode`

## Functions
- `export fn methodNameForField(allocator: std.mem.Allocator, field_name: &[]u8, params: GenParams): ![]u8;`
- `export fn generateMethod(allocator: std.mem.Allocator, field: FieldSpec, params: GenParams): ![]u8;`
- `export fn generateImpl(allocator: std.mem.Allocator, spec: StructSpec, mode: GenMode): ![]u8;`
- `export fn generateAll(allocator: std.mem.Allocator, spec: StructSpec): ![]u8;`
- `export fn parseGetsetAttr(allocator: std.mem.Allocator, raw_args: &[]u8): !std.ArrayListUnmanaged(GenParams);`
- `export fn fieldHasAccessor(spec: StructSpec, field: FieldSpec, mode: GenMode): bool;`
- `export fn countGeneratedMethods(spec: StructSpec): usize;`
- `export fn hasConflictingGetters(field: FieldSpec): bool;`
- `export fn validateStructSpec(spec: StructSpec): !void;`
- `export fn generateCpMethods(allocator: std.mem.Allocator, spec: StructSpec): ![]u8;`
- `export fn listMethodNames(allocator: std.mem.Allocator, spec: StructSpec): !std.ArrayListUnmanaged([]u8);`
- `export fn freeMethodNames(allocator: std.mem.Allocator, names: &mut std.ArrayListUnmanaged([]u8));`
- `export fn isPublicVisibility(vis: &[]u8): bool;`
- `export fn isCrateVisibility(vis: &[]u8): bool;`
- `export fn formatDeriveHeader(allocator: std.mem.Allocator, modes: &[]GenMode): ![]u8;`
- `export fn formatGetsetAttr(allocator: std.mem.Allocator, params: &[]GenParams): ![]u8;`
- `export fn deriveGetters(allocator: std.mem.Allocator, spec: StructSpec): ![]u8;`
- `export fn deriveCopyGetters(allocator: std.mem.Allocator, spec: StructSpec): ![]u8;`
- `export fn deriveCloneGetters(allocator: std.mem.Allocator, spec: StructSpec): ![]u8;`
- `export fn deriveMutGetters(allocator: std.mem.Allocator, spec: StructSpec): ![]u8;`
- `export fn deriveSetters(allocator: std.mem.Allocator, spec: StructSpec): ![]u8;`
- `export fn deriveWithSetters(allocator: std.mem.Allocator, spec: StructSpec): ![]u8;`
- `export fn pubGetSetParams(): [2]GenParams;`
- `export fn pubCopySetWithParams(): [3]GenParams;`
- *(+18 more in `src/index.d.cp`)*
