[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# num-order

> 版本：`1.2.0` | 许可证：`Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Numerically consistent cross-type Eq, Ord, and Hash across signed/unsigned ints, floats, rationals, and complex numbers — 1:1 port of crates.io/num-order

## 安装与导入

```bash
cap add num-order
```

```cp
import { NumOrd } from "num-order";
```

## 核心导出 API

- `export fn NumOrd(comptime T: type): type;`
- `export fn sortNums(comptime T: type, items: []T);`
- `export fn minNum(comptime T: type, a: T, b: T): T;`
- `export fn maxNum(comptime T: type, a: T, b: T): T;`
- `export fn clampNum(comptime T: type, val: T, lo: T, hi: T): T;`
