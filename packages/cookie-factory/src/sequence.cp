// Sequence combinators (pair, tuple, preceded, terminated, delimited)
// Mirrors crates.io/cookie-factory@0.3.3 `src/sequence.rs`.
import { GenError } from "./io_compat.cp";

/// Serializer that applies two serializers `first` and `second` in sequence.
pub fn PairSer(comptime F: type, comptime G: type): type {
    return struct {
        first: F,
        second: G,

        pub fn apply(ctx: anytype): GenError!void {
            try _.first.apply(ctx);
            try _.second.apply(ctx);
        }
    };
}

/// Creates a serializer that applies `first` followed by `second`.
pub fn pair(first: anytype, second: anytype): PairSer(@TypeOf(first), @TypeOf(second)) {
    const S = PairSer(@TypeOf(first), @TypeOf(second));
    return S {
        first: first,
        second: second,
    };
}

/// Serializer that applies an arbitrary-length comptime tuple of serializers in sequence.
/// Supports tuples of any arity (1, 2, ..., 20+) with zero runtime dispatch overhead.
pub fn TupleSer(comptime List: type): type {
    return struct {
        list: List,

        pub fn apply(ctx: anytype): GenError!void {
            const fields = @typeInfo(List).@"struct".fields;
            inline for (f of fields) {
                try @field(_.list, f.name).apply(ctx);
            }
        }
    };
}

/// Creates a serializer that applies every element of the tuple `l` in sequence.
pub fn tuple(l: anytype): TupleSer(@TypeOf(l)) {
    const S = TupleSer(@TypeOf(l));
    return S { list: l };
}

/// Serializer that writes `prefix` followed by `inner`.
pub fn preceded(prefix: anytype, inner: anytype): PairSer(@TypeOf(prefix), @TypeOf(inner)) {
    return pair(prefix, inner);
}

/// Serializer that writes `inner` followed by `suffix`.
pub fn terminated(inner: anytype, suffix: anytype): PairSer(@TypeOf(inner), @TypeOf(suffix)) {
    return pair(inner, suffix);
}

/// Serializer that writes `open`, then `inner`, then `close`.
pub fn DelimitedSer(comptime O: type, comptime I: type, comptime C: type): type {
    return struct {
        open: O,
        inner: I,
        close: C,

        pub fn apply(ctx: anytype): GenError!void {
            try _.open.apply(ctx);
            try _.inner.apply(ctx);
            try _.close.apply(ctx);
        }
    };
}

/// Creates a serializer that writes `open`, `inner`, and `close` in sequence.
pub fn delimited(
    open: anytype,
    inner: anytype,
    close: anytype,
): DelimitedSer(@TypeOf(open), @TypeOf(inner), @TypeOf(close)) {
    const S = DelimitedSer(@TypeOf(open), @TypeOf(inner), @TypeOf(close));
    return S {
        open: open,
        inner: inner,
        close: close,
    };
}
