[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# gix-glob

> 版本：`0.30.0` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

A crate of the gitoxide project dealing with glob pattern matching and search lists

## 安装与导入

```bash
cap add gix-glob
```

```cp
import { parse } from "gix-glob";
```

## 核心导出 API

- `export fn parse(text: &[]u8): Pattern?;`
