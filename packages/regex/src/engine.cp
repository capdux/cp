// Source: crates.io/regex (https://github.com/rust-lang/regex)
// Core Thompson NFA / PikeVM regex compiler, execution engine, and `escape` utility.
// Linear-time O(N*M) execution immune to catastrophic backtracking (ReDoS).

import { RegexError, RegexResult, strEquals, writeByteToBuf, writeBytesToBuf } from "./error.cp";
import { findByte } from "./find_byte.cp";

const FEATURE_UNICODE: bool = true;
const FEATURE_PERF: bool = true;

/// Maximum number of NFA bytecode instructions in a single compiled program.
pub const MAX_INSTS: usize = 1024;
/// Maximum number of distinct 256-bit character classes per compiled program.
pub const MAX_CLASSES: usize = 64;
/// Maximum number of capture groups (including implicit group 0).
pub const MAX_CAPTURES: usize = 32;
/// Maximum number of capture slots (`2 * MAX_CAPTURES`).
pub const MAX_SLOTS: usize = 64;
/// Maximum number of patterns in a `RegexSet`.
pub const MAX_SET_PATTERNS: usize = 64;
/// Sentinel value representing an unmatched capture slot offset.
pub const NO_SLOT: usize = ~(0 as usize);

/// Default compiled NFA size limit in bytes (10 MiB, matching Rust `regex`).
pub const DEFAULT_SIZE_LIMIT: usize = 10 * (1 << 20);
/// Default hybrid DFA cache capacity in bytes (2 MiB, matching Rust `regex`).
pub const DEFAULT_DFA_SIZE_LIMIT: usize = 2 * (1 << 20);
/// Default AST nesting depth limit (250, matching Rust `regex-syntax`).
pub const DEFAULT_NEST_LIMIT: u32 = 250;

/// NFA opcode constants.
pub const OP_MATCH: u8 = 0;
pub const OP_BYTE: u8 = 1;
pub const OP_BYTE_CI: u8 = 2;
pub const OP_ANY: u8 = 3;
pub const OP_ANY_EXCEPT: u8 = 4;
pub const OP_CLASS: u8 = 5;
pub const OP_SPLIT: u8 = 6;
pub const OP_JMP: u8 = 7;
pub const OP_SAVE: u8 = 8;
pub const OP_ANCHOR_START_TEXT: u8 = 9;
pub const OP_ANCHOR_END_TEXT: u8 = 10;
pub const OP_ANCHOR_START_LINE: u8 = 11;
pub const OP_ANCHOR_END_LINE: u8 = 12;
pub const OP_ANCHOR_START_LINE_CRLF: u8 = 13;
pub const OP_ANCHOR_END_LINE_CRLF: u8 = 14;
pub const OP_WORD_BOUND: u8 = 15;
pub const OP_NOT_WORD_BOUND: u8 = 16;

/// Match semantics mirroring `regex_automata::MatchKind`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum MatchKind {
    /// Report all matching patterns (used by `RegexSet`).
    All,
    /// Report leftmost-first match (Perl/Rust `Regex` semantics).
    LeftmostFirst,
}

/// Capture group recording mode mirroring `regex_automata::nfa::thompson::WhichCaptures`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum WhichCaptures {
    /// Record all explicit and implicit capture groups.
    All,
    /// Record only the implicit group 0 (overall match bounds).
    Implicit,
    /// Do not record any capture slots (used by `RegexSet`).
    None,
}

/// Syntax configuration options mirroring `regex_automata::util::syntax::Config`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct SyntaxConfig {
    pub case_insensitive: bool,
    pub multi_line: bool,
    pub dot_matches_new_line: bool,
    pub crlf: bool,
    pub line_terminator: u8,
    pub swap_greed: bool,
    pub ignore_whitespace: bool,
    pub unicode: bool,
    pub utf8: bool,
    pub octal: bool,
    pub nest_limit: u32,

    /// Returns the default syntax configuration matching Rust `regex`.
    pub static fn defaultConfig(): SyntaxConfig {
        return SyntaxConfig {
            case_insensitive: false,
            multi_line: false,
            dot_matches_new_line: false,
            crlf: false,
            line_terminator: '\n',
            swap_greed: false,
            ignore_whitespace: false,
            unicode: true,
            utf8: true,
            octal: false,
            nest_limit: DEFAULT_NEST_LIMIT,
        };
    }
}

/// Meta engine configuration mirroring `regex_automata::meta::Config`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct MetaConfig {
    pub match_kind: MatchKind,
    pub utf8_empty: bool,
    pub nfa_size_limit: usize,
    pub hybrid_cache_capacity: usize,
    pub line_terminator: u8,
    pub which_captures: WhichCaptures,

    /// Returns the default meta configuration matching Rust `regex`.
    pub static fn defaultConfig(): MetaConfig {
        return MetaConfig {
            match_kind: MatchKind.LeftmostFirst,
            utf8_empty: true,
            nfa_size_limit: DEFAULT_SIZE_LIMIT,
            hybrid_cache_capacity: DEFAULT_DFA_SIZE_LIMIT,
            line_terminator: '\n',
            which_captures: WhichCaptures.All,
        };
    }
}

/// Half-open byte span `[start, end)` within a haystack.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Span {
    /// Inclusive starting byte offset.
    pub start: usize,
    /// Exclusive ending byte offset.
    pub end: usize,

    /// Creates a new `Span`.
    pub static fn new(start: usize, end: usize): Span {
        return Span { start: start, end: end };
    }

    /// Returns the length of this span in bytes.
    pub fn len(): usize {
        if (_.end <= _.start) {
            return 0;
        }
        return _.end - _.start;
    }

    /// Returns `true` if `start == end`.
    pub fn isEmpty(): bool {
        return _.start >= _.end;
    }
}

/// Single NFA bytecode instruction.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct Inst {
    pub op: u8,
    pub arg1: usize,
    pub arg2: usize,
}

/// 256-bit byte character class bitset.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct ByteClass {
    pub bits: [4]u64,

    /// Returns an empty character class matching no bytes.
    pub static fn empty(): ByteClass {
        return ByteClass { bits: [0; 4] };
    }

    /// Inserts a single byte `b` into this character class.
    pub fn set(*_, b: u8) {
        let idx: usize = (b >> 6) as usize;
        let shift: u6 = (b & 63) as u6;
        _.bits[idx] = _.bits[idx] | ((1 as u64) << shift);
    }

    /// Tests whether byte `b` is a member of this character class.
    pub fn contains(b: u8): bool {
        let idx: usize = (b >> 6) as usize;
        let shift: u6 = (b & 63) as u6;
        return (_.bits[idx] & ((1 as u64) << shift)) != 0;
    }

    /// Inserts all bytes in the inclusive range `[lo, hi]`.
    pub fn setRange(*_, lo: u8, hi: u8) {
        let cur: usize = lo as usize;
        let end: usize = hi as usize;
        while (cur <= end) {
            _.set(cur as u8);
            cur = cur + 1;
        }
    }

    /// Inverts all 256 bits in place.
    pub fn invert(*_) {
        _.bits[0] = ~_.bits[0];
        _.bits[1] = ~_.bits[1];
        _.bits[2] = ~_.bits[2];
        _.bits[3] = ~_.bits[3];
    }

    /// Merges another `ByteClass` into this one via bitwise OR.
    pub fn unionWith(*_, other: ByteClass) {
        _.bits[0] = _.bits[0] | other.bits[0];
        _.bits[1] = _.bits[1] | other.bits[1];
        _.bits[2] = _.bits[2] | other.bits[2];
        _.bits[3] = _.bits[3] | other.bits[3];
    }
}

