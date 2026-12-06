[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# chunked-transfer

> 版本：`1.5.0` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Encoder and decoder for HTTP chunked transfer coding (RFC 7230 § 4.1) — 1:1 port of crates.io/chunked_transfer

## 安装与导入

```bash
cap add chunked-transfer
```

```cp
import { isAsciiWhitespace } from "chunked-transfer";
```

## 核心导出 API

- `export fn isAsciiWhitespace(b: u8): bool;`
- `export fn hexDigitValue(b: u8): u8?;`
- `export fn parseHexChunkSize(bytes: &[]u8): usize ! ChunkedError;`
- `export fn formatHexHeader(value: usize, out: []u8): usize;`
- `export fn encodeChunked(data: &[]u8, chunk_size: usize): []u8 ! ChunkedError;`
- `export fn decodeChunked(encoded: &[]u8): []u8 ! ChunkedError;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`chunked_transfer@1.5.0`)，许可证：MIT OR Apache-2.0
