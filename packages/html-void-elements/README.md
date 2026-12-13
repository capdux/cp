[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# html-void-elements

> Version: `3.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

List of HTML void tag names (npm html-void-elements 1:1 port in pure CP)

## Install & Import

```bash
cap add html-void-elements
```

```cp
import { asciiLower } from "html-void-elements";
```

## Core Exported API

- `export fn asciiLower(c: u8): u8;`
- `export fn strEq(a: &[]u8, b: &[]u8): bool;`
- `export fn strEqIgnoreCase(a: &[]u8, b: &[]u8): bool;`
- `export fn getHtmlVoidElements(): &[]&[]u8;`
- `export fn isHtmlVoidElement(tagName: &[]u8): bool;`
- `export fn isHtmlVoidElementIgnoreCase(tagName: &[]u8): bool;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`html-void-elements@3.0.0`) (https://github.com/wooorm/html-void-elements), License: MIT
