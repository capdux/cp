// packages/msw/src/server.cp
// `SetupServer`, `SetupWorker`, `HandlersController`, `BoundaryScope`,
// `onUnhandledRequest`, `getResponse`, `defineNetwork` / `HttpFrame` / `WebSocketFrame`,
// and browser worker validation utilities.
// Mirrors npm/msw@3.0.10 src/node/*, src/browser/*, src/core/experimental/*,
// and src/utils/get-response.ts.
const std = @import("std");
import { OwnedBytes } from "cap:col";

import {
    eqIgnoreCase,
    trim,
    startsWith,
    rfindByte,
} from "cap:ascii";
import { bytesEq } from "cap:bin";
import {
    MswError,
    MswRequest,
    MswResponse,
    CookieStore,
    NetworkReadyState,
    UnhandledRequestStrategy,
    LifeCycleEventKind,
    LifeCycleEventPayload,
    LifeCycleEvents,
    createRequestId,
    formatMswMessage,
    appendUint,
} from "./types.cp";
import {
    ParsedUrl,
    parseUrl,
    getAbsoluteUrl,
    isCommonAssetRequest,
} from "./url_matching.cp";
import {
    isPassthroughResponse,
    isBypassRequest,
} from "./http_response.cp";
import {
    HttpHandler,
    ResponseResolutionContext,
    HandlerExecutionResult,
} from "./http_handler.cp";
import {
    GraphQLHandler,
} from "./graphql.cp";
import {
    WebSocketHandler,
} from "./ws.cp";
import {
    SseHandler,
} from "./sse.cp";

/// Discriminator tag for `AnyHandler`.
pub enum AnyHandlerKind: u8 {
    Http,
    GraphQL,
    Sse,
    WebSocket,

    pub fn asStr(): []const u8 {
        return switch (_) {
            AnyHandlerKind.Http => "http",
            AnyHandlerKind.GraphQL => "graphql",
            AnyHandlerKind.Sse => "sse",
            AnyHandlerKind.WebSocket => "websocket",
        };
    }
}

/// Polymorphic handler wrapper holding any MSW handler type (HTTP, GraphQL, SSE, WebSocket).
/// Mirrors `core/experimental/handlers-controller.ts` (`AnyHandler`).
pub struct AnyHandler {
    kind: AnyHandlerKind = AnyHandlerKind.Http,
    http_handler: HttpHandler? = null,
    graphql_handler: GraphQLHandler? = null,
    sse_handler: SseHandler? = null,
    ws_handler: WebSocketHandler? = null,

    pub static fn fromHttp(h: HttpHandler): AnyHandler {
        return AnyHandler {
            kind: AnyHandlerKind.Http,
            http_handler: h,
        };
    }

    pub static fn fromGraphQL(h: GraphQLHandler): AnyHandler {
        return AnyHandler {
            kind: AnyHandlerKind.GraphQL,
            graphql_handler: h,
        };
    }

    pub static fn fromSse(h: SseHandler): AnyHandler {
        return AnyHandler {
            kind: AnyHandlerKind.Sse,
            sse_handler: h,
        };
    }

    pub static fn fromWebSocket(h: WebSocketHandler): AnyHandler {
        return AnyHandler {
            kind: AnyHandlerKind.WebSocket,
            ws_handler: h,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (h := _.http_handler) {
            let owned = h;
            owned.deinit(alloc);
            _.http_handler = null;
        }
        if (g := _.graphql_handler) {
            let owned = g;
            owned.deinit(alloc);
            _.graphql_handler = null;
        }
        if (s := _.sse_handler) {
            let owned = s;
            owned.deinit(alloc);
            _.sse_handler = null;
        }
        if (w := _.ws_handler) {
            let owned = w;
            owned.deinit(alloc);
            _.ws_handler = null;
        }
    }

    pub fn clone(alloc: std.mem.Allocator): AnyHandler! {
        return switch (_.kind) {
            AnyHandlerKind.Http => if (h := _.http_handler) AnyHandler.fromHttp(try h.clone(alloc)) else AnyHandler {},
            AnyHandlerKind.GraphQL => if (g := _.graphql_handler) AnyHandler.fromGraphQL(try g.clone(alloc)) else AnyHandler {},
            AnyHandlerKind.Sse => if (s := _.sse_handler) AnyHandler.fromSse(try s.clone(alloc)) else AnyHandler {},
            AnyHandlerKind.WebSocket => if (w := _.ws_handler) blk: {
                let copy = try WebSocketHandler.init(alloc, w.url_pattern);
                copy.quiet = w.quiet;
                let i: usize = 0;
                while (i < w.connect_listeners.items.len) : (i += 1) {
                    try copy.onConnection(alloc, w.connect_listeners.items[i]);
                }
                let j: usize = 0;
                while (j < w.message_listeners.items.len) : (j += 1) {
                    try copy.onMessage(alloc, w.message_listeners.items[j]);
                }
                let k: usize = 0;
                while (k < w.close_listeners.items.len) : (k += 1) {
                    try copy.onClose(alloc, w.close_listeners.items[k]);
                }
                break :blk AnyHandler.fromWebSocket(copy);
            } else AnyHandler {},
        };
    }

    pub fn header(): []const u8 {
        return switch (_.kind) {
            AnyHandlerKind.Http => if (h := _.http_handler) h.info.header else "",
            AnyHandlerKind.GraphQL => if (g := _.graphql_handler) g.base.header else "",
            AnyHandlerKind.Sse => if (s := _.sse_handler) s.base.header else "",
            AnyHandlerKind.WebSocket => if (w := _.ws_handler) w.url_pattern else "",
        };
    }

    pub fn isUsed(): bool {
        return switch (_.kind) {
            AnyHandlerKind.Http => if (h := _.http_handler) h.base.is_used else false,
            AnyHandlerKind.GraphQL => if (g := _.graphql_handler) g.base.is_used else false,
            AnyHandlerKind.Sse => if (s := _.sse_handler) s.base.is_used else false,
            AnyHandlerKind.WebSocket => false,
        };
    }

    pub fn isOnce(): bool {
        return switch (_.kind) {
            AnyHandlerKind.Http => if (h := _.http_handler) h.base.once else false,
            AnyHandlerKind.GraphQL => if (g := _.graphql_handler) g.base.once else false,
            AnyHandlerKind.Sse => if (s := _.sse_handler) s.base.once else false,
            AnyHandlerKind.WebSocket => false,
        };
    }

    pub fn restore(*_) {
        switch (_.kind) {
            AnyHandlerKind.Http => {
                if (_.http_handler != null) {
                    _.http_handler.?.restore();
                }
            },
            AnyHandlerKind.GraphQL => {
                if (_.graphql_handler != null) {
                    _.graphql_handler.?.restore();
                }
            },
            AnyHandlerKind.Sse => {
                if (_.sse_handler != null) {
                    _.sse_handler.?.restore();
                }
            },
            AnyHandlerKind.WebSocket => {},
        }
    }

    /// Executes an HTTP-compatible handler (HTTP, GraphQL, or SSE) against `request`.
    pub fn runHttp(
        *_,
        alloc: std.mem.Allocator,
        request: *const MswRequest,
        request_id: []const u8,
        context: ResponseResolutionContext,
    ): HandlerExecutionResult! {
        return switch (_.kind) {
            AnyHandlerKind.Http => if (_.http_handler != null)
                try _.http_handler.?.run(alloc, request, request_id, context)
            else
                HandlerExecutionResult { matched: false },
            AnyHandlerKind.GraphQL => if (_.graphql_handler != null)
                try _.graphql_handler.?.run(alloc, request, request_id, context)
            else
                HandlerExecutionResult { matched: false },
            AnyHandlerKind.Sse => if (_.sse_handler != null)
                try _.sse_handler.?.run(alloc, request, request_id, context)
            else
                HandlerExecutionResult { matched: false },
            AnyHandlerKind.WebSocket => HandlerExecutionResult { matched: false },
        };
    }
}

/// Manages initial and runtime request handlers (`use`, `resetHandlers`, `restoreHandlers`, `listHandlers`).
/// Mirrors `core/experimental/handlers-controller.ts` (`InMemoryHandlersController`).
pub struct HandlersController {
    initial_handlers: std.ArrayListUnmanaged(AnyHandler) = .empty,
    current_handlers: std.ArrayListUnmanaged(AnyHandler) = .empty,

