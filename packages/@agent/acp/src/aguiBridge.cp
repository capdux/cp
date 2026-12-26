// Origin: _ref/orca/src/main/acp/ & packages/@agent/gateway/src/agui.cp (stablyai/orca MIT + CP Ecosystem, 2026-12-27)
// @agent/acp/aguiBridge — Pure Safe Strict-RAII bridge translating ACP / remote-CLI
// agent events (OpenCode / Claude Code / Antigravity `agy` / CapCode / Codex) into
// standard AG-UI (`@agent/gateway`) `AgUiEvent` envelopes, RFC 6902 `STATE_DELTA`
// patches (Chat<->Terminal view switches, HITL "Needs You" approvals, quota alerts,
// goal updates, host status transitions), `STATE_SNAPSHOT` WUI hydration frames, and
// SSE wire frames.
// Zero FFI, zero `unsafe {}`, zero `var`, zero `zig{}`, zero raw allocator calls.

const std = @import("std");
import { OwnedBytes, OwnedStr } from "cap:col";
import {
    AgUiEvent,
    AgUiEventType,
    JsonPatchOpKind,
    AgUiError,
    encodeAgUiSseFrame,
} from "../../gateway/src/agui.cp";

pub const ACP_AGUI_BRIDGE_VERSION: []const u8 = "0.1.0";

pub err AcpBridgeError {
    OutOfMemory,
    InvalidPayload,
}

/// Normalized ACP / remote-CLI agent event kinds bridged into AG-UI wire streams.
pub enum AcpBridgeEventKind: u8 {
    RunStart = 0,
    RunEnd = 1,
    RunFailure = 2,
    TextDelta = 3,
    ToolStart = 4,
    ToolArgs = 5,
    ToolEnd = 6,
    ToolResult = 7,
    ApprovalNeeded = 8,
    ViewModeSwitch = 9,
    QuotaAlert = 10,
    GoalChanged = 11,
    HostStatusChanged = 12,

    pub fn asKindLabel(): []const u8 {
        return switch (_) {
            .RunStart => "run_start",
            .RunEnd => "run_end",
            .RunFailure => "run_failure",
            .TextDelta => "text_delta",
            .ToolStart => "tool_start",
            .ToolArgs => "tool_args",
            .ToolEnd => "tool_end",
            .ToolResult => "tool_result",
            .ApprovalNeeded => "approval_needed",
            .ViewModeSwitch => "view_mode_switch",
            .QuotaAlert => "quota_alert",
            .GoalChanged => "goal_changed",
            .HostStatusChanged => "host_status_changed",
        };
    }

    pub fn targetAgUiType(): AgUiEventType {
        return switch (_) {
            .RunStart => .RunStarted,
            .RunEnd => .RunFinished,
            .RunFailure => .RunError,
            .TextDelta => .TextMessageContent,
            .ToolStart => .ToolCallStart,
            .ToolArgs => .ToolCallArgs,
            .ToolEnd => .ToolCallEnd,
            .ToolResult => .ToolCallResult,
            .ApprovalNeeded => .HitlApprovalRequest,
            .ViewModeSwitch => .StateDelta,
            .QuotaAlert => .StateDelta,
            .GoalChanged => .StateDelta,
            .HostStatusChanged => .StateDelta,
        };
    }
}

/// Zero-copy borrowed input envelope carrying a single ACP or remote-CLI event.
pub struct AcpBridgePayload {
    pub kind: AcpBridgeEventKind = .TextDelta,
    pub thread_id: []const u8 = "",
    pub run_id: []const u8 = "",
    pub message_id: []const u8 = "",
    pub tool_call_id: []const u8 = "",
    pub tool_name: []const u8 = "",
    pub text: []const u8 = "",
    pub host_id: []const u8 = "",
    pub dialect_name: []const u8 = "",
    pub view_mode: []const u8 = "",
    pub timestamp_ms: i64 = 0,
}

// ============================================================================
// Internal RFC 8259 JSON Encoding Helpers (Pure Safe Strict-RAII)
// ============================================================================

