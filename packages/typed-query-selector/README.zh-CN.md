[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# typed-query-selector

> 版本：`2.12.4` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Typed CSS querySelector / querySelectorAll selector parser and DOM element interface resolver (ported from npm/typed-query-selector@2.12.4)

## 安装与导入

```bash
cap add typed-query-selector
```

```cp
import { tagNameToInterface } from "typed-query-selector";
```

## 核心导出 API

- `export enum ElementInterface`
- `export class ParsedSelector`
- `export fn tagNameToInterface(tag: &[]u8): ElementInterface;`
- `export fn isCombinatorByte(b: u8): bool;`
- `export fn isTagChar(b: u8): bool;`
- `export fn parseSelector(selector: &[]u8): ParsedSelector;`
- `export fn parseSelectorList(selector_list: &[]u8): ElementInterface;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`typed-query-selector@2.12.4`)（https://github.com/g-plane/typed-query-selector），许可证：MIT
