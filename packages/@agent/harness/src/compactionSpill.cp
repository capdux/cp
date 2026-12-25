// @agent/harness/compactionSpill — Pure-CP, zero-FFI Context Compaction Engine,
// CoT Leakage Trimmer, and Tool Output Spill Vault (migrated from DeepSeek Harness
// compaction / spill / dsh-trim-cot-leakage).
// 100% Pure-CP Strict-RAII (`cap:col` OwnedBytes / ManagedVec / ManagedStringMap).

const std = @import("std");
import { OwnedBytes, ManagedVec, ManagedStringMap } from "cap:col";

const SPILL_FNV_OFFSET: u64 = 0xcbf29ce484222325;
const SPILL_FNV_PRIME: u64 = 0x100000001b3;
const COMPACT_MSG_OVERHEAD_TOKENS: u64 = 4;
const MAX_SUMMARY_DIGEST_LINES: usize = 16;

pub err CompactionSpillError {
    OutOfMemory, InvalidPolicy, EmptyToolName, EmptySpillId,
    SpillNotFound, OffsetOutOfRange, EntryNotFound,
}

// ---- 1. Internal Hash, Formatting & UTF-8 Boundary Helpers ----

fn computeFnv1a64(data: []const u8): u64 { return updateFnv1a64(SPILL_FNV_OFFSET, data); }

fn updateFnv1a64(seed: u64, data: []const u8): u64 {
    let h: u64 = seed;
    let i: usize = 0;
    while (i < data.len) : (i += 1) { h = (h ^ (data[i] as u64)) *% SPILL_FNV_PRIME; }
    return h;
}

fn toLowerAscii(c: u8): u8 { return if (c >= 'A' && c <= 'Z') c + 32 else c; }

fn startsWithIgnoreCase(haystack: []const u8, pos: usize, needle: []const u8): bool {
    if (pos + needle.len > haystack.len) return false;
    let i: usize = 0;
    while (i < needle.len) : (i += 1) {
        if (toLowerAscii(haystack[pos + i]) != toLowerAscii(needle[i])) return false;
    }
    return true;
}

fn findIgnoreCase(haystack: []const u8, start_pos: usize, needle: []const u8): usize? {
    if (needle.len == 0 || start_pos + needle.len > haystack.len) return null;
    let i: usize = start_pos;
    const limit = haystack.len - needle.len;
    while (i <= limit) : (i += 1) { if (startsWithIgnoreCase(haystack, i, needle)) return i; }
    return null;
}

fn appendStr(out: *OwnedBytes, s: []const u8): void! { out.appendSlice(s) catch return CompactionSpillError.OutOfMemory; }

fn countLines(data: []const u8): usize {
    if (data.len == 0) return 0;
    let lines: usize = 1;
    let i: usize = 0;
    while (i < data.len) : (i += 1) { if (data[i] == '\n') lines += 1; }
    return lines;
}

fn utf8FloorBoundary(data: []const u8, cut: usize): usize {
    let pos = if (cut > data.len) data.len else cut;
    while (pos > 0 && pos < data.len && (data[pos] & 0xC0) == 0x80) { pos -= 1; }
    return pos;
}

fn utf8CeilBoundary(data: []const u8, cut: usize): usize {
    let pos = if (cut > data.len) data.len else cut;
    while (pos < data.len && (data[pos] & 0xC0) == 0x80) { pos += 1; }
    return pos;
}

fn cloneOwned(alloc: std.mem.Allocator, src: []const u8): OwnedBytes! {
    return OwnedBytes.fromSlice(alloc, src) catch return CompactionSpillError.OutOfMemory;
}

// ---- 2. CoT Leakage Trimmer (`stripCotLeakage`) ----

struct CotTagSpec { open: []const u8, close: []const u8 }
struct CotStripStats { bytes_stripped: usize = 0, blocks_removed: usize = 0 }

