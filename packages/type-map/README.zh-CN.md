[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# type-map

> 版本：`0.5.1` | 许可证：`MIT/Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

A typesafe store which can store one value of each type — 1:1 port of crates.io/type-map

## 安装与导入

```bash
cap add type-map
```

```cp
import { typeIdOf } from "type-map";
```

## 核心导出 API

- `export fn typeIdOf(comptime T: type): TypeId;`
- `export fn OccupiedEntry(comptime T: type): type;`
- `export fn VacantEntry(comptime T: type): type;`
- `export fn Entry(comptime T: type): type;`
