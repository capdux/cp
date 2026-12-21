// packages/lalrpop/src/session.cp
// Ported from lalrpop@0.23.2 `src/session.rs`, `src/api/mod.rs`, `src/file_text.rs`,
// `src/message/`, `src/collections/`, `src/tls/mod.rs`, and `src/util.rs`.
// Core compiler session, configuration, source file line/column mapping, structured diagnostics,
// bitset, string interner, and utility helpers.

pub err LalrpopError {
    LexError,
    ParseError,
    NormalizeError,
    RegexError,
    ConflictError,
    CodegenError,
    RuntimeParseError,
    InvalidConfig,
    OutOfMemory,
}

/// Terminal color output preference (`src/session.rs`).
pub enum ColorConfig {
    Yes,
    No,
    IfTty,
}

/// Code generation strategy: table-driven vs recursive ascent.
pub enum CodegenMode {
    TableDriven,
    RecursiveAscent,
}

/// Automaton construction algorithm: LALR(1), Canonical LR(1), or Lane-Table LR(1).
pub enum AlgorithmMode {
    Lalr1,
    CanonicalLr1,
    LaneTable,
}

/// High-level LALRPOP builder configuration (`src/api/mod.rs` `Configuration`).
pub struct Configuration {
    use_colors: ColorConfig = ColorConfig.IfTty;
    force_build: bool = false;
    emit_rerun_directives: bool = true;
    emit_comments: bool = false;
    emit_whitespace: bool = true;
    report_file: bool = false;
    unit_test_mode: bool = false;
    codegen_mode: CodegenMode = CodegenMode.TableDriven;
    algorithm: AlgorithmMode = AlgorithmMode.Lalr1;
    max_errors: usize = 32;
    max_states: usize = 4096;

    pub static fn init(): Configuration {
        return Configuration {};
    }

    pub fn setTableDriven(*_) {
        _.codegen_mode = CodegenMode.TableDriven;
    }

    pub fn setRecursiveAscent(*_) {
        _.codegen_mode = CodegenMode.RecursiveAscent;
    }

    pub fn setAlgorithm(*_, mode: AlgorithmMode) {
        _.algorithm = mode;
    }

    pub fn setEmitComments(*_, v: bool) {
        _.emit_comments = v;
    }

    pub fn setEmitReport(*_, v: bool) {
        _.report_file = v;
    }

    pub fn setForceBuild(*_, v: bool) {
        _.force_build = v;
    }
}

/// Byte span [start, end) within a `.lalrpop` grammar source file.
pub struct Span {
    start: usize;
    end: usize;

    pub static fn new(start: usize, end: usize): Span {
        return Span { start: start, end: end };
    }

    pub static fn empty(): Span {
        return Span { start: 0, end: 0 };
    }

    pub fn len(): usize {
        if (_.end <= _.start) return 0;
        return _.end - _.start;
    }

    pub fn merge(other: Span): Span {
        let s = if (_.start < other.start) _.start else other.start;
        let e = if (_.end > other.end) _.end else other.end;
        return Span { start: s, end: e };
    }

    pub fn eq(other: Span): bool {
        return _.start == other.start && _.end == other.end;
    }
}

/// 1-based line and column coordinate.
pub struct LineCol {
    line: usize;
    col: usize;
}

/// Source text wrapper with precomputed newline index for O(log N) span -> (line, col) mapping.
pub struct FileText {
    path: []const u8;
    text: []const u8;
    newlines: []usize;

