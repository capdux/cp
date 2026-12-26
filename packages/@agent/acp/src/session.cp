// Origin: _ref/orca/src/main/acp/session/ & src/main/native-chat/ (stablyai/orca MIT, absorbed 2026-12-27)
// @agent/acp/session — Pure-CP, Zero-FFI, Strict-RAII Chat <-> Terminal ACP Session State Machine.
// Preserves session identity, PTY binding, HITL approval queues, tool calls, and child sessions
// seamlessly across StructuredChat <-> RawTerminal view transitions.

const std = @import("std");
import { OwnedBytes, OwnedStr, ManagedVec } from "cap:col";
import {
    AcpError,
    AcpDialectKind,
    AcpStopReason,
    AcpContextUsage,
    AcpUsageLimit,
    appendJsonEscaped,
} from "./protocol.cp";

// ============================================================================
// 1. View Mode & Approval Status Vocabularies
// ============================================================================

pub enum AcpViewMode: u8 {
    StructuredChat = 0,
    RawTerminal = 1,

    pub fn asName(): []const u8 {
        return switch (_) {
            .StructuredChat => "structured_chat",
            .RawTerminal => "raw_terminal",
        };
    }

    pub static fn fromName(raw_name: []const u8): AcpViewMode? {
        if (std.mem.eql(u8, raw_name, "structured_chat") || std.mem.eql(u8, raw_name, "chat")) return .StructuredChat;
        if (std.mem.eql(u8, raw_name, "raw_terminal") || std.mem.eql(u8, raw_name, "terminal")) return .RawTerminal;
        return null;
    }
}

pub enum AcpApprovalStatus: u8 {
    Pending = 0,
    Approved = 1,
    Denied = 2,
    Cancelled = 3,

    pub fn asName(): []const u8 {
        return switch (_) {
            .Pending => "pending",
            .Approved => "approved",
            .Denied => "denied",
            .Cancelled => "cancelled",
        };
    }

    pub static fn fromName(raw_name: []const u8): AcpApprovalStatus? {
        if (std.mem.eql(u8, raw_name, "pending")) return .Pending;
        if (std.mem.eql(u8, raw_name, "approved")) return .Approved;
        if (std.mem.eql(u8, raw_name, "denied")) return .Denied;
        if (std.mem.eql(u8, raw_name, "cancelled")) return .Cancelled;
        return null;
    }
}

fn replaceOwnedStr(target: *OwnedStr, src: []const u8): void! {
    target.clearRetainingCapacity();
    if (src.len > 0) {
        target.appendSlice(src) catch return AcpError.OutOfMemory;
    }
}

// ============================================================================
// 2. RAII Session Sub-Records (Approvals, Tool Calls, Child Sessions)
// ============================================================================

pub struct AcpPendingApproval {
    pub request_id: OwnedStr,
    pub tool_name: OwnedStr,
    pub summary: OwnedStr,
    pub created_at_ms: i64 = 0,
    pub status: AcpApprovalStatus = .Pending,

    pub static fn init(
        alloc: std.mem.Allocator,
        request_id: []const u8,
        tool_name: []const u8,
        summary: []const u8,
        created_at_ms: i64,
    ): AcpPendingApproval! {
        let req = OwnedStr.fromSlice(alloc, request_id) catch return AcpError.OutOfMemory;
        errdefer req.deinit();
        let tool = OwnedStr.fromSlice(alloc, tool_name) catch return AcpError.OutOfMemory;
        errdefer tool.deinit();
        let sum = OwnedStr.fromSlice(alloc, summary) catch return AcpError.OutOfMemory;
        return AcpPendingApproval{
            request_id: move req,
            tool_name: move tool,
            summary: move sum,
            created_at_ms: created_at_ms,
            status: .Pending,
        };
    }

    ~init() {
        _.request_id.deinit();
        _.tool_name.deinit();
        _.summary.deinit();
    }

    pub fn deinit(*_) {
        _.~init();
    }
}

pub struct AcpActiveToolCall {
    pub call_id: OwnedStr,
    pub tool_name: OwnedStr,
    pub status: OwnedStr,
    pub exit_code: i32 = 0,
    pub has_exit_code: bool = false,
    pub is_background: bool = false,
    pub completed: bool = false,

