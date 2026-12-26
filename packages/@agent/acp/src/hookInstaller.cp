// Origin: _ref/orca/src/main/agent-hooks/installation/{managed-hook-command-ownership,posix-hook-command,crash-nul-filled-hook-config-backup,agent-hook-uninstall}.ts (stablyai/orca MIT, absorbed 2026-12-27)
// @agent/acp/hookInstaller — Pure Safe Strict-RAII Agent Hooks Auto-Installer
// Provides NUL-corruption detection, POSIX fail-open guarded hook command building,
// ownership marker verification, idempotent non-destructive Claude Code settings.json
// merging & uninstallation, and canonical OpenCode / Antigravity hook config generation.
// 100% Pure Safe CP: 0 FFI, 0 unsafe, 0 var, 0 zig{}, 0 raw allocs, 0 unmanaged std containers.

const std = @import("std");
import { OwnedBytes, OwnedStr, ManagedVec } from "cap:col";

// ============================================================================
// 1. Constants, Target Agents, Events, Errors & RAII Result Types
// ============================================================================

pub const MANAGED_HOOK_MARKER: []const u8 = "cap-hostd-managed-hook";
pub const MANAGED_HOOK_TIMEOUT_SECONDS: u32 = 10;

const MAX_JSON_DEPTH: usize = 64;

pub enum HookTargetAgent: u8 {
    ClaudeCode = 0,
    OpenCode = 1,
    Antigravity = 2,

    pub fn asName(): []const u8 {
        return switch (_) {
            .ClaudeCode => "claude-code",
            .OpenCode => "opencode",
            .Antigravity => "antigravity",
        };
    }

    pub fn defaultConfigRelPath(): []const u8 {
        return switch (_) {
            .ClaudeCode => ".claude/settings.json",
            .OpenCode => ".config/opencode/hooks.json",
            .Antigravity => ".gemini/config/hooks.json",
        };
    }
}

pub enum HookEventType: u8 {
    PreToolUse = 0,
    PostToolUse = 1,
    Notification = 2,
    PermissionPrompt = 3,
    Stop = 4,
    SessionStart = 5,

    pub fn claudeHookKey(): []const u8 {
        return switch (_) {
            .PreToolUse => "PreToolUse",
            .PostToolUse => "PostToolUse",
            .Notification => "Notification",
            .PermissionPrompt => "PermissionRequest",
            .Stop => "Stop",
            .SessionStart => "SessionStart",
        };
    }

    pub fn asEventTag(): []const u8 {
        return switch (_) {
            .PreToolUse => "PreToolUse",
            .PostToolUse => "PostToolUse",
            .Notification => "Notification",
            .PermissionPrompt => "PermissionPrompt",
            .Stop => "Stop",
            .SessionStart => "SessionStart",
        };
    }

    pub fn openCodeEventKey(): []const u8 {
        return switch (_) {
            .PreToolUse => "tool.execute.before",
            .PostToolUse => "tool.execute.after",
            .Notification => "session.notification",
            .PermissionPrompt => "permission.asked",
            .Stop => "session.idle",
            .SessionStart => "session.created",
        };
    }

    pub fn antigravityEventKey(): []const u8 {
        return switch (_) {
            .PreToolUse => "pre_tool_use",
            .PostToolUse => "post_tool_use",
            .Notification => "notification",
            .PermissionPrompt => "permission_prompt",
            .Stop => "stop",
            .SessionStart => "session_start",
        };
    }
}

pub err HookInstallError {
    OutOfMemory,
    InvalidArgument,
    CorruptedNulConfig,
    MalformedJson,
    IoFailed,
}

pub struct HookInstallOptions {
    pub endpoint_url: []const u8 = "http://127.0.0.1:47777/hooks/agent",
    pub token_env_var: []const u8 = "CAP_HOSTD_HOOK_TOKEN",
    pub host_id: []const u8 = "local",
    pub session_env_var: []const u8 = "CAP_HOSTD_SESSION_ID",
}

pub struct HookMergeResult {
    pub output_json: OwnedBytes,
    pub added_count: usize = 0,
    pub updated_count: usize = 0,
    pub preserved_user_hooks: usize = 0,
    pub already_installed: bool = false,

    pub static fn init(alloc: std.mem.Allocator): HookMergeResult {
        return HookMergeResult{
            output_json: OwnedBytes.init(alloc),
            added_count: 0,
            updated_count: 0,
            preserved_user_hooks: 0,
            already_installed: false,
        };
    }

    pub fn jsonSlice(): []const u8 {
        return _.output_json.asSlice();
    }

    ~init() {
        _.output_json.deinit();
    }

    pub fn deinit(*_) {
        _.~init();
    }
}

// ============================================================================
// 2. Corruption Guard & Input Validation
// ============================================================================

/// Detects NUL-byte-filled or NUL-corrupted config files (`>= 1` NUL byte) so the
/// installer refuses blind overwrite and signals the caller to preserve/recover `.bak`.
pub fn isCorruptedNulConfig(raw: []const u8): bool {
    let i: usize = 0;
    while (i < raw.len) : (i += 1) {
        if (raw[i] == 0) return true;
    }
    return false;
}

/// Returns true if `raw` contains no NUL bytes and only optional UTF-8 BOM + ASCII whitespace.
pub fn isBlankConfigContent(raw: []const u8): bool {
    if (isCorruptedNulConfig(raw)) return false;
    const body = stripUtf8BomPrefix(raw);
    let i: usize = 0;
    while (i < body.len) : (i += 1) {
        if (!isJsonWsByte(body[i])) return false;
    }
    return true;
}

/// Validates a POSIX environment variable identifier (`[A-Za-z_][A-Za-z0-9_]*`).
pub fn isValidEnvVarName(name: []const u8): bool {
    if (name.len == 0) return false;
    const c0 = name[0];
    const valid_first = (c0 >= 'A' && c0 <= 'Z') || (c0 >= 'a' && c0 <= 'z') || c0 == '_';
    if (!valid_first) return false;
    let i: usize = 1;
    while (i < name.len) : (i += 1) {
        const c = name[i];
        const valid_rest = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
        if (!valid_rest) return false;
    }
    return true;
}

fn hasControlByte(s: []const u8): bool {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (s[i] < 0x20 || s[i] == 0x7F) return true;
    }
    return false;
}

fn validateInstallOptions(opts: HookInstallOptions): void! {
    if (opts.endpoint_url.len == 0 || hasControlByte(opts.endpoint_url)) {
        return HookInstallError.InvalidArgument;
    }
    if (!isValidEnvVarName(opts.token_env_var)) {
        return HookInstallError.InvalidArgument;
    }
    if (opts.host_id.len == 0 || hasControlByte(opts.host_id)) {
        return HookInstallError.InvalidArgument;
    }
    if (opts.session_env_var.len > 0 && !isValidEnvVarName(opts.session_env_var)) {
        return HookInstallError.InvalidArgument;
    }
}

// ============================================================================
// 3. POSIX Guarded Hook Command Builder & Ownership Detection
// ============================================================================

fn appendSliceOom(out: *OwnedBytes, data: []const u8): void! {
    if (data.len > 0) {
        out.appendSlice(data) catch return HookInstallError.OutOfMemory;
    }
}

fn appendByteOom(out: *OwnedBytes, b: u8): void! {
    out.appendByte(b) catch return HookInstallError.OutOfMemory;
}

fn hexNibbleLower(nibble: u8): u8 {
    if (nibble < 10) return '0' + nibble;
    return 'a' + (nibble - 10);
}

