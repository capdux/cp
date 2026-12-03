// Source: crates.io/matchit (https://github.com/ibraheemdev/matchit)
/// A high performance, zero-copy URL router (1:1 port of Rust `matchit` v0.8.4).
///
/// `matchit` stores URL routes in a compressed radix trie (prefix tree) with
/// child priority ordering, parameter normalization/remapping, escaped literal
/// braces (`{{` and `}}`), and stack-based wildcard backtracking.
///
/// # Parameters
///
/// The router supports dynamic route segments:
/// - **Named parameters** like `/{id}` (and legacy `/:id` in `Router`) match anything
///   until the next `/` or end of path. Static prefixes before a parameter such as
///   `/foo-{bar}` are supported in `RadixRouter`; dynamic suffixes (`/{bar}-foo`) are rejected.
/// - **Catch-all parameters** like `/{*p}` (and legacy `/*p` in `Router`) match anything
///   until the end of the path and must appear at the end of the route.
/// - **Escaped braces**: literal `{` and `}` characters may be included in static routes
///   by doubling them (`{{` and `}}`).
///
/// # Routing Priority
///
/// Static and dynamic route segments may overlap. Static segments always take higher
/// priority over named parameters, which take higher priority over catch-all wildcards.
/// Child nodes on the same level of the radix tree are ordered by descending priority
/// (number of registered descendant routes).
///
/// # Backward Compatibility
///
/// Preserves 100% of `@cap/matchit`'s original `Router`, `RouteMatch`, and `RouteParam`
/// API alongside the full 1:1 `matchit` radix tree (`RadixRouter`, `RadixNode`,
/// `UnescapedRoute`, `UnescapedRef`, `Params`, `ParamsIter`, `Match`, `InsertError`,
/// `MatchError`).

import { strEq } from "cap:ascii";

// ============================================================================
// Compile-Time Feature Gates (Mirrors Cargo #[cfg(feature = "__test_helpers")])
// ============================================================================

/// Compile-time feature flag mirroring Cargo's `__test_helpers` feature.
pub const FEATURE_TEST_HELPERS: bool = true;

/// Compile-time feature flag mirroring `#[cfg(test)]` extra debug fields on `RadixNode`.
pub const FEATURE_DEBUG_TREE: bool = true;

// ============================================================================
// Capacity Constants (Zero-Heap Fixed-Arena Bounds)
// ============================================================================

const MAX_ROUTES: usize = 64;
const MAX_PARAMS: usize = 8;
const MAX_SEGS: usize = 16;

/// Small-buffer inline parameter count matching Rust `matchit::params::SMALL`.
pub const SMALL_PARAMS: usize = 3;
/// Maximum parameters stored in a `Params` collection without heap allocation.
pub const MAX_RADIX_PARAMS: usize = 16;
/// Maximum byte length of a single unescaped route or node prefix.
pub const MAX_ROUTE_LEN: usize = 256;
/// Maximum number of escaped brace positions tracked per `UnescapedRoute`.
pub const MAX_ESCAPED: usize = 32;
/// Maximum number of nodes in a `RadixRouter` arena.
pub const MAX_RADIX_NODES: usize = 128;
/// Maximum number of children per `RadixNode`.
pub const MAX_CHILDREN: usize = 24;
/// Maximum backtracking stack depth during `RadixTree.at`.
pub const MAX_BACKTRACK: usize = 32;
/// Maximum parameter name byte length in `ParamRemapping`.
pub const MAX_PARAM_NAME: usize = 64;

const NO_NODE: usize = 0xFFFFFFFF;

// ============================================================================
// Byte & Buffer Formatting Helpers
// ============================================================================

fn writeByte(out: []u8, pos: usize, b: u8): usize {
    if (pos >= out.len) {
        return pos;
    }
    out[pos] = b;
    return pos + 1;
}

fn writeSlice(out: []u8, pos: usize, s: string): usize {
    let p: usize = pos;
    let i: usize = 0;
    while (i < s.len && p < out.len) {
        out[p] = s[i];
        p += 1;
        i += 1;
    }
    return p;
}

fn writeBytes(out: []u8, pos: usize, src: []const u8): usize {
    let p: usize = pos;
    let i: usize = 0;
    while (i < src.len && p < out.len) {
        out[p] = src[i];
        p += 1;
        i += 1;
    }
    return p;
}

fn bytesEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) {
            return false;
        }
        i += 1;
    }
    return true;
}

fn bytesEndsWith(haystack: []const u8, suffix: []const u8): bool {
    if (suffix.len > haystack.len) {
        return false;
    }
    const start = haystack.len - suffix.len;
    let i: usize = 0;
    while (i < suffix.len) {
        if (haystack[start + i] != suffix[i]) {
            return false;
        }
        i += 1;
    }
    return true;
}

fn strEndsWith(haystack: string, suffix: string): bool {
    if (suffix.len > haystack.len) {
        return false;
    }
    const start = haystack.len - suffix.len;
    let i: usize = 0;
    while (i < suffix.len) {
        if (haystack[start + i] != suffix[i]) {
            return false;
        }
        i += 1;
    }
    return true;
}

// ============================================================================
// Core Traits (Mirrors Default, Display, std::error::Error, Debug, Deref,
// Iterator, ExactSizeIterator)
// ============================================================================

/// Trait for types with a default value (mirrors `core::default::Default`).
pub trait Default {
    /// Return the default value for this type.
    pub static fn defaultValue(): Self;
}

/// Trait for human-readable error/value formatting (mirrors `std::fmt::Display`).
pub trait Display {
    /// Format this value into `out`, returning the number of bytes written.
    pub fn fmtDisplay(out: []u8): usize;
}

/// Trait for error types (mirrors `std::error::Error`).
pub trait ErrorTrait {
    /// Return a short static description of this error.
    pub fn errorDescription(): string;
}

/// Trait for debug formatting into a byte buffer (mirrors `std::fmt::Debug`).
pub trait DebugFmt {
    /// Format a debug representation into `out`, returning the number of bytes written.
    pub fn fmtDebug(out: []u8): usize;
}

/// Trait for byte-slice dereferencing (mirrors `std::ops::Deref<Target = [u8]>`).
pub trait ByteSliceDeref {
    /// Return the underlying byte slice length.
    pub fn derefLen(): usize;
    /// Return the byte at index `idx`.
    pub fn derefByte(idx: usize): u8;
}

/// Trait for iterating over `(key, value)` route parameter pairs (mirrors `Iterator`).
pub trait ParamIterator {
    /// Advance the iterator and return the next `RouteParam`, or `null` when exhausted.
    pub fn nextParam(*_): RouteParam?;
}

/// Trait for iterators with a known exact remaining length (mirrors `ExactSizeIterator`).
pub trait ExactSizeIter {
    /// Return the exact number of remaining elements in this iterator.
    pub fn remainingLen(): usize;
}

// ============================================================================
// Preserved Legacy Types (RouteParam, RouteMatch)
// ============================================================================

/// A single URL parameter consisting of a `key` and a `value`.
@[Copy, Clone, PartialEq, Eq, PartialOrd, Ord, Debug, Hash]
pub struct RouteParam {
    pub key: string,
    pub value: string,

    /// Construct an empty `RouteParam`.
    pub static fn empty(): RouteParam {
        return RouteParam { key: "", value: "" };
    }

    /// Return the parameter key string.
    pub fn keyStr(): string {
        return _.key;
    }

    /// Return the parameter value string.
    pub fn valueStr(): string {
        return _.value;
    }
}

impl Default for RouteParam {
    pub static fn defaultValue(): RouteParam {
        return RouteParam.empty();
    }
}

/// Result of a legacy `Router.at(path)` lookup.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RouteMatch {
    pub matched: bool,
    pub handler_id: u32,
    pub params: [MAX_PARAMS]RouteParam,
    pub param_count: usize,

    /// Look up the value of the first parameter registered under `key`.
    pub fn param(key: string) -> string? {
        let i: usize = 0;
        while (i < _.param_count) {
            if (strEq(_.params[i].key, key)) {
                return _.params[i].value;
            }
            i += 1;
        }
        return null;
    }
}

fn emptyParam() -> RouteParam {
    return RouteParam { key: "", value: "" };
}

fn noMatch() -> RouteMatch {
    let params: [MAX_PARAMS]RouteParam = undefined;
    let i: usize = 0;
    while (i < MAX_PARAMS) {
        params[i] = emptyParam();
        i += 1;
    }
    return RouteMatch {
        matched: false,
        handler_id: 0 as u32,
        params: params,
        param_count: 0 as usize,
    };
}

// ============================================================================
// Errors (1:1 Port of matchit/src/error.rs :: InsertError & MatchError)
// ============================================================================

/// Discriminant for `InsertError` variants.
@[Copy, Clone, PartialEq, Eq, PartialOrd, Ord, Debug, Hash]
pub enum InsertErrorKind: u8 {
    /// Attempted to insert a path that conflicts with an existing route.
    Conflict = 0,
    /// Only one parameter per route segment is allowed (and no static suffix after a param).
    InvalidParamSegment = 1,
    /// Parameters must be registered with a valid name and matching braces.
    InvalidParam = 2,
    /// Catch-all parameters are only allowed at the end of a path.
    InvalidCatchAll = 3,
    /// Fixed-capacity arena or route length limit exceeded.
    CapacityExceeded = 4,
}