/// Metadata entry for a single capture group name.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct GroupNameEntry {
    pub has_name: bool,
    pub name: string,
}

/// Fixed-capacity capture slot table holding `[start, end)` offsets for up to `MAX_CAPTURES` groups.
@[Clone, PartialEq, Eq, Debug]
pub struct SlotTable {
    pub slots: [64]usize,
    pub group_len: usize,
    pub matched: bool,

    /// Creates an empty unmatched `SlotTable` for `group_len` capture groups.
    pub static fn empty(group_len: usize): SlotTable {
        let g: usize = group_len;
        if (g > MAX_CAPTURES) {
            g = MAX_CAPTURES;
        }
        return SlotTable {
            slots: [NO_SLOT; 64],
            group_len: g,
            matched: false,
        };
    }

    /// Resets all slots to `NO_SLOT` and marks the table unmatched.
    pub fn clear(*_) {
        let i: usize = 0;
        let lim: usize = _.group_len * 2;
        if (lim > MAX_SLOTS) {
            lim = MAX_SLOTS;
        }
        while (i < lim) {
            _.slots[i] = NO_SLOT;
            i = i + 1;
        }
        _.matched = false;
    }

    /// Returns the `[start, end)` span of capture group `i`, or `null` if unmatched/out of range.
    pub fn getSpan(i: usize): Span? {
        if (!_.matched || i >= _.group_len) {
            return null;
        }
        let s: usize = _.slots[i * 2];
        let e: usize = _.slots[i * 2 + 1];
        if (s == NO_SLOT || e == NO_SLOT) {
            return null;
        }
        return Span.new(s, e);
    }
}

/// Compiled Thompson NFA program ready for thread-safe immutable execution.
@[Clone, Debug]
pub struct CompiledProgram {
    pub pattern: string,
    pub insts: [1024]Inst,
    pub inst_len: usize,
    pub classes: [64]ByteClass,
    pub class_len: usize,
    pub group_len: usize,
    pub group_names: [32]GroupNameEntry,
    pub has_optional_group: bool,
    pub utf8_empty: bool,
    pub line_terminator: u8,
    pub prefix_byte: u8,
    pub has_prefix_byte: bool,
    pub is_anchored_start: bool,

    /// Returns an empty dummy compiled program (matches empty string).
    pub static fn emptyProgram(): CompiledProgram {
        let empty_inst = Inst { op: OP_MATCH, arg1: 0, arg2: 0 };
        let empty_name = GroupNameEntry { has_name: false, name: "" };
        return CompiledProgram {
            pattern: "",
            insts: [empty_inst; 1024],
            inst_len: 1,
            classes: [ByteClass.empty(); 64],
            class_len: 0,
            group_len: 1,
            group_names: [empty_name; 32],
            has_optional_group: false,
            utf8_empty: true,
            line_terminator: '\n',
            prefix_byte: 0,
            has_prefix_byte: false,
            is_anchored_start: false,
        };
    }

    /// Looks up a named capture group index by `name`, returning `null` if not found.
    pub fn findGroupByName(name: string): usize? {
        let i: usize = 1;
        while (i < _.group_len) {
            if (_.group_names[i].has_name && strEquals(_.group_names[i].name, name)) {
                return i;
            }
            i = i + 1;
        }
        return null;
    }

    /// Returns the static number of participating capture groups if all groups always match.
    pub fn staticCapturesLen(): usize? {
        if (_.has_optional_group) {
            return null;
        }
        return _.group_len;
    }
}

/// Returns `true` if `b` is a regex syntax meta character that must be escaped by [`escape`].
///
/// Matches `regex_syntax::is_meta_character`:
/// `\ . + * ? ( ) | [ ] { } ^ $ # & - ~`
pub fn isMetaCharacter(b: u8): bool {
    return b == '\\' || b == '.' || b == '+' || b == '*' || b == '?' ||
           b == '(' || b == ')' || b == '|' || b == '[' || b == ']' ||
           b == '{' || b == '}' || b == '^' || b == '$' || b == '#' ||
           b == '&' || b == '-' || b == '~';
}

/// Escapes all regular expression meta characters in `pattern` into `buf`.
///
/// The written slice in `buf[0..written]` will match `pattern` literally
/// when compiled as a regular expression.
pub fn escapeInto(pattern: string, buf: []u8): usize {
    let pos: usize = 0;
    let i: usize = 0;
    while (i < pattern.len) {
        let b: u8 = pattern[i];
        if (isMetaCharacter(b)) {
            pos = writeByteToBuf(buf, pos, '\\');
        }
        pos = writeByteToBuf(buf, pos, b);
        i = i + 1;
    }
    return pos;
}

/// Escapes all regular expression meta characters in `pattern`, returning the
/// required output length in bytes.
pub fn escapedLen(pattern: string): usize {
    let n: usize = 0;
    let i: usize = 0;
    while (i < pattern.len) {
        if (isMetaCharacter(pattern[i])) {
            n = n + 2;
        } else {
            n = n + 1;
        }
        i = i + 1;
    }
    return n;
}

/// Escapes all regular expression meta characters in `pattern` into a newly
/// allocated string slice via `allocator`.
///
/// Mirrors `regex::escape(pattern: &str) -> String`.
pub fn escape(pattern: string, out_buf: []u8): string {
    let n: usize = escapeInto(pattern, out_buf);
    return out_buf[0..n];
}

/// Converts an ASCII uppercase byte to lowercase; leaves other bytes unchanged.
pub fn toLowerAscii(b: u8): u8 {
    if (b >= 'A' && b <= 'Z') {
        return b + 32;
    }
    return b;
}

/// Converts an ASCII lowercase byte to uppercase; leaves other bytes unchanged.
pub fn toUpperAscii(b: u8): u8 {
    if (b >= 'a' && b <= 'z') {
        return b - 32;
    }
    return b;
}

/// Returns `true` if `b` is an ASCII word byte (`[A-Za-z0-9_]`).
pub fn isWordByte(b: u8): bool {
    return (b >= 'a' && b <= 'z') ||
           (b >= 'A' && b <= 'Z') ||
           (b >= '0' && b <= '9') ||
           b == '_';
}

/// Returns `true` if `b` is an ASCII whitespace byte.
pub fn isAsciiSpace(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\n' || b == '\r' || b == 0x0B || b == 0x0C;
}

/// Decodes a single hexadecimal ASCII character to `0..15`, or `null` if invalid.
pub fn hexDigit(b: u8): u8? {
    if (b >= '0' && b <= '9') return b - '0';
    if (b >= 'a' && b <= 'f') return b - 'a' + 10;
    if (b >= 'A' && b <= 'F') return b - 'A' + 10;
    return null;
}

/// Returns the byte length (1..4) of the UTF-8 scalar value starting at `haystack[pos]`.
@cfg(FEATURE_UNICODE)
pub fn nextUtf8CharLen(haystack: []const u8, pos: usize): usize {
    if (pos >= haystack.len) {
        return 0;
    }
    let b: u8 = haystack[pos];
    if (b < 0x80) return 1;
    if ((b & 0xE0) == 0xC0) {
        if (pos + 2 <= haystack.len) return 2;
        return haystack.len - pos;
    }
    if ((b & 0xF0) == 0xE0) {
        if (pos + 3 <= haystack.len) return 3;
        return haystack.len - pos;
    }
    if ((b & 0xF8) == 0xF0) {
        if (pos + 4 <= haystack.len) return 4;
        return haystack.len - pos;
    }
    return 1;
}

