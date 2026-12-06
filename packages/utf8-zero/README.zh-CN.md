[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# utf8-zero

> 版本：`0.8.1` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Zero-copy, incremental UTF-8 decoding with error handling (decode, Incomplete, LossyDecoder, BufReadDecoder) — 1:1 port of crates.io/utf8-zero

## 安装与导入

```bash
cap add utf8-zero
```

```cp
import { validateUtf8 } from "utf8-zero";
```

## 核心导出 API

- `export enum CompleteOffsetStatus`
- `export enum DecodeErrorKind`
- `export enum BufReadIoError`
- `export enum BufReadDecoderErrorKind`
- `export enum BytesSource`
- `export fn validateUtf8(input: &[]u8): Utf8Error?;`
- `export fn decode(input: &[]u8): DecodeResult;`
- `export fn decodeStr(input: string): DecodeResult;`
- `export fn decodeLossy(input: &[]u8, out: []u8): string;`
- `export fn appendStr(out: []u8, start: usize, s: string): usize;`
- `export fn appendUsize(out: []u8, start: usize, val: usize): usize;`
- `export fn appendHexSlice(out: []u8, start: usize, bytes: &[]u8): usize;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`utf8-zero@0.8.1`)，许可证：MIT OR Apache-2.0
