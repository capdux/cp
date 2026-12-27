// Origin: https://github.com/a2ui-project/a2ui (Apache-2.0, commit dcc9f18) — python/a2ui_core/src/a2ui/core/rpc & processing
// Pure-CP Strict-RAII implementation of A2UI v1.0 bidirectional RPC coordination (`RpcHandler`),
// standard v1.0 wire JSON builders (`callRendererFunction`, `callAgentFunction`,
// `rendererFunctionResponse`, `agentFunctionResponse`, `error`), and user action lifecycle
// dispatching & audit logging (`ActionDispatcher`, `ActionAuditLog`).

import std from "std";
import { OwnedBytes, OwnedStr, ManagedVec, ManagedStringMap } from "cap:col";

pub const A2UI_V1_VERSION: []const u8 = "1.0";
pub const DEFAULT_RPC_TIMEOUT_MS: i64 = 30000;

pub const ERR_INVALID_FUNCTION_CALL: []const u8 = "INVALID_FUNCTION_CALL";
pub const ERR_EXECUTION_ERROR: []const u8 = "EXECUTION_ERROR";
pub const ERR_EXPRESSION_ERROR: []const u8 = "EXPRESSION_ERROR";
pub const ERR_TIMEOUT: []const u8 = "TIMEOUT";
pub const ERR_CANCELLED: []const u8 = "CANCELLED";
pub const ERR_DISPOSED: []const u8 = "DISPOSED";
pub const ERR_DUPLICATE: []const u8 = "DUPLICATE";
pub const ERR_NO_LISTENER: []const u8 = "NO_LISTENER";
pub const ERR_RESERVED_FUNCTION_BLOCKED: []const u8 = "RESERVED_FUNCTION_BLOCKED";
pub const ERR_VALIDATION_FAILED: []const u8 = "VALIDATION_FAILED";
pub const ERR_UNALLOWED_PARENT: []const u8 = "UNALLOWED_PARENT";
pub const ERR_UNALLOWED_CHILD: []const u8 = "UNALLOWED_CHILD";
pub const ERR_INVALID_ACTION: []const u8 = "INVALID_ACTION";

pub err RpcError {
    OutOfMemory,
    ReservedFunctionBlocked,
    EmptyCatalogId,
    EmptyFunctionCallId,
    EmptyFunctionName,
    EmptySurfaceId,
    EmptyActionName,
    EmptySourceComponentId,
    EmptyTimestamp,
    EmptyErrorCode,
    DuplicateFunctionCallId,
    DuplicateActionId,
    CallNotFound,
    ActionNotFound,
    CallAlreadySettled,
    ActionAlreadySettled,
    HandlerDisposed,
    InvalidErrorConstraint,
    InvalidCallerBoundary,
    UserActivationRequired,
}

/// Direction of a v1.0 bidirectional RPC invocation.
pub enum RpcDirection {
    AgentToRenderer,
    RendererToAgent,

    fn wireCallKey(): []const u8 {
        if (_ == .AgentToRenderer) return "callRendererFunction";
        return "callAgentFunction";
    }

    fn wireResponseKey(): []const u8 {
        if (_ == .AgentToRenderer) return "rendererFunctionResponse";
        return "agentFunctionResponse";
    }

    fn label(): []const u8 {
        if (_ == .AgentToRenderer) return "agent_to_renderer";
        return "renderer_to_agent";
    }
}

/// Lifecycle status of a tracked RPC call.
pub enum RpcCallStatus {
    Pending,
    Resolved,
    Errored,
    Cancelled,
    TimedOut,

    fn isPending(): bool {
        return _ == .Pending;
    }

    fn isSettled(): bool {
        return _ != .Pending;
    }

    fn label(): []const u8 {
        if (_ == .Pending) return "pending";
        if (_ == .Resolved) return "resolved";
        if (_ == .Errored) return "errored";
        if (_ == .Cancelled) return "cancelled";
        return "timed_out";
    }
}

/// Permission boundary declared on a catalog function (`allowedCallers`).
pub enum AllowedCallers {
    RendererOnly,
    AgentOnly,
    RendererOrAgent,

    fn allowsAgentCall(): bool {
        return _ == .AgentOnly || _ == .RendererOrAgent;
    }

    fn allowsRendererCall(): bool {
        return _ == .RendererOnly || _ == .RendererOrAgent;
    }

    static fn fromSlice(raw: []const u8): AllowedCallers? {
        if (std.mem.eql(u8, raw, "rendererOnly")) return .RendererOnly;
        if (std.mem.eql(u8, raw, "agentOnly")) return .AgentOnly;
        if (std.mem.eql(u8, raw, "rendererOrAgent")) return .RendererOrAgent;
        return null;
    }
}

/// Lifecycle status of a dispatched user action in `ActionAuditLog`.
pub enum ActionAuditStatus {
    Dispatched,
    Acknowledged,
    Responded,
    Failed,
    Cancelled,

    fn isTerminal(): bool {
        return _ == .Responded || _ == .Failed || _ == .Cancelled;
    }

    fn label(): []const u8 {
        if (_ == .Dispatched) return "dispatched";
        if (_ == .Acknowledged) return "acknowledged";
        if (_ == .Responded) return "responded";
        if (_ == .Failed) return "failed";
        return "cancelled";
    }
}

/// Returns true if `function_name` is a reserved `@`-prefixed system function (e.g., `@index`).
pub fn isReservedSystemFunction(function_name: []const u8): bool {
    return function_name.len > 0 && function_name[0] == '@';
}

/// Returns true if `code` is one of the v1.0 ValidationFailed error codes.
pub fn isValidationErrorCode(code: []const u8): bool {
    return std.mem.eql(u8, code, ERR_VALIDATION_FAILED) ||
        std.mem.eql(u8, code, ERR_UNALLOWED_PARENT) ||
        std.mem.eql(u8, code, ERR_UNALLOWED_CHILD);
}

