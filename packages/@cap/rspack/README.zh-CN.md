[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# @cap/rspack

> 版本：`1.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Rspack native Rust bundler C-ABI bindings & cap:task integration for CP (zero Node.js required)

## 安装与导入

```bash
cap add @cap/rspack
```

```cp
import { version } from "@cap/rspack";
```

## 核心导出 API

- `export fn version(): &[]u8;`
- `export fn build(alloc: std.mem.Allocator, config_json: &[]u8): ![]u8;`
- `export fn bundleEntry(alloc: std.mem.Allocator, context_dir: &[]u8, entry: &[]u8, out_dir: &[]u8, out_filename: &[]u8, sourcemap: bool): ![]u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`rspack@1.0.0`)，许可证：MIT