    pub static fn init(): HandlersController {
        return HandlersController {
            initial_handlers: .empty,
            current_handlers: .empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.initial_handlers.items.len) : (i += 1) {
            _.initial_handlers.items[i].deinit(alloc);
        }
        _.initial_handlers.deinit(alloc);

        let j: usize = 0;
        while (j < _.current_handlers.items.len) : (j += 1) {
            _.current_handlers.items[j].deinit(alloc);
        }
        _.current_handlers.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): HandlersController! {
        let out = HandlersController.init();
        errdefer out.deinit(alloc);
        let i: usize = 0;
        while (i < _.initial_handlers.items.len) : (i += 1) {
            try out.initial_handlers.append(alloc, try _.initial_handlers.items[i].clone(alloc));
        }
        let j: usize = 0;
        while (j < _.current_handlers.items.len) : (j += 1) {
            try out.current_handlers.append(alloc, try _.current_handlers.items[j].clone(alloc));
        }
        return out;
    }

    /// Registers an initial handler (both in `initial_handlers` snapshot and `current_handlers`).
    pub fn addInitial(*_, alloc: std.mem.Allocator, handler: AnyHandler): void! {
        const copy = try handler.clone(alloc);
        errdefer {
            let c = copy;
            c.deinit(alloc);
        }
        try _.initial_handlers.append(alloc, handler);
        try _.current_handlers.append(alloc, copy);
    }

    /// Prepends a runtime handler to `current_handlers` (mirrors `server.use(handler)`).
    pub fn prepend(*_, alloc: std.mem.Allocator, handler: AnyHandler): void! {
        try _.current_handlers.insert(alloc, 0, handler);
    }

    /// Prepends a slice of runtime handlers preserving their relative order at the front.
    pub fn prependSlice(*_, alloc: std.mem.Allocator, handlers: []const AnyHandler): void! {
        let idx: usize = handlers.len;
        while (idx > 0) {
            idx -= 1;
            const copy = try handlers[idx].clone(alloc);
            try _.current_handlers.insert(alloc, 0, copy);
        }
    }

    /// Resets `current_handlers` to a fresh clone of `initial_handlers` (mirrors `server.resetHandlers()`).
    pub fn reset(*_, alloc: std.mem.Allocator): void! {
        let i: usize = 0;
        while (i < _.current_handlers.items.len) : (i += 1) {
            _.current_handlers.items[i].deinit(alloc);
        }
        _.current_handlers.clearRetainingCapacity();

        let j: usize = 0;
        while (j < _.initial_handlers.items.len) : (j += 1) {
            try _.current_handlers.append(alloc, try _.initial_handlers.items[j].clone(alloc));
        }
    }

    /// Replaces `current_handlers` with `next_handlers` (mirrors `server.resetHandlers(...nextHandlers)`).
    pub fn resetWith(*_, alloc: std.mem.Allocator, next_handlers: []const AnyHandler): void! {
        let i: usize = 0;
        while (i < _.current_handlers.items.len) : (i += 1) {
            _.current_handlers.items[i].deinit(alloc);
        }
        _.current_handlers.clearRetainingCapacity();

        let j: usize = 0;
        while (j < next_handlers.len) : (j += 1) {
            try _.current_handlers.append(alloc, try next_handlers[j].clone(alloc));
        }
    }

    /// Restores all used `once` handlers in `current_handlers` (mirrors `server.restoreHandlers()`).
    pub fn restore(*_) {
        let i: usize = 0;
        while (i < _.current_handlers.items.len) : (i += 1) {
            _.current_handlers.items[i].restore();
        }
    }

