[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# derive-getters

> 版本：`0.5.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Simple boilerplate #[derive(Getters)] and #[derive(Dissolve)] generator (CP port of crates.io/derive-getters)

## 安装与导入

```bash
cap add derive-getters
```

```cp
import { getters } from "derive-getters";
```

## 核心导出 API

- `export fn getters(allocator: std.mem.Allocator, input: DeriveInput): ![]u8;`
- `export fn gettersAutoCopy(allocator: std.mem.Allocator, input: DeriveInput): ![]u8;`
- `export fn dissolve(allocator: std.mem.Allocator, input: DeriveInput): ![]u8;`
- `export fn deriveBoth(allocator: std.mem.Allocator, input: DeriveInput, auto_copy: bool): ![]u8;`
- `export fn countGeneratedGetters(input: DeriveInput): usize;`
