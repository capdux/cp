[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# gzip-size

> 版本：`7.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Get the gzipped size of a string, byte slice, or file (reusing cap:zlib and cap:fs)

## 安装与导入

```bash
cap add gzip-size
```

```cp
import { toZlibOptions } from "gzip-size";
```

## 核心导出 API

- `export fn toZlibOptions(options: GzipSizeOptions?): ZlibOptions;`
- `export fn gzipSize(alloc: std.mem.Allocator, input: &[]u8, options: GzipSizeOptions?): usize ! ZlibError;`
- `export fn gzipSizeSync(alloc: std.mem.Allocator, input: &[]u8, options: GzipSizeOptions?): usize ! ZlibError;`
- `export fn gzipSizeFromFileSync(alloc: std.mem.Allocator, path: &[]u8, options: GzipSizeOptions?): usize ! ZlibError;`
- `export fn gzipSizeFromFile(alloc: std.mem.Allocator, path: &[]u8, options: GzipSizeOptions?): usize ! ZlibError;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`gzip-size@7.0.0`)，许可证：MIT
