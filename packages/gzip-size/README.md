[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# gzip-size

> Version: `7.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Get the gzipped size of a string, byte slice, or file (reusing cap:zlib and cap:fs)

## Install & Import

```bash
cap add gzip-size
```

```cp
import { toZlibOptions } from "gzip-size";
```

## Core Exported API

- `export class GzipSizeOptions`
- `export class GzipSizeStream`
- `export fn toZlibOptions(options: GzipSizeOptions?): ZlibOptions;`
- `export fn gzipSize(alloc: std.mem.Allocator, input: &[]u8, options: GzipSizeOptions?): usize ! ZlibError;`
- `export fn gzipSizeSync(alloc: std.mem.Allocator, input: &[]u8, options: GzipSizeOptions?): usize ! ZlibError;`
- `export fn gzipSizeFromFileSync(alloc: std.mem.Allocator, path: &[]u8, options: GzipSizeOptions?): usize ! ZlibError;`
- `export fn gzipSizeFromFile(alloc: std.mem.Allocator, path: &[]u8, options: GzipSizeOptions?): usize ! ZlibError;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`gzip-size@7.0.0`) (https://github.com/sindresorhus/gzip-size), License: MIT
