// Type definitions for CP

export enum FnKind {
    classic,
    async_map,
    async_gen,
    passthrough
}

export enum TransformState {
    open,
    flushing,
    ended,
    errored,
    destroyed
}

export class TransformOptions {
    object_mode: bool,
    high_water_mark: usize,
    writable_high_water_mark: usize?,
    readable_high_water_mark: usize?,
    allow_half_open: bool,
    decode_strings: bool,
    encoding: &[]u8,
    fn effectiveWritableHwm(): usize;
    fn effectiveReadableHwm(): usize;
    fn merge(override: TransformOptions): TransformOptions;
}

export union Chunk {
    bytes: &[]u8,
    int_val: i64,
    float_val: f64,
    bool_val: bool,
    null_val: void,
    fn byteLen(): usize;
    fn asBytes(): (&[]u8)?;
    fn eql(other: Chunk): bool;
}

export class ChunkQueue {
    items: std.ArrayListUnmanaged(Chunk),
    head: usize,
    buffered_bytes: usize,
    alloc: std.mem.Allocator,
    fn init(alloc: std.mem.Allocator): ChunkQueue;
    fn deinit(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn enqueue(_: auto, chunk: Chunk): void ! TransformError;
    fn dequeue(_: auto): Chunk?;
}

export class TransformContext {
    readable: &mut ChunkQueue,
    readable_hwm: usize,
    object_mode: bool,
    options: TransformOptions,
    user_ctx: (&mut anyopaque)?,
    destroyed: bool,
    fn push(_: auto, chunk: Chunk): bool ! TransformError;
}

export class Transform {
    alloc: std.mem.Allocator,
    options: TransformOptions,
    kind: FnKind,
    state: TransformState,
    user_ctx: (&mut anyopaque)?,
    classic_fn: ClassicTransformFn?,
    map_fn: MapTransformFn?,
    gen_fn: GenTransformFn?,
    classic_flush: ClassicFlushFn?,
    map_flush: MapFlushFn?,
    writable_queue: ChunkQueue,
    readable_queue: ChunkQueue,
    writable_ended: bool,
    err_message: (&[]u8)?,
    fn init(alloc: std.mem.Allocator, options: TransformOptions, kind: FnKind, user_ctx: (&mut anyopaque)?, classic_fn: ClassicTransformFn?, map_fn: MapTransformFn?, gen_fn: GenTransformFn?, classic_flush: ClassicFlushFn?, map_flush: MapFlushFn?): Transform;
    fn deinit(_: auto);
    fn makeContext(_: auto): TransformContext;
    fn write(_: auto, chunk: Chunk): bool ! TransformError;
    fn writeBytes(_: auto, data: &[]u8): bool ! TransformError;
    fn read(_: auto): Chunk?;
    fn readableLength(): usize;
    fn end(_: auto): void ! TransformError;
    fn destroy(_: auto, err_msg: (&[]u8)?);
    fn pipe(_: auto, dest: &mut Transform): usize ! TransformError;
}

export fn transform(alloc: std.mem.Allocator, options: TransformOptions, transform_fn: ClassicTransformFn?, flush_fn: ClassicFlushFn?, user_ctx: (&mut anyopaque)?): Transform;
export fn transformMap(alloc: std.mem.Allocator, options: TransformOptions, map_fn: MapTransformFn, flush_fn: MapFlushFn?, user_ctx: (&mut anyopaque)?): Transform;
export fn transformGen(alloc: std.mem.Allocator, options: TransformOptions, gen_fn: GenTransformFn, flush_fn: ClassicFlushFn?, user_ctx: (&mut anyopaque)?): Transform;
export fn objectTransform(alloc: std.mem.Allocator, options: TransformOptions, transform_fn: ClassicTransformFn?, flush_fn: ClassicFlushFn?, user_ctx: (&mut anyopaque)?): Transform;
export fn passthrough(alloc: std.mem.Allocator, options: TransformOptions): Transform;
export class TransformerFactory {
    base_options: TransformOptions,
    transform_fn: ClassicTransformFn?,
    flush_fn: ClassicFlushFn?,
    user_ctx: (&mut anyopaque)?,
    fn create(alloc: std.mem.Allocator, override: TransformOptions?): Transform;
}

export fn transformer(options: TransformOptions, transform_fn: ClassicTransformFn?, flush_fn: ClassicFlushFn?, user_ctx: (&mut anyopaque)?): TransformerFactory;
