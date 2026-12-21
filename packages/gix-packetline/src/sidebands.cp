// Sideband demultiplexing reader (ported from crates.io/gix-packetline@0.24.2 src/blocking_io/sidebands.rs)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { isValidUtf8 } from "cap:utf8";
import {
    U16_HEX_BYTES,
    PacketLineError,
    PacketLineRef,
    TextRef,
    BandRef,
} from "./types.cp";
import { ProgressAction, StreamingPeekableIter } from "./reader.cp";

/// Callback invoked for sideband Channel 2 (`is_error = false`) and Channel 3 (`is_error = true`) frames.
pub type ProgressCallback = *const fn (ctx: (*anyopaque)?, is_error: bool, text: []const u8) ProgressAction;

/// Sideband-aware buffered reader over a `StreamingPeekableIter(R)`.
///
/// When a progress callback is configured, each incoming packet line is decoded as a sideband
/// frame (`1` = Data exposed through `read()`/`fillBuf()`, `2` = Progress dispatched to callback,
/// `3` = Error dispatched to callback). Without a progress callback, raw data packet lines are
/// yielded directly as a continuous byte stream.
pub fn WithSidebands(comptime R: type): type {
    return struct {
        const Self = @This();
        const Parent = StreamingPeekableIter(R);

        parent: *Parent,
        callback: ProgressCallback?,
        callback_ctx: (*anyopaque)?,
        pos: usize,
        cap: usize,

        /// Create a `WithSidebands` reader without a progress handler (plain data packet lines).
        pub static fn init(parent_iter: *Parent): Self {
            return Self {
                parent: parent_iter,
                callback: null,
                callback_ctx: null,
                pos: 0,
                cap: 0,
            };
        }

        /// Create a `WithSidebands` reader with a sideband progress/error handler.
        pub static fn withProgressHandler(
            parent_iter: *Parent,
            ctx: (*anyopaque)?,
            handler: ProgressCallback,
        ): Self {
            return Self {
                parent: parent_iter,
                callback: handler,
                callback_ctx: ctx,
                pos: 0,
                cap: 0,
            };
        }

        /// Create a `WithSidebands` reader explicitly disabling sideband decoding.
        pub static fn withoutProgressHandler(parent_iter: *Parent): Self {
            return Self.init(parent_iter);
        }

        /// Reset the parent iterator on teardown (mirrors Rust `Drop for WithSidebands`).
        pub fn deinit(*_) {
            _.parent.reset();
        }

        /// Forward `resetWith` to the parent iterator.
        pub fn resetWith(*_, stop_delimiters: []const PacketLineRef) {
            _.parent.resetWith(stop_delimiters);
            _.pos = 0;
            _.cap = 0;
        }

        /// Return the delimiter that stopped the parent iterator, if any.
        pub fn stoppedAt(): PacketLineRef? {
            return _.parent.stoppedAt();
        }

        /// Install or clear the sideband progress/error callback.
        pub fn setProgressHandler(*_, ctx: (*anyopaque)?, handler: ProgressCallback?) {
            _.callback = handler;
            _.callback_ctx = ctx;
        }

        /// Peek the next raw data packet line directly from the parent (bypasses sideband decoding).
        pub fn peekDataLine(*_): PacketLineError!([]const u8)? {
            const maybe_line = try _.parent.peekLine();
            if (line := maybe_line) {
                return line.asSlice();
            }
            return null;
        }

        /// Read a single raw packet line directly from the parent (requires no buffered partial data).
        pub fn readDataLine(*_): PacketLineError!PacketLineRef? {
            if (_.pos < _.cap) {
                return PacketLineError.IoError;
            }
            _.pos = 0;
            _.cap = 0;
            return _.parent.readLine();
        }

        /// Refill the internal view with the next payload chunk (demultiplexing sideband channels 2 & 3).
        /// Returns an empty slice at EOF or upon reaching a parent delimiter.
        pub fn fillBuf(*_): PacketLineError![]const u8 {
            if (_.pos >= _.cap) {
                let ofs: usize = 0;
                let data_len: usize = 0;

                while (true) {
                    const maybe_line = try _.parent.readLine();
                    const line = maybe_line orelse {
                        ofs = 0;
                        data_len = 0;
                        break;
                    };

                    if (cb := _.callback) {
                        const band = try line.decodeBand();
                        const ENCODED_BAND: usize = 1;
                        switch (band) {
                            .Data => |d| {
                                if (d.len == 0) continue;
                                ofs = U16_HEX_BYTES + ENCODED_BAND;
                                data_len = d.len;
                                break;
                            },
                            .Progress => |d| {
                                const text = TextRef.fromSlice(d).asSlice();
                                if (cb(_.callback_ctx, false, text).isBreak()) {
                                    return PacketLineError.InterruptedByUser;
                                }
                            },
                            .Error => |d| {
                                const text = TextRef.fromSlice(d).asSlice();
                                if (cb(_.callback_ctx, true, text).isBreak()) {
                                    return PacketLineError.InterruptedByUser;
                                }
                            },
                        }
                    } else {
                        if (d := line.asSlice()) {
                            ofs = U16_HEX_BYTES;
                            data_len = d.len;
                            break;
                        }
                        return PacketLineError.UnexpectedEof;
                    }
                }
                _.pos = ofs;
                _.cap = ofs + data_len;
            }
            const backing = _.parent.activeBuf();
            if (_.cap > backing.len) return &.{};
            return backing[_.pos.._.cap];
        }

        /// Mark `amt` bytes of the current buffer as consumed.
        pub fn consume(*_, amt: usize) {
            const next_pos = _.pos + amt;
            _.pos = if (next_pos < _.cap) next_pos else _.cap;
        }

        /// Read up to `dest.len` demultiplexed payload bytes into `dest`. Returns `0` at EOF/delimiter.
        pub fn read(*_, dest: []u8): PacketLineError!usize {
            if (dest.len == 0) return 0;
            const rem = try _.fillBuf();
            if (rem.len == 0) return 0;
            const n = if (rem.len < dest.len) rem.len else dest.len;
            @memcpy(dest[0..n], rem[0..n]);
            _.consume(n);
            return n;
        }

        /// Read all remaining demultiplexed payload bytes until EOF or delimiter into an allocated slice.
        pub fn readAll(*_, alloc: std.mem.Allocator): PacketLineError![]u8 {
            let out = OwnedBytes.init(alloc);
            while (true) {
                const chunk = try _.fillBuf();
                if (chunk.len == 0) break;
                out.appendSlice(chunk) catch return PacketLineError.OutOfMemory;
                _.consume(chunk.len);
            }
            return out.toOwnedSlice() catch return PacketLineError.OutOfMemory;
        }

        /// Read one packet line of UTF-8 text into `out_buf` (mirrors `WithSidebands::read_line_to_string`).
        pub fn readLineToUtf8(*_, alloc: std.mem.Allocator, out_buf: *std.ArrayListUnmanaged(u8)): PacketLineError!usize {
            if (_.pos < _.cap) {
                return PacketLineError.IoError;
            }
            const chunk = try _.fillBuf();
            if (chunk.len == 0) return 0;
            if (!isValidUtf8(chunk)) {
                return PacketLineError.InvalidUtf8;
            }
            out_buf.appendSlice(alloc, chunk) catch return PacketLineError.OutOfMemory;
            const n = chunk.len;
            _.pos = 0;
            _.cap = 0;
            return n;
        }
    };
}

