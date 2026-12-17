// @cap/session-tree — Pure-CP OpenCode-style branching session DAG, token-budgeted context compaction,
// and Zstd 0B-hibernation snapshot engine.
// Zero external C/FFI deps, deterministic `~init()` / `deinit()` RAII.

const std = @import("std");
import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";

pub const SESSION_TREE_SCHEMA_VERSION: u32 = 1;
pub const DEFAULT_MAX_SNAPSHOT_BYTES: usize = 64 * 1024 * 1024; // 64 MiB
const MAX_JSON_DEPTH: usize = 64;
const TOKEN_BASE_OVERHEAD: usize = 4;

pub err SessionTreeError {
    OutOfMemory,
    NodeNotFound,
    CycleDetected,
    InvalidJson,
    InvalidRole,
    InvalidSnapshot,
    CompressionFailed,
    DecompressionFailed,
}

pub enum MessageRole {
    System,
    User,
    Assistant,
    Tool,
    Summary,
}

pub fn messageRoleToString(role: MessageRole): []const u8 {
    return switch (role) {
        MessageRole.System => "system",
        MessageRole.User => "user",
        MessageRole.Assistant => "assistant",
        MessageRole.Tool => "tool",
        MessageRole.Summary => "summary",
    };
}

pub fn messageRoleFromString(name: []const u8): MessageRole! {
    if (std.mem.eql(u8, name, "system")) {
        return MessageRole.System;
    }
    if (std.mem.eql(u8, name, "user")) {
        return MessageRole.User;
    }
    if (std.mem.eql(u8, name, "assistant")) {
        return MessageRole.Assistant;
    }
    if (std.mem.eql(u8, name, "tool")) {
        return MessageRole.Tool;
    }
    if (std.mem.eql(u8, name, "summary")) {
        return MessageRole.Summary;
    }
    return SessionTreeError.InvalidRole;
}

/// Public read-only view of a node in the session DAG.
/// String slices borrow from the owning `SessionTree`.
pub struct SessionNode {
    id: u64 = 0,
    parent_id: u64 = 0,
    role: MessageRole = MessageRole.User,
    content: []const u8 = "",
    tool_name: []const u8 = "",
    tool_call_id: []const u8 = "",
    pinned: bool = false,
    est_tokens: usize = 0,
    created_at_ms: i64 = 0,
}

/// Outcome metadata returned by `SessionTree.compactActivePath`.
pub struct CompactionResult {
    compacted: bool = false,
    original_tokens: usize = 0,
    compacted_tokens: usize = 0,
    removed_nodes: usize = 0,
    summary_node_id: u64 = 0,
    new_head_id: u64 = 0,
}

struct StoredNode {
    id: u64,
    parent_id: u64,
    role: MessageRole,
    content: []u8,
    tool_name: []u8,
    tool_call_id: []u8,
    pinned: bool,
    est_tokens: usize,
    created_at_ms: i64,

    fn toPublic(): SessionNode {
        return SessionNode {
            id: _.id,
            parent_id: _.parent_id,
            role: _.role,
            content: _.content,
            tool_name: _.tool_name,
            tool_call_id: _.tool_call_id,
            pinned: _.pinned,
            est_tokens: _.est_tokens,
            created_at_ms: _.created_at_ms,
        };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.content);
        alloc.free(_.tool_name);
        alloc.free(_.tool_call_id);
    }
}

// ============================================================================
// 1. Token Estimation & UTF-8 Boundary Helpers
// ============================================================================

/// Fast UTF-8 char/4 heuristic + per-message framing overhead.
pub fn estTokens(text: []const u8): usize {
    if (text.len == 0) {
        return TOKEN_BASE_OVERHEAD;
    }
    let codepoints: usize = 0;
    let i: usize = 0;
    while (i < text.len) {
        if ((text[i] & 0xC0) != 0x80) {
            codepoints += 1;
        }
        i += 1;
    }
    // Blend codepoint count and byte length so ASCII ~= len/4 and multibyte UTF-8 ~= 1.5-2 chars/token.
    const units: usize = if (text.len > codepoints) (codepoints + text.len) / 2 else codepoints;
    return (units + 3) / 4 + TOKEN_BASE_OVERHEAD;
}

fn estToolTokens(tool_name: []const u8, tool_call_id: []const u8, content: []const u8): usize {
    const content_tok = estTokens(content);
    const meta_bytes = tool_name.len + tool_call_id.len;
    const meta_tok = if (meta_bytes == 0) 0 as usize else (meta_bytes + 3) / 4;
    return content_tok + meta_tok;
}

/// Truncate `text` to at most `max_bytes` without splitting a UTF-8 codepoint.
fn truncateUtf8(text: []const u8, max_bytes: usize): []const u8 {
    if (text.len <= max_bytes) {
        return text;
    }
    let end = max_bytes;
    while (end > 0 && (text[end] & 0xC0) == 0x80) {
        end -= 1;
    }
    return text[0..end];
}

/// Truncate `text` on a UTF-8 boundary so `estTokens(result) <= max_tokens`.
fn fitTextToTokenBudget(text: []const u8, max_tokens: usize): []const u8 {
    if (estTokens(text) <= max_tokens) {
        return text;
    }
    if (max_tokens <= TOKEN_BASE_OVERHEAD) {
        return "";
    }
    const target_units = (max_tokens - TOKEN_BASE_OVERHEAD) * 4;
    let candidate = truncateUtf8(text, target_units);
    while (candidate.len > 0 && estTokens(candidate) > max_tokens) {
        let next_len = candidate.len - 1;
        while (next_len > 0 && (candidate[next_len] & 0xC0) == 0x80) {
            next_len -= 1;
        }
        candidate = candidate[0..next_len];
    }
    return candidate;
}

