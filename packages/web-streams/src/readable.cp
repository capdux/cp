// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-streams | Synced: 2026-12-03
// ============================================================================
// packages/web-streams/src/readable.cp — ReadableStream, Controllers, BYOB & Pull-Into Descriptors
// ============================================================================

const std = @import("std");
import { StreamError, ReadableState, StreamReadResult, ByobReadResult } from "./errors.cp";
import { QueuingStrategy, StrategySnapshot } from "./strategy.cp";
import { ChunkQueue } from "./queue.cp";

pub type ReadablePullFn = fn (stream: *ReadableStream, ctx: usize) bool;
pub type ReadableCancelFn = fn (reason: []const u8, ctx: usize) void;

pub enum PullIntoReaderType {
    Default,
    Byob,
    None,
}

pub enum ArrayBufferViewKind {
    DataView,
    Int8,
    Uint8,
    Uint8Clamped,
    Int16,
    Uint16,
    Int32,
    Uint32,
    Float16,
    Float32,
    Float64,
    BigInt64,
    BigUint64,

    fn elementSize(): usize {
        switch (_) {
            ArrayBufferViewKind.DataView,
            ArrayBufferViewKind.Int8,
            ArrayBufferViewKind.Uint8,
            ArrayBufferViewKind.Uint8Clamped => return 1,
            ArrayBufferViewKind.Int16,
            ArrayBufferViewKind.Uint16,
            ArrayBufferViewKind.Float16 => return 2,
            ArrayBufferViewKind.Int32,
            ArrayBufferViewKind.Uint32,
            ArrayBufferViewKind.Float32 => return 4,
            ArrayBufferViewKind.Float64,
            ArrayBufferViewKind.BigInt64,
            ArrayBufferViewKind.BigUint64 => return 8,
        }
    }
}

/// WHATWG Streams Pull-Into Descriptor for ReadableByteStreamController / BYOB reads.
/// Supports partial fill accumulation, element_size alignment, and `min` byte/element floor.
pub struct PullIntoDescriptor {
    buffer: []u8 = [],
    byte_offset: usize = 0,
    byte_length: usize = 0,
    bytes_filled: usize = 0,
    minimum_fill: usize = 1,
    element_size: usize = 1,
    view_kind: ArrayBufferViewKind = ArrayBufferViewKind.Uint8,
    reader_type: PullIntoReaderType = PullIntoReaderType.Byob,

    static fn init(
        buffer: []u8,
        byte_offset: usize,
        byte_length: usize,
        minimum_fill: usize,
        view_kind: ArrayBufferViewKind,
        reader_type: PullIntoReaderType,
    ): PullIntoDescriptor ! StreamError {
        const elem_size = view_kind.elementSize();
        if (buffer.len == 0 || byte_length == 0) {
            return StreamError.InvalidByobBuffer;
        }
        if (minimum_fill == 0 || minimum_fill > byte_length) {
            return StreamError.InvalidMinimumFill;
        }
        if ((byte_offset % elem_size) != 0 || (byte_length % elem_size) != 0 || (minimum_fill % elem_size) != 0) {
            return StreamError.InvalidAlignment;
        }
        if (byte_offset > buffer.len || byte_length > buffer.len - byte_offset) {
            return StreamError.InvalidByobBuffer;
        }
        return PullIntoDescriptor{
            buffer: buffer,
            byte_offset: byte_offset,
            byte_length: byte_length,
            bytes_filled: 0,
            minimum_fill: minimum_fill,
            element_size: elem_size,
            view_kind: view_kind,
            reader_type: reader_type,
        };
    }

    static fn forView(
        dest: []u8,
        view_kind: ArrayBufferViewKind,
        minimum_elements: usize,
        reader_type: PullIntoReaderType,
    ): PullIntoDescriptor ! StreamError {
        if (dest.len == 0) {
            return StreamError.InvalidByobBuffer;
        }
        if (minimum_elements == 0) {
            return StreamError.InvalidMinimumFill;
        }
        const elem_size = view_kind.elementSize();
        if ((dest.len % elem_size) != 0) {
            return StreamError.InvalidAlignment;
        }
        const capacity_elements = dest.len / elem_size;
        if (minimum_elements > capacity_elements) {
            return StreamError.InvalidMinimumFill;
        }
        const min_fill = minimum_elements * elem_size;
        return PullIntoDescriptor.init(dest, 0, dest.len, min_fill, view_kind, reader_type);
    }

