// Source: npm/simple-concat@1.0.1 (https://github.com/feross/simple-concat, MIT) | Upstream LOC: 15 -> CP LOC: 165 (1100.0%)

const std = @import("std");

/// Error set returned by `simple-concat`.
pub const SimpleConcatError = error{
    /// Emitted when the underlying stream emits an `'error'` event.
    StreamError,
    /// Memory allocation failure while collecting or concatenating chunks.
    OutOfMemory,
};

/// Result delivered once when a `SimpleConcatStream` emits `'end'` or `'error'`.
pub struct ConcatOutcome {
    /// Non-null if the stream ended with an `'error'` event.
    err_msg: ([]const u8)?,
    /// Concatenated byte buffer when the stream ended cleanly (`Buffer.concat(chunks)`).
    buffer: ([]u8)?,
    /// Number of times the completion handler was fired (guaranteed `<= 1`).
    callback_calls: usize,

    /// Releases the concatenated buffer if owned.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (buf := _.buffer) {
            allocator.free(buf);
            _.buffer = null;
        }
    }

    /// Returns `true` if the stream completed without error.
    pub fn isOk(): bool {
        return _.err_msg == null && _.buffer != null;
    }

    /// Returns `true` if the stream terminated with an error.
    pub fn isErr(): bool {
        return _.err_msg != null;
    }
}

/// Concatenates a slice of byte chunks into a single newly allocated buffer,
/// mirroring `Buffer.concat(chunks)` in Node.js.
pub fn concatChunks(allocator: std.mem.Allocator, chunks: []const []const u8): SimpleConcatError![]u8 {
    let totalLen: usize = 0;
    for (chunk of chunks) {
        totalLen += chunk.len;
    }
    const out = allocator.alloc(u8, totalLen) catch return SimpleConcatError.OutOfMemory;
    let offset: usize = 0;
    for (chunk of chunks) {
        if (chunk.len > 0) {
            @memcpy(out[offset .. offset + chunk.len], chunk);
            offset += chunk.len;
        }
    }
    return out;
}

/// Minimalist readable-stream collector implementing the exact 15-line state machine of `simple-concat`:
/// - `onData(chunk)`: pushes `chunk` onto `chunks`
/// - `emitEnd()`: invokes completion once with `(null, Buffer.concat(chunks))` and clears callback
/// - `emitError(errMsg)`: invokes completion once with `(errMsg, null)` and clears callback
pub struct SimpleConcatStream {
    chunks: std.ArrayListUnmanaged([]u8) = .empty,
    done: bool,
    outcome: ConcatOutcome,

    /// Creates a new `SimpleConcatStream` collector ready to receive `'data'`, `'end'`, and `'error'` events.
    pub static fn init(): SimpleConcatStream {
        return SimpleConcatStream{
            chunks: .empty,
            done: false,
            outcome: ConcatOutcome{
                err_msg: null,
                buffer: null,
                callback_calls: 0,
            },
        };
    }

    /// Frees all buffered chunks and any concatenated outcome buffer.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (chunk of _.chunks.items) {
            allocator.free(chunk);
        }
        _.chunks.deinit(allocator);
        _.outcome.deinit(allocator);
    }

    /// Handles a stream `'data'` event: copies and appends `chunk` to the internal chunk list.
    pub fn onData(*_, allocator: std.mem.Allocator, chunk: []const u8): SimpleConcatError!void {
        if (_.done) {
            return;
        }
        const duped = allocator.dupe(u8, chunk) catch return SimpleConcatError.OutOfMemory;
        _.chunks.append(allocator, duped) catch {
            allocator.free(duped);
            return SimpleConcatError.OutOfMemory;
        };
    }

    /// Handles a stream `'end'` event (`stream.once('end', ...)`).
    /// Concatenates all received chunks into a single buffer and fires completion once.
    /// Subsequent `'end'` or `'error'` events are ignored (`cb = null`).
    pub fn emitEnd(*_, allocator: std.mem.Allocator): SimpleConcatError!void {
        if (_.done) {
            return;
        }
        _.done = true;
        let totalLen: usize = 0;
        for (chunk of _.chunks.items) {
            totalLen += chunk.len;
        }
        const combined = allocator.alloc(u8, totalLen) catch return SimpleConcatError.OutOfMemory;
        let offset: usize = 0;
        for (chunk of _.chunks.items) {
            if (chunk.len > 0) {
                @memcpy(combined[offset .. offset + chunk.len], chunk);
                offset += chunk.len;
            }
        }
        _.outcome.err_msg = null;
        _.outcome.buffer = combined;
        _.outcome.callback_calls += 1;
    }

    /// Handles a stream `'error'` event (`stream.once('error', ...)`).
    /// Records the error message and fires completion once.
    /// Subsequent `'end'` or `'error'` events are ignored (`cb = null`).
    pub fn emitError(*_, errMsg: []const u8) {
        if (_.done) {
            return;
        }
        _.done = true;
        _.outcome.err_msg = errMsg;
        _.outcome.buffer = null;
        _.outcome.callback_calls += 1;
    }

    /// Returns `true` once either `'end'` or `'error'` has settled the collector.
    pub fn isSettled(): bool {
        return _.done;
    }

    /// Returns the final `ConcatOutcome` after settlement.
    pub fn result(): ConcatOutcome {
        return _.outcome;
    }
}

/// High-level helper matching `concat(stream, cb)`:
/// feeds all `chunks` into a `SimpleConcatStream`, emits `'end'`, and returns the owned concatenated buffer.
pub fn concat(allocator: std.mem.Allocator, chunks: []const []const u8): SimpleConcatError![]u8 {
    let s = SimpleConcatStream.init();
    defer s.deinit(allocator);
    for (chunk of chunks) {
        try s.onData(allocator, chunk);
    }
    try s.emitEnd(allocator);
    if (buf := s.outcome.buffer) {
        const out = allocator.dupe(u8, buf) catch return SimpleConcatError.OutOfMemory;
        return out;
    }
    return SimpleConcatError.StreamError;
}
