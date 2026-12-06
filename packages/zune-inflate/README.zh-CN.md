[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# zune-inflate

> 版本：`0.2.54` | 许可证：`MIT OR Apache-2.0 OR Zlib` | 类型声明：[src/index.d.cp](./src/index.d.cp)

A heavily optimized pure-CP Deflate, Zlib, and Gzip decompressor (DeflateDecoder, DeflateOptions, DeflateEncoder) — 1:1 port of crates.io/zune-inflate

## 安装与导入

```bash
cap add zune-inflate
```

```cp
import { inflateDeflate } from "zune-inflate";
```

## 核心导出 API

- `export fn inflateDeflate(data: &[]u8): InflateResult;`
- `export fn inflateZlib(data: &[]u8): InflateResult;`
- `export fn inflateGzip(data: &[]u8): InflateResult;`
- `export fn inflateZlibWithOptions(data: &[]u8, options: DeflateOptions): InflateResult;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`zune-inflate@0.2.54`)，许可证：MIT OR Apache-2.0 OR Zlib