/// Returns `true` if `pos` lies on a valid UTF-8 character boundary in `haystack`.
@cfg(FEATURE_UNICODE)
pub fn isUtf8CharBoundary(haystack: []const u8, pos: usize): bool {
    if (pos == 0 || pos == haystack.len) {
        return true;
    }
    if (pos > haystack.len) {
        return false;
    }
    return (haystack[pos] & 0xC0) != 0x80;
}

// ============================================================================
// Internal Regex Parser & NFA Compiler
// ============================================================================

struct CompileState {
    pat: string,
    pos: usize,
    cfg: SyntaxConfig,
    meta: MetaConfig,
    prog: CompiledProgram,
    depth: u32,
    has_err: bool,
    err: RegexError,

    fn fail(*_, err: RegexError) {
        if (!_.has_err) {
            _.has_err = true;
            _.err = err;
        }
    }

    fn emit(*_, op: u8, arg1: usize, arg2: usize): usize {
        let est_bytes: usize = (_.prog.inst_len + 1) * 24 + _.prog.class_len * 32;
        if (_.meta.nfa_size_limit > 0 && est_bytes > _.meta.nfa_size_limit) {
            _.fail(RegexError.compiledTooBig(_.meta.nfa_size_limit));
            return 0;
        }
        if (_.prog.inst_len >= MAX_INSTS) {
            _.fail(RegexError.compiledTooBig(MAX_INSTS * 24));
            return 0;
        }
        let idx: usize = _.prog.inst_len;
        _.prog.insts[idx] = Inst { op: op, arg1: arg1, arg2: arg2 };
        _.prog.inst_len = idx + 1;
        return idx;
    }

    fn addClass(*_, cls: ByteClass): usize {
        if (_.prog.class_len >= MAX_CLASSES) {
            _.fail(RegexError.compiledTooBig(MAX_CLASSES * 32));
            return 0;
        }
        let idx: usize = _.prog.class_len;
        _.prog.classes[idx] = cls;
        _.prog.class_len = idx + 1;
        return idx;
    }

    fn skipIgnorable(*_) {
        if (!_.cfg.ignore_whitespace) {
            return;
        }
        while (_.pos < _.pat.len) {
            let b: u8 = _.pat[_.pos];
            if (isAsciiSpace(b)) {
                _.pos = _.pos + 1;
            } else if (b == '#') {
                while (_.pos < _.pat.len && _.pat[_.pos] != '\n') {
                    _.pos = _.pos + 1;
                }
            } else {
                break;
            }
        }
    }

    fn parseAlternation(*_) {
        let first_start: usize = _.prog.inst_len;
        _.parseConcat();
        if (_.has_err) return;

        _.skipIgnorable();
        if (_.pos >= _.pat.len || _.pat[_.pos] != '|') {
            return;
        }

        // Rewrite branches using split/jmp chain
        let saved_len: usize = _.prog.inst_len;
        // Shift first branch down by 1 to insert OP_SPLIT at first_start
        if (saved_len >= MAX_INSTS) {
            _.fail(RegexError.compiledTooBig(MAX_INSTS * 24));
            return;
        }
        let k: usize = saved_len;
        while (k > first_start) {
            let inst = _.prog.insts[k - 1];
            if (inst.op == OP_SPLIT) {
                if (inst.arg1 >= first_start) inst.arg1 = inst.arg1 + 1;
                if (inst.arg2 >= first_start) inst.arg2 = inst.arg2 + 1;
            } else if (inst.op == OP_JMP) {
                if (inst.arg1 >= first_start) inst.arg1 = inst.arg1 + 1;
            }
            _.prog.insts[k] = inst;
            k = k - 1;
        }
        _.prog.inst_len = saved_len + 1;
        let jmp_idx: usize = _.emit(OP_JMP, 0, 0);
        if (_.has_err) return;

        _.pos = _.pos + 1; // consume '|'
        let rhs_start: usize = _.prog.inst_len;
        _.prog.insts[first_start] = Inst { op: OP_SPLIT, arg1: first_start + 1, arg2: rhs_start };
        _.prog.has_optional_group = true;
        _.parseAlternation();
        if (_.has_err) return;
        _.prog.insts[jmp_idx].arg1 = _.prog.inst_len;
    }

    fn parseConcat(*_) {
        while (!_.has_err) {
            _.skipIgnorable();
            if (_.pos >= _.pat.len) {
                break;
            }
            let b: u8 = _.pat[_.pos];
            if (b == ')' || b == '|') {
                break;
            }
            _.parseQuantified();
        }
    }

    fn parseQuantified(*_) {
        let atom_start: usize = _.prog.inst_len;
        _.parseAtom();
        if (_.has_err) return;
        let atom_end: usize = _.prog.inst_len;

        _.skipIgnorable();
        if (_.pos >= _.pat.len) {
            return;
        }
        let q: u8 = _.pat[_.pos];
        if (q != '*' && q != '+' && q != '?' && q != '{') {
            return;
        }

        if (atom_start == atom_end) {
            _.fail(RegexError.syntax("repetition quantifier expects a valid decimal or atom"));
            return;
        }

        let min_rep: usize = 0;
        let max_rep: usize = 0;
        let unbounded: bool = false;

        if (q == '*') {
            _.pos = _.pos + 1;
            min_rep = 0;
            unbounded = true;
        } else if (q == '+') {
            _.pos = _.pos + 1;
            min_rep = 1;
            unbounded = true;
        } else if (q == '?') {
            _.pos = _.pos + 1;
            min_rep = 0;
            max_rep = 1;
            unbounded = false;
        } else {
            // Parse {m}, {m,}, {m,n}
            let save_pos: usize = _.pos;
            _.pos = _.pos + 1;
            let m_val = _.parseDecimal();
            if (mv := m_val) {
                min_rep = mv;
                if (_.pos < _.pat.len && _.pat[_.pos] == '}') {
                    _.pos = _.pos + 1;
                    max_rep = min_rep;
                    unbounded = false;
                } else if (_.pos < _.pat.len && _.pat[_.pos] == ',') {
                    _.pos = _.pos + 1;
                    if (_.pos < _.pat.len && _.pat[_.pos] == '}') {
                        _.pos = _.pos + 1;
                        unbounded = true;
                    } else {
                        let n_val = _.parseDecimal();
                        if (nv := n_val) {
                            if (_.pos < _.pat.len && _.pat[_.pos] == '}') {
                                _.pos = _.pos + 1;
                                if (nv < min_rep) {
                                    _.fail(RegexError.syntax("invalid repetition count range, the start must be <= the end"));
                                    return;
                                }
                                max_rep = nv;
                                unbounded = false;
                            } else {
                                _.pos = save_pos;
                                return;
                            }
                        } else {
                            _.pos = save_pos;
                            return;
                        }
                    }
                } else {
                    _.pos = save_pos;
                    return;
                }
            } else {
                _.pos = save_pos;
                return;
            }
        }

        // Check lazy modifier '?'
        let lazy: bool = _.cfg.swap_greed;
        if (_.pos < _.pat.len && _.pat[_.pos] == '?') {
            _.pos = _.pos + 1;
            lazy = !lazy;
        }

        if (min_rep == 0) {
            _.prog.has_optional_group = true;
        }

        _.applyQuantifier(atom_start, atom_end, min_rep, max_rep, unbounded, lazy);
    }