fn trimAscii(raw: []const u8): []const u8 {
    let start: usize = 0;
    while (start < raw.len) : (start += 1) {
        const c = raw[start];
        if (c != ' ' && c != '\t' && c != '\r' && c != '\n') break;
    }
    let end: usize = raw.len;
    while (end > start) {
        const c = raw[end - 1];
        if (c != ' ' && c != '\t' && c != '\r' && c != '\n') break;
        end -= 1;
    }
    return raw[start..end];
}

fn normalizeJsonObjectOrEmpty(raw: []const u8): []const u8 {
    const trimmed = trimAscii(raw);
    if (trimmed.len == 0) return "{}";
    return trimmed;
}

fn normalizeJsonValueOrNull(raw: []const u8): []const u8 {
    const trimmed = trimAscii(raw);
    if (trimmed.len == 0) return "null";
    return trimmed;
}

fn hexDigitLower(nibble: u8): u8 {
    const v = nibble & 0x0f;
    if (v < 10) return '0' + v;
    return 'a' + (v - 10);
}

fn appendJsonString(out: *OwnedStr, raw: []const u8): RpcError!void {
    out.appendByte('"') catch return RpcError.OutOfMemory;
    let i: usize = 0;
    while (i < raw.len) : (i += 1) {
        const b = raw[i];
        if (b == '"') {
            out.appendSlice("\\\"") catch return RpcError.OutOfMemory;
        } else if (b == '\\') {
            out.appendSlice("\\\\") catch return RpcError.OutOfMemory;
        } else if (b == 0x08) {
            out.appendSlice("\\b") catch return RpcError.OutOfMemory;
        } else if (b == 0x0c) {
            out.appendSlice("\\f") catch return RpcError.OutOfMemory;
        } else if (b == '\n') {
            out.appendSlice("\\n") catch return RpcError.OutOfMemory;
        } else if (b == '\r') {
            out.appendSlice("\\r") catch return RpcError.OutOfMemory;
        } else if (b == '\t') {
            out.appendSlice("\\t") catch return RpcError.OutOfMemory;
        } else if (b < 0x20) {
            out.appendSlice("\\u00") catch return RpcError.OutOfMemory;
            out.appendByte(hexDigitLower((b >> 4) & 0x0f)) catch return RpcError.OutOfMemory;
            out.appendByte(hexDigitLower(b & 0x0f)) catch return RpcError.OutOfMemory;
        } else {
            out.appendByte(b) catch return RpcError.OutOfMemory;
        }
    }
    out.appendByte('"') catch return RpcError.OutOfMemory;
}

fn replaceOwnedStr(target: *OwnedStr, src: []const u8): RpcError!void {
    target.clearRetainingCapacity();
    if (src.len > 0) {
        target.appendSlice(src) catch return RpcError.OutOfMemory;
    }
}

/// Validates caller permission & activation boundaries for a v1.0 RPC call.
pub fn validateRpcPermission(
    direction: RpcDirection,
    function_name: []const u8,
    allowed_callers: AllowedCallers,
    requires_user_activation: bool,
    is_user_activated: bool,
): RpcError!void {
    if (function_name.len == 0) return RpcError.EmptyFunctionName;
    if (isReservedSystemFunction(function_name)) return RpcError.ReservedFunctionBlocked;
    if (direction == .AgentToRenderer) {
        if (!allowed_callers.allowsAgentCall()) return RpcError.InvalidCallerBoundary;
    } else {
        if (!allowed_callers.allowsRendererCall()) return RpcError.InvalidCallerBoundary;
    }
    if (requires_user_activation && !is_user_activated) {
        return RpcError.UserActivationRequired;
    }
}

/// Full record of a tracked bidirectional RPC invocation.
pub struct RpcCallRecord {
    pub function_call_id: OwnedStr,
    pub surface_id: OwnedStr,
    pub catalog_id: OwnedStr,
    pub function_name: OwnedStr,
    pub args_json: OwnedStr,
    pub direction: RpcDirection = .RendererToAgent,
    pub created_ms: i64 = 0,
    pub timeout_ms: i64 = DEFAULT_RPC_TIMEOUT_MS,
    pub status: RpcCallStatus = .Pending,
    pub result_json: OwnedStr,
    pub error_code: OwnedStr,
    pub error_message: OwnedStr,
    active: bool = false,

