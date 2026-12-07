[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# through2

> 版本：`5.0.13` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Tiny utilities for inserting transformation logic into Node.js stream and Web Streams pipelines (transform, objectTransform, transformer, through2/web)

## 安装与导入

```bash
cap add through2
```

```cp
import { transform } from "through2";
```

## 核心导出 API

- `export enum FnKind`
- `export enum TransformState`
- `export fn transform(alloc: std.mem.Allocator, options: TransformOptions, transform_fn: ClassicTransformFn?, flush_fn: ClassicFlushFn?, user_ctx: (&mut anyopaque)?): Transform;`
- `export fn transformMap(alloc: std.mem.Allocator, options: TransformOptions, map_fn: MapTransformFn, flush_fn: MapFlushFn?, user_ctx: (&mut anyopaque)?): Transform;`
- `export fn transformGen(alloc: std.mem.Allocator, options: TransformOptions, gen_fn: GenTransformFn, flush_fn: ClassicFlushFn?, user_ctx: (&mut anyopaque)?): Transform;`
- `export fn objectTransform(alloc: std.mem.Allocator, options: TransformOptions, transform_fn: ClassicTransformFn?, flush_fn: ClassicFlushFn?, user_ctx: (&mut anyopaque)?): Transform;`
- `export fn passthrough(alloc: std.mem.Allocator, options: TransformOptions): Transform;`
- `export fn transformer(options: TransformOptions, transform_fn: ClassicTransformFn?, flush_fn: ClassicFlushFn?, user_ctx: (&mut anyopaque)?): TransformerFactory;`
