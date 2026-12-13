[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# get-own-enumerable-property-symbols

> 版本：`4.0.0` | 许可证：`ISC` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Return an object's own enumerable symbol properties (ported from npm/get-own-enumerable-property-symbols@4.0.0)

## 安装与导入

```bash
cap add get-own-enumerable-property-symbols
```

```cp
import { getOwnEnumerablePropertySymbols } from "get-own-enumerable-property-symbols";
```

## 核心导出 API

- `export class SymbolProperty`
- `export fn getOwnEnumerablePropertySymbols(allocator: std.mem.Allocator, props: &[]SymbolProperty): ![]SymbolProperty;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`get-own-enumerable-property-symbols@4.0.0`)（https://github.com/mightyiam/get-own-enumerable-property-symbols），许可证：ISC
