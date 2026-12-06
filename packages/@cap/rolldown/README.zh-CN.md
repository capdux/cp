[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# @cap/rolldown

> 版本：`1.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Rolldown native Rust ES/CJS bundler C-ABI bindings for CP (zero Node.js required)

## 安装与导入

```bash
cap add @cap/rolldown
```

```cp
import { version } from "@cap/rolldown";
```

## 核心导出 API

- `export fn version(): &[]u8;`
- `export fn bundle(alloc: std.mem.Allocator, config_json: &[]u8): ![]u8;`
- `export fn bundleEntry(alloc: std.mem.Allocator, cwd: &[]u8, input: &[]u8, out_dir: &[]u8, minify: bool): ![]u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`rolldown@1.0.0`)，许可证：MIT
