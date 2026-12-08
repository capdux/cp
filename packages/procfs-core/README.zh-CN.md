[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# procfs-core

> 版本：`0.18.0` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Core data structures and parsers for Linux /proc filesystem — pure CP port of crates.io/procfs-core

## 安装与导入

```bash
cap add procfs-core
```

```cp
import { readProcFile } from "procfs-core";
```

## 核心导出 API

- `export fn readProcFile(path: &[]u8): (&[]u8)?;`
