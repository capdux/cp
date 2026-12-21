// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-streams | Synced: 2026-12-03
// ============================================================================
// packages/web-streams/src/pipe.cp — pipeTo, pipeThrough, AbortSignal, tee & TeeCoordinator
// ============================================================================

const std = @import("std");
import { OwnedBytes } from "cap:col";
import { StreamError, PipeOptions, ReadableState, AbortSignal } from "./errors.cp";
import { ReadableStream, ReadableStreamDefaultReader } from "./readable.cp";
import { WritableStream, WritableStreamDefaultWriter } from "./writable.cp";
import { TransformStream } from "./transform.cp";

fn pipeSignalAborted(options: PipeOptions): bool {
    if (sig := options.signal) {
        unsafe {
            return sig.isAborted();
        }
    }
    return false;
}

fn pipeSignalReason(options: PipeOptions): []const u8 {
    if (sig := options.signal) {
        unsafe {
            return sig.abortReason();
        }
    }
    return "AbortError";
}

/// First terminal trigger that claimed a pipeTo operation (matching WHATWG / moli-streams priority).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum PipeTerminalTrigger {
    None,
    Aborted,
    SourceErrored,
    DestinationErrored,
    SourceClosed,
    DestinationClosed,
}

/// WHATWG shutdownWithAction for pipeTo when aborted via AbortSignal:
/// Performs destination abort FIRST (unless prevent_abort) and source cancel SECOND (unless prevent_cancel).
fn shutdownWithAbort(
    reader: *ReadableStreamDefaultReader,
    writer: *WritableStreamDefaultWriter,
    options: PipeOptions,
    reason: []const u8,
) {
    if (!options.prevent_abort) {
        writer.abort(reason) catch {};
    }
    if (!options.prevent_cancel) {
        reader.cancel(reason) catch {};
    }
}