    fn remaining(): usize {
        if (_.bytes_filled >= _.byte_length) return 0;
        return _.byte_length - _.bytes_filled;
    }

    fn isReady(): bool {
        return _.bytes_filled >= _.minimum_fill && (_.bytes_filled % _.element_size) == 0;
    }

    fn viewSlice(): []u8 {
        const start = _.byte_offset + _.bytes_filled;
        const end = _.byte_offset + _.byte_length;
        if (start >= end || end > _.buffer.len) return [];
        return _.buffer[start..end];
    }

    fn filledSlice(): []u8 {
        const start = _.byte_offset;
        const end = _.byte_offset + _.bytes_filled;
        if (start >= end || end > _.buffer.len) return [];
        return _.buffer[start..end];
    }

    fn validateClose(): void ! StreamError {
        if ((_.bytes_filled % _.element_size) != 0) {
            return StreamError.PartiallyFilledElement;
        }
    }

    fn fillFromQueue(*_, queue: *ChunkQueue): bool {
        const rem = _.remaining();
        if (rem == 0) return _.isReady();
        const avail = queue.totalBytes();
        if (avail == 0) return _.isReady();

        const max_copy = if (avail < rem) avail else rem;
        const candidate = _.bytes_filled + max_copy;
        let amount: usize = max_copy;
        if (candidate >= _.minimum_fill) {
            const aligned_total = (candidate / _.element_size) * _.element_size;
            if (aligned_total > _.bytes_filled) {
                amount = aligned_total - _.bytes_filled;
            } else {
                amount = 0;
            }
        }
        if (amount > 0) {
            const start = _.byte_offset + _.bytes_filled;
            const copied = queue.dequeueInto(_.buffer[start..start + amount]);
            _.bytes_filled += copied;
        }
        return _.isReady();
    }
}

/// WHATWG ReadableByteStreamControllerFillPullIntoDescriptorFromQueue
/// Copies bytes from `queue` into `desc` respecting `minimum_fill` and `element_size` alignment.
/// Returns `true` when `desc` is ready to commit (>= minimum_fill and aligned to element_size).
pub fn fillPullIntoDescriptorFromQueue(desc: *PullIntoDescriptor, queue: *ChunkQueue): bool {
    return desc.fillFromQueue(queue);
}

pub struct UnderlyingSource {
    pull: ReadablePullFn? = null,
    cancel: ReadableCancelFn? = null,
    ctx: usize = 0,
    is_byte_stream: bool = false,
    auto_allocate_chunk_size: usize = 0,

    fn setPull(*_, cb: ReadablePullFn) {
        _.pull = cb;
    }

    fn setCancel(*_, cb: ReadableCancelFn) {
        _.cancel = cb;
    }
}

/// WHATWG ReadableStreamDefaultController
pub struct ReadableStreamDefaultController {
    stream: *ReadableStream! = undefined,

    fn desiredSize(): f64? {
        unsafe {
            return _.stream.desiredSize();
        }
    }

    fn enqueue(*_, chunk: []const u8): void ! StreamError {
        unsafe {
            return _.stream.enqueue(chunk);
        }
    }

    fn close(*_): void ! StreamError {
        unsafe {
            return _.stream.close();
        }
    }

    fn errorStream(*_, reason: []const u8) {
        unsafe {
            _.stream.errorStream(reason);
        }
    }
}

/// WHATWG ReadableStreamBYOBRequest
pub struct ReadableStreamBYOBRequest {
    stream: *ReadableStream! = undefined,

    fn view(): ([]u8)? {
        unsafe {
            if (_.stream.pull_into_descriptors.items.len == 0) return null;
            return _.stream.pull_into_descriptors.items[0].viewSlice();
        }
    }

    fn respond(*_, bytes_written: usize): void ! StreamError {
        unsafe {
            return _.stream.respondInternal(bytes_written);
        }
    }

    fn respondWithNewView(*_, new_view: []u8): void ! StreamError {
        unsafe {
            return _.stream.respondWithNewViewInternal(new_view);
        }
    }
}

/// WHATWG ReadableByteStreamController
pub struct ReadableByteStreamController {
    stream: *ReadableStream! = undefined,

    fn desiredSize(): f64? {
        unsafe {
            return _.stream.desiredSize();
        }
    }