fn appendJsonEscapedContent(out: *OwnedBytes, raw: []const u8): void! {
    let i: usize = 0;
    while (i < raw.len) : (i += 1) {
        const c = raw[i];
        switch (c) {
            '"' => appendSliceOom(out, "\\\"")?,
            '\\' => appendSliceOom(out, "\\\\")?,
            0x08 => appendSliceOom(out, "\\b")?,
            0x0C => appendSliceOom(out, "\\f")?,
            '\n' => appendSliceOom(out, "\\n")?,
            '\r' => appendSliceOom(out, "\\r")?,
            '\t' => appendSliceOom(out, "\\t")?,
            else => {
                if (c < 0x20) {
                    let esc: [6]u8 = ['\\', 'u', '0', '0', hexNibbleLower(c >> 4), hexNibbleLower(c & 0x0F)];
                    appendSliceOom(out, esc[0..])?;
                } else {
                    appendByteOom(out, c)?;
                }
            },
        }
    }
}

fn appendJsonQuoted(out: *OwnedBytes, raw: []const u8): void! {
    appendByteOom(out, '"')?;
    appendJsonEscapedContent(out, raw)?;
    appendByteOom(out, '"')?;
}

fn appendPosixSingleQuoted(out: *OwnedBytes, raw: []const u8): void! {
    appendByteOom(out, '\'')?;
    let i: usize = 0;
    while (i < raw.len) : (i += 1) {
        if (raw[i] == '\'') {
            appendSliceOom(out, "'\\''")?;
        } else {
            appendByteOom(out, raw[i])?;
        }
    }
    appendByteOom(out, '\'')?;
}

/// Builds a non-blocking, fail-open POSIX sh command tagged with `# cap-hostd-managed-hook:<event>`.
/// Reads the bearer token from `opts.token_env_var` via curl `-K -` stdin (never embedding
/// plaintext secrets in settings.json or curl argv) and posts a JSON payload to `opts.endpoint_url`.
pub fn buildPosixHookCommand(
    alloc: std.mem.Allocator,
    opts: HookInstallOptions,
    event_type: HookEventType,
): OwnedBytes! {
    validateInstallOptions(opts)?;

    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    // JSON-escape host_id first so embedding inside the JSON payload stays valid RFC 8259.
    let escaped_host = OwnedBytes.init(alloc);
    defer escaped_host.deinit();
    appendJsonEscapedContent(*escaped_host, opts.host_id)?;

    // Build payload prefix inside single quotes: {"event":"<ev>","host_id":"<host>","session_id":"
    let payload_head = OwnedBytes.init(alloc);
    defer payload_head.deinit();
    appendSliceOom(*payload_head, "{\"event\":\"")?;
    appendSliceOom(*payload_head, event_type.asEventTag())?;
    appendSliceOom(*payload_head, "\",\"host_id\":\"")?;
    appendSliceOom(*payload_head, escaped_host.asSlice())?;
    appendSliceOom(*payload_head, "\",\"session_id\":\"")?;

    // Guard on token env presence, run async subshell, pass token over curl -K - stdin, fail-open.
    appendSliceOom(*out, "([ -n \"${")?;
    appendSliceOom(*out, opts.token_env_var)?;
    appendSliceOom(*out, "-}\" ] && (printf 'header = \"Authorization: Bearer %s\"\\n' \"${")?;
    appendSliceOom(*out, opts.token_env_var)?;
    appendSliceOom(*out, "}\" | curl -sS --connect-timeout 1 --max-time 2 -X POST -K - -H 'Content-Type: application/json' -d ")?;
    appendPosixSingleQuoted(*out, payload_head.asSlice())?;
    if (opts.session_env_var.len > 0) {
        appendSliceOom(*out, "\"${")?;
        appendSliceOom(*out, opts.session_env_var)?;
        appendSliceOom(*out, "-}\"")?;
    }
    appendSliceOom(*out, "'\"}")?;
    appendSliceOom(*out, "' ")?;
    appendPosixSingleQuoted(*out, opts.endpoint_url)?;
    appendSliceOom(*out, " >/dev/null 2>&1 || true) >/dev/null 2>&1 &) || true # ")?;
    appendSliceOom(*out, MANAGED_HOOK_MARKER)?;
    appendByteOom(*out, ':')?;
    appendSliceOom(*out, event_type.asEventTag())?;

    return out;
}

fn isMarkerBoundaryBefore(c: u8): bool {
    return c == ' ' || c == '\t' || c == '#' || c == ':' || c == '/' || c == '\'' || c == '"' || c == '\n' || c == '\r';
}

fn isMarkerBoundaryAfter(c: u8): bool {
    return c == ' ' || c == '\t' || c == ':' || c == ';' || c == '\'' || c == '"' || c == '\n' || c == '\r';
}

/// Detects whether `cmd` carries the `MANAGED_HOOK_MARKER` ownership tag on clean token boundaries.
pub fn isManagedHookCommand(cmd: []const u8): bool {
    const marker = MANAGED_HOOK_MARKER;
    if (cmd.len < marker.len) return false;
    let i: usize = 0;
    const limit = cmd.len - marker.len + 1;
    while (i < limit) : (i += 1) {
        if (std.mem.eql(u8, cmd[i .. i + marker.len], marker)) {
            const before_ok = (i == 0) || isMarkerBoundaryBefore(cmd[i - 1]);
            const after_idx = i + marker.len;
            const after_ok = (after_idx == cmd.len) || isMarkerBoundaryAfter(cmd[after_idx]);
            if (before_ok && after_ok) return true;
        }
    }
    return false;
}

// ============================================================================
// 4. Internal Strict RFC 8259 Zero-Copy JSON Scanner & Surgical Helpers
// ============================================================================

struct RawSpan {
    start: usize,
    end: usize,
}

struct JsonFieldSpan {
    key_raw_start: usize,
    key_raw_end: usize,
    val_start: usize,
    val_end: usize,
}

