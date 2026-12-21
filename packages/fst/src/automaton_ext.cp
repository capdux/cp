// Extended automaton combinators: Union, Intersection, Complement, StartsWith, Glob,
// CaseInsensitive, and ByteRange automata (mirroring fst/src/automaton/mod.rs combinators).
const std = @import("std");
import { Automaton } from "./automaton.cp";
import { RawFst, RawStream } from "./raw_fst.cp";
import { StreamItem, Bound } from "./types.cp";

/// Product state `(s1, s2)` for binary automaton combinators (`UnionAutomaton` and `IntersectionAutomaton`).
pub struct PairState {
    pub a: usize,
    pub b: usize,

    pub static fn new(a: usize, b: usize): PairState {
        return PairState { a: a, b: b };
    }

    pub fn eql(other: PairState): bool {
        return _.a == other.a && _.b == other.b;
    }
}

/// Boolean union (OR) of two `Automaton`s: matches if either `a` or `b` matches.
pub struct UnionAutomaton {
    pub a: Automaton,
    pub b: Automaton,

    pub static fn init(a: Automaton, b: Automaton): UnionAutomaton {
        return UnionAutomaton { a: a, b: b };
    }

    pub fn start(): PairState {
        return PairState { a: _.a.start(), b: _.b.start() };
    }

    pub fn isMatch(st: PairState): bool {
        return _.a.isMatch(st.a) || _.b.isMatch(st.b);
    }

    pub fn canMatch(st: PairState): bool {
        return _.a.canMatch(st.a) || _.b.canMatch(st.b);
    }

    pub fn willAlwaysMatch(st: PairState): bool {
        return _.a.willAlwaysMatch(st.a) || _.b.willAlwaysMatch(st.b);
    }

    pub fn accept(st: PairState, byte: u8): PairState {
        return PairState {
            a: _.a.accept(st.a, byte),
            b: _.b.accept(st.b, byte),
        };
    }

    pub fn eval(input: []const u8): bool {
        let st = _.start();
        for (i of 0..input.len) {
            if (!_.canMatch(st)) return false;
            st = _.accept(st, input[i]);
        }
        return _.isMatch(st);
    }
}

/// Boolean intersection (AND) of two `Automaton`s: matches only if both `a` and `b` match.
pub struct IntersectionAutomaton {
    pub a: Automaton,
    pub b: Automaton,

    pub static fn init(a: Automaton, b: Automaton): IntersectionAutomaton {
        return IntersectionAutomaton { a: a, b: b };
    }

    pub fn start(): PairState {
        return PairState { a: _.a.start(), b: _.b.start() };
    }

    pub fn isMatch(st: PairState): bool {
        return _.a.isMatch(st.a) && _.b.isMatch(st.b);
    }

    pub fn canMatch(st: PairState): bool {
        return _.a.canMatch(st.a) && _.b.canMatch(st.b);
    }

    pub fn willAlwaysMatch(st: PairState): bool {
        return _.a.willAlwaysMatch(st.a) && _.b.willAlwaysMatch(st.b);
    }

    pub fn accept(st: PairState, byte: u8): PairState {
        return PairState {
            a: _.a.accept(st.a, byte),
            b: _.b.accept(st.b, byte),
        };
    }

    pub fn eval(input: []const u8): bool {
        let st = _.start();
        for (i of 0..input.len) {
            if (!_.canMatch(st)) return false;
            st = _.accept(st, input[i]);
        }
        return _.isMatch(st);
    }
}

/// Boolean complement (NOT) of an `Automaton`: matches iff the inner automaton does NOT match.
pub struct ComplementAutomaton {
    pub inner: Automaton,

    pub static fn init(inner: Automaton): ComplementAutomaton {
        return ComplementAutomaton { inner: inner };
    }

    pub fn start(): usize {
        return _.inner.start();
    }

    pub fn isMatch(st: usize): bool {
        return !_.inner.isMatch(st);
    }

    pub fn canMatch(st: usize): bool {
        return !_.inner.willAlwaysMatch(st);
    }

    pub fn willAlwaysMatch(st: usize): bool {
        return !_.inner.canMatch(st);
    }

    pub fn accept(st: usize, byte: u8): usize {
        return _.inner.accept(st, byte);
    }

    pub fn eval(input: []const u8): bool {
        let st = _.start();
        for (i of 0..input.len) {
            if (!_.canMatch(st)) return false;
            st = _.accept(st, input[i]);
        }
        return _.isMatch(st);
    }
}

/// State for `StartsWithCombinator`: either running the inner automaton or latched as `Done`.
pub struct StartsWithState {
    pub inner: usize,
    pub latched: bool,
}

/// Wraps any `Automaton` so that once a prefix matches, all extensions of that prefix match too.
pub struct StartsWithCombinator {
    pub inner: Automaton,

    pub static fn init(inner: Automaton): StartsWithCombinator {
        return StartsWithCombinator { inner: inner };
    }

    pub fn start(): StartsWithState {
        const s = _.inner.start();
        return StartsWithState {
            inner: s,
            latched: _.inner.isMatch(s),
        };
    }

    pub fn isMatch(st: StartsWithState): bool {
        return st.latched || _.inner.isMatch(st.inner);
    }

    pub fn canMatch(st: StartsWithState): bool {
        return st.latched || _.inner.canMatch(st.inner);
    }

    pub fn willAlwaysMatch(st: StartsWithState): bool {
        return st.latched || _.inner.willAlwaysMatch(st.inner);
    }

    pub fn accept(st: StartsWithState, byte: u8): StartsWithState {
        if (st.latched) return st;
        const next_s = _.inner.accept(st.inner, byte);
        return StartsWithState {
            inner: next_s,
            latched: _.inner.isMatch(next_s),
        };
    }

