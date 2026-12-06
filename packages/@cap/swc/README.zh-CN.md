[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# @cap/swc

> 版本：`1.0.0` | 许可证：`Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

SWC (Speedy Web Compiler) native Rust C-ABI bindings & cap:task plugins for CP

## 安装与导入

```bash
cap add @cap/swc
```

```cp
import { version } from "@cap/swc";
```

## 核心导出 API

- `export fn version(): &[]u8;`
- `export fn transform(alloc: std.mem.Allocator, code: &[]u8, filename: &[]u8, opts_json: &[]u8): !SwcOutput;`
- `export fn minify(alloc: std.mem.Allocator, code: &[]u8, opts_json: &[]u8): !SwcOutput;`
- `export fn swcTransformVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;`
- `export fn swcMinifyVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;`
- `export fn swcTransformPlugin(): TaskPlugin;`
- `export fn swcMinifyPlugin(): TaskPlugin;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`swc@1.0.0`)，许可证：Apache-2.0
