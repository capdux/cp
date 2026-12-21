// Thompson NFA / bitset regex automaton for searching FSTs by regular expression.
// Supports literals, `.`, `[a-z]`/`[^...]` character classes, `|`, `*`, `+`, `?`, `(...)`,
// and `\d`, `\w`, `\s`, `\D`, `\W`, `\S` escapes for patterns up to 63 NFA states.
const std = @import("std");
import { RawFst } from "./raw_fst.cp";

pub const MAX_REGEX_STATES: usize = 63;

pub error RegexError {
    SyntaxError,
    UnmatchedParen,
    UnclosedClass,
    EmptyAlternation,
    TooComplex,
    InvalidQuantifier,
}

/// 256-bit byte class bitmap for fast O(1) character-class membership tests.
pub struct ByteClass {
    pub bits: [4]u64,

    pub static fn empty(): ByteClass {
        return ByteClass { bits: [ 0, 0, 0, 0 ] };
    }

    pub static fn any(): ByteClass {
        return ByteClass { bits: [ 0xFFFFFFFFFFFFFFFF, 0xFFFFFFFFFFFFFFFF, 0xFFFFFFFFFFFFFFFF, 0xFFFFFFFFFFFFFFFF ] };
    }

    pub static fn single(b: u8): ByteClass {
        let c = ByteClass.empty();
        c.addByte(b);
        return c;
    }

    pub fn addByte(*_, b: u8) {
        const word_idx: usize = @as(usize, b) >> 6;
        const bit: u6 = @intCast(b & 63);
        _.bits[word_idx] |= (@as(u64, 1) << bit);
    }

    pub fn addRange(*_, lo: u8, hi: u8) {
        if (lo > hi) return;
        let b: usize = @as(usize, lo);
        const end: usize = @as(usize, hi);
        while (b <= end) {
            _.addByte(@intCast(b));
            b += 1;
        }
    }

    pub fn negate(*_) {
        for (i of 0..4) {
            _.bits[i] = ~_.bits[i];
        }
    }

    pub fn matches(b: u8): bool {
        const word_idx: usize = @as(usize, b) >> 6;
        const bit: u6 = @intCast(b & 63);
        return (_.bits[word_idx] & (@as(u64, 1) << bit)) != 0;
    }

    pub static fn digits(): ByteClass {
        let c = ByteClass.empty();
        c.addRange('0', '9');
        return c;
    }

    pub static fn word(): ByteClass {
        let c = ByteClass.empty();
        c.addRange('0', '9');
        c.addRange('A', 'Z');
        c.addRange('a', 'z');
        c.addByte('_');
        return c;
    }

    pub static fn space(): ByteClass {
        let c = ByteClass.empty();
        c.addByte(' ');
        c.addByte('\t');
        c.addByte('\n');
        c.addByte('\r');
        return c;
    }
}

pub enum NfaNodeKind {
    Match,
    Split,
    ByteSet,
}

struct NfaNode {
    kind: NfaNodeKind,
    class: ByteClass,
    out1: u8,
    out2: u8,
}

struct Frag {
    start: u8,
    end: u8,
}

struct RegexCompiler {
    pattern: []const u8,
    pos: usize,
    nodes: [64]NfaNode,
    count: usize,

    fn allocNode(*_, node: NfaNode): RegexError!u8 {
        if (_.count >= MAX_REGEX_STATES) return RegexError.TooComplex;
        const idx: u8 = @intCast(_.count);
        _.nodes[_.count] = node;
        _.count += 1;
        return idx;
    }

    fn peek(): u8? {
        if (_.pos >= _.pattern.len) return null;
        return _.pattern[_.pos];
    }

    fn nextByte(*_): u8? {
        if (_.pos >= _.pattern.len) return null;
        const b = _.pattern[_.pos];
        _.pos += 1;
        return b;
    }

    fn parseEscape(*_): RegexError!ByteClass {
        const ch = _.nextByte() orelse return RegexError.SyntaxError;
        if (ch == 'd') return ByteClass.digits();
        if (ch == 'D') {
            let c = ByteClass.digits();
            c.negate();
            return c;
        }
        if (ch == 'w') return ByteClass.word();
        if (ch == 'W') {
            let c = ByteClass.word();
            c.negate();
            return c;
        }
        if (ch == 's') return ByteClass.space();
        if (ch == 'S') {
            let c = ByteClass.space();
            c.negate();
            return c;
        }
        if (ch == 'n') return ByteClass.single('\n');
        if (ch == 'r') return ByteClass.single('\r');
        if (ch == 't') return ByteClass.single('\t');
        return ByteClass.single(ch);
    }