    pub static fn init(
        alloc: std.mem.Allocator,
        call_id: []const u8,
        tool_name: []const u8,
        is_background: bool,
    ): AcpActiveToolCall! {
        let cid = OwnedStr.fromSlice(alloc, call_id) catch return AcpError.OutOfMemory;
        errdefer cid.deinit();
        let tname = OwnedStr.fromSlice(alloc, tool_name) catch return AcpError.OutOfMemory;
        errdefer tname.deinit();
        let st = OwnedStr.fromSlice(alloc, "running") catch return AcpError.OutOfMemory;
        return AcpActiveToolCall{
            call_id: move cid,
            tool_name: move tname,
            status: move st,
            exit_code: 0,
            has_exit_code: false,
            is_background: is_background,
            completed: false,
        };
    }

    ~init() {
        _.call_id.deinit();
        _.tool_name.deinit();
        _.status.deinit();
    }

    pub fn deinit(*_) {
        _.~init();
    }
}

pub struct AcpChildSession {
    pub child_id: OwnedStr,
    pub role: OwnedStr,
    pub running: bool = false,
    pub foreground: bool = false,

    pub static fn init(
        alloc: std.mem.Allocator,
        child_id: []const u8,
        role: []const u8,
        running: bool,
        foreground: bool,
    ): AcpChildSession! {
        let cid = OwnedStr.fromSlice(alloc, child_id) catch return AcpError.OutOfMemory;
        errdefer cid.deinit();
        let rl = OwnedStr.fromSlice(alloc, role) catch return AcpError.OutOfMemory;
        return AcpChildSession{
            child_id: move cid,
            role: move rl,
            running: running,
            foreground: foreground,
        };
    }

    ~init() {
        _.child_id.deinit();
        _.role.deinit();
    }

    pub fn deinit(*_) {
        _.~init();
    }
}

// ============================================================================
// 3. AcpSessionState (Chat <-> Terminal Seamless Session State Machine)
// ============================================================================

pub struct AcpSessionState {
    pub alloc: std.mem.Allocator,
    pub session_id: OwnedStr,
    pub host_id: OwnedStr,
    pub workspace_path: OwnedStr,
    pub dialect: AcpDialectKind = .Generic,
    pub view_mode: AcpViewMode = .StructuredChat,
    pub active_turn_id: OwnedStr,
    pub turn_running: bool = false,
    pub last_stop_reason: AcpStopReason? = null,
    pub needs_user_attention: bool = false,
    pub current_goal: OwnedStr,
    pub context_usage: AcpContextUsage = AcpContextUsage{},
    pub usage_limit: AcpUsageLimit = AcpUsageLimit{},
    pub approvals: ManagedVec<AcpPendingApproval>,
    pub tool_calls: ManagedVec<AcpActiveToolCall>,
    pub children: ManagedVec<AcpChildSession>,
    pub terminal_pty_id: u32 = 0,
    pub last_seq: u64 = 0,

    pub static fn init(
        alloc: std.mem.Allocator,
        session_id: []const u8,
        host_id: []const u8,
        workspace_path: []const u8,
        dialect: AcpDialectKind,
    ): AcpSessionState! {
        let sid = OwnedStr.fromSlice(alloc, session_id) catch return AcpError.OutOfMemory;
        errdefer sid.deinit();
        let hid = OwnedStr.fromSlice(alloc, host_id) catch return AcpError.OutOfMemory;
        errdefer hid.deinit();
        let wsp = OwnedStr.fromSlice(alloc, workspace_path) catch return AcpError.OutOfMemory;
        return AcpSessionState{
            alloc: alloc,
            session_id: move sid,
            host_id: move hid,
            workspace_path: move wsp,
            dialect: dialect,
            view_mode: .StructuredChat,
            active_turn_id: OwnedStr.init(alloc),
            turn_running: false,
            last_stop_reason: null,
            needs_user_attention: false,
            current_goal: OwnedStr.init(alloc),
            context_usage: AcpContextUsage{},
            usage_limit: AcpUsageLimit{},
            approvals: ManagedVec<AcpPendingApproval>.init(alloc),
            tool_calls: ManagedVec<AcpActiveToolCall>.init(alloc),
            children: ManagedVec<AcpChildSession>.init(alloc),
            terminal_pty_id: 0,
            last_seq: 0,
        };
    }

