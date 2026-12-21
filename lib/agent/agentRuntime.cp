// Origin: Pure-CP Stdlib (Dual-Mode Ultra-Low-Memory AI Agent Runtime & Session Facade) | Created: 2026-12-16
// Unified `AgentRuntime` facade and `AgentSession` conversation state machine:
//   - Globally shared immutable `shared_system_prompt` / `shared_tool_schema` slices (0B per-user duplication)
//   - Bounded `AgentMessage` history with deterministic `estimateTokens()` and `compactIfNeeded(alloc, max_tokens)`
//   - Deterministic binary serialization + RFC 8878 Zstd compression (`exportCompressed` / `importCompressed`)
//   - Dual-mode `AgentRuntime`:
//       Mode A (Standalone Local User): `LocalSqliteSessionStore` + `ZstdWarmPool`
//       Mode B (Capdux Hosted Actor):   `ExternalStoreHooks` (0B idle host RAM when hibernated)
//       Mode C (In-Memory Zstd Warm):   `ZstdWarmPool` only (zero disk I/O)
//   - `hibernate(alloc, session_id)` compresses -> persists -> frees uncompressed message buffers
//   - `wake(alloc, session_id)` restores session from warm pool or cold store in <1ms

import std from "std";
import { OwnedBytes, ManagedVec } from "cap:col";
import { zstdCompress, zstdDecompress } from "cap:pack";
import {
    SessionStorageMode,
    ZstdWarmPool,
    LocalSqliteSessionStore,
    ExternalStoreHooks,
    CompressedStoreError,
    WARM_POOL_DEFAULT_MAX_DECOMPRESSED,
} from "./compressedStore.cp";

// ============================================================================
// 1. Constants, Errors & Message Role Enum
// ============================================================================

/// Binary wire magic ("AGRT" = 0x41475254) for serialized `AgentSession` payloads.
pub const AGENT_SESSION_MAGIC: u32 = 0x41475254;

/// Binary wire format version for `AgentSession`.
pub const AGENT_SESSION_VERSION: u16 = 1;

const SESSION_HEADER_LEN: usize = 44;
const SESSION_MSG_HEADER_LEN: usize = 13;
const SUMMARY_SNIPPET_CAP: usize = 96;
const SUMMARY_MAX_BYTES: usize = 512;

/// Explicit error variants returned by `AgentSession` and `AgentRuntime`.
pub err AgentRuntimeError {
    OutOfMemory,
    InvalidSessionId,
    SessionNotFound,
    InvalidBinaryFormat,
    UnsupportedVersion,
    TruncatedPayload,
    CompressionFailed,
    DecompressionFailed,
    StorageFailed,
    HooksNotConfigured,
}

/// Conversation role for an `AgentMessage`.
pub enum AgentRole: u8 {
    System = 0,
    User = 1,
    Assistant = 2,
    Tool = 3,
}

// ============================================================================
// 2. Internal Binary Little-Endian & Slice Helpers
// ============================================================================

fn appendU8(out: *OwnedBytes, v: u8): void ! AgentRuntimeError {
    out.appendByte(v) catch return AgentRuntimeError.OutOfMemory;
}

fn appendU16LE(out: *OwnedBytes, v: u16): void ! AgentRuntimeError {
    const buf: [2]u8 = [
        @as(u8, @truncate(v & 0xFF)),
        @as(u8, @truncate((v >> 8) & 0xFF)),
    ];
    out.appendSlice(buf[0..]) catch return AgentRuntimeError.OutOfMemory;
}

fn appendU32LE(out: *OwnedBytes, v: u32): void ! AgentRuntimeError {
    const buf: [4]u8 = [
        @as(u8, @truncate(v & 0xFF)),
        @as(u8, @truncate((v >> 8) & 0xFF)),
        @as(u8, @truncate((v >> 16) & 0xFF)),
        @as(u8, @truncate((v >> 24) & 0xFF)),
    ];
    out.appendSlice(buf[0..]) catch return AgentRuntimeError.OutOfMemory;
}

fn appendU64LE(out: *OwnedBytes, v: u64): void ! AgentRuntimeError {
    const buf: [8]u8 = [
        @as(u8, @truncate(v & 0xFF)),
        @as(u8, @truncate((v >> 8) & 0xFF)),
        @as(u8, @truncate((v >> 16) & 0xFF)),
        @as(u8, @truncate((v >> 24) & 0xFF)),
        @as(u8, @truncate((v >> 32) & 0xFF)),
        @as(u8, @truncate((v >> 40) & 0xFF)),
        @as(u8, @truncate((v >> 48) & 0xFF)),
        @as(u8, @truncate((v >> 56) & 0xFF)),
    ];
    out.appendSlice(buf[0..]) catch return AgentRuntimeError.OutOfMemory;
}

fn readU16LE(data: []const u8, off: usize): u16 {
    return (@as(u16, data[off])) | (@as(u16, data[off + 1]) << 8);
}

