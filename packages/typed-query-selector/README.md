[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# typed-query-selector

> Version: `2.12.4` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Typed CSS querySelector / querySelectorAll selector parser and DOM element interface resolver (ported from npm/typed-query-selector@2.12.4)

## Install & Import

```bash
cap add typed-query-selector
```

```cp
import { tagNameToInterface } from "typed-query-selector";
```

## Core Exported API

- `export enum ElementInterface`
- `export class ParsedSelector`
- `export fn tagNameToInterface(tag: &[]u8): ElementInterface;`
- `export fn isCombinatorByte(b: u8): bool;`
- `export fn isTagChar(b: u8): bool;`
- `export fn parseSelector(selector: &[]u8): ParsedSelector;`
- `export fn parseSelectorList(selector_list: &[]u8): ElementInterface;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`typed-query-selector@2.12.4`) (https://github.com/g-plane/typed-query-selector), License: MIT