fn isJsonWsByte(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

fn stripUtf8BomPrefix(raw: []const u8): []const u8 {
    if (raw.len >= 3 && raw[0] == 0xEF && raw[1] == 0xBB && raw[2] == 0xBF) {
        return raw[3..];
    }
    return raw;
}

fn trimJsonWs(src: []const u8): []const u8 {
    let start: usize = 0;
    while (start < src.len && isJsonWsByte(src[start])) {
        start += 1;
    }
    let end: usize = src.len;
    while (end > start && isJsonWsByte(src[end - 1])) {
        end -= 1;
    }
    return src[start..end];
}

fn skipWs(src: []const u8, pos: *usize) {
    while (pos.* < src.len && isJsonWsByte(src[pos.*])) {
        pos.* += 1;
    }
}

fn hexDigitVal(c: u8): u32? {
    if (c >= '0' && c <= '9') return (c - '0') as u32;
    if (c >= 'a' && c <= 'f') return (c - 'a' + 10) as u32;
    if (c >= 'A' && c <= 'F') return (c - 'A' + 10) as u32;
    return null;
}

fn parseHex4(src: []const u8, pos: usize): u32? {
    if (pos + 4 > src.len) return null;
    const h0 = hexDigitVal(src[pos]) ?? return null;
    const h1 = hexDigitVal(src[pos + 1]) ?? return null;
    const h2 = hexDigitVal(src[pos + 2]) ?? return null;
    const h3 = hexDigitVal(src[pos + 3]) ?? return null;
    return (h0 << 12) | (h1 << 8) | (h2 << 4) | h3;
}

fn appendUtf8Codepoint(out: *OwnedStr, cp: u32): void! {
    if (cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) {
        return HookInstallError.MalformedJson;
    }
    if (cp < 0x80) {
        appendByteOom(out, cp as u8)?;
        return;
    }
    if (cp < 0x800) {
        appendByteOom(out, (0xC0 | (cp >> 6)) as u8)?;
        appendByteOom(out, (0x80 | (cp & 0x3F)) as u8)?;
        return;
    }
    if (cp < 0x10000) {
        appendByteOom(out, (0xE0 | (cp >> 12)) as u8)?;
        appendByteOom(out, (0x80 | ((cp >> 6) & 0x3F)) as u8)?;
        appendByteOom(out, (0x80 | (cp & 0x3F)) as u8)?;
        return;
    }
    appendByteOom(out, (0xF0 | (cp >> 18)) as u8)?;
    appendByteOom(out, (0x80 | ((cp >> 12) & 0x3F)) as u8)?;
    appendByteOom(out, (0x80 | ((cp >> 6) & 0x3F)) as u8)?;
    appendByteOom(out, (0x80 | (cp & 0x3F)) as u8)?;
}

/// Validates and advances `pos` past a JSON string literal, returning its raw span `[start, end)`.
fn scanJsonStringSpan(src: []const u8, pos: *usize): RawSpan! {
    if (pos.* >= src.len || src[pos.*] != '"') return HookInstallError.MalformedJson;
    const start = pos.*;
    pos.* += 1;
    while (pos.* < src.len) {
        const c = src[pos.*];
        if (c == '"') {
            pos.* += 1;
            return RawSpan{ start: start, end: pos.* };
        }
        if (c < 0x20) return HookInstallError.MalformedJson;
        if (c == '\\') {
            pos.* += 1;
            if (pos.* >= src.len) return HookInstallError.MalformedJson;
            const esc = src[pos.*];
            switch (esc) {
                '"', '\\', '/', 'b', 'f', 'n', 'r', 't' => {
                    pos.* += 1;
                },
                'u' => {
                    pos.* += 1;
                    const cp_opt = parseHex4(src, pos.*);
                    if (cp_opt == null) return HookInstallError.MalformedJson;
                    pos.* += 4;
                    const cp = cp_opt.?;
                    if (cp >= 0xD800 && cp <= 0xDBFF) {
                        // Must be followed by a valid low surrogate \uDC00..\uDFFF
                        if (pos.* + 6 > src.len || src[pos.*] != '\\' || src[pos.* + 1] != 'u') {
                            return HookInstallError.MalformedJson;
                        }
                        const low_opt = parseHex4(src, pos.* + 2);
                        if (low_opt == null) return HookInstallError.MalformedJson;
                        const low = low_opt.?;
                        if (low < 0xDC00 || low > 0xDFFF) return HookInstallError.MalformedJson;
                        pos.* += 6;
                    } else if (cp >= 0xDC00 && cp <= 0xDFFF) {
                        return HookInstallError.MalformedJson;
                    }
                },
                else => return HookInstallError.MalformedJson,
            }
        } else {
            pos.* += 1;
        }
    }
    return HookInstallError.MalformedJson;
}

/// Decodes a validated JSON string literal starting at `pos` into `out` (cleared first).
fn decodeJsonStringInto(src: []const u8, pos: *usize, out: *OwnedStr): void! {
    out.clear();
    if (pos.* >= src.len || src[pos.*] != '"') return HookInstallError.MalformedJson;
    pos.* += 1;
    while (pos.* < src.len) {
        const c = src[pos.*];
        if (c == '"') {
            pos.* += 1;
            return;
        }
        if (c < 0x20) return HookInstallError.MalformedJson;
        if (c == '\\') {
            pos.* += 1;
            if (pos.* >= src.len) return HookInstallError.MalformedJson;
            const esc = src[pos.*];
            switch (esc) {
                '"' => {
                    appendByteOom(out, '"')?;
                    pos.* += 1;
                },
                '\\' => {
                    appendByteOom(out, '\\')?;
                    pos.* += 1;
                },
                '/' => {
                    appendByteOom(out, '/')?;
                    pos.* += 1;
                },
                'b' => {
                    appendByteOom(out, 0x08)?;
                    pos.* += 1;
                },
                'f' => {
                    appendByteOom(out, 0x0C)?;
                    pos.* += 1;
                },
                'n' => {
                    appendByteOom(out, '\n')?;
                    pos.* += 1;
                },
                'r' => {
                    appendByteOom(out, '\r')?;
                    pos.* += 1;
                },
                't' => {
                    appendByteOom(out, '\t')?;
                    pos.* += 1;
                },
                'u' => {
                    pos.* += 1;
                    const cp = parseHex4(src, pos.*) ?? return HookInstallError.MalformedJson;
                    pos.* += 4;
                    if (cp >= 0xD800 && cp <= 0xDBFF) {
                        if (pos.* + 6 > src.len || src[pos.*] != '\\' || src[pos.* + 1] != 'u') {
                            return HookInstallError.MalformedJson;
                        }
                        const low = parseHex4(src, pos.* + 2) ?? return HookInstallError.MalformedJson;
                        if (low < 0xDC00 || low > 0xDFFF) return HookInstallError.MalformedJson;
                        pos.* += 6;
                        const combined: u32 = 0x10000 + (((cp - 0xD800) << 10) | (low - 0xDC00));
                        appendUtf8Codepoint(out, combined)?;
                    } else if (cp >= 0xDC00 && cp <= 0xDFFF) {
                        return HookInstallError.MalformedJson;
                    } else {
                        appendUtf8Codepoint(out, cp)?;
                    }
                },
                else => return HookInstallError.MalformedJson,
            }
        } else {
            appendByteOom(out, c)?;
            pos.* += 1;
        }
    }
    return HookInstallError.MalformedJson;
}

/// Strictly validates and scans any RFC 8259 JSON value starting at `pos`, returning its span.
fn scanJsonValueSpan(src: []const u8, pos: *usize, depth: usize): RawSpan! {
    if (depth > MAX_JSON_DEPTH) return HookInstallError.MalformedJson;
    skipWs(src, pos);
    if (pos.* >= src.len) return HookInstallError.MalformedJson;
    const start = pos.*;
    const c = src[pos.*];

    if (c == '"') {
        return scanJsonStringSpan(src, pos);
    }

    if (c == '{') {
        pos.* += 1;
        skipWs(src, pos);
        if (pos.* < src.len && src[pos.*] == '}') {
            pos.* += 1;
            return RawSpan{ start: start, end: pos.* };
        }
        while (pos.* < src.len) {
            skipWs(src, pos);
            * = scanJsonStringSpan(src, pos)?;
            skipWs(src, pos);
            if (pos.* >= src.len || src[pos.*] != ':') return HookInstallError.MalformedJson;
            pos.* += 1;
            * = scanJsonValueSpan(src, pos, depth + 1)?;
            skipWs(src, pos);
            if (pos.* >= src.len) return HookInstallError.MalformedJson;
            if (src[pos.*] == '}') {
                pos.* += 1;
                return RawSpan{ start: start, end: pos.* };
            }
            if (src[pos.*] != ',') return HookInstallError.MalformedJson;
            pos.* += 1;
        }
        return HookInstallError.MalformedJson;
    }

    if (c == '[') {
        pos.* += 1;
        skipWs(src, pos);
        if (pos.* < src.len && src[pos.*] == ']') {
            pos.* += 1;
            return RawSpan{ start: start, end: pos.* };
        }
        while (pos.* < src.len) {
            * = scanJsonValueSpan(src, pos, depth + 1)?;
            skipWs(src, pos);
            if (pos.* >= src.len) return HookInstallError.MalformedJson;
            if (src[pos.*] == ']') {
                pos.* += 1;
                return RawSpan{ start: start, end: pos.* };
            }
            if (src[pos.*] != ',') return HookInstallError.MalformedJson;
            pos.* += 1;
        }
        return HookInstallError.MalformedJson;
    }

    if (c == 't') {
        if (pos.* + 4 <= src.len && std.mem.eql(u8, src[pos.* .. pos.* + 4], "true")) {
            pos.* += 4;
            return RawSpan{ start: start, end: pos.* };
        }
        return HookInstallError.MalformedJson;
    }

    if (c == 'f') {
        if (pos.* + 5 <= src.len && std.mem.eql(u8, src[pos.* .. pos.* + 5], "false")) {
            pos.* += 5;
            return HookInstallError.MalformedJson;
        }
        return HookInstallError.MalformedJson;
    }

    if (c == 'n') {
        if (pos.* + 4 <= src.len && std.mem.eql(u8, src[pos.* .. pos.* + 4], "null")) {
            pos.* += 4;
            return RawSpan{ start: start, end: pos.* };
        }
        return HookInstallError.MalformedJson;
    }

    if (c == '-' || (c >= '0' && c <= '9')) {
        if (c == '-') {
            pos.* += 1;
            if (pos.* >= src.len) return HookInstallError.MalformedJson;
        }
        if (src[pos.*] == '0') {
            pos.* += 1;
            if (pos.* < src.len && src[pos.*] >= '0' && src[pos.*] <= '9') {
                return HookInstallError.MalformedJson;
            }
        } else if (src[pos.*] >= '1' && src[pos.*] <= '9') {
            pos.* += 1;
            while (pos.* < src.len && src[pos.*] >= '0' && src[pos.*] <= '9') {
                pos.* += 1;
            }
        } else {
            return HookInstallError.MalformedJson;
        }

        if (pos.* < src.len && src[pos.*] == '.') {
            pos.* += 1;
            if (pos.* >= src.len || src[pos.*] < '0' || src[pos.*] > '9') {
                return HookInstallError.MalformedJson;
            }
            while (pos.* < src.len && src[pos.*] >= '0' && src[pos.*] <= '9') {
                pos.* += 1;
            }
        }

        if (pos.* < src.len && (src[pos.*] == 'e' || src[pos.*] == 'E')) {
            pos.* += 1;
            if (pos.* < src.len && (src[pos.*] == '+' || src[pos.*] == '-')) {
                pos.* += 1;
            }
            if (pos.* >= src.len || src[pos.*] < '0' || src[pos.*] > '9') {
                return HookInstallError.MalformedJson;
            }
            while (pos.* < src.len && src[pos.*] >= '0' && src[pos.*] <= '9') {
                pos.* += 1;
            }
        }

        return RawSpan{ start: start, end: pos.* };
    }

    return HookInstallError.MalformedJson;
}

/// Parses a JSON object into a list of raw key/value spans, validating every nested value.
fn parseJsonObjectFields(
    src: []const u8,
    fields: *ManagedVec<JsonFieldSpan>,
): void! {
    const trimmed = trimJsonWs(src);
    if (trimmed.len < 2 || trimmed[0] != '{') return HookInstallError.MalformedJson;
    let pos: usize = 1;
    skipWs(trimmed, *pos);
    if (pos < trimmed.len && trimmed[pos] == '}') {
        pos += 1;
        skipWs(trimmed, *pos);
        if (pos != trimmed.len) return HookInstallError.MalformedJson;
        return;
    }

    while (pos < trimmed.len) {
        skipWs(trimmed, *pos);
        const kspan = scanJsonStringSpan(trimmed, *pos)?;
        skipWs(trimmed, *pos);
        if (pos >= trimmed.len || trimmed[pos] != ':') return HookInstallError.MalformedJson;
        pos += 1;
        const vspan = scanJsonValueSpan(trimmed, *pos, 1)?;
        fields.push(JsonFieldSpan{
            key_raw_start: kspan.start,
            key_raw_end: kspan.end,
            val_start: vspan.start,
            val_end: vspan.end,
        }) catch return HookInstallError.OutOfMemory;

        skipWs(trimmed, *pos);
        if (pos >= trimmed.len) return HookInstallError.MalformedJson;
        if (trimmed[pos] == '}') {
            pos += 1;
            skipWs(trimmed, *pos);
            if (pos != trimmed.len) return HookInstallError.MalformedJson;
            return;
        }
        if (trimmed[pos] != ',') return HookInstallError.MalformedJson;
        pos += 1;
    }
    return HookInstallError.MalformedJson;
}

/// Parses a JSON array into a list of raw element spans, validating every nested value.
fn parseJsonArraySpans(
    src: []const u8,
    elems: *ManagedVec<RawSpan>,
): void! {
    const trimmed = trimJsonWs(src);
    if (trimmed.len < 2 || trimmed[0] != '[') return HookInstallError.MalformedJson;
    let pos: usize = 1;
    skipWs(trimmed, *pos);
    if (pos < trimmed.len && trimmed[pos] == ']') {
        pos += 1;
        skipWs(trimmed, *pos);
        if (pos != trimmed.len) return HookInstallError.MalformedJson;
        return;
    }

    while (pos < trimmed.len) {
        const espan = scanJsonValueSpan(trimmed, *pos, 1)?;
        elems.push(espan) catch return HookInstallError.OutOfMemory;
        skipWs(trimmed, *pos);
        if (pos >= trimmed.len) return HookInstallError.MalformedJson;
        if (trimmed[pos] == ']') {
            pos += 1;
            skipWs(trimmed, *pos);
            if (pos != trimmed.len) return HookInstallError.MalformedJson;
            return;
        }
        if (trimmed[pos] != ',') return HookInstallError.MalformedJson;
        pos += 1;
    }
    return HookInstallError.MalformedJson;
}

/// Extracts the decoded string value of `"command"` from a JSON object if present as a string.
fn extractObjectCommandString(
    alloc: std.mem.Allocator,
    obj_json: []const u8,
    out_cmd: *OwnedStr,
): bool! {
    const trimmed = trimJsonWs(obj_json);
    if (trimmed.len < 2 || trimmed[0] != '{') return false;
    let fields = ManagedVec<JsonFieldSpan>.init(alloc);
    defer fields.deinit();
    parseJsonObjectFields(trimmed, *fields)?;

    let key_buf = OwnedStr.init(alloc);
    defer key_buf.deinit();

    const list = fields.asSlice();
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        let kpos = list[i].key_raw_start;
        decodeJsonStringInto(trimmed, *kpos, *key_buf)?;
        if (std.mem.eql(u8, key_buf.asSlice(), "command")) {
            const raw_val = trimmed[list[i].val_start..list[i].val_end];
            if (raw_val.len >= 2 && raw_val[0] == '"') {
                let vpos: usize = 0;
                decodeJsonStringInto(raw_val, *vpos, out_cmd)?;
                return true;
            }
            return false;
        }
    }
    return false;
}