fn readU32LE(data: []const u8, off: usize): u32 {
    return (@as(u32, data[off])) |
        (@as(u32, data[off + 1]) << 8) |
        (@as(u32, data[off + 2]) << 16) |
        (@as(u32, data[off + 3]) << 24);
}

fn readU64LE(data: []const u8, off: usize): u64 {
    return (@as(u64, data[off])) |
        (@as(u64, data[off + 1]) << 8) |
        (@as(u64, data[off + 2]) << 16) |
        (@as(u64, data[off + 3]) << 24) |
        (@as(u64, data[off + 4]) << 32) |
        (@as(u64, data[off + 5]) << 40) |
        (@as(u64, data[off + 6]) << 48) |
        (@as(u64, data[off + 7]) << 56);
}

fn encodeZigZag64(v: i64): u64 {
    if (v >= 0) {
        return @as(u64, @intCast(v)) << 1;
    }
    const mag: u64 = @as(u64, @intCast(-(v + 1)));
    return (mag << 1) | 1;
}

fn decodeZigZag64(u: u64): i64 {
    if ((u & 1) == 0) {
        return @as(i64, @intCast(u >> 1));
    }
    return -@as(i64, @intCast(u >> 1)) - 1;
}

fn roleFromByte(b: u8): AgentRole? {
    if (b == 0) return AgentRole.System;
    if (b == 1) return AgentRole.User;
    if (b == 2) return AgentRole.Assistant;
    if (b == 3) return AgentRole.Tool;
    return null;
}

fn roleToByte(r: AgentRole): u8 {
    if (r == AgentRole.System) return 0;
    if (r == AgentRole.User) return 1;
    if (r == AgentRole.Assistant) return 2;
    return 3;
}

fn dupeBytes(alloc: std.mem.Allocator, src: []const u8): []u8 ! AgentRuntimeError {
    if (src.len == 0) return "";
    const out: []u8 = unsafe { alloc.alloc(u8, src.len) } catch return AgentRuntimeError.OutOfMemory;
    @memcpy(out, src);
    return out;
}

fn estimateStrTokens(s: []const u8): u32 {
    if (s.len == 0) return 0;
    const est: usize = (s.len + 3) / 4;
    if (est > 0xFFFFFFFF) return 0xFFFFFFFF;
    return @as(u32, @intCast(est));
}

fn satAddU32(a: u32, b: u32): u32 {
    const sum: u64 = @as(u64, a) + @as(u64, b);
    if (sum > 0xFFFFFFFF) return 0xFFFFFFFF;
    return @as(u32, @intCast(sum));
}

fn mapStoreError(e: CompressedStoreError): AgentRuntimeError {
    if (e == CompressedStoreError.OutOfMemory) return AgentRuntimeError.OutOfMemory;
    if (e == CompressedStoreError.CompressFailed) return AgentRuntimeError.CompressionFailed;
    if (e == CompressedStoreError.DecompressFailed) return AgentRuntimeError.DecompressionFailed;
    if (e == CompressedStoreError.NotFound) return AgentRuntimeError.SessionNotFound;
    if (e == CompressedStoreError.InvalidSessionId) return AgentRuntimeError.InvalidSessionId;
    if (e == CompressedStoreError.ExternalHookMissing) return AgentRuntimeError.HooksNotConfigured;
    return AgentRuntimeError.StorageFailed;
}

// ============================================================================
// 3. AgentMessage (Owned Conversation Turn Record)
// ============================================================================

/// Single conversation message owned by an `AgentSession`.
pub struct AgentMessage {
    role: AgentRole = AgentRole.User,
    content: []u8 = "",
    tool_name: []u8 = "",
    tool_call_id: []u8 = "",

    /// Allocates an owned `AgentMessage` by cloning the provided string slices.
    pub static fn cloneFrom(
        alloc: std.mem.Allocator,
        role: AgentRole,
        content: string,
        tool_name: string = "",
        tool_call_id: string = "",
    ): AgentMessage ! AgentRuntimeError {
        const c_buf = dupeBytes(alloc, content)?;
        errdefer {
            if (c_buf.len > 0) {
                unsafe { alloc.free(c_buf); }
            }
        }
        const tn_buf = dupeBytes(alloc, tool_name)?;
        errdefer {
            if (tn_buf.len > 0) {
                unsafe { alloc.free(tn_buf); }
            }
        }
        const tc_buf = dupeBytes(alloc, tool_call_id)?;
        return AgentMessage {
            role: role,
            content: c_buf,
            tool_name: tn_buf,
            tool_call_id: tc_buf,
        };
    }

    /// Returns read-only string view of `content`.
    pub fn contentStr(): string {
        return _.content;
    }

    /// Returns read-only string view of `tool_name`.
    pub fn toolNameStr(): string {
        return _.tool_name;
    }

    /// Returns read-only string view of `tool_call_id`.
    pub fn toolCallIdStr(): string {
        return _.tool_call_id;
    }