/// Represents errors that can occur when inserting a new route into a `RadixRouter`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct InsertError {
    /// Variant of the insertion error.
    pub kind: InsertErrorKind,
    /// Conflicting route bytes (populated when `kind == InsertErrorKind.Conflict`).
    pub with_buf: [MAX_ROUTE_LEN]u8,
    /// Valid byte length of `with_buf`.
    pub with_len: usize,

    /// Construct a `Conflict` error with the conflicting route bytes.
    pub static fn conflictBytes(bytes: []const u8): InsertError {
        let buf: [MAX_ROUTE_LEN]u8 = [0; MAX_ROUTE_LEN];
        let n: usize = 0;
        while (n < bytes.len && n < MAX_ROUTE_LEN) {
            buf[n] = bytes[n];
            n += 1;
        }
        return InsertError {
            kind: InsertErrorKind.Conflict,
            with_buf: buf,
            with_len: n,
        };
    }

    /// Construct an `InvalidParamSegment` error.
    pub static fn invalidParamSegment(): InsertError {
        return InsertError {
            kind: InsertErrorKind.InvalidParamSegment,
            with_buf: [0; MAX_ROUTE_LEN],
            with_len: 0,
        };
    }

    /// Construct an `InvalidParam` error.
    pub static fn invalidParam(): InsertError {
        return InsertError {
            kind: InsertErrorKind.InvalidParam,
            with_buf: [0; MAX_ROUTE_LEN],
            with_len: 0,
        };
    }

    /// Construct an `InvalidCatchAll` error.
    pub static fn invalidCatchAll(): InsertError {
        return InsertError {
            kind: InsertErrorKind.InvalidCatchAll,
            with_buf: [0; MAX_ROUTE_LEN],
            with_len: 0,
        };
    }

    /// Construct a `CapacityExceeded` error.
    pub static fn capacityExceeded(): InsertError {
        return InsertError {
            kind: InsertErrorKind.CapacityExceeded,
            with_buf: [0; MAX_ROUTE_LEN],
            with_len: 0,
        };
    }

    /// Copy the conflicting route text (if any) into `out`, returning bytes written.
    pub fn copyConflictWith(out: []u8): usize {
        return writeBytes(out, 0, _.with_buf[0.._.with_len]);
    }
}

impl Display for InsertError {
    pub fn fmtDisplay(out: []u8): usize {
        switch (_.kind) {
            InsertErrorKind.Conflict => {
                let p: usize = writeSlice(out, 0, "Insertion failed due to conflict with previously registered route: ");
                p = writeBytes(out, p, _.with_buf[0.._.with_len]);
                return p;
            },
            InsertErrorKind.InvalidParamSegment => {
                return writeSlice(out, 0, "Only one parameter is allowed per path segment");
            },
            InsertErrorKind.InvalidParam => {
                return writeSlice(out, 0, "Parameters must be registered with a valid name");
            },
            InsertErrorKind.InvalidCatchAll => {
                return writeSlice(out, 0, "Catch-all parameters are only allowed at the end of a route");
            },
            InsertErrorKind.CapacityExceeded => {
                return writeSlice(out, 0, "Router fixed capacity exceeded");
            },
        }
    }
}

impl ErrorTrait for InsertError {
    pub fn errorDescription(): string {
        switch (_.kind) {
            InsertErrorKind.Conflict => { return "route conflict"; },
            InsertErrorKind.InvalidParamSegment => { return "invalid parameter segment"; },
            InsertErrorKind.InvalidParam => { return "invalid parameter"; },
            InsertErrorKind.InvalidCatchAll => { return "invalid catch-all parameter"; },
            InsertErrorKind.CapacityExceeded => { return "capacity exceeded"; },
        }
    }
}

/// A failed match attempt returned when no registered route matches a path.
@[Copy, Clone, PartialEq, Eq, PartialOrd, Ord, Debug, Hash]
pub enum MatchError: u8 {
    /// No matching route was found.
    NotFound = 0,
}

impl Display for MatchError {
    pub fn fmtDisplay(out: []u8): usize {
        return writeSlice(out, 0, "Matching route not found");
    }
}

impl ErrorTrait for MatchError {
    pub fn errorDescription(): string {
        return "Matching route not found";
    }
}

// ============================================================================
// Escaped Route Handling (1:1 Port of matchit/src/escape.rs)
// ============================================================================

/// An unescaped route that keeps track of the positions of escaped braces (`{{` or `}}`).
///
/// Mirrors `matchit::escape::UnescapedRoute` using fixed stack storage for zero heap allocation.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct UnescapedRoute {
    /// The raw unescaped route bytes.
    pub inner: [MAX_ROUTE_LEN]u8,
    /// Number of valid bytes in `inner`.
    pub len: usize,
    /// Sorted indices of escaped `{` or `}` characters in `inner`.
    pub escaped: [MAX_ESCAPED]usize,
    /// Number of valid entries in `escaped`.
    pub escaped_len: usize,

    /// Construct an empty `UnescapedRoute`.
    pub static fn empty(): UnescapedRoute {
        return UnescapedRoute {
            inner: [0; MAX_ROUTE_LEN],
            len: 0,
            escaped: [0; MAX_ESCAPED],
            escaped_len: 0,
        };
    }

    /// Unescape doubled braces (`{{` or `}}`) in `raw` and record their positions.
    pub static fn fromStr(raw: string): UnescapedRoute {
        let route = UnescapedRoute.empty();
        let i: usize = 0;
        while (i < raw.len && route.len < MAX_ROUTE_LEN) {
            const c = raw[i];
            if ((c == '{' && i + 1 < raw.len && raw[i + 1] == '{') ||
                (c == '}' && i + 1 < raw.len && raw[i + 1] == '}')) {
                if (route.escaped_len < MAX_ESCAPED) {
                    route.escaped[route.escaped_len] = route.len;
                    route.escaped_len += 1;
                }
                route.inner[route.len] = c;
                route.len += 1;
                i += 2;
            } else {
                route.inner[route.len] = c;
                route.len += 1;
                i += 1;
            }
        }
        return route;
    }

    /// Return `true` if the byte length is 0.
    pub fn isEmpty(): bool {
        return _.len == 0;
    }

    /// Return the byte length of the unescaped route.
    pub fn byteLen(): usize {
        return _.len;
    }

    /// Return `true` if the character at index `idx` was escaped (`{{` or `}}`).
    pub fn isEscaped(idx: usize): bool {
        let i: usize = 0;
        while (i < _.escaped_len) {
            if (_.escaped[i] == idx) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    /// Replace the byte range `[start..end)` with `replace[0..replace_len]` and shift escaped indices.
    pub fn splice(*_, start: usize, end: usize, replace: []const u8) {
        // 1. Remove any escaped indices falling within [start..end)
        let writeEsc: usize = 0;
        let readEsc: usize = 0;
        while (readEsc < _.escaped_len) {
            const pos = _.escaped[readEsc];
            if (pos < start || pos >= end) {
                _.escaped[writeEsc] = pos;
                writeEsc += 1;
            }
            readEsc += 1;
        }
        _.escaped_len = writeEsc;

        // 2. Update escaped indices strictly after `end`
        const rangeLen = end - start;
        let k: usize = 0;
        while (k < _.escaped_len) {
            if (_.escaped[k] >= end) {
                _.escaped[k] = _.escaped[k] + replace.len - rangeLen;
            }
            k += 1;
        }

        // 3. Rebuild inner buffer with replacement
        let next: [MAX_ROUTE_LEN]u8 = [0; MAX_ROUTE_LEN];
        let outIdx: usize = 0;
        let i: usize = 0;
        while (i < start && outIdx < MAX_ROUTE_LEN) {
            next[outIdx] = _.inner[i];
            outIdx += 1;
            i += 1;
        }
        i = 0;
        while (i < replace.len && outIdx < MAX_ROUTE_LEN) {
            next[outIdx] = replace[i];
            outIdx += 1;
            i += 1;
        }
        i = end;
        while (i < _.len && outIdx < MAX_ROUTE_LEN) {
            next[outIdx] = _.inner[i];
            outIdx += 1;
            i += 1;
        }
        _.inner = next;
        _.len = outIdx;
    }

    /// Append another `UnescapedRoute` to the end of this one.
    pub fn append(*_, other: UnescapedRoute) {
        let i: usize = 0;
        while (i < other.escaped_len && _.escaped_len < MAX_ESCAPED) {
            _.escaped[_.escaped_len] = _.len + other.escaped[i];
            _.escaped_len += 1;
            i += 1;
        }
        i = 0;
        while (i < other.len && _.len < MAX_ROUTE_LEN) {
            _.inner[_.len] = other.inner[i];
            _.len += 1;
            i += 1;
        }
    }

    /// Truncate the route to `to` bytes and drop escaped indices `>= to`.
    pub fn truncate(*_, to: usize) {
        let writeEsc: usize = 0;
        let readEsc: usize = 0;
        while (readEsc < _.escaped_len) {
            if (_.escaped[readEsc] < to) {
                _.escaped[writeEsc] = _.escaped[readEsc];
                writeEsc += 1;
            }
            readEsc += 1;
        }
        _.escaped_len = writeEsc;
        if (to < _.len) {
            _.len = to;
        }
    }

    /// Return `true` if this route's raw bytes equal `other`'s raw bytes.
    pub fn eqBytes(other: UnescapedRoute): bool {
        return bytesEq(_.inner[0.._.len], other.inner[0..other.len]);
    }

    /// Return `true` if this route ends with the raw bytes of `other`.
    pub fn endsWithRoute(other: UnescapedRoute): bool {
        return bytesEndsWith(_.inner[0.._.len], other.inner[0..other.len]);
    }

    /// Create a sliced `UnescapedRef` view over this route (`start..end`).
    pub fn asRef(): UnescapedRef {
        return UnescapedRef {
            route: _,
            start: 0,
            end: _.len,
        };
    }

    /// Extract a sub-range `[start..end)` as a new owned `UnescapedRoute`.
    pub fn sliceOwned(start: usize, end: usize): UnescapedRoute {
        let out = UnescapedRoute.empty();
        let i: usize = start;
        while (i < end && i < _.len && out.len < MAX_ROUTE_LEN) {
            out.inner[out.len] = _.inner[i];
            out.len += 1;
            i += 1;
        }
        let e: usize = 0;
        while (e < _.escaped_len && out.escaped_len < MAX_ESCAPED) {
            const pos = _.escaped[e];
            if (pos >= start && pos < end) {
                out.escaped[out.escaped_len] = pos - start;
                out.escaped_len += 1;
            }
            e += 1;
        }
        return out;
    }
}

impl Default for UnescapedRoute {
    pub static fn defaultValue(): UnescapedRoute {
        return UnescapedRoute.empty();
    }
}

impl ByteSliceDeref for UnescapedRoute {
    pub fn derefLen(): usize {
        return _.len;
    }

    pub fn derefByte(idx: usize): u8 {
        return _.inner[idx];
    }
}

impl DebugFmt for UnescapedRoute {
    pub fn fmtDebug(out: []u8): usize {
        let p: usize = writeByte(out, 0, 34); // '"'
        p = writeBytes(out, p, _.inner[0.._.len]);
        p = writeByte(out, p, 34); // '"'
        return p;
    }
}

/// A window reference into an `UnescapedRoute` preserving escaped-brace offsets.
///
/// Mirrors `matchit::escape::UnescapedRef<'a>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct UnescapedRef {
    pub route: UnescapedRoute,
    pub start: usize,
    pub end: usize,

    /// Return the byte length of this slice view.
    pub fn byteLen(): usize {
        return _.end - _.start;
    }

    /// Return `true` if this slice view is empty.
    pub fn isEmpty(): bool {
        return _.start >= _.end;
    }

    /// Return the byte at relative index `idx`.
    pub fn byteAt(idx: usize): u8 {
        return _.route.inner[_.start + idx];
    }

    /// Return `true` if the byte at relative index `idx` was escaped (`{{` or `}}`).
    pub fn isEscaped(idx: usize): bool {
        return _.route.isEscaped(_.start + idx);
    }

    /// Slice this view from `offset..` (mirrors `UnescapedRef::slice_off`).
    pub fn sliceOff(offset: usize): UnescapedRef {
        const nextStart = if (_.start + offset <= _.end) _.start + offset else _.end;
        return UnescapedRef {
            route: _.route,
            start: nextStart,
            end: _.end,
        };
    }

    /// Slice this view to `..limit` (mirrors `UnescapedRef::slice_until`).
    pub fn sliceUntil(limit: usize): UnescapedRef {
        const nextEnd = if (_.start + limit <= _.end) _.start + limit else _.end;
        return UnescapedRef {
            route: _.route,
            start: _.start,
            end: nextEnd,
        };
    }

    /// Convert this slice view into an owned `UnescapedRoute` (mirrors `UnescapedRef::to_owned`).
    pub fn toOwned(): UnescapedRoute {
        return _.route.sliceOwned(_.start, _.end);
    }

    /// Return `true` if this view's bytes equal `other`'s bytes.
    pub fn eqRoute(other: UnescapedRoute): bool {
        return bytesEq(_.route.inner[_.start.._.end], other.inner[0..other.len]);
    }
}

