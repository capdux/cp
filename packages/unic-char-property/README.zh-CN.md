[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# unic-char-property

> 版本：`0.9.0` | 许可证：`MIT/Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

UNIC — Unicode Character Tools — Character Property taxonomy, contracts, CharDataTable, and comptime property builders — 1:1 port of crates.io/unic-char-property

## 安装与导入

```bash
cap add unic-char-property
```

```cp
import { toAsciiLower } from "unic-char-property";
```

## 核心导出 API

- `export enum PropertyKind`
- `export enum TableKind`
- `export fn toAsciiLower(b: u8): u8;`
- `export fn eqIgnoreAsciiCase(a: &[]u8, b: &[]u8): bool;`
- `export fn binaryAbbrName(val: bool): &[]u8;`
- `export fn binaryLongName(val: bool): &[]u8;`
- `export fn binaryHumanName(val: bool): &[]u8;`
- `export fn parseBinaryStr(s: &[]u8): !bool;`
- `export fn isNumericPropertyValueType(comptime T: type): bool;`
- `export fn assertCharProperty(comptime P: type);`
- `export fn assertPartialCharProperty(comptime P: type);`
- `export fn assertTotalCharProperty(comptime P: type);`
- `export fn assertEnumeratedCharProperty(comptime P: type);`
- `export fn assertBinaryCharProperty(comptime P: type);`
- `export fn assertNumericCharProperty(comptime P: type, comptime NumT: type);`
- `export fn assertCustomCharProperty(comptime P: type);`
- `export fn DirectEntry(comptime V: type): type;`
- `export fn RangeEntry(comptime V: type): type;`
- `export fn CharDataTable(comptime V: type): type;`
- `export fn CharDataTableIter(comptime V: type): type;`
- `export fn BinaryProperty(comptime cfg: BinaryPropertyConfig): type;`
- `export fn EnumeratedProperty(comptime EnumT: type, comptime prop_abbr: &[]u8, comptime prop_long: &[]u8, comptime prop_human: &[]u8, comptime variants: &[]EnumVariantMeta(EnumT)): type;`
- `export fn NumericProperty(comptime NumT: type, comptime prop_abbr: &[]u8, comptime prop_long: &[]u8, comptime prop_human: &[]u8, comptime default_val: NumT, comptime table: CharDataTable(NumT)): type;`
- `export fn CustomProperty(comptime ValT: type, comptime prop_abbr: &[]u8, comptime prop_long: &[]u8, comptime prop_human: &[]u8, comptime table: CharDataTable(ValT)): type;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`unic-char-property@0.9.0`)，许可证：MIT/Apache-2.0