    /// Fast deterministic token count estimate (~4 bytes/token + 4-token framing overhead).
    pub fn estimateTokens(): u32 {
        let total: u32 = 4;
        total = satAddU32(total, estimateStrTokens(_.content));
        total = satAddU32(total, estimateStrTokens(_.tool_name));
        total = satAddU32(total, estimateStrTokens(_.tool_call_id));
        return total;
    }

    /// Releases heap buffers owned by this message.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.content.len > 0) {
            unsafe { alloc.free(_.content); }
            _.content = "";
        }
        if (_.tool_name.len > 0) {
            unsafe { alloc.free(_.tool_name); }
            _.tool_name = "";
        }
        if (_.tool_call_id.len > 0) {
            unsafe { alloc.free(_.tool_call_id); }
            _.tool_call_id = "";
        }
    }
}

// ============================================================================
// 4. AgentSession (Shared Immutable Prompt + Bounded Messages + Zstd Codec)
// ============================================================================

/// Lightweight AI Agent conversation state.
/// `shared_system_prompt` and `shared_tool_schema` are globally shared immutable slices
/// (never cloned or serialized per user — zero per-user memory duplication across 100k+ agents).
pub struct AgentSession {
    session_id: []u8 = "",
    shared_system_prompt: string = "",
    shared_tool_schema: string = "",
    messages: ManagedVec<AgentMessage>,
    max_messages: usize = 64,
    summary_text: []u8 = "",
    turn_count: u32 = 0,
    tool_call_count: u32 = 0,
    compaction_count: u32 = 0,
    updated_at: i64 = 0,

    /// Initializes a new `AgentSession` with globally shared immutable prompt/schema slices.
    pub static fn init(
        alloc: std.mem.Allocator,
        session_id: string,
        shared_system_prompt: string = "",
        shared_tool_schema: string = "",
        max_messages: usize = 64,
    ): AgentSession ! AgentRuntimeError {
        if (session_id.len == 0) {
            return AgentRuntimeError.InvalidSessionId;
        }
        const sid_copy = dupeBytes(alloc, session_id)?;
        const cap: usize = if (max_messages > 0) max_messages else 64;
        return AgentSession {
            session_id: sid_copy,
            shared_system_prompt: shared_system_prompt,
            shared_tool_schema: shared_tool_schema,
            messages: ManagedVec<AgentMessage>.init(alloc),
            max_messages: cap,
            summary_text: "",
            turn_count: 0,
            tool_call_count: 0,
            compaction_count: 0,
            updated_at: 0,
        };
    }

    /// Returns read-only `session_id` slice.
    pub fn id(): string {
        return _.session_id;
    }

    /// Returns number of active conversation messages currently in memory.
    pub fn messageCount(): usize {
        return _.messages.items.len;
    }

    /// Returns read-only slice of all conversation messages.
    pub fn messageSlice(): []const AgentMessage {
        return _.messages.items;
    }

    /// Returns read-only view of the rolling compaction summary text.
    pub fn summary(): string {
        return _.summary_text;
    }

    /// Appends a message to the bounded history. If `messages.len` exceeds `max_messages`,
    /// evicts the oldest non-System message and frees its heap buffers immediately.
    pub fn pushMessage(
        *_,
        alloc: std.mem.Allocator,
        role: AgentRole,
        content: string,
        tool_name: string = "",
        tool_call_id: string = "",
    ): void ! AgentRuntimeError {
        let msg = AgentMessage.cloneFrom(alloc, role, content, tool_name, tool_call_id)?;
        errdefer msg.deinit(alloc);

        _.messages.push(msg) catch return AgentRuntimeError.OutOfMemory;
        if (role == AgentRole.User) {
            _.turn_count = satAddU32(_.turn_count, 1);
        } else if (role == AgentRole.Tool) {
            _.tool_call_count = satAddU32(_.tool_call_count, 1);
        }

        // Enforce bounded message cap by evicting oldest non-System message.
        while (_.messages.items.len > _.max_messages) {
            let evict_idx: usize? = null;
            let i: usize = 0;
            while (i < _.messages.items.len) : (i += 1) {
                if (_.messages.items[i].role != AgentRole.System) {
                    evict_idx = i;
                    break;
                }
            }
            if (idx := evict_idx) {
                _.messages.items[idx].deinit(alloc);
                * = _.messages.orderedRemove(idx);
            } else {
                _.messages.items[0].deinit(alloc);
                * = _.messages.orderedRemove(0);
            }
        }
    }

    /// Estimates total prompt tokens across shared system prompt, shared tool schema,
    /// rolling compaction summary, and all active messages.
    pub fn estimateTokens(): u32 {
        let total: u32 = estimateStrTokens(_.shared_system_prompt);
        total = satAddU32(total, estimateStrTokens(_.shared_tool_schema));
        total = satAddU32(total, estimateStrTokens(_.summary_text));
        let i: usize = 0;
        while (i < _.messages.items.len) : (i += 1) {
            total = satAddU32(total, _.messages.items[i].estimateTokens());
        }
        return total;
    }

