// @cap/tiktoken-lite — Pure-CP multi-language LLM token estimator
// (calibrated for cl100k_base / o200k_base / Claude / DeepSeek across English prose,
// CJK, emoji, and code/JSON) and priority-based PromptBudgetPacker.
// Zero external C/FFI deps, deterministic `~init()` / `deinit()` RAII.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

pub const MESSAGE_OVERHEAD_TOKENS: usize = 4;
pub const REPLY_PRIMING_TOKENS: usize = 3;
pub const DEFAULT_SEPARATOR: []const u8 = "\n\n";

pub err TiktokenError {
    OutOfMemory,
    InvalidSectionId,
    DuplicateSectionId,
}

pub enum ModelEncoding {
    Cl100kBase,
    O200kBase,
    ClaudeApprox,
    DeepSeekApprox,
}

pub enum TruncationMode {
    KeepFullOrDrop,
    TailTrim,
    HeadTrim,
    MiddleOut,
}

pub struct ChatMessage {
    role: []const u8,
    content: []const u8,
    name: ([]const u8)? = null,
}

pub struct BudgetSection {
    id: []const u8,
    priority: i32,
    content: []const u8,
    mode: TruncationMode,
    min_tokens: usize,
}

/// Calibrated fixed-point millitoken weights (1000 = 1.0 token) per encoding.
struct EncodingWeights {
    ascii_word_scale: u64,   // multiplier over base 1000
    cjk_char_mtoks: u64,     // millitokens per CJK ideograph / kana / hangul
    cjk_punct_mtoks: u64,    // millitokens per fullwidth CJK punctuation
    latin_ext_mtoks: u64,    // millitokens per 2-byte UTF-8 char
    other_3byte_mtoks: u64,  // millitokens per other 3-byte UTF-8 char
    emoji_4byte_mtoks: u64,  // millitokens per 4-byte UTF-8 codepoint
    space_group_len: usize,  // consecutive spaces merged into 1 token
}

fn weightsFor(encoding: ModelEncoding): EncodingWeights {
    return switch (encoding) {
        .Cl100kBase => EncodingWeights {
            ascii_word_scale: 1000,
            cjk_char_mtoks: 1500,
            cjk_punct_mtoks: 1050,
            latin_ext_mtoks: 1100,
            other_3byte_mtoks: 1500,
            emoji_4byte_mtoks: 2000,
            space_group_len: 4,
        },
        .O200kBase => EncodingWeights {
            ascii_word_scale: 960,
            cjk_char_mtoks: 1150,
            cjk_punct_mtoks: 1000,
            latin_ext_mtoks: 900,
            other_3byte_mtoks: 1200,
            emoji_4byte_mtoks: 1850,
            space_group_len: 8,
        },
        .ClaudeApprox => EncodingWeights {
            ascii_word_scale: 1050,
            cjk_char_mtoks: 1400,
            cjk_punct_mtoks: 1050,
            latin_ext_mtoks: 1150,
            other_3byte_mtoks: 1450,
            emoji_4byte_mtoks: 2000,
            space_group_len: 4,
        },
        .DeepSeekApprox => EncodingWeights {
            ascii_word_scale: 980,
            cjk_char_mtoks: 1000,
            cjk_punct_mtoks: 1000,
            latin_ext_mtoks: 1000,
            other_3byte_mtoks: 1300,
            emoji_4byte_mtoks: 1900,
            space_group_len: 4,
        },
    };
}

