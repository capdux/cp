// Source: crates.io/streaming-iterator@0.1.9 (https://github.com/sfackler/streaming-iterator, MIT OR Apache-2.0) | Upstream LOC: 3404 -> CP LOC: 3046 (89.5%)
//
// Streaming iterators: iterators whose yielded items may borrow from the
// iterator itself (supporting `advance` / `get` / `getMut` / `advanceBack`),
// along with double-ended/mutable variants, slice `windowsMut`, source
// generators, and the full suite of lazy adaptor combinators.
//
// 1:1 port of `crates.io/streaming-iterator@0.1.9`.

export {
    Ordering,
    SizeHint,
    StreamingOps,
} from "./core.cp";

export {
    WindowPosition,
    WindowsMut,
    windowsMut,
    Windows,
    windows,
} from "./slice.cp";

export {
    Convert,
    convert,
    ConvertRef,
    convertRef,
    ConvertMut,
    convertMut,
    Empty,
    empty,
    FromFn,
    fromFn,
    Once,
    once,
    OnceWith,
    onceWith,
    Repeat,
    repeat,
    RepeatWith,
    repeatWith,
    Successors,
    successors,
} from "./sources.cp";

export {
    ChainState,
    Chain,
    chain,
    Cloned,
    cloned,
    Copied,
    copied,
    Owned,
    owned,
    Filter,
    filter,
    FilterMap,
    filterMap,
    FilterMapDeref,
    filterMapDeref,
    Fuse,
    fuse,
    Inspect,
    inspect,
} from "./adaptors.cp";

export {
    Map,
    map,
    MapDeref,
    mapDeref,
    MapDerefMut,
    mapDerefMut,
    MapRef,
    mapRef,
    FlatMap,
    flatMap,
    Flatten,
    flatten,
    Skip,
    skip,
    SkipWhile,
    skipWhile,
    Take,
    take,
    TakeWhile,
    takeWhile,
    Rev,
    rev,
} from "./adaptorsExt.cp";
