[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# utf8-zero

> Version: `0.8.1` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Zero-copy, incremental UTF-8 decoding with error handling (decode, Incomplete, LossyDecoder, BufReadDecoder) — 1:1 port of crates.io/utf8-zero

## Install & Import

```bash
cap add utf8-zero
```

```cp
import { validateUtf8 } from "utf8-zero";
```

## Core Exported API

- `export class Utf8Error`
- `export enum CompleteOffsetStatus`
- `export class CompleteOffsets`
- `export class CompleteResult`
- `export class Incomplete`
- `export enum DecodeErrorKind`
- `export class DecodeError`
- `export class DecodeResult`
- `export trait LossySink`
- `export class BufLossySink`
- `export class LossyDecoder`
- `export enum BufReadIoError`
- `export enum BufReadDecoderErrorKind`
- `export class BufReadDecoderError`
- `export trait BufRead`
- `export class SliceBufReader`
- `export class BufReadStrictItem`
- `export class BufReadLossyItem`
- `export class ReadLossyResult`
- `export enum BytesSource`
- `export class BufReadDecoder`
- `export fn validateUtf8(input: &[]u8): Utf8Error?;`
- `export fn decode(input: &[]u8): DecodeResult;`
- `export fn decodeStr(input: string): DecodeResult;`
- `export fn decodeLossy(input: &[]u8, out: []u8): string;`
- `export fn appendStr(out: []u8, start: usize, s: string): usize;`
- `export fn appendUsize(out: []u8, start: usize, val: usize): usize;`
- `export fn appendHexSlice(out: []u8, start: usize, bytes: &[]u8): usize;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`utf8-zero@0.8.1`) (https://github.com/algesten/utf8-zero), License: MIT OR Apache-2.0