    /// Returns a list of human-readable handler headers for `listHandlers()` inspection.
    pub fn listHeaders(alloc: std.mem.Allocator): ([][]u8)! {
        let out: std.ArrayListUnmanaged([]u8) = .empty;
        errdefer {
            let j: usize = 0;
            while (j < out.items.len) : (j += 1) {
                unsafe { alloc.free(out.items[j]); }
            }
            out.deinit(alloc);
        }
        let i: usize = 0;
        while (i < _.current_handlers.items.len) : (i += 1) {
            try out.append(alloc, try unsafe { alloc.dupe(u8, _.current_handlers.items[i].header()) });
        }
        return try out.toOwnedSlice(alloc);
    }

    pub fn count(): usize {
        return _.current_handlers.items.len;
    }

    pub fn initialCount(): usize {
        return _.initial_handlers.items.len;
    }
}

/// Callback type for custom `onUnhandledRequest` handling.
pub type UnhandledRequestCallbackFn = fn (
    request: *const MswRequest,
    default_message: []const u8,
): void;

/// Result of evaluating the `onUnhandledRequest` policy.
pub struct UnhandledRequestOutcome {
    should_error: bool = false,
    warning_message: []u8 = "",

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.warning_message.len > 0) unsafe { alloc.free(_.warning_message); }
        _.warning_message = "";
    }
}

/// Evaluates the MSW `onUnhandledRequest` strategy (`bypass`, `warn`, `error`, `custom`).
/// Mirrors `core/experimental/on-unhandled-frame.ts`.
pub fn evaluateUnhandledRequest(
    alloc: std.mem.Allocator,
    request: *const MswRequest,
    strategy: UnhandledRequestStrategy,
    custom_cb: UnhandledRequestCallbackFn?,
    handler_count: usize,
): UnhandledRequestOutcome! {
    if (strategy == UnhandledRequestStrategy.Bypass) {
        return UnhandledRequestOutcome { should_error: false, warning_message: "" };
    }

    // Common static assets are bypassed silently under `warn` strategy
    if (strategy == UnhandledRequestStrategy.Warn && isCommonAssetRequest(alloc, request)) {
        return UnhandledRequestOutcome { should_error: false, warning_message: "" };
    }

    const severity = if (strategy == UnhandledRequestStrategy.Error) "Error" else "Warning";
    const raw_msg = try std.fmt.allocPrint(
        alloc,
        "{s}: intercepted a request without a matching request handler:\n\n  * {s} {s}\n\nRegistered handlers: {d}",
        .{ severity, request.method, request.url, handler_count },
    );
    defer { unsafe { alloc.free(raw_msg); } }
    const formatted = try formatMswMessage(alloc, raw_msg);

    if (strategy == UnhandledRequestStrategy.Custom) {
        if (cb := custom_cb) {
            cb(request, formatted);
        }
        return UnhandledRequestOutcome {
            should_error: false,
            warning_message: formatted,
        };
    }

    return UnhandledRequestOutcome {
        should_error: strategy == UnhandledRequestStrategy.Error,
        warning_message: formatted,
    };
}

/// Configuration options for `SetupServer.listen()`.
pub struct SetupServerOptions {
    on_unhandled_request: UnhandledRequestStrategy = UnhandledRequestStrategy.Warn,
    custom_unhandled_cb: UnhandledRequestCallbackFn? = null,
    base_url: ([]const u8)? = null,
    quiet: bool = false,
}

/// Result returned by `SetupServer.handleRequest()`.
pub struct ServerHandleResult {
    request_id: []u8 = "",
    matched: bool = false,
    passthrough: bool = false,
    bypassed: bool = false,
    handler_header: []u8 = "",
    response: MswResponse? = null,
    log_entry: []u8 = "",
    warning_message: []u8 = "",

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.request_id.len > 0) unsafe { alloc.free(_.request_id); }
        if (_.handler_header.len > 0) unsafe { alloc.free(_.handler_header); }
        if (_.log_entry.len > 0) unsafe { alloc.free(_.log_entry); }
        if (_.warning_message.len > 0) unsafe { alloc.free(_.warning_message); }
        if (r := _.response) {
            let owned = r;
            owned.deinit(alloc);
            _.response = null;
        }
        _.request_id = "";
        _.handler_header = "";
        _.log_entry = "";
        _.warning_message = "";
    }
}

let g_server_request_counter: u64 = 1;

/// Node / pure-CP MSW mock server (`setupServer`).
/// Supports `listen`, `close`, `use`, `resetHandlers`, `restoreHandlers`,
/// `listHandlers`, `boundary` scopes, `events`, `CookieStore`, and WebSocket dispatch.
/// Mirrors `src/node/setup-server.ts` & `src/node/setup-server-common.ts`.
pub struct SetupServer {
    ready_state: NetworkReadyState = NetworkReadyState.Disabled,
    events: LifeCycleEvents = LifeCycleEvents.init(),
    controller: HandlersController = HandlersController.init(),
    boundary_stack: std.ArrayListUnmanaged(HandlersController) = .empty,
    cookie_store: CookieStore = CookieStore.init(),
    options: SetupServerOptions = SetupServerOptions {},
    logs: std.ArrayListUnmanaged([]u8) = .empty,
    warnings: std.ArrayListUnmanaged([]u8) = .empty,
    epoch_ms: u64 = 0,