fn isAsciiAlpha(b: u8): bool {
    return (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z');
}

fn isAsciiLower(b: u8): bool {
    return b >= 'a' && b <= 'z';
}

fn isAsciiUpper(b: u8): bool {
    return b >= 'A' && b <= 'Z';
}

fn isAsciiDigit(b: u8): bool {
    return b >= '0' && b <= '9';
}

fn isCjkIdeographOrKanaHangul(cp: u32): bool {
    // CJK Unified Ideographs + Extension A + Compatibility
    if ((cp >= 0x4E00 && cp <= 0x9FFF) || (cp >= 0x3400 && cp <= 0x4DBF) || (cp >= 0xF900 && cp <= 0xFAFF)) {
        return true;
    }
    // Hiragana & Katakana
    if ((cp >= 0x3040 && cp <= 0x309F) || (cp >= 0x30A0 && cp <= 0x30FF)) {
        return true;
    }
    // Hangul Syllables & Jamo
    if ((cp >= 0xAC00 && cp <= 0xD7AF) || (cp >= 0x1100 && cp <= 0x11FF)) {
        return true;
    }
    return false;
}

fn isCjkPunctuation(cp: u32): bool {
    if (cp >= 0x3000 && cp <= 0x303F) {
        return true;
    }
    if (cp >= 0xFF00 && cp <= 0xFFEF) {
        return true;
    }
    return false;
}

/// Checks if a 2-byte or 3-byte ASCII punctuation cluster is a common single BPE token
/// in code/JSON (e.g., `": "`, `", "`, `//`, `=>`, `->`, `===`, `!==`, `...`, `{"`, `"}`).
fn matchPunctCluster(text: []const u8, pos: usize): usize {
    const rem = text.len - pos;
    const c0 = text[pos];

    if (rem >= 3) {
        const c1 = text[pos + 1];
        const c2 = text[pos + 2];
        // JSON key/value separators: `": `, `", `
        if (c0 == '"' && (c1 == ':' || c1 == ',') && c2 == ' ') {
            return 3;
        }
        // Triple code operators: `===`, `!==`, `...`, ```` ``` ````
        if ((c0 == '=' && c1 == '=' && c2 == '=') ||
            (c0 == '!' && c1 == '=' && c2 == '=') ||
            (c0 == '.' && c1 == '.' && c2 == '.') ||
            (c0 == '`' && c1 == '`' && c2 == '`'))
        {
            return 3;
        }
    }

    if (rem >= 2) {
        const c1 = text[pos + 1];
        // JSON/code 2-char clusters
        if ((c0 == ':' && c1 == ' ') ||
            (c0 == ',' && c1 == ' ') ||
            (c0 == '"' && (c1 == ':' || c1 == ',' || c1 == '}' || c1 == ']')) ||
            ((c0 == '{' || c0 == '[') && c1 == '"') ||
            (c0 == '/' && (c1 == '/' || c1 == '*')) ||
            (c0 == '*' && c1 == '/') ||
            (c0 == '=' && (c1 == '>' || c1 == '=')) ||
            (c0 == '-' && (c1 == '>' || c1 == '=')) ||
            (c0 == '!' && c1 == '=') ||
            (c0 == '<' && (c1 == '=' || c1 == '<')) ||
            (c0 == '>' && (c1 == '=' || c1 == '>')) ||
            (c0 == '&' && c1 == '&') ||
            (c0 == '|' && c1 == '|') ||
            (c0 == ':' && c1 == ':') ||
            (c0 == '.' && c1 == '.') ||
            (c0 == '+' && (c1 == '=' || c1 == '+')) ||
            (c0 == '*' && c1 == '=') ||
            (c0 == '/' && c1 == '='))
        {
            return 2;
        }
    }

    return 1;
}

/// Estimates the token count for `text` under `encoding` using a single-pass O(N)
/// UTF-8 scanner calibrated for English prose, code/JSON, CJK, and emoji.
pub fn estimateTokens(encoding: ModelEncoding, text: []const u8): usize {
    if (text.len == 0) {
        return 0;
    }

    const w = weightsFor(encoding);
    let mtoks: u64 = 0;
    let i: usize = 0;

    while (i < text.len) {
        const b = text[i];

        // 1. ASCII fast path (< 0x80)
        if (b < 0x80) {
            // 1a. Newlines (`\n` / `\r\n`): consecutive newlines merge in pairs (`\n\n` = 1 token)
            if (b == '\n' || b == '\r') {
                let nl_count: usize = 0;
                while (i < text.len && (text[i] == '\n' || text[i] == '\r')) {
                    if (text[i] == '\r' && i + 1 < text.len && text[i + 1] == '\n') {
                        i += 2;
                    } else {
                        i += 1;
                    }
                    nl_count += 1;
                }
                const nl_tokens: u64 = ((nl_count + 1) / 2) as u64;
                mtoks += nl_tokens * 1000;
                continue;
            }

            // 1b. Spaces / tabs
            if (b == ' ' || b == '\t') {
                let sp_count: usize = 0;
                while (i < text.len && (text[i] == ' ' || text[i] == '\t')) {
                    sp_count += 1;
                    i += 1;
                }
                // A single space preceding an ASCII word/digit is absorbed by the next BPE token
                if (sp_count == 1 && i < text.len && (isAsciiAlpha(text[i]) || isAsciiDigit(text[i]))) {
                    continue;
                }
                // Indentation / multi-space runs merge into groups of `space_group_len`
                const sp_tokens: u64 = ((sp_count + w.space_group_len - 1) / w.space_group_len) as u64;
                mtoks += sp_tokens * 1000;
                continue;
            }

            // 1c. ASCII words / identifiers (split on camelCase and snake_case)
            if (isAsciiAlpha(b) || b == '_') {
                // Consume optional leading underscores
                if (b == '_') {
                    let u_count: usize = 0;
                    while (i < text.len && text[i] == '_') {
                        u_count += 1;
                        i += 1;
                    }
                    // Single underscore before an identifier segment merges with it (e.g., `_tokens`)
                    if (u_count > 1 || i >= text.len || !isAsciiAlpha(text[i])) {
                        mtoks += (((u_count + 1) / 2) as u64) * 1000;
                        continue;
                    }
                }

                // Scan one camelCase / PascalCase word segment
                const seg_start = i;
                i += 1;
                while (i < text.len && isAsciiAlpha(text[i])) {
                    const prev = text[i - 1];
                    const cur = text[i];
                    // lower -> Upper transition: e.g. `estimate|Message`
                    if (isAsciiLower(prev) && isAsciiUpper(cur)) {
                        break;
                    }
                    // Acronym -> Word transition: e.g. `HTTP|Server`
                    if (isAsciiUpper(prev) && isAsciiUpper(cur) && i + 1 < text.len && isAsciiLower(text[i + 1])) {
                        break;
                    }
                    i += 1;
                }

                const seg_len: u64 = (i - seg_start) as u64;
                // Common English words & identifier segments (<= 8 chars) are typically 1 BPE token;
                // longer words add ~1 token per 4 additional chars.
                let seg_mtoks: u64 = 1000;
                if (seg_len > 8) {
                    seg_mtoks += (seg_len - 8) * 235;
                }
                mtoks += (seg_mtoks * w.ascii_word_scale) / 1000;
                continue;
            }

            // 1d. Digits / numbers: 1 token per 1..3 digits (tiktoken `\p{N}{1,3}`)
            if (isAsciiDigit(b)) {
                let d_count: usize = 0;
                while (i < text.len && isAsciiDigit(text[i])) {
                    d_count += 1;
                    i += 1;
                }
                const d_tokens: u64 = ((d_count + 2) / 3) as u64;
                mtoks += d_tokens * 1000;
                continue;
            }

            // 1e. Code / JSON punctuation clusters
            const cluster_len = matchPunctCluster(text, i);
            i += cluster_len;
            mtoks += 1000;
            continue;
        }

        // 2. Multi-byte UTF-8 decoding (gracefully handles any malformed byte as 1 token)
        if ((b & 0xE0) == 0xC0 && i + 1 < text.len && (text[i + 1] & 0xC0) == 0x80) {
            // 2-byte UTF-8 (Latin Extended, Cyrillic, Greek, Arabic, Hebrew, etc.)
            i += 2;
            mtoks += w.latin_ext_mtoks;
            continue;
        }

        if ((b & 0xF0) == 0xE0 && i + 2 < text.len && (text[i + 1] & 0xC0) == 0x80 && (text[i + 2] & 0xC0) == 0x80) {
            // 3-byte UTF-8 (CJK, Kana, Hangul, symbols)
            const cp: u32 = (((b & 0x0F) as u32) << 12) |
                (((text[i + 1] & 0x3F) as u32) << 6) |
                ((text[i + 2] & 0x3F) as u32);
            i += 3;
            if (isCjkIdeographOrKanaHangul(cp)) {
                mtoks += w.cjk_char_mtoks;
            } else if (isCjkPunctuation(cp)) {
                mtoks += w.cjk_punct_mtoks;
            } else {
                mtoks += w.other_3byte_mtoks;
            }
            continue;
        }

        if ((b & 0xF8) == 0xF0 && i + 3 < text.len && (text[i + 1] & 0xC0) == 0x80 && (text[i + 2] & 0xC0) == 0x80 && (text[i + 3] & 0xC0) == 0x80) {
            // 4-byte UTF-8 (Emoji, supplementary planes)
            i += 4;
            mtoks += w.emoji_4byte_mtoks;
            continue;
        }

        // Malformed UTF-8 byte fallback: advance 1 byte, count as 1 token
        i += 1;
        mtoks += 1000;
    }

    // Round up millitokens to whole tokens (non-empty text always >= 1 token)
    const rounded: usize = ((mtoks + 999) / 1000) as usize;
    return if (rounded == 0) 1 else rounded;
}

/// Estimates token count for a single chat message, including chat framing overhead
/// (`+4` tokens/message + `+3` reply priming, plus `+1` + name tokens when `name` is non-empty).
pub fn estimateMessageTokens(
    encoding: ModelEncoding,
    role: []const u8,
    content: []const u8,
    name: ([]const u8)?,
): usize {
    let total: usize = MESSAGE_OVERHEAD_TOKENS + REPLY_PRIMING_TOKENS;
    total += estimateTokens(encoding, role);
    total += estimateTokens(encoding, content);
    if (n := name) {
        if (n.len > 0) {
            total += 1 + estimateTokens(encoding, n);
        }
    }
    return total;
}

/// Estimates token count for an entire multi-message conversation
/// (`+4` per message, `+3` reply priming once at the end).
pub fn estimateMessagesTokens(
    encoding: ModelEncoding,
    messages: []const ChatMessage,
): usize {
    if (messages.len == 0) {
        return 0;
    }
    let total: usize = REPLY_PRIMING_TOKENS;
    let i: usize = 0;
    while (i < messages.len) {
        const m = messages[i];
        total += MESSAGE_OVERHEAD_TOKENS;
        total += estimateTokens(encoding, m.role);
        total += estimateTokens(encoding, m.content);
        if (n := m.name) {
            if (n.len > 0) {
                total += 1 + estimateTokens(encoding, n);
            }
        }
        i += 1;
    }
    return total;
}

// ---------------------------------------------------------------------------
// UTF-8-Safe Boundary Helpers & Deterministic Truncation
// ---------------------------------------------------------------------------

/// Floors `pos` down to the nearest valid UTF-8 codepoint boundary `<= pos`.
pub fn utf8FloorBoundary(s: []const u8, pos: usize): usize {
    let p: usize = if (pos > s.len) s.len else pos;
    while (p > 0 && p < s.len && (s[p] & 0xC0) == 0x80) {
        p -= 1;
    }
    return p;
}

/// Ceils `pos` up to the nearest valid UTF-8 codepoint boundary `>= pos`.
pub fn utf8CeilBoundary(s: []const u8, pos: usize): usize {
    let p: usize = if (pos > s.len) s.len else pos;
    while (p < s.len && (s[p] & 0xC0) == 0x80) {
        p += 1;
    }
    return p;
}

/// Finds the longest UTF-8-safe prefix `s[0..cut]` with `estimateTokens(encoding, s[0..cut]) <= max_tokens`.
fn fitPrefixUtf8(encoding: ModelEncoding, s: []const u8, max_tokens: usize): []const u8 {
    if (max_tokens == 0 || s.len == 0) {
        return s[0..0];
    }
    if (estimateTokens(encoding, s) <= max_tokens) {
        return s;
    }

    let lo: usize = 0;
    let hi: usize = s.len;
    let best: usize = 0;

    while (lo <= hi) {
        const mid = lo + (hi - lo) / 2;
        const cut = utf8FloorBoundary(s, mid);
        const toks = estimateTokens(encoding, s[0..cut]);
        if (toks <= max_tokens) {
            best = cut;
            if (mid == s.len) {
                break;
            }
            lo = mid + 1;
        } else {
            if (mid == 0) {
                break;
            }
            hi = mid - 1;
        }
    }

    return s[0..best];
}

/// Finds the longest UTF-8-safe suffix `s[cut..s.len]` with `estimateTokens(encoding, s[cut..s.len]) <= max_tokens`.
fn fitSuffixUtf8(encoding: ModelEncoding, s: []const u8, max_tokens: usize): []const u8 {
    if (max_tokens == 0 || s.len == 0) {
        return s[s.len..s.len];
    }
    if (estimateTokens(encoding, s) <= max_tokens) {
        return s;
    }

    let lo: usize = 0;
    let hi: usize = s.len;
    let best: usize = s.len;

    while (lo <= hi) {
        const mid = lo + (hi - lo) / 2;
        const cut = utf8CeilBoundary(s, mid);
        const toks = estimateTokens(encoding, s[cut..s.len]);
        if (toks <= max_tokens) {
            best = cut;
            if (mid == 0) {
                break;
            }
            hi = mid - 1;
        } else {
            if (mid == s.len) {
                break;
            }
            lo = mid + 1;
        }
    }

    return s[best..s.len];
}

fn dupeBytes(alloc: std.mem.Allocator, s: []const u8): []u8! {
    return unsafe { alloc.dupe(u8, s) } catch return TiktokenError.OutOfMemory;
}

fn freeBytes(alloc: std.mem.Allocator, s: []u8) {
    unsafe {
        alloc.free(s);
    }
}

/// Formats `head + "\n... [truncated N tokens] ...\n" + tail` fitting strictly within `max_tokens`.
fn buildMiddleOut(
    alloc: std.mem.Allocator,
    encoding: ModelEncoding,
    content: []const u8,
    orig_tokens: usize,
    max_tokens: usize,
): []u8! {
    let marker_buf: [64]u8 = undefined;
    const upper_marker = std.fmt.bufPrint(&marker_buf, "\n... [truncated {d} tokens] ...\n", .{orig_tokens}) catch "\n... [truncated] ...\n";
    const marker_tokens = estimateTokens(encoding, upper_marker);

    // If budget is too tight for marker + head + tail, gracefully fall back to TailTrim
    if (max_tokens <= marker_tokens + 2) {
        const pref = fitPrefixUtf8(encoding, content, max_tokens);
        return dupeBytes(alloc, pref);
    }

    let content_budget: usize = max_tokens - marker_tokens;
    let attempt: usize = 0;

    while (attempt < 4) {
        const head_budget = (content_budget + 1) / 2;
        const tail_budget = content_budget - head_budget;

        let head = fitPrefixUtf8(encoding, content, head_budget);
        let tail = fitSuffixUtf8(encoding, content, tail_budget);

        // Guard against overlap on very short strings
        if (head.len + tail.len >= content.len) {
            const safe_tail_start = utf8CeilBoundary(content, head.len);
            tail = content[safe_tail_start..content.len];
        }

        const kept_tokens = estimateTokens(encoding, head) + estimateTokens(encoding, tail);
        const dropped_tokens: usize = if (orig_tokens > kept_tokens) orig_tokens - kept_tokens else 1;
        const marker = std.fmt.bufPrint(&marker_buf, "\n... [truncated {d} tokens] ...\n", .{dropped_tokens}) catch "\n... [truncated] ...\n";

        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        out.appendSlice(head) catch return TiktokenError.OutOfMemory;
        out.appendSlice(marker) catch return TiktokenError.OutOfMemory;
        out.appendSlice(tail) catch return TiktokenError.OutOfMemory;

        if (estimateTokens(encoding, out.items) <= max_tokens) {
            return out.toOwnedSlice() catch return TiktokenError.OutOfMemory;
        }

        out.deinit();
        if (content_budget <= 2) {
            break;
        }
        content_budget -= 1;
        attempt += 1;
    }

    const fallback = fitPrefixUtf8(encoding, content, max_tokens);
    return dupeBytes(alloc, fallback);
}

// ---------------------------------------------------------------------------
// Priority-Based PromptBudgetPacker & PackedPrompt (RAII)
// ---------------------------------------------------------------------------

struct StoredSection {
    id: []u8,
    priority: i32,
    content: []u8,
    mode: TruncationMode,
    min_tokens: usize,
    insertion_order: usize,

    fn deinit(*_, alloc: std.mem.Allocator) {
        freeBytes(alloc, _.id);
        freeBytes(alloc, _.content);
    }
}

/// Owned result returned by `PromptBudgetPacker.pack(...)`.
/// Implements deterministic `~init()` / `deinit()` RAII.
pub struct PackedPrompt {
    alloc: std.mem.Allocator,
    text: []u8,
    total_tokens: usize,
    included_count: usize,
    truncated_count: usize,
    dropped_count: usize,
    active: bool = true,

    ~init() {
        if (_.active) {
            freeBytes(_.alloc, _.text);
            _.text = _.text[0..0];
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }
}

/// Priority-based prompt budget packer with deterministic UTF-8-safe truncation
/// and `~init()` / `deinit()` RAII.
pub struct PromptBudgetPacker {
    alloc: std.mem.Allocator,
    encoding: ModelEncoding,
    separator: []u8,
    sections: ManagedVec<StoredSection>,
    next_order: usize = 0,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator, encoding: ModelEncoding): PromptBudgetPacker! {
        return PromptBudgetPacker.initWithSeparator(alloc, encoding, DEFAULT_SEPARATOR);
    }

    pub static fn initWithSeparator(
        alloc: std.mem.Allocator,
        encoding: ModelEncoding,
        separator: []const u8,
    ): PromptBudgetPacker! {
        const sep_copy = dupeBytes(alloc, separator)?;
        return PromptBudgetPacker {
            alloc: alloc,
            encoding: encoding,
            separator: sep_copy,
            sections: ManagedVec<StoredSection>.init(alloc),
            next_order: 0,
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.sections.items.len) {
                _.sections.items[i].deinit(_.alloc);
                i += 1;
            }
            _.sections.deinit();
            freeBytes(_.alloc, _.separator);
            _.separator = _.separator[0..0];
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn sectionCount(): usize {
        return _.sections.items.len;
    }

    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.sections.items.len) {
            _.sections.items[i].deinit(_.alloc);
            i += 1;
        }
        _.sections.clearRetainingCapacity();
        _.next_order = 0;
    }

    /// Registers a prompt section with priority (lower number = higher importance),
    /// truncation mode, and minimum token threshold. Clones `id` and `content`.
    pub fn addSection(
        *_,
        id: []const u8,
        priority: i32,
        content: []const u8,
        mode: TruncationMode,
        min_tokens: usize,
    ): void! {
        if (id.len == 0) {
            return TiktokenError.InvalidSectionId;
        }
        let i: usize = 0;
        while (i < _.sections.items.len) {
            if (std.mem.eql(u8, _.sections.items[i].id, id)) {
                return TiktokenError.DuplicateSectionId;
            }
            i += 1;
        }

        const id_copy = dupeBytes(_.alloc, id)?;
        errdefer freeBytes(_.alloc, id_copy);
        const content_copy = dupeBytes(_.alloc, content)?;
        errdefer freeBytes(_.alloc, content_copy);

        _.sections.push(StoredSection {
            id: id_copy,
            priority: priority,
            content: content_copy,
            mode: mode,
            min_tokens: min_tokens,
            insertion_order: _.next_order,
        }) catch return TiktokenError.OutOfMemory;
        _.next_order += 1;
    }

    /// Greedily packs sections in ascending priority order (tie-broken by insertion order),
    /// strictly enforcing `total_tokens <= max_context_tokens - reserve_output_tokens`.
    pub fn pack(
        alloc: std.mem.Allocator,
        max_context_tokens: usize,
        reserve_output_tokens: usize,
    ): PackedPrompt! {
        const n = _.sections.items.len;
        const budget: usize = if (max_context_tokens > reserve_output_tokens)
            max_context_tokens - reserve_output_tokens
        else
            0;

        if (n == 0 || budget == 0) {
            const empty_text = dupeBytes(alloc, "")?;
            return PackedPrompt {
                alloc: alloc,
                text: empty_text,
                total_tokens: 0,
                included_count: 0,
                truncated_count: 0,
                dropped_count: n,
                active: true,
            };
        }

        // Build deterministic priority order: ascending (priority, insertion_order)
        let order = ManagedVec<usize>.init(alloc);
        defer order.deinit();
        order.reserve(n) catch return TiktokenError.OutOfMemory;
        let idx: usize = 0;
        while (idx < n) {
            order.appendAssumeCapacity(idx);
            idx += 1;
        }

        // Insertion sort for stability & zero closure overhead
        let i: usize = 1;
        while (i < n) {
            const key = order.items[i];
            const key_sec = _.sections.items[key];
            let j: usize = i;
            while (j > 0) {
                const prev_sec = _.sections.items[order.items[j - 1]];
                const prev_greater = (prev_sec.priority > key_sec.priority) ||
                    (prev_sec.priority == key_sec.priority && prev_sec.insertion_order > key_sec.insertion_order);
                if (!prev_greater) {
                    break;
                }
                order.items[j] = order.items[j - 1];
                j -= 1;
            }
            order.items[j] = key;
            i += 1;
        }

        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();

        const sep_tokens = estimateTokens(_.encoding, _.separator);
        let used_tokens: usize = 0;
        let included_count: usize = 0;
        let truncated_count: usize = 0;
        let dropped_count: usize = 0;

        let k: usize = 0;
        while (k < n) {
            const sec = _.sections.items[order.items[k]];
            const need_sep = included_count > 0 && _.separator.len > 0;
            const sep_cost: usize = if (need_sep) sep_tokens else 0;

            if (used_tokens + sep_cost >= budget) {
                dropped_count += 1;
                k += 1;
                continue;
            }

            const avail = budget - used_tokens - sep_cost;
            const full_tokens = estimateTokens(_.encoding, sec.content);

            if (full_tokens <= avail) {
                if (need_sep) {
                    out.appendSlice(_.separator) catch return TiktokenError.OutOfMemory;
                }
                out.appendSlice(sec.content) catch return TiktokenError.OutOfMemory;
                used_tokens += sep_cost + full_tokens;
                included_count += 1;
                k += 1;
                continue;
            }

            // Exceeds remaining budget: apply section's TruncationMode
            if (sec.mode == TruncationMode.KeepFullOrDrop) {
                dropped_count += 1;
                k += 1;
                continue;
            }

            if (avail < sec.min_tokens || avail == 0) {
                dropped_count += 1;
                k += 1;
                continue;
            }

            if (sec.mode == TruncationMode.TailTrim) {
                const trimmed = fitPrefixUtf8(_.encoding, sec.content, avail);
                const trimmed_toks = estimateTokens(_.encoding, trimmed);
                if (trimmed.len == 0 || trimmed_toks == 0 || trimmed_toks < sec.min_tokens) {
                    dropped_count += 1;
                } else {
                    if (need_sep) {
                        out.appendSlice(_.separator) catch return TiktokenError.OutOfMemory;
                    }
                    out.appendSlice(trimmed) catch return TiktokenError.OutOfMemory;
                    used_tokens += sep_cost + trimmed_toks;
                    included_count += 1;
                    truncated_count += 1;
                }
            } else if (sec.mode == TruncationMode.HeadTrim) {
                const trimmed = fitSuffixUtf8(_.encoding, sec.content, avail);
                const trimmed_toks = estimateTokens(_.encoding, trimmed);
                if (trimmed.len == 0 || trimmed_toks == 0 || trimmed_toks < sec.min_tokens) {
                    dropped_count += 1;
                } else {
                    if (need_sep) {
                        out.appendSlice(_.separator) catch return TiktokenError.OutOfMemory;
                    }
                    out.appendSlice(trimmed) catch return TiktokenError.OutOfMemory;
                    used_tokens += sep_cost + trimmed_toks;
                    included_count += 1;
                    truncated_count += 1;
                }
            } else {
                // TruncationMode.MiddleOut
                const mid_owned = buildMiddleOut(alloc, _.encoding, sec.content, full_tokens, avail)?;
                defer freeBytes(alloc, mid_owned);
                const mid_toks = estimateTokens(_.encoding, mid_owned);
                if (mid_owned.len == 0 || mid_toks == 0 || mid_toks < sec.min_tokens) {
                    dropped_count += 1;
                } else {
                    if (need_sep) {
                        out.appendSlice(_.separator) catch return TiktokenError.OutOfMemory;
                    }
                    out.appendSlice(mid_owned) catch return TiktokenError.OutOfMemory;
                    used_tokens += sep_cost + mid_toks;
                    included_count += 1;
                    truncated_count += 1;
                }
            }

            k += 1;
        }

        // Final strict budget enforcement (handles any custom-separator boundary effects)
        let final_tokens = estimateTokens(_.encoding, out.items);
        if (final_tokens > budget) {
            const fitted = fitPrefixUtf8(_.encoding, out.items, budget);
            out.items = out.items[0..fitted.len];
            final_tokens = estimateTokens(_.encoding, out.items);
        }

        const owned_text = out.toOwnedSlice() catch return TiktokenError.OutOfMemory;
        return PackedPrompt {
            alloc: alloc,
            text: owned_text,
            total_tokens: final_tokens,
            included_count: included_count,
            truncated_count: truncated_count,
            dropped_count: dropped_count,
            active: true,
        };
    }
}