    pub static fn init(
        alloc: std.mem.Allocator,
        function_call_id: []const u8,
        surface_id: []const u8,
        catalog_id: []const u8,
        function_name: []const u8,
        args_json: []const u8,
        direction: RpcDirection,
        created_ms: i64,
        timeout_ms: i64,
    ): RpcError!RpcCallRecord {
        let owned_call_id = OwnedStr.fromSlice(alloc, function_call_id) catch return RpcError.OutOfMemory;
        errdefer owned_call_id.deinit();

        let owned_surface = OwnedStr.fromSlice(alloc, surface_id) catch return RpcError.OutOfMemory;
        errdefer owned_surface.deinit();

        let owned_catalog = OwnedStr.fromSlice(alloc, catalog_id) catch return RpcError.OutOfMemory;
        errdefer owned_catalog.deinit();

        let owned_fn = OwnedStr.fromSlice(alloc, function_name) catch return RpcError.OutOfMemory;
        errdefer owned_fn.deinit();

        let owned_args = OwnedStr.fromSlice(alloc, normalizeJsonObjectOrEmpty(args_json)) catch return RpcError.OutOfMemory;
        errdefer owned_args.deinit();

        let owned_result = OwnedStr.init(alloc);
        errdefer owned_result.deinit();

        let owned_err_code = OwnedStr.init(alloc);
        errdefer owned_err_code.deinit();

        let owned_err_msg = OwnedStr.init(alloc);
        errdefer owned_err_msg.deinit();

        return RpcCallRecord {
            function_call_id: move owned_call_id,
            surface_id: move owned_surface,
            catalog_id: move owned_catalog,
            function_name: move owned_fn,
            args_json: move owned_args,
            direction: direction,
            created_ms: created_ms,
            timeout_ms: timeout_ms,
            status: .Pending,
            result_json: move owned_result,
            error_code: move owned_err_code,
            error_message: move owned_err_msg,
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            _.function_call_id.deinit();
            _.surface_id.deinit();
            _.catalog_id.deinit();
            _.function_name.deinit();
            _.args_json.deinit();
            _.result_json.deinit();
            _.error_code.deinit();
            _.error_message.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn callIdSlice(): []const u8 {
        return _.function_call_id.asSlice();
    }

    pub fn surfaceIdSlice(): []const u8 {
        return _.surface_id.asSlice();
    }

    pub fn catalogIdSlice(): []const u8 {
        return _.catalog_id.asSlice();
    }

    pub fn functionNameSlice(): []const u8 {
        return _.function_name.asSlice();
    }

    pub fn argsJsonSlice(): []const u8 {
        return _.args_json.asSlice();
    }

    pub fn resultJsonSlice(): []const u8 {
        return _.result_json.asSlice();
    }

    pub fn errorCodeSlice(): []const u8 {
        return _.error_code.asSlice();
    }

    pub fn errorMessageSlice(): []const u8 {
        return _.error_message.asSlice();
    }

    pub fn isPending(): bool {
        return _.status == .Pending;
    }

    pub fn isExpiredAt(now_ms: i64): bool {
        if (_.status != .Pending) return false;
        if (_.timeout_ms <= 0) return false;
        return now_ms - _.created_ms >= _.timeout_ms;
    }
}

/// v1.0 bidirectional RPC coordinator managing correlation IDs, permission boundaries,
/// settlement lifecycle, surface-scoped cancellation, timeout sweeping, and disposal.
pub struct RpcHandler {
    alloc: std.mem.Allocator,
    calls: ManagedVec<RpcCallRecord>,
    index_by_id: ManagedStringMap<usize>,
    default_timeout_ms: i64 = DEFAULT_RPC_TIMEOUT_MS,
    disposed: bool = false,
    pending_count: usize = 0,
    active: bool = false,

    pub static fn init(alloc: std.mem.Allocator, default_timeout_ms: i64): RpcHandler {
        const eff_timeout: i64 = if (default_timeout_ms > 0) default_timeout_ms else DEFAULT_RPC_TIMEOUT_MS;
        return RpcHandler {
            alloc: alloc,
            calls: ManagedVec<RpcCallRecord>.init(alloc),
            index_by_id: ManagedStringMap<usize>.init(alloc),
            default_timeout_ms: eff_timeout,
            disposed: false,
            pending_count: 0,
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.calls.items.len) : (i += 1) {
                let rec = *_.calls.items[i];
                rec.deinit();
            }
            _.calls.deinit();
            _.index_by_id.deinit();
            _.pending_count = 0;
            _.disposed = true;
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn isDisposed(): bool {
        return _.disposed;
    }

    pub fn pendingCount(): usize {
        return _.pending_count;
    }

    pub fn totalCount(): usize {
        return _.calls.items.len;
    }

    pub fn defaultTimeoutMs(): i64 {
        return _.default_timeout_ms;
    }

    /// Starts tracking a new v1.0 RPC invocation.
    /// Hard boundary checks:
    /// - Blocks reserved `@`-prefixed system functions (e.g. `@index`) with `ReservedFunctionBlocked`.
    /// - Requires non-empty `catalog_id`, non-empty unique `function_call_id`, and non-empty `function_name`.
    /// - Requires non-empty `surface_id` for `RendererToAgent` (`callAgentFunction`).
    pub fn startCall(
        *_,
        function_call_id: []const u8,
        surface_id: []const u8,
        catalog_id: []const u8,
        function_name: []const u8,
        args_json: []const u8,
        direction: RpcDirection,
        created_ms: i64,
        timeout_ms: i64,
    ): RpcError!void {
        if (_.disposed) return RpcError.HandlerDisposed;
        if (function_call_id.len == 0) return RpcError.EmptyFunctionCallId;
        if (function_name.len == 0) return RpcError.EmptyFunctionName;
        if (isReservedSystemFunction(function_name)) return RpcError.ReservedFunctionBlocked;
        if (catalog_id.len == 0) return RpcError.EmptyCatalogId;
        if (direction == .RendererToAgent && surface_id.len == 0) return RpcError.EmptySurfaceId;
        if (_.index_by_id.contains(function_call_id)) return RpcError.DuplicateFunctionCallId;

        const eff_timeout: i64 = if (timeout_ms > 0) timeout_ms else _.default_timeout_ms;
        let rec = RpcCallRecord.init(
            _.alloc,
            function_call_id,
            surface_id,
            catalog_id,
            function_name,
            args_json,
            direction,
            created_ms,
            eff_timeout,
        )?;
        errdefer rec.deinit();

        const idx = _.calls.items.len;
        _.calls.push(move rec) catch return RpcError.OutOfMemory;
        _.index_by_id.put(function_call_id, idx) catch {
            if (popped := _.calls.pop()) {
                let mut_popped = popped;
                mut_popped.deinit();
            }
            return RpcError.OutOfMemory;
        };
        _.pending_count += 1;
    }

    /// Resolves a pending RPC call with a JSON result value (empty defaults to `null`).
    pub fn completeCall(*_, function_call_id: []const u8, result_json: []const u8): RpcError!void {
        const idx = _.index_by_id.get(function_call_id) orelse return RpcError.CallNotFound;
        let rec = *_.calls.items[idx];
        if (rec.status != .Pending) return RpcError.CallAlreadySettled;

        replaceOwnedStr(*rec.result_json, normalizeJsonValueOrNull(result_json))?;
        rec.status = .Resolved;
        if (_.pending_count > 0) _.pending_count -= 1;
    }

    /// Marks a pending RPC call as errored with a structured error code and message.
    pub fn failCall(
        *_,
        function_call_id: []const u8,
        error_code: []const u8,
        error_message: []const u8,
    ): RpcError!void {
        const idx = _.index_by_id.get(function_call_id) orelse return RpcError.CallNotFound;
        let rec = *_.calls.items[idx];
        if (rec.status != .Pending) return RpcError.CallAlreadySettled;

        const eff_code = if (error_code.len > 0) error_code else ERR_EXECUTION_ERROR;
        replaceOwnedStr(*rec.error_code, eff_code)?;
        replaceOwnedStr(*rec.error_message, error_message)?;
        rec.status = .Errored;
        if (_.pending_count > 0) _.pending_count -= 1;
    }

    /// Cancels a single pending RPC call.
    pub fn cancelCall(*_, function_call_id: []const u8, reason: []const u8): RpcError!void {
        const idx = _.index_by_id.get(function_call_id) orelse return RpcError.CallNotFound;
        let rec = *_.calls.items[idx];
        if (rec.status != .Pending) return RpcError.CallAlreadySettled;

        const eff_reason = if (reason.len > 0) reason else "RPC call cancelled";
        replaceOwnedStr(*rec.error_code, ERR_CANCELLED)?;
        replaceOwnedStr(*rec.error_message, eff_reason)?;
        rec.status = .Cancelled;
        if (_.pending_count > 0) _.pending_count -= 1;
    }

    /// Cancels all pending RPC calls associated with `surface_id` (e.g., on `deleteSurface`).
    pub fn cancelSurfaceCalls(*_, surface_id: []const u8, reason: []const u8): RpcError!usize {
        const eff_reason = if (reason.len > 0) reason else "Surface cancelled";
        let cancelled: usize = 0;
        let i: usize = 0;
        while (i < _.calls.items.len) : (i += 1) {
            let rec = *_.calls.items[i];
            if (rec.status == .Pending && std.mem.eql(u8, rec.surface_id.asSlice(), surface_id)) {
                replaceOwnedStr(*rec.error_code, ERR_CANCELLED)?;
                replaceOwnedStr(*rec.error_message, eff_reason)?;
                rec.status = .Cancelled;
                if (_.pending_count > 0) _.pending_count -= 1;
                cancelled += 1;
            }
        }
        return cancelled;
    }

    /// Sweeps all pending calls whose deadline (`created_ms + timeout_ms <= now_ms`) has elapsed.
    pub fn sweepTimeouts(*_, now_ms: i64): RpcError!usize {
        let timed_out: usize = 0;
        let i: usize = 0;
        while (i < _.calls.items.len) : (i += 1) {
            let rec = *_.calls.items[i];
            if (rec.isExpiredAt(now_ms)) {
                replaceOwnedStr(*rec.error_code, ERR_TIMEOUT)?;
                replaceOwnedStr(*rec.error_message, "RPC call timed out")?;
                rec.status = .TimedOut;
                if (_.pending_count > 0) _.pending_count -= 1;
                timed_out += 1;
            }
        }
        return timed_out;
    }

    /// Correlates an inbound response; silently ignores unknown or already-settled call IDs
    /// (conforming to `agentFunctionResponse` late/unknown response rules).
    /// Returns true if a pending call was settled, false if ignored.
    pub fn settleInboundResponse(
        *_,
        function_call_id: []const u8,
        is_error: bool,
        value_json: []const u8,
        error_code: []const u8,
        error_message: []const u8,
    ): RpcError!bool {
        const idx = _.index_by_id.get(function_call_id) orelse return false;
        let rec = *_.calls.items[idx];
        if (rec.status != .Pending) return false;
        if (is_error) {
            _.failCall(function_call_id, error_code, error_message)?;
        } else {
            _.completeCall(function_call_id, value_json)?;
        }
        return true;
    }

    /// Disposes the handler: cancels all in-flight calls and blocks any future `startCall`.
    pub fn dispose(*_, reason: []const u8): RpcError!usize {
        const eff_reason = if (reason.len > 0) reason else "RpcHandler disposed";
        _.disposed = true;
        let cancelled: usize = 0;
        let i: usize = 0;
        while (i < _.calls.items.len) : (i += 1) {
            let rec = *_.calls.items[i];
            if (rec.status == .Pending) {
                replaceOwnedStr(*rec.error_code, ERR_CANCELLED)?;
                replaceOwnedStr(*rec.error_message, eff_reason)?;
                rec.status = .Cancelled;
                if (_.pending_count > 0) _.pending_count -= 1;
                cancelled += 1;
            }
        }
        return cancelled;
    }

    /// Looks up a call record by `function_call_id` (read-only pointer into internal storage).
    pub fn getCall(*_, function_call_id: []const u8): (&RpcCallRecord)? {
        if (idx := _.index_by_id.get(function_call_id)) {
            return &_.calls.items[idx];
        }
        return null;
    }

    /// Returns the call record at index `idx` for iteration/inspection.
    pub fn getCallAt(*_, idx: usize): (&RpcCallRecord)? {
        if (idx >= _.calls.items.len) return null;
        return &_.calls.items[idx];
    }
}

/// Builds a v1.0 `callRendererFunction` wire envelope JSON.
/// `surface_id` is optional (omitted when empty); `catalog_id`, `function_call_id`,
/// and non-`@` `function_name` are mandatory.
pub fn buildCallRendererFunctionJson(
    alloc: std.mem.Allocator,
    function_call_id: []const u8,
    surface_id: []const u8,
    catalog_id: []const u8,
    function_name: []const u8,
    args_json: []const u8,
): RpcError!OwnedStr {
    if (function_call_id.len == 0) return RpcError.EmptyFunctionCallId;
    if (function_name.len == 0) return RpcError.EmptyFunctionName;
    if (isReservedSystemFunction(function_name)) return RpcError.ReservedFunctionBlocked;
    if (catalog_id.len == 0) return RpcError.EmptyCatalogId;

    let out = OwnedStr.init(alloc);
    errdefer out.deinit();

    out.appendSlice("{\"version\":\"1.0\",\"callRendererFunction\":{\"functionCallId\":") catch return RpcError.OutOfMemory;
    appendJsonString(*out, function_call_id)?;
    if (surface_id.len > 0) {
        out.appendSlice(",\"surfaceId\":") catch return RpcError.OutOfMemory;
        appendJsonString(*out, surface_id)?;
    }
    out.appendSlice(",\"callFunction\":{\"@call\":") catch return RpcError.OutOfMemory;
    appendJsonString(*out, function_name)?;
    out.appendSlice(",\"catalogId\":") catch return RpcError.OutOfMemory;
    appendJsonString(*out, catalog_id)?;
    out.appendSlice(",\"args\":") catch return RpcError.OutOfMemory;
    out.appendSlice(normalizeJsonObjectOrEmpty(args_json)) catch return RpcError.OutOfMemory;
    out.appendSlice("}}}") catch return RpcError.OutOfMemory;

    return out;
}

/// Builds a v1.0 `callAgentFunction` wire envelope JSON.
/// Enforces hard v1.0 rules: `surface_id`, `function_call_id`, `catalog_id`, and `function_name`
/// must be non-empty, and `@`-prefixed system functions are blocked (`ReservedFunctionBlocked`).
pub fn buildCallAgentFunctionJson(
    alloc: std.mem.Allocator,
    surface_id: []const u8,
    function_call_id: []const u8,
    catalog_id: []const u8,
    function_name: []const u8,
    args_json: []const u8,
): RpcError!OwnedStr {
    if (surface_id.len == 0) return RpcError.EmptySurfaceId;
    if (function_call_id.len == 0) return RpcError.EmptyFunctionCallId;
    if (function_name.len == 0) return RpcError.EmptyFunctionName;
    if (isReservedSystemFunction(function_name)) return RpcError.ReservedFunctionBlocked;
    if (catalog_id.len == 0) return RpcError.EmptyCatalogId;

    let out = OwnedStr.init(alloc);
    errdefer out.deinit();

    out.appendSlice("{\"version\":\"1.0\",\"callAgentFunction\":{\"surfaceId\":") catch return RpcError.OutOfMemory;
    appendJsonString(*out, surface_id)?;
    out.appendSlice(",\"functionCallId\":") catch return RpcError.OutOfMemory;
    appendJsonString(*out, function_call_id)?;
    out.appendSlice(",\"callFunction\":{\"@call\":") catch return RpcError.OutOfMemory;
    appendJsonString(*out, function_name)?;
    out.appendSlice(",\"catalogId\":") catch return RpcError.OutOfMemory;
    appendJsonString(*out, catalog_id)?;
    out.appendSlice(",\"args\":") catch return RpcError.OutOfMemory;
    out.appendSlice(normalizeJsonObjectOrEmpty(args_json)) catch return RpcError.OutOfMemory;
    out.appendSlice("}}}") catch return RpcError.OutOfMemory;

    return out;
}

/// Builds a v1.0 `rendererFunctionResponse` (when `direction == .AgentToRenderer`) or
/// `agentFunctionResponse` (when `direction == .RendererToAgent`) wire envelope JSON.
/// Enforces `FunctionResponse` `oneOf`: emits `error` when `error_code` is non-empty,
/// otherwise emits `value` (defaulting to `null` when `value_json` is empty).
pub fn buildFunctionResponseJson(
    alloc: std.mem.Allocator,
    direction: RpcDirection,
    function_call_id: []const u8,
    value_json: []const u8,
    error_code: []const u8,
    error_message: []const u8,
): RpcError!OwnedStr {
    if (function_call_id.len == 0) return RpcError.EmptyFunctionCallId;

    let out = OwnedStr.init(alloc);
    errdefer out.deinit();

    out.appendSlice("{\"version\":\"1.0\",\"") catch return RpcError.OutOfMemory;
    out.appendSlice(direction.wireResponseKey()) catch return RpcError.OutOfMemory;
    out.appendSlice("\":{\"functionCallId\":") catch return RpcError.OutOfMemory;
    appendJsonString(*out, function_call_id)?;

    if (error_code.len > 0) {
        out.appendSlice(",\"error\":{\"code\":") catch return RpcError.OutOfMemory;
        appendJsonString(*out, error_code)?;
        out.appendSlice(",\"message\":") catch return RpcError.OutOfMemory;
        appendJsonString(*out, error_message)?;
        out.appendSlice("}}}") catch return RpcError.OutOfMemory;
    } else {
        out.appendSlice(",\"value\":") catch return RpcError.OutOfMemory;
        out.appendSlice(normalizeJsonValueOrNull(value_json)) catch return RpcError.OutOfMemory;
        out.appendSlice("}}") catch return RpcError.OutOfMemory;
    }

    return out;
}

/// Builds a v1.0 renderer `error` wire envelope JSON, strictly enforcing the `oneOf` schema:
/// 1. `ValidationFailed` (`VALIDATION_FAILED` / `UNALLOWED_PARENT` / `UNALLOWED_CHILD`):
///    - Requires `path` non-empty and `function_call_id` empty; emits `code`, `surfaceId`, `path`, `message`.
/// 2. `GenericError` (all other non-empty error codes):
///    - Enforces `surfaceId` XOR `functionCallId` (strictly mutually exclusive, exactly one non-empty).
pub fn buildErrorJson(
    alloc: std.mem.Allocator,
    code: []const u8,
    message: []const u8,
    surface_id: []const u8,
    function_call_id: []const u8,
    path: []const u8,
): RpcError!OwnedStr {
    if (code.len == 0) return RpcError.EmptyErrorCode;

    let out = OwnedStr.init(alloc);
    errdefer out.deinit();

    if (isValidationErrorCode(code)) {
        if (function_call_id.len > 0) return RpcError.InvalidErrorConstraint;
        if (path.len == 0) return RpcError.InvalidErrorConstraint;

        out.appendSlice("{\"version\":\"1.0\",\"error\":{\"code\":") catch return RpcError.OutOfMemory;
        appendJsonString(*out, code)?;
        out.appendSlice(",\"surfaceId\":") catch return RpcError.OutOfMemory;
        appendJsonString(*out, surface_id)?;
        out.appendSlice(",\"path\":") catch return RpcError.OutOfMemory;
        appendJsonString(*out, path)?;
        out.appendSlice(",\"message\":") catch return RpcError.OutOfMemory;
        appendJsonString(*out, message)?;
        out.appendSlice("}}") catch return RpcError.OutOfMemory;
        return out;
    }

    const has_surface = surface_id.len > 0;
    const has_call_id = function_call_id.len > 0;
    if (has_surface == has_call_id) {
        return RpcError.InvalidErrorConstraint;
    }

    out.appendSlice("{\"version\":\"1.0\",\"error\":{\"code\":") catch return RpcError.OutOfMemory;
    appendJsonString(*out, code)?;
    if (has_surface) {
        out.appendSlice(",\"surfaceId\":") catch return RpcError.OutOfMemory;
        appendJsonString(*out, surface_id)?;
    } else {
        out.appendSlice(",\"functionCallId\":") catch return RpcError.OutOfMemory;
        appendJsonString(*out, function_call_id)?;
    }
    out.appendSlice(",\"message\":") catch return RpcError.OutOfMemory;
    appendJsonString(*out, message)?;
    out.appendSlice("}}") catch return RpcError.OutOfMemory;
    return out;
}

/// Builds a v1.0 user `action` wire envelope JSON (`renderer_to_agent.json#/properties/action`).
/// `catalog_id` and `user_message` are optional and omitted when empty.
pub fn buildUserActionJson(
    alloc: std.mem.Allocator,
    surface_id: []const u8,
    source_component_id: []const u8,
    action_name: []const u8,
    resolved_context_json: []const u8,
    timestamp_iso: []const u8,
    catalog_id: []const u8,
    user_message: []const u8,
): RpcError!OwnedStr {
    if (surface_id.len == 0) return RpcError.EmptySurfaceId;
    if (source_component_id.len == 0) return RpcError.EmptySourceComponentId;
    if (action_name.len == 0) return RpcError.EmptyActionName;
    if (timestamp_iso.len == 0) return RpcError.EmptyTimestamp;

    let out = OwnedStr.init(alloc);
    errdefer out.deinit();

    out.appendSlice("{\"version\":\"1.0\",\"action\":{\"name\":") catch return RpcError.OutOfMemory;
    appendJsonString(*out, action_name)?;
    out.appendSlice(",\"surfaceId\":") catch return RpcError.OutOfMemory;
    appendJsonString(*out, surface_id)?;
    out.appendSlice(",\"sourceComponentId\":") catch return RpcError.OutOfMemory;
    appendJsonString(*out, source_component_id)?;
    if (catalog_id.len > 0) {
        out.appendSlice(",\"catalogId\":") catch return RpcError.OutOfMemory;
        appendJsonString(*out, catalog_id)?;
    }
    if (user_message.len > 0) {
        out.appendSlice(",\"userMessage\":") catch return RpcError.OutOfMemory;
        appendJsonString(*out, user_message)?;
    }
    out.appendSlice(",\"timestamp\":") catch return RpcError.OutOfMemory;
    appendJsonString(*out, timestamp_iso)?;
    out.appendSlice(",\"context\":") catch return RpcError.OutOfMemory;
    out.appendSlice(normalizeJsonObjectOrEmpty(resolved_context_json)) catch return RpcError.OutOfMemory;
    out.appendSlice("}}") catch return RpcError.OutOfMemory;

    return out;
}

/// Single audited user action entry recording outbound payload and response correlation state.
pub struct ActionAuditEntry {
    pub action_id: OwnedStr,
    pub surface_id: OwnedStr,
    pub source_component_id: OwnedStr,
    pub action_name: OwnedStr,
    pub catalog_id: OwnedStr,
    pub user_message: OwnedStr,
    pub context_json: OwnedStr,
    pub wire_json: OwnedStr,
    pub timestamp_iso: OwnedStr,
    pub dispatched_ms: i64 = 0,
    pub completed_ms: i64 = 0,
    pub status: ActionAuditStatus = .Dispatched,
    pub response_summary: OwnedStr,
    pub error_code: OwnedStr,
    active: bool = false,

    pub static fn init(
        alloc: std.mem.Allocator,
        action_id: []const u8,
        surface_id: []const u8,
        source_component_id: []const u8,
        action_name: []const u8,
        catalog_id: []const u8,
        user_message: []const u8,
        context_json: []const u8,
        wire_json: []const u8,
        timestamp_iso: []const u8,
        dispatched_ms: i64,
    ): RpcError!ActionAuditEntry {
        let owned_aid = OwnedStr.fromSlice(alloc, action_id) catch return RpcError.OutOfMemory;
        errdefer owned_aid.deinit();

        let owned_sid = OwnedStr.fromSlice(alloc, surface_id) catch return RpcError.OutOfMemory;
        errdefer owned_sid.deinit();

        let owned_cid = OwnedStr.fromSlice(alloc, source_component_id) catch return RpcError.OutOfMemory;
        errdefer owned_cid.deinit();

        let owned_name = OwnedStr.fromSlice(alloc, action_name) catch return RpcError.OutOfMemory;
        errdefer owned_name.deinit();

        let owned_cat = OwnedStr.fromSlice(alloc, catalog_id) catch return RpcError.OutOfMemory;
        errdefer owned_cat.deinit();

        let owned_msg = OwnedStr.fromSlice(alloc, user_message) catch return RpcError.OutOfMemory;
        errdefer owned_msg.deinit();

        let owned_ctx = OwnedStr.fromSlice(alloc, normalizeJsonObjectOrEmpty(context_json)) catch return RpcError.OutOfMemory;
        errdefer owned_ctx.deinit();

        let owned_wire = OwnedStr.fromSlice(alloc, wire_json) catch return RpcError.OutOfMemory;
        errdefer owned_wire.deinit();

        let owned_ts = OwnedStr.fromSlice(alloc, timestamp_iso) catch return RpcError.OutOfMemory;
        errdefer owned_ts.deinit();

        let owned_resp = OwnedStr.init(alloc);
        errdefer owned_resp.deinit();

        let owned_err = OwnedStr.init(alloc);
        errdefer owned_err.deinit();

        return ActionAuditEntry {
            action_id: move owned_aid,
            surface_id: move owned_sid,
            source_component_id: move owned_cid,
            action_name: move owned_name,
            catalog_id: move owned_cat,
            user_message: move owned_msg,
            context_json: move owned_ctx,
            wire_json: move owned_wire,
            timestamp_iso: move owned_ts,
            dispatched_ms: dispatched_ms,
            completed_ms: 0,
            status: .Dispatched,
            response_summary: move owned_resp,
            error_code: move owned_err,
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            _.action_id.deinit();
            _.surface_id.deinit();
            _.source_component_id.deinit();
            _.action_name.deinit();
            _.catalog_id.deinit();
            _.user_message.deinit();
            _.context_json.deinit();
            _.wire_json.deinit();
            _.timestamp_iso.deinit();
            _.response_summary.deinit();
            _.error_code.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn actionIdSlice(): []const u8 {
        return _.action_id.asSlice();
    }

    pub fn surfaceIdSlice(): []const u8 {
        return _.surface_id.asSlice();
    }

    pub fn sourceComponentIdSlice(): []const u8 {
        return _.source_component_id.asSlice();
    }

    pub fn actionNameSlice(): []const u8 {
        return _.action_name.asSlice();
    }

    pub fn wireJsonSlice(): []const u8 {
        return _.wire_json.asSlice();
    }

    pub fn responseSummarySlice(): []const u8 {
        return _.response_summary.asSlice();
    }

    pub fn errorCodeSlice(): []const u8 {
        return _.error_code.asSlice();
    }
}

/// Replayable audit log tracking dispatched user actions and their correlated response status.
pub struct ActionAuditLog {
    alloc: std.mem.Allocator,
    entries: ManagedVec<ActionAuditEntry>,
    index_by_id: ManagedStringMap<usize>,
    pending_count: usize = 0,
    active: bool = false,

    pub static fn init(alloc: std.mem.Allocator): ActionAuditLog {
        return ActionAuditLog {
            alloc: alloc,
            entries: ManagedVec<ActionAuditEntry>.init(alloc),
            index_by_id: ManagedStringMap<usize>.init(alloc),
            pending_count: 0,
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.entries.items.len) : (i += 1) {
                let entry = *_.entries.items[i];
                entry.deinit();
            }
            _.entries.deinit();
            _.index_by_id.deinit();
            _.pending_count = 0;
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn count(): usize {
        return _.entries.items.len;
    }

    pub fn pendingCount(): usize {
        return _.pending_count;
    }

    pub fn recordDispatch(
        *_,
        action_id: []const u8,
        surface_id: []const u8,
        source_component_id: []const u8,
        action_name: []const u8,
        catalog_id: []const u8,
        user_message: []const u8,
        context_json: []const u8,
        wire_json: []const u8,
        timestamp_iso: []const u8,
        dispatched_ms: i64,
    ): RpcError!void {
        if (action_id.len == 0) return RpcError.EmptyActionName;
        if (_.index_by_id.contains(action_id)) return RpcError.DuplicateActionId;

        let entry = ActionAuditEntry.init(
            _.alloc,
            action_id,
            surface_id,
            source_component_id,
            action_name,
            catalog_id,
            user_message,
            context_json,
            wire_json,
            timestamp_iso,
            dispatched_ms,
        )?;
        errdefer entry.deinit();

        const idx = _.entries.items.len;
        _.entries.push(move entry) catch return RpcError.OutOfMemory;
        _.index_by_id.put(action_id, idx) catch {
            if (popped := _.entries.pop()) {
                let mut_popped = popped;
                mut_popped.deinit();
            }
            return RpcError.OutOfMemory;
        };
        _.pending_count += 1;
    }

    pub fn markAcknowledged(*_, action_id: []const u8): RpcError!void {
        const idx = _.index_by_id.get(action_id) orelse return RpcError.ActionNotFound;
        let entry = *_.entries.items[idx];
        if (entry.status.isTerminal()) return RpcError.ActionAlreadySettled;
        entry.status = .Acknowledged;
    }

    pub fn markResponded(
        *_,
        action_id: []const u8,
        response_summary: []const u8,
        completed_ms: i64,
    ): RpcError!void {
        const idx = _.index_by_id.get(action_id) orelse return RpcError.ActionNotFound;
        let entry = *_.entries.items[idx];
        if (entry.status.isTerminal()) return RpcError.ActionAlreadySettled;
        replaceOwnedStr(*entry.response_summary, response_summary)?;
        entry.completed_ms = completed_ms;
        entry.status = .Responded;
        if (_.pending_count > 0) _.pending_count -= 1;
    }

    pub fn markFailed(
        *_,
        action_id: []const u8,
        error_code: []const u8,
        error_message: []const u8,
        completed_ms: i64,
    ): RpcError!void {
        const idx = _.index_by_id.get(action_id) orelse return RpcError.ActionNotFound;
        let entry = *_.entries.items[idx];
        if (entry.status.isTerminal()) return RpcError.ActionAlreadySettled;
        const eff_code = if (error_code.len > 0) error_code else ERR_INVALID_ACTION;
        replaceOwnedStr(*entry.error_code, eff_code)?;
        replaceOwnedStr(*entry.response_summary, error_message)?;
        entry.completed_ms = completed_ms;
        entry.status = .Failed;
        if (_.pending_count > 0) _.pending_count -= 1;
    }

    pub fn cancelSurfaceActions(*_, surface_id: []const u8, completed_ms: i64): RpcError!usize {
        let cancelled: usize = 0;
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            let entry = *_.entries.items[i];
            if (!entry.status.isTerminal() && std.mem.eql(u8, entry.surface_id.asSlice(), surface_id)) {
                replaceOwnedStr(*entry.error_code, ERR_CANCELLED)?;
                entry.completed_ms = completed_ms;
                entry.status = .Cancelled;
                if (_.pending_count > 0) _.pending_count -= 1;
                cancelled += 1;
            }
        }
        return cancelled;
    }

    pub fn getEntry(*_, action_id: []const u8): (&ActionAuditEntry)? {
        if (idx := _.index_by_id.get(action_id)) {
            return &_.entries.items[idx];
        }
        return null;
    }

    pub fn getEntryAt(*_, idx: usize): (&ActionAuditEntry)? {
        if (idx >= _.entries.items.len) return null;
        return &_.entries.items[idx];
    }

    pub fn countBySurface(surface_id: []const u8): usize {
        let matched: usize = 0;
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.entries.items[i].surface_id.asSlice(), surface_id)) {
                matched += 1;
            }
        }
        return matched;
    }

    /// Exports the full action audit log as a JSON array for replay or inspection.
    pub fn exportJson(out_alloc: std.mem.Allocator): RpcError!OwnedStr {
        let out = OwnedStr.init(out_alloc);
        errdefer out.deinit();

        out.appendByte('[') catch return RpcError.OutOfMemory;
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (i > 0) out.appendByte(',') catch return RpcError.OutOfMemory;
            const e = &_.entries.items[i];
            out.appendSlice("{\"actionId\":") catch return RpcError.OutOfMemory;
            appendJsonString(*out, e.action_id.asSlice())?;
            out.appendSlice(",\"surfaceId\":") catch return RpcError.OutOfMemory;
            appendJsonString(*out, e.surface_id.asSlice())?;
            out.appendSlice(",\"sourceComponentId\":") catch return RpcError.OutOfMemory;
            appendJsonString(*out, e.source_component_id.asSlice())?;
            out.appendSlice(",\"name\":") catch return RpcError.OutOfMemory;
            appendJsonString(*out, e.action_name.asSlice())?;
            out.appendSlice(",\"status\":") catch return RpcError.OutOfMemory;
            appendJsonString(*out, e.status.label())?;
            out.appendSlice(",\"timestamp\":") catch return RpcError.OutOfMemory;
            appendJsonString(*out, e.timestamp_iso.asSlice())?;
            if (e.error_code.length() > 0) {
                out.appendSlice(",\"errorCode\":") catch return RpcError.OutOfMemory;
                appendJsonString(*out, e.error_code.asSlice())?;
            }
            if (e.response_summary.length() > 0) {
                out.appendSlice(",\"responseSummary\":") catch return RpcError.OutOfMemory;
                appendJsonString(*out, e.response_summary.asSlice())?;
            }
            out.appendByte('}') catch return RpcError.OutOfMemory;
        }
        out.appendByte(']') catch return RpcError.OutOfMemory;
        return out;
    }
}

/// High-level user action dispatcher combining v1.0 wire payload construction
/// with `ActionAuditLog` lifecycle correlation and replay.
pub struct ActionDispatcher {
    alloc: std.mem.Allocator,
    audit: ActionAuditLog,
    next_seq: u64 = 1,
    active: bool = false,

