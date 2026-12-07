[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# concat-stream

> 版本：`2.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Writable stream that concatenates strings, byte buffers, uint8arrays, arrays, or objects into a single result

## 安装与导入

```bash
cap add concat-stream
```

```cp
import { parseEncoding } from "concat-stream";
```

## 核心导出 API

- `export enum Encoding`
- `export enum ChunkKind`
- `export fn parseEncoding(raw: (&[]u8)?): Encoding;`
- `export fn stringConcat(alloc: std.mem.Allocator, parts: &[]Chunk): ![]u8;`
- `export fn bufferConcat(alloc: std.mem.Allocator, parts: &[]Chunk): ![]u8;`
- `export fn u8Concat(alloc: std.mem.Allocator, parts: &[]Chunk): ![]u8;`
- `export fn arrayConcat(alloc: std.mem.Allocator, parts: &[]Chunk): ![]&[]u8;`
