[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# unic-char-property

> Version: `0.9.0` | License: `MIT/Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

UNIC — Unicode Character Tools — Character Property taxonomy, contracts, CharDataTable, and comptime property builders — 1:1 port of crates.io/unic-char-property

## Install & Import

```bash
cap add unic-char-property
```

```cp
import { toAsciiLower } from "unic-char-property";
```

## Core Exported API

- `export enum PropertyKind`
- `export class PropertyMeta`
- `export class EnumVariantMeta`
- `export enum TableKind`
- `export class BinaryPropertyConfig`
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
## Upstream Source & License

- **Upstream**: `crates.io` (`unic-char-property@0.9.0`) (https://github.com/open-i18n/rust-unic/), License: MIT/Apache-2.0
