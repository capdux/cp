[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# html-url-attributes

> 版本：`3.0.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

HTML URL properties and applicable element tag names (npm html-url-attributes 1:1 port in pure CP)

## 安装与导入

```bash
cap add html-url-attributes
```

```cp
import { strEq } from "html-url-attributes";
```

## 核心导出 API

- `export fn strEq(a: &[]u8, b: &[]u8): bool;`
- `export fn asciiLower(c: u8): u8;`
- `export fn strEqIgnoreCase(a: &[]u8, b: &[]u8): bool;`
- `export fn getUrlAttributes(): &[]UrlAttributeEntry;`
- `export fn lookupUrlAttribute(attrName: &[]u8): UrlAttributeEntry?;`
- `export fn isUrlAttributeName(attrName: &[]u8): bool;`
- `export fn getUrlAttributeElements(attrName: &[]u8): (&[]&[]u8)?;`
- `export fn isUrlAttributeForElement(attrName: &[]u8, tagName: &[]u8): bool;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`html-url-attributes@3.0.1`)，许可证：MIT