    fn byobRequest(): ReadableStreamBYOBRequest? {
        unsafe {
            if (_.stream.pull_into_descriptors.items.len == 0) return null;
            return ReadableStreamBYOBRequest{ stream: _.stream };
        }
    }

    fn enqueue(*_, chunk: []const u8): void ! StreamError {
        unsafe {
            return _.stream.enqueueByteChunk(chunk);
        }
    }

    fn close(*_): void ! StreamError {
        unsafe {
            return _.stream.close();
        }
    }

    fn errorStream(*_, reason: []const u8) {
        unsafe {
            _.stream.errorStream(reason);
        }
    }

    fn fillPullIntoDescriptorFromQueue(*_, desc: *PullIntoDescriptor): bool {
        unsafe {
            return desc.fillFromQueue(*_.stream.queue);
        }
    }

    fn pendingPullIntosCount(): usize {
        unsafe {
            return _.stream.pull_into_descriptors.items.len;
        }
    }
}

pub struct ReadableStream {
    allocator: std.mem.Allocator = undefined,
    state: ReadableState = ReadableState.Readable,
    close_requested: bool = false,
    disturbed: bool = false,
    locked: bool = false,
    reader_is_byob: bool = false,
    started: bool = true,
    pulling: bool = false,
    pull_again: bool = false,
    in_pull: bool = false,
    pull_count: usize = 0,
    strategy: QueuingStrategy = QueuingStrategy{},
    queue: ChunkQueue = undefined,
    pull_into_descriptors: std.ArrayListUnmanaged(PullIntoDescriptor) = .{},
    stored_error: ([]u8)? = null,
    source: UnderlyingSource = UnderlyingSource{},

    static fn init(allocator: std.mem.Allocator, strategy: QueuingStrategy): ReadableStream {
        return ReadableStream{
            allocator: allocator,
            state: ReadableState.Readable,
            close_requested: false,
            disturbed: false,
            locked: false,
            reader_is_byob: false,
            started: true,
            pulling: false,
            pull_again: false,
            in_pull: false,
            pull_count: 0,
            strategy: strategy,
            queue: ChunkQueue.init(allocator),
            pull_into_descriptors: .{},
            stored_error: null,
            source: UnderlyingSource{},
        };
    }

    static fn initDefault(allocator: std.mem.Allocator): ReadableStream {
        return ReadableStream.init(allocator, QueuingStrategy{});
    }

    static fn initWithSource(
        allocator: std.mem.Allocator,
        source: UnderlyingSource,
        strategy: QueuingStrategy,
    ): ReadableStream {
        return ReadableStream{
            allocator: allocator,
            state: ReadableState.Readable,
            close_requested: false,
            disturbed: false,
            locked: false,
            reader_is_byob: false,
            started: true,
            pulling: false,
            pull_again: false,
            in_pull: false,
            pull_count: 0,
            strategy: strategy,
            queue: ChunkQueue.init(allocator),
            pull_into_descriptors: .{},
            stored_error: null,
            source: source,
        };
    }

    static fn initByteStream(allocator: std.mem.Allocator, high_water_mark: f64): ReadableStream ! StreamError {
        const strat = QueuingStrategy.byteLength(high_water_mark)?;
        let src = UnderlyingSource{};
        src.is_byte_stream = true;
        return ReadableStream.initWithSource(allocator, src, strat);
    }

    static fn initByteStreamWithSource(
        allocator: std.mem.Allocator,
        source: UnderlyingSource,
        high_water_mark: f64,
    ): ReadableStream ! StreamError {
        const strat = QueuingStrategy.byteLength(high_water_mark)?;
        let src = UnderlyingSource{
            pull: source.pull,
            cancel: source.cancel,
            ctx: source.ctx,
            is_byte_stream: true,
            auto_allocate_chunk_size: source.auto_allocate_chunk_size,
        };
        return ReadableStream.initWithSource(allocator, src, strat);
    }

    fn deinit(*_) {
        _.queue.deinit();
        _.pull_into_descriptors.deinit(_.allocator);
        if (err_buf := _.stored_error) {
            _.allocator.free(err_buf);
            _.stored_error = null;
        }
    }

    fn isLocked(): bool {
        return _.locked;
    }

    fn isDisturbed(): bool {
        return _.disturbed;
    }

    fn isClosed(): bool {
        return _.state == ReadableState.Closed;
    }

    fn isErrored(): bool {
        return _.state == ReadableState.Errored;
    }

