// Source: crates.io/sized-chunks@0.7.0 (https://github.com/bodil/sized-chunks, MPL-2.0+) | Upstream LOC: 4930 -> CP LOC: 4061 (82.4%)
//
// # Sized Chunks
//
// Fixed-size low-level array-like data structures, primarily intended for use in
// persistent immutable collections (`im`), and fully supported as a standalone library:
//
// - `Chunk<A>`: Contiguous smart array supporting O(1)/O(n) push on either end, O(1) pop, and slice deref.
// - `RingBuffer<A>`: Circular ring buffer supporting strict O(1) push/pop on either end, with `RingBufferSlice`.
// - `SparseChunk<A>`: Bitmap-backed sparse array (`Bitmap` + inline storage up to 128 elements).
// - `InlineArray<A, T>`: Stack-allocated vector sized to fit within a host type `T`.
//
// Ported 1:1 from Rust `sized-chunks` 0.7.0 to pure CP.
export {
    DEFAULT_CAPACITY,
    MAX_CAPACITY,
    SizedChunksError,
    SizeHint,
    Ordering,
    RangeBounds,
    ResolvedRange,
    inlineArrayCapacity,
} from "./common.cp";

export {
    Chunk,
    ChunkIter,
    ChunkDrain,
    ChunkSliceIter,
    ChunkSliceIterMut,
} from "./sized_chunk.cp";

export {
    RawIndex,
    IndexIter,
} from "./ring_buffer_index.cp";

export {
    RingBuffer,
    RingBufferIter,
    RingBufferIterMut,
    RingBufferOwnedIter,
    RingBufferDrain,
} from "./ring_buffer.cp";

export {
    RingBufferSlice,
    RingBufferSliceMut,
    RingBufferSliceIter,
    RingBufferSliceIterMut,
    SplitSlicePair,
    SplitSliceMutPair,
    ContiguousParts,
    ContiguousPartsMut,
    SplitFirstResult,
    SplitLastResult,
    SplitFirstMutResult,
    SplitLastMutResult,
} from "./ring_buffer_slice.cp";

export {
    Bitmap,
    BitmapIter,
    SparseChunk,
    SparseChunkEntry,
    SparseChunkIter,
    SparseChunkIterMut,
    SparseChunkDrain,
    SparseChunkEntries,
    OptionSlot,
    OptionSlotMut,
    OptionSlotOwned,
    SparseChunkOptionIter,
    SparseChunkOptionIterMut,
    SparseChunkOptionDrain,
} from "./sparse_chunk.cp";

export {
    InlineArray,
    InlineArrayIter,
    InlineArrayDrain,
} from "./inline_array.cp";

export {
    ObjectPool,
    ChunkPool,
    RingBufferPool,
    SparseChunkPool,
} from "./refpool.cp";

export {
    ArbitraryError,
    Unstructured,
    arbitraryChunk,
    arbitraryRingBuffer,
    arbitrarySparseChunk,
    arbitraryInlineArray,
} from "./arbitrary.cp";