    fn parseClass(*_): RegexError!ByteClass {
        let neg = false;
        if (_.peek() == '^') {
            neg = true;
            _.pos += 1;
        }
        let cls = ByteClass.empty();
        let first = true;
        while (true) {
            const ch = _.nextByte() orelse return RegexError.UnclosedClass;
            if (ch == ']' && !first) break;
            first = false;
            let lo = ch;
            if (ch == '\\') {
                const esc = _.nextByte() orelse return RegexError.UnclosedClass;
                lo = esc;
            }
            if (_.peek() == '-' && _.pos + 1 < _.pattern.len && _.pattern[_.pos + 1] != ']') {
                _.pos += 1;
                let hi = _.nextByte() orelse return RegexError.UnclosedClass;
                if (hi == '\\') {
                    hi = _.nextByte() orelse return RegexError.UnclosedClass;
                }
                cls.addRange(lo, hi);
            } else {
                cls.addByte(lo);
            }
        }
        if (neg) cls.negate();
        return cls;
    }

    fn parseAtom(*_): RegexError!Frag {
        const ch = _.nextByte() orelse return RegexError.SyntaxError;
        if (ch == '(') {
            const inner = try _.parseAlt();
            const close = _.nextByte() orelse return RegexError.UnmatchedParen;
            if (close != ')') return RegexError.UnmatchedParen;
            return inner;
        }
        if (ch == '[') {
            const cls = try _.parseClass();
            const end_id = try _.allocNode(NfaNode {
                kind: .Split,
                class: ByteClass.empty(),
                out1: 255,
                out2: 255,
            });
            const s_id = try _.allocNode(NfaNode {
                kind: .ByteSet,
                class: cls,
                out1: end_id,
                out2: 255,
            });
            return Frag { start: s_id, end: end_id };
        }
        if (ch == '.') {
            const end_id = try _.allocNode(NfaNode {
                kind: .Split,
                class: ByteClass.empty(),
                out1: 255,
                out2: 255,
            });
            const s_id = try _.allocNode(NfaNode {
                kind: .ByteSet,
                class: ByteClass.any(),
                out1: end_id,
                out2: 255,
            });
            return Frag { start: s_id, end: end_id };
        }
        if (ch == '\\') {
            const cls = try _.parseEscape();
            const end_id = try _.allocNode(NfaNode {
                kind: .Split,
                class: ByteClass.empty(),
                out1: 255,
                out2: 255,
            });
            const s_id = try _.allocNode(NfaNode {
                kind: .ByteSet,
                class: cls,
                out1: end_id,
                out2: 255,
            });
            return Frag { start: s_id, end: end_id };
        }
        if (ch == '*' || ch == '+' || ch == '?' || ch == '|' || ch == ')') {
            return RegexError.InvalidQuantifier;
        }
        const end_id = try _.allocNode(NfaNode {
            kind: .Split,
            class: ByteClass.empty(),
            out1: 255,
            out2: 255,
        });
        const s_id = try _.allocNode(NfaNode {
            kind: .ByteSet,
            class: ByteClass.single(ch),
            out1: end_id,
            out2: 255,
        });
        return Frag { start: s_id, end: end_id };
    }

    fn parseQuantified(*_): RegexError!Frag {
        let frag = try _.parseAtom();
        while (p := _.peek()) {
            if (p == '*') {
                _.pos += 1;
                const end_id = try _.allocNode(NfaNode {
                    kind: .Split,
                    class: ByteClass.empty(),
                    out1: 255,
                    out2: 255,
                });
                const split_id = try _.allocNode(NfaNode {
                    kind: .Split,
                    class: ByteClass.empty(),
                    out1: frag.start,
                    out2: end_id,
                });
                _.nodes[@as(usize, frag.end)].out1 = split_id;
                frag = Frag { start: split_id, end: end_id };
            } else if (p == '+') {
                _.pos += 1;
                const end_id = try _.allocNode(NfaNode {
                    kind: .Split,
                    class: ByteClass.empty(),
                    out1: 255,
                    out2: 255,
                });
                const loop_id = try _.allocNode(NfaNode {
                    kind: .Split,
                    class: ByteClass.empty(),
                    out1: frag.start,
                    out2: end_id,
                });
                _.nodes[@as(usize, frag.end)].out1 = loop_id;
                frag = Frag { start: frag.start, end: end_id };
            } else if (p == '?') {
                _.pos += 1;
                const end_id = try _.allocNode(NfaNode {
                    kind: .Split,
                    class: ByteClass.empty(),
                    out1: 255,
                    out2: 255,
                });
                const split_id = try _.allocNode(NfaNode {
                    kind: .Split,
                    class: ByteClass.empty(),
                    out1: frag.start,
                    out2: end_id,
                });
                _.nodes[@as(usize, frag.end)].out1 = end_id;
                frag = Frag { start: split_id, end: end_id };
            } else {
                break;
            }
        }
        return frag;
    }