const COT_TAGS: [5]CotTagSpec = [
    CotTagSpec { open: "<think>", close: "</think>" },
    CotTagSpec { open: "<reasoning>", close: "</reasoning>" },
    CotTagSpec { open: "<thought>", close: "</thought>" },
    CotTagSpec { open: "<scratchpad>", close: "</scratchpad>" },
    CotTagSpec { open: "<reflection>", close: "</reflection>" },
];

pub struct CotStripResult {
    pub cleaned: OwnedBytes,
    pub bytes_stripped: usize = 0,
    pub blocks_removed: usize = 0,

    pub fn asSlice(): []const u8 { return _.cleaned.asSlice(); }
    ~init() { _.cleaned.deinit(); }
    pub fn deinit(*_) { _.~init(); }
}

fn stripCotInto(out: *OwnedBytes, text: []const u8): CotStripStats! {
    let pos: usize = 0;
    let stats = CotStripStats {};

    while (pos < text.len) {
        if (text[pos] == '<') {
            let matched = false;
            let t: usize = 0;
            while (t < COT_TAGS.len) : (t += 1) {
                const tag = COT_TAGS[t];
                if (startsWithIgnoreCase(text, pos, tag.open)) {
                    const body_start = pos + tag.open.len;
                    if (close_idx := findIgnoreCase(text, body_start, tag.close)) {
                        const block_end = close_idx + tag.close.len;
                        stats.bytes_stripped += block_end - pos;
                        pos = block_end;
                    } else {
                        stats.bytes_stripped += text.len - pos;
                        pos = text.len;
                    }
                    stats.blocks_removed += 1;
                    if (pos < text.len && text[pos] == '\r') { pos += 1; stats.bytes_stripped += 1; }
                    if (pos < text.len && text[pos] == '\n') { pos += 1; stats.bytes_stripped += 1; }
                    matched = true;
                    break;
                }
                if (startsWithIgnoreCase(text, pos, tag.close)) {
                    stats.bytes_stripped += tag.close.len;
                    pos += tag.close.len;
                    stats.blocks_removed += 1;
                    matched = true;
                    break;
                }
            }
            if (matched) continue;
        }
        out.appendByte(text[pos]) catch return CompactionSpillError.OutOfMemory;
        pos += 1;
    }
    return stats;
}

/// Strips `<think>...</think>`, `<reasoning>...</reasoning>`, `<thought>...</thought>`,
/// `<scratchpad>...</scratchpad>`, `<reflection>...</reflection>` with detailed stats.
pub fn stripCotLeakageDetailed(alloc: std.mem.Allocator, text: []const u8): CotStripResult! {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    const stats = stripCotInto(*out, text)?;
    return CotStripResult {
        cleaned: move out,
        bytes_stripped: stats.bytes_stripped,
        blocks_removed: stats.blocks_removed,
    };
}

/// Strips `<think>...</think>` / `<reasoning>...</reasoning>` CoT leakage blocks from `text`.
pub fn stripCotLeakage(alloc: std.mem.Allocator, text: []const u8): OwnedBytes! {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    * = stripCotInto(*out, text)?;
    return out;
}

// ============================================================================
// 3. Context Compaction Engine (`ContextCompactor`)
// ============================================================================

pub enum MessageRole: u8 {
    System = 0, User = 1, Assistant = 2, Tool = 3, Summary = 4,

    pub fn asLabel(): []const u8 {
        return switch (_) {
            .System => "system", .User => "user", .Assistant => "assistant",
            .Tool => "tool", .Summary => "summary",
        };
    }
}

pub struct ContextEntry {
    pub id: u64 = 0,
    pub role: MessageRole = .User,
    pub content: []const u8 = "",
    pub token_estimate: u64 = 0,
    pub pinned: bool = false,
    pub timestamp_ms: i64 = 0,
}

pub struct CompactionPolicy {
    pub max_tokens: u64 = 32768,
    pub target_tokens: u64 = 24576,
    pub keep_recent_turns: usize = 4,
    pub strip_cot_tags: bool = true,
    pub max_summary_excerpt_bytes: usize = 96,
}

