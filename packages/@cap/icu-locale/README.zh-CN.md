[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# @cap/icu-locale

> 版本：`2.4.0` | 许可证：`Unicode-3.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

ICU4X icu_locale native Rust C-ABI bindings (BCP-47 canonicalization, maximize/minimize likely subtags) for CP

## 安装与导入

```bash
cap add @cap/icu-locale
```

```cp
import { version } from "@cap/icu-locale";
```

## 核心导出 API

- `export error IcuLocaleError { InvalidLocale, OutOfMemory }`
- `export fn version(): &[]u8;`
- `export fn canonicalize(alloc: std.mem.Allocator, tag: &[]u8): ![]u8;`
- `export fn maximize(alloc: std.mem.Allocator, tag: &[]u8): ![]u8;`
- `export fn minimize(alloc: std.mem.Allocator, tag: &[]u8): ![]u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`icu_locale@2.4.0`)（https://github.com/unicode-org/icu4x），许可证：Unicode-3.0