    fn isReadable(): bool {
        return _.state == ReadableState.Readable;
    }

    fn isCloseRequested(): bool {
        return _.close_requested;
    }

    fn isPulling(): bool {
        return _.pulling;
    }

    fn isPullAgain(): bool {
        return _.pull_again;
    }

    fn isByteStream(): bool {
        return _.source.is_byte_stream;
    }

    fn defaultController(*_): ReadableStreamDefaultController {
        unsafe {
            return ReadableStreamDefaultController{ stream: _ as *ReadableStream! };
        }
    }

    fn byteController(*_): ReadableByteStreamController ! StreamError {
        if (!_.source.is_byte_stream) {
            return StreamError.TypeError;
        }
        unsafe {
            return ReadableByteStreamController{ stream: _ as *ReadableStream! };
        }
    }

    fn markStarted(*_) {
        _.started = true;
    }

    fn errorReason(): []const u8 {
        if (err_buf := _.stored_error) {
            return err_buf;
        }
        return "";
    }

    /// WHATWG ReadableStreamDefaultController.desiredSize:
    /// - Errored => null
    /// - Closed => 0.0
    /// - Readable => highWaterMark - queueTotalSize
    fn desiredSize(): f64? {
        if (_.state == ReadableState.Errored) return null;
        if (_.state == ReadableState.Closed) return 0.0;
        const snap = StrategySnapshot.init(_.strategy.high_water_mark, _.queue.totalSize());
        return snap.desiredSize();
    }

    fn appliesBackpressure(): bool {
        if (_.state != ReadableState.Readable) return false;
        const snap = StrategySnapshot.init(_.strategy.high_water_mark, _.queue.totalSize());
        return snap.appliesBackpressure();
    }

    fn queueLen(): usize {
        return _.queue.len();
    }

    fn queueTotalSize(): f64 {
        return _.queue.totalSize();
    }

    fn enqueue(*_, chunk: []const u8): void ! StreamError {
        if (_.state != ReadableState.Readable || _.close_requested) {
            return StreamError.InvalidState;
        }
        if (_.source.is_byte_stream && _.pull_into_descriptors.items.len > 0) {
            return _.enqueueByteChunk(chunk);
        }
        const chunk_size = _.strategy.size(chunk)?;
        _.queue.enqueue(chunk, chunk_size)?;
    }

    /// WHATWG ReadableByteStreamControllerEnqueue:
    /// When a pull-into descriptor is pending, fills directly into the descriptor first,
    /// and enqueues any remaining overflow bytes into the byte queue.
    fn enqueueByteChunk(*_, chunk: []const u8): void ! StreamError {
        if (_.state != ReadableState.Readable || _.close_requested) {
            return StreamError.InvalidState;
        }
        let offset: usize = 0;
        if (_.pull_into_descriptors.items.len > 0 && chunk.len > 0) {
            let desc = *_.pull_into_descriptors.items[0];
            if (!desc.isReady()) {
                const rem = desc.remaining();
                const max_copy = if (chunk.len < rem) chunk.len else rem;
                const candidate = desc.bytes_filled + max_copy;
                let amount: usize = max_copy;
                if (candidate >= desc.minimum_fill) {
                    const aligned_total = (candidate / desc.element_size) * desc.element_size;
                    amount = if (aligned_total > desc.bytes_filled) aligned_total - desc.bytes_filled else 0;
                }
                if (amount > 0) {
                    const dst_start = desc.byte_offset + desc.bytes_filled;
                    @memcpy(desc.buffer[dst_start..dst_start + amount], chunk[0..amount]);
                    desc.bytes_filled += amount;
                    offset = amount;
                }
            }
        }
        if (offset < chunk.len) {
            const rest = chunk[offset..];
            const rest_size = _.strategy.size(rest)?;
            _.queue.enqueue(rest, rest_size)?;
        }
    }

