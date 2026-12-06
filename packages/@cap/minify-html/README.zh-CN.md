[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# @cap/minify-html

> 版本：`0.18.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

minify-html native Rust C-ABI bindings (HTML + inline JS/CSS minifier) & cap:task plugin for CP

## 安装与导入

```bash
cap add @cap/minify-html
```

```cp
import { version } from "@cap/minify-html";
```

## 核心导出 API

- `export fn version(): &[]u8;`
- `export fn minify(alloc: std.mem.Allocator, code: &[]u8, opts_json: &[]u8): ![]u8;`
- `export fn minifyHtmlVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;`
- `export fn minifyHtmlPlugin(): TaskPlugin;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`minify-html@0.18.1`)，许可证：MIT