/// WHATWG ReadableStream.pipeTo(destination, options)
/// Respects preventClose, preventAbort, preventCancel, AbortSignal, concurrent race priorities,
/// backpressure propagation, and strict reader/writer lock release on every exit path.
/// Returns total bytes pumped from `source` to `dest`.
pub fn pipeTo(source: *ReadableStream, dest: *WritableStream, options: PipeOptions): usize ! StreamError {
    if (source.isLocked() || dest.isLocked()) {
        return StreamError.Locked;
    }

    let reader = source.getReader()?;
    defer reader.releaseLock();

    let writer = dest.getWriter()?;
    defer writer.releaseLock();

    // Pre-flight priority per WHATWG / moli-streams:
    // 1. AbortSignal already aborted (dest abort -> source cancel)
    // 2. Source errored (wins over dest errored)
    // 3. Destination errored
    // 4. Source closed
    // 5. Destination closed / closing
    if (pipeSignalAborted(options)) {
        shutdownWithAbort(*reader, *writer, options, pipeSignalReason(options));
        return StreamError.Aborted;
    }

    if (source.isErrored()) {
        if (!options.prevent_abort) {
            writer.abort(source.errorReason()) catch {};
        }
        return StreamError.Errored;
    }
    if (dest.isErrored()) {
        if (!options.prevent_cancel) {
            reader.cancel(dest.errorReason()) catch {};
        }
        return StreamError.Errored;
    }
    if (source.isClosed()) {
        if (!options.prevent_close) {
            writer.close() catch {
                if (pipeSignalAborted(options)) {
                    shutdownWithAbort(*reader, *writer, options, pipeSignalReason(options));
                    return StreamError.Aborted;
                }
                return StreamError.SinkFailed;
            };
            if (pipeSignalAborted(options)) {
                shutdownWithAbort(*reader, *writer, options, pipeSignalReason(options));
                return StreamError.Aborted;
            }
        }
        return 0;
    }
    if (dest.isClosed() || dest.close_requested) {
        if (!options.prevent_cancel) {
            reader.cancel("destination closed") catch {};
        }
        return StreamError.Closed;
    }

    let total_bytes: usize = 0;

    while (true) {
        if (pipeSignalAborted(options)) {
            shutdownWithAbort(*reader, *writer, options, pipeSignalReason(options));
            return StreamError.Aborted;
        }
        if (source.isErrored()) {
            if (!options.prevent_abort) {
                writer.abort(source.errorReason()) catch {};
            }
            return StreamError.Errored;
        }
        if (dest.isErrored()) {
            if (!options.prevent_cancel) {
                reader.cancel(dest.errorReason()) catch {};
            }
            return StreamError.Errored;
        }
        if (source.isClosed()) {
            if (!dest.isClosed() && !dest.close_requested && !options.prevent_close) {
                writer.close() catch {
                    if (pipeSignalAborted(options)) {
                        shutdownWithAbort(*reader, *writer, options, pipeSignalReason(options));
                        return StreamError.Aborted;
                    }
                    return StreamError.SinkFailed;
                };
                if (pipeSignalAborted(options)) {
                    shutdownWithAbort(*reader, *writer, options, pipeSignalReason(options));
                    return StreamError.Aborted;
                }
            }
            break;
        }

        // Backpressure check: if destination is not ready and buffered, drain it before pulling more
        if (!writer.ready()) {
            if (dest.isErrored()) {
                if (!options.prevent_cancel) {
                    reader.cancel(dest.errorReason()) catch {};
                }
                return StreamError.Errored;
            }
            if (dest.isClosed() || dest.close_requested) {
                if (!options.prevent_cancel) {
                    reader.cancel("destination closed") catch {};
                }
                return StreamError.Closed;
            }
            if (dest.queueLen() > 0 && dest.auto_drain) {
                * = dest.drain() catch {
                    if (pipeSignalAborted(options)) {
                        shutdownWithAbort(*reader, *writer, options, pipeSignalReason(options));
                        return StreamError.Aborted;
                    }
                    if (!options.prevent_cancel) {
                        reader.cancel(dest.errorReason()) catch {};
                    }
                    return StreamError.SinkFailed;
                };
            }
            // If destination is explicitly buffered (`auto_drain == false`) and backpressured, stop pumping
            // so caller can observe backpressure and drain later.
            if (!writer.ready()) {
                break;
            }
        }

        // in_flight_read
        const res = reader.read() catch {
            if (pipeSignalAborted(options)) {
                shutdownWithAbort(*reader, *writer, options, pipeSignalReason(options));
                return StreamError.Aborted;
            }
            if (!options.prevent_abort) {
                writer.abort(source.errorReason()) catch {};
            }
            return StreamError.Errored;
        };

        // Race 1: AbortSignal triggered during in_flight_read (source.pull)
        if (pipeSignalAborted(options)) {
            if (chunk := res.value) {
                source.freeChunk(chunk);
            }
            shutdownWithAbort(*reader, *writer, options, pipeSignalReason(options));
            return StreamError.Aborted;
        }

        // Race 2: Destination errored asynchronously during in_flight_read (including when source closed)
        if (dest.isErrored()) {
            if (chunk := res.value) {
                source.freeChunk(chunk);
            }
            if (!res.done && !source.isClosed() && !options.prevent_cancel) {
                reader.cancel(dest.errorReason()) catch {};
            }
            return StreamError.Errored;
        }

        // Race 3: Source closed (in_flight_close)
        if (res.done) {
            if (dest.isClosed() || dest.close_requested) {
                break;
            }
            if (!options.prevent_close) {
                writer.close() catch {
                    if (pipeSignalAborted(options)) {
                        shutdownWithAbort(*reader, *writer, options, pipeSignalReason(options));
                        return StreamError.Aborted;
                    }
                    return StreamError.SinkFailed;
                };
                // Race 4: AbortSignal triggered during in_flight_close (sink.close)
                if (pipeSignalAborted(options)) {
                    shutdownWithAbort(*reader, *writer, options, pipeSignalReason(options));
                    return StreamError.Aborted;
                }
            }
            break;
        }

        // Race 5: Destination closed asynchronously during in_flight_read while source still has chunks
        if (dest.isClosed() || dest.close_requested) {
            if (chunk := res.value) {
                source.freeChunk(chunk);
            }
            if (!options.prevent_cancel) {
                reader.cancel("destination closed") catch {};
            }
            return StreamError.Closed;
        }

        // in_flight_write
        if (chunk := res.value) {
            defer source.freeChunk(chunk);
            writer.write(chunk) catch {
                if (pipeSignalAborted(options)) {
                    shutdownWithAbort(*reader, *writer, options, pipeSignalReason(options));
                    return StreamError.Aborted;
                }
                if (!options.prevent_cancel) {
                    reader.cancel(dest.errorReason()) catch {};
                }
                return StreamError.SinkFailed;
            };
            total_bytes += chunk.len;

            // Race 6: AbortSignal triggered during in_flight_write (sink.write)
            if (pipeSignalAborted(options)) {
                shutdownWithAbort(*reader, *writer, options, pipeSignalReason(options));
                return StreamError.Aborted;
            }
            // Race 7: Source errored asynchronously during in_flight_write (sink.write)
            if (source.isErrored()) {
                if (!options.prevent_abort) {
                    writer.abort(source.errorReason()) catch {};
                }
                return StreamError.Errored;
            }
            // Race 8: Destination errored asynchronously during in_flight_write
            if (dest.isErrored()) {
                if (!options.prevent_cancel) {
                    reader.cancel(dest.errorReason()) catch {};
                }
                return StreamError.Errored;
            }
        }
    }

    return total_bytes;
}

