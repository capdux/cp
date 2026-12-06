[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# @cap/mdx

> 版本：`1.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

mdxjs-rs native Rust C-ABI bindings (MDX to JSX/JS compiler) & cap:task plugin for CP

## 安装与导入

```bash
cap add @cap/mdx
```

```cp
import { version } from "@cap/mdx";
```

## 核心导出 API

- `export fn version(): &[]u8;`
- `export fn compile(alloc: std.mem.Allocator, code: &[]u8, opts_json: &[]u8): !MdxOutput;`
- `export fn mdxVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;`
- `export fn mdxPlugin(): TaskPlugin;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`mdxjs@1.0.0`)，许可证：MIT