    pub static fn init(): SetupServer {
        return SetupServer {
            ready_state: NetworkReadyState.Disabled,
            events: LifeCycleEvents.init(),
            controller: HandlersController.init(),
            boundary_stack: .empty,
            cookie_store: CookieStore.init(),
            options: SetupServerOptions {},
            logs: .empty,
            warnings: .empty,
            epoch_ms: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.events.deinit(alloc);
        _.controller.deinit(alloc);
        let b: usize = 0;
        while (b < _.boundary_stack.items.len) : (b += 1) {
            _.boundary_stack.items[b].deinit(alloc);
        }
        _.boundary_stack.deinit(alloc);
        _.cookie_store.deinit(alloc);
        _.clearLogs(alloc);
        _.logs.deinit(alloc);
        _.warnings.deinit(alloc);
    }

    pub fn isListening(): bool {
        return _.ready_state == NetworkReadyState.Enabled;
    }

    /// Starts intercepting requests with the given options (`server.listen(options)`).
    pub fn listen(*_, opts: SetupServerOptions?): void! {
        if (_.ready_state == NetworkReadyState.Enabled) {
            return error.ServerAlreadyListening;
        }
        if (o := opts) {
            _.options = o;
        }
        _.ready_state = NetworkReadyState.Enabled;
    }

    /// Stops intercepting requests (`server.close()`).
    pub fn close(*_) {
        _.ready_state = NetworkReadyState.Disabled;
    }

    /// Returns pointer to the active `HandlersController` (top boundary scope if inside `boundary`).
    fn activeController(*_): *HandlersController {
        if (_.boundary_stack.items.len > 0) {
            return &_.boundary_stack.items[_.boundary_stack.items.len - 1];
        }
        return &_.controller;
    }

    /// Registers an initial handler (used during `setupServer(...handlers)`).
    pub fn addInitialHandler(*_, alloc: std.mem.Allocator, handler: AnyHandler): void! {
        try _.activeController().addInitial(alloc, handler);
    }

    /// Prepends a runtime handler (`server.use(handler)`).
    pub fn use(*_, alloc: std.mem.Allocator, handler: AnyHandler): void! {
        try _.activeController().prepend(alloc, handler);
    }

    /// Convenience: prepends an `HttpHandler`.
    pub fn useHttp(*_, alloc: std.mem.Allocator, handler: HttpHandler): void! {
        try _.use(alloc, AnyHandler.fromHttp(handler));
    }

    /// Convenience: prepends a `GraphQLHandler`.
    pub fn useGraphQL(*_, alloc: std.mem.Allocator, handler: GraphQLHandler): void! {
        try _.use(alloc, AnyHandler.fromGraphQL(handler));
    }

    /// Convenience: prepends an `SseHandler`.
    pub fn useSse(*_, alloc: std.mem.Allocator, handler: SseHandler): void! {
        try _.use(alloc, AnyHandler.fromSse(handler));
    }

    /// Convenience: prepends a `WebSocketHandler`.
    pub fn useWebSocket(*_, alloc: std.mem.Allocator, handler: WebSocketHandler): void! {
        try _.use(alloc, AnyHandler.fromWebSocket(handler));
    }

    /// Resets runtime handlers back to the initial handlers (`server.resetHandlers()`).
    pub fn resetHandlers(*_, alloc: std.mem.Allocator): void! {
        try _.activeController().reset(alloc);
    }

    /// Replaces active handlers with `next_handlers` (`server.resetHandlers(...next)`).
    pub fn resetHandlersWith(*_, alloc: std.mem.Allocator, next_handlers: []const AnyHandler): void! {
        try _.activeController().resetWith(alloc, next_handlers);
    }

    /// Restores all used `once` handlers (`server.restoreHandlers()`).
    pub fn restoreHandlers(*_) {
        _.activeController().restore();
    }

    /// Returns all currently active handler headers (`server.listHandlers()`).
    pub fn listHandlers(*_, alloc: std.mem.Allocator): ([][]u8)! {
        return try _.activeController().listHeaders(alloc);
    }

    pub fn handlerCount(*_): usize {
        return _.activeController().count();
    }

    /// Enters an isolated handler boundary scope (`server.boundary()`).
    /// Any `use()` / `resetHandlers()` calls inside the boundary do not leak out after `popBoundary()`.
    pub fn pushBoundary(*_, alloc: std.mem.Allocator): void! {
        const snapshot = try _.activeController().clone(alloc);
        try _.boundary_stack.append(alloc, snapshot);
    }

    /// Exits the most recent boundary scope and restores the parent handler stack.
    pub fn popBoundary(*_, alloc: std.mem.Allocator): bool {
        if (_.boundary_stack.items.len == 0) return false;
        if (popped := _.boundary_stack.pop()) {
            let owned = popped;
            owned.deinit(alloc);
            return true;
        }
        return false;
    }

    pub fn boundaryDepth(): usize {
        return _.boundary_stack.items.len;
    }

    pub fn clearLogs(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.logs.items.len) : (i += 1) {
            unsafe { alloc.free(_.logs.items[i]); }
        }
        _.logs.clearRetainingCapacity();
        let j: usize = 0;
        while (j < _.warnings.items.len) : (j += 1) {
            unsafe { alloc.free(_.warnings.items[j]); }
        }
        _.warnings.clearRetainingCapacity();
    }