pub struct CompactionReport {
    pub before_tokens: u64 = 0,
    pub after_tokens: u64 = 0,
    pub folded_count: usize = 0,
    pub cot_bytes_stripped: usize = 0,
    pub did_compact: bool = false,
}

pub fn estimateTokens(text: []const u8): u64 {
    if (text.len == 0) return 0;
    return ((text.len as u64) + 3) / 4 + COMPACT_MSG_OVERHEAD_TOKENS;
}

struct StoredContextEntry {
    id: u64,
    role: MessageRole,
    content: OwnedBytes,
    token_estimate: u64,
    pinned: bool,
    timestamp_ms: i64,

    fn deinit(*_) { _.content.deinit(); }

    fn toView(): ContextEntry {
        return ContextEntry {
            id: _.id, role: _.role, content: _.content.asSlice(),
            token_estimate: _.token_estimate, pinned: _.pinned, timestamp_ms: _.timestamp_ms,
        };
    }
}

fn appendCompactExcerpt(out: *OwnedBytes, src: []const u8, max_bytes: usize): void! {
    const limit = if (src.len <= max_bytes) src.len else utf8FloorBoundary(src, max_bytes);
    let i: usize = 0;
    while (i < limit) : (i += 1) {
        const c = src[i];
        const ch: u8 = if (c == '\r' || c == '\n' || c == '\t') ' ' else c;
        out.appendByte(ch) catch return CompactionSpillError.OutOfMemory;
    }
    if (limit < src.len) appendStr(out, "...")?;
}