    pub fn bindTerminalPty(*_, pty_id: u32) {
        _.terminal_pty_id = pty_id;
        _.last_seq += 1;
    }

    /// Seamlessly toggles between `StructuredChat` and `RawTerminal` while preserving
    /// `session_id`, pending approvals, active tool calls, child sessions, and PTY binding.
    pub fn switchViewMode(*_, mode: AcpViewMode) {
        if (_.view_mode != mode) {
            _.view_mode = mode;
            _.last_seq += 1;
        }
    }

    pub fn startTurn(*_, turn_id: []const u8): void! {
        replaceOwnedStr(*_.active_turn_id, turn_id)?;
        _.turn_running = true;
        _.last_stop_reason = null;
        _.last_seq += 1;
    }

    pub fn finishTurn(*_, reason: AcpStopReason) {
        _.turn_running = false;
        _.last_stop_reason = reason;
        if (reason == .Cancelled) {
            let list = _.approvals.asMutSlice();
            let i: usize = 0;
            while (i < list.len) : (i += 1) {
                if (list[i].status == .Pending) {
                    list[i].status = .Cancelled;
                }
            }
            _.needs_user_attention = false;
        } else if (reason == .ApprovalPending || reason == .AuthRequired) {
            _.needs_user_attention = true;
        } else {
            _.needs_user_attention = _.pendingApprovalCount() > 0;
        }
        _.last_seq += 1;
    }

    pub fn recordToolStart(
        *_,
        call_id: []const u8,
        tool_name: []const u8,
        is_background: bool,
    ): void! {
        let list = _.tool_calls.asMutSlice();
        let i: usize = 0;
        while (i < list.len) : (i += 1) {
            if (std.mem.eql(u8, list[i].call_id.asSlice(), call_id)) {
                replaceOwnedStr(*list[i].tool_name, tool_name)?;
                replaceOwnedStr(*list[i].status, "running")?;
                list[i].is_background = is_background;
                list[i].completed = false;
                list[i].has_exit_code = false;
                list[i].exit_code = 0;
                _.last_seq += 1;
                return;
            }
        }
        _.tool_calls.reserve(1) catch return AcpError.OutOfMemory;
        let item = AcpActiveToolCall.init(_.alloc, call_id, tool_name, is_background)?;
        _.tool_calls.appendAssumeCapacity(move item);
        _.last_seq += 1;
    }

    pub fn recordToolFinish(*_, call_id: []const u8, exit_code: i32): void! {
        let list = _.tool_calls.asMutSlice();
        let i: usize = 0;
        while (i < list.len) : (i += 1) {
            if (std.mem.eql(u8, list[i].call_id.asSlice(), call_id)) {
                const status_text: []const u8 = if (exit_code == 0) "completed" else "failed";
                replaceOwnedStr(*list[i].status, status_text)?;
                list[i].exit_code = exit_code;
                list[i].has_exit_code = true;
                list[i].completed = true;
                _.last_seq += 1;
                return;
            }
        }
    }

    pub fn enqueueApproval(
        *_,
        request_id: []const u8,
        tool_name: []const u8,
        summary: []const u8,
        now_ms: i64,
    ): void! {
        let list = _.approvals.asMutSlice();
        let i: usize = 0;
        while (i < list.len) : (i += 1) {
            if (std.mem.eql(u8, list[i].request_id.asSlice(), request_id)) {
                replaceOwnedStr(*list[i].tool_name, tool_name)?;
                replaceOwnedStr(*list[i].summary, summary)?;
                list[i].created_at_ms = now_ms;
                list[i].status = .Pending;
                _.needs_user_attention = true;
                _.last_seq += 1;
                return;
            }
        }
        _.approvals.reserve(1) catch return AcpError.OutOfMemory;
        let item = AcpPendingApproval.init(_.alloc, request_id, tool_name, summary, now_ms)?;
        _.approvals.appendAssumeCapacity(move item);
        _.needs_user_attention = true;
        _.last_seq += 1;
    }

