[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# is-unc-path

> 版本：`1.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Returns true if a filepath is a windows UNC file path.

## 安装与导入

```bash
cap add is-unc-path
```

```cp
import { isUncPath } from "is-unc-path";
```

## 核心导出 API

- `export fn isUncPath(filepath: &[]u8): bool;`
- `export fn isUncPathOpt(filepath: (&[]u8)?): !bool;`