    pub static fn init(alloc: std.mem.Allocator): ActionDispatcher {
        return ActionDispatcher {
            alloc: alloc,
            audit: ActionAuditLog.init(alloc),
            next_seq: 1,
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            _.audit.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    /// Constructs a v1.0 user action wire JSON payload and records it in the audit log.
    /// If `action_id` is empty, generates a deterministic sequential ID (`act-1`, `act-2`, ...).
    pub fn dispatch(
        *_,
        action_id: []const u8,
        surface_id: []const u8,
        source_component_id: []const u8,
        action_name: []const u8,
        resolved_context_json: []const u8,
        timestamp_iso: []const u8,
        catalog_id: []const u8,
        user_message: []const u8,
        dispatched_ms: i64,
    ): RpcError!OwnedStr {
        let wire = buildUserActionJson(
            _.alloc,
            surface_id,
            source_component_id,
            action_name,
            resolved_context_json,
            timestamp_iso,
            catalog_id,
            user_message,
        )?;
        errdefer wire.deinit();

        let generated_id = OwnedStr.init(_.alloc);
        defer generated_id.deinit();

        let eff_id: []const u8 = action_id;
        if (eff_id.len == 0) {
            generated_id.appendFmt("act-{d}", .{_.next_seq}) catch return RpcError.OutOfMemory;
            _.next_seq += 1;
            eff_id = generated_id.asSlice();
        }

        _.audit.recordDispatch(
            eff_id,
            surface_id,
            source_component_id,
            action_name,
            catalog_id,
            user_message,
            resolved_context_json,
            wire.asSlice(),
            timestamp_iso,
            dispatched_ms,
        )?;

        return wire;
    }

    pub fn acknowledgeAction(*_, action_id: []const u8): RpcError!void {
        _.audit.markAcknowledged(action_id)?;
    }

    pub fn completeAction(
        *_,
        action_id: []const u8,
        response_summary: []const u8,
        completed_ms: i64,
    ): RpcError!void {
        _.audit.markResponded(action_id, response_summary, completed_ms)?;
    }

    pub fn failAction(
        *_,
        action_id: []const u8,
        error_code: []const u8,
        error_message: []const u8,
        completed_ms: i64,
    ): RpcError!void {
        _.audit.markFailed(action_id, error_code, error_message, completed_ms)?;
    }

    pub fn cancelSurfaceActions(*_, surface_id: []const u8, completed_ms: i64): RpcError!usize {
        return _.audit.cancelSurfaceActions(surface_id, completed_ms);
    }

    pub fn getEntry(*_, action_id: []const u8): (&ActionAuditEntry)? {
        return _.audit.getEntry(action_id);
    }

    pub fn totalDispatched(): usize {
        return _.audit.count();
    }

    pub fn pendingCount(): usize {
        return _.audit.pendingCount();
    }

    pub fn exportAuditJson(out_alloc: std.mem.Allocator): RpcError!OwnedStr {
        return _.audit.exportJson(out_alloc);
    }
}
