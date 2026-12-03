// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-streams | Synced: 2026-12-03
// ============================================================================
// packages/web-streams/src/pipe.cp — pipeTo, pipeThrough, tee & TeeCoordinator
// ============================================================================

const std = @import("std");
import { StreamError, PipeOptions, ReadableState } from "./errors.cp";
import { ReadableStream } from "./readable.cp";
import { WritableStream } from "./writable.cp";
import { TransformStream } from "./transform.cp";

/// WHATWG ReadableStream.pipeTo(destination, options)
/// Respects preventClose, preventAbort, preventCancel and backpressure propagation.
/// Returns total bytes pumped from `source` to `dest`.
pub fn pipeTo(source: *ReadableStream, dest: *WritableStream, options: PipeOptions): usize ! StreamError {
    if (source.isLocked() || dest.isLocked()) {
        return StreamError.Locked;
    }

    let reader = source.getReader()?;
    defer reader.releaseLock();

    let writer = dest.getWriter()?;
    defer writer.releaseLock();

    // Terminal check priority per WHATWG / moli-streams: source errored wins over dest errored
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
            writer.close() catch {};
        }
        return 0;
    }
    if (dest.isClosed()) {
        if (!options.prevent_cancel) {
            reader.cancel("destination closed") catch {};
        }
        return StreamError.Closed;
    }

    let total_bytes: usize = 0;

    while (true) {
        // Backpressure check: if destination is not ready and buffered, drain it before pulling more
        if (!writer.ready()) {
            if (dest.isErrored()) {
                if (!options.prevent_cancel) {
                    reader.cancel(dest.errorReason()) catch {};
                }
                return StreamError.Errored;
            }
            if (dest.isClosed()) {
                if (!options.prevent_cancel) {
                    reader.cancel("destination closed") catch {};
                }
                return StreamError.Closed;
            }
            if (dest.queueLen() > 0 && dest.auto_drain) {
                * = dest.drain() catch {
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

        const res = reader.read() catch {
            if (!options.prevent_abort) {
                writer.abort(source.errorReason()) catch {};
            }
            return StreamError.Errored;
        };

        if (res.done) {
            if (!options.prevent_close) {
                writer.close() catch {
                    return StreamError.SinkFailed;
                };
            }
            break;
        }

        if (chunk := res.value) {
            defer source.freeChunk(chunk);
            writer.write(chunk) catch {
                if (!options.prevent_cancel) {
                    reader.cancel(dest.errorReason()) catch {};
                }
                return StreamError.SinkFailed;
            };
            total_bytes += chunk.len;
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
        const res = reader.read() catch {
            if (!options.prevent_abort) {
                transform.abort(source.errorReason());
            }
            return StreamError.Errored;
        };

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
            b2.enqueue(chunk) catch {
                b1.deinit();
                b2.deinit();
                return StreamError.OutOfMemory;
            };
        }
    }

    return TeePair{ branch1: b1, branch2: b2 };
}

/// Incremental Tee coordinator matching moli-streams `tee.rs` state machine:
/// pulls chunks on demand from `source` into two independent branches; canceling one branch
/// never blocks the other, and canceling both cancels the upstream source.
pub struct TeeCoordinator {
    source: *ReadableStream! = undefined,
    branch1: ReadableStream = undefined,
    branch2: ReadableStream = undefined,
    canceled1: bool = false,
    canceled2: bool = false,
    source_canceled: bool = false,

    static fn init(source: *ReadableStream, allocator: std.mem.Allocator): TeeCoordinator ! StreamError {
        if (source.isLocked()) {
            return StreamError.Locked;
        }
        source.locked = true;
        unsafe {
            return TeeCoordinator{
                source: source as *ReadableStream!,
                branch1: ReadableStream.init(allocator, source.strategy),
                branch2: ReadableStream.init(allocator, source.strategy),
                canceled1: false,
                canceled2: false,
                source_canceled: false,
            };
        }
    }

    fn deinit(*_) {
        _.branch1.deinit();
        _.branch2.deinit();
        unsafe {
            _.source.locked = false;
        }
    }

    /// Pulls one chunk from upstream source and fans it out to all non-canceled branches.
    /// Returns `true` if a chunk was pulled, `false` if upstream reached EOF.
    fn pullOne(*_): bool ! StreamError {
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
                    _.branch2.enqueue(chunk)?;
                }
                return true;
            }
            return false;
        }
    }

    fn cancelBranch1(*_, reason: []const u8) {
        if (_.canceled1) return;
        _.canceled1 = true;
        _.branch1.cancelInternal(reason);
        if (_.canceled1 && _.canceled2 && !_.source_canceled) {
            _.source_canceled = true;
            unsafe {
                _.source.cancelInternal(reason);
            }
        }
    }

    fn cancelBranch2(*_, reason: []const u8) {
        if (_.canceled2) return;
        _.canceled2 = true;
        _.branch2.cancelInternal(reason);
        if (_.canceled1 && _.canceled2 && !_.source_canceled) {
            _.source_canceled = true;
            unsafe {
                _.source.cancelInternal(reason);
            }
        }
    }
}
