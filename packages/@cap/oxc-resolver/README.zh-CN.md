[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# @cap/oxc-resolver

> 版本：`11.25.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

oxc_resolver native Rust C-ABI bindings (ESM/CJS/TypeScript/package.json exports module resolution) for CP

## 安装与导入

```bash
cap add @cap/oxc-resolver
```

```cp
import { version } from "@cap/oxc-resolver";
```

## 核心导出 API

- `export fn version(): &[]u8;`
- `export fn resolve(alloc: std.mem.Allocator, dir: &[]u8, specifier: &[]u8): ![]u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`oxc_resolver@11.25.0`)，许可证：MIT