impl ByteSliceDeref for UnescapedRef {
    pub fn derefLen(): usize {
        return _.end - _.start;
    }

    pub fn derefByte(idx: usize): u8 {
        return _.route.inner[_.start + idx];
    }
}

// ============================================================================
// Params & ParamsIter (1:1 Port of matchit/src/params.rs)
// ============================================================================

/// A list of parameters returned by a `RadixRouter` route match.
///
/// Mirrors `matchit::Params`: stores up to `SMALL_PARAMS` (3) entries inline
/// in the fast path and seamlessly extends up to `MAX_RADIX_PARAMS` without
/// heap allocation.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Params {
    pub items: [MAX_RADIX_PARAMS]RouteParam,
    pub count: usize,

    /// Construct an empty `Params` list.
    pub static fn new(): Params {
        let arr: [MAX_RADIX_PARAMS]RouteParam = undefined;
        let i: usize = 0;
        while (i < MAX_RADIX_PARAMS) {
            arr[i] = RouteParam.empty();
            i += 1;
        }
        return Params {
            items: arr,
            count: 0,
        };
    }

    /// Return the number of captured parameters.
    pub fn len(): usize {
        return _.count;
    }

    /// Return `true` if no parameters were captured.
    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    /// Return `true` if this list fits within the small inline fast-path (`<= SMALL_PARAMS`).
    pub fn isSmall(): bool {
        return _.count <= SMALL_PARAMS;
    }

    /// Truncate the parameter list to `n` entries (used during backtracking).
    pub fn truncate(*_, n: usize) {
        if (n < _.count) {
            _.count = n;
        }
    }

    /// Return the value of the first parameter registered under `key`, or `null`.
    pub fn get(key: string): string? {
        let i: usize = 0;
        while (i < _.count) {
            if (strEq(_.items[i].key, key)) {
                return _.items[i].value;
            }
            i += 1;
        }
        return null;
    }

    /// Push a `(key, value)` parameter pair onto the list.
    pub fn push(*_, key: string, value: string) {
        if (_.count < MAX_RADIX_PARAMS) {
            _.items[_.count] = RouteParam { key: key, value: value };
            _.count += 1;
        }
    }

    /// Return an iterator over the `(key, value)` parameters in this list.
    pub fn iter(): ParamsIter {
        return ParamsIter {
            params: _,
            index: 0,
        };
    }
}

impl Default for Params {
    pub static fn defaultValue(): Params {
        return Params.new();
    }
}

impl DebugFmt for Params {
    pub fn fmtDebug(out: []u8): usize {
        let p: usize = writeByte(out, 0, 91); // '['
        let i: usize = 0;
        while (i < _.count) {
            if (i > 0) {
                p = writeSlice(out, p, ", ");
            }
            p = writeSlice(out, p, "(\"");
            p = writeSlice(out, p, _.items[i].key);
            p = writeSlice(out, p, "\", \"");
            p = writeSlice(out, p, _.items[i].value);
            p = writeSlice(out, p, "\")");
            i += 1;
        }
        p = writeByte(out, p, 93); // ']'
        return p;
    }
}

/// An iterator over the keys and values of a route's `Params`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ParamsIter {
    pub params: Params,
    pub index: usize,
}

impl ParamIterator for ParamsIter {
    pub fn nextParam(*_): RouteParam? {
        if (_.index < _.params.count) {
            const item = _.params.items[_.index];
            _.index += 1;
            return item;
        }
        return null;
    }
}

impl ExactSizeIter for ParamsIter {
    pub fn remainingLen(): usize {
        if (_.index >= _.params.count) {
            return 0;
        }
        return _.params.count - _.index;
    }
}

// ============================================================================
// Parameter Remapping & Wildcard Normalization (1:1 Port of matchit/src/tree.rs)
// ============================================================================

/// A single stored parameter name for route parameter remapping.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ParamName {
    pub buf: [MAX_PARAM_NAME]u8,
    pub len: usize,

    /// Construct an empty `ParamName`.
    pub static fn empty(): ParamName {
        return ParamName { buf: [0; MAX_PARAM_NAME], len: 0 };
    }

    /// Construct a `ParamName` from a byte slice.
    pub static fn fromBytes(src: []const u8): ParamName {
        let p = ParamName.empty();
        let i: usize = 0;
        while (i < src.len && i < MAX_PARAM_NAME) {
            p.buf[i] = src[i];
            i += 1;
        }
        p.len = i;
        return p;
    }

    /// Compare two `ParamName` values for byte equality.
    pub fn eqName(other: ParamName): bool {
        return bytesEq(_.buf[0.._.len], other.buf[0..other.len]);
    }
}

/// Ordered list of original parameter names for a normalized route.
///
/// Mirrors `matchit::tree::ParamRemapping` (`Vec<Vec<u8>>`). Enables routes such as
/// `/{a}/foo` and `/{b}/bar` to share the same normalized radix node (`/{a}`) while
/// remapping captured keys back to their original names upon match.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ParamRemapping {
    pub names: [MAX_RADIX_PARAMS]ParamName,
    pub count: usize,

    /// Construct an empty `ParamRemapping`.
    pub static fn new(): ParamRemapping {
        let arr: [MAX_RADIX_PARAMS]ParamName = undefined;
        let i: usize = 0;
        while (i < MAX_RADIX_PARAMS) {
            arr[i] = ParamName.empty();
            i += 1;
        }
        return ParamRemapping { names: arr, count: 0 };
    }

    /// Push a parameter name onto the remapping list.
    pub fn push(*_, name: ParamName) {
        if (_.count < MAX_RADIX_PARAMS) {
            _.names[_.count] = name;
            _.count += 1;
        }
    }

    /// Compare two `ParamRemapping` tables for exact equality (used by `remove_child`).
    pub fn eqRemapping(other: ParamRemapping): bool {
        if (_.count != other.count) {
            return false;
        }
        let i: usize = 0;
        while (i < _.count) {
            if (!_.names[i].eqName(other.names[i])) {
                return false;
            }
            i += 1;
        }
        return true;
    }
}

/// Result of `findWildcard`: a half-open byte range `[start..end)` or an `InsertError`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct WildcardResult {
    pub found: bool,
    pub has_err: bool,
    pub err: InsertError,
    pub start: usize,
    pub end: usize,
}

