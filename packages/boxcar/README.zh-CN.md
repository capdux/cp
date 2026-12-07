[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# boxcar

> 版本：`0.2.14` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Lock-free concurrent append-only Vec with bucketed power-of-two storage — 1:1 port of crates.io/boxcar

## 安装与导入

```bash
cap add boxcar
```

```cp
import { Vec } from "boxcar";
```

## 核心导出 API

- `export fn Vec(comptime T: type): type;`
- `export fn Iter(comptime T: type): type;`
- `export fn IterMut(comptime T: type): type;`
- `export fn ValuesIter(comptime T: type): type;`
- `export fn IntoIter(comptime T: type): type;`
