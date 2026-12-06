[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# @cap/biome

> 版本：`1.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Biome native Rust JS/TS/JSX/TSX/JSON formatter C-ABI bindings & cap:task plugin for CP

## 安装与导入

```bash
cap add @cap/biome
```

```cp
import { version } from "@cap/biome";
```

## 核心导出 API

- `export fn version(): &[]u8;`
- `export fn formatJs(alloc: std.mem.Allocator, code: &[]u8, filename: &[]u8): ![]u8;`
- `export fn formatJson(alloc: std.mem.Allocator, code: &[]u8): ![]u8;`
- `export fn isJsLikeExt(ext: &[]u8): bool;`
- `export fn biomeFormatVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;`
- `export fn biomeFormatPlugin(): TaskPlugin;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`biome_js_formatter@1.0.0`)，许可证：MIT