/// Counts user hook entries inside an untouched event array (e.g. non-managed user events).
fn countUserHooksInEventArray(
    alloc: std.mem.Allocator,
    event_val_json: []const u8,
): usize! {
    const trimmed = trimJsonWs(event_val_json);
    if (trimmed.len < 2 || trimmed[0] != '[') return 0;

    let elems = ManagedVec<RawSpan>.init(alloc);
    defer elems.deinit();
    parseJsonArraySpans(trimmed, *elems)?;

    let key_buf = OwnedStr.init(alloc);
    defer key_buf.deinit();
    let cmd_buf = OwnedStr.init(alloc);
    defer cmd_buf.deinit();

    let count: usize = 0;
    const list = elems.asSlice();
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        const el = trimJsonWs(trimmed[list[i].start..list[i].end]);
        if (el.len >= 2 && el[0] == '{') {
            let obj_fields = ManagedVec<JsonFieldSpan>.init(alloc);
            defer obj_fields.deinit();
            parseJsonObjectFields(el, *obj_fields)?;

            let found_nested = false;
            const flist = obj_fields.asSlice();
            let fi: usize = 0;
            while (fi < flist.len) : (fi += 1) {
                let kpos = flist[fi].key_raw_start;
                decodeJsonStringInto(el, *kpos, *key_buf)?;
                if (std.mem.eql(u8, key_buf.asSlice(), "hooks")) {
                    const nested_raw = trimJsonWs(el[flist[fi].val_start..flist[fi].val_end]);
                    if (nested_raw.len >= 2 && nested_raw[0] == '[') {
                        found_nested = true;
                        let nested_elems = ManagedVec<RawSpan>.init(alloc);
                        defer nested_elems.deinit();
                        parseJsonArraySpans(nested_raw, *nested_elems)?;
                        const nlist = nested_elems.asSlice();
                        let ni: usize = 0;
                        while (ni < nlist.len) : (ni += 1) {
                            const item = nested_raw[nlist[ni].start..nlist[ni].end];
                            const has_cmd = extractObjectCommandString(alloc, item, *cmd_buf)?;
                            if (!has_cmd || !isManagedHookCommand(cmd_buf.asSlice())) {
                                count += 1;
                            }
                        }
                    }
                    break;
                }
            }
            if (!found_nested) {
                const has_cmd = extractObjectCommandString(alloc, el, *cmd_buf)?;
                if (!has_cmd || !isManagedHookCommand(cmd_buf.asSlice())) {
                    count += 1;
                }
            }
        } else {
            count += 1;
        }
    }
    return count;
}

