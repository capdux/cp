// Origin: Pure-CP Stdlib (Portable Agent Profiles & Workspace Markdown Prompt Merger) | Created: 2026-12-16
// Migrated portable `agentprofiles` capability into `cap:agent`:
//   - `AgentProfile` canonical declarative configuration (model, provider, token/temperature bounds, egress & tool policy)
//   - `parseAgentProfileJson(alloc, json_str): AgentProfile!` zero-dependency JSON profile parser
//   - `validateAgentProfile(p): void!` strict semantic & range validator
//   - `mergeWorkspaceMarkdown(alloc, soul_md, user_md, agents_md, skills_md): ([]u8)!` canonical shared system prompt builder

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

const MAX_PROFILE_JSON_DEPTH: usize = 64;

/// Minimum allowed `max_tokens` for a valid `AgentProfile`.
pub const AGENT_PROFILE_MIN_TOKENS: u32 = 1;

/// Maximum allowed `max_tokens` for a valid `AgentProfile` (1M tokens).
pub const AGENT_PROFILE_MAX_TOKENS: u32 = 1048576;

/// Maximum allowed `temperature_x100` (200 == 2.00).
pub const AGENT_PROFILE_MAX_TEMPERATURE_X100: u16 = 200;

/// Explicit errors returned by `parseAgentProfileJson`, `validateAgentProfile`, and `mergeWorkspaceMarkdown`.
pub err AgentProfileError {
    InvalidJson,
    EmptyId,
    EmptyModel,
    InvalidTemperature,
    InvalidMaxTokens,
    OutOfMemory,
}

/// Portable declarative configuration for an AI Agent profile.
pub struct AgentProfile {
    pub id: string = "";
    pub name: string = "";
    pub model: string = "";
    pub provider: string = "";
    pub system_prompt: string = "";
    pub max_tokens: u32 = 4096;
    pub temperature_x100: u16 = 70;
    pub egress_mode: string = "restricted";
    pub allowed_tools: []string = &.{};
    pub denied_tools: []string = &.{};
    pub sandbox_enabled: bool = true;

    /// Releases all heap-allocated buffers owned by a profile returned from `parseAgentProfileJson`.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe {
            if (_.id.len > 0) alloc.free(_.id);
            if (_.name.len > 0) alloc.free(_.name);
            if (_.model.len > 0) alloc.free(_.model);
            if (_.provider.len > 0) alloc.free(_.provider);
            if (_.system_prompt.len > 0) alloc.free(_.system_prompt);
            if (_.egress_mode.len > 0) alloc.free(_.egress_mode);
            for (item of _.allowed_tools) {
                if (item.len > 0) alloc.free(item);
            }
            if (_.allowed_tools.len > 0) alloc.free(_.allowed_tools);
            for (item of _.denied_tools) {
                if (item.len > 0) alloc.free(item);
            }
            if (_.denied_tools.len > 0) alloc.free(_.denied_tools);
        }
        _.id = "";
        _.name = "";
        _.model = "";
        _.provider = "";
        _.system_prompt = "";
        _.egress_mode = "";
        _.allowed_tools = &.{};
        _.denied_tools = &.{};
    }
}

// ============================================================================
// Internal Zero-Dependency JSON Parsing Helpers
// ============================================================================

fn isWs(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\r' || b == '\n';
}

fn trimWs(s: string): string {
    let start: usize = 0;
    while (start < s.len && isWs(s[start])) : (start += 1) {}
    let end: usize = s.len;
    while (end > start && isWs(s[end - 1])) : (end -= 1) {}
    return s[start..end];
}

fn hexVal(b: u8): u16? {
    if (b >= '0' && b <= '9') return (b - '0') as u16;
    if (b >= 'A' && b <= 'F') return (b - 'A' + 10) as u16;
    if (b >= 'a' && b <= 'f') return (b - 'a' + 10) as u16;
    return null;
}