fn appendRawBytes(out: *OwnedBytes, src: []const u8): void! {
    if (src.len > 0) {
        out.appendSlice(src) catch return AcpBridgeError.OutOfMemory;
    }
}

fn appendSingleByte(out: *OwnedBytes, b: u8): void! {
    out.appendByte(b) catch return AcpBridgeError.OutOfMemory;
}

fn hexNibbleLower(nibble: u8): u8 {
    if (nibble < 10) return '0' + nibble;
    return 'a' + (nibble - 10);
}

fn appendJsonQuoted(out: *OwnedBytes, raw: []const u8): void! {
    appendSingleByte(out, '"')?;
    let i: usize = 0;
    while (i < raw.len) : (i += 1) {
        const c = raw[i];
        switch (c) {
            '"' => appendRawBytes(out, "\\\"")?,
            '\\' => appendRawBytes(out, "\\\\")?,
            0x08 => appendRawBytes(out, "\\b")?,
            0x0C => appendRawBytes(out, "\\f")?,
            '\n' => appendRawBytes(out, "\\n")?,
            '\r' => appendRawBytes(out, "\\r")?,
            '\t' => appendRawBytes(out, "\\t")?,
            else => {
                if (c < 0x20) {
                    let esc: [6]u8 = ['\\', 'u', '0', '0', hexNibbleLower(c >> 4), hexNibbleLower(c & 0x0F)];
                    appendRawBytes(out, esc[0..])?;
                } else {
                    appendSingleByte(out, c)?;
                }
            },
        }
    }
    appendSingleByte(out, '"')?;
}

fn makeJsonQuotedStr(alloc: std.mem.Allocator, raw: []const u8): OwnedStr! {
    let buf = OwnedStr.init(alloc);
    errdefer buf.deinit();
    appendJsonQuoted(*buf, raw)?;
    return buf;
}

fn appendUsizeDecimal(out: *OwnedBytes, num: usize): void! {
    let digits: [32]u8 = undefined;
    const formatted = std.fmt.bufPrint(&digits, "{d}", .{num}) catch return AcpBridgeError.OutOfMemory;
    appendRawBytes(out, formatted)?;
}

fn addQuotedReplacePatch(
    alloc: std.mem.Allocator,
    ev: *AgUiEvent,
    path: []const u8,
    raw_text: []const u8,
): void! {
    let quoted = makeJsonQuotedStr(alloc, raw_text)?;
    defer quoted.deinit();
    ev.addPatchOp(.Replace, path, quoted.asSlice())?;
}

fn isOnlineHostStatus(status_text: []const u8): bool {
    return std.mem.eql(u8, status_text, "online") ||
        std.mem.eql(u8, status_text, "connected") ||
        std.mem.eql(u8, status_text, "running") ||
        std.mem.eql(u8, status_text, "ready");
}

fn copyCommonIds(ev: *AgUiEvent, payload: AcpBridgePayload): void! {
    if (payload.thread_id.len > 0) {
        ev.setThreadId(payload.thread_id)?;
    }
    if (payload.run_id.len > 0) {
        ev.setRunId(payload.run_id)?;
    }
    if (payload.message_id.len > 0) {
        ev.setMessageId(payload.message_id)?;
    }
    ev.setTimestampMs(payload.timestamp_ms);
}

fn copyToolIds(ev: *AgUiEvent, payload: AcpBridgePayload): void! {
    if (payload.tool_call_id.len > 0) {
        ev.setToolCallId(payload.tool_call_id)?;
    }
    if (payload.tool_name.len > 0) {
        ev.setToolName(payload.tool_name)?;
    }
}

// ============================================================================
// Public ACP -> AG-UI Bridge
// ============================================================================

