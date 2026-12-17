// @cap/agent-memory — Pure-CP hybrid BM25 + dense vector cosine-similarity memory store
// with Reciprocal Rank Fusion (RRF), strict per-tenant namespace isolation, recency decay,
// and Zstd 0B-hibernation snapshot persistence.
// Zero external C/FFI deps, deterministic `~init()` / `deinit()` RAII.

const std = @import("std");
import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";

pub const AGENT_MEMORY_SCHEMA_VERSION: u32 = 1;
pub const DEFAULT_MAX_SNAPSHOT_BYTES: usize = 64 * 1024 * 1024; // 64 MiB
pub const DEFAULT_BM25_K1: f64 = 1.5;
pub const DEFAULT_BM25_B: f64 = 0.75;
pub const DEFAULT_RRF_K: f64 = 60.0;
pub const DEFAULT_RECENCY_HALF_LIFE_SEC: f64 = 7.0 * 24.0 * 3600.0; // 7 days

const MAX_JSON_DEPTH: usize = 64;
const LN_2: f64 = 0.6931471805599453;
const EMPTY_F32_BUF: [1]f32 = [0.0; 1];

pub err AgentMemoryError {
    OutOfMemory,
    EmptyTenantId,
    InvalidImportance,
    InvalidEmbedding,
    NotFound,
    InvalidJson,
    InvalidKind,
    InvalidSnapshot,
    CompressionFailed,
    DecompressionFailed,
}

pub enum MemoryKind {
    Fact,
    Episodic,
    Procedural,
    Preference,
    ToolSummary,
}

pub fn memoryKindToString(kind: MemoryKind): []const u8 {
    return switch (kind) {
        MemoryKind.Fact => "fact",
        MemoryKind.Episodic => "episodic",
        MemoryKind.Procedural => "procedural",
        MemoryKind.Preference => "preference",
        MemoryKind.ToolSummary => "tool_summary",
    };
}

pub fn memoryKindFromString(name: []const u8): MemoryKind! {
    if (std.mem.eql(u8, name, "fact")) {
        return MemoryKind.Fact;
    }
    if (std.mem.eql(u8, name, "episodic")) {
        return MemoryKind.Episodic;
    }
    if (std.mem.eql(u8, name, "procedural")) {
        return MemoryKind.Procedural;
    }
    if (std.mem.eql(u8, name, "preference")) {
        return MemoryKind.Preference;
    }
    if (std.mem.eql(u8, name, "tool_summary")) {
        return MemoryKind.ToolSummary;
    }
    return AgentMemoryError.InvalidKind;
}

/// Public read-only view of a memory record.
/// String and embedding slices borrow from the owning `MemoryStore`.
pub struct MemoryItem {
    id: u64 = 0,
    tenant_id: []const u8 = "",
    namespace: []const u8 = "",
    kind: MemoryKind = MemoryKind.Fact,
    text: []const u8 = "",
    tags: []const u8 = "",
    embedding: []const f32 = EMPTY_F32_BUF[0..0],
    importance: f32 = 0.5,
    created_at_sec: i64 = 0,
    ttl_sec: i64 = 0,

    pub fn isExpiredAt(now_sec: i64): bool {
        if (_.ttl_sec <= 0) {
            return false;
        }
        const expires_at = _.created_at_sec +| _.ttl_sec;
        return now_sec >= expires_at;
    }
}

/// Query configuration for `MemoryStore.searchHybrid`.
pub struct SearchOptions {
    tenant_id: []const u8 = "",
    namespace: []const u8 = "",
    query_text: []const u8 = "",
    query_embedding: []const f32 = EMPTY_F32_BUF[0..0],
    top_k: usize = 10,
    now_sec: i64 = 0,
    bm25_k1: f64 = DEFAULT_BM25_K1,
    bm25_b: f64 = DEFAULT_BM25_B,
    rrf_k: f64 = DEFAULT_RRF_K,
    recency_weight: f64 = 0.0,
    importance_weight: f64 = 0.0,
    recency_half_life_sec: f64 = DEFAULT_RECENCY_HALF_LIFE_SEC,
    filter_kind: MemoryKind? = null,
}

/// Ranked hybrid retrieval hit returned by `MemoryStore.searchHybrid`.
pub struct MemoryHit {
    id: u64 = 0,
    item: MemoryItem = MemoryItem {},
    score: f64 = 0.0,
    bm25_score: f64 = 0.0,
    vector_score: f64 = 0.0,
    bm25_rank: usize = 0,
    vector_rank: usize = 0,
    recency_score: f64 = 0.0,
    importance_score: f64 = 0.0,
}

struct StoredMemoryItem {
    id: u64,
    tenant_id: []u8,
    namespace: []u8,
    kind: MemoryKind,
    text: []u8,
    tags: []u8,
    embedding: []f32,
    importance: f32,
    created_at_sec: i64,
    ttl_sec: i64,

    fn isExpiredAt(now_sec: i64): bool {
        if (_.ttl_sec <= 0) {
            return false;
        }
        const expires_at = _.created_at_sec +| _.ttl_sec;
        return now_sec >= expires_at;
    }

    fn toPublic(): MemoryItem {
        return MemoryItem {
            id: _.id,
            tenant_id: _.tenant_id,
            namespace: _.namespace,
            kind: _.kind,
            text: _.text,
            tags: _.tags,
            embedding: _.embedding,
            importance: _.importance,
            created_at_sec: _.created_at_sec,
            ttl_sec: _.ttl_sec,
        };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.tenant_id);
        alloc.free(_.namespace);
        alloc.free(_.text);
        alloc.free(_.tags);
        alloc.free(_.embedding);
    }
}

// ============================================================================
// 1. Tokenizer, Cosine Similarity & Scoring Helpers
// ============================================================================

fn isTokenByte(b: u8): bool {
    if (b >= 'a' && b <= 'z') return true;
    if (b >= 'A' && b <= 'Z') return true;
    if (b >= '0' && b <= '9') return true;
    if (b >= 0x80) return true; // Keep UTF-8 multibyte sequences intact
    return false;
}

fn toLowerAscii(b: u8): u8 {
    if (b >= 'A' && b <= 'Z') {
        return b + 32;
    }
    return b;
}

fn isValidF32(x: f32): bool {
    return !std.math.isNan(x) && !std.math.isInf(x);
}