/// Search `path` for the next wildcard segment (`{param}` or `{*catchall}`) and validate syntax.
///
/// Direct 1:1 port of `matchit::tree::find_wildcard`.
pub fn findWildcard(path: UnescapedRef): WildcardResult {
    const n = path.byteLen();
    let start: usize = 0;
    while (start < n) {
        const c = path.byteAt(start);
        // Found an unescaped closing brace without a corresponding opening brace.
        if (c == '}' && !path.isEscaped(start)) {
            return WildcardResult {
                found: false,
                has_err: true,
                err: InsertError.invalidParam(),
                start: 0,
                end: 0,
            };
        }

        // Keep going until we find an unescaped opening brace.
        if (c != '{' || path.isEscaped(start)) {
            start += 1;
            continue;
        }

        // Ensure there is a non-empty parameter name (`{}` is invalid).
        if (start + 1 >= n || path.byteAt(start + 1) == '}') {
            return WildcardResult {
                found: false,
                has_err: true,
                err: InsertError.invalidParam(),
                start: 0,
                end: 0,
            };
        }

        // Find the corresponding closing brace.
        let i: usize = start + 2;
        while (i < n) {
            const ch = path.byteAt(i);
            if (ch == '}') {
                if (path.isEscaped(i)) {
                    i += 1;
                    continue;
                }
                // Ensure catch-all parameters have a non-empty name (`{*}` is invalid).
                if (path.byteAt(i - 1) == '*') {
                    return WildcardResult {
                        found: false,
                        has_err: true,
                        err: InsertError.invalidParam(),
                        start: 0,
                        end: 0,
                    };
                }
                // Suffixes immediately after route parameters (e.g. `/{bar}-foo`) are not supported.
                if (i + 1 < n && path.byteAt(i + 1) != '/') {
                    return WildcardResult {
                        found: false,
                        has_err: true,
                        err: InsertError.invalidParamSegment(),
                        start: 0,
                        end: 0,
                    };
                }
                return WildcardResult {
                    found: true,
                    has_err: false,
                    err: InsertError.invalidParam(),
                    start: start,
                    end: i + 1,
                };
            }
            if (ch == '*' || ch == '/') {
                return WildcardResult {
                    found: false,
                    has_err: true,
                    err: InsertError.invalidParam(),
                    start: 0,
                    end: 0,
                };
            }
            i += 1;
        }

        // Missing closing brace.
        return WildcardResult {
            found: false,
            has_err: true,
            err: InsertError.invalidParam(),
            start: 0,
            end: 0,
        };
    }

    return WildcardResult {
        found: false,
        has_err: false,
        err: InsertError.invalidParam(),
        start: 0,
        end: 0,
    };
}

/// Result of `normalizeParams`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct NormalizeResult {
    pub has_err: bool,
    pub err: InsertError,
    pub route: UnescapedRoute,
    pub remapping: ParamRemapping,
}

/// Normalize all non-catch-all parameter names in `input` alphabetically (`{a}`, `{b}`, ...)
/// and return the original names in `ParamRemapping`.
///
/// Direct 1:1 port of `matchit::tree::normalize_params`.
pub fn normalizeParams(input: UnescapedRoute): NormalizeResult {
    let path = input.sliceOwned(0, input.len);
    let start: usize = 0;
    let original = ParamRemapping.new();
    let nextChar: u8 = 'a';

    while (true) {
        const wc = findWildcard(path.asRef().sliceOff(start));
        if (wc.has_err) {
            return NormalizeResult {
                has_err: true,
                err: wc.err,
                route: path,
                remapping: original,
            };
        }
        if (!wc.found) {
            return NormalizeResult {
                has_err: false,
                err: InsertError.invalidParam(),
                route: path,
                remapping: original,
            };
        }

        const wStart = start + wc.start;
        const wEnd = start + wc.end;
        const wLen = wEnd - wStart;

        if (wLen < 2) {
            return NormalizeResult {
                has_err: true,
                err: InsertError.invalidParam(),
                route: path,
                remapping: original,
            };
        }

        // Catch-all parameters (`{*name}`) are always at the end and are not normalized.
        if (path.inner[wStart + 1] == '*') {
            start = wEnd;
            continue;
        }

        // Save the original parameter name (strip `{` and `}`).
        const origName = ParamName.fromBytes(path.inner[(wStart + 1)..(wEnd - 1)]);
        original.push(origName);

        // Splice `{<nextChar>}` into `path`.
        let repl: [3]u8 = ['{', nextChar, '}'];
        path.splice(wStart, wEnd, repl[0..3]);

        if (nextChar >= 'z') {
            return NormalizeResult {
                has_err: true,
                err: InsertError.capacityExceeded(),
                route: path,
                remapping: original,
            };
        }
        nextChar += 1;
        start = wStart + 3;
    }

    return NormalizeResult {
        has_err: false,
        err: InsertError.invalidParam(),
        route: path,
        remapping: original,
    };
}

/// Restore `input` from normalized `{a}`, `{b}` form back to its original parameter names.
///
/// Direct 1:1 port of `matchit::tree::denormalize_params`.
pub fn denormalizeParams(input: UnescapedRoute, params: ParamRemapping): UnescapedRoute {
    let route = input.sliceOwned(0, input.len);
    let start: usize = 0;
    let idx: usize = 0;

    while (idx < params.count) {
        const wc = findWildcard(route.asRef().sliceOff(start));
        if (wc.has_err || !wc.found) {
            return route;
        }

        const wStart = start + wc.start;
        const wEnd = start + wc.end;
        const pname = params.names[idx];

        let repl: [MAX_PARAM_NAME + 2]u8 = [0; MAX_PARAM_NAME + 2];
        repl[0] = '{';
        let k: usize = 0;
        while (k < pname.len) {
            repl[1 + k] = pname.buf[k];
            k += 1;
        }
        repl[1 + pname.len] = '}';
        const replLen = pname.len + 2;

        route.splice(wStart, wEnd, repl[0..replLen]);
        idx += 1;
        start = wStart + replLen;
    }
    return route;
}

// ============================================================================
// Radix Tree & Migrated `backtracker!` / `try_backtrack!` Macros
// (1:1 Port of matchit/src/tree.rs)
// ============================================================================

/// The type of a node in the radix tree (mirrors `matchit::tree::NodeType`).
@[Copy, Clone, PartialEq, Eq, PartialOrd, Ord, Debug, Hash]
pub enum NodeType: u8 {
    /// The root path.
    Root = 0,
    /// A route parameter, e.g. `/{id}`.
    Param = 1,
    /// A catch-all parameter, e.g. `/{*file}`.
    CatchAll = 2,
    /// A static prefix, e.g. `/foo`.
    Static = 3,
}

/// A single node in the compressed radix trie (mirrors `matchit::tree::Node<T>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RadixNode {
    /// This node's unescaped prefix.
    pub prefix: UnescapedRoute,
    /// Priority of this node (number of registered descendant routes + self).
    pub priority: u32,
    /// Whether this node has a wildcard (`Param` or `CatchAll`) child at the tail of `children`.
    pub wild_child: bool,
    /// First byte of each static child, kept in sync with `children[0..indices_len]`.
    pub indices: [MAX_CHILDREN]u8,
    /// Number of static child index bytes.
    pub indices_len: usize,
    /// Kind of this node (`Root`, `Static`, `Param`, `CatchAll`).
    pub node_type: NodeType,
    /// Arena indices of child nodes (wildcard child, if any, is always last).
    pub children: [MAX_CHILDREN]usize,
    /// Number of children.
    pub children_len: usize,
    /// Whether this node holds a registered handler value.
    pub has_value: bool,
    /// Handler value stored at this node when `has_value == true`.
    pub value: u32,
    /// Original parameter name remapping stored on value-bearing nodes.
    pub remapping: ParamRemapping,

    /// Construct an empty default `RadixNode`.
    pub static fn new(): RadixNode {
        return RadixNode {
            prefix: UnescapedRoute.empty(),
            priority: 0,
            wild_child: false,
            indices: [0; MAX_CHILDREN],
            indices_len: 0,
            node_type: NodeType.Static,
            children: [NO_NODE; MAX_CHILDREN],
            children_len: 0,
            has_value: false,
            value: 0,
            remapping: ParamRemapping.new(),
        };
    }

    /// Add a child arena index, keeping any wildcard child at the tail.
    pub fn addChild(*_, child_idx: usize): usize {
        const len = _.children_len;
        if (len >= MAX_CHILDREN) {
            return len;
        }
        if (_.wild_child && len > 0) {
            _.children[len] = _.children[len - 1];
            _.children[len - 1] = child_idx;
            _.children_len += 1;
            return len - 1;
        }
        _.children[len] = child_idx;
        _.children_len += 1;
        return len;
    }

    /// Push a static first-byte index for a newly added static child.
    pub fn pushIndex(*_, b: u8) {
        if (_.indices_len < MAX_CHILDREN) {
            _.indices[_.indices_len] = b;
            _.indices_len += 1;
        }
    }

    /// Find the index of a static child matching byte `b`, or `null`.
    pub fn findIndex(b: u8): usize? {
        let i: usize = 0;
        while (i < _.indices_len) {
            if (_.indices[i] == b) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    /// Remove child slot `slot` from `children` (shifting later entries left).
    pub fn removeChildSlot(*_, slot: usize): usize {
        const removed = _.children[slot];
        let i: usize = slot;
        while (i + 1 < _.children_len) {
            _.children[i] = _.children[i + 1];
            i += 1;
        }
        _.children_len -= 1;
        _.children[_.children_len] = NO_NODE;
        return removed;
    }

    /// Remove static index byte at `slot` from `indices` (shifting later entries left).
    pub fn removeIndexSlot(*_, slot: usize) {
        let i: usize = slot;
        while (i + 1 < _.indices_len) {
            _.indices[i] = _.indices[i + 1];
            i += 1;
        }
        _.indices_len -= 1;
        _.indices[_.indices_len] = 0;
    }
}

impl Default for RadixNode {
    pub static fn defaultValue(): RadixNode {
        return RadixNode.new();
    }
}

/// A wildcard node that was skipped during a radix tree search,
/// holding the exact state needed to backtrack.
///
/// Direct 1:1 port of `matchit::tree::Skipped`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Skipped {
    /// Arena index of the skipped node.
    pub node_idx: usize,
    /// Byte offset into `full_path` at the time this node was skipped.
    pub path_offset: usize,
    /// Number of parameters accumulated before descending into the static branch.
    pub params_len: usize,
}