// ============================================================================
// 5. Claude Code Idempotent Non-Destructive JSON Merger & Uninstaller
// ============================================================================

const CLAUDE_MANAGED_EVENTS: [4]HookEventType = [
    HookEventType.PreToolUse,
    HookEventType.PostToolUse,
    HookEventType.Notification,
    HookEventType.Stop,
];

fn matchClaudeManagedEventIndex(event_key: []const u8): usize? {
    if (std.mem.eql(u8, event_key, "PreToolUse")) return 0;
    if (std.mem.eql(u8, event_key, "PostToolUse")) return 1;
    if (std.mem.eql(u8, event_key, "Notification")) return 2;
    if (std.mem.eql(u8, event_key, "Stop")) return 3;
    return null;
}

fn appendManagedCommandHookObject(out: *OwnedBytes, cmd: []const u8): void! {
    appendSliceOom(out, "{\"type\":\"command\",\"command\":")?;
    appendJsonQuoted(out, cmd)?;
    appendSliceOom(out, ",\"timeout\":10}")?;
}

fn appendManagedClaudeDefinition(out: *OwnedBytes, cmd: []const u8): void! {
    appendSliceOom(out, "{\"matcher\":\"*\",\"hooks\":[")?;
    appendManagedCommandHookObject(out, cmd)?;
    appendSliceOom(out, "]}")?;
}

fn mergeNestedHookDefinition(
    alloc: std.mem.Allocator,
    def_json: []const u8,
    target_cmd: []const u8,
    managed_seen: *bool,
    out: *OwnedBytes,
    emitted_any: *bool,
    result: *HookMergeResult,
): void! {
    const trimmed = trimJsonWs(def_json);
    let fields = ManagedVec<JsonFieldSpan>.init(alloc);
    defer fields.deinit();
    parseJsonObjectFields(trimmed, *fields)?;

    let key_buf = OwnedStr.init(alloc);
    defer key_buf.deinit();
    let cmd_buf = OwnedStr.init(alloc);
    defer cmd_buf.deinit();

    // Locate "hooks" field if present and an array.
    let hooks_field_idx: usize? = null;
    const flist = fields.asSlice();
    let fi: usize = 0;
    while (fi < flist.len) : (fi += 1) {
        let kpos = flist[fi].key_raw_start;
        decodeJsonStringInto(trimmed, *kpos, *key_buf)?;
        if (std.mem.eql(u8, key_buf.asSlice(), "hooks")) {
            const val_slice = trimJsonWs(trimmed[flist[fi].val_start..flist[fi].val_end]);
            if (val_slice.len >= 2 && val_slice[0] == '[') {
                hooks_field_idx = fi;
            }
            break;
        }
    }

    if (h_idx := hooks_field_idx) {
        const nested_raw = trimJsonWs(trimmed[flist[h_idx].val_start..flist[h_idx].val_end]);
        let inner_elems = ManagedVec<RawSpan>.init(alloc);
        defer inner_elems.deinit();
        parseJsonArraySpans(nested_raw, *inner_elems)?;

        let inner_out = OwnedBytes.init(alloc);
        defer inner_out.deinit();
        appendByteOom(*inner_out, '[')?;

        let inner_emitted: usize = 0;
        let inner_dropped: usize = 0;
        const ilist = inner_elems.asSlice();
        let ii: usize = 0;
        while (ii < ilist.len) : (ii += 1) {
            const item_raw = nested_raw[ilist[ii].start..ilist[ii].end];
            const has_cmd = extractObjectCommandString(alloc, item_raw, *cmd_buf)?;
            if (has_cmd && isManagedHookCommand(cmd_buf.asSlice())) {
                if (!managed_seen.*) {
                    managed_seen.* = true;
                    if (inner_emitted > 0) appendByteOom(*inner_out, ',')?;
                    if (std.mem.eql(u8, cmd_buf.asSlice(), target_cmd)) {
                        appendSliceOom(*inner_out, item_raw)?;
                    } else {
                        appendManagedCommandHookObject(*inner_out, target_cmd)?;
                        result.updated_count += 1;
                    }
                    inner_emitted += 1;
                } else {
                    // Deduplicate redundant managed hook inside same event.
                    inner_dropped += 1;
                    result.updated_count += 1;
                }
            } else {
                if (inner_emitted > 0) appendByteOom(*inner_out, ',')?;
                appendSliceOom(*inner_out, item_raw)?;
                inner_emitted += 1;
                result.preserved_user_hooks += 1;
            }
        }
        appendByteOom(*inner_out, ']')?;

        // Drop wrapper only if it became empty solely from dropping duplicate managed entries.
        if (inner_emitted == 0 && inner_dropped > 0) {
            emitted_any.* = false;
            return;
        }

        appendByteOom(out, '{')?;
        let emitted_fields: usize = 0;
        let k: usize = 0;
        while (k < flist.len) : (k += 1) {
            if (emitted_fields > 0) appendByteOom(out, ',')?;
            if (k == h_idx) {
                appendSliceOom(out, trimmed[flist[k].key_raw_start..flist[k].key_raw_end])?;
                appendByteOom(out, ':')?;
                appendSliceOom(out, inner_out.asSlice())?;
            } else {
                appendSliceOom(out, trimmed[flist[k].key_raw_start..flist[k].key_raw_end])?;
                appendByteOom(out, ':')?;
                appendSliceOom(out, trimmed[flist[k].val_start..flist[k].val_end])?;
            }
            emitted_fields += 1;
        }
        appendByteOom(out, '}')?;
        emitted_any.* = true;
        return;
    }

    // Direct-command definition object (flat schema without nested "hooks" array)
    const has_direct_cmd = extractObjectCommandString(alloc, trimmed, *cmd_buf)?;
    if (has_direct_cmd && isManagedHookCommand(cmd_buf.asSlice())) {
        if (!managed_seen.*) {
            managed_seen.* = true;
            if (std.mem.eql(u8, cmd_buf.asSlice(), target_cmd)) {
                appendSliceOom(out, trimmed)?;
            } else {
                appendManagedClaudeDefinition(out, target_cmd)?;
                result.updated_count += 1;
            }
            emitted_any.* = true;
        } else {
            result.updated_count += 1;
            emitted_any.* = false;
        }
        return;
    }

    // Unrelated user hook definition: preserve verbatim.
    appendSliceOom(out, trimmed)?;
    result.preserved_user_hooks += 1;
    emitted_any.* = true;
}