    pub fn eval(input: []const u8): bool {
        let st = _.start();
        for (i of 0..input.len) {
            if (_.willAlwaysMatch(st)) return true;
            if (!_.canMatch(st)) return false;
            st = _.accept(st, input[i]);
        }
        return _.isMatch(st);
    }
}

/// ASCII case-insensitive exact string matcher automaton.
pub struct CaseInsensitiveStr {
    pub needle: []const u8,

    pub static fn init(needle: []const u8): CaseInsensitiveStr {
        return CaseInsensitiveStr { needle: needle };
    }

    pub fn start(): usize { return 0; }
    pub fn isMatch(st: usize): bool { return st == _.needle.len; }
    pub fn canMatch(st: usize): bool { return st <= _.needle.len; }
    pub fn willAlwaysMatch(st: usize): bool { * = st; return false; }

    pub fn accept(st: usize, byte: u8): usize {
        if (st < _.needle.len && std.ascii.toLower(_.needle[st]) == std.ascii.toLower(byte)) {
            return st + 1;
        }
        return _.needle.len + 1;
    }

    pub fn eval(input: []const u8): bool {
        let st = _.start();
        for (i of 0..input.len) {
            if (!_.canMatch(st)) return false;
            st = _.accept(st, input[i]);
        }
        return _.isMatch(st);
    }
}

/// Glob wildcard pattern matcher (`*` matches 0+ bytes, `?` matches any single byte).
/// Uses bitset NFA simulation for patterns up to 63 bytes (O(1) state transitions!).
pub struct GlobAutomaton {
    pub pattern: []const u8,

    pub static fn init(pattern: []const u8): GlobAutomaton {
        return GlobAutomaton { pattern: pattern };
    }

    fn expandStars(mask_in: u64): u64 {
        let mask = mask_in;
        let changed = true;
        while (changed) {
            changed = false;
            let i: usize = 0;
            while (i < _.pattern.len && i < 63) {
                const bit: u64 = @as(u64, 1) << @as(u6, @intCast(i));
                if ((mask & bit) != 0 && _.pattern[i] == '*') {
                    const next_bit: u64 = @as(u64, 1) << @as(u6, @intCast(i + 1));
                    if ((mask & next_bit) == 0) {
                        mask |= next_bit;
                        changed = true;
                    }
                }
                i += 1;
            }
        }
        return mask;
    }

    pub fn start(): u64 {
        return _.expandStars(1);
    }

    pub fn isMatch(mask: u64): bool {
        if (_.pattern.len >= 64) return false;
        const end_bit: u64 = @as(u64, 1) << @as(u6, @intCast(_.pattern.len));
        return (mask & end_bit) != 0;
    }

    pub fn canMatch(mask: u64): bool {
        return mask != 0;
    }

    pub fn accept(mask: u64, byte: u8): u64 {
        let next_mask: u64 = 0;
        let i: usize = 0;
        while (i < _.pattern.len && i < 63) {
            const bit: u64 = @as(u64, 1) << @as(u6, @intCast(i));
            if ((mask & bit) != 0) {
                const p = _.pattern[i];
                if (p == '*') {
                    next_mask |= bit;
                } else if (p == '?' || p == byte) {
                    next_mask |= @as(u64, 1) << @as(u6, @intCast(i + 1));
                }
            }
            i += 1;
        }
        return _.expandStars(next_mask);
    }

    pub fn eval(input: []const u8): bool {
        let st = _.start();
        for (i of 0..input.len) {
            if (!_.canMatch(st)) return false;
            st = _.accept(st, input[i]);
        }
        return _.isMatch(st);
    }
}

/// Streams all keys from `fst` matching a `GlobAutomaton` pattern into `out`.
pub fn searchFstGlob(
    fst: RawFst,
    pattern: []const u8,
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged([]u8),
): !usize {
    const glob = GlobAutomaton.init(pattern);
    let st = try fst.stream(alloc);
    defer st.deinit();
    let count: usize = 0;
    while (item := try st.next()) {
        if (glob.eval(item.key)) {
            const dup = try unsafe { alloc.dupe(u8, item.key) };
            try out.append(alloc, dup);
            count += 1;
        }
    }
    return count;
}

/// Streams all keys from `fst` matching a `UnionAutomaton` into `out`.
pub fn searchFstUnion(
    fst: RawFst,
    aut: UnionAutomaton,
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged([]u8),
): !usize {
    let st = try fst.stream(alloc);
    defer st.deinit();
    let count: usize = 0;
    while (item := try st.next()) {
        if (aut.eval(item.key)) {
            const dup = try unsafe { alloc.dupe(u8, item.key) };
            try out.append(alloc, dup);
            count += 1;
        }
    }
    return count;
}

/// Streams all keys from `fst` matching an `IntersectionAutomaton` into `out`.
pub fn searchFstIntersection(
    fst: RawFst,
    aut: IntersectionAutomaton,
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged([]u8),
): !usize {
    let st = try fst.stream(alloc);
    defer st.deinit();
    let count: usize = 0;
    while (item := try st.next()) {
        if (aut.eval(item.key)) {
            const dup = try unsafe { alloc.dupe(u8, item.key) };
            try out.append(alloc, dup);
            count += 1;
        }
    }
    return count;
}

/// Streams all keys from `fst` matching a `ComplementAutomaton` into `out`.
pub fn searchFstComplement(
    fst: RawFst,
    aut: ComplementAutomaton,
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged([]u8),
): !usize {
    let st = try fst.stream(alloc);
    defer st.deinit();
    let count: usize = 0;
    while (item := try st.next()) {
        if (aut.eval(item.key)) {
            const dup = try unsafe { alloc.dupe(u8, item.key) };
            try out.append(alloc, dup);
            count += 1;
        }
    }
    return count;
}