/// WHATWG ReadableStream.pipeThrough(transform, options)
/// Pumps `source` through `transform` (calling `transform` and `flush`), populating `transform.readable`
/// for downstream consumption or further `pipeThrough` / `pipeTo` chaining.
pub fn pipeThrough(source: *ReadableStream, transform: *TransformStream, options: PipeOptions): usize ! StreamError {
    if (source.isLocked() || transform.writable.isLocked()) {
        return StreamError.Locked;
    }

    let reader = source.getReader()?;
    defer reader.releaseLock();

    if (pipeSignalAborted(options)) {
        const reason = pipeSignalReason(options);
        if (!options.prevent_abort) {
            transform.abort(reason);
        }
        if (!options.prevent_cancel) {
            reader.cancel(reason) catch {};
        }
        return StreamError.Aborted;
    }

    if (source.isErrored()) {
        if (!options.prevent_abort) {
            transform.abort(source.errorReason());
        }
        return StreamError.Errored;
    }
    if (transform.writable.isErrored() || transform.readable.isErrored()) {
        if (!options.prevent_cancel) {
            reader.cancel("transform errored") catch {};
        }
        return StreamError.Errored;
    }

    let total_input_bytes: usize = 0;

    while (true) {
        if (pipeSignalAborted(options)) {
            const reason = pipeSignalReason(options);
            if (!options.prevent_abort) {
                transform.abort(reason);
            }
            if (!options.prevent_cancel) {
                reader.cancel(reason) catch {};
            }
            return StreamError.Aborted;
        }

        const res = reader.read() catch {
            if (!options.prevent_abort) {
                transform.abort(source.errorReason());
            }
            return StreamError.Errored;
        };

        if (pipeSignalAborted(options)) {
            if (chunk := res.value) {
                source.freeChunk(chunk);
            }
            const reason = pipeSignalReason(options);
            if (!options.prevent_abort) {
                transform.abort(reason);
            }
            if (!options.prevent_cancel) {
                reader.cancel(reason) catch {};
            }
            return StreamError.Aborted;
        }

        if (res.done) {
            if (!options.prevent_close) {
                transform.close() catch {
                    return StreamError.TransformFailed;
                };
            }
            break;
        }

        if (chunk := res.value) {
            defer source.freeChunk(chunk);
            transform.write(chunk) catch {
                if (!options.prevent_cancel) {
                    reader.cancel("transform failed") catch {};
                }
                return StreamError.TransformFailed;
            };
            total_input_bytes += chunk.len;
        }
    }

    return total_input_bytes;
}

pub struct TeePair {
    branch1: ReadableStream = undefined,
    branch2: ReadableStream = undefined,

    fn deinit(*_) {
        _.branch1.deinit();
        _.branch2.deinit();
    }
}

/// WHATWG ReadableStream.tee()
/// Splits `source` into two independent ReadableStream branches that each receive an identical clone
/// of every chunk and can be consumed, backpressured, or canceled independently without blocking each other.
pub fn tee(source: *ReadableStream, allocator: std.mem.Allocator): TeePair ! StreamError {
    return teeWithOptions(source, allocator, false);
}