/// Built-in progress/error collector for `WithSidebands` that records all Channel 2 (progress)
/// and Channel 3 (error) messages and optionally aborts on error frames.
pub struct SidebandCollector {
    alloc: std.mem.Allocator;
    progress_lines: std.ArrayListUnmanaged([]u8);
    error_lines: std.ArrayListUnmanaged([]u8);
    abort_on_error: bool;

    /// Initialize an empty `SidebandCollector`.
    pub static fn init(alloc: std.mem.Allocator, abort_on_err: bool): SidebandCollector {
        return SidebandCollector {
            alloc: alloc,
            progress_lines: std.ArrayListUnmanaged([]u8).empty,
            error_lines: std.ArrayListUnmanaged([]u8).empty,
            abort_on_error: abort_on_err,
        };
    }

    /// Release all recorded progress and error strings.
    pub fn deinit(*_) {
        for (line of _.progress_lines.items) {
            unsafe { _.alloc.free(line); }
        }
        _.progress_lines.deinit(_.alloc);
        for (line of _.error_lines.items) {
            unsafe { _.alloc.free(line); }
        }
        _.error_lines.deinit(_.alloc);
    }

    /// Return the slice of recorded Channel 2 progress messages.
    pub fn progressMessages(): []const []u8 {
        return _.progress_lines.items;
    }

    /// Return the slice of recorded Channel 3 error messages.
    pub fn errorMessages(): []const []u8 {
        return _.error_lines.items;
    }

    /// Static callback adapter compatible with `WithSidebands.withProgressHandler`.
    pub static fn onProgress(ctx: (*anyopaque)?, is_error: bool, text: []const u8): ProgressAction {
        const raw_ptr = ctx orelse return .Continue;
        let collector: *SidebandCollector = unsafe { @ptrCast(@alignCast(raw_ptr)) };
        const copy = unsafe { collector.alloc.dupe(u8, text) } catch return .Break;
        if (is_error) {
            collector.error_lines.append(collector.alloc, copy) catch {
                unsafe { collector.alloc.free(copy); }
                return .Break;
            };
            if (collector.abort_on_error) return .Break;
        } else {
            collector.progress_lines.append(collector.alloc, copy) catch {
                unsafe { collector.alloc.free(copy); }
                return .Break;
            };
        }
        return .Continue;
    }
}
