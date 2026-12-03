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
    AbortSignal,
    AbortController,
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
    StreamIteratorStatus,
    StreamIteratorResult,
    StreamIteratorNextFn,
    StreamIteratorReturnFn,
    StreamIterator,
    ArrayBuffer,
    ArrayBufferView,
    PullIntoReaderType,
    ArrayBufferViewKind,
    PullIntoDescriptor,
    fillPullIntoDescriptorFromQueue,
    UnderlyingSource,
    ReadableStreamDefaultController,
    ReadableStreamBYOBRequest,
    ReadableByteStreamController,
    ReadableStream,
    ReadableStreamDefaultReader,
    ReadableStreamBYOBReader,
} from "./readable.cp";

export {
    WritableWriteFn,
    WritableCloseFn,
    WritableAbortFn,
    PendingAbortState,
    UnderlyingSink,
    WritableStreamDefaultController,
    WritableStream,
    WritableStreamDefaultWriter,
} from "./writable.cp";

export {
    TransformFn,
    TransformFlushFn,
    TransformCancelFn,
    Transformer,
    TransformStreamController,
    TransformStream,
    IdentityTransformStream,
} from "./transform.cp";

export {
    PipeTerminalTrigger,
    pipeTo,
    pipeThrough,
    TeePair,
    tee,
    teeWithOptions,
    TeeCoordinator,
} from "./pipe.cp";