fn validateJsonObject(s: string): bool {
    if (s.len < 2 || s[0] != '{' || s[s.len - 1] != '}') return false;

    let stack: [64]u8 = [0; 64];
    let depth: usize = 0;
    let in_str = false;
    let esc = false;

    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const b = s[i];
        if (depth == 0 && i > 0) return false;
        if (in_str) {
            if (esc) {
                esc = false;
            } else if (b == '\\') {
                esc = true;
            } else if (b == '"') {
                in_str = false;
            }
            continue;
        }
        if (b == '"') {
            in_str = true;
        } else if (b == '{') {
            if (depth >= MAX_PROFILE_JSON_DEPTH) return false;
            stack[depth] = '}';
            depth += 1;
        } else if (b == '[') {
            if (depth >= MAX_PROFILE_JSON_DEPTH) return false;
            stack[depth] = ']';
            depth += 1;
        } else if (b == '}' || b == ']') {
            if (depth == 0 || stack[depth - 1] != b) return false;
            depth -= 1;
        }
    }
    return !in_str && !esc && depth == 0;
}

fn skipJsonString(s: string, quote_pos: usize): usize? {
    if (quote_pos >= s.len || s[quote_pos] != '"') return null;
    let i = quote_pos + 1;
    let esc = false;
    while (i < s.len) : (i += 1) {
        const b = s[i];
        if (esc) {
            esc = false;
        } else if (b == '\\') {
            esc = true;
        } else if (b == '"') {
            return i + 1;
        }
    }
    return null;
}

fn skipJsonValueEnd(s: string, start: usize): usize? {
    let i = start;
    while (i < s.len && isWs(s[i])) : (i += 1) {}
    if (i >= s.len) return null;

    const first = s[i];
    if (first == '"') {
        return skipJsonString(s, i);
    }
    if (first == '{' || first == '[') {
        let depth: usize = 0;
        let in_str = false;
        let esc = false;
        while (i < s.len) : (i += 1) {
            const b = s[i];
            if (in_str) {
                if (esc) {
                    esc = false;
                } else if (b == '\\') {
                    esc = true;
                } else if (b == '"') {
                    in_str = false;
                }
            } else {
                if (b == '"') {
                    in_str = true;
                } else if (b == '{' || b == '[') {
                    depth += 1;
                } else if (b == '}' || b == ']') {
                    if (depth == 0) return null;
                    depth -= 1;
                    if (depth == 0) return i + 1;
                }
            }
        }
        return null;
    }

    const prim_start = i;
    while (i < s.len && !isWs(s[i]) && s[i] != ',' && s[i] != '}' && s[i] != ']') : (i += 1) {}
    if (i == prim_start) return null;
    return i;
}

fn findFieldRaw(obj: string, key: string): string? {
    const t = trimWs(obj);
    if (t.len < 2 || t[0] != '{' || t[t.len - 1] != '}') return null;

    let i: usize = 1;
    const end = t.len - 1;
    while (i < end) {
        while (i < end && (isWs(t[i]) || t[i] == ',')) : (i += 1) {}
        if (i >= end) return null;
        if (t[i] != '"') return null;

        const key_end_after = skipJsonString(t, i) ?? return null;
        const raw_key = t[i + 1 .. key_end_after - 1];
        i = key_end_after;

        while (i < end && isWs(t[i])) : (i += 1) {}
        if (i >= end || t[i] != ':') return null;
        i += 1;
        while (i < end && isWs(t[i])) : (i += 1) {}
        if (i >= end) return null;

        const val_start = i;
        const val_end = skipJsonValueEnd(t, val_start) ?? return null;
        if (std.mem.eql(u8, raw_key, key)) {
            return trimWs(t[val_start..val_end]);
        }
        i = val_end;
    }
    return null;
}

fn findFieldAlias(obj: string, primary: string, fallback: string): string? {
    if (v := findFieldRaw(obj, primary)) {
        return v;
    }
    return findFieldRaw(obj, fallback);
}

