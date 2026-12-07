[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# float-ord

> 版本：`0.3.2` | 许可证：`MIT / Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Order floating point numbers into a total ordering with equality, comparison, hashing, and in-place sorting

## 安装与导入

```bash
cap add float-ord
```

```cp
import { FloatOrd } from "float-ord";
```

## 核心导出 API

- `export fn FloatOrd(comptime T: type): type;`
- `export fn sort(comptime T: type, v: []T);`
