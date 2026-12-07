[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# field-offset

> 版本：`0.3.6` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Safe pointer-to-member implementation for type-safe struct field offsets and pointer/reference projection

## 安装与导入

```bash
cap add field-offset
```

```cp
import { isPinAllowed } from "field-offset";
```

## 核心导出 API

- `export fn isPinAllowed(comptime PinFlag: type): bool;`
- `export fn CombinedPinFlag(comptime PinA: type, comptime PinB: type): type;`
- `export fn Pin(comptime Ptr: type): type;`
- `export fn validateFieldBounds(comptime T: type, comptime U: type, offset: usize): bool;`
- `export fn FieldType(comptime T: type, comptime field_name: &[]u8): type;`
- `export fn FieldOffset(comptime T: type, comptime U: type, comptime PinFlag: type): type;`
- `export fn UnpinnedOffset(comptime T: type, comptime U: type): type;`
- `export fn PinnedOffset(comptime T: type, comptime U: type): type;`
- `export fn offsetOf(comptime T: type, comptime field_name: &[]u8): FieldOffset(T, @FieldType(T, field_name), NotPinned);`
- `export fn offsetOfPinned(comptime T: type, comptime field_name: &[]u8): FieldOffset(T, @FieldType(T, field_name), AllowPin);`
- `export fn offsetOfNested(comptime T: type, comptime outer_field: &[]u8, comptime inner_field: &[]u8): FieldOffset(T, @FieldType(@FieldType(T, outer_field), inner_field), NotPinned);`
- `export fn offsetOfNestedPinned(comptime T: type, comptime outer_field: &[]u8, comptime inner_field: &[]u8): FieldOffset(T, @FieldType(@FieldType(T, outer_field), inner_field), AllowPin);`