fn dupeBytes(alloc: std.mem.Allocator, src: []const u8): []u8! {
    return alloc.dupe(u8, src) catch return SessionTreeError.OutOfMemory;
}

fn appendUsizeStr(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), value: usize): void! {
    let tmp: [32]u8 = [0; 32];
    const rendered = std.fmt.bufPrint(tmp[0..], "{d}", .{value}) catch return SessionTreeError.OutOfMemory;
    out.appendSlice(alloc, rendered) catch return SessionTreeError.OutOfMemory;
}

fn appendU64Str(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), value: u64): void! {
    let tmp: [32]u8 = [0; 32];
    const rendered = std.fmt.bufPrint(tmp[0..], "{d}", .{value}) catch return SessionTreeError.OutOfMemory;
    out.appendSlice(alloc, rendered) catch return SessionTreeError.OutOfMemory;
}

fn appendI64Str(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), value: i64): void! {
    let tmp: [32]u8 = [0; 32];
    const rendered = std.fmt.bufPrint(tmp[0..], "{d}", .{value}) catch return SessionTreeError.OutOfMemory;
    out.appendSlice(alloc, rendered) catch return SessionTreeError.OutOfMemory;
}

// ============================================================================
// 2. Strict RFC 8259 JSON Escaping & Parsing Helpers
// ============================================================================

fn appendJsonEscapedString(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: []const u8): void! {
    const hex_chars = "0123456789abcdef";
    out.append(alloc, '"') catch return SessionTreeError.OutOfMemory;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c == '"') {
            out.appendSlice(alloc, "\\\"") catch return SessionTreeError.OutOfMemory;
        } else if (c == '\\') {
            out.appendSlice(alloc, "\\\\") catch return SessionTreeError.OutOfMemory;
        } else if (c == 0x08) {
            out.appendSlice(alloc, "\\b") catch return SessionTreeError.OutOfMemory;
        } else if (c == 0x0C) {
            out.appendSlice(alloc, "\\f") catch return SessionTreeError.OutOfMemory;
        } else if (c == '\n') {
            out.appendSlice(alloc, "\\n") catch return SessionTreeError.OutOfMemory;
        } else if (c == '\r') {
            out.appendSlice(alloc, "\\r") catch return SessionTreeError.OutOfMemory;
        } else if (c == '\t') {
            out.appendSlice(alloc, "\\t") catch return SessionTreeError.OutOfMemory;
        } else if (c < 0x20) {
            let esc: [6]u8 = [0; 6];
            esc[0] = '\\';
            esc[1] = 'u';
            esc[2] = '0';
            esc[3] = '0';
            esc[4] = hex_chars[(c >> 4) & 0x0F];
            esc[5] = hex_chars[c & 0x0F];
            out.appendSlice(alloc, esc[0..]) catch return SessionTreeError.OutOfMemory;
        } else {
            out.append(alloc, c) catch return SessionTreeError.OutOfMemory;
        }
        i += 1;
    }
    out.append(alloc, '"') catch return SessionTreeError.OutOfMemory;
}

fn hexDigitValue(c: u8): u16! {
    if (c >= '0' && c <= '9') {
        return (c - '0') as u16;
    }
    if (c >= 'a' && c <= 'f') {
        return (c - 'a' + 10) as u16;
    }
    if (c >= 'A' && c <= 'F') {
        return (c - 'A' + 10) as u16;
    }
    return SessionTreeError.InvalidJson;
}

fn appendUtf8Codepoint(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), cp: u21): void! {
    let buf: [4]u8 = [0; 4];
    const len = std.unicode.utf8Encode(cp, buf[0..]) catch return SessionTreeError.InvalidJson;
    out.appendSlice(alloc, buf[0..len]) catch return SessionTreeError.OutOfMemory;
}

struct JsonCursor {
    src: []const u8,
    pos: usize = 0,