fn decodeJsonStringAlloc(alloc: std.mem.Allocator, raw_val: string): string! {
    if (raw_val.len < 2 || raw_val[0] != '"' || raw_val[raw_val.len - 1] != '"') {
        return AgentProfileError.InvalidJson;
    }
    let out = OwnedBytes.init(alloc);
    defer out.deinit();

    let i: usize = 1;
    const end = raw_val.len - 1;
    while (i < end) {
        const c = raw_val[i];
        if (c == '\\') {
            i += 1;
            if (i >= end) return AgentProfileError.InvalidJson;
            const esc = raw_val[i];
            if (esc == 'u') {
                if (i + 4 >= end) return AgentProfileError.InvalidJson;
                const d0 = hexVal(raw_val[i + 1]) ?? return AgentProfileError.InvalidJson;
                const d1 = hexVal(raw_val[i + 2]) ?? return AgentProfileError.InvalidJson;
                const d2 = hexVal(raw_val[i + 3]) ?? return AgentProfileError.InvalidJson;
                const d3 = hexVal(raw_val[i + 4]) ?? return AgentProfileError.InvalidJson;
                const cp: u16 = (d0 << 12) | (d1 << 8) | (d2 << 4) | d3;
                i += 5;
                if (cp < 0x80) {
                    out.appendByte(cp as u8) catch return AgentProfileError.OutOfMemory;
                } else if (cp < 0x800) {
                    const b0: u8 = (0xC0 | (cp >> 6)) as u8;
                    const b1: u8 = (0x80 | (cp & 0x3F)) as u8;
                    out.appendByte(b0) catch return AgentProfileError.OutOfMemory;
                    out.appendByte(b1) catch return AgentProfileError.OutOfMemory;
                } else {
                    const b0: u8 = (0xE0 | (cp >> 12)) as u8;
                    const b1: u8 = (0x80 | ((cp >> 6) & 0x3F)) as u8;
                    const b2: u8 = (0x80 | (cp & 0x3F)) as u8;
                    out.appendByte(b0) catch return AgentProfileError.OutOfMemory;
                    out.appendByte(b1) catch return AgentProfileError.OutOfMemory;
                    out.appendByte(b2) catch return AgentProfileError.OutOfMemory;
                }
                continue;
            }
            const decoded: u8 = switch (esc) {
                '"' => '"',
                '\\' => '\\',
                '/' => '/',
                'n' => '\n',
                'r' => '\r',
                't' => '\t',
                'b' => 0x08,
                'f' => 0x0C,
                else => return AgentProfileError.InvalidJson,
            };
            out.appendByte(decoded) catch return AgentProfileError.OutOfMemory;
            i += 1;
        } else {
            out.appendByte(c) catch return AgentProfileError.OutOfMemory;
            i += 1;
        }
    }

    const owned = out.toOwnedSlice() catch return AgentProfileError.OutOfMemory;
    return owned;
}

fn parseJsonStringArrayAlloc(alloc: std.mem.Allocator, raw_arr: string): ([]string)! {
    const t = trimWs(raw_arr);
    if (std.mem.eql(u8, t, "null")) return &.{};
    if (t.len < 2 || t[0] != '[' || t[t.len - 1] != ']') {
        return AgentProfileError.InvalidJson;
    }

    let list = ManagedVec<string>.init(alloc);
    defer list.deinit();
    errdefer {
        for (item of list.items) {
            if (item.len > 0) {
                unsafe {
                    alloc.free(item);
                }
            }
        }
    }

    let i: usize = 1;
    const end = t.len - 1;
    while (i < end) {
        while (i < end && (isWs(t[i]) || t[i] == ',')) : (i += 1) {}
        if (i >= end) break;
        const elem_end = skipJsonValueEnd(t, i) ?? return AgentProfileError.InvalidJson;
        const elem = trimWs(t[i..elem_end]);
        i = elem_end;
        const decoded = try decodeJsonStringAlloc(alloc, elem);
        list.push(decoded) catch {
            if (decoded.len > 0) {
                unsafe {
                    alloc.free(decoded);
                }
            }
            return AgentProfileError.OutOfMemory;
        };
    }

    if (list.length() == 0) return &.{};
    const out = unsafe { alloc.alloc(string, list.length()) } catch return AgentProfileError.OutOfMemory;
    @memcpy(out, list.asSlice());
    return out;
}

