// @cap/tool-exec — Pure-CP guarded LLM tool execution dispatcher.
// Unifies @cap/json-schema (argument validation & LLM self-heal error formatting),
// @cap/sandbox-policy (command & workspace path guard), UTF-8-safe middle-out output capping,
// and structured ToolCallTrace telemetry.
// Zero external C/FFI deps, deterministic `~init()` / `deinit()` RAII.

const std = @import("std");
const builtin = @import("builtin");
import { ManagedVec } from "cap:col";

import {
    JsonSchemaError,
    validateJsonAgainstSchema,
} from "@cap/json-schema";

import {
    ApprovalMode,
    SandboxMode,
    PolicyAction,
    SandboxPolicy,
    checkPathAccess,
    evaluateCommand,
} from "@cap/sandbox-policy";

// ============================================================================
// Constants & Errors
// ============================================================================

pub const DEFAULT_MAX_OUTPUT_BYTES: usize = 16384;
pub const DEFAULT_SCHEMA_ERROR_MAX_CHARS: usize = 2048;

pub err ToolExecError {
    OutOfMemory,
    DuplicateToolName,
    InvalidToolSpec,
}

// ============================================================================
// Enums & String Helpers
// ============================================================================

pub enum ToolExecKind {
    ReadOnly,
    WorkspaceWrite,
    ShellCommand,
    Network,
    ExternalMcp,
}

pub enum ToolExecStatus {
    Succeeded,
    SchemaInvalid,
    ApprovalRequired,
    DeniedByPolicy,
    ToolNotFound,
    HandlerError,
}

pub fn toolExecKindToString(kind: ToolExecKind): []const u8 {
    return switch (kind) {
        ToolExecKind.ReadOnly => "read-only",
        ToolExecKind.WorkspaceWrite => "workspace-write",
        ToolExecKind.ShellCommand => "shell-command",
        ToolExecKind.Network => "network",
        ToolExecKind.ExternalMcp => "external-mcp",
    };
}

pub fn toolExecStatusToString(status: ToolExecStatus): []const u8 {
    return switch (status) {
        ToolExecStatus.Succeeded => "succeeded",
        ToolExecStatus.SchemaInvalid => "schema-invalid",
        ToolExecStatus.ApprovalRequired => "approval-required",
        ToolExecStatus.DeniedByPolicy => "denied-by-policy",
        ToolExecStatus.ToolNotFound => "tool-not-found",
        ToolExecStatus.HandlerError => "handler-error",
    };
}

// ============================================================================
// Tool Handler & Specification Types
// ============================================================================

let EMPTY_BYTES_BUF: [1]u8 = [0];

fn emptyBytes(): []u8 {
    return EMPTY_BYTES_BUF[0..0];
}

fn dupeBytes(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    return unsafe { alloc.dupe(u8, s) } catch return ToolExecError.OutOfMemory;
}

fn allocBytes(alloc: std.mem.Allocator, n: usize): ([]u8)! {
    return unsafe { alloc.alloc(u8, n) } catch return ToolExecError.OutOfMemory;
}

fn freeBytes(alloc: std.mem.Allocator, s: []u8) {
    unsafe {
        alloc.free(s);
    }
}

/// Result returned by a `ToolHandlerFn`.
/// Non-empty `output` / `error_message` slices must be allocated with the `alloc`
/// passed into the handler; the dispatcher takes ownership and frees them.
pub struct ToolHandlerResult {
    ok: bool,
    output: []u8,
    error_message: []u8,

    pub static fn okOwned(output: []u8): ToolHandlerResult {
        return ToolHandlerResult {
            ok: true,
            output: output,
            error_message: emptyBytes(),
        };
    }

    pub static fn okCopy(alloc: std.mem.Allocator, text: []const u8): ToolHandlerResult! {
        if (text.len == 0) {
            return ToolHandlerResult {
                ok: true,
                output: emptyBytes(),
                error_message: emptyBytes(),
            };
        }
        const copy = dupeBytes(alloc, text)?;
        return ToolHandlerResult {
            ok: true,
            output: copy,
            error_message: emptyBytes(),
        };
    }

    pub static fn errOwned(error_message: []u8): ToolHandlerResult {
        return ToolHandlerResult {
            ok: false,
            output: emptyBytes(),
            error_message: error_message,
        };
    }