    /// Intercepts and processes an HTTP / GraphQL / SSE request through the full MSW lifecycle.
    pub fn handleRequest(*_, alloc: std.mem.Allocator, request: *const MswRequest): ServerHandleResult! {
        if (_.ready_state != NetworkReadyState.Enabled) {
            return error.ServerNotListening;
        }

        const req_id = try createRequestId(alloc, g_server_request_counter);
        g_server_request_counter += 1;
        errdefer { unsafe { alloc.free(req_id); } }

        // 1. Emit `request:start`
        try _.events.emit(alloc, LifeCycleEventPayload {
            kind: LifeCycleEventKind.RequestStart,
            request_id: req_id,
            method: request.method,
            url: request.url,
        });

        // 2. Check `bypass(request)` intention
        if (isBypassRequest(request)) {
            try _.events.emit(alloc, LifeCycleEventPayload {
                kind: LifeCycleEventKind.ResponseBypass,
                request_id: req_id,
                method: request.method,
                url: request.url,
            });
            try _.events.emit(alloc, LifeCycleEventPayload {
                kind: LifeCycleEventKind.RequestEnd,
                request_id: req_id,
                method: request.method,
                url: request.url,
            });
            return ServerHandleResult {
                request_id: req_id,
                matched: false,
                passthrough: false,
                bypassed: true,
            };
        }

        const ctx = ResponseResolutionContext {
            base_url: _.options.base_url,
            quiet: _.options.quiet,
            epoch_ms: _.epoch_ms,
        };

        // 3. Iterate active handlers
        const ctrl = _.activeController();
        let i: usize = 0;
        while (i < ctrl.current_handlers.items.len) : (i += 1) {
            let exec = try ctrl.current_handlers.items[i].runHttp(alloc, request, req_id, ctx);
            if (!exec.matched) {
                exec.deinit(alloc);
                continue;
            }

            // Passthrough sentinel
            if (exec.is_passthrough) {
                const hdr_copy = try unsafe { alloc.dupe(u8, exec.handler_header) };
                exec.deinit(alloc);
                try _.events.emit(alloc, LifeCycleEventPayload {
                    kind: LifeCycleEventKind.ResponseBypass,
                    request_id: req_id,
                    method: request.method,
                    url: request.url,
                });
                try _.events.emit(alloc, LifeCycleEventPayload {
                    kind: LifeCycleEventKind.RequestEnd,
                    request_id: req_id,
                    method: request.method,
                    url: request.url,
                });
                return ServerHandleResult {
                    request_id: req_id,
                    matched: true,
                    passthrough: true,
                    bypassed: false,
                    handler_header: hdr_copy,
                };
            }

            if (exec.response != null) {
                const res_status = exec.response.?.status;

                // Persist response `Set-Cookie` headers into server cookie store
                if (parsed_url := parseUrl(alloc, request.url) catch null) {
                    let pu = parsed_url;
                    defer pu.deinit(alloc);
                    const res_ref = &exec.response.?;
                    _.cookie_store.storeResponseCookies(alloc, pu.hostname, pu.pathname, res_ref) catch {};
                }

                if (exec.log_entry.len > 0) {
                    try _.logs.append(alloc, try unsafe { alloc.dupe(u8, exec.log_entry) });
                }

                try _.events.emit(alloc, LifeCycleEventPayload {
                    kind: LifeCycleEventKind.RequestMatch,
                    request_id: req_id,
                    method: request.method,
                    url: request.url,
                    status: res_status,
                });
                try _.events.emit(alloc, LifeCycleEventPayload {
                    kind: LifeCycleEventKind.ResponseMocked,
                    request_id: req_id,
                    method: request.method,
                    url: request.url,
                    status: res_status,
                });
                try _.events.emit(alloc, LifeCycleEventPayload {
                    kind: LifeCycleEventKind.RequestEnd,
                    request_id: req_id,
                    method: request.method,
                    url: request.url,
                    status: res_status,
                });

                const out_hdr = exec.handler_header;
                const out_log = exec.log_entry;
                const out_res = exec.response;
                exec.handler_header = "";
                exec.log_entry = "";
                exec.response = null;
                exec.deinit(alloc);

                return ServerHandleResult {
                    request_id: req_id,
                    matched: true,
                    passthrough: false,
                    bypassed: false,
                    handler_header: out_hdr,
                    response: out_res,
                    log_entry: out_log,
                };
            }

            // Resolver returned null (fall-through)
            exec.deinit(alloc);
        }

        // 4. Unhandled request
        try _.events.emit(alloc, LifeCycleEventPayload {
            kind: LifeCycleEventKind.RequestUnhandled,
            request_id: req_id,
            method: request.method,
            url: request.url,
        });

        let outcome = try evaluateUnhandledRequest(
            alloc,
            request,
            _.options.on_unhandled_request,
            _.options.custom_unhandled_cb,
            ctrl.count(),
        );
        errdefer outcome.deinit(alloc);

        if (outcome.warning_message.len > 0) {
            try _.warnings.append(alloc, try unsafe { alloc.dupe(u8, outcome.warning_message) });
        }

        try _.events.emit(alloc, LifeCycleEventPayload {
            kind: LifeCycleEventKind.RequestEnd,
            request_id: req_id,
            method: request.method,
            url: request.url,
        });

        if (outcome.should_error) {
            outcome.deinit(alloc);
            unsafe { alloc.free(req_id); }
            return error.UnhandledRequest;
        }

        const warn_msg = outcome.warning_message;
        outcome.warning_message = "";
        outcome.deinit(alloc);

        return ServerHandleResult {
            request_id: req_id,
            matched: false,
            passthrough: false,
            bypassed: false,
            warning_message: warn_msg,
        };
    }

    /// Dispatches an incoming WebSocket connection to the first matching `WebSocketHandler`.
    /// Returns the assigned client ID if matched, or `null`.
    pub fn handleWebSocketConnect(
        *_,
        alloc: std.mem.Allocator,
        client_url: []const u8,
        protocol: []const u8,
    ): ([]u8)?! {
        if (_.ready_state != NetworkReadyState.Enabled) {
            return error.ServerNotListening;
        }
        const ctrl = _.activeController();
        let i: usize = 0;
        while (i < ctrl.current_handlers.items.len) : (i += 1) {
            if (ctrl.current_handlers.items[i].kind == AnyHandlerKind.WebSocket) {
                if (ctrl.current_handlers.items[i].ws_handler != null) {
                    if (cid := try ctrl.current_handlers.items[i].ws_handler.?.dispatchConnect(
                        alloc,
                        client_url,
                        protocol,
                        _.options.base_url,
                    )) {
                        return cid;
                    }
                }
            }
        }
        return null;
    }
}

/// Creates a `SetupServer` pre-loaded with initial handlers (mirrors `setupServer(...handlers)`).
pub fn setupServer(alloc: std.mem.Allocator, initial_handlers: []const AnyHandler): SetupServer! {
    let server = SetupServer.init();
    errdefer server.deinit(alloc);
    let i: usize = 0;
    while (i < initial_handlers.len) : (i += 1) {
        try server.addInitialHandler(alloc, try initial_handlers[i].clone(alloc));
    }
    return server;
}