/// CP migration of Rust `macro_rules! backtracker!` and nested `macro_rules! try_backtrack!`.
///
/// In Rust `matchit/src/tree.rs`:
/// ```rust
/// macro_rules! backtracker {
///     ($skipped_nodes:ident, $path:ident, $current:ident, $params:ident, $backtracking:ident, $walk:lifetime) => {
///         macro_rules! try_backtrack { () => { ... }; }
///     };
/// }
/// ```
/// Migrated in CP to a zero-allocation `Backtracker` state machine with `pushSkipped`
/// and `tryBacktrack` methods operating on the search cursor without recursion or macros.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Backtracker {
    pub stack: [MAX_BACKTRACK]Skipped,
    pub depth: usize,

    /// Construct an empty `Backtracker` stack.
    pub static fn new(): Backtracker {
        let arr: [MAX_BACKTRACK]Skipped = undefined;
        let i: usize = 0;
        while (i < MAX_BACKTRACK) {
            arr[i] = Skipped { node_idx: 0, path_offset: 0, params_len: 0 };
            i += 1;
        }
        return Backtracker { stack: arr, depth: 0 };
    }

    /// Record a skipped wildcard branch for potential backtracking.
    pub fn pushSkipped(*_, node_idx: usize, path_offset: usize, params_len: usize) {
        if (_.depth < MAX_BACKTRACK) {
            _.stack[_.depth] = Skipped {
                node_idx: node_idx,
                path_offset: path_offset,
                params_len: params_len,
            };
            _.depth += 1;
        }
    }

    /// Pop the most recent matching `Skipped` frame whose saved suffix ends with `current_path`.
    ///
    /// Mirrors `try_backtrack!()`: returns `Skipped` when a valid backtrack target exists,
    /// or `null` when the stack is exhausted.
    pub fn tryBacktrack(*_, full_path: string, current_offset: usize): Skipped? {
        const curSlice = full_path[current_offset..full_path.len];
        while (_.depth > 0) {
            _.depth -= 1;
            const frame = _.stack[_.depth];
            const savedSlice = full_path[frame.path_offset..full_path.len];
            if (strEndsWith(savedSlice, curSlice)) {
                return frame;
            }
        }
        return null;
    }
}

/// Result of a `RadixRouter.insert` call.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct InsertResult {
    pub ok: bool,
    pub err: InsertError,

    /// Construct a successful `InsertResult`.
    pub static fn success(): InsertResult {
        return InsertResult { ok: true, err: InsertError.invalidParam() };
    }

    /// Construct a failed `InsertResult` carrying `err`.
    pub static fn failure(err: InsertError): InsertResult {
        return InsertResult { ok: false, err: err };
    }
}

/// A successful match consisting of the registered handler `value` and captured `params`.
///
/// Mirrors `matchit::Match<'k, 'v, V>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Match {
    /// The value stored under the matched node.
    pub value: u32,
    /// The captured route parameters.
    pub params: Params,
}

/// Result of a `RadixRouter.at` lookup.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct MatchResult {
    pub ok: bool,
    pub matched: Match,
    pub err: MatchError,

    /// Construct a successful `MatchResult`.
    pub static fn found(value: u32, params: Params): MatchResult {
        return MatchResult {
            ok: true,
            matched: Match { value: value, params: params },
            err: MatchError.NotFound,
        };
    }

    /// Construct a `MatchError.NotFound` result.
    pub static fn notFound(): MatchResult {
        return MatchResult {
            ok: false,
            matched: Match { value: 0, params: Params.new() },
            err: MatchError.NotFound,
        };
    }
}

/// Result of `checkPriorities` verification (`__test_helpers` feature).
@cfg(FEATURE_TEST_HELPERS)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct PriorityCheckResult {
    pub ok: bool,
    pub expected: u32,
    pub actual: u32,
}