/// Stateless Pure-CP bridge converting ACP / remote-CLI agent events into AG-UI
/// `AgUiEvent` structures, RFC 6902 `STATE_DELTA` patches, `STATE_SNAPSHOT` WUI
/// hydration payloads, and SSE wire frames.
pub struct AcpAgUiBridge {
    /// Translates a borrowed `AcpBridgePayload` into an owned RAII `AgUiEvent`.
    pub static fn toAgUiEvent(alloc: std.mem.Allocator, payload: AcpBridgePayload): AgUiEvent! {
        let ev = AgUiEvent.init(alloc, payload.kind.targetAgUiType());
        errdefer ev.deinit();
        copyCommonIds(*ev, payload)?;

        switch (payload.kind) {
            .RunStart => {
                if (payload.text.len > 0) {
                    ev.setDelta(payload.text)?;
                }
            },
            .RunEnd => {
                if (payload.text.len > 0) {
                    ev.setDelta(payload.text)?;
                }
            },
            .RunFailure => {
                const err_msg = if (payload.text.len > 0) payload.text else "run_failed";
                ev.setErrorMessage(err_msg)?;
            },
            .TextDelta => {
                if (payload.text.len > 0) {
                    ev.setDelta(payload.text)?;
                }
            },
            .ToolStart => {
                copyToolIds(*ev, payload)?;
            },
            .ToolArgs => {
                copyToolIds(*ev, payload)?;
                if (payload.text.len > 0) {
                    ev.setDelta(payload.text)?;
                }
            },
            .ToolEnd => {
                copyToolIds(*ev, payload)?;
            },
            .ToolResult => {
                copyToolIds(*ev, payload)?;
                if (payload.text.len > 0) {
                    ev.setDelta(payload.text)?;
                }
            },
            .ApprovalNeeded => {
                copyToolIds(*ev, payload)?;
                const prompt_text = if (payload.text.len > 0) payload.text else "Approval required";
                ev.setDelta(prompt_text)?;
                ev.addPatchOp(.Replace, "/needsYou", "true")?;
                if (payload.host_id.len > 0) {
                    addQuotedReplacePatch(alloc, *ev, "/hostId", payload.host_id)?;
                }
                if (payload.dialect_name.len > 0) {
                    addQuotedReplacePatch(alloc, *ev, "/dialect", payload.dialect_name)?;
                }
            },
            .ViewModeSwitch => {
                const mode_str = if (payload.view_mode.len > 0)
                    payload.view_mode
                else if (payload.text.len > 0)
                    payload.text
                else
                    "chat";
                addQuotedReplacePatch(alloc, *ev, "/viewMode", mode_str)?;
                if (payload.host_id.len > 0) {
                    addQuotedReplacePatch(alloc, *ev, "/hostId", payload.host_id)?;
                }
                if (payload.dialect_name.len > 0) {
                    addQuotedReplacePatch(alloc, *ev, "/dialect", payload.dialect_name)?;
                }
            },
            .QuotaAlert => {
                addQuotedReplacePatch(alloc, *ev, "/quotaAlert", payload.text)?;
                if (payload.dialect_name.len > 0) {
                    addQuotedReplacePatch(alloc, *ev, "/dialect", payload.dialect_name)?;
                }
                if (payload.host_id.len > 0) {
                    addQuotedReplacePatch(alloc, *ev, "/hostId", payload.host_id)?;
                }
            },
            .GoalChanged => {
                addQuotedReplacePatch(alloc, *ev, "/goal", payload.text)?;
                if (payload.host_id.len > 0) {
                    addQuotedReplacePatch(alloc, *ev, "/hostId", payload.host_id)?;
                }
            },
            .HostStatusChanged => {
                const status_str = if (payload.text.len > 0) payload.text else "offline";
                addQuotedReplacePatch(alloc, *ev, "/hostStatus", status_str)?;
                ev.addPatchOp(
                    .Replace,
                    "/online",
                    if (isOnlineHostStatus(status_str)) "true" else "false",
                )?;
                if (payload.host_id.len > 0) {
                    addQuotedReplacePatch(alloc, *ev, "/hostId", payload.host_id)?;
                }
                if (std.mem.eql(u8, status_str, "needs_you")) {
                    ev.addPatchOp(.Replace, "/needsYou", "true")?;
                }
            },
        }

        return ev;
    }

