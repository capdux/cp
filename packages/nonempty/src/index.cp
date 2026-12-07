// Source: crates.io/nonempty@0.12.0 (https://github.com/cloudhead/nonempty, MIT) | Upstream LOC: 1141 -> CP LOC: 1129 (98.9%)
//
// A Non-empty growable vector.
//
// Non-emptiness can be a powerful guarantee. With `NonEmpty<T>`, you're freed from
// the boilerplate of constantly needing to check `isEmpty()` or handle empty edge
// cases before proceeding. Unlike a regular vector, `NonEmpty.first()` and
// `NonEmpty.last()` never fail and always return a valid element pointer.
//
// # Examples
//
// ```cp
// import { NonEmpty, nonempty3 } from "nonempty";
//
// let l = nonempty3<u32>(alloc, 1, 2, 3);
// defer l.deinit();
// // l.head == 1, l.len() == 3, l.last().* == 3
// ```
//
// # Caveats
//
// Since `NonEmpty` must have at least one element, converting from a slice or
// `std.ArrayList` via `NonEmpty.fromSlice` / `NonEmpty.fromVec` returns an
// optional (`NonEmpty<T>?`), or `tryFromVec` returns `?NonEmpty<T>` with
// `error.Empty`.

const std = @import("std");

import { NonEmpty } from "./core.cp";

export {
    Ordering,
    compareValues,
    NonZeroUsize,
    BinarySearchResult,
    SplitFirstResult,
    SplitResult,
    PairResult,
    SerializeError,
    Iter,
    IterMut,
    NonEmpty,
    flattenNonEmpty,
} from "./core.cp";

export { NonZeroNonEmpty } from "./nonzero.cp";

// -----------------------------------------------------------------------------
// Macro equivalents for `nonempty![h, x1, x2, ...]`
// -----------------------------------------------------------------------------

/// Construct a 1-element `NonEmpty<T>` (`nonempty![a]`).
export fn nonempty1(comptime T: type, alloc: std.mem.Allocator, a: T): NonEmpty<T> {
    return NonEmpty<T>.singleton(alloc, a);
}

/// Construct a 2-element `NonEmpty<T>` (`nonempty![a, b]`).
export fn nonempty2(comptime T: type, alloc: std.mem.Allocator, a: T, b: T): NonEmpty<T> {
    const rest: [1]T = [b];
    return NonEmpty<T>.fromHeadAndSlice(alloc, a, &rest);
}

/// Construct a 3-element `NonEmpty<T>` (`nonempty![a, b, c]`).
export fn nonempty3(comptime T: type, alloc: std.mem.Allocator, a: T, b: T, c: T): NonEmpty<T> {
    const rest: [2]T = [b, c];
    return NonEmpty<T>.fromHeadAndSlice(alloc, a, &rest);
}

/// Construct a 4-element `NonEmpty<T>` (`nonempty![a, b, c, d]`).
export fn nonempty4(comptime T: type, alloc: std.mem.Allocator, a: T, b: T, c: T, d: T): NonEmpty<T> {
    const rest: [3]T = [b, c, d];
    return NonEmpty<T>.fromHeadAndSlice(alloc, a, &rest);
}

/// Construct a 5-element `NonEmpty<T>` (`nonempty![a, b, c, d, e]`).
export fn nonempty5(comptime T: type, alloc: std.mem.Allocator, a: T, b: T, c: T, d: T, e: T): NonEmpty<T> {
    const rest: [4]T = [b, c, d, e];
    return NonEmpty<T>.fromHeadAndSlice(alloc, a, &rest);
}

/// Construct a `NonEmpty<T>` from a guaranteed `head` element and an arbitrary `tail` slice
/// (`nonempty![head, ...tail]`).
export fn nonemptyFrom(comptime T: type, alloc: std.mem.Allocator, head: T, tail: []const T): NonEmpty<T> {
    return NonEmpty<T>.fromHeadAndSlice(alloc, head, tail);
}