    fn skipWs(*_) {
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                _.pos += 1;
            } else {
                break;
            }
        }
    }

    fn peek(): u8? {
        if (_.pos >= _.src.len) {
            return null;
        }
        return _.src[_.pos];
    }

    fn expectByte(*_, expected: u8): void! {
        _.skipWs();
        if (_.pos >= _.src.len || _.src[_.pos] != expected) {
            return SessionTreeError.InvalidJson;
        }
        _.pos += 1;
    }

    fn parseHex4(*_): u16! {
        if (_.pos + 4 > _.src.len) {
            return SessionTreeError.InvalidJson;
        }
        const d0 = hexDigitValue(_.src[_.pos])?;
        const d1 = hexDigitValue(_.src[_.pos + 1])?;
        const d2 = hexDigitValue(_.src[_.pos + 2])?;
        const d3 = hexDigitValue(_.src[_.pos + 3])?;
        _.pos += 4;
        return (d0 << 12) | (d1 << 8) | (d2 << 4) | d3;
    }

    fn parseStringAlloc(*_, alloc: std.mem.Allocator): []u8! {
        _.skipWs();
        if (_.pos >= _.src.len || _.src[_.pos] != '"') {
            return SessionTreeError.InvalidJson;
        }
        _.pos += 1;

        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);

        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            _.pos += 1;
            if (c == '"') {
                return out.toOwnedSlice(alloc) catch return SessionTreeError.OutOfMemory;
            }
            if (c < 0x20) {
                return SessionTreeError.InvalidJson;
            }
            if (c == '\\') {
                if (_.pos >= _.src.len) {
                    return SessionTreeError.InvalidJson;
                }
                const esc = _.src[_.pos];
                _.pos += 1;
                if (esc == '"') {
                    out.append(alloc, '"') catch return SessionTreeError.OutOfMemory;
                } else if (esc == '\\') {
                    out.append(alloc, '\\') catch return SessionTreeError.OutOfMemory;
                } else if (esc == '/') {
                    out.append(alloc, '/') catch return SessionTreeError.OutOfMemory;
                } else if (esc == 'b') {
                    out.append(alloc, 0x08) catch return SessionTreeError.OutOfMemory;
                } else if (esc == 'f') {
                    out.append(alloc, 0x0C) catch return SessionTreeError.OutOfMemory;
                } else if (esc == 'n') {
                    out.append(alloc, '\n') catch return SessionTreeError.OutOfMemory;
                } else if (esc == 'r') {
                    out.append(alloc, '\r') catch return SessionTreeError.OutOfMemory;
                } else if (esc == 't') {
                    out.append(alloc, '\t') catch return SessionTreeError.OutOfMemory;
                } else if (esc == 'u') {
                    const unit1 = _.parseHex4()?;
                    if (unit1 >= 0xD800 && unit1 <= 0xDBFF) {
                        // UTF-16 high surrogate: must be followed by \uDC00..\uDFFF
                        if (_.pos + 2 > _.src.len || _.src[_.pos] != '\\' || _.src[_.pos + 1] != 'u') {
                            return SessionTreeError.InvalidJson;
                        }
                        _.pos += 2;
                        const unit2 = _.parseHex4()?;
                        if (unit2 < 0xDC00 || unit2 > 0xDFFF) {
                            return SessionTreeError.InvalidJson;
                        }
                        const high: u32 = (unit1 - 0xD800) as u32;
                        const low: u32 = (unit2 - 0xDC00) as u32;
                        const cp: u21 = (0x10000 + (high << 10) + low) as u21;
                        appendUtf8Codepoint(alloc, *out, cp)?;
                    } else if (unit1 >= 0xDC00 && unit1 <= 0xDFFF) {
                        return SessionTreeError.InvalidJson;
                    } else {
                        appendUtf8Codepoint(alloc, *out, unit1 as u21)?;
                    }
                } else {
                    return SessionTreeError.InvalidJson;
                }
            } else {
                out.append(alloc, c) catch return SessionTreeError.OutOfMemory;
            }
        }
        return SessionTreeError.InvalidJson;
    }

    fn parseU64(*_): u64! {
        _.skipWs();
        if (_.pos >= _.src.len) {
            return SessionTreeError.InvalidJson;
        }
        const start = _.pos;
        if (_.src[_.pos] == '0') {
            _.pos += 1;
            if (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') {
                return SessionTreeError.InvalidJson;
            }
            return 0;
        }
        let acc: u64 = 0;
        while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') {
            const digit: u64 = (_.src[_.pos] - '0') as u64;
            const max_div: u64 = (std.math.maxInt(u64) - digit) / 10;
            if (acc > max_div) {
                return SessionTreeError.InvalidJson;
            }
            acc = acc * 10 + digit;
            _.pos += 1;
        }
        if (_.pos == start) {
            return SessionTreeError.InvalidJson;
        }
        return acc;
    }

    fn parseI64(*_): i64! {
        _.skipWs();
        if (_.pos >= _.src.len) {
            return SessionTreeError.InvalidJson;
        }
        let negative = false;
        if (_.src[_.pos] == '-') {
            negative = true;
            _.pos += 1;
        }
        const mag = _.parseU64()?;
        if (!negative) {
            if (mag > (std.math.maxInt(i64) as u64)) {
                return SessionTreeError.InvalidJson;
            }
            return mag as i64;
        }
        const min_abs: u64 = (std.math.maxInt(i64) as u64) + 1;
        if (mag > min_abs) {
            return SessionTreeError.InvalidJson;
        }
        if (mag == min_abs) {
            return std.math.minInt(i64);
        }
        return -(mag as i64);
    }

    fn parseBool(*_): bool! {
        _.skipWs();
        if (_.pos + 4 <= _.src.len && std.mem.eql(u8, _.src[_.pos .. _.pos + 4], "true")) {
            _.pos += 4;
            return true;
        }
        if (_.pos + 5 <= _.src.len && std.mem.eql(u8, _.src[_.pos .. _.pos + 5], "false")) {
            _.pos += 5;
            return false;
        }
        return SessionTreeError.InvalidJson;
    }

    fn skipValue(*_, depth: usize): void! {
        if (depth > MAX_JSON_DEPTH) {
            return SessionTreeError.InvalidJson;
        }
        _.skipWs();
        if (_.pos >= _.src.len) {
            return SessionTreeError.InvalidJson;
        }
        const c = _.src[_.pos];
        if (c == '"') {
            _.pos += 1;
            while (_.pos < _.src.len) {
                const ch = _.src[_.pos];
                _.pos += 1;
                if (ch == '"') {
                    return;
                }
                if (ch == '\\') {
                    if (_.pos >= _.src.len) {
                        return SessionTreeError.InvalidJson;
                    }
                    _.pos += 1;
                }
            }
            return SessionTreeError.InvalidJson;
        } else if (c == '{') {
            _.pos += 1;
            _.skipWs();
            if (_.pos < _.src.len && _.src[_.pos] == '}') {
                _.pos += 1;
                return;
            }
            while (true) {
                _.skipWs();
                if (_.pos >= _.src.len || _.src[_.pos] != '"') {
                    return SessionTreeError.InvalidJson;
                }
                _.skipValue(depth + 1)?;
                _.expectByte(':')?;
                _.skipValue(depth + 1)?;
                _.skipWs();
                if (_.pos >= _.src.len) {
                    return SessionTreeError.InvalidJson;
                }
                if (_.src[_.pos] == ',') {
                    _.pos += 1;
                    continue;
                }
                if (_.src[_.pos] == '}') {
                    _.pos += 1;
                    return;
                }
                return SessionTreeError.InvalidJson;
            }
        } else if (c == '[') {
            _.pos += 1;
            _.skipWs();
            if (_.pos < _.src.len && _.src[_.pos] == ']') {
                _.pos += 1;
                return;
            }
            while (true) {
                _.skipValue(depth + 1)?;
                _.skipWs();
                if (_.pos >= _.src.len) {
                    return SessionTreeError.InvalidJson;
                }
                if (_.src[_.pos] == ',') {
                    _.pos += 1;
                    continue;
                }
                if (_.src[_.pos] == ']') {
                    _.pos += 1;
                    return;
                }
                return SessionTreeError.InvalidJson;
            }
        } else if (c == 't') {
            if (_.pos + 4 <= _.src.len && std.mem.eql(u8, _.src[_.pos .. _.pos + 4], "true")) {
                _.pos += 4;
                return;
            }
            return SessionTreeError.InvalidJson;
        } else if (c == 'f') {
            if (_.pos + 5 <= _.src.len && std.mem.eql(u8, _.src[_.pos .. _.pos + 5], "false")) {
                _.pos += 5;
                return;
            }
            return SessionTreeError.InvalidJson;
        } else if (c == 'n') {
            if (_.pos + 4 <= _.src.len && std.mem.eql(u8, _.src[_.pos .. _.pos + 4], "null")) {
                _.pos += 4;
                return;
            }
            return SessionTreeError.InvalidJson;
        } else if (c == '-' || (c >= '0' && c <= '9')) {
            if (c == '-') {
                _.pos += 1;
            }
            let digits: usize = 0;
            while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') {
                _.pos += 1;
                digits += 1;
            }
            if (digits == 0) {
                return SessionTreeError.InvalidJson;
            }
            if (_.pos < _.src.len && _.src[_.pos] == '.') {
                _.pos += 1;
                let frac: usize = 0;
                while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') {
                    _.pos += 1;
                    frac += 1;
                }
                if (frac == 0) {
                    return SessionTreeError.InvalidJson;
                }
            }
            if (_.pos < _.src.len && (_.src[_.pos] == 'e' || _.src[_.pos] == 'E')) {
                _.pos += 1;
                if (_.pos < _.src.len && (_.src[_.pos] == '+' || _.src[_.pos] == '-')) {
                    _.pos += 1;
                }
                let exp_d: usize = 0;
                while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') {
                    _.pos += 1;
                    exp_d += 1;
                }
                if (exp_d == 0) {
                    return SessionTreeError.InvalidJson;
                }
            }
            return;
        }
        return SessionTreeError.InvalidJson;
    }
}