    /// Evicts and summarizes oldest non-System turns cleanly until `estimateTokens() <= max_tokens`
    /// (always preserving at least the most recent 2 messages when possible).
    /// Returns the number of evicted messages.
    pub fn compactIfNeeded(
        *_,
        alloc: std.mem.Allocator,
        max_tokens: u32,
    ): usize ! AgentRuntimeError {
        if (max_tokens == 0 || _.estimateTokens() <= max_tokens) {
            return 0;
        }

        let evicted: usize = 0;
        let last_snippet_buf: [SUMMARY_SNIPPET_CAP]u8 = [0; SUMMARY_SNIPPET_CAP];
        let last_snippet_len: usize = 0;

        while (_.estimateTokens() > max_tokens && _.messages.items.len > 2) {
            // Find oldest non-System message outside the protected last-2 tail.
            const search_limit: usize = _.messages.items.len - 2;
            let victim_idx: usize? = null;
            let i: usize = 0;
            while (i < search_limit) : (i += 1) {
                if (_.messages.items[i].role != AgentRole.System) {
                    victim_idx = i;
                    break;
                }
            }
            if (idx := victim_idx) {
                const c = _.messages.items[idx].content;
                const copy_n: usize = if (c.len < SUMMARY_SNIPPET_CAP) c.len else SUMMARY_SNIPPET_CAP;
                if (copy_n > 0) {
                    @memcpy(last_snippet_buf[0..copy_n], c[0..copy_n]);
                }
                last_snippet_len = copy_n;

                _.messages.items[idx].deinit(alloc);
                * = _.messages.orderedRemove(idx);
                evicted += 1;
            } else {
                break;
            }
        }

        if (evicted > 0) {
            _.compaction_count = satAddU32(_.compaction_count, 1);

            // Build bounded rolling summary note so context continuity is preserved without bloat.
            let sb = OwnedBytes.init(alloc);
            defer sb.deinit();

            if (_.summary_text.len > 0) {
                const keep_prev: usize = if (_.summary_text.len > 256) 256 else _.summary_text.len;
                sb.appendSlice(_.summary_text[0..keep_prev]) catch return AgentRuntimeError.OutOfMemory;
                sb.appendSlice(" | ") catch return AgentRuntimeError.OutOfMemory;
            }
            sb.appendSlice("[compacted]: ") catch return AgentRuntimeError.OutOfMemory;
            if (last_snippet_len > 0) {
                sb.appendSlice(last_snippet_buf[0..last_snippet_len]) catch return AgentRuntimeError.OutOfMemory;
            } else {
                sb.appendSlice("older turns evicted") catch return AgentRuntimeError.OutOfMemory;
            }

            const final_len: usize = if (sb.length() > SUMMARY_MAX_BYTES) SUMMARY_MAX_BYTES else sb.length();
            const new_summary = dupeBytes(alloc, sb.asSlice()[0..final_len])?;
            if (_.summary_text.len > 0) {
                unsafe { alloc.free(_.summary_text); }
            }
            _.summary_text = new_summary;
        }

        return evicted;
    }

    /// Serializes this session into a deterministic little-endian binary payload.
    /// Shared immutable prompt/schema slices are intentionally omitted (0B per session).
    /// Caller owns the returned slice (`alloc.free`).
    pub fn exportRaw(alloc: std.mem.Allocator): []u8 ! AgentRuntimeError {
        let out = OwnedBytes.init(alloc);
        defer out.deinit();

        appendU32LE(*out, AGENT_SESSION_MAGIC)?;
        appendU16LE(*out, AGENT_SESSION_VERSION)?;
        appendU8(*out, 0)?; // flags
        appendU8(*out, 0)?; // reserved
        appendU32LE(*out, _.turn_count)?;
        appendU32LE(*out, _.tool_call_count)?;
        appendU32LE(*out, _.compaction_count)?;
        appendU32LE(*out, @as(u32, @intCast(_.max_messages)))?;
        appendU64LE(*out, encodeZigZag64(_.updated_at))?;
        appendU32LE(*out, @as(u32, @intCast(_.session_id.len)))?;
        appendU32LE(*out, @as(u32, @intCast(_.summary_text.len)))?;
        appendU32LE(*out, @as(u32, @intCast(_.messages.items.len)))?;

        if (_.session_id.len > 0) {
            out.appendSlice(_.session_id) catch return AgentRuntimeError.OutOfMemory;
        }
        if (_.summary_text.len > 0) {
            out.appendSlice(_.summary_text) catch return AgentRuntimeError.OutOfMemory;
        }

        let i: usize = 0;
        while (i < _.messages.items.len) : (i += 1) {
            const m = _.messages.items[i];
            appendU8(*out, roleToByte(m.role))?;
            appendU32LE(*out, @as(u32, @intCast(m.content.len)))?;
            appendU32LE(*out, @as(u32, @intCast(m.tool_name.len)))?;
            appendU32LE(*out, @as(u32, @intCast(m.tool_call_id.len)))?;
            if (m.content.len > 0) {
                out.appendSlice(m.content) catch return AgentRuntimeError.OutOfMemory;
            }
            if (m.tool_name.len > 0) {
                out.appendSlice(m.tool_name) catch return AgentRuntimeError.OutOfMemory;
            }
            if (m.tool_call_id.len > 0) {
                out.appendSlice(m.tool_call_id) catch return AgentRuntimeError.OutOfMemory;
            }
        }

        return out.toOwnedSlice() catch return AgentRuntimeError.OutOfMemory;
    }