fn mergeSingleEventArray(
    alloc: std.mem.Allocator,
    event_val_json: []const u8,
    target_cmd: []const u8,
    out: *OwnedBytes,
    result: *HookMergeResult,
): void! {
    const trimmed = trimJsonWs(event_val_json);
    if (trimmed.len < 2 || trimmed[0] != '[') return HookInstallError.MalformedJson;

    let elems = ManagedVec<RawSpan>.init(alloc);
    defer elems.deinit();
    parseJsonArraySpans(trimmed, *elems)?;

    appendByteOom(out, '[')?;
    let emitted_elems: usize = 0;
    let managed_seen = false;

    let def_buf = OwnedBytes.init(alloc);
    defer def_buf.deinit();

    const list = elems.asSlice();
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        const el = trimJsonWs(trimmed[list[i].start..list[i].end]);
        if (el.len >= 2 && el[0] == '{') {
            def_buf.clear();
            let did_emit = false;
            mergeNestedHookDefinition(alloc, el, target_cmd, *managed_seen, *def_buf, *did_emit, result)?;
            if (did_emit) {
                if (emitted_elems > 0) appendByteOom(out, ',')?;
                appendSliceOom(out, def_buf.asSlice())?;
                emitted_elems += 1;
            }
        } else {
            if (emitted_elems > 0) appendByteOom(out, ',')?;
            appendSliceOom(out, el)?;
            emitted_elems += 1;
            result.preserved_user_hooks += 1;
        }
    }

    if (!managed_seen) {
        if (emitted_elems > 0) appendByteOom(out, ',')?;
        appendManagedClaudeDefinition(out, target_cmd)?;
        result.added_count += 1;
    }
    appendByteOom(out, ']')?;
}

/// Idempotently merges managed hook definitions (`PreToolUse`, `PostToolUse`, `Notification`,
/// `Stop`) into a Claude Code `settings.json` payload without disturbing unrelated keys or
/// user-defined hooks. Rejects NUL-corrupted files with `CorruptedNulConfig` and invalid JSON
/// with `MalformedJson`.
pub fn mergeClaudeSettingsJson(
    alloc: std.mem.Allocator,
    existing_json: []const u8,
    opts: HookInstallOptions,
): HookMergeResult! {
    if (isCorruptedNulConfig(existing_json)) {
        return HookInstallError.CorruptedNulConfig;
    }
    validateInstallOptions(opts)?;

    const body = trimJsonWs(stripUtf8BomPrefix(existing_json));

    // Pre-build canonical managed commands for the 4 core Claude Code lifecycle events.
    let cmd_pre = buildPosixHookCommand(alloc, opts, .PreToolUse)?;
    defer cmd_pre.deinit();
    let cmd_post = buildPosixHookCommand(alloc, opts, .PostToolUse)?;
    defer cmd_post.deinit();
    let cmd_notif = buildPosixHookCommand(alloc, opts, .Notification)?;
    defer cmd_notif.deinit();
    let cmd_stop = buildPosixHookCommand(alloc, opts, .Stop)?;
    defer cmd_stop.deinit();

    const target_cmds: [4][]const u8 = [
        cmd_pre.asSlice(),
        cmd_post.asSlice(),
        cmd_notif.asSlice(),
        cmd_stop.asSlice(),
    ];

    let result = HookMergeResult.init(alloc);
    errdefer result.deinit();

    // Empty / blank settings -> synthesize clean object with managed hooks.
    if (body.len == 0) {
        appendSliceOom(*result.output_json, "{\"hooks\":{")?;
        let idx: usize = 0;
        while (idx < 4) : (idx += 1) {
            if (idx > 0) appendByteOom(*result.output_json, ',')?;
            appendJsonQuoted(*result.output_json, CLAUDE_MANAGED_EVENTS[idx].claudeHookKey())?;
            appendSliceOom(*result.output_json, ":[")?;
            appendManagedClaudeDefinition(*result.output_json, target_cmds[idx])?;
            appendByteOom(*result.output_json, ']')?;
            result.added_count += 1;
        }
        appendSliceOom(*result.output_json, "}}")?;
        result.already_installed = false;
        return result;
    }

    let top_fields = ManagedVec<JsonFieldSpan>.init(alloc);
    defer top_fields.deinit();
    parseJsonObjectFields(body, *top_fields)?;

    let key_buf = OwnedStr.init(alloc);
    defer key_buf.deinit();
    let ev_key_buf = OwnedStr.init(alloc);
    defer ev_key_buf.deinit();

    appendByteOom(*result.output_json, '{')?;
    let emitted_top: usize = 0;
    let found_hooks = false;

    const tlist = top_fields.asSlice();
    let ti: usize = 0;
    while (ti < tlist.len) : (ti += 1) {
        let kpos = tlist[ti].key_raw_start;
        decodeJsonStringInto(body, *kpos, *key_buf)?;

        if (std.mem.eql(u8, key_buf.asSlice(), "hooks") && !found_hooks) {
            found_hooks = true;
            const hooks_raw = trimJsonWs(body[tlist[ti].val_start..tlist[ti].val_end]);
            if (hooks_raw.len < 2 || hooks_raw[0] != '{') {
                return HookInstallError.MalformedJson;
            }

            let hook_fields = ManagedVec<JsonFieldSpan>.init(alloc);
            defer hook_fields.deinit();
            parseJsonObjectFields(hooks_raw, *hook_fields)?;

            if (emitted_top > 0) appendByteOom(*result.output_json, ',')?;
            appendSliceOom(*result.output_json, "\"hooks\":{")?;

            let handled: [4]bool = [false, false, false, false];
            let emitted_ev: usize = 0;
            const hlist = hook_fields.asSlice();
            let hi: usize = 0;
            while (hi < hlist.len) : (hi += 1) {
                let ekpos = hlist[hi].key_raw_start;
                decodeJsonStringInto(hooks_raw, *ekpos, *ev_key_buf)?;
                const ev_val_raw = hooks_raw[hlist[hi].val_start..hlist[hi].val_end];

                if (m_idx := matchClaudeManagedEventIndex(ev_key_buf.asSlice())) {
                    if (!handled[m_idx]) {
                        handled[m_idx] = true;
                        if (emitted_ev > 0) appendByteOom(*result.output_json, ',')?;
                        appendSliceOom(*result.output_json, hooks_raw[hlist[hi].key_raw_start..hlist[hi].key_raw_end])?;
                        appendByteOom(*result.output_json, ':')?;
                        mergeSingleEventArray(alloc, ev_val_raw, target_cmds[m_idx], *result.output_json, *result)?;
                        emitted_ev += 1;
                    }
                } else {
                    if (emitted_ev > 0) appendByteOom(*result.output_json, ',')?;
                    appendSliceOom(*result.output_json, hooks_raw[hlist[hi].key_raw_start..hlist[hi].key_raw_end])?;
                    appendByteOom(*result.output_json, ':')?;
                    appendSliceOom(*result.output_json, ev_val_raw)?;
                    emitted_ev += 1;
                    const extra_user = countUserHooksInEventArray(alloc, ev_val_raw)?;
                    result.preserved_user_hooks += extra_user;
                }
            }

            let mi: usize = 0;
            while (mi < 4) : (mi += 1) {
                if (!handled[mi]) {
                    if (emitted_ev > 0) appendByteOom(*result.output_json, ',')?;
                    appendJsonQuoted(*result.output_json, CLAUDE_MANAGED_EVENTS[mi].claudeHookKey())?;
                    appendSliceOom(*result.output_json, ":[")?;
                    appendManagedClaudeDefinition(*result.output_json, target_cmds[mi])?;
                    appendByteOom(*result.output_json, ']')?;
                    result.added_count += 1;
                    emitted_ev += 1;
                }
            }
            appendByteOom(*result.output_json, '}')?;
            emitted_top += 1;
        } else {
            if (emitted_top > 0) appendByteOom(*result.output_json, ',')?;
            appendSliceOom(*result.output_json, body[tlist[ti].key_raw_start..tlist[ti].key_raw_end])?;
            appendByteOom(*result.output_json, ':')?;
            appendSliceOom(*result.output_json, body[tlist[ti].val_start..tlist[ti].val_end])?;
            emitted_top += 1;
        }
    }

    if (!found_hooks) {
        if (emitted_top > 0) appendByteOom(*result.output_json, ',')?;
        appendSliceOom(*result.output_json, "\"hooks\":{")?;
        let idx: usize = 0;
        while (idx < 4) : (idx += 1) {
            if (idx > 0) appendByteOom(*result.output_json, ',')?;
            appendJsonQuoted(*result.output_json, CLAUDE_MANAGED_EVENTS[idx].claudeHookKey())?;
            appendSliceOom(*result.output_json, ":[")?;
            appendManagedClaudeDefinition(*result.output_json, target_cmds[idx])?;
            appendByteOom(*result.output_json, ']')?;
            result.added_count += 1;
        }
        appendByteOom(*result.output_json, '}')?;
    }

    appendByteOom(*result.output_json, '}')?;
    result.already_installed = (result.added_count == 0 && result.updated_count == 0);
    return result;
}