    pub static fn init(alloc: std.mem.Allocator, path: []const u8, text: []const u8): LalrpopError!FileText {
        let count: usize = 0;
        let i: usize = 0;
        while (i < text.len) {
            if (text[i] == '\n') count += 1;
            i += 1;
        }
        let nl = unsafe { alloc.alloc(usize, count) } catch return LalrpopError.OutOfMemory;
        let pos: usize = 0;
        i = 0;
        while (i < text.len) {
            if (text[i] == '\n') {
                nl[pos] = i;
                pos += 1;
            }
            i += 1;
        }
        return FileText { path: path, text: text, newlines: nl };
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.newlines); }
    }

    /// Map a byte offset into 1-based (line, col).
    pub fn lineCol(offset: usize): LineCol {
        let lo: usize = 0;
        let hi: usize = _.newlines.len;
        while (lo < hi) {
            let mid = lo + (hi - lo) / 2;
            if (_.newlines[mid] < offset) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        let line_num = lo + 1;
        let line_start: usize = if (lo == 0) 0 else (_.newlines[lo - 1] + 1);
        let col_num = if (offset >= line_start) (offset - line_start + 1) else 1;
        return LineCol { line: line_num, col: col_num };
    }

    /// Extract the source line slice containing `offset`.
    pub fn lineSlice(offset: usize): []const u8 {
        let lc = _.lineCol(offset);
        let line_idx = lc.line - 1;
        let start: usize = if (line_idx == 0) 0 else (_.newlines[line_idx - 1] + 1);
        let end: usize = if (line_idx < _.newlines.len) _.newlines[line_idx] else _.text.len;
        if (end > start && _.text[end - 1] == '\r') {
            end -= 1;
        }
        return _.text[start..end];
    }

    pub fn spanText(span: Span): []const u8 {
        let s = if (span.start <= _.text.len) span.start else _.text.len;
        let e = if (span.end <= _.text.len) span.end else _.text.len;
        if (e < s) return _.text[s..s];
        return _.text[s..e];
    }
}

// ============================================================================
// Structured Diagnostics (`src/message/`)
// ============================================================================

pub enum Severity {
    Error,
    Warning,
    Note,
    Help,
}

pub struct Diagnostic {
    severity: Severity;
    span: Span;
    heading: []const u8;
    detail: []const u8;
}

/// Compiler session holding configuration, diagnostics, and logging state.
pub struct Session {
    config: Configuration;
    diagnostics: []Diagnostic;
    diag_len: usize;
    diag_cap: usize;
    error_count: usize;
    warning_count: usize;

    pub static fn init(alloc: std.mem.Allocator, config: Configuration): LalrpopError!Session {
        let cap: usize = 32;
        let buf = unsafe { alloc.alloc(Diagnostic, cap) } catch return LalrpopError.OutOfMemory;
        return Session {
            config: config,
            diagnostics: buf,
            diag_len: 0,
            diag_cap: cap,
            error_count: 0,
            warning_count: 0,
        };
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.diagnostics); }
    }

    pub fn addDiagnostic(*_, alloc: std.mem.Allocator, severity: Severity, span: Span, heading: []const u8, detail: []const u8): LalrpopError!void {
        if (_.diag_len >= _.diag_cap) {
            let new_cap = _.diag_cap * 2;
            let next = unsafe { alloc.alloc(Diagnostic, new_cap) } catch return LalrpopError.OutOfMemory;
            let i: usize = 0;
            while (i < _.diag_len) {
                next[i] = _.diagnostics[i];
                i += 1;
            }
            unsafe { alloc.free(_.diagnostics); }
            _.diagnostics = next;
            _.diag_cap = new_cap;
        }
        _.diagnostics[_.diag_len] = Diagnostic {
            severity: severity,
            span: span,
            heading: heading,
            detail: detail,
        };
        _.diag_len += 1;
        switch (severity) {
            Severity.Error => _.error_count += 1,
            Severity.Warning => _.warning_count += 1,
            else => {},
        }
    }

    pub fn hasErrors(): bool {
        return _.error_count > 0;
    }

    pub fn activeDiagnostics(): []const Diagnostic {
        return _.diagnostics[0.._.diag_len];
    }
}

// ============================================================================
// Dynamic BitSet (`src/collections/`) — used for FIRST/FOLLOW/Lookahead sets
// ============================================================================

pub struct BitSet {
    words: []u64;
    num_bits: usize;