/// Computes cosine similarity between two dense f32 vectors in [-1.0, 1.0].
/// Returns 0.0 if either vector is empty, dimensions mismatch, or either norm is 0.
pub fn cosineSimilarity(a: []const f32, b: []const f32): f64 {
    if (a.len == 0 || a.len != b.len) {
        return 0.0;
    }
    let dot: f64 = 0.0;
    let norm_a: f64 = 0.0;
    let norm_b: f64 = 0.0;
    let i: usize = 0;
    while (i < a.len) {
        const va = a[i] as f64;
        const vb = b[i] as f64;
        dot += va * vb;
        norm_a += va * va;
        norm_b += vb * vb;
        i += 1;
    }
    if (norm_a <= 0.0 || norm_b <= 0.0) {
        return 0.0;
    }
    const denom = std.math.sqrt(norm_a) * std.math.sqrt(norm_b);
    if (denom <= 0.0 || std.math.isNan(denom) || std.math.isInf(denom)) {
        return 0.0;
    }
    let sim = dot / denom;
    if (sim > 1.0) sim = 1.0;
    if (sim < -1.0) sim = -1.0;
    return sim;
}

/// Computes exponential recency decay in (0.0, 1.0] given memory timestamp, current time, and half-life.
pub fn computeRecencyDecay(created_at_sec: i64, now_sec: i64, half_life_sec: f64): f64 {
    if (half_life_sec <= 0.0 || now_sec <= created_at_sec) {
        return 1.0;
    }
    const age = (now_sec - created_at_sec) as f64;
    return std.math.exp(-LN_2 * (age / half_life_sec));
}

struct TokenList {
    buf: std.ArrayListUnmanaged(u8) = .empty,
    offsets: std.ArrayListUnmanaged(usize) = .empty,
    lengths: std.ArrayListUnmanaged(usize) = .empty,

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.buf.deinit(alloc);
        _.offsets.deinit(alloc);
        _.lengths.deinit(alloc);
    }

    fn count(): usize {
        return _.offsets.items.len;
    }

    fn tokenAt(idx: usize): []const u8 {
        const start = _.offsets.items[idx];
        const len = _.lengths.items[idx];
        return _.buf.items[start .. start + len];
    }

    fn contains(tok: []const u8): bool {
        let i: usize = 0;
        while (i < _.offsets.items.len) {
            if (std.mem.eql(u8, _.tokenAt(i), tok)) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    fn countOccurrences(tok: []const u8): usize {
        let c: usize = 0;
        let i: usize = 0;
        while (i < _.offsets.items.len) {
            if (std.mem.eql(u8, _.tokenAt(i), tok)) {
                c += 1;
            }
            i += 1;
        }
        return c;
    }

    fn appendFromText(*_, alloc: std.mem.Allocator, text: []const u8, dedupe: bool): void! {
        let i: usize = 0;
        while (i < text.len) {
            while (i < text.len && !isTokenByte(text[i])) {
                i += 1;
            }
            if (i >= text.len) {
                break;
            }
            const start_src = i;
            while (i < text.len && isTokenByte(text[i])) {
                i += 1;
            }
            const tok_len = i - start_src;
            if (tok_len == 0) {
                continue;
            }
            const buf_start = _.buf.items.len;
            let j: usize = start_src;
            while (j < i) {
                _.buf.append(alloc, toLowerAscii(text[j])) catch return AgentMemoryError.OutOfMemory;
                j += 1;
            }
            if (dedupe) {
                const candidate = _.buf.items[buf_start .. buf_start + tok_len];
                if (_.contains(candidate)) {
                    _.buf.items.len = buf_start;
                    continue;
                }
            }
            _.offsets.append(alloc, buf_start) catch {
                _.buf.items.len = buf_start;
                return AgentMemoryError.OutOfMemory;
            };
            _.lengths.append(alloc, tok_len) catch {
                _.offsets.items.len -= 1;
                _.buf.items.len = buf_start;
                return AgentMemoryError.OutOfMemory;
            };
        }
    }
}

struct RankedEntry {
    cand_idx: usize,
    id: u64,
    score: f64,
}

fn sortRankedDesc(entries: []RankedEntry) {
    // Deterministic insertion sort (fast and allocation-free for candidate lists)
    let i: usize = 1;
    while (i < entries.len) {
        const key = entries[i];
        let j: usize = i;
        while (j > 0) {
            const prev = entries[j - 1];
            const should_swap = (key.score > prev.score) ||
                (key.score == prev.score && key.id < prev.id);
            if (!should_swap) {
                break;
            }
            entries[j] = prev;
            j -= 1;
        }
        entries[j] = key;
        i += 1;
    }
}

fn sortHitsDesc(hits: []MemoryHit) {
    let i: usize = 1;
    while (i < hits.len) {
        const key = hits[i];
        let j: usize = i;
        while (j > 0) {
            const prev = hits[j - 1];
            const should_swap = (key.score > prev.score) ||
                (key.score == prev.score && key.id < prev.id);
            if (!should_swap) {
                break;
            }
            hits[j] = prev;
            j -= 1;
        }
        hits[j] = key;
        i += 1;
    }
}

// ============================================================================
// 2. Strict RFC 8259 JSON Escaping, Formatting & Parsing Helpers
// ============================================================================

fn dupeBytes(alloc: std.mem.Allocator, src: []const u8): []u8! {
    return alloc.dupe(u8, src) catch return AgentMemoryError.OutOfMemory;
}

fn dupeF32Slice(alloc: std.mem.Allocator, src: []const f32): []f32! {
    return alloc.dupe(f32, src) catch return AgentMemoryError.OutOfMemory;
}

fn appendU64Str(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), value: u64): void! {
    let tmp: [32]u8 = [0; 32];
    const rendered = std.fmt.bufPrint(tmp[0..], "{d}", .{value}) catch return AgentMemoryError.OutOfMemory;
    out.appendSlice(alloc, rendered) catch return AgentMemoryError.OutOfMemory;
}

fn appendI64Str(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), value: i64): void! {
    let tmp: [32]u8 = [0; 32];
    const rendered = std.fmt.bufPrint(tmp[0..], "{d}", .{value}) catch return AgentMemoryError.OutOfMemory;
    out.appendSlice(alloc, rendered) catch return AgentMemoryError.OutOfMemory;
}

fn appendF32Str(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), value: f32): void! {
    if (!isValidF32(value)) {
        out.appendSlice(alloc, "0") catch return AgentMemoryError.OutOfMemory;
        return;
    }
    let tmp: [64]u8 = [0; 64];
    const rendered = std.fmt.bufPrint(tmp[0..], "{d}", .{value}) catch return AgentMemoryError.OutOfMemory;
    out.appendSlice(alloc, rendered) catch return AgentMemoryError.OutOfMemory;
}