    fn parseDecimal(*_): usize? {
        let start: usize = _.pos;
        let val: usize = 0;
        while (_.pos < _.pat.len && _.pat[_.pos] >= '0' && _.pat[_.pos] <= '9') {
            let d: usize = (_.pat[_.pos] - '0') as usize;
            val = val * 10 + d;
            _.pos = _.pos + 1;
        }
        if (_.pos == start) {
            return null;
        }
        return val;
    }

    fn cloneRange(*_, src_start: usize, src_end: usize): usize {
        let dst_start: usize = _.prog.inst_len;
        let len: usize = src_end - src_start;
        let i: usize = 0;
        while (i < len) {
            let inst = _.prog.insts[src_start + i];
            if (inst.op == OP_SPLIT) {
                if (inst.arg1 >= src_start && inst.arg1 <= src_end) {
                    inst.arg1 = dst_start + (inst.arg1 - src_start);
                }
                if (inst.arg2 >= src_start && inst.arg2 <= src_end) {
                    inst.arg2 = dst_start + (inst.arg2 - src_start);
                }
            } else if (inst.op == OP_JMP) {
                if (inst.arg1 >= src_start && inst.arg1 <= src_end) {
                    inst.arg1 = dst_start + (inst.arg1 - src_start);
                }
            }
            * = _.emit(inst.op, inst.arg1, inst.arg2);
            if (_.has_err) return dst_start;
            i = i + 1;
        }
        return dst_start;
    }

    fn applyQuantifier(*_, atom_start: usize, atom_end: usize, min_rep: usize, max_rep: usize, unbounded: bool, lazy: bool) {
        // Fast paths for *, +, ?
        if (min_rep == 0 && unbounded) {
            // a* => L0: split(L1, L2); L1: a; jmp(L0); L2:
            if (_.prog.inst_len + 2 >= MAX_INSTS) {
                _.fail(RegexError.compiledTooBig(MAX_INSTS * 24));
                return;
            }
            let k: usize = _.prog.inst_len;
            while (k > atom_start) {
                let inst = _.prog.insts[k - 1];
                if (inst.op == OP_SPLIT) {
                    if (inst.arg1 >= atom_start) inst.arg1 = inst.arg1 + 1;
                    if (inst.arg2 >= atom_start) inst.arg2 = inst.arg2 + 1;
                } else if (inst.op == OP_JMP) {
                    if (inst.arg1 >= atom_start) inst.arg1 = inst.arg1 + 1;
                }
                _.prog.insts[k] = inst;
                k = k - 1;
            }
            _.prog.inst_len = _.prog.inst_len + 1;
            * = _.emit(OP_JMP, atom_start, 0);
            let after: usize = _.prog.inst_len;
            if (lazy) {
                _.prog.insts[atom_start] = Inst { op: OP_SPLIT, arg1: after, arg2: atom_start + 1 };
            } else {
                _.prog.insts[atom_start] = Inst { op: OP_SPLIT, arg1: atom_start + 1, arg2: after };
            }
            return;
        }

        if (min_rep == 1 && unbounded) {
            // a+ => L0: a; split(L0, L1); L1:
            let after: usize = _.prog.inst_len + 1;
            if (lazy) {
                * = _.emit(OP_SPLIT, after, atom_start);
            } else {
                * = _.emit(OP_SPLIT, atom_start, after);
            }
            return;
        }

        if (min_rep == 0 && !unbounded && max_rep == 1) {
            // a? => split(L1, L2); L1: a; L2:
            if (_.prog.inst_len + 1 >= MAX_INSTS) {
                _.fail(RegexError.compiledTooBig(MAX_INSTS * 24));
                return;
            }
            let k: usize = _.prog.inst_len;
            while (k > atom_start) {
                let inst = _.prog.insts[k - 1];
                if (inst.op == OP_SPLIT) {
                    if (inst.arg1 >= atom_start) inst.arg1 = inst.arg1 + 1;
                    if (inst.arg2 >= atom_start) inst.arg2 = inst.arg2 + 1;
                } else if (inst.op == OP_JMP) {
                    if (inst.arg1 >= atom_start) inst.arg1 = inst.arg1 + 1;
                }
                _.prog.insts[k] = inst;
                k = k - 1;
            }
            _.prog.inst_len = _.prog.inst_len + 1;
            let after: usize = _.prog.inst_len;
            if (lazy) {
                _.prog.insts[atom_start] = Inst { op: OP_SPLIT, arg1: after, arg2: atom_start + 1 };
            } else {
                _.prog.insts[atom_start] = Inst { op: OP_SPLIT, arg1: atom_start + 1, arg2: after };
            }
            return;
        }

        // General bounded/unbounded {m}, {m,}, {m,n}
        if (min_rep == 0 && !unbounded && max_rep == 0) {
            // {0}: remove emitted atom
            _.prog.inst_len = atom_start;
            return;
        }

        // First copy is already at [atom_start..atom_end).
        // Emit (min_rep - 1) additional required copies if min_rep > 1.
        if (min_rep > 1) {
            let r: usize = 1;
            while (r < min_rep && !_.has_err) {
                * = _.cloneRange(atom_start, atom_end);
                r = r + 1;
            }
        }

        if (unbounded) {
            // After min_rep required copies, append (atom)*
            let loop_split: usize = _.emit(OP_SPLIT, 0, 0);
            let body_start: usize = _.cloneRange(atom_start, atom_end);
            * = _.emit(OP_JMP, loop_split, 0);
            let after: usize = _.prog.inst_len;
            if (lazy) {
                _.prog.insts[loop_split] = Inst { op: OP_SPLIT, arg1: after, arg2: body_start };
            } else {
                _.prog.insts[loop_split] = Inst { op: OP_SPLIT, arg1: body_start, arg2: after };
            }
            return;
        }

        // Bounded {m,n}
        if (min_rep == 0) {
            // First copy is optional: wrap [atom_start..atom_end) in split
            let k: usize = _.prog.inst_len;
            if (k + 1 >= MAX_INSTS) {
                _.fail(RegexError.compiledTooBig(MAX_INSTS * 24));
                return;
            }
            while (k > atom_start) {
                let inst = _.prog.insts[k - 1];
                if (inst.op == OP_SPLIT) {
                    if (inst.arg1 >= atom_start) inst.arg1 = inst.arg1 + 1;
                    if (inst.arg2 >= atom_start) inst.arg2 = inst.arg2 + 1;
                } else if (inst.op == OP_JMP) {
                    if (inst.arg1 >= atom_start) inst.arg1 = inst.arg1 + 1;
                }
                _.prog.insts[k] = inst;
                k = k - 1;
            }
            _.prog.inst_len = _.prog.inst_len + 1;
            let first_after: usize = _.prog.inst_len;
            if (lazy) {
                _.prog.insts[atom_start] = Inst { op: OP_SPLIT, arg1: first_after, arg2: atom_start + 1 };
            } else {
                _.prog.insts[atom_start] = Inst { op: OP_SPLIT, arg1: atom_start + 1, arg2: first_after };
            }
            let opt_r: usize = 1;
            while (opt_r < max_rep && !_.has_err) {
                let sp: usize = _.emit(OP_SPLIT, 0, 0);
                let bs: usize = _.cloneRange(atom_start + 1, first_after);
                let af: usize = _.prog.inst_len;
                if (lazy) {
                    _.prog.insts[sp] = Inst { op: OP_SPLIT, arg1: af, arg2: bs };
                } else {
                    _.prog.insts[sp] = Inst { op: OP_SPLIT, arg1: bs, arg2: af };
                }
                opt_r = opt_r + 1;
            }
        } else {
            let opt_count: usize = max_rep - min_rep;
            let opt_r: usize = 0;
            while (opt_r < opt_count && !_.has_err) {
                let sp: usize = _.emit(OP_SPLIT, 0, 0);
                let bs: usize = _.cloneRange(atom_start, atom_end);
                let af: usize = _.prog.inst_len;
                if (lazy) {
                    _.prog.insts[sp] = Inst { op: OP_SPLIT, arg1: af, arg2: bs };
                } else {
                    _.prog.insts[sp] = Inst { op: OP_SPLIT, arg1: bs, arg2: af };
                }
                opt_r = opt_r + 1;
            }
        }
    }

