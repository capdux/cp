[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# web-atoms

> 版本：`0.3.0` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

HTML5/SVG/MathML/XML namespace atoms, C1 replacements, and complete 2,231-entry named character references table (CP port of crates.io/web_atoms)

## 安装与导入

```bash
cap add web-atoms
```

```cp
import { c1Replacement } from "web-atoms";
```

## 核心导出 API

- `export class NamespaceEntry`
- `export class CodepointPair`
- `export class QualName`
- `export fn c1Replacement(cp: u32): u21?;`
- `export fn namespaceUrl(prefix: &[]u8): (&[]u8)?;`
- `export fn namespacePrefix(url: &[]u8): (&[]u8)?;`
- `export fn entryAt(idx: usize): NamedEntityEntry;`
- `export fn lookupNamedEntity(name_no_amp: &[]u8): CodepointPair?;`
- `export fn lookupNamedEntityAny(name: &[]u8): CodepointPair?;`
- `export fn isNamedEntityPrefix(prefix_no_amp: &[]u8): bool;`
- `export fn getNamedEntityOrPrefix(key_no_amp: &[]u8): CodepointPair?;`
