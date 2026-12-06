# zune-inflate@0.2.54 (Agent Quickref)

> A heavily optimized pure-CP Deflate, Zlib, and Gzip decompressor (DeflateDecoder, DeflateOptions, DeflateEncoder) — 1:1 port of crates.io/zune-inflate | License: MIT OR Apache-2.0 OR Zlib
> Import: `import { ... } from "zune-inflate";` | Full types: `src/index.d.cp`

## Functions
- `export fn inflateDeflate(data: &[]u8): InflateResult;`
- `export fn inflateZlib(data: &[]u8): InflateResult;`
- `export fn inflateGzip(data: &[]u8): InflateResult;`
- `export fn inflateZlibWithOptions(data: &[]u8, options: DeflateOptions): InflateResult;`
