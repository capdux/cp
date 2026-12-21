const std = @import("std");
import {
    SrvxError,
    RuntimeKind,
    runtimeName,
    ServerRequest,
    ServerResponse,
    ServerRequestTLS,
    ServerHandlerFn,
    ErrorHandlerFn,
    TlsOptions,
} from "./types.cp";
import { resolveCertOrKey } from "./utils.cp";

pub type MiddlewareNextFn = *const fn (
    allocator: std.mem.Allocator,
    req: *ServerRequest,
    ctx: *const anyopaque,
): anyerror!ServerResponse;

pub type MiddlewareFn = *const fn (
    allocator: std.mem.Allocator,
    req: *ServerRequest,
    next: MiddlewareNextFn,
    next_ctx: *const anyopaque,
): anyerror!ServerResponse;

const ChainStep = struct {
    middlewares: []const MiddlewareFn,
    index: usize,
    terminal: ServerHandlerFn,
};

fn invokeChainStep(
    allocator: std.mem.Allocator,
    req: *ServerRequest,
    ctx_ptr: *const anyopaque,
): anyerror!ServerResponse {
    const step: *const ChainStep = unsafe { @ptrCast(@alignCast(ctx_ptr)) };
    if (step.index >= step.middlewares.len) {
        return step.terminal(allocator, req);
    }
    const next_step = ChainStep{
        middlewares: step.middlewares,
        index: step.index + 1,
        terminal: step.terminal,
    };
    const mw = step.middlewares[step.index];
    const next_ptr: *const anyopaque = unsafe { @ptrCast(&next_step) };
    return mw(allocator, req, invokeChainStep, next_ptr);
}

pub struct MiddlewarePipeline {
    pub middlewares: std.ArrayList(MiddlewareFn) = .empty,
    pub error_handler: ErrorHandlerFn? = null,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.middlewares.deinit(allocator);
    }

    pub fn use(*_, allocator: std.mem.Allocator, mw: MiddlewareFn): !void {
        try _.middlewares.append(allocator, mw);
    }

    pub fn prepend(*_, allocator: std.mem.Allocator, mw: MiddlewareFn): !void {
        try _.middlewares.insert(allocator, 0, mw);
    }

    pub fn setErrorHandler(*_, handler: ErrorHandlerFn) {
        _.error_handler = handler;
    }

    pub fn dispatch(
        allocator: std.mem.Allocator,
        req: *ServerRequest,
        terminal: ServerHandlerFn,
    ): anyerror!ServerResponse {
        const root = ChainStep{
            middlewares: _.middlewares.items,
            index: 0,
            terminal: terminal,
        };
        const root_ptr: *const anyopaque = unsafe { @ptrCast(&root) };
        const res = invokeChainStep(allocator, req, root_ptr) catch |e| {
            if (eh := _.error_handler) {
                return eh(allocator, @errorName(e), req);
            }
            return e;
        };
        return res;
    }

    pub fn len(): usize {
        return _.middlewares.items.len;
    }
}

pub struct GracefulShutdownConfig {
    pub enabled: bool = true,
    pub graceful_timeout_sec: u32 = 5,
    pub silent: bool = false,
}

pub enum ShutdownPhase: u8 {
    Running,
    Draining,
    Closed,
    ForceClosed,
}

pub struct GracefulShutdownController {
    pub config: GracefulShutdownConfig = GracefulShutdownConfig{},
    pub phase: ShutdownPhase = ShutdownPhase.Running,
    pub active_requests: usize = 0,
    pub elapsed_ms: u64 = 0,

    pub static fn init(config: GracefulShutdownConfig): GracefulShutdownController {
        return GracefulShutdownController{ config: config };
    }

    pub fn beginRequest(*_): SrvxError!void {
        if (_.phase == ShutdownPhase.Draining) return SrvxError.ServerDraining;
        if (_.phase == ShutdownPhase.Closed || _.phase == ShutdownPhase.ForceClosed) return SrvxError.ServerClosed;
        _.active_requests += 1;
    }

    pub fn endRequest(*_) {
        if (_.active_requests > 0) _.active_requests -= 1;
        if (_.phase == ShutdownPhase.Draining && _.active_requests == 0) {
            _.phase = ShutdownPhase.Closed;
        }
    }

    pub fn initiateShutdown(*_): ShutdownPhase {
        if (_.phase == ShutdownPhase.Closed || _.phase == ShutdownPhase.ForceClosed) return _.phase;
        if (!_.config.enabled || _.active_requests == 0) {
            _.phase = ShutdownPhase.Closed;
            return _.phase;
        }
        _.phase = ShutdownPhase.Draining;
        return _.phase;
    }

