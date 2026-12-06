[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# form-data-encoder

> 版本：`4.1.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Spec-compliant RFC 7578 multipart/form-data encoder (npm form-data-encoder 1:1 port in pure CP)

## 安装与导入

```bash
cap add form-data-encoder
```

```cp
import { createBoundary } from "form-data-encoder";
```

## 核心导出 API

- `export enum FormValueKind`
- `export fn createBoundary(seed: u64): [16]u8;`
- `export fn createDefaultBoundary(allocator: std.mem.Allocator, seed: u64): ![]u8;`
- `export fn escapeName(allocator: std.mem.Allocator, name: &[]u8): ![]u8;`
- `export fn normalizeValue(allocator: std.mem.Allocator, value: &[]u8): ![]u8;`
- `export fn chunk(value: &[]u8): ChunkIterator;`
- `export fn isFile(value: FormValue): bool;`
- `export fn isFormData(form: FormData?): bool;`
- `export fn eqlIgnoreCase(a: &[]u8, b: &[]u8): bool;`
- `export fn freeChunks(allocator: std.mem.Allocator, chunks: [][]u8);`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`form-data-encoder@4.1.0`)，许可证：MIT
