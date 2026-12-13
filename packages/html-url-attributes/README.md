[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# html-url-attributes

> Version: `3.0.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

HTML URL properties and applicable element tag names (npm html-url-attributes 1:1 port in pure CP)

## Install & Import

```bash
cap add html-url-attributes
```

```cp
import { strEq } from "html-url-attributes";
```

## Core Exported API

- `export class UrlAttributeEntry`
- `export fn strEq(a: &[]u8, b: &[]u8): bool;`
- `export fn asciiLower(c: u8): u8;`
- `export fn strEqIgnoreCase(a: &[]u8, b: &[]u8): bool;`
- `export fn getUrlAttributes(): &[]UrlAttributeEntry;`
- `export fn lookupUrlAttribute(attrName: &[]u8): UrlAttributeEntry?;`
- `export fn isUrlAttributeName(attrName: &[]u8): bool;`
- `export fn getUrlAttributeElements(attrName: &[]u8): (&[]&[]u8)?;`
- `export fn isUrlAttributeForElement(attrName: &[]u8, tagName: &[]u8): bool;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`html-url-attributes@3.0.1`) (https://github.com/rehypejs/rehype-minify), License: MIT