/// Standalone `getResponse(handlers, request, context)` utility mirroring `src/utils/get-response.ts`.
/// Matches `request` against `handlers` in order without requiring a running `SetupServer`.
pub fn getResponse(
    alloc: std.mem.Allocator,
    handlers: []AnyHandler,
    request: *const MswRequest,
    context: ResponseResolutionContext?,
): (MswResponse?)! {
    if (isBypassRequest(request)) {
        return null;
    }
    const ctx = context ?? ResponseResolutionContext { quiet: true };
    const req_id = try createRequestId(alloc, g_server_request_counter);
    g_server_request_counter += 1;
    defer { unsafe { alloc.free(req_id); } }

    let i: usize = 0;
    while (i < handlers.len) : (i += 1) {
        let exec = try handlers[i].runHttp(alloc, request, req_id, ctx);
        if (exec.matched) {
            if (exec.is_passthrough) {
                exec.deinit(alloc);
                return null;
            }
            if (exec.response != null) {
                const res = exec.response;
                exec.response = null;
                exec.deinit(alloc);
                return res;
            }
        }
        exec.deinit(alloc);
    }
    return null;
}

/// Configuration options for browser `SetupWorker.start()`.
/// Mirrors `src/browser/glossary.ts` (`StartOptions`).
pub struct SetupWorkerOptions {
    service_worker_url: []const u8 = "/mockServiceWorker.js",
    service_worker_scope: []const u8 = "/",
    quiet: bool = false,
    on_unhandled_request: UnhandledRequestStrategy = UnhandledRequestStrategy.Warn,
    wait_until_ready: bool = true,
    base_url: ([]const u8)? = null,
}

/// Resolves a Service Worker script URL against the current document origin/base URL.
/// Mirrors `src/browser/utils/get-absolute-worker-url.ts`.
pub fn getAbsoluteWorkerUrl(
    alloc: std.mem.Allocator,
    worker_url: []const u8,
    base_url: []const u8,
): ([]u8)! {
    return try getAbsoluteUrl(alloc, worker_url, base_url);
}

/// Validates whether `page_url` falls within the Service Worker's registration `scope_url`.
/// Mirrors `src/browser/utils/validate-worker-scope.ts`.
pub fn validateWorkerScope(
    alloc: std.mem.Allocator,
    scope_url: []const u8,
    page_url: []const u8,
): bool! {
    let parsed_scope = parseUrl(alloc, scope_url) catch return false;
    defer parsed_scope.deinit(alloc);
    let parsed_page = parseUrl(alloc, page_url) catch return false;
    defer parsed_page.deinit(alloc);

    const scope_origin = try parsed_scope.origin(alloc);
    defer { unsafe { alloc.free(scope_origin); } }
    const page_origin = try parsed_page.origin(alloc);
    defer { unsafe { alloc.free(page_origin); } }

    if (!eqIgnoreCase(scope_origin, page_origin)) return false;
    return startsWith(parsed_page.pathname, parsed_scope.pathname);
}

/// Determines whether an existing Service Worker script should be invalidated/updated
/// due to integrity checksum mismatch.
/// Mirrors `src/browser/utils/should-invalidate-worker.ts`.
pub fn shouldInvalidateWorker(
    current_integrity: ([]const u8)?,
    expected_integrity: []const u8,
): bool {
    const cur = current_integrity ?? return true;
    return !bytesEq(cur, expected_integrity);
}

/// Browser Service Worker facade (`setupWorker`).
/// Mirrors `src/browser/setup-worker.ts`.
pub struct SetupWorker {
    server: SetupServer = SetupServer.init(),
    worker_options: SetupWorkerOptions = SetupWorkerOptions {},
    worker_integrity: []u8 = "",

    pub static fn init(): SetupWorker {
        return SetupWorker {
            server: SetupServer.init(),
            worker_options: SetupWorkerOptions {},
            worker_integrity: "",
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.server.deinit(alloc);
        if (_.worker_integrity.len > 0) unsafe { alloc.free(_.worker_integrity); }
        _.worker_integrity = "";
    }

    pub fn start(*_, opts: SetupWorkerOptions?): void! {
        if (_.server.isListening()) {
            return error.WorkerAlreadyStarted;
        }
        if (o := opts) {
            _.worker_options = o;
        }
        try _.server.listen(SetupServerOptions {
            on_unhandled_request: _.worker_options.on_unhandled_request,
            base_url: _.worker_options.base_url,
            quiet: _.worker_options.quiet,
        });
    }

    pub fn stop(*_) {
        _.server.close();
    }

    pub fn isStarted(): bool {
        return _.server.isListening();
    }

    pub fn use(*_, alloc: std.mem.Allocator, handler: AnyHandler): void! {
        try _.server.use(alloc, handler);
    }

    pub fn resetHandlers(*_, alloc: std.mem.Allocator): void! {
        try _.server.resetHandlers(alloc);
    }

    pub fn restoreHandlers(*_) {
        _.server.restoreHandlers();
    }

    pub fn listHandlers(*_, alloc: std.mem.Allocator): ([][]u8)! {
        return try _.server.listHandlers(alloc);
    }

    pub fn handleRequest(*_, alloc: std.mem.Allocator, request: *const MswRequest): ServerHandleResult! {
        return try _.server.handleRequest(alloc, request);
    }
}

/// Creates a `SetupWorker` pre-loaded with initial handlers (mirrors `setupWorker(...handlers)`).
pub fn setupWorker(alloc: std.mem.Allocator, initial_handlers: []const AnyHandler): SetupWorker! {
    let worker = SetupWorker.init();
    errdefer worker.deinit(alloc);
    let i: usize = 0;
    while (i < initial_handlers.len) : (i += 1) {
        try worker.server.addInitialHandler(alloc, try initial_handlers[i].clone(alloc));
    }
    return worker;
}

/// MSW v3 unified HTTP network frame abstraction (`core/experimental/frames/http-frame.ts`).
pub struct HttpNetworkFrame {
    request_id: []u8 = "",
    request: MswRequest = MswRequest {},
    response: MswResponse? = null,
    is_handled: bool = false,
    is_bypassed: bool = false,