    pub static fn init(alloc: std.mem.Allocator, num_bits: usize): LalrpopError!BitSet {
        let num_words = (num_bits + 63) / 64;
        if (num_words == 0) num_words = 1;
        let words = unsafe { alloc.alloc(u64, num_words) } catch return LalrpopError.OutOfMemory;
        let i: usize = 0;
        while (i < num_words) {
            words[i] = 0;
            i += 1;
        }
        return BitSet { words: words, num_bits: num_bits };
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.words); }
    }

    pub fn clone(alloc: std.mem.Allocator): LalrpopError!BitSet {
        let copy = unsafe { alloc.alloc(u64, _.words.len) } catch return LalrpopError.OutOfMemory;
        let i: usize = 0;
        while (i < _.words.len) {
            copy[i] = _.words[i];
            i += 1;
        }
        return BitSet { words: copy, num_bits: _.num_bits };
    }

    pub fn insert(*_, idx: usize): bool {
        if (idx >= _.num_bits) return false;
        let w = idx >> 6;
        let b: u6 = @intCast(idx & 63);
        let mask: u64 = @as(u64, 1) << b;
        let was_set = (_.words[w] & mask) != 0;
        _.words[w] |= mask;
        return !was_set;
    }

    pub fn remove(*_, idx: usize): bool {
        if (idx >= _.num_bits) return false;
        let w = idx >> 6;
        let b: u6 = @intCast(idx & 63);
        let mask: u64 = @as(u64, 1) << b;
        let was_set = (_.words[w] & mask) != 0;
        _.words[w] &= ~mask;
        return was_set;
    }

    pub fn contains(idx: usize): bool {
        if (idx >= _.num_bits) return false;
        let w = idx >> 6;
        let b: u6 = @intCast(idx & 63);
        return ((_.words[w] >> b) & 1) != 0;
    }

    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.words.len) {
            _.words[i] = 0;
            i += 1;
        }
    }

    /// Union `other` into self; returns true if any new bit was added.
    pub fn unionWith(*_, other: BitSet): bool {
        let changed = false;
        let min_w = if (_.words.len < other.words.len) _.words.len else other.words.len;
        let i: usize = 0;
        while (i < min_w) {
            let before = _.words[i];
            _.words[i] |= other.words[i];
            if (_.words[i] != before) changed = true;
            i += 1;
        }
        return changed;
    }

    pub fn intersects(other: BitSet): bool {
        let min_w = if (_.words.len < other.words.len) _.words.len else other.words.len;
        let i: usize = 0;
        while (i < min_w) {
            if ((_.words[i] & other.words[i]) != 0) return true;
            i += 1;
        }
        return false;
    }

    pub fn eq(other: BitSet): bool {
        if (_.words.len != other.words.len) return false;
        let i: usize = 0;
        while (i < _.words.len) {
            if (_.words[i] != other.words[i]) return false;
            i += 1;
        }
        return true;
    }

    pub fn count(): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.words.len) {
            total += @popCount(_.words[i]);
            i += 1;
        }
        return total;
    }

    pub fn isEmpty(): bool {
        let i: usize = 0;
        while (i < _.words.len) {
            if (_.words[i] != 0) return false;
            i += 1;
        }
        return true;
    }

    pub fn hash(): u64 {
        let h: u64 = 14695981039346656037;
        let i: usize = 0;
        while (i < _.words.len) {
            h ^= _.words[i];
            h = h *% 1099511628211;
            i += 1;
        }
        return h;
    }
}

// ============================================================================
// String Equality, Hashing & Interner (`Atom` pool)
// ============================================================================

pub fn strEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) return false;
        i += 1;
    }
    return true;
}

pub fn strStartsWith(s: []const u8, prefix: []const u8): bool {
    if (s.len < prefix.len) return false;
    return strEq(s[0..prefix.len], prefix);
}

pub fn strHash(s: []const u8): u64 {
    let h: u64 = 14695981039346656037;
    let i: usize = 0;
    while (i < s.len) {
        h ^= @as(u64, s[i]);
        h = h *% 1099511628211;
        i += 1;
    }
    return h;
}

/// Strip surrounding quotes or prefix/suffix from a string literal.
pub fn stripQuotes(s: []const u8): []const u8 {
    if (s.len >= 2 && s[0] == '"' && s[s.len - 1] == '"') {
        return s[1 .. s.len - 1];
    }
    return s;
}

/// Simple growable byte buffer (`StringBuilder`) used by code generators and formatters.
pub struct StringBuf {
    data: []u8;
    len: usize;
    cap: usize;