    fn parseAtom(*_) {
        if (_.pos >= _.pat.len) {
            return;
        }
        let b: u8 = _.pat[_.pos];
        if (b == '(') {
            _.parseGroup();
            return;
        }
        if (b == '[') {
            _.parseCharClass();
            return;
        }
        if (b == '.') {
            _.pos = _.pos + 1;
            if (_.cfg.dot_matches_new_line) {
                * = _.emit(OP_ANY, 0, 0);
            } else {
                * = _.emit(OP_ANY_EXCEPT, _.cfg.line_terminator as usize, 0);
            }
            return;
        }
        if (b == '^') {
            _.pos = _.pos + 1;
            if (_.cfg.multi_line) {
                if (_.cfg.crlf) {
                    * = _.emit(OP_ANCHOR_START_LINE_CRLF, 0, 0);
                } else {
                    * = _.emit(OP_ANCHOR_START_LINE, 0, 0);
                }
            } else {
                * = _.emit(OP_ANCHOR_START_TEXT, 0, 0);
            }
            return;
        }
        if (b == '$') {
            _.pos = _.pos + 1;
            if (_.cfg.multi_line) {
                if (_.cfg.crlf) {
                    * = _.emit(OP_ANCHOR_END_LINE_CRLF, 0, 0);
                } else {
                    * = _.emit(OP_ANCHOR_END_LINE, 0, 0);
                }
            } else {
                * = _.emit(OP_ANCHOR_END_TEXT, 0, 0);
            }
            return;
        }
        if (b == '\\') {
            _.parseEscape();
            return;
        }
        if (b == '*' || b == '+' || b == '?') {
            _.fail(RegexError.syntax("repetition operator missing expression"));
            return;
        }
        _.pos = _.pos + 1;
        _.emitLiteralByte(b);
    }