fn parseTemperatureFloatToX100(raw: string): u16! {
    const t = trimWs(raw);
    if (t.len == 0) return AgentProfileError.InvalidTemperature;
    if (t[0] == '-') return AgentProfileError.InvalidTemperature;

    let whole: u32 = 0;
    let frac: u32 = 0;
    let frac_digits: u32 = 0;
    let seen_dot = false;
    let seen_digit = false;

    let i: usize = 0;
    while (i < t.len) : (i += 1) {
        const c = t[i];
        if (c == '.') {
            if (seen_dot) return AgentProfileError.InvalidTemperature;
            seen_dot = true;
        } else if (c >= '0' && c <= '9') {
            seen_digit = true;
            const d: u32 = (c - '0') as u32;
            if (!seen_dot) {
                if (whole > 600) return AgentProfileError.InvalidTemperature;
                whole = whole * 10 + d;
            } else if (frac_digits < 2) {
                frac = frac * 10 + d;
                frac_digits += 1;
            }
        } else {
            return AgentProfileError.InvalidTemperature;
        }
    }
    if (!seen_digit) return AgentProfileError.InvalidTemperature;
    if (frac_digits == 1) {
        frac *= 10;
    }
    const scaled = whole * 100 + frac;
    if (scaled > 65535) return AgentProfileError.InvalidTemperature;
    return scaled as u16;
}

// ============================================================================
// Public API: Parse, Validate & Merge Workspace Markdown
// ============================================================================

/// Parses an `AgentProfile` from a JSON object string.
/// Supports both snake_case and camelCase keys (`system_prompt`/`systemPrompt`, `max_tokens`/`maxTokens`,
/// `temperature_x100`/`temperature`, `egress_mode`/`egressMode`, `allowed_tools`/`allowedTools`,
/// `denied_tools`/`deniedTools`, `sandbox_enabled`/`sandboxEnabled`).
/// Caller owns the returned profile and must call `profile.deinit(alloc)`.
pub fn parseAgentProfileJson(alloc: std.mem.Allocator, json_str: string): AgentProfile! {
    const t = trimWs(json_str);
    if (!validateJsonObject(t)) {
        return AgentProfileError.InvalidJson;
    }

    let prof = AgentProfile{
        id: "",
        name: "",
        model: "",
        provider: "",
        system_prompt: "",
        max_tokens: 4096,
        temperature_x100: 70,
        egress_mode: "",
        allowed_tools: &.{},
        denied_tools: &.{},
        sandbox_enabled: true,
    };
    errdefer prof.deinit(alloc);

    if (raw := findFieldRaw(t, "id")) {
        if (!std.mem.eql(u8, raw, "null")) {
            prof.id = try decodeJsonStringAlloc(alloc, raw);
        }
    }
    if (raw := findFieldRaw(t, "name")) {
        if (!std.mem.eql(u8, raw, "null")) {
            prof.name = try decodeJsonStringAlloc(alloc, raw);
        }
    }
    if (raw := findFieldRaw(t, "model")) {
        if (!std.mem.eql(u8, raw, "null")) {
            prof.model = try decodeJsonStringAlloc(alloc, raw);
        }
    }
    if (raw := findFieldRaw(t, "provider")) {
        if (!std.mem.eql(u8, raw, "null")) {
            prof.provider = try decodeJsonStringAlloc(alloc, raw);
        }
    }
    if (raw := findFieldAlias(t, "system_prompt", "systemPrompt")) {
        if (!std.mem.eql(u8, raw, "null")) {
            prof.system_prompt = try decodeJsonStringAlloc(alloc, raw);
        }
    }
    if (raw := findFieldAlias(t, "max_tokens", "maxTokens")) {
        if (!std.mem.eql(u8, raw, "null")) {
            prof.max_tokens = std.fmt.parseInt(u32, raw, 10) catch return AgentProfileError.InvalidMaxTokens;
        }
    }
    if (raw := findFieldAlias(t, "temperature_x100", "temperatureX100")) {
        if (!std.mem.eql(u8, raw, "null")) {
            prof.temperature_x100 = std.fmt.parseInt(u16, raw, 10) catch return AgentProfileError.InvalidTemperature;
        }
    } else if (raw := findFieldRaw(t, "temperature")) {
        if (!std.mem.eql(u8, raw, "null")) {
            prof.temperature_x100 = try parseTemperatureFloatToX100(raw);
        }
    }
    if (raw := findFieldAlias(t, "egress_mode", "egressMode")) {
        if (!std.mem.eql(u8, raw, "null")) {
            prof.egress_mode = try decodeJsonStringAlloc(alloc, raw);
        }
    }
    if (prof.egress_mode.len == 0) {
        prof.egress_mode = unsafe { alloc.dupe(u8, "restricted") } catch return AgentProfileError.OutOfMemory;
    }
    if (raw := findFieldAlias(t, "allowed_tools", "allowedTools")) {
        prof.allowed_tools = try parseJsonStringArrayAlloc(alloc, raw);
    }
    if (raw := findFieldAlias(t, "denied_tools", "deniedTools")) {
        prof.denied_tools = try parseJsonStringArrayAlloc(alloc, raw);
    }
    if (raw := findFieldAlias(t, "sandbox_enabled", "sandboxEnabled")) {
        if (std.mem.eql(u8, raw, "true")) {
            prof.sandbox_enabled = true;
        } else if (std.mem.eql(u8, raw, "false")) {
            prof.sandbox_enabled = false;
        } else if (!std.mem.eql(u8, raw, "null")) {
            return AgentProfileError.InvalidJson;
        }
    }

    return prof;
}