fn uninstallNestedHookDefinition(
    alloc: std.mem.Allocator,
    def_json: []const u8,
    out: *OwnedBytes,
    emitted_any: *bool,
    removed_out: *usize,
    user_hooks_out: *usize,
): void! {
    const trimmed = trimJsonWs(def_json);
    let fields = ManagedVec<JsonFieldSpan>.init(alloc);
    defer fields.deinit();
    parseJsonObjectFields(trimmed, *fields)?;

    let key_buf = OwnedStr.init(alloc);
    defer key_buf.deinit();
    let cmd_buf = OwnedStr.init(alloc);
    defer cmd_buf.deinit();

    let hooks_field_idx: usize? = null;
    const flist = fields.asSlice();
    let fi: usize = 0;
    while (fi < flist.len) : (fi += 1) {
        let kpos = flist[fi].key_raw_start;
        decodeJsonStringInto(trimmed, *kpos, *key_buf)?;
        if (std.mem.eql(u8, key_buf.asSlice(), "hooks")) {
            const val_slice = trimJsonWs(trimmed[flist[fi].val_start..flist[fi].val_end]);
            if (val_slice.len >= 2 && val_slice[0] == '[') {
                hooks_field_idx = fi;
            }
            break;
        }
    }

    if (h_idx := hooks_field_idx) {
        const nested_raw = trimJsonWs(trimmed[flist[h_idx].val_start..flist[h_idx].val_end]);
        let inner_elems = ManagedVec<RawSpan>.init(alloc);
        defer inner_elems.deinit();
        parseJsonArraySpans(nested_raw, *inner_elems)?;

        let inner_out = OwnedBytes.init(alloc);
        defer inner_out.deinit();
        appendByteOom(*inner_out, '[')?;

        let inner_kept: usize = 0;
        let inner_removed: usize = 0;
        const ilist = inner_elems.asSlice();
        let ii: usize = 0;
        while (ii < ilist.len) : (ii += 1) {
            const item_raw = nested_raw[ilist[ii].start..ilist[ii].end];
            const has_cmd = extractObjectCommandString(alloc, item_raw, *cmd_buf)?;
            if (has_cmd && isManagedHookCommand(cmd_buf.asSlice())) {
                inner_removed += 1;
            } else {
                if (inner_kept > 0) appendByteOom(*inner_out, ',')?;
                appendSliceOom(*inner_out, item_raw)?;
                inner_kept += 1;
                user_hooks_out.* += 1;
            }
        }
        appendByteOom(*inner_out, ']')?;
        removed_out.* += inner_removed;

        if (inner_kept == 0 && inner_removed > 0) {
            emitted_any.* = false;
            return;
        }

        appendByteOom(out, '{')?;
        let emitted_fields: usize = 0;
        let k: usize = 0;
        while (k < flist.len) : (k += 1) {
            if (emitted_fields > 0) appendByteOom(out, ',')?;
            if (k == h_idx) {
                appendSliceOom(out, trimmed[flist[k].key_raw_start..flist[k].key_raw_end])?;
                appendByteOom(out, ':')?;
                appendSliceOom(out, inner_out.asSlice())?;
            } else {
                appendSliceOom(out, trimmed[flist[k].key_raw_start..flist[k].key_raw_end])?;
                appendByteOom(out, ':')?;
                appendSliceOom(out, trimmed[flist[k].val_start..flist[k].val_end])?;
            }
            emitted_fields += 1;
        }
        appendByteOom(out, '}')?;
        emitted_any.* = true;
        return;
    }

    const has_direct_cmd = extractObjectCommandString(alloc, trimmed, *cmd_buf)?;
    if (has_direct_cmd && isManagedHookCommand(cmd_buf.asSlice())) {
        removed_out.* += 1;
        emitted_any.* = false;
        return;
    }

    appendSliceOom(out, trimmed)?;
    user_hooks_out.* += 1;
    emitted_any.* = true;
}

