# through2@5.0.13 (Agent Quickref)

> Tiny utilities for inserting transformation logic into Node.js stream and Web Streams pipelines (transform, objectTransform, transformer, through2/web) | License: MIT
> Import: `import { ... } from "through2";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum FnKind`
- `export enum TransformState`

## Functions
- `export fn transform(alloc: std.mem.Allocator, options: TransformOptions, transform_fn: ClassicTransformFn?, flush_fn: ClassicFlushFn?, user_ctx: (&mut anyopaque)?): Transform;`
- `export fn transformMap(alloc: std.mem.Allocator, options: TransformOptions, map_fn: MapTransformFn, flush_fn: MapFlushFn?, user_ctx: (&mut anyopaque)?): Transform;`
- `export fn transformGen(alloc: std.mem.Allocator, options: TransformOptions, gen_fn: GenTransformFn, flush_fn: ClassicFlushFn?, user_ctx: (&mut anyopaque)?): Transform;`
- `export fn objectTransform(alloc: std.mem.Allocator, options: TransformOptions, transform_fn: ClassicTransformFn?, flush_fn: ClassicFlushFn?, user_ctx: (&mut anyopaque)?): Transform;`
- `export fn passthrough(alloc: std.mem.Allocator, options: TransformOptions): Transform;`
- `export fn transformer(options: TransformOptions, transform_fn: ClassicTransformFn?, flush_fn: ClassicFlushFn?, user_ctx: (&mut anyopaque)?): TransformerFactory;`