    fn respondInternal(*_, bytes_written: usize): void ! StreamError {
        if (_.pull_into_descriptors.items.len == 0) {
            return StreamError.NoByobRequest;
        }
        let desc = *_.pull_into_descriptors.items[0];
        if (bytes_written > desc.remaining()) {
            return StreamError.InvalidRespond;
        }
        if (_.state == ReadableState.Readable && bytes_written == 0) {
            return StreamError.InvalidRespond;
        }
        if (_.state == ReadableState.Closed && bytes_written != 0) {
            return StreamError.InvalidRespond;
        }
        if (_.state == ReadableState.Errored) {
            return StreamError.Errored;
        }

        desc.bytes_filled += bytes_written;

        if (_.state == ReadableState.Closed) {
            return;
        }

        // If we met or exceeded minimum_fill with unaligned trailing bytes,
        // move the unaligned remainder into the stream's byte queue and keep the aligned prefix in desc.
        if (desc.bytes_filled >= desc.minimum_fill) {
            const rem_len = desc.bytes_filled % desc.element_size;
            if (rem_len > 0) {
                const aligned = desc.bytes_filled - rem_len;
                const rem_start = desc.byte_offset + aligned;
                const rem_slice = desc.buffer[rem_start..rem_start + rem_len];
                const rem_size = _.strategy.size(rem_slice)?;
                _.queue.enqueue(rem_slice, rem_size)?;
                desc.bytes_filled = aligned;
            }
        }
    }

    fn respondWithNewViewInternal(*_, new_view: []u8): void ! StreamError {
        if (_.pull_into_descriptors.items.len == 0) {
            return StreamError.NoByobRequest;
        }
        let desc = *_.pull_into_descriptors.items[0];
        if (_.state == ReadableState.Readable && new_view.len == 0) {
            return StreamError.InvalidRespond;
        }
        if (_.state == ReadableState.Closed && new_view.len != 0) {
            return StreamError.InvalidRespond;
        }
        if (new_view.len > desc.remaining()) {
            return StreamError.InvalidRespond;
        }
        if (_.state == ReadableState.Errored) {
            return StreamError.Errored;
        }
        if (new_view.len > 0) {
            const dst_start = desc.byte_offset + desc.bytes_filled;
            @memcpy(desc.buffer[dst_start..dst_start + new_view.len], new_view);
        }
        return _.respondInternal(new_view.len);
    }

    fn close(*_): void ! StreamError {
        if (_.state != ReadableState.Readable || _.close_requested) {
            return StreamError.InvalidState;
        }
        if (_.pull_into_descriptors.items.len > 0) {
            _.pull_into_descriptors.items[0].validateClose()?;
        }
        _.close_requested = true;
        if (_.queue.isEmpty()) {
            _.state = ReadableState.Closed;
        }
    }

    fn errorStream(*_, reason: []const u8) {
        if (_.state != ReadableState.Readable) return;
        _.state = ReadableState.Errored;
        _.queue.clear();
        _.pull_into_descriptors.clearRetainingCapacity();
        _.pull_again = false;
        if (old_err := _.stored_error) {
            _.allocator.free(old_err);
            _.stored_error = null;
        }
        if (reason.len > 0) {
            const copied = _.allocator.dupe(u8, reason) catch null;
            _.stored_error = copied;
        }
    }

    fn cancel(*_, reason: []const u8): void ! StreamError {
        if (_.locked) {
            return StreamError.Locked;
        }
        return _.cancelInternal(reason);
    }

    fn cancelInternal(*_, reason: []const u8): void ! StreamError {
        _.disturbed = true;
        if (_.state == ReadableState.Closed) {
            return;
        }
        if (_.state == ReadableState.Errored) {
            return StreamError.Errored;
        }
        _.queue.clear();
        _.pull_into_descriptors.clearRetainingCapacity();
        _.close_requested = true;
        _.pull_again = false;
        _.state = ReadableState.Closed;
        if (cancel_cb := _.source.cancel) {
            cancel_cb(reason, _.source.ctx);
        }
    }

    fn pullIfNeeded(*_) {
        if (!_.started || _.state != ReadableState.Readable || _.close_requested) return;
        if (_.pulling) {
            _.pull_again = true;
            return;
        }
        if (pull_cb := _.source.pull) {
            while (_.state == ReadableState.Readable && !_.close_requested) {
                const need_pull = _.queue.isEmpty() || _.pull_into_descriptors.items.len > 0 || _.pull_again;
                if (!need_pull) break;
                _.pulling = true;
                _.in_pull = true;
                _.pull_again = false;
                _.pull_count += 1;
                const ok = pull_cb(_, _.source.ctx);
                _.pulling = false;
                _.in_pull = false;
                if (!ok && _.state == ReadableState.Readable) {
                    _.errorStream("underlying source pull failed");
                    break;
                }
                if (!_.pull_again) {
                    break;
                }
            }
        }
    }

