[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# simple-concat

> 版本：`1.0.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Super-minimalist version of concat-stream. Less than 15 lines! (npm simple-concat 1:1 port in pure CP)

## 安装与导入

```bash
cap add simple-concat
```

```cp
import { concatChunks } from "simple-concat";
```

## 核心导出 API

- `export fn concatChunks(allocator: std.mem.Allocator, chunks: &[]&[]u8): []u8 ! SimpleConcatError;`
- `export fn concat(allocator: std.mem.Allocator, chunks: &[]&[]u8): []u8 ! SimpleConcatError;`
