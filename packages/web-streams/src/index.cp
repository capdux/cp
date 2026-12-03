// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-streams | Synced: 2026-12-03
// ============================================================================
// packages/web-streams/src/index.cp — Official CP WHATWG Streams Entrypoint
// ============================================================================

export {
    StreamError,
    ReadableState,
    WritableState,
    StreamReadResult,
    ByobReadResult,
    PipeOptions,
} from "./errors.cp";

export {
    ChunkSizeFn,
    QueuingStrategyKind,
    QueuingStrategy,
    CountQueuingStrategy,
    ByteLengthQueuingStrategy,
    StrategySnapshot,
    QueueTotalSize,
    validateHighWaterMark,
    validateQueueSize,
} from "./strategy.cp";

export {
    QueueEntry,
    ChunkQueue,
} from "./queue.cp";

export {
    ReadablePullFn,
    ReadableCancelFn,
    UnderlyingSource,
    ReadableStream,
    ReadableStreamDefaultReader,
    ReadableStreamBYOBReader,
} from "./readable.cp";

export {
    WritableWriteFn,
    WritableCloseFn,
    WritableAbortFn,
    UnderlyingSink,
    WritableStream,
    WritableStreamDefaultWriter,
} from "./writable.cp";

export {
    TransformFn,
    TransformFlushFn,
    Transformer,
    TransformStreamController,
    TransformStream,
} from "./transform.cp";

export {
    pipeTo,
    pipeThrough,
    TeePair,
    tee,
    TeeCoordinator,
} from "./pipe.cp";
