[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# @cap/oxipng

> 版本：`1.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

oxipng native Rust C-ABI bindings (lossless PNG optimizer) & cap:task plugin for CP

## 安装与导入

```bash
cap add @cap/oxipng
```

```cp
import { version } from "@cap/oxipng";
```

## 核心导出 API

- `export fn version(): &[]u8;`
- `export fn optimize(alloc: std.mem.Allocator, png_bytes: &[]u8, level: u8): ![]u8;`
- `export fn oxipngVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;`
- `export fn oxipngPlugin(): TaskPlugin;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`oxipng@1.0.0`)，许可证：MIT