    fn readInternal(*_): StreamReadResult ! StreamError {
        _.disturbed = true;
        if (_.state == ReadableState.Errored) {
            return StreamError.Errored;
        }
        if (_.queue.isEmpty() && _.state == ReadableState.Readable && !_.close_requested) {
            _.pullIfNeeded();
        }
        if (_.state == ReadableState.Errored) {
            return StreamError.Errored;
        }
        if (chunk := _.queue.dequeueOwned()?) {
            if (_.close_requested && _.queue.isEmpty()) {
                _.state = ReadableState.Closed;
            }
            return StreamReadResult{
                value: chunk,
                done: false,
            };
        }
        if (_.close_requested) {
            _.state = ReadableState.Closed;
        }
        return StreamReadResult{
            value: null,
            done: true,
        };
    }

    fn readIntoInternal(*_, dest: []u8): ByobReadResult ! StreamError {
        if (dest.len == 0) {
            return StreamError.InvalidByobBuffer;
        }
        const desc = PullIntoDescriptor.forView(dest, ArrayBufferViewKind.Uint8, 1, PullIntoReaderType.Byob)?;
        return _.readIntoDescriptorInternal(desc);
    }

    fn readIntoDescriptorInternal(*_, initial_desc: PullIntoDescriptor): ByobReadResult ! StreamError {
        _.disturbed = true;
        if (_.state == ReadableState.Errored) {
            return StreamError.Errored;
        }
        let desc = PullIntoDescriptor{
            buffer: initial_desc.buffer,
            byte_offset: initial_desc.byte_offset,
            byte_length: initial_desc.byte_length,
            bytes_filled: initial_desc.bytes_filled,
            minimum_fill: initial_desc.minimum_fill,
            element_size: initial_desc.element_size,
            view_kind: initial_desc.view_kind,
            reader_type: initial_desc.reader_type,
        };

        // First try to satisfy directly from queued bytes (fast path)
        if (!_.queue.isEmpty()) {
            const ready_now = fillPullIntoDescriptorFromQueue(*desc, *_.queue);
            if (ready_now) {
                if (_.close_requested && _.queue.isEmpty()) {
                    _.state = ReadableState.Closed;
                }
                return ByobReadResult{
                    bytes_read: desc.bytes_filled,
                    done: false,
                };
            }
        }

        // If stream is already closed or close_requested with empty queue
        if (_.state == ReadableState.Closed || (_.close_requested && _.queue.isEmpty())) {
            desc.validateClose()?;
            _.state = ReadableState.Closed;
            if (desc.bytes_filled > 0) {
                return ByobReadResult{
                    bytes_read: desc.bytes_filled,
                    done: false,
                };
            }
            return ByobReadResult{
                bytes_read: 0,
                done: true,
            };
        }

        // Push descriptor onto pull_into_descriptors queue and pull until ready or stalled
        _.pull_into_descriptors.append(_.allocator, desc) catch return StreamError.OutOfMemory;

        while (_.pull_into_descriptors.items.len > 0 && _.state == ReadableState.Readable && !_.close_requested) {
            if (_.pull_into_descriptors.items[0].isReady()) {
                break;
            }
            const before_filled = _.pull_into_descriptors.items[0].bytes_filled;
            const before_qbytes = _.queue.totalBytes();
            _.pullIfNeeded();
            if (_.state == ReadableState.Errored) {
                return StreamError.Errored;
            }
            if (_.pull_into_descriptors.items.len == 0) {
                break;
            }
            if (!_.queue.isEmpty()) {
                * = fillPullIntoDescriptorFromQueue(*_.pull_into_descriptors.items[0], *_.queue);
            }
            if (_.pull_into_descriptors.items[0].isReady()) {
                break;
            }
            const after_filled = _.pull_into_descriptors.items[0].bytes_filled;
            const after_qbytes = _.queue.totalBytes();
            if (after_filled == before_filled && after_qbytes == before_qbytes) {
                // Underlying source did not supply more bytes synchronously; avoid infinite loop
                break;
            }
        }

        if (_.state == ReadableState.Errored) {
            return StreamError.Errored;
        }

        const final_desc = if (_.pull_into_descriptors.items.len > 0) _.pull_into_descriptors.orderedRemove(0) else desc;

        if (final_desc.bytes_filled > 0) {
            if (_.close_requested && _.queue.isEmpty()) {
                final_desc.validateClose()?;
                _.state = ReadableState.Closed;
            }
            return ByobReadResult{
                bytes_read: final_desc.bytes_filled,
                done: false,
            };
        }

        if (_.close_requested || _.state == ReadableState.Closed) {
            _.state = ReadableState.Closed;
            return ByobReadResult{
                bytes_read: 0,
                done: true,
            };
        }

        return ByobReadResult{
            bytes_read: 0,
            done: false,
        };
    }

