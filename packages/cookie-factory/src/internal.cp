// Core WriteContext, gen(), genSimple(), and BackToTheBuffer support for cookie-factory
// Mirrors crates.io/cookie-factory@0.3.3 `src/internal.rs`.
const std = @import("std");
import { GenError, GenErrorDetail, SeekFrom, SliceWriter, Cursor, VecWriter } from "./io_compat.cp";

pub { GenError, GenErrorDetail, SeekFrom, SliceWriter, Cursor, VecWriter };

/// Result tuple returned by `gen(serializer, writer)`: the updated writer and bytes written.
pub fn GenOutput(comptime W: type): type {
    return struct {
        write: W,
        position: u64,
    };
}

/// Context around a writer `W` that is threaded through all serializing combinators.
/// Tracks the cumulative byte `position` written since serialization began.
pub fn WriteContext(comptime W: type): type {
    return struct {
        pub write: W,
        pub position: u64,

        const Self = @This();

        /// Wrap `writer` in a `WriteContext` starting at position 0.
        pub static fn from(writer: W): Self {
            return Self {
                write: writer,
                position: 0,
            };
        }

        /// Wrap `writer` in a `WriteContext` starting at an explicit `position`.
        pub static fn fromWithPosition(writer: W, position: u64): Self {
            return Self {
                write: writer,
                position: position,
            };
        }

        /// Unwrap the context into `(write, position)`.
        pub fn intoInner(): GenOutput(W) {
            const Out = GenOutput(W);
            return Out {
                write: _.write,
                position: _.position,
            };
        }

        /// Write `data` to the underlying writer, advancing `position` by bytes written.
        pub fn writeBytes(*_, data: []const u8): GenError!usize {
            const amt = try _.write.write(data);
            _.position += @as(u64, amt);
            return amt;
        }

        /// Write all bytes of `data`, failing with `BufferTooSmall` on short write.
        pub fn writeAll(*_, data: []const u8): GenError!void {
            const amt = try _.write.write(data);
            _.position += @as(u64, amt);
            if (amt < data.len) {
                return GenError.BufferTooSmall;
            }
        }

        /// Flush the underlying writer.
        pub fn flush(*_): GenError!void {
            try _.write.flush();
        }

        /// Return the current stream position of a seekable underlying writer.
        pub fn streamPosition(): GenError!u64 {
            return _.write.streamPosition();
        }

        /// Seek a seekable underlying writer and adjust `position` by the relative delta.
        pub fn seek(*_, style: SeekFrom): GenError!u64 {
            const old_pos = try _.write.streamPosition();
            const new_pos = try _.write.seek(style);
            if (new_pos >= old_pos) {
                _.position += new_pos - old_pos;
            } else {
                _.position -= old_pos - new_pos;
            }
            return new_pos;
        }

        /// Skip `len` bytes without writing, advancing `position`.
        pub fn skip(*_, len: usize): GenError!void {
            try _.write.skip(len);
            _.position += @as(u64, len);
        }

        /// Reserve `reserved` bytes, run `gen_fn` to write the payload and produce a temporary
        /// value `Tmp`, then run `before_fn` to backfill the reserved header with `Tmp`.
        ///
        /// Supports `SliceWriter`, `Cursor`, and `VecWriter` seamlessly at comptime.
        pub fn reserveWriteUse(
            *_,
            reserved: usize,
            gen_fn: anytype,
            before_fn: anytype,
        ): GenError!void {
            if (W == SliceWriter) {
                const head = try _.write.splitAt(reserved);
                const orig_pos = _.position;
                _.position = orig_pos + @as(u64, reserved);

                const tmp = try gen_fn.apply(_);

                let head_ctx = WriteContext(SliceWriter).fromWithPosition(SliceWriter.init(head), orig_pos);
                try before_fn.apply(&head_ctx, tmp);
                if (!head_ctx.write.isEmpty()) {
                    return GenError.BufferTooBig;
                }
                return;
            }

            if (W == Cursor) {
                const start = try _.streamPosition();
                const begin = try _.seek(SeekFrom { .current = @as(i64, @intCast(reserved)) });
                const tmp = try gen_fn.apply(_);
                const end = try _.streamPosition();
                * = try _.seek(SeekFrom { .start = start });
                try before_fn.apply(_, tmp);
                const after_pos = try _.streamPosition();
                if (after_pos != begin) {
                    return GenError.BufferTooBig;
                }
                * = try _.seek(SeekFrom { .start = end });
                return;
            }

            if (W == VecWriter) {
                const start_len = try _.write.reserveZeros(reserved);
                const orig_pos = _.position;
                _.position = orig_pos + @as(u64, reserved);

                const tmp = try gen_fn.apply(_);

                let tmp_writer = VecWriter.init(_.write.allocator);
                defer tmp_writer.deinit();
                let tmp_ctx = WriteContext(VecWriter).fromWithPosition(tmp_writer, orig_pos);
                try before_fn.apply(&tmp_ctx, tmp);
                tmp_writer = tmp_ctx.write;

                if (tmp_writer.items().len != reserved) {
                    return GenError.BufferTooBig;
                }
                try _.write.patchRange(start_len, tmp_writer.items());
                return;
            }

            @compileError("BackToTheBuffer requires SliceWriter, Cursor, or VecWriter");
        }
    };
}

/// Run serializer `serializer` on writer `w`, returning `(updated_writer, bytes_written)`.
pub fn gen(serializer: anytype, w: anytype): GenError!GenOutput(@TypeOf(w)) {
    const W = @TypeOf(w);
    let ctx = WriteContext(W).from(w);
    try serializer.apply(&ctx);
    return ctx.intoInner();
}

/// Run serializer `serializer` on writer `w`, returning only the updated writer.
pub fn genSimple(serializer: anytype, w: anytype): GenError!@TypeOf(w) {
    const res = try gen(serializer, w);
    return res.write;
}

/// Convenience helper: run `serializer` directly into a mutable byte slice `buf`,
/// returning the written subslice `buf[0..pos]`.
pub fn genSliceBuf(serializer: anytype, buf: []u8): GenError![]u8 {
    const res = try gen(serializer, SliceWriter.init(buf));
    const n: usize = @intCast(res.position);
    return buf[0..n];
}

/// Convenience helper: run `serializer` into a freshly allocated byte slice on `allocator`.
pub fn genAlloc(allocator: std.mem.Allocator, serializer: anytype): GenError![]u8 {
    let w = VecWriter.init(allocator);
    errdefer w.deinit();
    const res = try gen(serializer, w);
    w = res.write;
    return try w.toOwnedSlice();
}