/// WHATWG ReadableStreamDefaultTee with explicit `clone_for_branch2` option.
pub fn teeWithOptions(
    source: *ReadableStream,
    allocator: std.mem.Allocator,
    clone_for_branch2: bool,
): TeePair ! StreamError {
    if (source.isLocked()) {
        return StreamError.Locked;
    }

    let reader = source.getReader()?;
    defer reader.releaseLock();

    let b1 = ReadableStream.init(allocator, source.strategy);
    let b2 = ReadableStream.init(allocator, source.strategy);

    if (source.isErrored()) {
        const reason = source.errorReason();
        b1.errorStream(reason);
        b2.errorStream(reason);
        return TeePair{ branch1: b1, branch2: b2 };
    }

    while (true) {
        const res = reader.read() catch {
            const reason = source.errorReason();
            b1.errorStream(reason);
            b2.errorStream(reason);
            return TeePair{ branch1: b1, branch2: b2 };
        };

        if (res.done) {
            b1.close() catch {};
            b2.close() catch {};
            break;
        }

        if (chunk := res.value) {
            defer source.freeChunk(chunk);
            b1.enqueue(chunk) catch {
                b1.deinit();
                b2.deinit();
                return StreamError.OutOfMemory;
            };
            if (clone_for_branch2) {
                const cloned = OwnedBytes.fromSlice(allocator, chunk) catch {
                    b1.deinit();
                    b2.deinit();
                    return StreamError.OutOfMemory;
                };
                b2.enqueue(cloned.asSlice()) catch {
                    b1.deinit();
                    b2.deinit();
                    return StreamError.OutOfMemory;
                };
            } else {
                b2.enqueue(chunk) catch {
                    b1.deinit();
                    b2.deinit();
                    return StreamError.OutOfMemory;
                };
            }
        }
    }

    return TeePair{ branch1: b1, branch2: b2 };
}

/// Incremental Tee coordinator matching WHATWG ReadableStreamDefaultTee / moli-streams `tee.rs`:
/// - Coordinates backpressure across both branches (`shouldPull` / `pullIfNeeded`)
/// - Supports `clone_for_branch2` explicit deep cloning
/// - Single-branch cancel never blocks the surviving branch
/// - Canceling both branches aggregates `[reason1, reason2]` and cancels the upstream source once
pub struct TeeCoordinator {
    allocator: std.mem.Allocator = undefined,
    source: *ReadableStream! = undefined,
    branch1: ReadableStream = undefined,
    branch2: ReadableStream = undefined,
    clone_for_branch2: bool = false,
    branch2_clone_count: usize = 0,
    reading: bool = false,
    read_again: bool = false,
    canceled1: bool = false,
    canceled2: bool = false,
    reason1: ([]u8)? = null,
    reason2: ([]u8)? = null,
    aggregated_cancel_reason: ([]u8)? = null,
    source_canceled: bool = false,

    static fn init(source: *ReadableStream, allocator: std.mem.Allocator): TeeCoordinator ! StreamError {
        return TeeCoordinator.initWithOptions(source, allocator, false);
    }

    static fn initWithOptions(
        source: *ReadableStream,
        allocator: std.mem.Allocator,
        clone_for_branch2: bool,
    ): TeeCoordinator ! StreamError {
        if (source.isLocked()) {
            return StreamError.Locked;
        }
        source.locked = true;
        unsafe {
            return TeeCoordinator{
                allocator: allocator,
                source: source as *ReadableStream!,
                branch1: ReadableStream.init(allocator, source.strategy),
                branch2: ReadableStream.init(allocator, source.strategy),
                clone_for_branch2: clone_for_branch2,
                branch2_clone_count: 0,
                reading: false,
                read_again: false,
                canceled1: false,
                canceled2: false,
                reason1: null,
                reason2: null,
                aggregated_cancel_reason: null,
                source_canceled: false,
            };
        }
    }

    fn deinit(*_) {
        _.branch1.deinit();
        _.branch2.deinit();
        if (r1 := _.reason1) {
            unsafe {
                _.allocator.free(r1);
            }
            _.reason1 = null;
        }
        if (r2 := _.reason2) {
            unsafe {
                _.allocator.free(r2);
            }
            _.reason2 = null;
        }
        if (agg := _.aggregated_cancel_reason) {
            unsafe {
                _.allocator.free(agg);
            }
            _.aggregated_cancel_reason = null;
        }
        unsafe {
            _.source.locked = false;
        }
    }

    fn isSourceCanceled(): bool {
        return _.source_canceled;
    }

    fn cancelReason1(): []const u8 {
        if (r := _.reason1) return r;
        return "";
    }

    fn cancelReason2(): []const u8 {
        if (r := _.reason2) return r;
        return "";
    }

    fn aggregatedCancelReason(): []const u8 {
        if (r := _.aggregated_cancel_reason) return r;
        return "";
    }