fn appendJsonEscapedString(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: []const u8): void! {
    const hex_chars = "0123456789abcdef";
    out.append(alloc, '"') catch return AgentMemoryError.OutOfMemory;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c == '"') {
            out.appendSlice(alloc, "\\\"") catch return AgentMemoryError.OutOfMemory;
        } else if (c == '\\') {
            out.appendSlice(alloc, "\\\\") catch return AgentMemoryError.OutOfMemory;
        } else if (c == 0x08) {
            out.appendSlice(alloc, "\\b") catch return AgentMemoryError.OutOfMemory;
        } else if (c == 0x0C) {
            out.appendSlice(alloc, "\\f") catch return AgentMemoryError.OutOfMemory;
        } else if (c == '\n') {
            out.appendSlice(alloc, "\\n") catch return AgentMemoryError.OutOfMemory;
        } else if (c == '\r') {
            out.appendSlice(alloc, "\\r") catch return AgentMemoryError.OutOfMemory;
        } else if (c == '\t') {
            out.appendSlice(alloc, "\\t") catch return AgentMemoryError.OutOfMemory;
        } else if (c < 0x20) {
            let esc: [6]u8 = [ '\\', 'u', '0', '0', hex_chars[(c >> 4) & 0x0F], hex_chars[c & 0x0F] ];
            out.appendSlice(alloc, esc[0..]) catch return AgentMemoryError.OutOfMemory;
        } else {
            out.append(alloc, c) catch return AgentMemoryError.OutOfMemory;
        }
        i += 1;
    }
    out.append(alloc, '"') catch return AgentMemoryError.OutOfMemory;
}

fn hexDigitValue(b: u8): u8? {
    if (b >= '0' && b <= '9') return b - '0';
    if (b >= 'a' && b <= 'f') return b - 'a' + 10;
    if (b >= 'A' && b <= 'F') return b - 'A' + 10;
    return null;
}

fn appendUtf8Codepoint(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), cp: u21): void! {
    let buf: [4]u8 = [0; 4];
    const len = std.unicode.utf8Encode(cp, buf[0..]) catch return AgentMemoryError.InvalidJson;
    out.appendSlice(alloc, buf[0..len]) catch return AgentMemoryError.OutOfMemory;
}

struct JsonCursor {
    src: []const u8,
    pos: usize = 0,