// ============================================================================
// 3. SessionTree (Branching Message DAG + Compaction + Zstd Hibernation)
// ============================================================================

pub struct SessionTree {
    alloc: std.mem.Allocator,
    nodes: std.ArrayListUnmanaged(StoredNode) = .empty,
    active_head_id: u64 = 0,
    next_node_id: u64 = 1,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): SessionTree {
        return SessionTree {
            alloc: alloc,
            nodes: .empty,
            active_head_id: 0,
            next_node_id: 1,
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.nodes.items.len) {
                _.nodes.items[i].deinit(_.alloc);
                i += 1;
            }
            _.nodes.deinit(_.alloc);
            _.active_head_id = 0;
            _.next_node_id = 1;
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn nodeCount(): usize {
        return _.nodes.items.len;
    }

    fn findNodeIndex(node_id: u64): usize? {
        if (node_id == 0) {
            return null;
        }
        let i: usize = 0;
        while (i < _.nodes.items.len) {
            if (_.nodes.items[i].id == node_id) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    pub fn getNode(node_id: u64): SessionNode? {
        const idx = _.findNodeIndex(node_id) orelse return null;
        return _.nodes.items[idx].toPublic();
    }

    fn appendRaw(
        *_,
        parent_id: u64,
        role: MessageRole,
        content: []const u8,
        tool_name: []const u8,
        tool_call_id: []const u8,
        pinned: bool,
        tokens: usize,
        ts_ms: i64,
    ): u64! {
        const owned_content = dupeBytes(_.alloc, content)?;
        errdefer _.alloc.free(owned_content);
        const owned_tool_name = dupeBytes(_.alloc, tool_name)?;
        errdefer _.alloc.free(owned_tool_name);
        const owned_tool_call_id = dupeBytes(_.alloc, tool_call_id)?;
        errdefer _.alloc.free(owned_tool_call_id);

        const id = _.next_node_id;
        const stored = StoredNode {
            id: id,
            parent_id: parent_id,
            role: role,
            content: owned_content,
            tool_name: owned_tool_name,
            tool_call_id: owned_tool_call_id,
            pinned: pinned,
            est_tokens: tokens,
            created_at_ms: ts_ms,
        };
        _.nodes.append(_.alloc, stored) catch return SessionTreeError.OutOfMemory;
        _.next_node_id = id + 1;
        _.active_head_id = id;
        return id;
    }

    /// Appends a child message to `active_head_id` and advances `active_head_id`.
    pub fn append(*_, role: MessageRole, content: []const u8, pinned: bool, ts_ms: i64): u64! {
        const tok = estTokens(content);
        return _.appendRaw(_.active_head_id, role, content, "", "", pinned, tok, ts_ms);
    }

    /// Appends a tool result message to `active_head_id` and advances `active_head_id`.
    pub fn appendTool(*_, tool_name: []const u8, tool_call_id: []const u8, content: []const u8, ts_ms: i64): u64! {
        const tok = estToolTokens(tool_name, tool_call_id, content);
        return _.appendRaw(_.active_head_id, MessageRole.Tool, content, tool_name, tool_call_id, false, tok, ts_ms);
    }

    /// Sets `active_head_id = node_id` so subsequent appends create a sibling branch without losing existing branches.
    pub fn forkFrom(*_, node_id: u64): void! {
        if (node_id != 0 && _.findNodeIndex(node_id) == null) {
            return SessionTreeError.NodeNotFound;
        }
        _.active_head_id = node_id;
    }

    /// Switches `active_head_id` to any existing node ID (or 0 for empty root).
    pub fn checkout(*_, leaf_id: u64): void! {
        if (leaf_id != 0 && _.findNodeIndex(leaf_id) == null) {
            return SessionTreeError.NodeNotFound;
        }
        _.active_head_id = leaf_id;
    }

    /// Returns an ordered root-to-leaf slice of nodes along the branch ending at `leaf_id`.
    /// Caller owns the returned slice (`alloc.free`), while string fields borrow from `SessionTree`.
    pub fn linearizePath(alloc: std.mem.Allocator, leaf_id: u64): []SessionNode! {
        if (leaf_id == 0) {
            return alloc.alloc(SessionNode, 0) catch return SessionTreeError.OutOfMemory;
        }
        let rev: std.ArrayListUnmanaged(SessionNode) = .empty;
        errdefer rev.deinit(alloc);

        let curr_id = leaf_id;
        let steps: usize = 0;
        while (curr_id != 0) {
            if (steps > _.nodes.items.len) {
                return SessionTreeError.CycleDetected;
            }
            const idx = _.findNodeIndex(curr_id) orelse return SessionTreeError.NodeNotFound;
            const node = _.nodes.items[idx].toPublic();
            rev.append(alloc, node) catch return SessionTreeError.OutOfMemory;
            curr_id = node.parent_id;
            steps += 1;
        }

        // Reverse in-place to obtain root-to-leaf order.
        let left: usize = 0;
        let right: usize = rev.items.len;
        while (left + 1 < right) {
            const tmp = rev.items[left];
            rev.items[left] = rev.items[right - 1];
            rev.items[right - 1] = tmp;
            left += 1;
            right -= 1;
        }

        return rev.toOwnedSlice(alloc) catch return SessionTreeError.OutOfMemory;
    }

    /// Returns an ordered root-to-leaf slice of nodes along the current active branch.
    pub fn linearizeActivePath(alloc: std.mem.Allocator): []SessionNode! {
        return _.linearizePath(alloc, _.active_head_id);
    }

    /// Returns all branch leaf node IDs (nodes with no children). Caller frees returned slice.
    pub fn listLeaves(alloc: std.mem.Allocator): []u64! {
        const count = _.nodes.items.len;
        if (count == 0) {
            return alloc.alloc(u64, 0) catch return SessionTreeError.OutOfMemory;
        }
        let has_child = alloc.alloc(bool, count) catch return SessionTreeError.OutOfMemory;
        defer alloc.free(has_child);
        let i: usize = 0;
        while (i < count) {
            has_child[i] = false;
            i += 1;
        }

        i = 0;
        while (i < count) {
            const pid = _.nodes.items[i].parent_id;
            if (pid != 0) {
                if (p_idx := _.findNodeIndex(pid)) {
                    has_child[p_idx] = true;
                }
            }
            i += 1;
        }

        let leaves: std.ArrayListUnmanaged(u64) = .empty;
        errdefer leaves.deinit(alloc);
        i = 0;
        while (i < count) {
            if (!has_child[i]) {
                leaves.append(alloc, _.nodes.items[i].id) catch return SessionTreeError.OutOfMemory;
            }
            i += 1;
        }
        return leaves.toOwnedSlice(alloc) catch return SessionTreeError.OutOfMemory;
    }

    // ========================================================================
    // 4. Token-Budgeted Context Compaction (Non-Destructive Branch Fork)
    // ========================================================================

    /// Builds a deterministic condensed summary of the compacted middle turns.
    static fn buildAutoSummary(
        alloc: std.mem.Allocator,
        path: []const SessionNode,
        prefix_len: usize,
        recent_start: usize,
        removed_count: usize,
    ): []u8! {
        let buf: std.ArrayListUnmanaged(u8) = .empty;
        errdefer buf.deinit(alloc);

        buf.appendSlice(alloc, "[Compacted ") catch return SessionTreeError.OutOfMemory;
        appendUsizeStr(alloc, *buf, removed_count)?;
        buf.appendSlice(alloc, " turns]") catch return SessionTreeError.OutOfMemory;

        let i: usize = prefix_len;
        let shown: usize = 0;
        while (i < recent_start && shown < 6) {
            const n = path[i];
            if (!n.pinned) {
                buf.appendSlice(alloc, " ") catch return SessionTreeError.OutOfMemory;
                buf.appendSlice(alloc, messageRoleToString(n.role)) catch return SessionTreeError.OutOfMemory;
                buf.appendSlice(alloc, ":") catch return SessionTreeError.OutOfMemory;
                const snippet = truncateUtf8(n.content, 40);
                buf.appendSlice(alloc, snippet) catch return SessionTreeError.OutOfMemory;
                if (n.content.len > snippet.len) {
                    buf.appendSlice(alloc, "...") catch return SessionTreeError.OutOfMemory;
                }
                buf.appendSlice(alloc, ";") catch return SessionTreeError.OutOfMemory;
                shown += 1;
            }
            i += 1;
        }

        return buf.toOwnedSlice(alloc) catch return SessionTreeError.OutOfMemory;
    }

    /// Compacts the active path to fit within `max_tokens` by preserving all `pinned` nodes
    /// and the most recent `keep_recent_turns` nodes verbatim, replacing older middle turns with
    /// a single `Summary` node on a forked branch so sibling branches remain 100% untouched.
    pub fn compactActivePath(
        *_,
        alloc: std.mem.Allocator,
        max_tokens: usize,
        keep_recent_turns: usize,
        summary_text: []const u8,
    ): CompactionResult! {
        const path = _.linearizeActivePath(alloc)?;
        defer alloc.free(path);

        let original_tokens: usize = 0;
        let i: usize = 0;
        while (i < path.len) {
            original_tokens += path[i].est_tokens;
            i += 1;
        }

        if (path.len == 0 || original_tokens <= max_tokens) {
            return CompactionResult {
                compacted: false,
                original_tokens: original_tokens,
                compacted_tokens: original_tokens,
                removed_nodes: 0,
                summary_node_id: 0,
                new_head_id: _.active_head_id,
            };
        }

        // 1. Identify contiguous pinned prefix (shared directly in the DAG without cloning).
        let prefix_len: usize = 0;
        while (prefix_len < path.len && path[prefix_len].pinned) {
            prefix_len += 1;
        }

        // 2. Determine initial recent tail start index.
        const max_tail = path.len - prefix_len;
        const clamped_keep = if (keep_recent_turns < max_tail) keep_recent_turns else max_tail;
        let recent_start: usize = path.len - clamped_keep;

        // 3. Calculate total pinned tokens across the entire active path.
        let pinned_tokens: usize = 0;
        i = 0;
        while (i < path.len) {
            if (path[i].pinned) {
                pinned_tokens += path[i].est_tokens;
            }
            i += 1;
        }

        // 4. Calculate non-pinned tokens in the recent tail; if even pinned + recent + minimum summary
        // exceeds `max_tokens`, shed oldest non-pinned turns from the recent window into the summary.
        let recent_non_pinned_tokens: usize = 0;
        i = recent_start;
        while (i < path.len) {
            if (!path[i].pinned) {
                recent_non_pinned_tokens += path[i].est_tokens;
            }
            i += 1;
        }

        const min_summary_tokens: usize = TOKEN_BASE_OVERHEAD;
        while (recent_start < path.len && pinned_tokens + recent_non_pinned_tokens + min_summary_tokens > max_tokens) {
            if (!path[recent_start].pinned) {
                recent_non_pinned_tokens -= path[recent_start].est_tokens;
            }
            recent_start += 1;
        }

        // Count how many non-pinned middle nodes are being compacted.
        let removed_count: usize = 0;
        i = prefix_len;
        while (i < recent_start) {
            if (!path[i].pinned) {
                removed_count += 1;
            }
            i += 1;
        }

        // If nothing could be compacted (e.g. all nodes are pinned), return without mutating.
        if (removed_count == 0) {
            return CompactionResult {
                compacted: false,
                original_tokens: original_tokens,
                compacted_tokens: original_tokens,
                removed_nodes: 0,
                summary_node_id: 0,
                new_head_id: _.active_head_id,
            };
        }

        // 5. Prepare summary content and fit within remaining token budget.
        let auto_summary_buf: ([]u8)? = null;
        defer {
            if (b := auto_summary_buf) {
                alloc.free(b);
            }
        }
        let raw_summary: []const u8 = summary_text;
        if (raw_summary.len == 0) {
            const generated = SessionTree.buildAutoSummary(alloc, path, prefix_len, recent_start, removed_count)?;
            auto_summary_buf = generated;
            raw_summary = generated;
        }

        const fixed_tokens = pinned_tokens + recent_non_pinned_tokens;
        const summary_budget: usize = if (max_tokens > fixed_tokens) max_tokens - fixed_tokens else TOKEN_BASE_OVERHEAD;
        const final_summary = fitTextToTokenBudget(raw_summary, summary_budget);

        // 6. Fork off the last contiguous pinned prefix node (or root 0) so sibling branches stay untouched.
        const base_parent_id: u64 = if (prefix_len > 0) path[prefix_len - 1].id else 0;
        const summary_ts: i64 = path[path.len - 1].created_at_ms;
        _.active_head_id = base_parent_id;

        // 7. Clone any pinned nodes that appeared in the compacted middle region.
        i = prefix_len;
        while (i < recent_start) {
            const n = path[i];
            if (n.pinned) {
                * = _.appendRaw(
                    _.active_head_id,
                    n.role,
                    n.content,
                    n.tool_name,
                    n.tool_call_id,
                    true,
                    n.est_tokens,
                    n.created_at_ms,
                )?;
            }
            i += 1;
        }

        // 8. Append the single condensed Summary node.
        const summary_id = _.append(MessageRole.Summary, final_summary, false, summary_ts)?;

        // 9. Clone the preserved recent turns verbatim onto the new compacted branch.
        i = recent_start;
        while (i < path.len) {
            const n = path[i];
            * = _.appendRaw(
                _.active_head_id,
                n.role,
                n.content,
                n.tool_name,
                n.tool_call_id,
                n.pinned,
                n.est_tokens,
                n.created_at_ms,
            )?;
            i += 1;
        }

        // 10. Compute final compacted token total.
        const new_path = _.linearizeActivePath(alloc)?;
        defer alloc.free(new_path);
        let compacted_tokens: usize = 0;
        i = 0;
        while (i < new_path.len) {
            compacted_tokens += new_path[i].est_tokens;
            i += 1;
        }

        return CompactionResult {
            compacted: true,
            original_tokens: original_tokens,
            compacted_tokens: compacted_tokens,
            removed_nodes: removed_count,
            summary_node_id: summary_id,
            new_head_id: _.active_head_id,
        };
    }

    // ========================================================================
    // 5. Strict RFC 8259 JSON Snapshot & Zstd 0B-Hibernation Round-Trip
    // ========================================================================

    /// Serializes the full branching session DAG to strict RFC 8259 JSON.
    /// Caller owns the returned slice (`alloc.free`).
    pub fn exportJson(alloc: std.mem.Allocator): []u8! {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);

        out.appendSlice(alloc, "{\"version\":") catch return SessionTreeError.OutOfMemory;
        appendU64Str(alloc, *out, SESSION_TREE_SCHEMA_VERSION as u64)?;
        out.appendSlice(alloc, ",\"active_head_id\":") catch return SessionTreeError.OutOfMemory;
        appendU64Str(alloc, *out, _.active_head_id)?;
        out.appendSlice(alloc, ",\"next_node_id\":") catch return SessionTreeError.OutOfMemory;
        appendU64Str(alloc, *out, _.next_node_id)?;
        out.appendSlice(alloc, ",\"nodes\":[") catch return SessionTreeError.OutOfMemory;

        let i: usize = 0;
        while (i < _.nodes.items.len) {
            if (i > 0) {
                out.append(alloc, ',') catch return SessionTreeError.OutOfMemory;
            }
            const n = _.nodes.items[i];
            out.appendSlice(alloc, "{\"id\":") catch return SessionTreeError.OutOfMemory;
            appendU64Str(alloc, *out, n.id)?;
            out.appendSlice(alloc, ",\"parent_id\":") catch return SessionTreeError.OutOfMemory;
            appendU64Str(alloc, *out, n.parent_id)?;
            out.appendSlice(alloc, ",\"role\":") catch return SessionTreeError.OutOfMemory;
            appendJsonEscapedString(alloc, *out, messageRoleToString(n.role))?;
            out.appendSlice(alloc, ",\"content\":") catch return SessionTreeError.OutOfMemory;
            appendJsonEscapedString(alloc, *out, n.content)?;
            out.appendSlice(alloc, ",\"tool_name\":") catch return SessionTreeError.OutOfMemory;
            appendJsonEscapedString(alloc, *out, n.tool_name)?;
            out.appendSlice(alloc, ",\"tool_call_id\":") catch return SessionTreeError.OutOfMemory;
            appendJsonEscapedString(alloc, *out, n.tool_call_id)?;
            out.appendSlice(alloc, ",\"pinned\":") catch return SessionTreeError.OutOfMemory;
            if (n.pinned) {
                out.appendSlice(alloc, "true") catch return SessionTreeError.OutOfMemory;
            } else {
                out.appendSlice(alloc, "false") catch return SessionTreeError.OutOfMemory;
            }
            out.appendSlice(alloc, ",\"est_tokens\":") catch return SessionTreeError.OutOfMemory;
            appendUsizeStr(alloc, *out, n.est_tokens)?;
            out.appendSlice(alloc, ",\"created_at_ms\":") catch return SessionTreeError.OutOfMemory;
            appendI64Str(alloc, *out, n.created_at_ms)?;
            out.append(alloc, '}') catch return SessionTreeError.OutOfMemory;
            i += 1;
        }

        out.appendSlice(alloc, "]}") catch return SessionTreeError.OutOfMemory;
        return out.toOwnedSlice(alloc) catch return SessionTreeError.OutOfMemory;
    }

    static fn parseNodeObject(alloc: std.mem.Allocator, cur: *JsonCursor): StoredNode! {
        cur.expectByte('{')?;
        cur.skipWs();
        if (cur.pos < cur.src.len && cur.src[cur.pos] == '}') {
            return SessionTreeError.InvalidJson;
        }

        let has_id = false;
        let has_role = false;
        let has_est_tokens = false;
        let id: u64 = 0;
        let parent_id: u64 = 0;
        let role: MessageRole = MessageRole.User;
        let content: []u8 = dupeBytes(alloc, "")?;
        errdefer alloc.free(content);
        let tool_name: []u8 = dupeBytes(alloc, "")?;
        errdefer alloc.free(tool_name);
        let tool_call_id: []u8 = dupeBytes(alloc, "")?;
        errdefer alloc.free(tool_call_id);
        let pinned = false;
        let tokens: usize = 0;
        let created_at_ms: i64 = 0;

        while (true) {
            const key = cur.parseStringAlloc(alloc)?;
            defer alloc.free(key);
            cur.expectByte(':')?;

            if (std.mem.eql(u8, key, "id")) {
                id = cur.parseU64()?;
                has_id = true;
            } else if (std.mem.eql(u8, key, "parent_id")) {
                parent_id = cur.parseU64()?;
            } else if (std.mem.eql(u8, key, "role")) {
                const role_str = cur.parseStringAlloc(alloc)?;
                defer alloc.free(role_str);
                role = messageRoleFromString(role_str)?;
                has_role = true;
            } else if (std.mem.eql(u8, key, "content")) {
                const next_content = cur.parseStringAlloc(alloc)?;
                alloc.free(content);
                content = next_content;
            } else if (std.mem.eql(u8, key, "tool_name")) {
                const next_tool = cur.parseStringAlloc(alloc)?;
                alloc.free(tool_name);
                tool_name = next_tool;
            } else if (std.mem.eql(u8, key, "tool_call_id")) {
                const next_cid = cur.parseStringAlloc(alloc)?;
                alloc.free(tool_call_id);
                tool_call_id = next_cid;
            } else if (std.mem.eql(u8, key, "pinned")) {
                pinned = cur.parseBool()?;
            } else if (std.mem.eql(u8, key, "est_tokens")) {
                tokens = (cur.parseU64()?) as usize;
                has_est_tokens = true;
            } else if (std.mem.eql(u8, key, "created_at_ms")) {
                created_at_ms = cur.parseI64()?;
            } else {
                cur.skipValue(0)?;
            }

            cur.skipWs();
            if (cur.pos >= cur.src.len) {
                return SessionTreeError.InvalidJson;
            }
            if (cur.src[cur.pos] == ',') {
                cur.pos += 1;
                continue;
            }
            if (cur.src[cur.pos] == '}') {
                cur.pos += 1;
                break;
            }
            return SessionTreeError.InvalidJson;
        }

        if (!has_id || id == 0 || !has_role) {
            return SessionTreeError.InvalidSnapshot;
        }
        if (!has_est_tokens) {
            tokens = if (role == MessageRole.Tool) estToolTokens(tool_name, tool_call_id, content) else estTokens(content);
        }

        return StoredNode {
            id: id,
            parent_id: parent_id,
            role: role,
            content: content,
            tool_name: tool_name,
            tool_call_id: tool_call_id,
            pinned: pinned,
            est_tokens: tokens,
            created_at_ms: created_at_ms,
        };
    }

    /// Reconstructs a `SessionTree` from a strict RFC 8259 JSON snapshot.
    pub static fn importJson(alloc: std.mem.Allocator, json: []const u8): SessionTree! {
        let cur = JsonCursor { src: json, pos: 0 };
        cur.expectByte('{')?;
        cur.skipWs();
        if (cur.pos >= cur.src.len) {
            return SessionTreeError.InvalidJson;
        }

        let tree = SessionTree.init(alloc);
        errdefer tree.deinit();

        let has_nodes = false;
        let parsed_active_head: u64 = 0;
        let parsed_next_id: u64 = 1;

        if (cur.src[cur.pos] != '}') {
            while (true) {
                const key = cur.parseStringAlloc(alloc)?;
                defer alloc.free(key);
                cur.expectByte(':')?;

                if (std.mem.eql(u8, key, "version")) {
                    const ver = cur.parseU64()?;
                    if (ver != (SESSION_TREE_SCHEMA_VERSION as u64)) {
                        return SessionTreeError.InvalidSnapshot;
                    }
                } else if (std.mem.eql(u8, key, "active_head_id")) {
                    parsed_active_head = cur.parseU64()?;
                } else if (std.mem.eql(u8, key, "next_node_id")) {
                    parsed_next_id = cur.parseU64()?;
                } else if (std.mem.eql(u8, key, "nodes")) {
                    has_nodes = true;
                    cur.expectByte('[')?;
                    cur.skipWs();
                    if (cur.pos < cur.src.len && cur.src[cur.pos] == ']') {
                        cur.pos += 1;
                    } else {
                        while (true) {
                            let node = SessionTree.parseNodeObject(alloc, *cur)?;
                            tree.nodes.append(alloc, node) catch {
                                node.deinit(alloc);
                                return SessionTreeError.OutOfMemory;
                            };
                            cur.skipWs();
                            if (cur.pos >= cur.src.len) {
                                return SessionTreeError.InvalidJson;
                            }
                            if (cur.src[cur.pos] == ',') {
                                cur.pos += 1;
                                continue;
                            }
                            if (cur.src[cur.pos] == ']') {
                                cur.pos += 1;
                                break;
                            }
                            return SessionTreeError.InvalidJson;
                        }
                    }
                } else {
                    cur.skipValue(0)?;
                }

                cur.skipWs();
                if (cur.pos >= cur.src.len) {
                    return SessionTreeError.InvalidJson;
                }
                if (cur.src[cur.pos] == ',') {
                    cur.pos += 1;
                    continue;
                }
                if (cur.src[cur.pos] == '}') {
                    cur.pos += 1;
                    break;
                }
                return SessionTreeError.InvalidJson;
            }
        } else {
            cur.pos += 1;
        }

        cur.skipWs();
        if (cur.pos != cur.src.len || !has_nodes) {
            return SessionTreeError.InvalidJson;
        }

        // Validate active_head_id & compute safe next_node_id.
        let max_id: u64 = 0;
        let i: usize = 0;
        while (i < tree.nodes.items.len) {
            if (tree.nodes.items[i].id > max_id) {
                max_id = tree.nodes.items[i].id;
            }
            i += 1;
        }

        if (parsed_active_head != 0 && tree.findNodeIndex(parsed_active_head) == null) {
            return SessionTreeError.NodeNotFound;
        }
        tree.active_head_id = parsed_active_head;
        tree.next_node_id = if (parsed_next_id > max_id) parsed_next_id else max_id + 1;

        return tree;
    }

    /// Exports a Zstd-compressed snapshot (with XXH64 checksum) for Capdux 0B hibernation.
    /// Caller owns the returned slice (`alloc.free`).
    pub fn exportZstdSnapshot(alloc: std.mem.Allocator, level: i32): []u8! {
        const json = _.exportJson(alloc)?;
        defer alloc.free(json);
        return zstdCompressWithLevel(alloc, json, level, true) catch return SessionTreeError.CompressionFailed;
    }

    /// Restores a `SessionTree` from a Zstd-compressed hibernation snapshot.
    pub static fn importZstdSnapshot(alloc: std.mem.Allocator, compressed: []const u8): SessionTree! {
        const json = zstdDecompress(alloc, compressed, DEFAULT_MAX_SNAPSHOT_BYTES) catch return SessionTreeError.DecompressionFailed;
        defer alloc.free(json);
        return SessionTree.importJson(alloc, json);
    }
}