    fn emitLiteralByte(*_, b: u8) {
        if (_.cfg.case_insensitive && ((b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z'))) {
            * = _.emit(OP_BYTE_CI, toLowerAscii(b) as usize, 0);
        } else {
            * = _.emit(OP_BYTE, b as usize, 0);
        }
    }

    fn parseGroup(*_) {
        _.depth = _.depth + 1;
        if (_.depth > _.cfg.nest_limit) {
            _.fail(RegexError.syntax("exceeded the maximum nesting limit"));
            return;
        }
        _.pos = _.pos + 1; // consume '('
        let saved_cfg: SyntaxConfig = _.cfg;
        let capturing: bool = true;
        let group_idx: usize = 0;

        if (_.pos < _.pat.len && _.pat[_.pos] == '?') {
            _.pos = _.pos + 1;
            if (_.pos >= _.pat.len) {
                _.fail(RegexError.syntax("unclosed group"));
                return;
            }
            let next: u8 = _.pat[_.pos];
            if (next == ':') {
                _.pos = _.pos + 1;
                capturing = false;
            } else if (next == 'P' && _.pos + 1 < _.pat.len && _.pat[_.pos + 1] == '<') {
                _.pos = _.pos + 2;
                let name_start: usize = _.pos;
                while (_.pos < _.pat.len && _.pat[_.pos] != '>') {
                    _.pos = _.pos + 1;
                }
                if (_.pos >= _.pat.len) {
                    _.fail(RegexError.syntax("unclosed capture group name"));
                    return;
                }
                let gname: string = _.pat[name_start.._.pos];
                _.pos = _.pos + 1; // consume '>'
                if (gname.len == 0) {
                    _.fail(RegexError.syntax("empty capture group name"));
                    return;
                }
                group_idx = _.allocCaptureGroup(true, gname);
                if (_.has_err) return;
            } else if (next == '<') {
                _.pos = _.pos + 1;
                let name_start: usize = _.pos;
                while (_.pos < _.pat.len && _.pat[_.pos] != '>') {
                    _.pos = _.pos + 1;
                }
                if (_.pos >= _.pat.len) {
                    _.fail(RegexError.syntax("unclosed capture group name"));
                    return;
                }
                let gname: string = _.pat[name_start.._.pos];
                _.pos = _.pos + 1; // consume '>'
                if (gname.len == 0) {
                    _.fail(RegexError.syntax("empty capture group name"));
                    return;
                }
                group_idx = _.allocCaptureGroup(true, gname);
                if (_.has_err) return;
            } else {
                // Inline flags: (?imsUxR-imsUxR) or (?imsUxR:...)
                let neg: bool = false;
                while (_.pos < _.pat.len) {
                    let fb: u8 = _.pat[_.pos];
                    if (fb == ')') {
                        _.pos = _.pos + 1;
                        _.depth = _.depth - 1;
                        return;
                    }
                    if (fb == ':') {
                        _.pos = _.pos + 1;
                        capturing = false;
                        break;
                    }
                    if (fb == '-') {
                        neg = true;
                        _.pos = _.pos + 1;
                    } else if (fb == 'i') {
                        _.cfg.case_insensitive = !neg;
                        _.pos = _.pos + 1;
                    } else if (fb == 'm') {
                        _.cfg.multi_line = !neg;
                        _.pos = _.pos + 1;
                    } else if (fb == 's') {
                        _.cfg.dot_matches_new_line = !neg;
                        _.pos = _.pos + 1;
                    } else if (fb == 'U') {
                        _.cfg.swap_greed = !neg;
                        _.pos = _.pos + 1;
                    } else if (fb == 'x') {
                        _.cfg.ignore_whitespace = !neg;
                        _.pos = _.pos + 1;
                    } else if (fb == 'R') {
                        _.cfg.crlf = !neg;
                        _.pos = _.pos + 1;
                    } else if (fb == 'u') {
                        _.cfg.unicode = !neg;
                        _.pos = _.pos + 1;
                    } else {
                        _.fail(RegexError.syntax("unrecognized flag"));
                        return;
                    }
                }
            }
        } else {
            group_idx = _.allocCaptureGroup(false, "");
            if (_.has_err) return;
        }

        let record_caps: bool = capturing && _.meta.which_captures == WhichCaptures.All;
        if (record_caps) {
            * = _.emit(OP_SAVE, group_idx * 2, 0);
        }
        _.parseAlternation();
        if (_.has_err) return;
        if (_.pos >= _.pat.len || _.pat[_.pos] != ')') {
            _.fail(RegexError.syntax("unclosed group"));
            return;
        }
        _.pos = _.pos + 1;
        if (record_caps) {
            * = _.emit(OP_SAVE, group_idx * 2 + 1, 0);
        }
        _.cfg = saved_cfg;
        _.depth = _.depth - 1;
    }

    fn allocCaptureGroup(*_, has_name: bool, name: string): usize {
        if (_.prog.group_len >= MAX_CAPTURES) {
            _.fail(RegexError.compiledTooBig(MAX_CAPTURES));
            return 0;
        }
        let idx: usize = _.prog.group_len;
        _.prog.group_names[idx] = GroupNameEntry { has_name: has_name, name: name };
        _.prog.group_len = idx + 1;
        return idx;
    }

    fn parseEscape(*_) {
        _.pos = _.pos + 1; // consume '\'
        if (_.pos >= _.pat.len) {
            _.fail(RegexError.syntax("incomplete escape sequence, reached end of pattern prematurely"));
            return;
        }
        let b: u8 = _.pat[_.pos];
        _.pos = _.pos + 1;

        if (b == 'A') {
            * = _.emit(OP_ANCHOR_START_TEXT, 0, 0);
            return;
        }
        if (b == 'z') {
            * = _.emit(OP_ANCHOR_END_TEXT, 0, 0);
            return;
        }
        if (b == 'b') {
            * = _.emit(OP_WORD_BOUND, 0, 0);
            return;
        }
        if (b == 'B') {
            * = _.emit(OP_NOT_WORD_BOUND, 0, 0);
            return;
        }
        if (b == 'd' || b == 'D' || b == 'w' || b == 'W' || b == 's' || b == 'S') {
            let cls = buildPerlClass(b);
            let cid = _.addClass(cls);
            * = _.emit(OP_CLASS, cid, 0);
            return;
        }
        let decoded = _.decodeEscapeByte(b);
        if (_.has_err) return;
        _.emitLiteralByte(decoded);
    }

    fn decodeEscapeByte(*_, b: u8): u8 {
        if (b == 'n') return '\n';
        if (b == 'r') return '\r';
        if (b == 't') return '\t';
        if (b == 'f') return 0x0C;
        if (b == 'v') return 0x0B;
        if (b == 'a') return 0x07;
        if (b == '0') {
            if (_.cfg.octal) {
                return _.parseOctalTail(0);
            }
            return 0;
        }
        if (b == 'x') {
            if (_.pos + 2 > _.pat.len) {
                _.fail(RegexError.syntax("incomplete hex escape"));
                return 0;
            }
            let h1 = hexDigit(_.pat[_.pos]);
            let h2 = hexDigit(_.pat[_.pos + 1]);
            if (v1 := h1) {
                if (v2 := h2) {
                    _.pos = _.pos + 2;
                    return (v1 << 4) | v2;
                }
            }
            _.fail(RegexError.syntax("invalid hexadecimal digit"));
            return 0;
        }
        if (b >= '1' && b <= '7' && _.cfg.octal) {
            return _.parseOctalTail((b - '0') as u8);
        }
        return b;
    }

    fn parseOctalTail(*_, first: u8): u8 {
        let val: usize = first as usize;
        let count: usize = 0;
        while (count < 2 && _.pos < _.pat.len && _.pat[_.pos] >= '0' && _.pat[_.pos] <= '7') {
            val = val * 8 + ((_.pat[_.pos] - '0') as usize);
            _.pos = _.pos + 1;
            count = count + 1;
        }
        return (val & 0xFF) as u8;
    }

    fn parseCharClass(*_) {
        _.pos = _.pos + 1; // consume '['
        let negated: bool = false;
        if (_.pos < _.pat.len && _.pat[_.pos] == '^') {
            negated = true;
            _.pos = _.pos + 1;
        }
        let cls = ByteClass.empty();
        let first: bool = true;
        while (_.pos < _.pat.len) {
            let b: u8 = _.pat[_.pos];
            if (b == ']' && !first) {
                _.pos = _.pos + 1;
                if (_.cfg.case_insensitive) {
                    applyCaseInsensitiveClass(&cls);
                }
                if (negated) {
                    cls.invert();
                }
                let cid = _.addClass(cls);
                * = _.emit(OP_CLASS, cid, 0);
                return;
            }
            first = false;

            // POSIX character class [:name:]
            if (b == '[' && _.pos + 1 < _.pat.len && _.pat[_.pos + 1] == ':') {
                if (_.tryParsePosixClass(&cls)) {
                    continue;
                }
            }

            let lo: u8 = 0;
            if (b == '\\') {
                _.pos = _.pos + 1;
                if (_.pos >= _.pat.len) {
                    _.fail(RegexError.syntax("unclosed character class"));
                    return;
                }
                let eb: u8 = _.pat[_.pos];
                _.pos = _.pos + 1;
                if (eb == 'd' || eb == 'D' || eb == 'w' || eb == 'W' || eb == 's' || eb == 'S') {
                    cls.unionWith(buildPerlClass(eb));
                    continue;
                }
                lo = _.decodeEscapeByte(eb);
                if (_.has_err) return;
            } else {
                lo = b;
                _.pos = _.pos + 1;
            }

            if (_.pos + 1 < _.pat.len && _.pat[_.pos] == '-' && _.pat[_.pos + 1] != ']') {
                _.pos = _.pos + 1; // consume '-'
                let hi: u8 = 0;
                if (_.pat[_.pos] == '\\') {
                    _.pos = _.pos + 1;
                    if (_.pos >= _.pat.len) {
                        _.fail(RegexError.syntax("unclosed character class"));
                        return;
                    }
                    let eb2: u8 = _.pat[_.pos];
                    _.pos = _.pos + 1;
                    hi = _.decodeEscapeByte(eb2);
                    if (_.has_err) return;
                } else {
                    hi = _.pat[_.pos];
                    _.pos = _.pos + 1;
                }
                if (hi < lo) {
                    _.fail(RegexError.syntax("invalid character class range, the start must be <= the end"));
                    return;
                }
                cls.setRange(lo, hi);
            } else {
                cls.set(lo);
            }
        }
        _.fail(RegexError.syntax("unclosed character class"));
    }

    fn tryParsePosixClass(*_, cls: *ByteClass): bool {
        let save: usize = _.pos;
        _.pos = _.pos + 2; // consume "[:""
        let neg: bool = false;
        if (_.pos < _.pat.len && _.pat[_.pos] == '^') {
            neg = true;
            _.pos = _.pos + 1;
        }
        let nstart: usize = _.pos;
        while (_.pos + 1 < _.pat.len) {
            if (_.pat[_.pos] == ':' && _.pat[_.pos + 1] == ']') {
                let name: string = _.pat[nstart.._.pos];
                _.pos = _.pos + 2;
                let sub = buildPosixClass(name);
                if (neg) {
                    sub.invert();
                }
                cls.unionWith(sub);
                return true;
            }
            _.pos = _.pos + 1;
        }
        _.pos = save;
        return false;
    }
}

fn buildPerlClass(kind: u8): ByteClass {
    let cls = ByteClass.empty();
    if (kind == 'd' || kind == 'D') {
        cls.setRange('0', '9');
        if (kind == 'D') cls.invert();
        return cls;
    }
    if (kind == 'w' || kind == 'W') {
        cls.setRange('a', 'z');
        cls.setRange('A', 'Z');
        cls.setRange('0', '9');
        cls.set('_');
        if (kind == 'W') cls.invert();
        return cls;
    }
    if (kind == 's' || kind == 'S') {
        cls.set(' ');
        cls.set('\t');
        cls.set('\n');
        cls.set('\r');
        cls.set(0x0B);
        cls.set(0x0C);
        if (kind == 'S') cls.invert();
        return cls;
    }
    return cls;
}

fn buildPosixClass(name: string): ByteClass {
    let cls = ByteClass.empty();
    if (strEquals(name, "digit")) {
        cls.setRange('0', '9');
    } else if (strEquals(name, "lower")) {
        cls.setRange('a', 'z');
    } else if (strEquals(name, "upper")) {
        cls.setRange('A', 'Z');
    } else if (strEquals(name, "alpha")) {
        cls.setRange('a', 'z');
        cls.setRange('A', 'Z');
    } else if (strEquals(name, "alnum")) {
        cls.setRange('a', 'z');
        cls.setRange('A', 'Z');
        cls.setRange('0', '9');
    } else if (strEquals(name, "word")) {
        cls.setRange('a', 'z');
        cls.setRange('A', 'Z');
        cls.setRange('0', '9');
        cls.set('_');
    } else if (strEquals(name, "space")) {
        cls.set(' ');
        cls.set('\t');
        cls.set('\n');
        cls.set('\r');
        cls.set(0x0B);
        cls.set(0x0C);
    } else if (strEquals(name, "blank")) {
        cls.set(' ');
        cls.set('\t');
    } else if (strEquals(name, "xdigit")) {
        cls.setRange('0', '9');
        cls.setRange('a', 'f');
        cls.setRange('A', 'F');
    } else if (strEquals(name, "ascii")) {
        cls.setRange(0x00, 0x7F);
    } else if (strEquals(name, "cntrl")) {
        cls.setRange(0x00, 0x1F);
        cls.set(0x7F);
    } else if (strEquals(name, "print")) {
        cls.setRange(0x20, 0x7E);
    } else if (strEquals(name, "graph")) {
        cls.setRange(0x21, 0x7E);
    } else if (strEquals(name, "punct")) {
        cls.setRange(0x21, 0x2F);
        cls.setRange(0x3A, 0x40);
        cls.setRange(0x5B, 0x60);
        cls.setRange(0x7B, 0x7E);
    }
    return cls;
}

fn applyCaseInsensitiveClass(cls: *ByteClass) {
    let c: u8 = 'a';
    while (c <= 'z') {
        let up: u8 = c - 32;
        if (cls.contains(c) || cls.contains(up)) {
            cls.set(c);
            cls.set(up);
        }
        c = c + 1;
    }
}

/// Compiles `pattern` with the given `SyntaxConfig` and `MetaConfig` into a [`CompiledProgram`].
pub fn compileProgram(pattern: string, cfg: SyntaxConfig, meta: MetaConfig): RegexResult<CompiledProgram> {
    let prog = CompiledProgram.emptyProgram();
    prog.pattern = pattern;
    prog.inst_len = 0;
    prog.utf8_empty = meta.utf8_empty;
    prog.line_terminator = cfg.line_terminator;

    let st = CompileState {
        pat: pattern,
        pos: 0,
        cfg: cfg,
        meta: meta,
        prog: prog,
        depth: 0,
        has_err: false,
        err: RegexError.syntax(""),
    };

    if (meta.which_captures != WhichCaptures.None) {
        * = st.emit(OP_SAVE, 0, 0);
    }
    st.parseAlternation();
    if (!st.has_err && st.pos < st.pat.len) {
        st.fail(RegexError.syntax("unopened group"));
    }
    if (!st.has_err && meta.which_captures != WhichCaptures.None) {
        * = st.emit(OP_SAVE, 1, 0);
    }
    if (!st.has_err) {
        * = st.emit(OP_MATCH, 0, 0);
    }

    if (st.has_err) {
        return RegexResult<CompiledProgram> {
            ok: false,
            value: CompiledProgram.emptyProgram(),
            err: st.err,
        };
    }

    // Detect simple literal prefix byte and start anchor for fast skipping
    let check_pc: usize = 0;
    if (check_pc < st.prog.inst_len && st.prog.insts[check_pc].op == OP_SAVE) {
        check_pc = check_pc + 1;
    }
    if (check_pc < st.prog.inst_len) {
        let first_op: u8 = st.prog.insts[check_pc].op;
        if (first_op == OP_ANCHOR_START_TEXT) {
            st.prog.is_anchored_start = true;
        } else if (first_op == OP_BYTE) {
            st.prog.has_prefix_byte = true;
            st.prog.prefix_byte = st.prog.insts[check_pc].arg1 as u8;
        }
    }

    return RegexResult<CompiledProgram> {
        ok: true,
        value: st.prog,
        err: RegexError.syntax(""),
    };
}

// ============================================================================
// PikeVM Linear-Time NFA Executor
// ============================================================================

const MAX_THREADS: usize = 128;

struct Thread {
    pc: usize,
    slots: [64]usize,
}

struct ThreadList {
    items: [128]Thread,
    len: usize,
    visited: [1024]u32,
    gen: u32,

    static fn init(): ThreadList {
        let empty_t = Thread { pc: 0, slots: [NO_SLOT; 64] };
        return ThreadList {
            items: [empty_t; 128],
            len: 0,
            visited: [0; 1024],
            gen: 1,
        };
    }

    fn reset(*_) {
        _.len = 0;
        _.gen = _.gen + 1;
        if (_.gen == 0) {
            let i: usize = 0;
            while (i < MAX_INSTS) {
                _.visited[i] = 0;
                i = i + 1;
            }
            _.gen = 1;
        }
    }
}

fn checkAssertion(op: u8, prog: *const CompiledProgram, hay: []const u8, pos: usize): bool {
    if (op == OP_ANCHOR_START_TEXT) {
        return pos == 0;
    }
    if (op == OP_ANCHOR_END_TEXT) {
        return pos == hay.len;
    }
    if (op == OP_ANCHOR_START_LINE) {
        return pos == 0 || hay[pos - 1] == prog.line_terminator;
    }
    if (op == OP_ANCHOR_END_LINE) {
        return pos == hay.len || hay[pos] == prog.line_terminator;
    }
    if (op == OP_ANCHOR_START_LINE_CRLF) {
        if (pos == 0) return true;
        if (hay[pos - 1] == '\n') return true;
        if (hay[pos - 1] == '\r') {
            return pos == hay.len || hay[pos] != '\n';
        }
        return false;
    }
    if (op == OP_ANCHOR_END_LINE_CRLF) {
        if (pos == hay.len) return true;
        if (hay[pos] == '\r') return true;
        if (hay[pos] == '\n') {
            return pos == 0 || hay[pos - 1] != '\r';
        }
        return false;
    }
    if (op == OP_WORD_BOUND || op == OP_NOT_WORD_BOUND) {
        let prev_w: bool = pos > 0 && isWordByte(hay[pos - 1]);
        let next_w: bool = pos < hay.len && isWordByte(hay[pos]);
        let is_bound: bool = prev_w != next_w;
        if (op == OP_WORD_BOUND) return is_bound;
        return !is_bound;
    }
    return false;
}

fn addThread(
    list: *ThreadList,
    prog: *const CompiledProgram,
    hay: []const u8,
    pos: usize,
    start_pc: usize,
    base_slots: [64]usize,
) {
    let stack_pc: [128]usize = [0; 128];
    let stack_sp: usize = 0;
    stack_pc[0] = start_pc;
    stack_sp = 1;

    // Iterative epsilon-closure with explicit stack (preserves leftmost-first priority)
    let cur_slots: [64]usize = base_slots;
    while (stack_sp > 0) {
        stack_sp = stack_sp - 1;
        let pc: usize = stack_pc[stack_sp];
        if (pc >= prog.inst_len) {
            continue;
        }
        if (list.visited[pc] == list.gen) {
            continue;
        }
        list.visited[pc] = list.gen;

        let inst = prog.insts[pc];
        if (inst.op == OP_JMP) {
            if (stack_sp < 128) {
                stack_pc[stack_sp] = inst.arg1;
                stack_sp = stack_sp + 1;
            }
        } else if (inst.op == OP_SPLIT) {
            // Push arg2 first so arg1 is popped first (leftmost-first priority)
            if (stack_sp < 128) {
                stack_pc[stack_sp] = inst.arg2;
                stack_sp = stack_sp + 1;
            }
            if (stack_sp < 128) {
                stack_pc[stack_sp] = inst.arg1;
                stack_sp = stack_sp + 1;
            }
        } else if (inst.op == OP_SAVE) {
            let slot_idx: usize = inst.arg1;
            if (slot_idx < MAX_SLOTS) {
                cur_slots[slot_idx] = pos;
            }
            if (stack_sp < 128) {
                stack_pc[stack_sp] = pc + 1;
                stack_sp = stack_sp + 1;
            }
        } else if (inst.op >= OP_ANCHOR_START_TEXT && inst.op <= OP_NOT_WORD_BOUND) {
            if (checkAssertion(inst.op, prog, hay, pos)) {
                if (stack_sp < 128) {
                    stack_pc[stack_sp] = pc + 1;
                    stack_sp = stack_sp + 1;
                }
            }
        } else {
            if (list.len < MAX_THREADS) {
                list.items[list.len] = Thread { pc: pc, slots: cur_slots };
                list.len = list.len + 1;
            }
        }
    }
}

/// Runs the PikeVM anchored at `start_pos`, filling `out_slots` if a match is found.
fn execAnchored(
    prog: *const CompiledProgram,
    hay: []const u8,
    start_pos: usize,
    shortest: bool,
    out_slots: *SlotTable,
): bool {
    let cur = ThreadList.init();
    let nxt = ThreadList.init();
    let init_slots: [64]usize = [NO_SLOT; 64];
    let best_matched: bool = false;
    let best_slots: [64]usize = [NO_SLOT; 64];

    addThread(&cur, prog, hay, start_pos, 0, init_slots);

    let pos: usize = start_pos;
    while (pos <= hay.len) {
        if (cur.len == 0) {
            break;
        }
        nxt.reset();
        let i: usize = 0;
        while (i < cur.len) {
            let th = cur.items[i];
            let inst = prog.insts[th.pc];
            if (inst.op == OP_MATCH) {
                best_matched = true;
                best_slots = th.slots;
                if (best_slots[0] == NO_SLOT) best_slots[0] = start_pos;
                if (best_slots[1] == NO_SLOT) best_slots[1] = pos;
                if (shortest) {
                    out_slots.matched = true;
                    out_slots.slots = best_slots;
                    out_slots.group_len = prog.group_len;
                    return true;
                }
                // Leftmost-first: drop lower-priority threads at this step
                break;
            }
            if (pos < hay.len) {
                let b: u8 = hay[pos];
                let ok: bool = false;
                if (inst.op == OP_BYTE) {
                    ok = b == (inst.arg1 as u8);
                } else if (inst.op == OP_BYTE_CI) {
                    ok = toLowerAscii(b) == (inst.arg1 as u8);
                } else if (inst.op == OP_ANY) {
                    ok = true;
                } else if (inst.op == OP_ANY_EXCEPT) {
                    ok = b != (inst.arg1 as u8);
                } else if (inst.op == OP_CLASS) {
                    ok = prog.classes[inst.arg1].contains(b);
                }
                if (ok) {
                    addThread(&nxt, prog, hay, pos + 1, th.pc + 1, th.slots);
                }
            }
            i = i + 1;
        }
        cur.items = nxt.items;
        cur.len = nxt.len;
        cur.gen = nxt.gen;
        cur.visited = nxt.visited;
        pos = pos + 1;
    }

    if (best_matched) {
        out_slots.matched = true;
        out_slots.slots = best_slots;
        out_slots.group_len = prog.group_len;
        return true;
    }
    return false;
}

/// Searches `hay[start..]` for the leftmost-first match, populating `out_slots`.
pub fn execCapturesAt(
    prog: *const CompiledProgram,
    hay: []const u8,
    start: usize,
    out_slots: *SlotTable,
): bool {
    out_slots.group_len = prog.group_len;
    out_slots.clear();
    if (start > hay.len) {
        return false;
    }
    if (prog.is_anchored_start) {
        if (start != 0) {
            return false;
        }
        return execAnchored(prog, hay, 0, false, out_slots);
    }

    let pos: usize = start;
    while (pos <= hay.len) {
        // Fast literal prefix skip via `findByte`
        if (prog.has_prefix_byte) {
            if (pos >= hay.len) {
                return false;
            }
            let found = findByte(prog.prefix_byte, hay[pos..hay.len]);
            if (off := found) {
                pos = pos + off;
            } else {
                return false;
            }
        }

        if (execAnchored(prog, hay, pos, false, out_slots)) {
            return true;
        }
        if (pos == hay.len) {
            break;
        }
        if (prog.utf8_empty) {
            let step: usize = nextUtf8CharLen(hay, pos);
            pos = pos + (if (step > 0) step else 1);
        } else {
            pos = pos + 1;
        }
    }
    return false;
}

/// Searches `hay[start..]` for the leftmost-first match span `[s, e)`.
pub fn execFindAt(prog: *const CompiledProgram, hay: []const u8, start: usize): Span? {
    let slots = SlotTable.empty(prog.group_len);
    if (execCapturesAt(prog, hay, start, &slots)) {
        return slots.getSpan(0);
    }
    return null;
}

/// Returns `true` if `prog` matches anywhere in `hay[start..]`.
pub fn execIsMatchAt(prog: *const CompiledProgram, hay: []const u8, start: usize): bool {
    let slots = SlotTable.empty(prog.group_len);
    return execCapturesAt(prog, hay, start, &slots);
}

/// Returns the end byte offset of the shortest match in `hay[start..]`, or `null`.
pub fn execShortestMatchAt(prog: *const CompiledProgram, hay: []const u8, start: usize): usize? {
    if (start > hay.len) {
        return null;
    }
    let slots = SlotTable.empty(prog.group_len);
    if (prog.is_anchored_start) {
        if (start != 0) return null;
        if (execAnchored(prog, hay, 0, true, &slots)) {
            if (sp := slots.getSpan(0)) {
                return sp.end;
            }
        }
        return null;
    }
    let pos: usize = start;
    while (pos <= hay.len) {
        if (prog.has_prefix_byte) {
            if (pos >= hay.len) return null;
            let found = findByte(prog.prefix_byte, hay[pos..hay.len]);
            if (off := found) {
                pos = pos + off;
            } else {
                return null;
            }
        }
        if (execAnchored(prog, hay, pos, true, &slots)) {
            if (sp := slots.getSpan(0)) {
                return sp.end;
            }
        }
        if (pos == hay.len) break;
        if (prog.utf8_empty) {
            let step: usize = nextUtf8CharLen(hay, pos);
            pos = pos + (if (step > 0) step else 1);
        } else {
            pos = pos + 1;
        }
    }
    return null;
}