    /// Binary-serializes and Zstd-compresses this session into a compact owned `[]u8` blob.
    /// Caller owns the returned slice (`alloc.free`).
    pub fn exportCompressed(alloc: std.mem.Allocator): []u8 ! AgentRuntimeError {
        const raw = _.exportRaw(alloc)?;
        defer { unsafe { alloc.free(raw); } }

        const compressed: []u8 = zstdCompress(alloc, raw, true) catch {
            return AgentRuntimeError.CompressionFailed;
        };
        return compressed;
    }

    /// Deserializes an uncompressed binary payload into an owned `AgentSession`,
    /// re-attaching the globally shared immutable prompt and tool schema slices.
    pub static fn importRaw(
        alloc: std.mem.Allocator,
        raw: []const u8,
        shared_system_prompt: string = "",
        shared_tool_schema: string = "",
    ): AgentSession ! AgentRuntimeError {
        if (raw.len < SESSION_HEADER_LEN) {
            return AgentRuntimeError.TruncatedPayload;
        }
        if (readU32LE(raw, 0) != AGENT_SESSION_MAGIC) {
            return AgentRuntimeError.InvalidBinaryFormat;
        }
        if (readU16LE(raw, 4) != AGENT_SESSION_VERSION) {
            return AgentRuntimeError.UnsupportedVersion;
        }

        const turn_count = readU32LE(raw, 8);
        const tool_call_count = readU32LE(raw, 12);
        const compaction_count = readU32LE(raw, 16);
        const max_messages: usize = @as(usize, readU32LE(raw, 20));
        const updated_at = decodeZigZag64(readU64LE(raw, 24));
        const sid_len: usize = @as(usize, readU32LE(raw, 32));
        const summary_len: usize = @as(usize, readU32LE(raw, 36));
        const msg_count: usize = @as(usize, readU32LE(raw, 40));

        let pos: usize = SESSION_HEADER_LEN;
        if (sid_len == 0 || pos + sid_len > raw.len) {
            return AgentRuntimeError.TruncatedPayload;
        }
        const sid_slice = raw[pos .. pos + sid_len];
        pos += sid_len;

        if (pos + summary_len > raw.len) {
            return AgentRuntimeError.TruncatedPayload;
        }
        const summary_slice = raw[pos .. pos + summary_len];
        pos += summary_len;

        let sess = AgentSession.init(
            alloc,
            sid_slice,
            shared_system_prompt,
            shared_tool_schema,
            max_messages,
        )?;
        errdefer sess.deinit(alloc);

        sess.turn_count = turn_count;
        sess.tool_call_count = tool_call_count;
        sess.compaction_count = compaction_count;
        sess.updated_at = updated_at;
        if (summary_len > 0) {
            sess.summary_text = dupeBytes(alloc, summary_slice)?;
        }

        let i: usize = 0;
        while (i < msg_count) : (i += 1) {
            if (pos + SESSION_MSG_HEADER_LEN > raw.len) {
                return AgentRuntimeError.TruncatedPayload;
            }
            const role_opt = roleFromByte(raw[pos]);
            if (role_opt == null) {
                return AgentRuntimeError.InvalidBinaryFormat;
            }
            const role = role_opt.?;
            const c_len: usize = @as(usize, readU32LE(raw, pos + 1));
            const tn_len: usize = @as(usize, readU32LE(raw, pos + 5));
            const tc_len: usize = @as(usize, readU32LE(raw, pos + 9));
            pos += SESSION_MSG_HEADER_LEN;

            if (pos + c_len > raw.len) return AgentRuntimeError.TruncatedPayload;
            const c_slice = raw[pos .. pos + c_len];
            pos += c_len;

            if (pos + tn_len > raw.len) return AgentRuntimeError.TruncatedPayload;
            const tn_slice = raw[pos .. pos + tn_len];
            pos += tn_len;

            if (pos + tc_len > raw.len) return AgentRuntimeError.TruncatedPayload;
            const tc_slice = raw[pos .. pos + tc_len];
            pos += tc_len;

            let msg = AgentMessage.cloneFrom(alloc, role, c_slice, tn_slice, tc_slice)?;
            errdefer msg.deinit(alloc);
            sess.messages.push(msg) catch return AgentRuntimeError.OutOfMemory;
        }

        return sess;
    }

