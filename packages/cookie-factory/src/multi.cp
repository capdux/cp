// Multi-element combinators (all, separatedList, manyRef, repeat)
// Mirrors crates.io/cookie-factory@0.3.3 `src/multi.rs`.
import { GenError } from "./io_compat.cp";

/// Serializer that applies a slice of homogeneous serializers in order.
pub fn AllSer(comptime G: type): type {
    return struct {
        values: []const G,

        pub fn apply(ctx: anytype): GenError!void {
            for (i of 0.._.values.len) {
                try _.values[i].apply(ctx);
            }
        }
    };
}

/// Creates a serializer that applies every serializer in `values` sequentially.
pub fn all(comptime G: type, values: []const G): AllSer(G) {
    const S = AllSer(G);
    return S { values: values };
}

/// Serializer that applies a slice of serializers separated by `sep`.
pub fn SeparatedListSer(comptime Sep: type, comptime G: type): type {
    return struct {
        sep: Sep,
        values: []const G,

        pub fn apply(ctx: anytype): GenError!void {
            if (_.values.len == 0) return;
            try _.values[0].apply(ctx);
            for (i of 1.._.values.len) {
                try _.sep.apply(ctx);
                try _.values[i].apply(ctx);
            }
        }
    };
}

/// Creates a serializer that writes `values` separated by `sep`.
pub fn separatedList(comptime G: type, sep: anytype, values: []const G): SeparatedListSer(@TypeOf(sep), G) {
    const S = SeparatedListSer(@TypeOf(sep), G);
    return S {
        sep: sep,
        values: values,
    };
}

/// Serializer that maps each item in `items` through `generator` and applies the resulting serializer.
pub fn ManyRefSer(comptime E: type, comptime F: type): type {
    return struct {
        items: []const E,
        generator: F,

        pub fn apply(ctx: anytype): GenError!void {
            for (i of 0.._.items.len) {
                const ser = _.generator(_.items[i]);
                try ser.apply(ctx);
            }
        }
    };
}

/// Applies `generator` to each element in `items` and writes all produced serializers in sequence.
pub fn manyRef(comptime E: type, items: []const E, generator: anytype): ManyRefSer(E, @TypeOf(generator)) {
    const S = ManyRefSer(E, @TypeOf(generator));
    return S {
        items: items,
        generator: generator,
    };
}

/// Serializer that maps each item in `items` through `generator`, inserting `sep` between elements.
pub fn SeparatedManySer(comptime E: type, comptime Sep: type, comptime F: type): type {
    return struct {
        items: []const E,
        sep: Sep,
        generator: F,

        pub fn apply(ctx: anytype): GenError!void {
            if (_.items.len == 0) return;
            const first = _.generator(_.items[0]);
            try first.apply(ctx);
            for (i of 1.._.items.len) {
                try _.sep.apply(ctx);
                const ser = _.generator(_.items[i]);
                try ser.apply(ctx);
            }
        }
    };
}

/// Applies `generator` to each element of `items`, writing `sep` between consecutive elements.
pub fn separatedMany(
    comptime E: type,
    sep: anytype,
    items: []const E,
    generator: anytype,
): SeparatedManySer(E, @TypeOf(sep), @TypeOf(generator)) {
    const S = SeparatedManySer(E, @TypeOf(sep), @TypeOf(generator));
    return S {
        items: items,
        sep: sep,
        generator: generator,
    };
}

/// Serializer that repeats `inner` exactly `count` times.
pub fn RepeatSer(comptime F: type): type {
    return struct {
        count: usize,
        inner: F,

        pub fn apply(ctx: anytype): GenError!void {
            for (i of 0.._.count) {
                * = i;
                try _.inner.apply(ctx);
            }
        }
    };
}

/// Creates a serializer that applies `inner` `count` times.
pub fn repeat(count: usize, inner: anytype): RepeatSer(@TypeOf(inner)) {
    const S = RepeatSer(@TypeOf(inner));
    return S {
        count: count,
        inner: inner,
    };
}