    fn skipWs(*_) {
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
                _.pos += 1;
            } else {
                break;
            }
        }
    }

    fn expectByte(*_, expected: u8): void! {
        _.skipWs();
        if (_.pos >= _.src.len || _.src[_.pos] != expected) {
            return AgentMemoryError.InvalidJson;
        }
        _.pos += 1;
    }

    fn parseHex4(*_): u16! {
        if (_.pos + 4 > _.src.len) {
            return AgentMemoryError.InvalidJson;
        }
        let val: u16 = 0;
        let k: usize = 0;
        while (k < 4) {
            const d = hexDigitValue(_.src[_.pos + k]) orelse return AgentMemoryError.InvalidJson;
            val = (val << 4) | (d as u16);
            k += 1;
        }
        _.pos += 4;
        return val;
    }

    fn parseStringAlloc(*_, alloc: std.mem.Allocator): []u8! {
        _.skipWs();
        if (_.pos >= _.src.len || _.src[_.pos] != '"') {
            return AgentMemoryError.InvalidJson;
        }
        _.pos += 1;

        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);

        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if (c == '"') {
                _.pos += 1;
                return out.toOwnedSlice(alloc) catch return AgentMemoryError.OutOfMemory;
            }
            if (c < 0x20) {
                return AgentMemoryError.InvalidJson;
            }
            if (c == '\\') {
                _.pos += 1;
                if (_.pos >= _.src.len) {
                    return AgentMemoryError.InvalidJson;
                }
                const esc = _.src[_.pos];
                _.pos += 1;
                if (esc == '"') {
                    out.append(alloc, '"') catch return AgentMemoryError.OutOfMemory;
                } else if (esc == '\\') {
                    out.append(alloc, '\\') catch return AgentMemoryError.OutOfMemory;
                } else if (esc == '/') {
                    out.append(alloc, '/') catch return AgentMemoryError.OutOfMemory;
                } else if (esc == 'b') {
                    out.append(alloc, 0x08) catch return AgentMemoryError.OutOfMemory;
                } else if (esc == 'f') {
                    out.append(alloc, 0x0C) catch return AgentMemoryError.OutOfMemory;
                } else if (esc == 'n') {
                    out.append(alloc, '\n') catch return AgentMemoryError.OutOfMemory;
                } else if (esc == 'r') {
                    out.append(alloc, '\r') catch return AgentMemoryError.OutOfMemory;
                } else if (esc == 't') {
                    out.append(alloc, '\t') catch return AgentMemoryError.OutOfMemory;
                } else if (esc == 'u') {
                    const hi_unit = _.parseHex4()?;
                    if (hi_unit >= 0xD800 && hi_unit <= 0xDBFF) {
                        if (_.pos + 2 > _.src.len || _.src[_.pos] != '\\' || _.src[_.pos + 1] != 'u') {
                            return AgentMemoryError.InvalidJson;
                        }
                        _.pos += 2;
                        const lo_unit = _.parseHex4()?;
                        if (lo_unit < 0xDC00 || lo_unit > 0xDFFF) {
                            return AgentMemoryError.InvalidJson;
                        }
                        const cp_u32: u32 = 0x10000 + (((hi_unit - 0xD800) as u32) << 10) + ((lo_unit - 0xDC00) as u32);
                        appendUtf8Codepoint(alloc, *out, cp_u32 as u21)?;
                    } else if (hi_unit >= 0xDC00 && hi_unit <= 0xDFFF) {
                        return AgentMemoryError.InvalidJson;
                    } else {
                        appendUtf8Codepoint(alloc, *out, hi_unit as u21)?;
                    }
                } else {
                    return AgentMemoryError.InvalidJson;
                }
            } else {
                out.append(alloc, c) catch return AgentMemoryError.OutOfMemory;
                _.pos += 1;
            }
        }
        return AgentMemoryError.InvalidJson;
    }

    fn parseU64(*_): u64! {
        _.skipWs();
        if (_.pos >= _.src.len) {
            return AgentMemoryError.InvalidJson;
        }
        const start = _.pos;
        let val: u64 = 0;
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if (c < '0' || c > '9') {
                break;
            }
            const digit = (c - '0') as u64;
            const max_div: u64 = (std.math.maxInt(u64) - digit) / 10;
            if (val > max_div) {
                return AgentMemoryError.InvalidJson;
            }
            val = val * 10 + digit;
            _.pos += 1;
        }
        if (_.pos == start) {
            return AgentMemoryError.InvalidJson;
        }
        return val;
    }

    fn parseI64(*_): i64! {
        _.skipWs();
        if (_.pos >= _.src.len) {
            return AgentMemoryError.InvalidJson;
        }
        let neg = false;
        if (_.src[_.pos] == '-') {
            neg = true;
            _.pos += 1;
        }
        const mag = _.parseU64()?;
        if (!neg) {
            if (mag > (std.math.maxInt(i64) as u64)) {
                return AgentMemoryError.InvalidJson;
            }
            return mag as i64;
        }
        const min_abs: u64 = (std.math.maxInt(i64) as u64) + 1;
        if (mag > min_abs) {
            return AgentMemoryError.InvalidJson;
        }
        if (mag == min_abs) {
            return std.math.minInt(i64);
        }
        return -(mag as i64);
    }

    fn parseF32(*_): f32! {
        _.skipWs();
        const start = _.pos;
        if (_.pos < _.src.len && _.src[_.pos] == '-') {
            _.pos += 1;
        }
        let has_digit = false;
        while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') {
            has_digit = true;
            _.pos += 1;
        }
        if (_.pos < _.src.len && _.src[_.pos] == '.') {
            _.pos += 1;
            let frac_digits = false;
            while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') {
                frac_digits = true;
                _.pos += 1;
            }
            if (!frac_digits) {
                return AgentMemoryError.InvalidJson;
            }
        }
        if (!has_digit) {
            return AgentMemoryError.InvalidJson;
        }
        if (_.pos < _.src.len && (_.src[_.pos] == 'e' || _.src[_.pos] == 'E')) {
            _.pos += 1;
            if (_.pos < _.src.len && (_.src[_.pos] == '+' || _.src[_.pos] == '-')) {
                _.pos += 1;
            }
            let exp_digits = false;
            while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') {
                exp_digits = true;
                _.pos += 1;
            }
            if (!exp_digits) {
                return AgentMemoryError.InvalidJson;
            }
        }
        const slice = _.src[start.._.pos];
        const parsed = std.fmt.parseFloat(f32, slice) catch return AgentMemoryError.InvalidJson;
        if (!isValidF32(parsed)) {
            return AgentMemoryError.InvalidJson;
        }
        return parsed;
    }

    fn parseF32ArrayAlloc(*_, alloc: std.mem.Allocator): []f32! {
        _.expectByte('[')?;
        _.skipWs();
        let out: std.ArrayListUnmanaged(f32) = .empty;
        errdefer out.deinit(alloc);

        if (_.pos < _.src.len && _.src[_.pos] == ']') {
            _.pos += 1;
            return out.toOwnedSlice(alloc) catch return AgentMemoryError.OutOfMemory;
        }

        while (true) {
            const v = _.parseF32()?;
            out.append(alloc, v) catch return AgentMemoryError.OutOfMemory;
            _.skipWs();
            if (_.pos >= _.src.len) {
                return AgentMemoryError.InvalidJson;
            }
            if (_.src[_.pos] == ',') {
                _.pos += 1;
                continue;
            }
            if (_.src[_.pos] == ']') {
                _.pos += 1;
                return out.toOwnedSlice(alloc) catch return AgentMemoryError.OutOfMemory;
            }
            return AgentMemoryError.InvalidJson;
        }
    }

    fn skipString(*_): void! {
        _.expectByte('"')?;
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if (c == '"') {
                _.pos += 1;
                return;
            }
            if (c < 0x20) {
                return AgentMemoryError.InvalidJson;
            }
            if (c == '\\') {
                _.pos += 2;
                if (_.pos > _.src.len) {
                    return AgentMemoryError.InvalidJson;
                }
            } else {
                _.pos += 1;
            }
        }
        return AgentMemoryError.InvalidJson;
    }

    fn skipValue(*_, depth: usize): void! {
        if (depth > MAX_JSON_DEPTH) {
            return AgentMemoryError.InvalidJson;
        }
        _.skipWs();
        if (_.pos >= _.src.len) {
            return AgentMemoryError.InvalidJson;
        }
        const c = _.src[_.pos];
        if (c == '"') {
            _.skipString()?;
            return;
        }
        if (c == '{') {
            _.pos += 1;
            _.skipWs();
            if (_.pos < _.src.len && _.src[_.pos] == '}') {
                _.pos += 1;
                return;
            }
            while (true) {
                _.skipString()?;
                _.expectByte(':')?;
                _.skipValue(depth + 1)?;
                _.skipWs();
                if (_.pos >= _.src.len) return AgentMemoryError.InvalidJson;
                if (_.src[_.pos] == ',') {
                    _.pos += 1;
                    continue;
                }
                if (_.src[_.pos] == '}') {
                    _.pos += 1;
                    return;
                }
                return AgentMemoryError.InvalidJson;
            }
        }
        if (c == '[') {
            _.pos += 1;
            _.skipWs();
            if (_.pos < _.src.len && _.src[_.pos] == ']') {
                _.pos += 1;
                return;
            }
            while (true) {
                _.skipValue(depth + 1)?;
                _.skipWs();
                if (_.pos >= _.src.len) return AgentMemoryError.InvalidJson;
                if (_.src[_.pos] == ',') {
                    _.pos += 1;
                    continue;
                }
                if (_.src[_.pos] == ']') {
                    _.pos += 1;
                    return;
                }
                return AgentMemoryError.InvalidJson;
            }
        }
        if (_.pos + 4 <= _.src.len && std.mem.eql(u8, _.src[_.pos .. _.pos + 4], "true")) {
            _.pos += 4;
            return;
        }
        if (_.pos + 5 <= _.src.len && std.mem.eql(u8, _.src[_.pos .. _.pos + 5], "false")) {
            _.pos += 5;
            return;
        }
        if (_.pos + 4 <= _.src.len && std.mem.eql(u8, _.src[_.pos .. _.pos + 4], "null")) {
            _.pos += 4;
            return;
        }
        * = _.parseF32()?;
    }
}

