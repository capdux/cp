[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# getset

> 版本：`0.1.7` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Code generator for struct getters, copy getters, clone getters, mutable getters, setters, and builder with-setters (migrated from crates.io/getset)

## 安装与导入

```bash
cap add getset
```

```cp
import { methodNameForField } from "getset";
```

## 核心导出 API

- `export enum GenMode`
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
- `export fn pubCloneMutParams(): [2]GenParams;`
- `export fn isRawIdent(name: &[]u8): bool;`
- `export fn stripRawIdent(name: &[]u8): &[]u8;`
- `export fn methodReturnType(allocator: std.mem.Allocator, field_ty: &[]u8, mode: GenMode): ![]u8;`
- `export fn isGenericStruct(spec: StructSpec): bool;`
- `export fn fieldCount(spec: StructSpec): usize;`
- `export fn findField(spec: StructSpec, field_name: &[]u8): FieldSpec?;`
- `export fn hasGlobalDefaults(spec: StructSpec): bool;`
- `export fn activeParamCount(field: FieldSpec): usize;`
- `export fn requiresMutSelf(mode: GenMode): bool;`
- `export fn consumesSelf(mode: GenMode): bool;`
- `export fn receiverSyntax(mode: GenMode): &[]u8;`
- `export fn defaultDocForMethod(allocator: std.mem.Allocator, field_name: &[]u8, mode: GenMode): ![]u8;`
- `export fn isExplicitlySkipped(field: FieldSpec, mode: GenMode): bool;`
- `export fn documentedFieldCount(spec: StructSpec): usize;`
- `export fn hasWhereClause(spec: StructSpec): bool;`
- 完整签名请参阅 [src/index.d.cp](./src/index.d.cp)
