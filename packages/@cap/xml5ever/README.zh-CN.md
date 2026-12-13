[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# @cap/xml5ever

> 版本：`1.0.0` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

xml5ever native Rust Servo XML5 streaming parser C-ABI bindings for CP

## 安装与导入

```bash
cap add @cap/xml5ever
```

```cp
import { version } from "@cap/xml5ever";
```

## 核心导出 API

- `export error Xml5everError { ParseFailed, OutOfMemory }`
- `export fn version(): &[]u8;`
- `export fn tokenize(alloc: std.mem.Allocator, xml: &[]u8): ![]u8;`
- `export fn extractText(alloc: std.mem.Allocator, xml: &[]u8): ![]u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`xml5ever@0.40.0`)（https://github.com/servo/html5ever），许可证：MIT OR Apache-2.0