// ============================================================================
// 3. MemoryStore (Tenant-Isolated Hybrid BM25 + Cosine Vector + RRF + Zstd)
// ============================================================================

pub struct MemoryStore {
    alloc: std.mem.Allocator,
    items: std.ArrayListUnmanaged(StoredMemoryItem) = .empty,
    next_id: u64 = 1,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): MemoryStore {
        return MemoryStore {
            alloc: alloc,
            items: .empty,
            next_id: 1,
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.items.items.len) {
                _.items.items[i].deinit(_.alloc);
                i += 1;
            }
            _.items.deinit(_.alloc);
            _.next_id = 1;
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn count(): usize {
        return _.items.items.len;
    }

    /// Returns total number of stored memories belonging to `tenant_id`.
    pub fn tenantCount(tenant_id: []const u8): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.items.items.len) {
            if (std.mem.eql(u8, _.items.items[i].tenant_id, tenant_id)) {
                total += 1;
            }
            i += 1;
        }
        return total;
    }

    fn findIndexById(id: u64): usize? {
        if (id == 0) {
            return null;
        }
        let i: usize = 0;
        while (i < _.items.items.len) {
            if (_.items.items[i].id == id) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    /// Inserts a new memory record and returns its monotonically assigned `id`.
    pub fn add(
        *_,
        tenant_id: []const u8,
        namespace: []const u8,
        kind: MemoryKind,
        text: []const u8,
        tags: []const u8,
        embedding: []const f32,
        importance: f32,
        created_at_sec: i64,
        ttl_sec: i64,
    ): u64! {
        if (tenant_id.len == 0) {
            return AgentMemoryError.EmptyTenantId;
        }
        if (!isValidF32(importance) || importance < 0.0 || importance > 1.0) {
            return AgentMemoryError.InvalidImportance;
        }
        let e_idx: usize = 0;
        while (e_idx < embedding.len) {
            if (!isValidF32(embedding[e_idx])) {
                return AgentMemoryError.InvalidEmbedding;
            }
            e_idx += 1;
        }

        const owned_tenant = dupeBytes(_.alloc, tenant_id)?;
        errdefer _.alloc.free(owned_tenant);
        const owned_ns = dupeBytes(_.alloc, namespace)?;
        errdefer _.alloc.free(owned_ns);
        const owned_text = dupeBytes(_.alloc, text)?;
        errdefer _.alloc.free(owned_text);
        const owned_tags = dupeBytes(_.alloc, tags)?;
        errdefer _.alloc.free(owned_tags);
        const owned_emb = dupeF32Slice(_.alloc, embedding)?;
        errdefer _.alloc.free(owned_emb);

        const id = _.next_id;
        const stored = StoredMemoryItem {
            id: id,
            tenant_id: owned_tenant,
            namespace: owned_ns,
            kind: kind,
            text: owned_text,
            tags: owned_tags,
            embedding: owned_emb,
            importance: importance,
            created_at_sec: created_at_sec,
            ttl_sec: ttl_sec,
        };
        _.items.append(_.alloc, stored) catch return AgentMemoryError.OutOfMemory;
        _.next_id = id + 1;
        return id;
    }

    /// Convenience helper accepting a `MemoryItem` struct (`id` field is ignored and freshly assigned).
    pub fn addItem(*_, item: MemoryItem): u64! {
        return _.add(
            item.tenant_id,
            item.namespace,
            item.kind,
            item.text,
            item.tags,
            item.embedding,
            item.importance,
            item.created_at_sec,
            item.ttl_sec,
        );
    }

    /// Returns a read-only view of a memory record by `id`, or `null` if not found.
    pub fn get(id: u64): MemoryItem? {
        const idx = _.findIndexById(id) orelse return null;
        return _.items.items[idx].toPublic();
    }

    /// Removes a memory record by `id`. Returns `true` if removed, `false` if not found.
    pub fn remove(*_, id: u64): bool {
        const idx = _.findIndexById(id) orelse return false;
        _.items.items[idx].deinit(_.alloc);
        * = _.items.orderedRemove(idx);
        return true;
    }

    /// Removes all memories whose TTL has expired at `now_sec`. Returns number of pruned records.
    pub fn pruneExpired(*_, now_sec: i64): usize {
        let pruned: usize = 0;
        let write_idx: usize = 0;
        let read_idx: usize = 0;
        while (read_idx < _.items.items.len) {
            if (_.items.items[read_idx].isExpiredAt(now_sec)) {
                _.items.items[read_idx].deinit(_.alloc);
                pruned += 1;
            } else {
                if (write_idx != read_idx) {
                    _.items.items[write_idx] = _.items.items[read_idx];
                }
                write_idx += 1;
            }
            read_idx += 1;
        }
        _.items.items.len = write_idx;
        return pruned;
    }

    /// Hybrid BM25 + dense vector cosine-similarity search fused via Reciprocal Rank Fusion (RRF),
    /// strictly isolated to `opts.tenant_id` (and optional `opts.namespace` / `opts.filter_kind`),
    /// excluding expired records at `opts.now_sec`.
    /// Caller owns the returned slice (`alloc.free`).
    pub fn searchHybrid(alloc: std.mem.Allocator, opts: SearchOptions): []MemoryHit! {
        if (opts.tenant_id.len == 0) {
            return AgentMemoryError.EmptyTenantId;
        }
        if (opts.top_k == 0) {
            return alloc.alloc(MemoryHit, 0) catch return AgentMemoryError.OutOfMemory;
        }

        // 1. Collect strictly tenant-isolated, active (non-expired) candidate indices
        let cand_indices: std.ArrayListUnmanaged(usize) = .empty;
        defer cand_indices.deinit(alloc);

        let i: usize = 0;
        while (i < _.items.items.len) {
            const it = _.items.items[i];
            if (!std.mem.eql(u8, it.tenant_id, opts.tenant_id)) {
                i += 1;
                continue;
            }
            if (opts.namespace.len > 0 && !std.mem.eql(u8, it.namespace, opts.namespace)) {
                i += 1;
                continue;
            }
            if (fk := opts.filter_kind) {
                if (it.kind != fk) {
                    i += 1;
                    continue;
                }
            }
            if (it.isExpiredAt(opts.now_sec)) {
                i += 1;
                continue;
            }
            cand_indices.append(alloc, i) catch return AgentMemoryError.OutOfMemory;
            i += 1;
        }

        const n_docs = cand_indices.items.len;
        if (n_docs == 0) {
            return alloc.alloc(MemoryHit, 0) catch return AgentMemoryError.OutOfMemory;
        }

        // Per-candidate score/rank arrays
        let bm25_scores = alloc.alloc(f64, n_docs) catch return AgentMemoryError.OutOfMemory;
        defer alloc.free(bm25_scores);
        let vec_scores = alloc.alloc(f64, n_docs) catch return AgentMemoryError.OutOfMemory;
        defer alloc.free(vec_scores);
        let bm25_ranks = alloc.alloc(usize, n_docs) catch return AgentMemoryError.OutOfMemory;
        defer alloc.free(bm25_ranks);
        let vec_ranks = alloc.alloc(usize, n_docs) catch return AgentMemoryError.OutOfMemory;
        defer alloc.free(vec_ranks);

        let c_idx: usize = 0;
        while (c_idx < n_docs) {
            bm25_scores[c_idx] = 0.0;
            vec_scores[c_idx] = 0.0;
            bm25_ranks[c_idx] = 0;
            vec_ranks[c_idx] = 0;
            c_idx += 1;
        }

        // 2. BM25 scoring over scoped active documents
        let query_tokens = TokenList {};
        defer query_tokens.deinit(alloc);
        if (opts.query_text.len > 0) {
            query_tokens.appendFromText(alloc, opts.query_text, true)?;
        }

        const has_text_query = query_tokens.count() > 0;
        const has_vec_query = opts.query_embedding.len > 0;

        if (has_text_query) {
            let doc_tokens = alloc.alloc(TokenList, n_docs) catch return AgentMemoryError.OutOfMemory;
            let init_d: usize = 0;
            while (init_d < n_docs) {
                doc_tokens[init_d] = TokenList {};
                init_d += 1;
            }
            defer {
                let fd: usize = 0;
                while (fd < n_docs) {
                    doc_tokens[fd].deinit(alloc);
                    fd += 1;
                }
                alloc.free(doc_tokens);
            }

            let total_doc_len: usize = 0;
            let d: usize = 0;
            while (d < n_docs) {
                const it = _.items.items[cand_indices.items[d]];
                doc_tokens[d].appendFromText(alloc, it.text, false)?;
                if (it.tags.len > 0) {
                    doc_tokens[d].appendFromText(alloc, it.tags, false)?;
                }
                total_doc_len += doc_tokens[d].count();
                d += 1;
            }

            const avgdl: f64 = if (total_doc_len > 0) (total_doc_len as f64) / (n_docs as f64) else 1.0;
            const k1 = if (opts.bm25_k1 >= 0.0) opts.bm25_k1 else DEFAULT_BM25_K1;
            const b = if (opts.bm25_b >= 0.0 && opts.bm25_b <= 1.0) opts.bm25_b else DEFAULT_BM25_B;
            const n_f64 = n_docs as f64;

            let q_idx: usize = 0;
            while (q_idx < query_tokens.count()) {
                const term = query_tokens.tokenAt(q_idx);

                // Document frequency df(term)
                let df: usize = 0;
                let di: usize = 0;
                while (di < n_docs) {
                    if (doc_tokens[di].contains(term)) {
                        df += 1;
                    }
                    di += 1;
                }

                if (df > 0) {
                    const df_f64 = df as f64;
                    // Lucene non-negative BM25 IDF
                    const idf = @log(1.0 + (n_f64 - df_f64 + 0.5) / (df_f64 + 0.5));

                    let dj: usize = 0;
                    while (dj < n_docs) {
                        const tf: usize = doc_tokens[dj].countOccurrences(term);
                        if (tf > 0) {
                            const tf_f64: f64 = tf as f64;
                            const dl: usize = doc_tokens[dj].count();
                            const dl_f64: f64 = dl as f64;
                            const denom = tf_f64 + k1 * (1.0 - b + b * (dl_f64 / avgdl));
                            bm25_scores[dj] += idf * (tf_f64 * (k1 + 1.0)) / denom;
                        }
                        dj += 1;
                    }
                }
                q_idx += 1;
            }

            // Rank BM25 matches (score > 0.0)
            let bm25_ranked: std.ArrayListUnmanaged(RankedEntry) = .empty;
            defer bm25_ranked.deinit(alloc);
            let bi: usize = 0;
            while (bi < n_docs) {
                if (bm25_scores[bi] > 0.0) {
                    bm25_ranked.append(alloc, RankedEntry {
                        cand_idx: bi,
                        id: _.items.items[cand_indices.items[bi]].id,
                        score: bm25_scores[bi],
                    }) catch return AgentMemoryError.OutOfMemory;
                }
                bi += 1;
            }
            sortRankedDesc(bm25_ranked.items);
            let br: usize = 0;
            while (br < bm25_ranked.items.len) {
                bm25_ranks[bm25_ranked.items[br].cand_idx] = br + 1;
                br += 1;
            }
        }

        // 3. Dense vector cosine similarity scoring & ranking
        if (has_vec_query) {
            let vec_ranked: std.ArrayListUnmanaged(RankedEntry) = .empty;
            defer vec_ranked.deinit(alloc);
            let vi: usize = 0;
            while (vi < n_docs) {
                const it = _.items.items[cand_indices.items[vi]];
                if (it.embedding.len == opts.query_embedding.len) {
                    const sim = cosineSimilarity(opts.query_embedding, it.embedding);
                    vec_scores[vi] = sim;
                    if (sim > 0.0) {
                        vec_ranked.append(alloc, RankedEntry {
                            cand_idx: vi,
                            id: it.id,
                            score: sim,
                        }) catch return AgentMemoryError.OutOfMemory;
                    }
                }
                vi += 1;
            }
            sortRankedDesc(vec_ranked.items);
            let vr: usize = 0;
            while (vr < vec_ranked.items.len) {
                vec_ranks[vec_ranked.items[vr].cand_idx] = vr + 1;
                vr += 1;
            }
        }

        // 4. Reciprocal Rank Fusion (RRF) + optional recency & importance boost
        const rrf_k = if (opts.rrf_k > 0.0) opts.rrf_k else DEFAULT_RRF_K;
        const boost_scale = 1.0 / (rrf_k + 1.0);
        const browse_mode = !has_text_query && !has_vec_query;

        let hits: std.ArrayListUnmanaged(MemoryHit) = .empty;
        defer hits.deinit(alloc);

        let hi: usize = 0;
        while (hi < n_docs) {
            const b_rank: usize = bm25_ranks[hi];
            const v_rank: usize = vec_ranks[hi];
            if (!browse_mode && b_rank == 0 && v_rank == 0) {
                hi += 1;
                continue;
            }

            const it = _.items.items[cand_indices.items[hi]];
            let rrf_score: f64 = 0.0;
            if (b_rank > 0) {
                rrf_score += 1.0 / (rrf_k + (b_rank as f64));
            }
            if (v_rank > 0) {
                rrf_score += 1.0 / (rrf_k + (v_rank as f64));
            }

            const rec_score = computeRecencyDecay(it.created_at_sec, opts.now_sec, opts.recency_half_life_sec);
            const imp_score = it.importance as f64;
            const boost = (opts.recency_weight * rec_score + opts.importance_weight * imp_score) * boost_scale;
            const final_score = rrf_score + boost;

            hits.append(alloc, MemoryHit {
                id: it.id,
                item: it.toPublic(),
                score: final_score,
                bm25_score: bm25_scores[hi],
                vector_score: vec_scores[hi],
                bm25_rank: b_rank,
                vector_rank: v_rank,
                recency_score: rec_score,
                importance_score: imp_score,
            }) catch return AgentMemoryError.OutOfMemory;
            hi += 1;
        }

        sortHitsDesc(hits.items);

        const out_len = if (hits.items.len < opts.top_k) hits.items.len else opts.top_k;
        let result = alloc.alloc(MemoryHit, out_len) catch return AgentMemoryError.OutOfMemory;
        let ri: usize = 0;
        while (ri < out_len) {
            result[ri] = hits.items[ri];
            ri += 1;
        }
        return result;
    }

    // ------------------------------------------------------------------------
    // 4. Lossless JSON & Zstd 0B-Hibernation Snapshot Persistence
    // ------------------------------------------------------------------------

    /// Serializes the full `MemoryStore` (including dense `f32` embeddings) into RFC 8259 JSON.
    /// Caller owns the returned slice (`alloc.free`).
    pub fn exportJson(alloc: std.mem.Allocator): []u8! {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);

        out.appendSlice(alloc, "{\"version\":") catch return AgentMemoryError.OutOfMemory;
        appendU64Str(alloc, *out, AGENT_MEMORY_SCHEMA_VERSION as u64)?;
        out.appendSlice(alloc, ",\"next_id\":") catch return AgentMemoryError.OutOfMemory;
        appendU64Str(alloc, *out, _.next_id)?;
        out.appendSlice(alloc, ",\"items\":[") catch return AgentMemoryError.OutOfMemory;

        let i: usize = 0;
        while (i < _.items.items.len) {
            if (i > 0) {
                out.append(alloc, ',') catch return AgentMemoryError.OutOfMemory;
            }
            const it = _.items.items[i];
            out.appendSlice(alloc, "{\"id\":") catch return AgentMemoryError.OutOfMemory;
            appendU64Str(alloc, *out, it.id)?;
            out.appendSlice(alloc, ",\"tenant_id\":") catch return AgentMemoryError.OutOfMemory;
            appendJsonEscapedString(alloc, *out, it.tenant_id)?;
            out.appendSlice(alloc, ",\"namespace\":") catch return AgentMemoryError.OutOfMemory;
            appendJsonEscapedString(alloc, *out, it.namespace)?;
            out.appendSlice(alloc, ",\"kind\":") catch return AgentMemoryError.OutOfMemory;
            appendJsonEscapedString(alloc, *out, memoryKindToString(it.kind))?;
            out.appendSlice(alloc, ",\"text\":") catch return AgentMemoryError.OutOfMemory;
            appendJsonEscapedString(alloc, *out, it.text)?;
            out.appendSlice(alloc, ",\"tags\":") catch return AgentMemoryError.OutOfMemory;
            appendJsonEscapedString(alloc, *out, it.tags)?;
            out.appendSlice(alloc, ",\"embedding\":[") catch return AgentMemoryError.OutOfMemory;
            let e: usize = 0;
            while (e < it.embedding.len) {
                if (e > 0) {
                    out.append(alloc, ',') catch return AgentMemoryError.OutOfMemory;
                }
                appendF32Str(alloc, *out, it.embedding[e])?;
                e += 1;
            }
            out.appendSlice(alloc, "],\"importance\":") catch return AgentMemoryError.OutOfMemory;
            appendF32Str(alloc, *out, it.importance)?;
            out.appendSlice(alloc, ",\"created_at_sec\":") catch return AgentMemoryError.OutOfMemory;
            appendI64Str(alloc, *out, it.created_at_sec)?;
            out.appendSlice(alloc, ",\"ttl_sec\":") catch return AgentMemoryError.OutOfMemory;
            appendI64Str(alloc, *out, it.ttl_sec)?;
            out.append(alloc, '}') catch return AgentMemoryError.OutOfMemory;
            i += 1;
        }

        out.appendSlice(alloc, "]}") catch return AgentMemoryError.OutOfMemory;
        return out.toOwnedSlice(alloc) catch return AgentMemoryError.OutOfMemory;
    }

    static fn parseItemObject(alloc: std.mem.Allocator, cur: *JsonCursor): StoredMemoryItem! {
        cur.expectByte('{')?;
        cur.skipWs();
        if (cur.pos >= cur.src.len) {
            return AgentMemoryError.InvalidJson;
        }

        let id: u64 = 0;
        let has_id = false;
        let tenant_id = dupeBytes(alloc, "")?;
        errdefer alloc.free(tenant_id);
        let namespace = dupeBytes(alloc, "")?;
        errdefer alloc.free(namespace);
        let kind = MemoryKind.Fact;
        let text = dupeBytes(alloc, "")?;
        errdefer alloc.free(text);
        let tags = dupeBytes(alloc, "")?;
        errdefer alloc.free(tags);
        let embedding = dupeF32Slice(alloc, EMPTY_F32_BUF[0..0])?;
        errdefer alloc.free(embedding);
        let importance: f32 = 0.5;
        let created_at_sec: i64 = 0;
        let ttl_sec: i64 = 0;

        if (cur.src[cur.pos] != '}') {
            while (true) {
                const key = cur.parseStringAlloc(alloc)?;
                defer alloc.free(key);
                cur.expectByte(':')?;

                if (std.mem.eql(u8, key, "id")) {
                    id = cur.parseU64()?;
                    has_id = true;
                } else if (std.mem.eql(u8, key, "tenant_id")) {
                    const s = cur.parseStringAlloc(alloc)?;
                    alloc.free(tenant_id);
                    tenant_id = s;
                } else if (std.mem.eql(u8, key, "namespace")) {
                    const s = cur.parseStringAlloc(alloc)?;
                    alloc.free(namespace);
                    namespace = s;
                } else if (std.mem.eql(u8, key, "kind")) {
                    const ks = cur.parseStringAlloc(alloc)?;
                    defer alloc.free(ks);
                    kind = memoryKindFromString(ks)?;
                } else if (std.mem.eql(u8, key, "text")) {
                    const s = cur.parseStringAlloc(alloc)?;
                    alloc.free(text);
                    text = s;
                } else if (std.mem.eql(u8, key, "tags")) {
                    const s = cur.parseStringAlloc(alloc)?;
                    alloc.free(tags);
                    tags = s;
                } else if (std.mem.eql(u8, key, "embedding")) {
                    const arr = cur.parseF32ArrayAlloc(alloc)?;
                    alloc.free(embedding);
                    embedding = arr;
                } else if (std.mem.eql(u8, key, "importance")) {
                    importance = cur.parseF32()?;
                } else if (std.mem.eql(u8, key, "created_at_sec")) {
                    created_at_sec = cur.parseI64()?;
                } else if (std.mem.eql(u8, key, "ttl_sec")) {
                    ttl_sec = cur.parseI64()?;
                } else {
                    cur.skipValue(0)?;
                }

                cur.skipWs();
                if (cur.pos >= cur.src.len) {
                    return AgentMemoryError.InvalidJson;
                }
                if (cur.src[cur.pos] == ',') {
                    cur.pos += 1;
                    continue;
                }
                if (cur.src[cur.pos] == '}') {
                    cur.pos += 1;
                    break;
                }
                return AgentMemoryError.InvalidJson;
            }
        } else {
            cur.pos += 1;
        }

        if (!has_id || id == 0) {
            return AgentMemoryError.InvalidSnapshot;
        }
        if (tenant_id.len == 0) {
            return AgentMemoryError.EmptyTenantId;
        }
        if (!isValidF32(importance) || importance < 0.0 || importance > 1.0) {
            return AgentMemoryError.InvalidImportance;
        }

        return StoredMemoryItem {
            id: id,
            tenant_id: tenant_id,
            namespace: namespace,
            kind: kind,
            text: text,
            tags: tags,
            embedding: embedding,
            importance: importance,
            created_at_sec: created_at_sec,
            ttl_sec: ttl_sec,
        };
    }

    /// Reconstructs a `MemoryStore` from an RFC 8259 JSON snapshot.
    pub static fn importJson(alloc: std.mem.Allocator, json: []const u8): MemoryStore! {
        let cur = JsonCursor { src: json, pos: 0 };
        cur.expectByte('{')?;
        cur.skipWs();
        if (cur.pos >= cur.src.len) {
            return AgentMemoryError.InvalidJson;
        }

        let store = MemoryStore.init(alloc);
        errdefer store.deinit();

        let has_items = false;
        let parsed_next_id: u64 = 1;

        if (cur.src[cur.pos] != '}') {
            while (true) {
                const key = cur.parseStringAlloc(alloc)?;
                defer alloc.free(key);
                cur.expectByte(':')?;

                if (std.mem.eql(u8, key, "version")) {
                    const ver = cur.parseU64()?;
                    if (ver != (AGENT_MEMORY_SCHEMA_VERSION as u64)) {
                        return AgentMemoryError.InvalidSnapshot;
                    }
                } else if (std.mem.eql(u8, key, "next_id")) {
                    parsed_next_id = cur.parseU64()?;
                } else if (std.mem.eql(u8, key, "items")) {
                    has_items = true;
                    cur.expectByte('[')?;
                    cur.skipWs();
                    if (cur.pos < cur.src.len && cur.src[cur.pos] == ']') {
                        cur.pos += 1;
                    } else {
                        while (true) {
                            let item = MemoryStore.parseItemObject(alloc, *cur)?;
                            store.items.append(alloc, item) catch {
                                item.deinit(alloc);
                                return AgentMemoryError.OutOfMemory;
                            };
                            cur.skipWs();
                            if (cur.pos >= cur.src.len) {
                                return AgentMemoryError.InvalidJson;
                            }
                            if (cur.src[cur.pos] == ',') {
                                cur.pos += 1;
                                continue;
                            }
                            if (cur.src[cur.pos] == ']') {
                                cur.pos += 1;
                                break;
                            }
                            return AgentMemoryError.InvalidJson;
                        }
                    }
                } else {
                    cur.skipValue(0)?;
                }

                cur.skipWs();
                if (cur.pos >= cur.src.len) {
                    return AgentMemoryError.InvalidJson;
                }
                if (cur.src[cur.pos] == ',') {
                    cur.pos += 1;
                    continue;
                }
                if (cur.src[cur.pos] == '}') {
                    cur.pos += 1;
                    break;
                }
                return AgentMemoryError.InvalidJson;
            }
        } else {
            cur.pos += 1;
        }

        cur.skipWs();
        if (cur.pos != cur.src.len || !has_items) {
            return AgentMemoryError.InvalidJson;
        }

        let max_id: u64 = 0;
        let i: usize = 0;
        while (i < store.items.items.len) {
            if (store.items.items[i].id > max_id) {
                max_id = store.items.items[i].id;
            }
            i += 1;
        }
        store.next_id = if (parsed_next_id > max_id) parsed_next_id else max_id + 1;
        return store;
    }

    /// Exports a Zstd-compressed snapshot (with XXH64 checksum) for Capdux / SQLite 0B hibernation.
    /// Caller owns the returned slice (`alloc.free`).
    pub fn exportZstdSnapshot(alloc: std.mem.Allocator, level: i32): []u8! {
        const json = _.exportJson(alloc)?;
        defer alloc.free(json);
        return zstdCompressWithLevel(alloc, json, level, true) catch return AgentMemoryError.CompressionFailed;
    }

    /// Restores a `MemoryStore` from a Zstd-compressed hibernation snapshot.
    pub static fn importZstdSnapshot(alloc: std.mem.Allocator, compressed: []const u8): MemoryStore! {
        const json = zstdDecompress(alloc, compressed, DEFAULT_MAX_SNAPSHOT_BYTES) catch return AgentMemoryError.DecompressionFailed;
        defer alloc.free(json);
        return MemoryStore.importJson(alloc, json);
    }
}