/// A zero-copy radix-tree URL router (1:1 port of Rust `matchit::Router<u32>`).
///
/// Uses a fixed-capacity arena of `RadixNode`s for zero-heap-allocation operation,
/// supporting escaped braces (`{{` / `}}`), parameter normalization & remapping,
/// priority-ordered child traversal, backtracking, and route removal.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RadixRouter {
    pub nodes: [MAX_RADIX_NODES]RadixNode,
    pub node_count: usize,
    pub route_count: usize,

    /// Construct a new empty `RadixRouter` (mirrors `Router::new`).
    pub static fn new(): RadixRouter {
        let arr: [MAX_RADIX_NODES]RadixNode = undefined;
        let i: usize = 0;
        while (i < MAX_RADIX_NODES) {
            arr[i] = RadixNode.new();
            i += 1;
        }
        return RadixRouter {
            nodes: arr,
            node_count: 1, // node 0 is always the root
            route_count: 0,
        };
    }

    /// Allocate a fresh `RadixNode` in the arena, returning its index or `null` if full.
    fn allocNode(*_): usize? {
        if (_.node_count >= MAX_RADIX_NODES) {
            return null;
        }
        const idx = _.node_count;
        _.nodes[idx] = RadixNode.new();
        _.node_count += 1;
        return idx;
    }

    /// Build a conflict `InsertError` for `route` colliding with `current_idx`.
    ///
    /// Direct 1:1 port of `matchit::error::InsertError::conflict`.
    fn buildConflict(route: UnescapedRoute, prefix: UnescapedRef, current_idx: usize): InsertError {
        let r = route.sliceOwned(0, route.len);
        const cur = _.nodes[current_idx];

        if (prefix.eqRoute(cur.prefix)) {
            r = denormalizeParams(r, cur.remapping);
            return InsertError.conflictBytes(r.inner[0..r.len]);
        }

        if (r.len >= prefix.byteLen()) {
            r.truncate(r.len - prefix.byteLen());
        }

        if (!r.endsWithRoute(cur.prefix)) {
            r.append(cur.prefix);
        }

        let walkIdx = current_idx;
        while (_.nodes[walkIdx].children_len > 0) {
            const firstChild = _.nodes[walkIdx].children[0];
            r.append(_.nodes[firstChild].prefix);
            walkIdx = firstChild;
        }

        r = denormalizeParams(r, _.nodes[walkIdx].remapping);
        return InsertError.conflictBytes(r.inner[0..r.len]);
    }

    /// Increment the priority of `parent_idx`'s `child_slot` and bubble it left to maintain
    /// descending priority order, rotating `indices` in lockstep.
    fn updateChildPriority(*_, parent_idx: usize, child_slot: usize): usize {
        const childArenaIdx = _.nodes[parent_idx].children[child_slot];
        _.nodes[childArenaIdx].priority += 1;
        const prio = _.nodes[childArenaIdx].priority;

        let updated = child_slot;
        while (updated > 0) {
            const prevArenaIdx = _.nodes[parent_idx].children[updated - 1];
            if (_.nodes[prevArenaIdx].priority >= prio) {
                break;
            }
            _.nodes[parent_idx].children[updated] = prevArenaIdx;
            _.nodes[parent_idx].children[updated - 1] = childArenaIdx;
            updated -= 1;
        }

        if (updated != child_slot && child_slot < _.nodes[parent_idx].indices_len) {
            const saved = _.nodes[parent_idx].indices[child_slot];
            let k = child_slot;
            while (k > updated) {
                _.nodes[parent_idx].indices[k] = _.nodes[parent_idx].indices[k - 1];
                k -= 1;
            }
            _.nodes[parent_idx].indices[updated] = saved;
        }

        return updated;
    }

    /// Insert a route suffix starting at `start_idx`, splitting out wildcard segments.
    ///
    /// Direct 1:1 port of `matchit::tree::Node::insert_route`.
    fn insertRouteAt(*_, start_idx: usize, init_prefix: UnescapedRef, val: u32, remapping: ParamRemapping): InsertResult {
        let current = start_idx;
        let prefix = init_prefix;

        while (true) {
            const wc = findWildcard(prefix);
            if (wc.has_err) {
                return InsertResult.failure(wc.err);
            }
            if (!wc.found) {
                _.nodes[current].has_value = true;
                _.nodes[current].value = val;
                _.nodes[current].prefix = prefix.toOwned();
                _.nodes[current].remapping = remapping;
                return InsertResult.success();
            }

            const wLen = wc.end - wc.start;

            // Catch-all parameter `{*name}`.
            if (prefix.byteAt(wc.start + 1) == '*') {
                if (wc.end != prefix.byteLen()) {
                    return InsertResult.failure(InsertError.invalidCatchAll());
                }

                if (wc.start > 0) {
                    _.nodes[current].prefix = prefix.sliceUntil(wc.start).toOwned();
                    prefix = prefix.sliceOff(wc.start);
                }

                const childOpt = _.allocNode();
                if (childOpt == null) {
                    return InsertResult.failure(InsertError.capacityExceeded());
                }
                const childIdx = childOpt ?? 0;
                _.nodes[childIdx].prefix = prefix.toOwned();
                _.nodes[childIdx].node_type = NodeType.CatchAll;
                _.nodes[childIdx].has_value = true;
                _.nodes[childIdx].value = val;
                _.nodes[childIdx].priority = 1;
                _.nodes[childIdx].remapping = remapping;

                const _slot = _.nodes[current].addChild(childIdx);
                _.nodes[current].wild_child = true;
                return InsertResult.success();
            }

            // Regular named parameter `{name}`.
            if (wc.start > 0) {
                _.nodes[current].prefix = prefix.sliceUntil(wc.start).toOwned();
                prefix = prefix.sliceOff(wc.start);
            }

            const paramOpt = _.allocNode();
            if (paramOpt == null) {
                return InsertResult.failure(InsertError.capacityExceeded());
            }
            const paramIdx = paramOpt ?? 0;
            _.nodes[paramIdx].node_type = NodeType.Param;
            _.nodes[paramIdx].prefix = prefix.sliceUntil(wLen).toOwned();
            _.nodes[paramIdx].priority = 1;

            const _pSlot = _.nodes[current].addChild(paramIdx);
            _.nodes[current].wild_child = true;
            current = paramIdx;

            // If the route continues after `{name}`, create a static child for the suffix.
            if (wLen < prefix.byteLen()) {
                prefix = prefix.sliceOff(wLen);
                const suffixOpt = _.allocNode();
                if (suffixOpt == null) {
                    return InsertResult.failure(InsertError.capacityExceeded());
                }
                const suffixIdx = suffixOpt ?? 0;
                _.nodes[suffixIdx].priority = 1;
                const _sSlot = _.nodes[current].addChild(suffixIdx);
                current = suffixIdx;
                continue;
            }

            _.nodes[current].has_value = true;
            _.nodes[current].value = val;
            _.nodes[current].remapping = remapping;
            return InsertResult.success();
        }

        return InsertResult.success();
    }

    /// Insert a route into the radix router (1:1 port of `matchit::Router::insert`).
    pub fn insert(*_, route_str: string, val: u32): InsertResult {
        const unescaped = UnescapedRoute.fromStr(route_str);
        const norm = normalizeParams(unescaped);
        if (norm.has_err) {
            return InsertResult.failure(norm.err);
        }

        const route = norm.route;
        const remapping = norm.remapping;
        let remaining = route.asRef();

        _.nodes[0].priority += 1;

        // If the tree is empty, insert directly at root.
        if (_.nodes[0].prefix.isEmpty() && _.nodes[0].children_len == 0) {
            const res = _.insertRouteAt(0, remaining, val, remapping);
            if (res.ok) {
                _.nodes[0].node_type = NodeType.Root;
                _.route_count += 1;
            } else {
                _.nodes[0].priority -= 1;
            }
            return res;
        }

        let current: usize = 0;
        while (true) {
            // Find the longest common prefix between `remaining` and `nodes[current].prefix`.
            const remLen = remaining.byteLen();
            const preLen = _.nodes[current].prefix.byteLen();
            const minLen = if (remLen < preLen) remLen else preLen;

            let commonPrefix: usize = 0;
            while (commonPrefix < minLen) {
                if (remaining.byteAt(commonPrefix) != _.nodes[current].prefix.inner[commonPrefix] ||
                    remaining.isEscaped(commonPrefix) != _.nodes[current].prefix.isEscaped(commonPrefix)) {
                    break;
                }
                commonPrefix += 1;
            }

            // Split current node if its prefix is longer than the common prefix.
            if (preLen > commonPrefix) {
                const splitOpt = _.allocNode();
                if (splitOpt == null) {
                    return InsertResult.failure(InsertError.capacityExceeded());
                }
                const splitIdx = splitOpt ?? 0;

                _.nodes[splitIdx].prefix = _.nodes[current].prefix.sliceOwned(commonPrefix, preLen);
                _.nodes[splitIdx].has_value = _.nodes[current].has_value;
                _.nodes[splitIdx].value = _.nodes[current].value;
                _.nodes[splitIdx].indices = _.nodes[current].indices;
                _.nodes[splitIdx].indices_len = _.nodes[current].indices_len;
                _.nodes[splitIdx].wild_child = _.nodes[current].wild_child;
                _.nodes[splitIdx].children = _.nodes[current].children;
                _.nodes[splitIdx].children_len = _.nodes[current].children_len;
                _.nodes[splitIdx].remapping = _.nodes[current].remapping;
                _.nodes[splitIdx].priority = _.nodes[current].priority - 1;
                _.nodes[splitIdx].node_type = NodeType.Static;

                const firstSuffixByte = _.nodes[current].prefix.inner[commonPrefix];
                _.nodes[current].has_value = false;
                _.nodes[current].value = 0;
                _.nodes[current].remapping = ParamRemapping.new();
                _.nodes[current].children = [NO_NODE; MAX_CHILDREN];
                _.nodes[current].children[0] = splitIdx;
                _.nodes[current].children_len = 1;
                _.nodes[current].indices = [0; MAX_CHILDREN];
                _.nodes[current].indices[0] = firstSuffixByte;
                _.nodes[current].indices_len = 1;
                _.nodes[current].prefix = _.nodes[current].prefix.sliceOwned(0, commonPrefix);
                _.nodes[current].wild_child = false;
                continue;
            }

            // Reached the target node for this route.
            if (remLen == commonPrefix) {
                if (_.nodes[current].has_value) {
                    return InsertResult.failure(_.buildConflict(route, remaining, current));
                }
                _.nodes[current].has_value = true;
                _.nodes[current].value = val;
                _.nodes[current].remapping = remapping;
                _.route_count += 1;
                return InsertResult.success();
            }

            // Advance past the matched prefix.
            remaining = remaining.sliceOff(commonPrefix);
            const nextByte = remaining.byteAt(0);

            // After a `Param` node, continue into its single static child (starts with `/`).
            if (_.nodes[current].node_type == NodeType.Param && _.nodes[current].children_len == 1) {
                current = _.nodes[current].children[0];
                _.nodes[current].priority += 1;
                continue;
            }

            // Look for an existing static child matching `nextByte`.
            let foundStatic = false;
            let idx: usize = 0;
            while (idx < _.nodes[current].indices_len) {
                if (_.nodes[current].indices[idx] == nextByte) {
                    if ((nextByte == '{' || nextByte == '}') && !remaining.isEscaped(0)) {
                        idx += 1;
                        continue;
                    }
                    const promoted = _.updateChildPriority(current, idx);
                    current = _.nodes[current].children[promoted];
                    foundStatic = true;
                    break;
                }
                idx += 1;
            }
            if (foundStatic) {
                continue;
            }

            // No matching static child: create one if we are not inserting a wildcard.
            if ((nextByte != '{' || remaining.isEscaped(0)) && _.nodes[current].node_type != NodeType.CatchAll) {
                const newChildOpt = _.allocNode();
                if (newChildOpt == null) {
                    return InsertResult.failure(InsertError.capacityExceeded());
                }
                const newChildIdx = newChildOpt ?? 0;
                _.nodes[current].pushIndex(nextByte);
                let slot = _.nodes[current].addChild(newChildIdx);
                slot = _.updateChildPriority(current, slot);
                const targetIdx = _.nodes[current].children[slot];

                const res = _.insertRouteAt(targetIdx, remaining, val, remapping);
                if (res.ok) {
                    _.route_count += 1;
                }
                return res;
            }

            // Inserting a wildcard: check if a wildcard child already exists.
            if (_.nodes[current].wild_child) {
                const lastSlot = _.nodes[current].children_len - 1;
                current = _.nodes[current].children[lastSlot];
                _.nodes[current].priority += 1;

                const wildPreLen = _.nodes[current].prefix.byteLen();
                if (remaining.byteLen() >= wildPreLen) {
                    const wildSlice = remaining.sliceUntil(wildPreLen);
                    if (!wildSlice.eqRoute(_.nodes[current].prefix)) {
                        return InsertResult.failure(_.buildConflict(route, remaining, current));
                    }
                }

                if (_.nodes[current].node_type == NodeType.CatchAll) {
                    return InsertResult.failure(_.buildConflict(route, remaining, current));
                }

                continue;
            }

            // Otherwise create a new wildcard child at `current`.
            const res = _.insertRouteAt(current, remaining, val, remapping);
            if (res.ok) {
                _.route_count += 1;
            }
            return res;
        }

        return InsertResult.success();
    }

    /// Match a request `full_path` against the radix tree (1:1 port of `matchit::Node::at`).
    pub fn at(full_path: string): MatchResult {
        let current: usize = 0;
        let offset: usize = 0;
        let backtracking: bool = false;
        let params = Params.new();
        let bt = Backtracker.new();

        while (true) {
            const pathLen = full_path.len - offset;
            const preLen = _.nodes[current].prefix.byteLen();

            // Reached the end of the search.
            if (pathLen <= preLen) {
                if (pathLen == preLen && bytesEq(full_path[offset..full_path.len], _.nodes[current].prefix.inner[0..preLen])) {
                    if (_.nodes[current].has_value) {
                        // Remap parameter keys to original names.
                        let k: usize = 0;
                        while (k < params.count && k < _.nodes[current].remapping.count) {
                            const pname = _.nodes[current].remapping.names[k];
                            params.items[k].key = pname.buf[0..pname.len];
                            k += 1;
                        }
                        return MatchResult.found(_.nodes[current].value, params);
                    }
                }

                const btOpt = bt.tryBacktrack(full_path, offset);
                if (btOpt != null) {
                    const frame = btOpt ?? Skipped { node_idx: 0, path_offset: 0, params_len: 0 };
                    offset = frame.path_offset;
                    current = frame.node_idx;
                    params.truncate(frame.params_len);
                    backtracking = true;
                    continue;
                }
                return MatchResult.notFound();
            }

            // Verify node prefix matches.
            if (!bytesEq(full_path[offset..(offset + preLen)], _.nodes[current].prefix.inner[0..preLen])) {
                const btOpt = bt.tryBacktrack(full_path, offset);
                if (btOpt != null) {
                    const frame = btOpt ?? Skipped { node_idx: 0, path_offset: 0, params_len: 0 };
                    offset = frame.path_offset;
                    current = frame.node_idx;
                    params.truncate(frame.params_len);
                    backtracking = true;
                    continue;
                }
                return MatchResult.notFound();
            }

            const prevOffset = offset;
            offset += preLen;

            // Search static children first when not backtracking.
            if (!backtracking) {
                const nextByte = full_path[offset];
                const slotOpt = _.nodes[current].findIndex(nextByte);
                if (slotOpt != null) {
                    const slot = slotOpt ?? 0;
                    if (_.nodes[current].wild_child) {
                        bt.pushSkipped(current, prevOffset, params.len());
                    }
                    current = _.nodes[current].children[slot];
                    continue;
                }
            }

            // No matching static child: check wildcard child.
            if (!_.nodes[current].wild_child) {
                const btOpt = bt.tryBacktrack(full_path, offset);
                if (btOpt != null) {
                    const frame = btOpt ?? Skipped { node_idx: 0, path_offset: 0, params_len: 0 };
                    offset = frame.path_offset;
                    current = frame.node_idx;
                    params.truncate(frame.params_len);
                    backtracking = true;
                    continue;
                }
                return MatchResult.notFound();
            }

            // Descend into the wildcard child (always last).
            const wildSlot = _.nodes[current].children_len - 1;
            current = _.nodes[current].children[wildSlot];

            if (_.nodes[current].node_type == NodeType.Param) {
                // Find the next `/` in the remaining path.
                let slashPos: usize = offset;
                while (slashPos < full_path.len && full_path[slashPos] != '/') {
                    slashPos += 1;
                }

                // Last path segment.
                if (slashPos == full_path.len) {
                    if (!_.nodes[current].has_value) {
                        const btOpt = bt.tryBacktrack(full_path, offset);
                        if (btOpt != null) {
                            const frame = btOpt ?? Skipped { node_idx: 0, path_offset: 0, params_len: 0 };
                            offset = frame.path_offset;
                            current = frame.node_idx;
                            params.truncate(frame.params_len);
                            backtracking = true;
                            continue;
                        }
                        return MatchResult.notFound();
                    }

                    params.push("", full_path[offset..full_path.len]);
                    let k: usize = 0;
                    while (k < params.count && k < _.nodes[current].remapping.count) {
                        const pname = _.nodes[current].remapping.names[k];
                        params.items[k].key = pname.buf[0..pname.len];
                        k += 1;
                    }
                    return MatchResult.found(_.nodes[current].value, params);
                }

                // More segments follow: descend into single static child if present.
                if (_.nodes[current].children_len == 1) {
                    params.push("", full_path[offset..slashPos]);
                    offset = slashPos;
                    current = _.nodes[current].children[0];
                    backtracking = false;
                    continue;
                }

                const btOpt = bt.tryBacktrack(full_path, offset);
                if (btOpt != null) {
                    const frame = btOpt ?? Skipped { node_idx: 0, path_offset: 0, params_len: 0 };
                    offset = frame.path_offset;
                    current = frame.node_idx;
                    params.truncate(frame.params_len);
                    backtracking = true;
                    continue;
                }
                return MatchResult.notFound();
            }

            if (_.nodes[current].node_type == NodeType.CatchAll) {
                if (!_.nodes[current].has_value) {
                    return MatchResult.notFound();
                }

                let k: usize = 0;
                while (k < params.count && k < _.nodes[current].remapping.count) {
                    const pname = _.nodes[current].remapping.names[k];
                    params.items[k].key = pname.buf[0..pname.len];
                    k += 1;
                }

                // Store the final catch-all parameter (`{*name}`).
                const catchLen = _.nodes[current].prefix.byteLen();
                const key = if (catchLen >= 3) _.nodes[current].prefix.inner[2..(catchLen - 1)] else "";
                params.push(key, full_path[offset..full_path.len]);
                return MatchResult.found(_.nodes[current].value, params);
            }

            return MatchResult.notFound();
        }

        return MatchResult.notFound();
    }

    /// Remove the child at `slot` of `parent_idx` if its `remapping` matches exactly.
    fn removeChildAt(*_, parent_idx: usize, slot: usize, remapping: ParamRemapping): u32? {
        const childIdx = _.nodes[parent_idx].children[slot];
        if (!_.nodes[childIdx].remapping.eqRemapping(remapping)) {
            return null;
        }
        if (!_.nodes[childIdx].has_value) {
            return null;
        }

        const removedVal = _.nodes[childIdx].value;
        _.nodes[childIdx].has_value = false;
        _.nodes[childIdx].value = 0;

        if (_.nodes[childIdx].children_len == 0) {
            if (_.nodes[parent_idx].children_len == 1 && _.nodes[parent_idx].indices_len == 0) {
                _.nodes[parent_idx].wild_child = false;
                const _r = _.nodes[parent_idx].removeChildSlot(0);
            } else {
                const kind = _.nodes[childIdx].node_type;
                const _r = _.nodes[parent_idx].removeChildSlot(slot);
                if (kind == NodeType.Static) {
                    _.nodes[parent_idx].removeIndexSlot(slot);
                } else {
                    _.nodes[parent_idx].wild_child = false;
                }
            }
        }

        if (_.route_count > 0) {
            _.route_count -= 1;
        }
        return removedVal;
    }

    /// Remove a route from the radix router, returning its handler value if found.
    ///
    /// Direct 1:1 port of `matchit::Router::remove`.
    pub fn remove(*_, route_str: string): u32? {
        const unescaped = UnescapedRoute.fromStr(route_str);
        const norm = normalizeParams(unescaped);
        if (norm.has_err) {
            return null;
        }

        const route = norm.route;
        const remapping = norm.remapping;
        let remOffset: usize = 0;

        // Removing the root node.
        if (bytesEq(route.inner[0..route.len], _.nodes[0].prefix.inner[0.._.nodes[0].prefix.len])) {
            if (!_.nodes[0].has_value) {
                return null;
            }
            const val = _.nodes[0].value;
            _.nodes[0].has_value = false;
            _.nodes[0].value = 0;
            if (_.nodes[0].children_len == 0) {
                _.nodes[0] = RadixNode.new();
            }
            if (_.route_count > 0) {
                _.route_count -= 1;
            }
            return val;
        }

        let current: usize = 0;
        while (true) {
            const remLen = route.len - remOffset;
            const preLen = _.nodes[current].prefix.len;
            if (remLen > preLen) {
                if (bytesEq(route.inner[remOffset..(remOffset + preLen)], _.nodes[current].prefix.inner[0..preLen])) {
                    remOffset += preLen;
                    const first = route.inner[remOffset];
                    const restSlice = route.inner[remOffset..route.len];

                    if (_.nodes[current].children_len == 1) {
                        const c0 = _.nodes[current].children[0];
                        if (bytesEq(_.nodes[c0].prefix.inner[0.._.nodes[c0].prefix.len], restSlice)) {
                            return _.removeChildAt(current, 0, remapping);
                        }
                        current = c0;
                        continue;
                    }

                    const slotOpt = _.nodes[current].findIndex(first);
                    if (slotOpt != null) {
                        const slot = slotOpt ?? 0;
                        const ci = _.nodes[current].children[slot];
                        if (bytesEq(_.nodes[ci].prefix.inner[0.._.nodes[ci].prefix.len], restSlice)) {
                            return _.removeChildAt(current, slot, remapping);
                        }
                        current = ci;
                        continue;
                    }

                    if (_.nodes[current].wild_child &&
                        restSlice.len >= 3 &&
                        restSlice[0] == '{' &&
                        restSlice[2] == '}') {
                        const lastSlot = _.nodes[current].children_len - 1;
                        const cl = _.nodes[current].children[lastSlot];
                        if (bytesEq(_.nodes[cl].prefix.inner[0.._.nodes[cl].prefix.len], restSlice)) {
                            return _.removeChildAt(current, lastSlot, remapping);
                        }
                        current = cl;
                        continue;
                    }
                }
            }
            return null;
        }

        return null;
    }

    /// Return the total number of registered routes in this `RadixRouter`.
    pub fn len(): usize {
        return _.route_count;
    }

    /// Recursively verify that every node's `priority` equals the count of value-bearing
    /// nodes in its subtree (`__test_helpers` feature).
    @cfg(FEATURE_TEST_HELPERS)
    fn checkNodePriorities(node_idx: usize): PriorityCheckResult {
        let sum: u32 = 0;
        let i: usize = 0;
        while (i < _.nodes[node_idx].children_len) {
            const childIdx = _.nodes[node_idx].children[i];
            const sub = _.checkNodePriorities(childIdx);
            if (!sub.ok) {
                return sub;
            }
            sum += sub.actual;
            i += 1;
        }
        if (_.nodes[node_idx].has_value) {
            sum += 1;
        }
        if (_.nodes[node_idx].priority != sum) {
            return PriorityCheckResult {
                ok: false,
                expected: _.nodes[node_idx].priority,
                actual: sum,
            };
        }
        return PriorityCheckResult { ok: true, expected: sum, actual: sum };
    }

    /// Test helper verifying radix tree priority invariants (`__test_helpers` feature).
    @cfg(FEATURE_TEST_HELPERS)
    pub fn checkPriorities(): PriorityCheckResult {
        return _.checkNodePriorities(0);
    }

    /// Format a debug summary of the radix tree (`FEATURE_DEBUG_TREE`).
    @cfg(FEATURE_DEBUG_TREE)
    pub fn debugSummary(out: []u8): usize {
        let p: usize = writeSlice(out, 0, "RadixRouter { nodes: ");
        p = writeBytes(out, p, _.nodes[0].prefix.inner[0.._.nodes[0].prefix.len]);
        p = writeSlice(out, p, " }");
        return p;
    }
}