    pub fn tick(*_, delta_ms: u64): ShutdownPhase {
        if (_.phase != ShutdownPhase.Draining) return _.phase;
        _.elapsed_ms += delta_ms;
        if (_.active_requests == 0) {
            _.phase = ShutdownPhase.Closed;
            return _.phase;
        }
        const limit_ms: u64 = @as(u64, _.config.graceful_timeout_sec) * 1000;
        if (_.elapsed_ms >= limit_ms) {
            _.phase = ShutdownPhase.ForceClosed;
            _.active_requests = 0;
        }
        return _.phase;
    }

    pub fn forceClose(*_) {
        _.phase = ShutdownPhase.ForceClosed;
        _.active_requests = 0;
    }

    pub fn isAccepting(): bool {
        return _.phase == ShutdownPhase.Running;
    }
}

pub struct MtlsOptions {
    pub ca: []const []const u8 = [],
    pub request_cert: bool = true,
    pub reject_unauthorized: bool = true,
}

pub struct MtlsValidationResult {
    pub resolved_cas: std.ArrayList([]u8) = .empty,
    pub request_cert: bool = true,
    pub reject_unauthorized: bool = true,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (c of _.resolved_cas.items) unsafe { allocator.free(c); }
        _.resolved_cas.deinit(allocator);
    }
}

pub fn validateMtlsSetup(
    allocator: std.mem.Allocator,
    runtime: RuntimeKind,
    tls_opt: TlsOptions?,
    mtls_opts: MtlsOptions,
): !MtlsValidationResult {
    if (runtime != RuntimeKind.Node) {
        return SrvxError.UnauthorizedClientCert;
    }
    const tls = tls_opt ?? return SrvxError.UnauthorizedClientCert;
    if (tls.cert.len == 0 || tls.key.len == 0) {
        return SrvxError.UnauthorizedClientCert;
    }
    let out = MtlsValidationResult{
        request_cert: mtls_opts.request_cert,
        reject_unauthorized: mtls_opts.reject_unauthorized,
    };
    errdefer out.deinit(allocator);
    for (entry of mtls_opts.ca) {
        const resolved = (try resolveCertOrKey(allocator, entry)) ?? return SrvxError.InvalidCliArgument;
        try out.resolved_cas.append(allocator, resolved);
    }
    return out;
}

pub fn enforceMtlsRequest(
    allocator: std.mem.Allocator,
    req: *const ServerRequest,
    reject_unauthorized: bool,
): !ServerResponse? {
    const tls = req.tls ?? {
        return try ServerResponse.text(allocator, 496, "Client certificate required");
    };
    if (reject_unauthorized && !tls.authorized) {
        const msg = tls.authorization_error ?? "Client certificate not authorized";
        return try ServerResponse.text(allocator, 403, msg);
    }
    return null;
}

pub struct TracingOptions {
    pub fetch: bool = true,
    pub middleware: bool = true,
}

pub enum TraceChannelKind: u8 {
    Request,
    Middleware,
}

pub struct TraceRecord {
    pub channel: TraceChannelKind = TraceChannelKind.Request,
    pub method: []const u8 = "",
    pub url: []const u8 = "",
    pub runtime: []const u8 = "",
    pub middleware_index: usize? = null,
    pub status: u16 = 0,
    pub errored: bool = false,
    pub duration_ns: i128 = 0,
}

pub struct TracingCollector {
    pub options: TracingOptions = TracingOptions{},
    pub records: std.ArrayList(TraceRecord) = .empty,

    pub static fn init(options: TracingOptions): TracingCollector {
        return TracingCollector{ options: options };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.records.deinit(allocator);
    }

    pub fn recordRequest(
        *_,
        allocator: std.mem.Allocator,
        req: *const ServerRequest,
        status: u16,
        errored: bool,
        duration_ns: i128,
    ): !void {
        if (!_.options.fetch) return;
        try _.records.append(allocator, TraceRecord{
            channel: TraceChannelKind.Request,
            method: req.method,
            url: req.url,
            runtime: runtimeName(req.runtime),
            status: status,
            errored: errored,
            duration_ns: duration_ns,
        });
    }

    pub fn recordMiddleware(
        *_,
        allocator: std.mem.Allocator,
        req: *const ServerRequest,
        mw_index: usize,
        status: u16,
        errored: bool,
        duration_ns: i128,
    ): !void {
        if (!_.options.middleware) return;
        try _.records.append(allocator, TraceRecord{
            channel: TraceChannelKind.Middleware,
            method: req.method,
            url: req.url,
            runtime: runtimeName(req.runtime),
            middleware_index: mw_index,
            status: status,
            errored: errored,
            duration_ns: duration_ns,
        });
    }

    pub fn len(): usize {
        return _.records.items.len;
    }

    pub fn clear(*_) {
        _.records.clearRetainingCapacity();
    }
}
