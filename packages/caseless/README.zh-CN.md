[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# caseless

> 版本：`0.12.0` | 许可证：`Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Caseless object set/get/has, very useful when working with HTTP headers.

## 安装与导入

```bash
cap add caseless
```

```cp
import { caseless } from "caseless";
```

## 核心导出 API

- `export fn caseless(allocator: std.mem.Allocator): Caseless;`
- `export fn httpify(allocator: std.mem.Allocator, initial_headers: &[]HeaderEntry): !Httpified;`