pub struct ContextCompactor {
    alloc: std.mem.Allocator,
    policy: CompactionPolicy,
    entries: ManagedVec<StoredContextEntry>,
    next_id: u64 = 1,
    total_compactions: u64 = 0,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator, policy: CompactionPolicy): CompactionSpillError!ContextCompactor {
        if (policy.max_tokens == 0 || policy.target_tokens > policy.max_tokens) {
            return CompactionSpillError.InvalidPolicy;
        }
        return ContextCompactor {
            alloc: alloc, policy: policy,
            entries: ManagedVec<StoredContextEntry>.init(alloc),
            next_id: 1, total_compactions: 0, active: true,
        };
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.entries.items.len) : (i += 1) { _.entries.items[i].deinit(); }
            _.entries.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) { _.~init(); }
    pub fn entryCount(): usize { return _.entries.items.len; }

    pub fn totalTokens(): u64 {
        let sum: u64 = 0;
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) { sum = sum +| _.entries.items[i].token_estimate; }
        return sum;
    }

    pub fn getEntry(idx: usize): ContextEntry? {
        if (idx >= _.entries.items.len) return null;
        return _.entries.items[idx].toView();
    }

    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) { _.entries.items[i].deinit(); }
        _.entries.clearRetainingCapacity();
    }

    /// Appends a message entry into the compaction window and returns its assigned id.
    pub fn appendEntry(*_, entry: ContextEntry): u64! {
        const assigned_id = if (entry.id != 0) entry.id else _.next_id;
        if (assigned_id >= _.next_id) _.next_id = assigned_id + 1;
        const tokens = if (entry.token_estimate > 0) entry.token_estimate else estimateTokens(entry.content);
        let content_copy = cloneOwned(_.alloc, entry.content)?;
        errdefer content_copy.deinit();

        _.entries.push(StoredContextEntry {
            id: assigned_id, role: entry.role, content: move content_copy,
            token_estimate: tokens, pinned: entry.pinned, timestamp_ms: entry.timestamp_ms,
        }) catch return CompactionSpillError.OutOfMemory;
        return assigned_id;
    }

    /// Trims CoT leakage and deterministically folds non-pinned middle history into a
    /// `Summary` entry when tokens exceed `policy.max_tokens`, protecting `pinned`/`System`
    /// messages and the latest `keep_recent_turns` turns.
    pub fn compact(*_): CompactionReport! {
        let report = CompactionReport { before_tokens: _.totalTokens() };
        const n = _.entries.items.len;
        if (n == 0) return report;

        if (_.policy.strip_cot_tags) {
            let i: usize = 0;
            while (i < n) : (i += 1) {
                let e = &_.entries.items[i];
                if (e.pinned || e.role == .System) continue;
                let cleaned = OwnedBytes.init(_.alloc);
                errdefer cleaned.deinit();
                const stats = stripCotInto(*cleaned, e.content.asSlice())?;
                if (stats.bytes_stripped > 0) {
                    report.cot_bytes_stripped += stats.bytes_stripped;
                    report.did_compact = true;
                    e.content.deinit();
                    e.content = move cleaned;
                    e.token_estimate = estimateTokens(e.content.asSlice());
                } else {
                    cleaned.deinit();
                }
            }
        }

        const after_cot = _.totalTokens();
        const over_budget = (report.before_tokens > _.policy.max_tokens && after_cot > _.policy.target_tokens) ||
            (after_cot > _.policy.max_tokens);
        if (!over_budget) {
            report.after_tokens = after_cot;
            return report;
        }

        let keep_mask = ManagedVec<u8>.init(_.alloc);
        defer keep_mask.deinit();
        let i: usize = 0;
        while (i < n) : (i += 1) {
            const prot: u8 = if (_.entries.items[i].pinned || _.entries.items[i].role == .System) 1 else 0;
            keep_mask.push(prot) catch return CompactionSpillError.OutOfMemory;
        }

        if (_.policy.keep_recent_turns > 0) {
            let user_turns: usize = 0;
            let recent_seen: usize = 0;
            let r: usize = n;
            while (r > 0) {
                r -= 1;
                if (keep_mask.items[r] == 1) continue;
                keep_mask.items[r] = 1;
                recent_seen += 1;
                if (_.entries.items[r].role == .User) {
                    user_turns += 1;
                    if (user_turns >= _.policy.keep_recent_turns) break;
                } else if (user_turns == 0 && recent_seen >= _.policy.keep_recent_turns * 2) {
                    break;
                }
            }
        }

        let fold_indices = ManagedVec<usize>.init(_.alloc);
        defer fold_indices.deinit();
        let folded_tokens: u64 = 0;
        let role_counts: [5]usize = [0, 0, 0, 0, 0];
        let first_id: u64 = 0;
        let last_id: u64 = 0;
        let last_ts: i64 = 0;

        i = 0;
        while (i < n) : (i += 1) {
            if (keep_mask.items[i] == 0) {
                const e = &_.entries.items[i];
                if (fold_indices.items.len == 0) first_id = e.id;
                last_id = e.id;
                last_ts = e.timestamp_ms;
                folded_tokens = folded_tokens +| e.token_estimate;
                role_counts[@intFromEnum(e.role) as usize] += 1;
                fold_indices.push(i) catch return CompactionSpillError.OutOfMemory;
            }
        }

        if (fold_indices.items.len == 0) {
            report.after_tokens = after_cot;
            return report;
        }

        let summary_buf = OwnedBytes.init(_.alloc);
        errdefer summary_buf.deinit();
        summary_buf.appendFmt(
            "[COMPACTED_SUMMARY folded={d} tokens={d} range={d}..{d} roles=u:{d},a:{d},t:{d},s:{d}]",
            .{ fold_indices.items.len, folded_tokens, first_id, last_id, role_counts[1], role_counts[2], role_counts[3], role_counts[4] },
        ) catch return CompactionSpillError.OutOfMemory;

        const excerpt_cap = if (_.policy.max_summary_excerpt_bytes > 0) _.policy.max_summary_excerpt_bytes else 64;
        const digest_limit = if (fold_indices.items.len < MAX_SUMMARY_DIGEST_LINES) fold_indices.items.len else MAX_SUMMARY_DIGEST_LINES;
        let k: usize = 0;
        while (k < digest_limit) : (k += 1) {
            const e = &_.entries.items[fold_indices.items[k]];
            summary_buf.appendFmt("\n- {s}#{d}: ", .{ e.role.asLabel(), e.id }) catch return CompactionSpillError.OutOfMemory;
            appendCompactExcerpt(*summary_buf, e.content.asSlice(), excerpt_cap)?;
        }
        if (fold_indices.items.len > digest_limit) {
            summary_buf.appendFmt("\n- (... {d} more entries omitted ...)", .{ fold_indices.items.len - digest_limit }) catch return CompactionSpillError.OutOfMemory;
        }

        const summary_id = _.next_id;
        _.next_id += 1;
        const summary_tokens = estimateTokens(summary_buf.asSlice());

        let rebuilt = ManagedVec<StoredContextEntry>.init(_.alloc);
        errdefer rebuilt.deinit();
        rebuilt.reserve(n - fold_indices.items.len + 1) catch return CompactionSpillError.OutOfMemory;

        const first_fold = fold_indices.items[0];
        let inserted = false;
        i = 0;
        while (i < n) : (i += 1) {
            if (keep_mask.items[i] == 1) {
                rebuilt.push(_.entries.items[i]) catch return CompactionSpillError.OutOfMemory;
            } else {
                if (!inserted && i == first_fold) {
                    rebuilt.push(StoredContextEntry {
                        id: summary_id, role: .Summary, content: move summary_buf,
                        token_estimate: summary_tokens, pinned: false, timestamp_ms: last_ts,
                    }) catch return CompactionSpillError.OutOfMemory;
                    inserted = true;
                }
                _.entries.items[i].deinit();
            }
        }

        _.entries.deinit();
        _.entries = move rebuilt;
        _.total_compactions += 1;

        report.folded_count = fold_indices.items.len;
        report.after_tokens = _.totalTokens();
        report.did_compact = true;
        return report;
    }
}