impl Default for RadixRouter {
    pub static fn defaultValue(): RadixRouter {
        return RadixRouter.new();
    }
}

// ============================================================================
// Preserved Legacy Zero-Allocation Segment Router (`Router`)
// ============================================================================

enum SegKind {
    Static,
    Param,
    CatchAll,
}

struct RouteSeg {
    kind: SegKind,
    text: string,
}

struct RouteEntry {
    active: bool,
    handler_id: u32,
    segs: [MAX_SEGS]RouteSeg,
    seg_count: usize,
}

fn emptySeg() -> RouteSeg {
    return RouteSeg { kind: SegKind.Static, text: "" };
}

fn emptyEntry() -> RouteEntry {
    let segs: [MAX_SEGS]RouteSeg = undefined;
    let i: usize = 0;
    while (i < MAX_SEGS) {
        segs[i] = emptySeg();
        i += 1;
    }
    return RouteEntry {
        active: false,
        handler_id: 0 as u32,
        segs: segs,
        seg_count: 0 as usize,
    };
}

fn segPriority(kind: SegKind) -> u8 {
    switch (kind) {
        SegKind.Static => { return 3 as u8; },
        SegKind.Param => { return 2 as u8; },
        SegKind.CatchAll => { return 1 as u8; },
    }
}