    pub static fn init(alloc: std.mem.Allocator, request_id: []const u8, request: *const MswRequest): HttpNetworkFrame! {
        return HttpNetworkFrame {
            request_id: try unsafe { alloc.dupe(u8, request_id) },
            request: try request.clone(alloc),
            response: null,
            is_handled: false,
            is_bypassed: false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.request_id.len > 0) unsafe { alloc.free(_.request_id); }
        _.request.deinit(alloc);
        if (r := _.response) {
            let owned = r;
            owned.deinit(alloc);
            _.response = null;
        }
        _.request_id = "";
    }

    pub fn respondWith(*_, alloc: std.mem.Allocator, res: MswResponse) {
        if (old := _.response) {
            let owned = old;
            owned.deinit(alloc);
        }
        _.response = res;
        _.is_handled = true;
    }

    pub fn markBypassed(*_) {
        _.is_bypassed = true;
    }
}

/// MSW v3 unified WebSocket network frame abstraction (`core/experimental/frames/websocket-frame.ts`).
pub struct WebSocketNetworkFrame {
    connection_id: []u8 = "",
    url: []u8 = "",
    protocol: []u8 = "",
    is_handled: bool = false,

    pub static fn init(
        alloc: std.mem.Allocator,
        connection_id: []const u8,
        url: []const u8,
        protocol: []const u8,
    ): WebSocketNetworkFrame! {
        const cid = try unsafe { alloc.dupe(u8, connection_id) };
        errdefer { unsafe { alloc.free(cid); } }
        const u = try unsafe { alloc.dupe(u8, url) };
        errdefer { unsafe { alloc.free(u); } }
        const p = if (protocol.len > 0) try unsafe { alloc.dupe(u8, protocol) } else "";
        return WebSocketNetworkFrame {
            connection_id: cid,
            url: u,
            protocol: p,
            is_handled: false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.connection_id.len > 0) unsafe { alloc.free(_.connection_id); }
        if (_.url.len > 0) unsafe { alloc.free(_.url); }
        if (_.protocol.len > 0) unsafe { alloc.free(_.protocol); }
        _.connection_id = "";
        _.url = "";
        _.protocol = "";
    }
}

/// Service Worker <-> Client channel message types mirroring `src/browser/utils/worker-channel.ts`
/// & `src/mockServiceWorker.js`.
pub enum WorkerChannelMessageType: u8 {
    MockActivate,
    MockDeactivate,
    MockingEnabled,
    ClientClosed,
    IntegrityCheckRequest,
    IntegrityCheckResponse,
    KeepaliveRequest,
    KeepaliveResponse,
    Request,
    MockResponse,
    Passthrough,
    NetworkError,

    pub fn asStr(): []const u8 {
        return switch (_) {
            WorkerChannelMessageType.MockActivate => "MOCK_ACTIVATE",
            WorkerChannelMessageType.MockDeactivate => "MOCK_DEACTIVATE",
            WorkerChannelMessageType.MockingEnabled => "MOCKING_ENABLED",
            WorkerChannelMessageType.ClientClosed => "CLIENT_CLOSED",
            WorkerChannelMessageType.IntegrityCheckRequest => "INTEGRITY_CHECK_REQUEST",
            WorkerChannelMessageType.IntegrityCheckResponse => "INTEGRITY_CHECK_RESPONSE",
            WorkerChannelMessageType.KeepaliveRequest => "KEEPALIVE_REQUEST",
            WorkerChannelMessageType.KeepaliveResponse => "KEEPALIVE_RESPONSE",
            WorkerChannelMessageType.Request => "REQUEST",
            WorkerChannelMessageType.MockResponse => "MOCK_RESPONSE",
            WorkerChannelMessageType.Passthrough => "PASSTHROUGH",
            WorkerChannelMessageType.NetworkError => "NETWORK_ERROR",
        };
    }

    pub static fn fromStr(s: []const u8): WorkerChannelMessageType? {
        if (bytesEq(s, "MOCK_ACTIVATE")) return WorkerChannelMessageType.MockActivate;
        if (bytesEq(s, "MOCK_DEACTIVATE")) return WorkerChannelMessageType.MockDeactivate;
        if (bytesEq(s, "MOCKING_ENABLED")) return WorkerChannelMessageType.MockingEnabled;
        if (bytesEq(s, "CLIENT_CLOSED")) return WorkerChannelMessageType.ClientClosed;
        if (bytesEq(s, "INTEGRITY_CHECK_REQUEST")) return WorkerChannelMessageType.IntegrityCheckRequest;
        if (bytesEq(s, "INTEGRITY_CHECK_RESPONSE")) return WorkerChannelMessageType.IntegrityCheckResponse;
        if (bytesEq(s, "KEEPALIVE_REQUEST")) return WorkerChannelMessageType.KeepaliveRequest;
        if (bytesEq(s, "KEEPALIVE_RESPONSE")) return WorkerChannelMessageType.KeepaliveResponse;
        if (bytesEq(s, "REQUEST")) return WorkerChannelMessageType.Request;
        if (bytesEq(s, "MOCK_RESPONSE")) return WorkerChannelMessageType.MockResponse;
        if (bytesEq(s, "PASSTHROUGH")) return WorkerChannelMessageType.Passthrough;
        if (bytesEq(s, "NETWORK_ERROR")) return WorkerChannelMessageType.NetworkError;
        return null;
    }
}

/// Structured Service Worker channel message envelope.
pub struct WorkerChannelMessage {
    msg_type: WorkerChannelMessageType = WorkerChannelMessageType.KeepaliveRequest,
    request_id: []u8 = "",
    payload: []u8 = "",

    pub static fn init(
        alloc: std.mem.Allocator,
        msg_type: WorkerChannelMessageType,
        request_id: []const u8,
        payload: []const u8,
    ): WorkerChannelMessage! {
        const rid = if (request_id.len > 0) try unsafe { alloc.dupe(u8, request_id) } else "";
        errdefer if (rid.len > 0) unsafe { alloc.free(rid); }
        const pay = if (payload.len > 0) try unsafe { alloc.dupe(u8, payload) } else "";
        return WorkerChannelMessage {
            msg_type: msg_type,
            request_id: rid,
            payload: pay,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.request_id.len > 0) unsafe { alloc.free(_.request_id); }
        if (_.payload.len > 0) unsafe { alloc.free(_.payload); }
        _.request_id = "";
        _.payload = "";
    }

