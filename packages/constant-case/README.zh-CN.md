[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# constant-case

> 版本：`4.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Transform into a upper case string with an underscore between words

## 安装与导入

```bash
cap add constant-case
```

```cp
import { constantCase } from "constant-case";
```

## 核心导出 API

- `export fn constantCase(alloc: std.mem.Allocator, input: &[]u8, options: Options): ![]u8;`