    /// Zstd-decompresses `blob` and deserializes it into an owned `AgentSession`.
    pub static fn importCompressed(
        alloc: std.mem.Allocator,
        blob: []const u8,
        shared_system_prompt: string = "",
        shared_tool_schema: string = "",
    ): AgentSession ! AgentRuntimeError {
        if (blob.len == 0) {
            return AgentRuntimeError.DecompressionFailed;
        }
        const raw: []u8 = zstdDecompress(alloc, blob, WARM_POOL_DEFAULT_MAX_DECOMPRESSED) catch {
            return AgentRuntimeError.DecompressionFailed;
        };
        defer { unsafe { alloc.free(raw); } }

        return AgentSession.importRaw(alloc, raw, shared_system_prompt, shared_tool_schema);
    }

    /// Frees all owned session buffers (`session_id`, `summary_text`, and all `messages`).
    /// Does NOT free globally shared immutable `shared_system_prompt` or `shared_tool_schema`.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.messages.items.len) : (i += 1) {
            _.messages.items[i].deinit(alloc);
        }
        _.messages.deinit();
        if (_.summary_text.len > 0) {
            unsafe { alloc.free(_.summary_text); }
            _.summary_text = "";
        }
        if (_.session_id.len > 0) {
            unsafe { alloc.free(_.session_id); }
            _.session_id = "";
        }
    }
}

// ============================================================================
// 5. AgentRuntime (Dual-Mode Standalone Local SQLite vs Capdux Hosted Actor)
// ============================================================================

/// Unified dual-mode AI Agent runtime orchestrator:
///   - **Mode A (`LocalSqlite`)**: `LocalSqliteSessionStore` + `ZstdWarmPool` (ordinary laptop/CLI users)
///   - **Mode B (`CapduxActorCallback`)**: `ExternalStoreHooks` (0B idle host RAM when hibernated into Capdux)
///   - **Mode C (`InMemoryZstdWarm`)**: `ZstdWarmPool` only (cross-platform Zstd heap without disk I/O)
pub struct AgentRuntime {
    mode: SessionStorageMode = SessionStorageMode.InMemoryZstdWarm,
    shared_system_prompt: string = "",
    shared_tool_schema: string = "",
    default_max_messages: usize = 64,
    default_max_tokens: u32 = 32768,
    warm_pool: ZstdWarmPool = ZstdWarmPool.init(3),
    sqlite_store: LocalSqliteSessionStore? = null,
    external_hooks: ExternalStoreHooks = ExternalStoreHooks {},
    active_sessions: ManagedVec<AgentSession>? = null,
    hibernations_total: u64 = 0,
    wakes_total: u64 = 0,

    /// Mode A: Standalone local runtime backed by `LocalSqliteSessionStore` at `db_path` + `ZstdWarmPool`.
    pub static fn initLocalSqlite(
        db_path: []const u8,
        shared_system_prompt: string = "",
        shared_tool_schema: string = "",
    ): AgentRuntime ! AgentRuntimeError {
        const store = LocalSqliteSessionStore.open(db_path) catch |e| {
            return mapStoreError(e);
        };
        return AgentRuntime {
            mode: SessionStorageMode.LocalSqlite,
            shared_system_prompt: shared_system_prompt,
            shared_tool_schema: shared_tool_schema,
            default_max_messages: 64,
            default_max_tokens: 32768,
            warm_pool: ZstdWarmPool.init(3),
            sqlite_store: store,
            external_hooks: ExternalStoreHooks {},
            active_sessions: null,
            hibernations_total: 0,
            wakes_total: 0,
        };
    }

    /// Mode A (in-memory SQLite): Standalone runtime backed by `:memory:` SQLite + `ZstdWarmPool`.
    pub static fn initLocalMemorySqlite(
        shared_system_prompt: string = "",
        shared_tool_schema: string = "",
    ): AgentRuntime ! AgentRuntimeError {
        const store = LocalSqliteSessionStore.openMemory() catch |e| {
            return mapStoreError(e);
        };
        return AgentRuntime {
            mode: SessionStorageMode.LocalSqlite,
            shared_system_prompt: shared_system_prompt,
            shared_tool_schema: shared_tool_schema,
            default_max_messages: 64,
            default_max_tokens: 32768,
            warm_pool: ZstdWarmPool.init(3),
            sqlite_store: store,
            external_hooks: ExternalStoreHooks {},
            active_sessions: null,
            hibernations_total: 0,
            wakes_total: 0,
        };
    }

    /// Mode B: Capdux hosted Actor runtime backed by zero-`anyopaque` `ExternalStoreHooks`
    /// (`_.kv.put` / `_.kv.get` / `{sleep, state}` / 3-node `ha_repl`), achieving 0B idle host RAM.
    pub static fn initCapduxActor(
        hooks: ExternalStoreHooks,
        shared_system_prompt: string = "",
        shared_tool_schema: string = "",
    ): AgentRuntime ! AgentRuntimeError {
        if (!hooks.isReady()) {
            return AgentRuntimeError.HooksNotConfigured;
        }
        return AgentRuntime {
            mode: SessionStorageMode.CapduxActorCallback,
            shared_system_prompt: shared_system_prompt,
            shared_tool_schema: shared_tool_schema,
            default_max_messages: 64,
            default_max_tokens: 32768,
            warm_pool: ZstdWarmPool.init(3),
            sqlite_store: null,
            external_hooks: hooks,
            active_sessions: null,
            hibernations_total: 0,
            wakes_total: 0,
        };
    }