    fn getReader(*_): ReadableStreamDefaultReader ! StreamError {
        if (_.locked) {
            return StreamError.Locked;
        }
        _.locked = true;
        _.reader_is_byob = false;
        unsafe {
            const raw: *ReadableStream! = _ as *ReadableStream!;
            return ReadableStreamDefaultReader{
                stream: raw,
                released: false,
            };
        }
    }

    fn getByobReader(*_): ReadableStreamBYOBReader ! StreamError {
        if (_.locked) {
            return StreamError.Locked;
        }
        _.locked = true;
        _.reader_is_byob = true;
        unsafe {
            const raw: *ReadableStream! = _ as *ReadableStream!;
            return ReadableStreamBYOBReader{
                stream: raw,
                released: false,
            };
        }
    }

    /// Frees an owned chunk returned by `ReadableStreamDefaultReader.read()`.
    fn freeChunk(chunk: []u8) {
        _.allocator.free(chunk);
    }
}

pub struct ReadableStreamDefaultReader {
    stream: *ReadableStream! = undefined,
    released: bool = true,

    fn isLocked(): bool {
        return !_.released;
    }

    fn isClosed(): bool {
        if (_.released) return false;
        unsafe {
            return _.stream.isClosed();
        }
    }

    fn read(*_): StreamReadResult ! StreamError {
        if (_.released) {
            return StreamError.NotLocked;
        }
        unsafe {
            return _.stream.readInternal();
        }
    }

    fn cancel(*_, reason: []const u8): void ! StreamError {
        if (_.released) {
            return StreamError.NotLocked;
        }
        unsafe {
            return _.stream.cancelInternal(reason);
        }
    }

    fn releaseLock(*_) {
        if (_.released) return;
        _.released = true;
        unsafe {
            _.stream.locked = false;
            _.stream.reader_is_byob = false;
        }
    }
}

pub struct ReadableStreamBYOBReader {
    stream: *ReadableStream! = undefined,
    released: bool = true,

    fn isLocked(): bool {
        return !_.released;
    }

    fn isClosed(): bool {
        if (_.released) return false;
        unsafe {
            return _.stream.isClosed();
        }
    }

    /// Zero-copy BYOB read directly into caller-provided `dest` buffer (min = 1 byte).
    fn readInto(*_, dest: []u8): ByobReadResult ! StreamError {
        if (_.released) {
            return StreamError.NotLocked;
        }
        unsafe {
            return _.stream.readIntoInternal(dest);
        }
    }

    /// WHATWG BYOB read with explicit `min` byte floor (Uint8 view).
    fn readIntoMin(*_, dest: []u8, min_bytes: usize): ByobReadResult ! StreamError {
        if (_.released) {
            return StreamError.NotLocked;
        }
        const desc = PullIntoDescriptor.forView(dest, ArrayBufferViewKind.Uint8, min_bytes, PullIntoReaderType.Byob)?;
        unsafe {
            return _.stream.readIntoDescriptorInternal(desc);
        }
    }

    /// WHATWG BYOB read with typed view element_size alignment and minimum element count.
    fn readIntoTyped(
        *_,
        dest: []u8,
        view_kind: ArrayBufferViewKind,
        min_elements: usize,
    ): ByobReadResult ! StreamError {
        if (_.released) {
            return StreamError.NotLocked;
        }
        const desc = PullIntoDescriptor.forView(dest, view_kind, min_elements, PullIntoReaderType.Byob)?;
        unsafe {
            return _.stream.readIntoDescriptorInternal(desc);
        }
    }

    fn cancel(*_, reason: []const u8): void ! StreamError {
        if (_.released) {
            return StreamError.NotLocked;
        }
        unsafe {
            return _.stream.cancelInternal(reason);
        }
    }

    fn releaseLock(*_) {
        if (_.released) return;
        _.released = true;
        unsafe {
            _.stream.locked = false;
            _.stream.reader_is_byob = false;
        }
    }
}