    fn parseConcat(*_): RegexError!Frag {
        let has_any = false;
        let cur = Frag { start: 0, end: 0 };
        while (p := _.peek()) {
            if (p == '|' || p == ')') break;
            const part = try _.parseQuantified();
            if (!has_any) {
                cur = part;
                has_any = true;
            } else {
                _.nodes[@as(usize, cur.end)].out1 = part.start;
                cur.end = part.end;
            }
        }
        if (!has_any) {
            const eps = try _.allocNode(NfaNode {
                kind: .Split,
                class: ByteClass.empty(),
                out1: 255,
                out2: 255,
            });
            return Frag { start: eps, end: eps };
        }
        return cur;
    }

    fn parseAlt(*_): RegexError!Frag {
        let left = try _.parseConcat();
        while (_.peek() == '|') {
            _.pos += 1;
            const right = try _.parseConcat();
            const end_id = try _.allocNode(NfaNode {
                kind: .Split,
                class: ByteClass.empty(),
                out1: 255,
                out2: 255,
            });
            const split_id = try _.allocNode(NfaNode {
                kind: .Split,
                class: ByteClass.empty(),
                out1: left.start,
                out2: right.start,
            });
            _.nodes[@as(usize, left.end)].out1 = end_id;
            _.nodes[@as(usize, right.end)].out1 = end_id;
            left = Frag { start: split_id, end: end_id };
        }
        return left;
    }
}

/// Bitset-simulated Thompson NFA regular expression automaton for FST searching.
/// Zero heap allocations required for compiling or executing patterns up to 63 NFA states!
pub struct RegexAutomaton {
    nodes: [64]NfaNode,
    node_count: usize,
    start_node: u8,
    match_node: u8,

    /// Compiles a regular expression pattern into a `RegexAutomaton`.
    pub static fn compile(pattern: []const u8): RegexError!RegexAutomaton {
        let comp = RegexCompiler {
            pattern: pattern,
            pos: 0,
            nodes: undefined,
            count: 0,
        };
        const frag = try comp.parseAlt();
        if (comp.pos != pattern.len) return RegexError.UnmatchedParen;
        const m_id = try comp.allocNode(NfaNode {
            kind: .Match,
            class: ByteClass.empty(),
            out1: 255,
            out2: 255,
        });
        comp.nodes[@as(usize, frag.end)].out1 = m_id;
        return RegexAutomaton {
            nodes: comp.nodes,
            node_count: comp.count,
            start_node: frag.start,
            match_node: m_id,
        };
    }

    fn epsilonClosure(mask_in: u64): u64 {
        let mask = mask_in;
        let changed = true;
        while (changed) {
            changed = false;
            for (i of 0.._.node_count) {
                const bit: u64 = @as(u64, 1) << @as(u6, @intCast(i));
                if ((mask & bit) != 0 && _.nodes[i].kind == .Split) {
                    const o1 = _.nodes[i].out1;
                    if (o1 != 255) {
                        const b1: u64 = @as(u64, 1) << @as(u6, @intCast(o1));
                        if ((mask & b1) == 0) {
                            mask |= b1;
                            changed = true;
                        }
                    }
                    const o2 = _.nodes[i].out2;
                    if (o2 != 255) {
                        const b2: u64 = @as(u64, 1) << @as(u6, @intCast(o2));
                        if ((mask & b2) == 0) {
                            mask |= b2;
                            changed = true;
                        }
                    }
                }
            }
        }
        return mask;
    }

    pub fn start(): u64 {
        return _.epsilonClosure(@as(u64, 1) << @as(u6, @intCast(_.start_node)));
    }

    pub fn isMatch(mask: u64): bool {
        const mbit: u64 = @as(u64, 1) << @as(u6, @intCast(_.match_node));
        return (mask & mbit) != 0;
    }

    pub fn canMatch(mask: u64): bool {
        return mask != 0;
    }

    pub fn accept(mask: u64, byte: u8): u64 {
        let next_mask: u64 = 0;
        for (i of 0.._.node_count) {
            const bit: u64 = @as(u64, 1) << @as(u6, @intCast(i));
            if ((mask & bit) != 0 && _.nodes[i].kind == .ByteSet) {
                if (_.nodes[i].class.matches(byte)) {
                    const o1 = _.nodes[i].out1;
                    if (o1 != 255) {
                        next_mask |= @as(u64, 1) << @as(u6, @intCast(o1));
                    }
                }
            }
        }
        return _.epsilonClosure(next_mask);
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

/// Searches `fst` using a compiled `RegexAutomaton`, collecting matching keys into `out`.
pub fn searchFstRegex(
    fst: RawFst,
    re: *const RegexAutomaton,
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged([]u8),
): !usize {
    let st = try fst.stream(alloc);
    defer st.deinit();
    let count: usize = 0;
    while (item := try st.next()) {
        if (re.eval(item.key)) {
            const dup = try unsafe { alloc.dupe(u8, item.key) };
            try out.append(alloc, dup);
            count += 1;
        }
    }
    return count;
}
