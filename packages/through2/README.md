[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# through2

> Version: `5.0.13` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Tiny utilities for inserting transformation logic into Node.js stream and Web Streams pipelines (transform, objectTransform, transformer, through2/web)

## Install & Import

```bash
cap add through2
```

```cp
import { transform } from "through2";
```

## Core Exported API

- `export enum FnKind`
- `export enum TransformState`
- `export class TransformOptions`
- `export class ChunkQueue`
- `export class TransformContext`
- `export class Transform`
- `export class TransformerFactory`
- `export fn transform(alloc: std.mem.Allocator, options: TransformOptions, transform_fn: ClassicTransformFn?, flush_fn: ClassicFlushFn?, user_ctx: (&mut anyopaque)?): Transform;`
- `export fn transformMap(alloc: std.mem.Allocator, options: TransformOptions, map_fn: MapTransformFn, flush_fn: MapFlushFn?, user_ctx: (&mut anyopaque)?): Transform;`
- `export fn transformGen(alloc: std.mem.Allocator, options: TransformOptions, gen_fn: GenTransformFn, flush_fn: ClassicFlushFn?, user_ctx: (&mut anyopaque)?): Transform;`
- `export fn objectTransform(alloc: std.mem.Allocator, options: TransformOptions, transform_fn: ClassicTransformFn?, flush_fn: ClassicFlushFn?, user_ctx: (&mut anyopaque)?): Transform;`
- `export fn passthrough(alloc: std.mem.Allocator, options: TransformOptions): Transform;`
- `export fn transformer(options: TransformOptions, transform_fn: ClassicTransformFn?, flush_fn: ClassicFlushFn?, user_ctx: (&mut anyopaque)?): TransformerFactory;`
