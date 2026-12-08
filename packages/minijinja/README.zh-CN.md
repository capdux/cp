[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# minijinja

> 版本：`3.1.0` | 许可证：`Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

A powerful but minimal dependency template engine for CP based on Jinja2 — 1:1 port of crates.io/minijinja@3.1.0

## 安装与导入

```bash
cap add minijinja
```

```cp
import { render } from "minijinja";
```

## 核心导出 API

- `export fn render(alloc: std.mem.Allocator, template_source: &[]u8, ctx: Val): Res([]u8);`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`minijinja@3.1.0`)，许可证：Apache-2.0