/// Validates semantic and numeric invariants of an `AgentProfile`.
/// Rejects empty `id` or `model`, out-of-range `max_tokens` (`1..=1048576`),
/// and out-of-range `temperature_x100` (`0..=200`).
pub fn validateAgentProfile(p: AgentProfile): void! {
    if (trimWs(p.id).len == 0) {
        return AgentProfileError.EmptyId;
    }
    if (trimWs(p.model).len == 0) {
        return AgentProfileError.EmptyModel;
    }
    if (p.max_tokens < AGENT_PROFILE_MIN_TOKENS || p.max_tokens > AGENT_PROFILE_MAX_TOKENS) {
        return AgentProfileError.InvalidMaxTokens;
    }
    if (p.temperature_x100 > AGENT_PROFILE_MAX_TEMPERATURE_X100) {
        return AgentProfileError.InvalidTemperature;
    }
}

fn appendMarkdownSection(
    out: *OwnedBytes,
    has_prev: *bool,
    heading: string,
    body_raw: string,
): void! {
    const body = trimWs(body_raw);
    if (body.len == 0) return;

    if (has_prev.*) {
        out.appendSlice("\n\n---\n\n") catch return AgentProfileError.OutOfMemory;
    }
    out.appendSlice(heading) catch return AgentProfileError.OutOfMemory;
    out.appendSlice("\n\n") catch return AgentProfileError.OutOfMemory;
    out.appendSlice(body) catch return AgentProfileError.OutOfMemory;
    has_prev.* = true;
}

/// Merges workspace markdown documents (`SOUL.md`, `USER.md`, `AGENTS.md`, `SKILLS.md`)
/// into a single canonical shared system prompt slice, omitting empty sections cleanly.
/// Caller owns the returned slice and must free it with `alloc.free(...)`.
pub fn mergeWorkspaceMarkdown(
    alloc: std.mem.Allocator,
    soul_md: string,
    user_md: string,
    agents_md: string,
    skills_md: string,
): ([]u8)! {
    let out = OwnedBytes.init(alloc);
    defer out.deinit();

    let has_prev = false;
    try appendMarkdownSection(*out, *has_prev, "# SOUL", soul_md);
    try appendMarkdownSection(*out, *has_prev, "# USER", user_md);
    try appendMarkdownSection(*out, *has_prev, "# AGENTS", agents_md);
    try appendMarkdownSection(*out, *has_prev, "# SKILLS", skills_md);

    return out.toOwnedSlice() catch return AgentProfileError.OutOfMemory;
}
