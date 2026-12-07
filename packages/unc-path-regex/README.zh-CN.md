[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# unc-path-regex

> 版本：`0.1.2` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Regular expression for testing if a file path is a windows UNC file path.

## 安装与导入

```bash
cap add unc-path-regex
```

```cp
import { uncPathRegex } from "unc-path-regex";
```

## 核心导出 API

- `export fn uncPathRegex(): &[]u8;`
- `export fn matchUncPath(s: &[]u8): (&[]u8)?;`
- `export fn testUncPath(s: &[]u8): bool;`
