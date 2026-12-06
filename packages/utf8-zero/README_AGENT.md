# utf8-zero@0.8.1 (Agent Quickref)

> Zero-copy, incremental UTF-8 decoding with error handling (decode, Incomplete, LossyDecoder, BufReadDecoder) — 1:1 port of crates.io/utf8-zero | License: MIT OR Apache-2.0
> Import: `import { ... } from "utf8-zero";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum CompleteOffsetStatus`
- `export enum DecodeErrorKind`
- `export enum BufReadIoError`
- `export enum BufReadDecoderErrorKind`
- `export enum BytesSource`

## Functions
- `export fn validateUtf8(input: &[]u8): Utf8Error?;`
- `export fn decode(input: &[]u8): DecodeResult;`
- `export fn decodeStr(input: string): DecodeResult;`
- `export fn decodeLossy(input: &[]u8, out: []u8): string;`
- `export fn appendStr(out: []u8, start: usize, s: string): usize;`
- `export fn appendUsize(out: []u8, start: usize, val: usize): usize;`
- `export fn appendHexSlice(out: []u8, start: usize, bytes: &[]u8): usize;`