/// Removes ONLY hook entries tagged with `MANAGED_HOOK_MARKER` from a settings JSON object,
/// preserving all user hooks and unrelated top-level settings verbatim.
/// Returns the number of removed managed hook entries in `result.updated_count`.
pub fn uninstallManagedHooksJson(
    alloc: std.mem.Allocator,
    existing_json: []const u8,
): HookMergeResult! {
    if (isCorruptedNulConfig(existing_json)) {
        return HookInstallError.CorruptedNulConfig;
    }

    const body = trimJsonWs(stripUtf8BomPrefix(existing_json));
    let result = HookMergeResult.init(alloc);
    errdefer result.deinit();

    if (body.len == 0) {
        appendSliceOom(*result.output_json, "{}")?;
        return result;
    }

    let top_fields = ManagedVec<JsonFieldSpan>.init(alloc);
    defer top_fields.deinit();
    parseJsonObjectFields(body, *top_fields)?;

    let key_buf = OwnedStr.init(alloc);
    defer key_buf.deinit();

    appendByteOom(*result.output_json, '{')?;
    let emitted_top: usize = 0;

    const tlist = top_fields.asSlice();
    let ti: usize = 0;
    while (ti < tlist.len) : (ti += 1) {
        let kpos = tlist[ti].key_raw_start;
        decodeJsonStringInto(body, *kpos, *key_buf)?;

        if (std.mem.eql(u8, key_buf.asSlice(), "hooks")) {
            const hooks_raw = trimJsonWs(body[tlist[ti].val_start..tlist[ti].val_end]);
            if (hooks_raw.len < 2 || hooks_raw[0] != '{') {
                return HookInstallError.MalformedJson;
            }

            let hook_fields = ManagedVec<JsonFieldSpan>.init(alloc);
            defer hook_fields.deinit();
            parseJsonObjectFields(hooks_raw, *hook_fields)?;

            let hooks_out = OwnedBytes.init(alloc);
            defer hooks_out.deinit();
            appendByteOom(*hooks_out, '{')?;

            let kept_events: usize = 0;
            let total_removed_here: usize = 0;

            let ev_out = OwnedBytes.init(alloc);
            defer ev_out.deinit();
            let def_buf = OwnedBytes.init(alloc);
            defer def_buf.deinit();

            const hlist = hook_fields.asSlice();
            let hi: usize = 0;
            while (hi < hlist.len) : (hi += 1) {
                const ev_val_raw = trimJsonWs(hooks_raw[hlist[hi].val_start..hlist[hi].val_end]);
                if (ev_val_raw.len >= 2 && ev_val_raw[0] == '[') {
                    let elems = ManagedVec<RawSpan>.init(alloc);
                    defer elems.deinit();
                    parseJsonArraySpans(ev_val_raw, *elems)?;

                    ev_out.clear();
                    appendByteOom(*ev_out, '[')?;
                    let ev_kept: usize = 0;
                    let ev_removed: usize = 0;
                    let ev_user: usize = 0;

                    const elist = elems.asSlice();
                    let ei: usize = 0;
                    while (ei < elist.len) : (ei += 1) {
                        const el = trimJsonWs(ev_val_raw[elist[ei].start..elist[ei].end]);
                        if (el.len >= 2 && el[0] == '{') {
                            def_buf.clear();
                            let did_emit = false;
                            uninstallNestedHookDefinition(alloc, el, *def_buf, *did_emit, *ev_removed, *ev_user)?;
                            if (did_emit) {
                                if (ev_kept > 0) appendByteOom(*ev_out, ',')?;
                                appendSliceOom(*ev_out, def_buf.asSlice())?;
                                ev_kept += 1;
                            }
                        } else {
                            if (ev_kept > 0) appendByteOom(*ev_out, ',')?;
                            appendSliceOom(*ev_out, el)?;
                            ev_kept += 1;
                            ev_user += 1;
                        }
                    }
                    appendByteOom(*ev_out, ']')?;

                    total_removed_here += ev_removed;
                    result.updated_count += ev_removed;
                    result.preserved_user_hooks += ev_user;

                    if (ev_kept > 0 || ev_removed == 0) {
                        if (kept_events > 0) appendByteOom(*hooks_out, ',')?;
                        appendSliceOom(*hooks_out, hooks_raw[hlist[hi].key_raw_start..hlist[hi].key_raw_end])?;
                        appendByteOom(*hooks_out, ':')?;
                        appendSliceOom(*hooks_out, ev_out.asSlice())?;
                        kept_events += 1;
                    }
                } else {
                    if (kept_events > 0) appendByteOom(*hooks_out, ',')?;
                    appendSliceOom(*hooks_out, hooks_raw[hlist[hi].key_raw_start..hlist[hi].key_raw_end])?;
                    appendByteOom(*hooks_out, ':')?;
                    appendSliceOom(*hooks_out, ev_val_raw)?;
                    kept_events += 1;
                }
            }
            appendByteOom(*hooks_out, '}')?;

            // Keep "hooks" if any user hooks remain or nothing was removed by uninstall.
            if (kept_events > 0 || total_removed_here == 0) {
                if (emitted_top > 0) appendByteOom(*result.output_json, ',')?;
                appendSliceOom(*result.output_json, "\"hooks\":")?;
                appendSliceOom(*result.output_json, hooks_out.asSlice())?;
                emitted_top += 1;
            }
        } else {
            if (emitted_top > 0) appendByteOom(*result.output_json, ',')?;
            appendSliceOom(*result.output_json, body[tlist[ti].key_raw_start..tlist[ti].key_raw_end])?;
            appendByteOom(*result.output_json, ':')?;
            appendSliceOom(*result.output_json, body[tlist[ti].val_start..tlist[ti].val_end])?;
            emitted_top += 1;
        }
    }

    appendByteOom(*result.output_json, '}')?;
    result.added_count = 0;
    result.already_installed = false;
    return result;
}

// ============================================================================
// 6. OpenCode & Antigravity (`agy`) Canonical Hook Config Generators
// ============================================================================

const ALL_HOOK_EVENTS: [6]HookEventType = [
    HookEventType.PreToolUse,
    HookEventType.PostToolUse,
    HookEventType.Notification,
    HookEventType.PermissionPrompt,
    HookEventType.Stop,
    HookEventType.SessionStart,
];

fn buildAgentHookConfigJson(
    alloc: std.mem.Allocator,
    agent: HookTargetAgent,
    opts: HookInstallOptions,
): OwnedBytes! {
    validateInstallOptions(opts)?;

    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    appendSliceOom(*out, "{\"managed_by\":")?;
    appendJsonQuoted(*out, MANAGED_HOOK_MARKER)?;
    appendSliceOom(*out, ",\"agent\":")?;
    appendJsonQuoted(*out, agent.asName())?;
    appendSliceOom(*out, ",\"config_path\":")?;
    appendJsonQuoted(*out, agent.defaultConfigRelPath())?;
    appendSliceOom(*out, ",\"host_id\":")?;
    appendJsonQuoted(*out, opts.host_id)?;
    appendSliceOom(*out, ",\"endpoint_url\":")?;
    appendJsonQuoted(*out, opts.endpoint_url)?;
    appendSliceOom(*out, ",\"token_env_var\":")?;
    appendJsonQuoted(*out, opts.token_env_var)?;
    appendSliceOom(*out, ",\"session_env_var\":")?;
    appendJsonQuoted(*out, opts.session_env_var)?;
    appendSliceOom(*out, ",\"timeout_seconds\":10,\"hooks\":{")?;

    let i: usize = 0;
    while (i < ALL_HOOK_EVENTS.len) : (i += 1) {
        const ev = ALL_HOOK_EVENTS[i];
        const key_name = switch (agent) {
            .ClaudeCode => ev.claudeHookKey(),
            .OpenCode => ev.openCodeEventKey(),
            .Antigravity => ev.antigravityEventKey(),
        };

        let cmd = buildPosixHookCommand(alloc, opts, ev)?;
        defer cmd.deinit();

        if (i > 0) appendByteOom(*out, ',')?;
        appendJsonQuoted(*out, key_name)?;
        appendSliceOom(*out, ":[{\"type\":\"command\",\"command\":")?;
        appendJsonQuoted(*out, cmd.asSlice())?;
        appendSliceOom(*out, ",\"timeout\":10,\"async\":true}]")?;
    }

    appendSliceOom(*out, "}}")?;
    return out;
}

/// Generates the canonical managed hook JSON configuration for OpenCode.
pub fn buildOpenCodeHookConfig(
    alloc: std.mem.Allocator,
    opts: HookInstallOptions,
): OwnedBytes! {
    return buildAgentHookConfigJson(alloc, .OpenCode, opts);
}

/// Generates the canonical managed hook JSON configuration for Antigravity (`agy`).
pub fn buildAntigravityHookConfig(
    alloc: std.mem.Allocator,
    opts: HookInstallOptions,
): OwnedBytes! {
    return buildAgentHookConfigJson(alloc, .Antigravity, opts);
}