    /// Mode C: Pure user-space Zstd warm-memory runtime (cross-platform, zero disk I/O).
    pub static fn initInMemoryWarm(
        shared_system_prompt: string = "",
        shared_tool_schema: string = "",
    ): AgentRuntime {
        return AgentRuntime {
            mode: SessionStorageMode.InMemoryZstdWarm,
            shared_system_prompt: shared_system_prompt,
            shared_tool_schema: shared_tool_schema,
            default_max_messages: 64,
            default_max_tokens: 32768,
            warm_pool: ZstdWarmPool.init(3),
            sqlite_store: null,
            external_hooks: ExternalStoreHooks {},
            active_sessions: null,
            hibernations_total: 0,
            wakes_total: 0,
        };
    }

    fn findActiveIndex(session_id: string): usize? {
        if (sessions := _.active_sessions) {
            let i: usize = 0;
            while (i < sessions.items.len) : (i += 1) {
                if (std.mem.eql(u8, sessions.items[i].session_id, session_id)) {
                    return i;
                }
            }
        }
        return null;
    }

    /// Creates and activates a new `AgentSession` (or returns the existing live session).
    pub fn createSession(
        *_,
        alloc: std.mem.Allocator,
        session_id: string,
        now_ms: i64 = 0,
    ): (*AgentSession) ! AgentRuntimeError {
        if (idx := _.findActiveIndex(session_id)) {
            return &_.active_sessions.?.items[idx];
        }
        if (_.active_sessions == null) {
            _.active_sessions = ManagedVec<AgentSession>.init(alloc);
        }

        let sess = AgentSession.init(
            alloc,
            session_id,
            _.shared_system_prompt,
            _.shared_tool_schema,
            _.default_max_messages,
        )?;
        errdefer sess.deinit(alloc);
        sess.updated_at = now_ms;

        _.active_sessions.?.push(sess) catch return AgentRuntimeError.OutOfMemory;
        return &_.active_sessions.?.items[_.active_sessions.?.items.len - 1];
    }

    /// Returns a mutable pointer to a live (non-hibernated) session, or `null`.
    pub fn getActiveSession(*_, session_id: string): (*AgentSession)? {
        if (idx := _.findActiveIndex(session_id)) {
            return &_.active_sessions.?.items[idx];
        }
        return null;
    }

    /// Returns the number of live uncompressed sessions currently in active RAM.
    pub fn activeCount(): usize {
        if (sessions := _.active_sessions) {
            return sessions.items.len;
        }
        return 0;
    }

    /// Returns the number of Zstd-compressed sessions currently resident in the warm pool.
    pub fn warmCount(): usize {
        return _.warm_pool.count();
    }

    /// Hibernates a live session:
    ///   1. Auto-compacts if over `default_max_tokens`
    ///   2. Binary-serializes + Zstd-compresses via `warm_pool`
    ///   3. Persists to the active backend (`LocalSqlite` / `CapduxActorCallback` / `InMemoryZstdWarm`)
    ///   4. Frees all uncompressed message buffers and removes the live session from RAM
    /// Returns the compressed blob size in bytes.
    pub fn hibernate(
        *_,
        alloc: std.mem.Allocator,
        session_id: string,
        now_ms: i64 = 0,
    ): usize ! AgentRuntimeError {
        const idx_opt = _.findActiveIndex(session_id);
        if (idx_opt == null) {
            return AgentRuntimeError.SessionNotFound;
        }
        const idx = idx_opt.?;

        if (_.default_max_tokens > 0) {
            * = _.active_sessions.?.items[idx].compactIfNeeded(alloc, _.default_max_tokens)?;
        }
        if (now_ms != 0) {
            _.active_sessions.?.items[idx].updated_at = now_ms;
        }
        const upd: i64 = _.active_sessions.?.items[idx].updated_at;

        const raw = _.active_sessions.?.items[idx].exportRaw(alloc)?;
        defer { unsafe { alloc.free(raw); } }

        const compressed = _.warm_pool.compressSession(alloc, raw) catch |e| {
            return mapStoreError(e);
        };
        defer { unsafe { alloc.free(compressed); } }

        if (_.mode == SessionStorageMode.LocalSqlite) {
            if (_.sqlite_store != null) {
                _.sqlite_store.?.putBlob(session_id, upd, raw.len, compressed) catch |e| {
                    return mapStoreError(e);
                };
            } else {
                return AgentRuntimeError.StorageFailed;
            }
            _.warm_pool.putCompressed(alloc, session_id, compressed, raw.len, upd) catch |e| {
                return mapStoreError(e);
            };
        } else if (_.mode == SessionStorageMode.CapduxActorCallback) {
            // Mode B: Hand off compressed state to Capdux Actor / KV; retain 0B in local warm pool.
            _.external_hooks.put(session_id, compressed, raw.len, upd) catch |e| {
                return mapStoreError(e);
            };
        } else {
            _.warm_pool.putCompressed(alloc, session_id, compressed, raw.len, upd) catch |e| {
                return mapStoreError(e);
            };
        }

        // Free uncompressed message buffers and evict live session from active RAM.
        _.active_sessions.?.items[idx].deinit(alloc);
        * = _.active_sessions.?.swapRemove(idx);
        _.hibernations_total += 1;
        return compressed.len;
    }