    pub static fn errEmpty(): ToolHandlerResult {
        return ToolHandlerResult {
            ok: false,
            output: emptyBytes(),
            error_message: emptyBytes(),
        };
    }

    pub static fn errCopy(alloc: std.mem.Allocator, msg: []const u8): ToolHandlerResult! {
        if (msg.len == 0) {
            return ToolHandlerResult {
                ok: false,
                output: emptyBytes(),
                error_message: emptyBytes(),
            };
        }
        const copy = dupeBytes(alloc, msg)?;
        return ToolHandlerResult {
            ok: false,
            output: emptyBytes(),
            error_message: copy,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.output.len > 0) {
            freeBytes(alloc, _.output);
            _.output = emptyBytes();
        }
        if (_.error_message.len > 0) {
            freeBytes(alloc, _.error_message);
            _.error_message = emptyBytes();
        }
    }
}

/// Callback signature for guarded tool handlers: `(ctx, validated_args_json, alloc) -> ToolHandlerResult`.
pub type ToolHandlerFn = *const fn (usize, []const u8, std.mem.Allocator) ToolHandlerResult;

/// Public descriptor used to register a guarded tool with `ToolExecDispatcher`.
pub struct ToolExecSpec {
    name: []const u8,
    description: []const u8,
    input_schema_json: []const u8,
    kind: ToolExecKind = ToolExecKind.ReadOnly,
    max_output_bytes: usize = DEFAULT_MAX_OUTPUT_BYTES,
    handler: ToolHandlerFn,
    ctx: usize = 0,
}

/// Internal owned copy of a registered tool specification.
struct RegisteredTool {
    name: []u8,
    description: []u8,
    input_schema_json: []u8,
    kind: ToolExecKind,
    max_output_bytes: usize,
    handler: ToolHandlerFn,
    ctx: usize,

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) freeBytes(alloc, _.name);
        if (_.description.len > 0) freeBytes(alloc, _.description);
        if (_.input_schema_json.len > 0) freeBytes(alloc, _.input_schema_json);
    }
}

// ============================================================================
// Telemetry & Execution Outcome Types
// ============================================================================

/// Structured telemetry record appended for every tool dispatch attempt.
pub struct ToolCallTrace {
    tool_name: []u8,
    status: ToolExecStatus,
    timestamp_ms: i64,
    elapsed_ms: u64,
    raw_output_bytes: usize,
    output_bytes: usize,
    truncated: bool,

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.tool_name.len > 0) freeBytes(alloc, _.tool_name);
    }
}

/// Deterministic RAII outcome returned by `ToolExecDispatcher.dispatch`.
pub struct ToolExecOutcome {
    alloc: std.mem.Allocator,
    status: ToolExecStatus,
    output: []u8,
    error_message: []u8,
    raw_output_bytes: usize,
    truncated: bool,
    elapsed_ms: u64,
    active: bool = true,