fn parseRoutePattern(pattern: string, handler_id: u32) -> RouteEntry? {
    if (pattern.len == 0 || pattern[0] != '/') {
        return null;
    }
    let entry = emptyEntry();
    entry.active = true;
    entry.handler_id = handler_id;

    // Root route "/"
    if (pattern.len == 1) {
        entry.seg_count = 0 as usize;
        return entry;
    }

    let i: usize = 1;
    let end = pattern.len;
    // Trim single trailing slash if present on non-root pattern
    if (end > 1 && pattern[end - 1] == '/') {
        end -= 1;
    }

    while (i < end) {
        if (entry.seg_count >= MAX_SEGS) {
            return null;
        }
        const segStart = i;
        while (i < end && pattern[i] != '/') {
            i += 1;
        }
        const raw = pattern[segStart..i];
        if (raw.len == 0) {
            return null;
        }

        if (raw[0] == ':') {
            if (raw.len < 2) {
                return null;
            }
            entry.segs[entry.seg_count] = RouteSeg {
                kind: SegKind.Param,
                text: raw[1..raw.len],
            };
        } else if (raw[0] == '*') {
            if (raw.len < 2 || i < end) {
                // Catch-all must have a name and be the final segment
                return null;
            }
            entry.segs[entry.seg_count] = RouteSeg {
                kind: SegKind.CatchAll,
                text: raw[1..raw.len],
            };
        } else if (raw[0] == '{') {
            if (raw.len < 3 || raw[raw.len - 1] != '}') {
                return null;
            }
            const inner = raw[1..(raw.len - 1)];
            if (inner[0] == '*') {
                if (inner.len < 2 || i < end) {
                    return null;
                }
                entry.segs[entry.seg_count] = RouteSeg {
                    kind: SegKind.CatchAll,
                    text: inner[1..inner.len],
                };
            } else {
                entry.segs[entry.seg_count] = RouteSeg {
                    kind: SegKind.Param,
                    text: inner,
                };
            }
        } else {
            entry.segs[entry.seg_count] = RouteSeg {
                kind: SegKind.Static,
                text: raw,
            };
        }
        entry.seg_count += 1;

        if (i < end && pattern[i] == '/') {
            i += 1;
        }
    }

    return entry;
}

fn routesConflict(a: RouteEntry, b: RouteEntry) -> bool {
    if (a.seg_count != b.seg_count) {
        return false;
    }
    let i: usize = 0;
    while (i < a.seg_count) {
        if (a.segs[i].kind != b.segs[i].kind) {
            return false;
        }
        if (a.segs[i].kind == SegKind.Static && !strEq(a.segs[i].text, b.segs[i].text)) {
            return false;
        }
        i += 1;
    }
    return true;
}

fn routeBetterThan(cand: RouteEntry, best: RouteEntry) -> bool {
    const minLen = if (cand.seg_count < best.seg_count) { cand.seg_count } else { best.seg_count };
    let i: usize = 0;
    while (i < minLen) {
        const pc = segPriority(cand.segs[i].kind);
        const pb = segPriority(best.segs[i].kind);
        if (pc != pb) {
            return pc > pb;
        }
        i += 1;
    }
    return cand.seg_count > best.seg_count;
}

fn matchEntry(entry: RouteEntry, path: string) -> RouteMatch? {
    if (path.len == 0 || path[0] != '/') {
        return null;
    }
    let res = noMatch();
    res.handler_id = entry.handler_id;

    // Root path "/"
    if (path.len == 1) {
        if (entry.seg_count == 0) {
            res.matched = true;
            return res;
        }
        return null;
    }

    let end = path.len;
    if (end > 1 && path[end - 1] == '/') {
        end -= 1;
    }

    let pos: usize = 1;
    let segIdx: usize = 0;
    while (segIdx < entry.seg_count) {
        const seg = entry.segs[segIdx];
        if (seg.kind == SegKind.CatchAll) {
            if (pos > end) {
                return null;
            }
            const rest = path[pos..end];
            if (rest.len == 0) {
                return null;
            }
            if (res.param_count < MAX_PARAMS) {
                res.params[res.param_count] = RouteParam { key: seg.text, value: rest };
                res.param_count += 1;
            }
            res.matched = true;
            return res;
        }

        if (pos >= end) {
            return null;
        }
        const segStart = pos;
        while (pos < end && path[pos] != '/') {
            pos += 1;
        }
        const part = path[segStart..pos];
        if (part.len == 0) {
            return null;
        }

        if (seg.kind == SegKind.Static) {
            if (!strEq(part, seg.text)) {
                return null;
            }
        } else {
            if (res.param_count < MAX_PARAMS) {
                res.params[res.param_count] = RouteParam { key: seg.text, value: part };
                res.param_count += 1;
            }
        }

        segIdx += 1;
        if (pos < end && path[pos] == '/') {
            pos += 1;
        }
    }

    if (pos != end) {
        return null;
    }
    res.matched = true;
    return res;
}

/// Zero-allocation priority URL router supporting both `:param`/`*rest` and `{param}`/`{*rest}` syntax.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Router {
    pub routes: [MAX_ROUTES]RouteEntry,
    pub count: usize,

    /// Construct a new empty `Router` (preserved legacy API).
    pub static fn init() -> Router {
        let arr: [MAX_ROUTES]RouteEntry = undefined;
        let i: usize = 0;
        while (i < MAX_ROUTES) {
            arr[i] = emptyEntry();
            i += 1;
        }
        return Router {
            routes: arr,
            count: 0 as usize,
        };
    }

    /// Alias for `Router.init()` matching Rust `Router::new`.
    pub static fn new() -> Router {
        return Router.init();
    }

    /// Insert a route pattern and handler ID, returning `false` on conflict or invalid syntax.
    pub fn insert(*_, pattern: string, handler_id: u32) -> bool {
        if (_.count >= MAX_ROUTES) {
            return false;
        }
        const parsedOpt = parseRoutePattern(pattern, handler_id);
        if (parsedOpt == null) {
            return false;
        }
        const entry = parsedOpt ?? emptyEntry();
        let i: usize = 0;
        while (i < _.count) {
            if (routesConflict(_.routes[i], entry)) {
                return false;
            }
            i += 1;
        }
        _.routes[_.count] = entry;
        _.count += 1;
        return true;
    }

    /// Match a request `path` against all registered routes, returning the highest-priority match.
    pub fn at(path: string) -> RouteMatch {
        let hasBest = false;
        let bestIdx: usize = 0;
        let bestMatch = noMatch();

        let i: usize = 0;
        while (i < _.count) {
            const mOpt = matchEntry(_.routes[i], path);
            if (mOpt != null) {
                const m = mOpt ?? noMatch();
                if (!hasBest || routeBetterThan(_.routes[i], _.routes[bestIdx])) {
                    hasBest = true;
                    bestIdx = i;
                    bestMatch = m;
                }
            }
            i += 1;
        }
        return bestMatch;
    }

    /// Remove a previously inserted route pattern, returning its `handler_id` if found.
    pub fn remove(*_, pattern: string) -> u32? {
        const parsedOpt = parseRoutePattern(pattern, 0 as u32);
        if (parsedOpt == null) {
            return null;
        }
        const target = parsedOpt ?? emptyEntry();
        let i: usize = 0;
        while (i < _.count) {
            if (routesConflict(_.routes[i], target)) {
                const removedId = _.routes[i].handler_id;
                let k = i;
                while (k + 1 < _.count) {
                    _.routes[k] = _.routes[k + 1];
                    k += 1;
                }
                _.count -= 1;
                _.routes[_.count] = emptyEntry();
                return removedId;
            }
            i += 1;
        }
        return null;
    }

    /// Return the number of registered routes (preserved legacy API).
    pub fn routeCount() -> usize {
        return _.count;
    }
}

impl Default for Router {
    pub static fn defaultValue(): Router {
        return Router.init();
    }
}

export {
    RouteParam,
    RouteMatch,
    Router,
    RadixRouter,
    RadixNode,
    NodeType,
    InsertError,
    InsertErrorKind,
    InsertResult,
    MatchError,
    Match,
    MatchResult,
    Params,
    ParamsIter,
    UnescapedRoute,
    UnescapedRef,
    ParamName,
    ParamRemapping,
    Skipped,
    Backtracker,
};