    pub fn resolveApproval(*_, request_id: []const u8, approved: bool): bool {
        let list = _.approvals.asMutSlice();
        let found = false;
        let i: usize = 0;
        while (i < list.len) : (i += 1) {
            if (std.mem.eql(u8, list[i].request_id.asSlice(), request_id) && list[i].status == .Pending) {
                list[i].status = if (approved) .Approved else .Denied;
                found = true;
                break;
            }
        }
        if (!found) return false;
        _.needs_user_attention = _.pendingApprovalCount() > 0;
        _.last_seq += 1;
        return true;
    }

    pub fn upsertChildSession(
        *_,
        child_id: []const u8,
        role: []const u8,
        running: bool,
        foreground: bool,
    ): void! {
        let list = _.children.asMutSlice();
        if (foreground) {
            let j: usize = 0;
            while (j < list.len) : (j += 1) {
                list[j].foreground = false;
            }
        }
        let i: usize = 0;
        while (i < list.len) : (i += 1) {
            if (std.mem.eql(u8, list[i].child_id.asSlice(), child_id)) {
                replaceOwnedStr(*list[i].role, role)?;
                list[i].running = running;
                list[i].foreground = foreground;
                _.last_seq += 1;
                return;
            }
        }
        _.children.reserve(1) catch return AcpError.OutOfMemory;
        let item = AcpChildSession.init(_.alloc, child_id, role, running, foreground)?;
        _.children.appendAssumeCapacity(move item);
        _.last_seq += 1;
    }

    pub fn setGoal(*_, goal: []const u8): void! {
        replaceOwnedStr(*_.current_goal, goal)?;
        _.last_seq += 1;
    }

    pub fn setContextUsage(*_, usage: AcpContextUsage) {
        _.context_usage = usage;
        _.last_seq += 1;
    }

    pub fn setUsageLimit(*_, limit: AcpUsageLimit) {
        _.usage_limit = limit;
        _.last_seq += 1;
    }

    pub fn pendingApprovalCount(): usize {
        let count: usize = 0;
        const list = _.approvals.asSlice();
        let i: usize = 0;
        while (i < list.len) : (i += 1) {
            if (list[i].status == .Pending) {
                count += 1;
            }
        }
        return count;
    }

    pub fn activeToolCount(): usize {
        let count: usize = 0;
        const list = _.tool_calls.asSlice();
        let i: usize = 0;
        while (i < list.len) : (i += 1) {
            if (!list[i].completed) {
                count += 1;
            }
        }
        return count;
    }

