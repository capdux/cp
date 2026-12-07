// Basic serializer combinators mirroring crates.io/cookie-factory@0.3.3 `src/combinator.rs`.
const std = @import("std");
import { GenError } from "./io_compat.cp";

/// Serializer that writes a raw byte slice.
pub struct SliceSer {
    data: []const u8,

    pub fn apply(ctx: anytype): GenError!void {
        try ctx.writeAll(_.data);
    }
}

/// Creates a serializer that writes a byte slice `data` to the output.
pub fn slice(data: []const u8): SliceSer {
    return SliceSer { data: data };
}

/// Serializer that writes a UTF-8 string slice.
pub struct StringSer {
    data: []const u8,

    pub fn apply(ctx: anytype): GenError!void {
        try ctx.writeAll(_.data);
    }
}

/// Creates a serializer that writes a string slice `data` to the output.
pub fn str(data: []const u8): StringSer {
    return StringSer { data: data };
}

/// Alias for `str`: writes a UTF-8 string slice `data` to the output.
pub fn writeString(data: []const u8): StringSer {
    return StringSer { data: data };
}

/// Serializer that writes an unsigned integer formatted as uppercase hexadecimal (`{:X}`).
pub fn HexSer(comptime T: type): type {
    return struct {
        value: T,

        pub fn apply(ctx: anytype): GenError!void {
            let buf: [32]u8 = undefined;
            const rendered = std.fmt.bufPrint(&buf, "{X}", .{ _.value }) catch return GenError.BufferTooSmall;
            try ctx.writeAll(rendered);
        }
    };
}

/// Creates a serializer that writes an integer formatted as uppercase hexadecimal (e.g. `0x2A` -> `"2A"`).
pub fn hex(value: anytype): HexSer(@TypeOf(value)) {
    const S = HexSer(@TypeOf(value));
    return S { value: value };
}

/// Serializer that writes an unsigned integer formatted as lowercase hexadecimal (`{:x}`).
pub fn LowerHexSer(comptime T: type): type {
    return struct {
        value: T,

        pub fn apply(ctx: anytype): GenError!void {
            let buf: [32]u8 = undefined;
            const rendered = std.fmt.bufPrint(&buf, "{x}", .{ _.value }) catch return GenError.BufferTooSmall;
            try ctx.writeAll(rendered);
        }
    };
}

/// Creates a serializer that writes an integer formatted as lowercase hexadecimal.
pub fn lowerHex(value: anytype): LowerHexSer(@TypeOf(value)) {
    const S = LowerHexSer(@TypeOf(value));
    return S { value: value };
}

/// Serializer that writes a decimal integer formatted as ASCII digits (`{d}`).
pub fn DecimalSer(comptime T: type): type {
    return struct {
        value: T,

        pub fn apply(ctx: anytype): GenError!void {
            let buf: [32]u8 = undefined;
            const rendered = std.fmt.bufPrint(&buf, "{d}", .{ _.value }) catch return GenError.BufferTooSmall;
            try ctx.writeAll(rendered);
        }
    };
}

/// Creates a serializer that writes an integer as decimal ASCII text.
pub fn decimal(value: anytype): DecimalSer(@TypeOf(value)) {
    const S = DecimalSer(@TypeOf(value));
    return S { value: value };
}

/// Serializer that writes a single byte `b` repeated `count` times.
pub struct ByteRepeatSer {
    byte: u8,
    count: usize,

    pub fn apply(ctx: anytype): GenError!void {
        const b: [1]u8 = [_.byte];
        for (i of 0.._.count) {
            * = i;
            try ctx.writeAll(&b);
        }
    }
}

/// Creates a serializer that writes `byte` repeated `count` times (useful for zero-padding).
pub fn repeatByte(byte: u8, count: usize): ByteRepeatSer {
    return ByteRepeatSer { byte: byte, count: count };
}

/// Serializer that skips `len` bytes in the output without modifying them.
pub struct SkipSer {
    len: usize,

    pub fn apply(ctx: anytype): GenError!void {
        try ctx.skip(_.len);
    }
}

/// Creates a serializer that skips over `len` bytes without writing anything.
pub fn skip(len: usize): SkipSer {
    return SkipSer { len: len };
}

/// Conditional serializer: runs `inner` only when `condition` is `true`.
pub fn CondSer(comptime F: type): type {
    return struct {
        condition: bool,
        inner: F,

        pub fn apply(ctx: anytype): GenError!void {
            if (_.condition) {
                try _.inner.apply(ctx);
            }
        }
    };
}

/// Creates a serializer that applies `f` if and only if `condition` is `true`.
pub fn cond(condition: bool, f: anytype): CondSer(@TypeOf(f)) {
    const S = CondSer(@TypeOf(f));
    return S {
        condition: condition,
        inner: f,
    };
}

/// Optional serializer: runs `inner` if `opt` is non-null.
pub fn OptionalSer(comptime F: type): type {
    return struct {
        inner: F?,

        pub fn apply(ctx: anytype): GenError!void {
            if (ser := _.inner) {
                try ser.apply(ctx);
            }
        }
    };
}

/// Creates a serializer that applies `opt` if it is non-null, or writes nothing if `null`.
pub fn optional(comptime F: type, opt: F?): OptionalSer(F) {
    const S = OptionalSer(F);
    return S { inner: opt };
}

/// Back-to-the-buffer serializer: reserves `reserved` bytes, runs `gen_fn` (which returns
/// a temporary value `Tmp`), then runs `before_fn` with `Tmp` to fill the reserved region.
pub fn BackToTheBufferSer(comptime GenFn: type, comptime BeforeFn: type): type {
    return struct {
        reserved: usize,
        gen_fn: GenFn,
        before_fn: BeforeFn,

        pub fn apply(ctx: anytype): GenError!void {
            try ctx.reserveWriteUse(_.reserved, _.gen_fn, _.before_fn);
        }
    };
}

/// Reserves `reserved` bytes for `before_fn`, applies `gen_fn`, then applies `before_fn`
/// with the return value of `gen_fn` onto the reserved space.
pub fn backToTheBuffer(
    reserved: usize,
    gen_fn: anytype,
    before_fn: anytype,
): BackToTheBufferSer(@TypeOf(gen_fn), @TypeOf(before_fn)) {
    const S = BackToTheBufferSer(@TypeOf(gen_fn), @TypeOf(before_fn));
    return S {
        reserved: reserved,
        gen_fn: gen_fn,
        before_fn: before_fn,
    };
}

/// Helper `gen_fn` adapter for `backToTheBuffer` that runs an inner serializer `F`
/// and returns the number of bytes written by `F` as `u64`.
pub fn MeasureLenGen(comptime F: type): type {
    return struct {
        inner: F,

        pub fn apply(ctx: anytype): GenError!u64 {
            const start = ctx.position;
            try _.inner.apply(ctx);
            return ctx.position - start;
        }
    };
}

/// Wrap serializer `inner` so it returns its written byte length (`u64`) for `backToTheBuffer`.
pub fn measureLen(inner: anytype): MeasureLenGen(@TypeOf(inner)) {
    const S = MeasureLenGen(@TypeOf(inner));
    return S { inner: inner };
}

/// No-op serializer that writes 0 bytes and always succeeds.
pub struct EmptySer {
    pub fn apply(ctx: anytype): GenError!void {
        * = ctx;
    }
}

/// Creates a no-op serializer that writes nothing.
pub fn empty(): EmptySer {
    return EmptySer {};
}