// ---- 4. Tool Output Spill Vault (`ToolSpillVault`) ----

pub struct SpillPolicy {
    pub max_inline_bytes: usize = 16384,
    pub max_inline_lines: usize = 200,
    pub preview_head_bytes: usize = 1024,
    pub preview_tail_bytes: usize = 512,
    pub max_vault_entries: usize = 128,
}

pub struct SpillRecord {
    pub spill_id: OwnedBytes,
    pub tool_name: OwnedBytes,
    pub total_bytes: usize = 0,
    pub total_lines: usize = 0,
    pub checksum_fnv64: u64 = 0,
    pub inline_preview: OwnedBytes,
    pub spilled: bool = false,

    pub fn spillId(): []const u8 { return _.spill_id.asSlice(); }
    pub fn toolName(): []const u8 { return _.tool_name.asSlice(); }
    pub fn inlinePreview(): []const u8 { return _.inline_preview.asSlice(); }
    ~init() { _.spill_id.deinit(); _.tool_name.deinit(); _.inline_preview.deinit(); }
    pub fn deinit(*_) { _.~init(); }
}

struct StoredSpillEntry {
    spill_id: OwnedBytes,
    tool_name: OwnedBytes,
    payload: OwnedBytes,
    total_lines: usize,
    checksum_fnv64: u64,
    fn deinit(*_) { _.spill_id.deinit(); _.tool_name.deinit(); _.payload.deinit(); }
}

fn formatSpillId(alloc: std.mem.Allocator, hash_val: u64): OwnedBytes! {
    let id = OwnedBytes.init(alloc);
    errdefer id.deinit();
    id.appendFmt("spill_{x:0>16}", .{ hash_val }) catch return CompactionSpillError.OutOfMemory;
    return id;
}