    pub fn serializeStatusJson(alloc: std.mem.Allocator): OwnedBytes! {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();

        out.appendSlice("{\"session_id\":") catch return AcpError.OutOfMemory;
        appendJsonEscaped(*out, _.session_id.asSlice())?;
        out.appendSlice(",\"host_id\":") catch return AcpError.OutOfMemory;
        appendJsonEscaped(*out, _.host_id.asSlice())?;
        out.appendSlice(",\"workspace_path\":") catch return AcpError.OutOfMemory;
        appendJsonEscaped(*out, _.workspace_path.asSlice())?;
        out.appendSlice(",\"dialect\":") catch return AcpError.OutOfMemory;
        appendJsonEscaped(*out, _.dialect.asName())?;
        out.appendSlice(",\"view_mode\":") catch return AcpError.OutOfMemory;
        appendJsonEscaped(*out, _.view_mode.asName())?;
        out.appendSlice(",\"active_turn_id\":") catch return AcpError.OutOfMemory;
        appendJsonEscaped(*out, _.active_turn_id.asSlice())?;
        out.appendSlice(",\"turn_running\":") catch return AcpError.OutOfMemory;
        out.appendSlice(if (_.turn_running) "true" else "false") catch return AcpError.OutOfMemory;
        out.appendSlice(",\"last_stop_reason\":") catch return AcpError.OutOfMemory;
        if (stop := _.last_stop_reason) {
            appendJsonEscaped(*out, stop.asWireName())?;
        } else {
            out.appendSlice("null") catch return AcpError.OutOfMemory;
        }
        out.appendSlice(",\"needs_user_attention\":") catch return AcpError.OutOfMemory;
        out.appendSlice(if (_.needs_user_attention) "true" else "false") catch return AcpError.OutOfMemory;
        out.appendSlice(",\"current_goal\":") catch return AcpError.OutOfMemory;
        appendJsonEscaped(*out, _.current_goal.asSlice())?;
        out.appendSlice(",\"terminal_pty_id\":") catch return AcpError.OutOfMemory;
        out.appendFmt("{d}", .{_.terminal_pty_id}) catch return AcpError.OutOfMemory;
        out.appendSlice(",\"last_seq\":") catch return AcpError.OutOfMemory;
        out.appendFmt("{d}", .{_.last_seq}) catch return AcpError.OutOfMemory;
        out.appendSlice(",\"pending_approval_count\":") catch return AcpError.OutOfMemory;
        out.appendFmt("{d}", .{_.pendingApprovalCount()}) catch return AcpError.OutOfMemory;
        out.appendSlice(",\"active_tool_count\":") catch return AcpError.OutOfMemory;
        out.appendFmt("{d}", .{_.activeToolCount()}) catch return AcpError.OutOfMemory;

        // Context usage
        out.appendSlice(",\"context_usage\":{\"input_tokens\":") catch return AcpError.OutOfMemory;
        out.appendFmt("{d}", .{_.context_usage.input_tokens}) catch return AcpError.OutOfMemory;
        out.appendSlice(",\"output_tokens\":") catch return AcpError.OutOfMemory;
        out.appendFmt("{d}", .{_.context_usage.output_tokens}) catch return AcpError.OutOfMemory;
        out.appendSlice(",\"cache_read_tokens\":") catch return AcpError.OutOfMemory;
        out.appendFmt("{d}", .{_.context_usage.cache_read_tokens}) catch return AcpError.OutOfMemory;
        out.appendSlice(",\"context_window\":") catch return AcpError.OutOfMemory;
        out.appendFmt("{d}", .{_.context_usage.context_window}) catch return AcpError.OutOfMemory;
        out.appendSlice(",\"usage_pct\":") catch return AcpError.OutOfMemory;
        out.appendFmt("{d:.2}", .{_.context_usage.usagePct()}) catch return AcpError.OutOfMemory;
        out.appendByte('}') catch return AcpError.OutOfMemory;

        // Usage limit
        out.appendSlice(",\"usage_limit\":{\"is_limited\":") catch return AcpError.OutOfMemory;
        out.appendSlice(if (_.usage_limit.is_limited) "true" else "false") catch return AcpError.OutOfMemory;
        out.appendSlice(",\"resets_at_ms\":") catch return AcpError.OutOfMemory;
        out.appendFmt("{d}", .{_.usage_limit.resets_at_ms}) catch return AcpError.OutOfMemory;
        out.appendSlice(",\"retry_after_ms\":") catch return AcpError.OutOfMemory;
        out.appendFmt("{d}", .{_.usage_limit.retry_after_ms}) catch return AcpError.OutOfMemory;
        out.appendSlice(",\"provider_failure\":") catch return AcpError.OutOfMemory;
        out.appendSlice(if (_.usage_limit.provider_failure) "true" else "false") catch return AcpError.OutOfMemory;
        out.appendByte('}') catch return AcpError.OutOfMemory;

        // Approvals array
        out.appendSlice(",\"approvals\":[") catch return AcpError.OutOfMemory;
        const app_slice = _.approvals.asSlice();
        let ai: usize = 0;
        while (ai < app_slice.len) : (ai += 1) {
            if (ai > 0) out.appendByte(',') catch return AcpError.OutOfMemory;
            out.appendSlice("{\"request_id\":") catch return AcpError.OutOfMemory;
            appendJsonEscaped(*out, app_slice[ai].request_id.asSlice())?;
            out.appendSlice(",\"tool_name\":") catch return AcpError.OutOfMemory;
            appendJsonEscaped(*out, app_slice[ai].tool_name.asSlice())?;
            out.appendSlice(",\"summary\":") catch return AcpError.OutOfMemory;
            appendJsonEscaped(*out, app_slice[ai].summary.asSlice())?;
            out.appendSlice(",\"created_at_ms\":") catch return AcpError.OutOfMemory;
            out.appendFmt("{d}", .{app_slice[ai].created_at_ms}) catch return AcpError.OutOfMemory;
            out.appendSlice(",\"status\":") catch return AcpError.OutOfMemory;
            appendJsonEscaped(*out, app_slice[ai].status.asName())?;
            out.appendByte('}') catch return AcpError.OutOfMemory;
        }
        out.appendByte(']') catch return AcpError.OutOfMemory;

        // Tool calls array
        out.appendSlice(",\"tool_calls\":[") catch return AcpError.OutOfMemory;
        const tool_slice = _.tool_calls.asSlice();
        let ti: usize = 0;
        while (ti < tool_slice.len) : (ti += 1) {
            if (ti > 0) out.appendByte(',') catch return AcpError.OutOfMemory;
            out.appendSlice("{\"call_id\":") catch return AcpError.OutOfMemory;
            appendJsonEscaped(*out, tool_slice[ti].call_id.asSlice())?;
            out.appendSlice(",\"tool_name\":") catch return AcpError.OutOfMemory;
            appendJsonEscaped(*out, tool_slice[ti].tool_name.asSlice())?;
            out.appendSlice(",\"status\":") catch return AcpError.OutOfMemory;
            appendJsonEscaped(*out, tool_slice[ti].status.asSlice())?;
            out.appendSlice(",\"exit_code\":") catch return AcpError.OutOfMemory;
            if (tool_slice[ti].has_exit_code) {
                out.appendFmt("{d}", .{tool_slice[ti].exit_code}) catch return AcpError.OutOfMemory;
            } else {
                out.appendSlice("null") catch return AcpError.OutOfMemory;
            }
            out.appendSlice(",\"is_background\":") catch return AcpError.OutOfMemory;
            out.appendSlice(if (tool_slice[ti].is_background) "true" else "false") catch return AcpError.OutOfMemory;
            out.appendSlice(",\"completed\":") catch return AcpError.OutOfMemory;
            out.appendSlice(if (tool_slice[ti].completed) "true" else "false") catch return AcpError.OutOfMemory;
            out.appendByte('}') catch return AcpError.OutOfMemory;
        }
        out.appendByte(']') catch return AcpError.OutOfMemory;

        // Child sessions array
        out.appendSlice(",\"children\":[") catch return AcpError.OutOfMemory;
        const child_slice = _.children.asSlice();
        let ci: usize = 0;
        while (ci < child_slice.len) : (ci += 1) {
            if (ci > 0) out.appendByte(',') catch return AcpError.OutOfMemory;
            out.appendSlice("{\"child_id\":") catch return AcpError.OutOfMemory;
            appendJsonEscaped(*out, child_slice[ci].child_id.asSlice())?;
            out.appendSlice(",\"role\":") catch return AcpError.OutOfMemory;
            appendJsonEscaped(*out, child_slice[ci].role.asSlice())?;
            out.appendSlice(",\"running\":") catch return AcpError.OutOfMemory;
            out.appendSlice(if (child_slice[ci].running) "true" else "false") catch return AcpError.OutOfMemory;
            out.appendSlice(",\"foreground\":") catch return AcpError.OutOfMemory;
            out.appendSlice(if (child_slice[ci].foreground) "true" else "false") catch return AcpError.OutOfMemory;
            out.appendByte('}') catch return AcpError.OutOfMemory;
        }
        out.appendSlice("]}") catch return AcpError.OutOfMemory;
        return out;
    }

    ~init() {
        let app_list = _.approvals.asMutSlice();
        let ai: usize = 0;
        while (ai < app_list.len) : (ai += 1) {
            app_list[ai].deinit();
        }
        _.approvals.deinit();

        let tool_list = _.tool_calls.asMutSlice();
        let ti: usize = 0;
        while (ti < tool_list.len) : (ti += 1) {
            tool_list[ti].deinit();
        }
        _.tool_calls.deinit();

        let child_list = _.children.asMutSlice();
        let ci: usize = 0;
        while (ci < child_list.len) : (ci += 1) {
            child_list[ci].deinit();
        }
        _.children.deinit();

        _.session_id.deinit();
        _.host_id.deinit();
        _.workspace_path.deinit();
        _.active_turn_id.deinit();
        _.current_goal.deinit();
    }

    pub fn deinit(*_) {
        _.~init();
    }
}