    /// Returns true if at least one active (non-canceled, readable) branch has desiredSize > 0.
    fn shouldPull(): bool {
        if (_.canceled1 && _.canceled2) return false;
        let b1_wants = false;
        if (!_.canceled1 && _.branch1.isReadable() && !_.branch1.close_requested) {
            if (ds1 := _.branch1.desiredSize()) {
                if (ds1 > 0.0) b1_wants = true;
            }
        }
        let b2_wants = false;
        if (!_.canceled2 && _.branch2.isReadable() && !_.branch2.close_requested) {
            if (ds2 := _.branch2.desiredSize()) {
                if (ds2 > 0.0) b2_wants = true;
            }
        }
        return b1_wants || b2_wants;
    }

    /// Pulls from upstream only when at least one active branch has capacity (backpressure-aware).
    fn pullIfNeeded(*_): bool ! StreamError {
        if (!_.shouldPull()) return false;
        return _.pullOne();
    }

    /// Pulls one chunk from upstream source and fans it out to all non-canceled branches.
    /// Returns `true` if a chunk was pulled, `false` if upstream reached EOF.
    fn pullOne(*_): bool ! StreamError {
        if (_.reading) {
            _.read_again = true;
            return false;
        }
        _.reading = true;
        defer _.reading = false;

        unsafe {
            const res = _.source.readInternal() catch {
                const reason = _.source.errorReason();
                if (!_.canceled1) _.branch1.errorStream(reason);
                if (!_.canceled2) _.branch2.errorStream(reason);
                return StreamError.Errored;
            };
            if (res.done) {
                if (!_.canceled1 && !_.branch1.close_requested && _.branch1.isReadable()) {
                    _.branch1.close() catch {};
                }
                if (!_.canceled2 && !_.branch2.close_requested && _.branch2.isReadable()) {
                    _.branch2.close() catch {};
                }
                return false;
            }
            if (chunk := res.value) {
                defer _.source.freeChunk(chunk);
                if (!_.canceled1 && _.branch1.isReadable() && !_.branch1.close_requested) {
                    _.branch1.enqueue(chunk)?;
                }
                if (!_.canceled2 && _.branch2.isReadable() && !_.branch2.close_requested) {
                    if (_.clone_for_branch2) {
                        const cloned = OwnedBytes.fromSlice(_.allocator, chunk) catch return StreamError.OutOfMemory;
                        _.branch2.enqueue(cloned.asSlice())?;
                        _.branch2_clone_count += 1;
                    } else {
                        _.branch2.enqueue(chunk)?;
                    }
                }
                return true;
            }
            return false;
        }
    }

    fn finalizeCompositeCancel(*_) {
        if (!_.canceled1 || !_.canceled2 || _.source_canceled) return;
        _.source_canceled = true;

        const r1 = _.cancelReason1();
        const r2 = _.cancelReason2();
        // Format composite reason as "[reason1, reason2]" matching WHATWG CreateArrayFromList(«reason1, reason2»)
        const total_len = 1 + r1.len + 2 + r2.len + 1;
        let out = OwnedBytes.init(_.allocator);
        let ok = true;
        out.reserve(total_len) catch { ok = false; };
        if (ok) {
            out.appendByte('[') catch { ok = false; };
        }
        if (ok && r1.len > 0) {
            out.appendSlice(r1) catch { ok = false; };
        }
        if (ok) {
            out.appendSlice(", ") catch { ok = false; };
        }
        if (ok && r2.len > 0) {
            out.appendSlice(r2) catch { ok = false; };
        }
        if (ok) {
            out.appendByte(']') catch { ok = false; };
        }
        const buf: ([]u8)? = if (ok) (out.toOwnedSlice() catch null) else null;
        if (composite := buf) {
            _.aggregated_cancel_reason = composite;
            unsafe {
                _.source.cancelInternal(composite) catch {};
            }
        } else {
            unsafe {
                _.source.cancelInternal(r1) catch {};
            }
        }
    }

    fn cancelBranch1(*_, reason: []const u8) {
        if (_.canceled1) return;
        _.canceled1 = true;
        if (reason.len > 0) {
            _.reason1 = unsafe { _.allocator.dupe(u8, reason) } catch null;
        }
        _.branch1.cancelInternal(reason) catch {};
        _.finalizeCompositeCancel();
    }

    fn cancelBranch2(*_, reason: []const u8) {
        if (_.canceled2) return;
        _.canceled2 = true;
        if (reason.len > 0) {
            _.reason2 = unsafe { _.allocator.dupe(u8, reason) } catch null;
        }
        _.branch2.cancelInternal(reason) catch {};
        _.finalizeCompositeCancel();
    }
}