fn buildSpillPreview(
    alloc: std.mem.Allocator, raw: []const u8, total_lines: usize,
    spill_id: []const u8, head_budget: usize, tail_budget: usize,
): OwnedBytes! {
    let preview = OwnedBytes.init(alloc);
    errdefer preview.deinit();

    const head_len = if (head_budget >= raw.len) raw.len else utf8FloorBoundary(raw, head_budget);
    let tail_start = raw.len;
    if (tail_budget > 0 && head_len < raw.len) {
        const rem = raw.len - head_len;
        const raw_tail = if (tail_budget >= rem) head_len else raw.len - tail_budget;
        tail_start = utf8CeilBoundary(raw, raw_tail);
        if (tail_start < head_len) tail_start = head_len;
    }

    const retained = head_len + (raw.len - tail_start);
    const omitted = if (raw.len > retained) raw.len - retained else 0;

    if (head_len > 0) appendStr(*preview, raw[0..head_len])?;
    preview.appendFmt(
        "\n\n[... spilled {d} bytes (total {d} bytes, {d} lines). Full output stored at {s} ...]\n\n",
        .{ omitted, raw.len, total_lines, spill_id },
    ) catch return CompactionSpillError.OutOfMemory;
    if (tail_start < raw.len) appendStr(*preview, raw[tail_start..raw.len])?;
    return preview;
}

