# gzip-size@7.0.0 (Agent Quickref)

> Get the gzipped size of a string, byte slice, or file (reusing cap:zlib and cap:fs) | License: MIT
> Import: `import { ... } from "gzip-size";` | Full types: `src/index.d.cp`

## Functions
- `export fn toZlibOptions(options: GzipSizeOptions?): ZlibOptions;`
- `export fn gzipSize(alloc: std.mem.Allocator, input: &[]u8, options: GzipSizeOptions?): usize ! ZlibError;`
- `export fn gzipSizeSync(alloc: std.mem.Allocator, input: &[]u8, options: GzipSizeOptions?): usize ! ZlibError;`
- `export fn gzipSizeFromFileSync(alloc: std.mem.Allocator, path: &[]u8, options: GzipSizeOptions?): usize ! ZlibError;`
- `export fn gzipSizeFromFile(alloc: std.mem.Allocator, path: &[]u8, options: GzipSizeOptions?): usize ! ZlibError;`