    ~init() {
        if (_.active) {
            if (_.output.len > 0) {
                freeBytes(_.alloc, _.output);
                _.output = emptyBytes();
            }
            if (_.error_message.len > 0) {
                freeBytes(_.alloc, _.error_message);
                _.error_message = emptyBytes();
            }
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn isOk(): bool {
        return _.status == ToolExecStatus.Succeeded;
    }
}

// ============================================================================
// UTF-8-Safe Middle-Out Output Truncation
// ============================================================================

fn isUtf8Continuation(b: u8): bool {
    return (b & 0xC0) == 0x80;
}

/// Finds the largest index `<= budget` that does not split a UTF-8 codepoint.
fn utf8FloorBoundary(s: []const u8, budget: usize): usize {
    if (budget >= s.len) return s.len;
    let idx = budget;
    while (idx > 0 && isUtf8Continuation(s[idx])) {
        idx -= 1;
    }
    return idx;
}

/// Finds the smallest index `>= start` that lands on a UTF-8 codepoint start.
fn utf8CeilBoundary(s: []const u8, start: usize): usize {
    if (start >= s.len) return s.len;
    let idx = start;
    while (idx < s.len && isUtf8Continuation(s[idx])) {
        idx += 1;
    }
    return idx;
}

pub struct TruncatedOutput {
    bytes: []u8,
    raw_bytes: usize,
    truncated: bool,
}

/// Strictly caps `input` to at most `max_bytes` bytes using UTF-8-safe middle-out truncation.
/// When truncated and `max_bytes` can fit the marker, embeds `[truncated N bytes]` between the
/// preserved UTF-8-aligned head and tail slices. Caller owns `result.bytes` (free if `len > 0`).
pub fn truncateUtf8MiddleOut(
    alloc: std.mem.Allocator,
    input: []const u8,
    max_bytes: usize,
): TruncatedOutput! {
    if (input.len <= max_bytes) {
        if (input.len == 0) {
            return TruncatedOutput {
                bytes: emptyBytes(),
                raw_bytes: 0,
                truncated: false,
            };
        }
        const copy = dupeBytes(alloc, input)?;
        return TruncatedOutput {
            bytes: copy,
            raw_bytes: input.len,
            truncated: false,
        };
    }

    if (max_bytes == 0) {
        return TruncatedOutput {
            bytes: emptyBytes(),
            raw_bytes: input.len,
            truncated: true,
        };
    }

    // Format upper-bound marker to determine safe budget for head + tail.
    let upper_buf: [64]u8 = undefined;
    const upper_marker = std.fmt.bufPrint(&upper_buf, "[truncated {d} bytes]", .{input.len}) catch "[truncated 0 bytes]";

    if (max_bytes < upper_marker.len) {
        // Budget is too small to fit the truncation marker: return UTF-8-safe prefix <= max_bytes.
        const prefix_len = utf8FloorBoundary(input, max_bytes);
        if (prefix_len == 0) {
            return TruncatedOutput {
                bytes: emptyBytes(),
                raw_bytes: input.len,
                truncated: true,
            };
        }
        const copy = dupeBytes(alloc, input[0..prefix_len])?;
        return TruncatedOutput {
            bytes: copy,
            raw_bytes: input.len,
            truncated: true,
        };
    }

    const avail = max_bytes - upper_marker.len;
    const head_budget = (avail + 1) / 2;
    const tail_budget = avail - head_budget;

    const head_len = utf8FloorBoundary(input, head_budget);
    const raw_tail_start = input.len - tail_budget;
    let tail_start = utf8CeilBoundary(input, raw_tail_start);
    if (tail_start < head_len) {
        tail_start = head_len;
    }

    const omitted = tail_start - head_len;
    let marker_buf: [64]u8 = undefined;
    const marker = std.fmt.bufPrint(&marker_buf, "[truncated {d} bytes]", .{omitted}) catch upper_marker;

    const tail_len = input.len - tail_start;
    const total_len = head_len + marker.len + tail_len;

    const out = allocBytes(alloc, total_len)?;
    if (head_len > 0) {
        std.mem.copyForwards(u8, out[0..head_len], input[0..head_len]);
    }
    std.mem.copyForwards(u8, out[head_len .. head_len + marker.len], marker);
    if (tail_len > 0) {
        std.mem.copyForwards(u8, out[head_len + marker.len .. total_len], input[tail_start..input.len]);
    }

    return TruncatedOutput {
        bytes: out,
        raw_bytes: input.len,
        truncated: true,
    };
}

// ============================================================================
// Unified Guarded Dispatcher
// ============================================================================

fn monotonicNowMs(): u64 {
    if (builtin.os.tag == .linux) {
        let ts: std.os.linux.timespec = .{ .sec = 0, .nsec = 0 };
        * = std.os.linux.clock_gettime(.MONOTONIC, &ts);
        if (ts.sec <= 0) return 0;
        const sec_ms: u64 = @intCast(ts.sec);
        const nsec_ms: u64 = @intCast(@divTrunc(ts.nsec, 1000000));
        return sec_ms * 1000 + nsec_ms;
    }
    return 0;
}

/// Pure-CP guarded LLM tool execution dispatcher with deterministic `~init()` / `deinit()` RAII.
pub struct ToolExecDispatcher {
    alloc: std.mem.Allocator,
    policy: SandboxPolicy,
    tools: ManagedVec<RegisteredTool>,
    traces: ManagedVec<ToolCallTrace>,
    schema_error_max_chars: usize = DEFAULT_SCHEMA_ERROR_MAX_CHARS,
    active: bool = true,

    pub static fn init(
        alloc: std.mem.Allocator,
        workspace_root: []const u8,
        sandbox_mode: SandboxMode,
        approval_mode: ApprovalMode,
    ): ToolExecDispatcher! {
        return ToolExecDispatcher {
            alloc: alloc,
            policy: SandboxPolicy.init(alloc, workspace_root, sandbox_mode, approval_mode)?,
            tools: ManagedVec<RegisteredTool>.init(alloc),
            traces: ManagedVec<ToolCallTrace>.init(alloc),
            schema_error_max_chars: DEFAULT_SCHEMA_ERROR_MAX_CHARS,
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            _.policy.deinit();

            let i: usize = 0;
            while (i < _.tools.items.len) {
                _.tools.items[i].deinit(_.alloc);
                i += 1;
            }
            _.tools.deinit();

            i = 0;
            while (i < _.traces.items.len) {
                _.traces.items[i].deinit(_.alloc);
                i += 1;
            }
            _.traces.deinit();

            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn policyMut(*_): *SandboxPolicy {
        return &_.policy;
    }

    pub fn policyConst(*_): *const SandboxPolicy {
        return &_.policy;
    }

    pub fn setSchemaErrorMaxChars(*_, max_chars: usize) {
        _.schema_error_max_chars = max_chars;
    }

    pub fn toolCount(): usize {
        return _.tools.items.len;
    }

    pub fn traceCount(): usize {
        return _.traces.items.len;
    }

    pub fn traceItems(): []const ToolCallTrace {
        return _.traces.items;
    }

    pub fn clearTraces(*_) {
        let i: usize = 0;
        while (i < _.traces.items.len) {
            _.traces.items[i].deinit(_.alloc);
            i += 1;
        }
        _.traces.clearRetainingCapacity();
    }

    fn findToolIndex(name: []const u8): usize? {
        let i: usize = 0;
        while (i < _.tools.items.len) {
            if (std.mem.eql(u8, _.tools.items[i].name, name)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    pub fn hasTool(name: []const u8): bool {
        return _.findToolIndex(name) != null;
    }

    /// Registers a guarded tool specification. Tool names must be non-empty and unique.
    pub fn registerTool(*_, spec: ToolExecSpec): void! {
        if (spec.name.len == 0 || spec.input_schema_json.len == 0) {
            return ToolExecError.InvalidToolSpec;
        }
        if (_.findToolIndex(spec.name) != null) {
            return ToolExecError.DuplicateToolName;
        }

        const owned_name = dupeBytes(_.alloc, spec.name)?;
        errdefer freeBytes(_.alloc, owned_name);

        const owned_desc = if (spec.description.len > 0)
            dupeBytes(_.alloc, spec.description)?
        else
            emptyBytes();
        errdefer if (owned_desc.len > 0) freeBytes(_.alloc, owned_desc);

        const owned_schema = dupeBytes(_.alloc, spec.input_schema_json)?;
        errdefer freeBytes(_.alloc, owned_schema);

        _.tools.push(RegisteredTool {
            name: owned_name,
            description: owned_desc,
            input_schema_json: owned_schema,
            kind: spec.kind,
            max_output_bytes: spec.max_output_bytes,
            handler: spec.handler,
            ctx: spec.ctx,
        }) catch return ToolExecError.OutOfMemory;
    }

    fn recordTrace(
        *_,
        tool_name: []const u8,
        status: ToolExecStatus,
        timestamp_ms: i64,
        elapsed_ms: u64,
        raw_output_bytes: usize,
        output_bytes: usize,
        truncated: bool,
    ): void! {
        const owned_name = if (tool_name.len > 0)
            dupeBytes(_.alloc, tool_name)?
        else
            emptyBytes();
        errdefer if (owned_name.len > 0) freeBytes(_.alloc, owned_name);

        _.traces.push(ToolCallTrace {
            tool_name: owned_name,
            status: status,
            timestamp_ms: timestamp_ms,
            elapsed_ms: elapsed_ms,
            raw_output_bytes: raw_output_bytes,
            output_bytes: output_bytes,
            truncated: truncated,
        }) catch return ToolExecError.OutOfMemory;
    }

    /// Executes a guarded tool call through the 4-stage pipeline:
    ///   1. Tool lookup (`ToolNotFound` if missing)
    ///   2. `@cap/json-schema` argument validation (`SchemaInvalid` with LLM repair hints)
    ///   3. `@cap/sandbox-policy` path & shell command guard (`ApprovalRequired` / `DeniedByPolicy`)
    ///   4. Handler invocation + UTF-8-safe middle-out output capping + `ToolCallTrace` telemetry
    pub fn dispatch(
        *_,
        alloc: std.mem.Allocator,
        tool_name: []const u8,
        raw_args_json: []const u8,
        target_path_opt: ([]const u8)?,
        shell_cmd_opt: ([]const u8)?,
        now_ms: i64,
    ): ToolExecOutcome! {
        // Stage 1: Tool Lookup
        const idx_opt = _.findToolIndex(tool_name);
        if (idx_opt == null) {
            const msg = std.fmt.allocPrint(alloc, "tool not found: {s}", .{tool_name}) catch return ToolExecError.OutOfMemory;
            errdefer freeBytes(alloc, msg);
            _.recordTrace(tool_name, ToolExecStatus.ToolNotFound, now_ms, 0, 0, 0, false)?;
            return ToolExecOutcome {
                alloc: alloc,
                status: ToolExecStatus.ToolNotFound,
                output: emptyBytes(),
                error_message: msg,
                raw_output_bytes: 0,
                truncated: false,
                elapsed_ms: 0,
                active: true,
            };
        }
        const tool_idx = idx_opt.?;
        const spec = &_.tools.items[tool_idx];

        // Stage 2: @cap/json-schema Argument Validation
        let report = validateJsonAgainstSchema(alloc, spec.input_schema_json, raw_args_json) catch |e| {
            if (e == JsonSchemaError.OutOfMemory) {
                return ToolExecError.OutOfMemory;
            }
            const err_text: []const u8 = if (e == JsonSchemaError.InvalidInstanceJson)
                "Invalid JSON arguments: ensure tool arguments are well-formed JSON matching the input schema."
            else if (e == JsonSchemaError.MaxDepthExceeded)
                "Invalid JSON arguments: maximum nesting depth exceeded."
            else
                "Invalid tool input schema JSON.";
            const msg = dupeBytes(alloc, err_text)?;
            errdefer freeBytes(alloc, msg);
            _.recordTrace(spec.name, ToolExecStatus.SchemaInvalid, now_ms, 0, 0, 0, false)?;
            return ToolExecOutcome {
                alloc: alloc,
                status: ToolExecStatus.SchemaInvalid,
                output: emptyBytes(),
                error_message: msg,
                raw_output_bytes: 0,
                truncated: false,
                elapsed_ms: 0,
                active: true,
            };
        };
        defer report.deinit();

        if (!report.isValid()) {
            const repair_hints = report.formatErrorsForLlm(alloc, _.schema_error_max_chars) catch return ToolExecError.OutOfMemory;
            errdefer if (repair_hints.len > 0) freeBytes(alloc, repair_hints);
            _.recordTrace(spec.name, ToolExecStatus.SchemaInvalid, now_ms, 0, 0, 0, false)?;
            return ToolExecOutcome {
                alloc: alloc,
                status: ToolExecStatus.SchemaInvalid,
                output: emptyBytes(),
                error_message: repair_hints,
                raw_output_bytes: 0,
                truncated: false,
                elapsed_ms: 0,
                active: true,
            };
        }

        // Stage 3: @cap/sandbox-policy Path & Shell Command Guard
        if (target_path := target_path_opt) {
            const is_write = spec.kind == ToolExecKind.WorkspaceWrite || spec.kind == ToolExecKind.ShellCommand;
            const path_dec = checkPathAccess(&_.policy, target_path, is_write);
            if (path_dec.action != PolicyAction.Allow) {
                const status = if (path_dec.action == PolicyAction.RequireApproval)
                    ToolExecStatus.ApprovalRequired
                else
                    ToolExecStatus.DeniedByPolicy;
                const msg = dupeBytes(alloc, path_dec.reason)?;
                errdefer freeBytes(alloc, msg);
                _.recordTrace(spec.name, status, now_ms, 0, 0, 0, false)?;
                return ToolExecOutcome {
                    alloc: alloc,
                    status: status,
                    output: emptyBytes(),
                    error_message: msg,
                    raw_output_bytes: 0,
                    truncated: false,
                    elapsed_ms: 0,
                    active: true,
                };
            }
        }

        if (shell_cmd := shell_cmd_opt) {
            const cmd_dec = evaluateCommand(&_.policy, shell_cmd);
            if (cmd_dec.action != PolicyAction.Allow) {
                const status = if (cmd_dec.action == PolicyAction.RequireApproval)
                    ToolExecStatus.ApprovalRequired
                else
                    ToolExecStatus.DeniedByPolicy;
                const msg = dupeBytes(alloc, cmd_dec.reason)?;
                errdefer freeBytes(alloc, msg);
                _.recordTrace(spec.name, status, now_ms, 0, 0, 0, false)?;
                return ToolExecOutcome {
                    alloc: alloc,
                    status: status,
                    output: emptyBytes(),
                    error_message: msg,
                    raw_output_bytes: 0,
                    truncated: false,
                    elapsed_ms: 0,
                    active: true,
                };
            }
        }

        if (spec.kind == ToolExecKind.Network && !_.policy.allow_network) {
            if (_.policy.sandbox_mode != SandboxMode.DangerFullAccess) {
                const status = if (_.policy.sandbox_mode == SandboxMode.ReadOnly || _.policy.approval_mode == ApprovalMode.Never)
                    ToolExecStatus.DeniedByPolicy
                else
                    ToolExecStatus.ApprovalRequired;
                const msg = dupeBytes(alloc, "network tool execution is disabled by sandbox policy")?;
                errdefer freeBytes(alloc, msg);
                _.recordTrace(spec.name, status, now_ms, 0, 0, 0, false)?;
                return ToolExecOutcome {
                    alloc: alloc,
                    status: status,
                    output: emptyBytes(),
                    error_message: msg,
                    raw_output_bytes: 0,
                    truncated: false,
                    elapsed_ms: 0,
                    active: true,
                };
            }
        }

        // Stage 4: Execute Handler, Cap Output & Record Telemetry
        const start_ms = monotonicNowMs();
        let handler_res = spec.handler(spec.ctx, raw_args_json, alloc);
        defer handler_res.deinit(alloc);
        const end_ms = monotonicNowMs();
        const elapsed_ms: u64 = if (end_ms >= start_ms) (end_ms - start_ms) else 0;

        if (!handler_res.ok) {
            const raw_err_len = handler_res.error_message.len;
            const capped_err = truncateUtf8MiddleOut(alloc, handler_res.error_message, spec.max_output_bytes)?;
            errdefer if (capped_err.bytes.len > 0) freeBytes(alloc, capped_err.bytes);

            _.recordTrace(
                spec.name,
                ToolExecStatus.HandlerError,
                now_ms,
                elapsed_ms,
                raw_err_len,
                capped_err.bytes.len,
                capped_err.truncated,
            )?;

            return ToolExecOutcome {
                alloc: alloc,
                status: ToolExecStatus.HandlerError,
                output: emptyBytes(),
                error_message: capped_err.bytes,
                raw_output_bytes: raw_err_len,
                truncated: capped_err.truncated,
                elapsed_ms: elapsed_ms,
                active: true,
            };
        }

        const raw_out_len = handler_res.output.len;
        const capped = truncateUtf8MiddleOut(alloc, handler_res.output, spec.max_output_bytes)?;
        errdefer if (capped.bytes.len > 0) freeBytes(alloc, capped.bytes);

        _.recordTrace(
            spec.name,
            ToolExecStatus.Succeeded,
            now_ms,
            elapsed_ms,
            raw_out_len,
            capped.bytes.len,
            capped.truncated,
        )?;

        return ToolExecOutcome {
            alloc: alloc,
            status: ToolExecStatus.Succeeded,
            output: capped.bytes,
            error_message: emptyBytes(),
            raw_output_bytes: raw_out_len,
            truncated: capped.truncated,
            elapsed_ms: elapsed_ms,
            active: true,
        };
    }
}