    pub static fn init(alloc: std.mem.Allocator): LalrpopError!StringBuf {
        let cap: usize = 256;
        let buf = unsafe { alloc.alloc(u8, cap) } catch return LalrpopError.OutOfMemory;
        return StringBuf { data: buf, len: 0, cap: cap };
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.data); }
    }

    pub fn ensureCapacity(*_, alloc: std.mem.Allocator, needed: usize): LalrpopError!void {
        if (_.len + needed <= _.cap) return;
        let new_cap = _.cap * 2;
        while (new_cap < _.len + needed) {
            new_cap *= 2;
        }
        let next = unsafe { alloc.alloc(u8, new_cap) } catch return LalrpopError.OutOfMemory;
        let i: usize = 0;
        while (i < _.len) {
            next[i] = _.data[i];
            i += 1;
        }
        unsafe { alloc.free(_.data); }
        _.data = next;
        _.cap = new_cap;
    }

    pub fn pushByte(*_, alloc: std.mem.Allocator, b: u8): LalrpopError!void {
        try _.ensureCapacity(alloc, 1);
        _.data[_.len] = b;
        _.len += 1;
    }

    pub fn pushStr(*_, alloc: std.mem.Allocator, s: []const u8): LalrpopError!void {
        try _.ensureCapacity(alloc, s.len);
        let i: usize = 0;
        while (i < s.len) {
            _.data[_.len + i] = s[i];
            i += 1;
        }
        _.len += s.len;
    }

    pub fn pushUsize(*_, alloc: std.mem.Allocator, v: usize): LalrpopError!void {
        if (v == 0) {
            try _.pushByte(alloc, '0');
            return;
        }
        let tmp: [32]u8 = undefined;
        let n: usize = 0;
        let cur = v;
        while (cur > 0) {
            tmp[n] = @as(u8, @intCast(cur % 10)) + '0';
            cur /= 10;
            n += 1;
        }
        while (n > 0) {
            n -= 1;
            try _.pushByte(alloc, tmp[n]);
        }
    }

    pub fn pushI64(*_, alloc: std.mem.Allocator, v: i64): LalrpopError!void {
        if (v < 0) {
            try _.pushByte(alloc, '-');
            let mag: usize = @intCast(-v);
            try _.pushUsize(alloc, mag);
        } else {
            try _.pushUsize(alloc, @intCast(v));
        }
    }

    pub fn slice(): []const u8 {
        return _.data[0.._.len];
    }

    pub fn toOwnedSlice(*_, alloc: std.mem.Allocator): LalrpopError![]u8 {
        let out = unsafe { alloc.alloc(u8, _.len) } catch return LalrpopError.OutOfMemory;
        let i: usize = 0;
        while (i < _.len) {
            out[i] = _.data[i];
            i += 1;
        }
        return out;
    }
}

/// String interner mapping unique strings to compact `usize` atom IDs.
pub struct Interner {
    items: [][]u8;
    len: usize;
    cap: usize;

    pub static fn init(alloc: std.mem.Allocator): LalrpopError!Interner {
        let cap: usize = 64;
        let items = unsafe { alloc.alloc([]u8, cap) } catch return LalrpopError.OutOfMemory;
        return Interner { items: items, len: 0, cap: cap };
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.len) {
            unsafe { alloc.free(_.items[i]); }
            i += 1;
        }
        unsafe { alloc.free(_.items); }
    }

    pub fn intern(*_, alloc: std.mem.Allocator, s: []const u8): LalrpopError!usize {
        let i: usize = 0;
        while (i < _.len) {
            if (strEq(_.items[i], s)) return i;
            i += 1;
        }
        if (_.len >= _.cap) {
            let new_cap = _.cap * 2;
            let next = unsafe { alloc.alloc([]u8, new_cap) } catch return LalrpopError.OutOfMemory;
            i = 0;
            while (i < _.len) {
                next[i] = _.items[i];
                i += 1;
            }
            unsafe { alloc.free(_.items); }
            _.items = next;
            _.cap = new_cap;
        }
        let dup = unsafe { alloc.alloc(u8, s.len) } catch return LalrpopError.OutOfMemory;
        i = 0;
        while (i < s.len) {
            dup[i] = s[i];
            i += 1;
        }
        let id = _.len;
        _.items[id] = dup;
        _.len += 1;
        return id;
    }

    pub fn get(id: usize): []const u8 {
        if (id >= _.len) return "";
        return _.items[id];
    }
}