    /// Formats the worker channel message as a JSON string.
    pub fn serializeJson(alloc: std.mem.Allocator): ([]u8)! {
        let buf = OwnedBytes.init(alloc);
        try buf.appendSlice("{\"type\":\"");
        try buf.appendSlice(_.msg_type.asStr());
        try buf.appendByte('"');
        if (_.request_id.len > 0) {
            try buf.appendSlice(",\"id\":\"");
            try buf.appendSlice(_.request_id);
            try buf.appendByte('"');
        }
        if (_.payload.len > 0) {
            try buf.appendSlice(alloc, ",\"payload\":");
            try buf.appendSlice(alloc, _.payload);
        }
        try buf.append(alloc, '}');
        return try buf.toOwnedSlice(alloc);
    }
}

/// Recorded request/response exchange for test verification and debugging.
pub struct RecordedExchange {
    request_id: []u8 = "",
    method: []u8 = "",
    url: []u8 = "",
    matched: bool = false,
    passthrough: bool = false,
    bypassed: bool = false,
    status: u16 = 0,
    handler_header: []u8 = "",

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.request_id.len > 0) unsafe { alloc.free(_.request_id); }
        if (_.method.len > 0) unsafe { alloc.free(_.method); }
        if (_.url.len > 0) unsafe { alloc.free(_.url); }
        if (_.handler_header.len > 0) unsafe { alloc.free(_.handler_header); }
        _.request_id = "";
        _.method = "";
        _.url = "";
        _.handler_header = "";
    }
}

/// Lightweight request/response recorder for inspecting traffic handled by `SetupServer`.
pub struct RequestRecorder {
    exchanges: std.ArrayListUnmanaged(RecordedExchange) = .empty,

    pub static fn init(): RequestRecorder {
        return RequestRecorder {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.clear(alloc);
        _.exchanges.deinit(alloc);
    }

    pub fn clear(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.exchanges.items.len) : (i += 1) {
            _.exchanges.items[i].deinit(alloc);
        }
        _.exchanges.clearRetainingCapacity();
    }

    pub fn record(
        *_,
        alloc: std.mem.Allocator,
        request: *const MswRequest,
        result: *const ServerHandleResult,
    ): void! {
        let ex = RecordedExchange {
            matched: result.matched,
            passthrough: result.passthrough,
            bypassed: result.bypassed,
            status: if (r := result.response) r.status else 0,
        };
        errdefer ex.deinit(alloc);
        if (result.request_id.len > 0) ex.request_id = try unsafe { alloc.dupe(u8, result.request_id) };
        if (request.method.len > 0) ex.method = try unsafe { alloc.dupe(u8, request.method) };
        if (request.url.len > 0) ex.url = try unsafe { alloc.dupe(u8, request.url) };
        if (result.handler_header.len > 0) ex.handler_header = try unsafe { alloc.dupe(u8, result.handler_header) };
        try _.exchanges.append(alloc, ex);
    }

    pub fn count(): usize {
        return _.exchanges.items.len;
    }

    pub fn countMatched(): usize {
        let n: usize = 0;
        let i: usize = 0;
        while (i < _.exchanges.items.len) : (i += 1) {
            if (_.exchanges.items[i].matched) n += 1;
        }
        return n;
    }

    pub fn countByMethod(method: []const u8): usize {
        let n: usize = 0;
        let i: usize = 0;
        while (i < _.exchanges.items.len) : (i += 1) {
            if (eqIgnoreCase(_.exchanges.items[i].method, method)) n += 1;
        }
        return n;
    }

    pub fn hasUrl(url: []const u8): bool {
        let i: usize = 0;
        while (i < _.exchanges.items.len) : (i += 1) {
            if (bytesEq(_.exchanges.items[i].url, url)) return true;
        }
        return false;
    }
}

/// MSW v3 unified `NetworkApi` wrapper around `SetupServer` mirroring `core/experimental/define-network.ts`.
pub struct NetworkApi {
    server: SetupServer = SetupServer.init(),
    recorder: RequestRecorder = RequestRecorder.init(),
    record_traffic: bool = true,

    pub static fn define(alloc: std.mem.Allocator, initial_handlers: []const AnyHandler): NetworkApi! {
        let api = NetworkApi {
            server: try setupServer(alloc, initial_handlers),
            recorder: RequestRecorder.init(),
            record_traffic: true,
        };
        return api;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.server.deinit(alloc);
        _.recorder.deinit(alloc);
    }

    pub fn configure(*_, opts: SetupServerOptions) {
        _.server.options = opts;
    }

    pub fn enable(*_): void! {
        try _.server.listen(null);
    }

    pub fn disable(*_) {
        _.server.close();
    }

    pub fn readyState(): NetworkReadyState {
        return _.server.ready_state;
    }

    pub fn use(*_, alloc: std.mem.Allocator, handler: AnyHandler): void! {
        try _.server.use(alloc, handler);
    }

    pub fn resetHandlers(*_, alloc: std.mem.Allocator): void! {
        try _.server.resetHandlers(alloc);
    }

    pub fn restoreHandlers(*_) {
        _.server.restoreHandlers();
    }

    pub fn dispatchHttpFrame(*_, alloc: std.mem.Allocator, frame: *HttpNetworkFrame): ServerHandleResult! {
        let res = try _.server.handleRequest(alloc, &frame.request);
        if (_.record_traffic) {
            try _.recorder.record(alloc, &frame.request, &res);
        }
        if (res.bypassed || res.passthrough) {
            frame.markBypassed();
        } else if (r := res.response) {
            frame.respondWith(alloc, try r.clone(alloc));
        }
        return res;
    }
}