pub struct ToolSpillVault {
    alloc: std.mem.Allocator,
    policy: SpillPolicy,
    records: ManagedVec<StoredSpillEntry>,
    id_index: ManagedStringMap<usize>,
    total_spilled_bytes: usize = 0,
    evicted_count: u64 = 0,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator, policy: SpillPolicy): CompactionSpillError!ToolSpillVault {
        if (policy.max_vault_entries == 0) return CompactionSpillError.InvalidPolicy;
        return ToolSpillVault {
            alloc: alloc, policy: policy,
            records: ManagedVec<StoredSpillEntry>.init(alloc),
            id_index: ManagedStringMap<usize>.init(alloc),
            total_spilled_bytes: 0, evicted_count: 0, active: true,
        };
    }

    ~init() {
        if (_.active) {
            _.id_index.deinit();
            let i: usize = 0;
            while (i < _.records.items.len) : (i += 1) { _.records.items[i].deinit(); }
            _.records.deinit();
            _.total_spilled_bytes = 0;
            _.active = false;
        }
    }

    pub fn deinit(*_) { _.~init(); }
    pub fn vaultCount(): usize { return _.records.items.len; }
    pub fn totalSpilledBytes(): usize { return _.total_spilled_bytes; }
    pub fn evictedCount(): u64 { return _.evicted_count; }
    pub fn hasSpill(spill_id: []const u8): bool { return _.id_index.contains(spill_id); }

    fn rebuildIndex(*_): void! {
        _.id_index.clearRetainingCapacity();
        let i: usize = 0;
        while (i < _.records.items.len) : (i += 1) {
            _.id_index.put(_.records.items[i].spill_id.asSlice(), i) catch return CompactionSpillError.OutOfMemory;
        }
    }

    fn evictOldest(*_): void! {
        if (_.records.items.len == 0) return;
        if (removed := _.records.orderedRemove(0)) {
            let entry = removed;
            const n = entry.payload.len;
            entry.deinit();
            _.total_spilled_bytes = if (_.total_spilled_bytes >= n) _.total_spilled_bytes - n else 0;
            _.evicted_count += 1;
            _.rebuildIndex()?;
        }
    }

    /// Ingests raw tool output; returns inline verbatim below thresholds or spills into the
    /// bounded vault under a deterministic `spill_<hex>` handle with head/tail preview.
    pub fn ingestOutput(*_, tool_name: []const u8, raw_output: []const u8): SpillRecord! {
        if (tool_name.len == 0) return CompactionSpillError.EmptyToolName;
        const total_lines = countLines(raw_output);
        const checksum = computeFnv1a64(raw_output);
        const exceeds = (raw_output.len > _.policy.max_inline_bytes) || (total_lines > _.policy.max_inline_lines);

        if (!exceeds) {
            let tool_copy = cloneOwned(_.alloc, tool_name)?;
            errdefer tool_copy.deinit();
            let preview_copy = cloneOwned(_.alloc, raw_output)?;
            errdefer preview_copy.deinit();
            return SpillRecord {
                spill_id: OwnedBytes.init(_.alloc), tool_name: move tool_copy,
                total_bytes: raw_output.len, total_lines: total_lines,
                checksum_fnv64: checksum, inline_preview: move preview_copy, spilled: false,
            };
        }

        let h = updateFnv1a64(updateFnv1a64(updateFnv1a64(SPILL_FNV_OFFSET, tool_name), "\x00"), raw_output);
        let spill_id_buf = formatSpillId(_.alloc, h)?;
        errdefer spill_id_buf.deinit();

        let deduplicated = false;
        let salt: u64 = 1;
        while (existing_idx := _.id_index.get(spill_id_buf.asSlice())) {
            const existing = &_.records.items[existing_idx];
            if (existing.checksum_fnv64 == checksum && std.mem.eql(u8, existing.payload.asSlice(), raw_output)) {
                deduplicated = true;
                break;
            }
            h = (h ^ salt) *% SPILL_FNV_PRIME;
            salt += 1;
            spill_id_buf.deinit();
            spill_id_buf = formatSpillId(_.alloc, h)?;
        }

        if (!deduplicated) {
            while (_.records.items.len >= _.policy.max_vault_entries) { _.evictOldest()?; }
            let stored_id = cloneOwned(_.alloc, spill_id_buf.asSlice())?;
            errdefer stored_id.deinit();
            let stored_tool = cloneOwned(_.alloc, tool_name)?;
            errdefer stored_tool.deinit();
            let stored_payload = cloneOwned(_.alloc, raw_output)?;
            errdefer stored_payload.deinit();

            const new_idx = _.records.items.len;
            _.records.push(StoredSpillEntry {
                spill_id: move stored_id, tool_name: move stored_tool,
                payload: move stored_payload, total_lines: total_lines, checksum_fnv64: checksum,
            }) catch return CompactionSpillError.OutOfMemory;

            _.id_index.put(spill_id_buf.asSlice(), new_idx) catch {
                if (popped := _.records.pop()) {
                    let p = popped;
                    p.deinit();
                }
                return CompactionSpillError.OutOfMemory;
            };
            _.total_spilled_bytes += raw_output.len;
        }

        let preview = buildSpillPreview(
            _.alloc, raw_output, total_lines, spill_id_buf.asSlice(),
            _.policy.preview_head_bytes, _.policy.preview_tail_bytes,
        )?;
        errdefer preview.deinit();
        let out_tool = cloneOwned(_.alloc, tool_name)?;
        errdefer out_tool.deinit();

        return SpillRecord {
            spill_id: move spill_id_buf, tool_name: move out_tool,
            total_bytes: raw_output.len, total_lines: total_lines,
            checksum_fnv64: checksum, inline_preview: move preview, spilled: true,
        };
    }

    /// Reads a paginated slice `[offset .. min(len, offset + limit)]` (`limit == 0` reads to end).
    pub fn readSpillSlice(spill_id: []const u8, offset: usize, limit: usize): OwnedBytes! {
        if (spill_id.len == 0) return CompactionSpillError.EmptySpillId;
        const idx = _.id_index.get(spill_id) orelse return CompactionSpillError.SpillNotFound;
        const payload = _.records.items[idx].payload.asSlice();
        if (offset > payload.len) return CompactionSpillError.OffsetOutOfRange;
        let end = payload.len;
        if (limit > 0) {
            const candidate = offset +| limit;
            if (candidate < end) end = candidate;
        }
        return cloneOwned(_.alloc, payload[offset..end]);
    }

    /// Evicts a spilled artifact from the vault by `spill_id` and reclaims its memory.
    pub fn evictSpill(*_, spill_id: []const u8): bool! {
        if (spill_id.len == 0) return false;
        const idx = _.id_index.get(spill_id) orelse return false;
        if (removed := _.records.orderedRemove(idx)) {
            let entry = removed;
            const n = entry.payload.len;
            entry.deinit();
            _.total_spilled_bytes = if (_.total_spilled_bytes >= n) _.total_spilled_bytes - n else 0;
            _.evicted_count += 1;
            _.rebuildIndex()?;
            return true;
        }
        return false;
    }
}