    /// Wakes a hibernated session in <1ms from the warm pool or cold storage,
    /// decompressing and re-attaching globally shared immutable prompt/schema slices.
    pub fn wake(
        *_,
        alloc: std.mem.Allocator,
        session_id: string,
    ): (*AgentSession) ! AgentRuntimeError {
        if (idx := _.findActiveIndex(session_id)) {
            return &_.active_sessions.?.items[idx];
        }
        if (_.active_sessions == null) {
            _.active_sessions = ManagedVec<AgentSession>.init(alloc);
        }

        let owned_blob: []u8 = "";
        let has_owned_blob: bool = false;
        defer {
            if (has_owned_blob && owned_blob.len > 0) {
                unsafe { alloc.free(owned_blob); }
            }
        }

        let blob_view: []const u8 = "";

        if (_.mode == SessionStorageMode.LocalSqlite) {
            if (warm := _.warm_pool.getCompressed(session_id)) {
                blob_view = warm;
            } else if (_.sqlite_store != null) {
                const fetched_opt = _.sqlite_store.?.getBlob(alloc, session_id) catch |e| {
                    return mapStoreError(e);
                };
                if (fetched := fetched_opt) {
                    owned_blob = fetched;
                    has_owned_blob = true;
                    blob_view = fetched;
                } else {
                    return AgentRuntimeError.SessionNotFound;
                }
            } else {
                return AgentRuntimeError.StorageFailed;
            }
        } else if (_.mode == SessionStorageMode.CapduxActorCallback) {
            const fetched_opt = _.external_hooks.get(alloc, session_id) catch |e| {
                return mapStoreError(e);
            };
            if (fetched := fetched_opt) {
                owned_blob = fetched;
                has_owned_blob = true;
                blob_view = fetched;
            } else {
                return AgentRuntimeError.SessionNotFound;
            }
        } else {
            if (warm := _.warm_pool.getCompressed(session_id)) {
                blob_view = warm;
            } else {
                return AgentRuntimeError.SessionNotFound;
            }
        }

        const raw = _.warm_pool.decompressSession(alloc, blob_view) catch |e| {
            return mapStoreError(e);
        };
        defer { unsafe { alloc.free(raw); } }

        let restored = AgentSession.importRaw(
            alloc,
            raw,
            _.shared_system_prompt,
            _.shared_tool_schema,
        )?;
        errdefer restored.deinit(alloc);

        _.active_sessions.?.push(restored) catch return AgentRuntimeError.OutOfMemory;
        _.wakes_total += 1;
        return &_.active_sessions.?.items[_.active_sessions.?.items.len - 1];
    }

    /// Removes `session_id` from active RAM, the warm pool, and cold storage (SQLite / external hooks).
    pub fn deleteSession(
        *_,
        alloc: std.mem.Allocator,
        session_id: string,
    ): bool ! AgentRuntimeError {
        let deleted: bool = false;
        if (idx := _.findActiveIndex(session_id)) {
            _.active_sessions.?.items[idx].deinit(alloc);
            * = _.active_sessions.?.swapRemove(idx);
            deleted = true;
        }
        if (_.warm_pool.remove(alloc, session_id)) {
            deleted = true;
        }
        if (_.mode == SessionStorageMode.LocalSqlite && _.sqlite_store != null) {
            const sql_del = _.sqlite_store.?.deleteSession(session_id) catch |e| {
                return mapStoreError(e);
            };
            if (sql_del) deleted = true;
        } else if (_.mode == SessionStorageMode.CapduxActorCallback) {
            const ext_del = _.external_hooks.del(session_id) catch |e| {
                return mapStoreError(e);
            };
            if (ext_del) deleted = true;
        }
        return deleted;
    }

    /// Releases all active sessions, warm pool buffers, and closes SQLite if open.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.active_sessions != null) {
            let i: usize = 0;
            while (i < _.active_sessions.?.items.len) : (i += 1) {
                _.active_sessions.?.items[i].deinit(alloc);
            }
            _.active_sessions.?.deinit();
            _.active_sessions = null;
        }
        _.warm_pool.deinit(alloc);
        if (_.sqlite_store != null) {
            _.sqlite_store.?.close();
            _.sqlite_store = null;
        }
    }
}
