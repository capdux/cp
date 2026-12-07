[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# sentence-case

> 版本：`4.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Transform into a lower case with spaces between words, then capitalize the string

## 安装与导入

```bash
cap add sentence-case
```

```cp
import { sentenceCase } from "sentence-case";
```

## 核心导出 API

- `export fn sentenceCase(alloc: std.mem.Allocator, input: &[]u8, options: Options): ![]u8;`
