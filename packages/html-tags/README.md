[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# html-tags

> Version: `5.1.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

List of standard HTML tags and void HTML tags in pure CP (1:1 port of sindresorhus/html-tags)

## Install & Import

```bash
cap add html-tags
```

```cp
import { containsSorted } from "html-tags";
```

## Core Exported API

- `export fn containsSorted(list: &[]&[]u8, tag: &[]u8): bool;`
- `export fn isHtmlTag(tag: &[]u8): bool;`
- `export fn isVoidHtmlTag(tag: &[]u8): bool;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`html-tags@5.1.0`) (https://github.com/sindresorhus/html-tags), License: MIT