    /// Translates `payload` into an AG-UI event and encodes it directly to an SSE wire frame
    /// (`event: <WIRE_NAME>\ndata: {...}\n\n`).
    pub static fn encodeToAgUiSse(alloc: std.mem.Allocator, payload: AcpBridgePayload): OwnedBytes! {
        let ev = AcpAgUiBridge.toAgUiEvent(alloc, payload)?;
        defer ev.deinit();
        return encodeAgUiSseFrame(alloc, ev);
    }

    /// Builds a `STATE_SNAPSHOT` `AgUiEvent` for immediate WUI hydration when opening
    /// or reconnecting to a remote host tab.
    pub static fn buildRemoteHostSnapshotEvent(
        alloc: std.mem.Allocator,
        thread_id: []const u8,
        host_id: []const u8,
        dialect_name: []const u8,
        view_mode: []const u8,
        needs_you: bool,
        online: bool,
        pending_approvals: usize,
        ts_ms: i64,
    ): AgUiEvent! {
        const effective_mode = if (view_mode.len > 0) view_mode else "chat";
        const host_status = if (online) "online" else "offline";

        let snap = OwnedBytes.init(alloc);
        defer snap.deinit();

        appendRawBytes(*snap, "{\"hostId\":")?;
        appendJsonQuoted(*snap, host_id)?;
        appendRawBytes(*snap, ",\"dialect\":")?;
        appendJsonQuoted(*snap, dialect_name)?;
        appendRawBytes(*snap, ",\"viewMode\":")?;
        appendJsonQuoted(*snap, effective_mode)?;
        appendRawBytes(*snap, ",\"needsYou\":")?;
        appendRawBytes(*snap, if (needs_you) "true" else "false")?;
        appendRawBytes(*snap, ",\"online\":")?;
        appendRawBytes(*snap, if (online) "true" else "false")?;
        appendRawBytes(*snap, ",\"hostStatus\":")?;
        appendJsonQuoted(*snap, host_status)?;
        appendRawBytes(*snap, ",\"pendingApprovals\":")?;
        appendUsizeDecimal(*snap, pending_approvals)?;
        appendRawBytes(*snap, ",\"goal\":\"\",\"quotaAlert\":\"\"}")?;

        let ev = AgUiEvent.init(alloc, .StateSnapshot);
        errdefer ev.deinit();
        if (thread_id.len > 0) {
            ev.setThreadId(thread_id)?;
        }
        ev.setSnapshotJson(snap.asSlice())?;
        ev.setTimestampMs(ts_ms);
        return ev;
    }

    /// Emits a `STATE_SNAPSHOT` SSE wire frame for immediate WUI hydration when opening
    /// a remote host tab.
    pub static fn buildRemoteHostSnapshotSse(
        alloc: std.mem.Allocator,
        thread_id: []const u8,
        host_id: []const u8,
        dialect_name: []const u8,
        view_mode: []const u8,
        needs_you: bool,
        online: bool,
        pending_approvals: usize,
        ts_ms: i64,
    ): OwnedBytes! {
        let ev = AcpAgUiBridge.buildRemoteHostSnapshotEvent(
            alloc,
            thread_id,
            host_id,
            dialect_name,
            view_mode,
            needs_you,
            online,
            pending_approvals,
            ts_ms,
        )?;
        defer ev.deinit();
        return encodeAgUiSseFrame(alloc, ev);
    }

    /// Encodes a slice of ACP bridge payloads into concatenated AG-UI SSE frames.
    pub static fn encodeBatchToAgUiSse(
        alloc: std.mem.Allocator,
        payloads: []const AcpBridgePayload,
    ): OwnedBytes! {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();

        let i: usize = 0;
        while (i < payloads.len) : (i += 1) {
            let frame = AcpAgUiBridge.encodeToAgUiSse(alloc, payloads[i])?;
            defer frame.deinit();
            appendRawBytes(*out, frame.asSlice())?;
        }

        return out;
    }
}
