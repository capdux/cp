const std = @import("std");
import {
    SrvxError,
    RuntimeKind,
    runtimeName,
    ServerRequest,
    ServerResponse,
    ServerOptions,
    ServerHandlerFn,
} from "./types.cp";
import { applyTrustedProxy } from "./trust_proxy.cp";
import { limitRequestBody } from "./body_limit.cp";
import { MiddlewareFn, MiddlewarePipeline, GracefulShutdownController, GracefulShutdownConfig } from "./plugins.cp";
import { fmtURL, WaitUntilTracker, createWaitUntil } from "./utils.cp";

pub struct GenericServer {
    pub runtime: RuntimeKind = RuntimeKind.Generic,
    pub options: ServerOptions = ServerOptions{},
    pub pipeline: MiddlewarePipeline = MiddlewarePipeline{},
    pub wait_tracker: WaitUntilTracker = WaitUntilTracker{},
    pub closed: bool = false,

    pub static fn init(options: ServerOptions): GenericServer {
        let srv = GenericServer{
            options: options,
            wait_tracker: createWaitUntil(),
        };
        if (eh := options.on_error) {
            srv.pipeline.setErrorHandler(eh);
        }
        return srv;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.pipeline.deinit(allocator);
    }

    pub fn use(*_, allocator: std.mem.Allocator, mw: MiddlewareFn): !void {
        try _.pipeline.use(allocator, mw);
    }

    pub fn fetch(*_, allocator: std.mem.Allocator, req: *ServerRequest): !ServerResponse {
        if (_.closed) return SrvxError.ServerClosed;
        req.runtime = RuntimeKind.Generic;
        const handler = _.options.fetch ?? return ServerResponse.empty(404);
        return _.pipeline.dispatch(allocator, req, handler);
    }

    pub fn close(*_) {
        * = _.wait_tracker.waitAll();
        _.closed = true;
    }
}

pub struct BunServer {
    pub runtime: RuntimeKind = RuntimeKind.Bun,
    pub options: ServerOptions = ServerOptions{},
    pub pipeline: MiddlewarePipeline = MiddlewarePipeline{},
    pub shutdown: GracefulShutdownController = GracefulShutdownController{},
    pub wait_tracker: WaitUntilTracker = WaitUntilTracker{},
    pub listening: bool = false,
    pub reuse_port: bool = false,

    pub static fn init(options: ServerOptions): BunServer {
        let srv = BunServer{
            options: options,
            shutdown: GracefulShutdownController.init(GracefulShutdownConfig{
                enabled: options.graceful_shutdown,
                graceful_timeout_sec: @intCast(options.force_timeout_ms / 1000),
                silent: options.silent,
            }),
            wait_tracker: createWaitUntil(),
            listening: !options.manual,
        };
        if (eh := options.on_error) {
            srv.pipeline.setErrorHandler(eh);
        }
        return srv;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.pipeline.deinit(allocator);
    }

    pub fn use(*_, allocator: std.mem.Allocator, mw: MiddlewareFn): !void {
        try _.pipeline.use(allocator, mw);
    }

    pub fn serve(*_) {
        _.listening = true;
    }

    pub fn url(allocator: std.mem.Allocator): !([]u8)? {
        if (!_.listening) return null;
        return fmtURL(allocator, _.options.hostname, _.options.port, _.options.tls != null);
    }

    pub fn fetch(*_, allocator: std.mem.Allocator, req: *ServerRequest): !ServerResponse {
        try _.shutdown.beginRequest();
        defer _.shutdown.endRequest();
        req.runtime = RuntimeKind.Bun;
        try applyTrustedProxy(allocator, req, _.options.trust_proxy);
        if (_.options.max_request_body_size > 0) {
            if (limited := try limitRequestBody(allocator, req, _.options.max_request_body_size)) {
                return limited;
            }
        }
        const handler = _.options.fetch ?? return ServerResponse.empty(404);
        return _.pipeline.dispatch(allocator, req, handler);
    }

    pub fn close(*_, force: bool) {
        * = _.wait_tracker.waitAll();
        if (force) _.shutdown.forceClose() else * = _.shutdown.initiateShutdown();
        _.listening = false;
    }
}

pub struct DenoServer {
    pub runtime: RuntimeKind = RuntimeKind.Deno,
    pub options: ServerOptions = ServerOptions{},
    pub pipeline: MiddlewarePipeline = MiddlewarePipeline{},
    pub shutdown: GracefulShutdownController = GracefulShutdownController{},
    pub wait_tracker: WaitUntilTracker = WaitUntilTracker{},
    pub listening: bool = false,

    pub static fn init(options: ServerOptions): DenoServer {
        let srv = DenoServer{
            options: options,
            shutdown: GracefulShutdownController.init(GracefulShutdownConfig{
                enabled: options.graceful_shutdown,
                graceful_timeout_sec: @intCast(options.force_timeout_ms / 1000),
                silent: options.silent,
            }),
            wait_tracker: createWaitUntil(),
            listening: !options.manual,
        };
        if (eh := options.on_error) {
            srv.pipeline.setErrorHandler(eh);
        }
        return srv;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.pipeline.deinit(allocator);
    }

    pub fn use(*_, allocator: std.mem.Allocator, mw: MiddlewareFn): !void {
        try _.pipeline.use(allocator, mw);
    }

    pub fn serve(*_) {
        _.listening = true;
    }

    pub fn url(allocator: std.mem.Allocator): !([]u8)? {
        if (!_.listening) return null;
        return fmtURL(allocator, _.options.hostname, _.options.port, _.options.tls != null);
    }

    pub fn fetch(*_, allocator: std.mem.Allocator, req: *ServerRequest): !ServerResponse {
        try _.shutdown.beginRequest();
        defer _.shutdown.endRequest();
        req.runtime = RuntimeKind.Deno;
        if (_.options.max_request_body_size > 0) {
            if (limited := try limitRequestBody(allocator, req, _.options.max_request_body_size)) {
                return limited;
            }
        }
        try applyTrustedProxy(allocator, req, _.options.trust_proxy);
        const handler = _.options.fetch ?? return ServerResponse.empty(404);
        return _.pipeline.dispatch(allocator, req, handler);
    }

    pub fn close(*_) {
        * = _.wait_tracker.waitAll();
        * = _.shutdown.initiateShutdown();
        _.listening = false;
    }
}

pub struct CloudflareServer {
    pub runtime: RuntimeKind = RuntimeKind.Cloudflare,
    pub options: ServerOptions = ServerOptions{},
    pub pipeline: MiddlewarePipeline = MiddlewarePipeline{},
    pub listener_registered: bool = false,

    pub static fn init(options: ServerOptions): CloudflareServer {
        let srv = CloudflareServer{
            options: options,
            listener_registered: !options.manual,
        };
        if (eh := options.on_error) {
            srv.pipeline.setErrorHandler(eh);
        }
        return srv;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.pipeline.deinit(allocator);
    }

    pub fn use(*_, allocator: std.mem.Allocator, mw: MiddlewareFn): !void {
        try _.pipeline.use(allocator, mw);
    }

    pub fn serve(*_) {
        _.listener_registered = true;
    }

    pub fn fetch(*_, allocator: std.mem.Allocator, req: *ServerRequest): !ServerResponse {
        req.runtime = RuntimeKind.Cloudflare;
        if (cf_ip := req.headers.get("cf-connecting-ip")) {
            try req.setIp(allocator, cf_ip);
        }
        const handler = _.options.fetch ?? return ServerResponse.empty(404);
        return _.pipeline.dispatch(allocator, req, handler);
    }

    pub fn close(*_) {
        _.listener_registered = false;
    }
}

pub struct BunnyServer {
    pub runtime: RuntimeKind = RuntimeKind.Bunny,
    pub options: ServerOptions = ServerOptions{},
    pub pipeline: MiddlewarePipeline = MiddlewarePipeline{},
    pub listening: bool = false,

    pub static fn init(options: ServerOptions): BunnyServer {
        let srv = BunnyServer{
            options: options,
            listening: !options.manual,
        };
        if (eh := options.on_error) {
            srv.pipeline.setErrorHandler(eh);
        }
        return srv;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.pipeline.deinit(allocator);
    }

    pub fn use(*_, allocator: std.mem.Allocator, mw: MiddlewareFn): !void {
        try _.pipeline.use(allocator, mw);
    }

    pub fn fetch(*_, allocator: std.mem.Allocator, req: *ServerRequest): !ServerResponse {
        req.runtime = RuntimeKind.Bunny;
        if (real_ip := req.headers.get("x-real-ip")) {
            try req.setIp(allocator, real_ip);
        }
        const handler = _.options.fetch ?? return ServerResponse.empty(404);
        return _.pipeline.dispatch(allocator, req, handler);
    }

    pub fn close(*_) {
        _.listening = false;
    }
}

pub struct ServiceWorkerServer {
    pub runtime: RuntimeKind = RuntimeKind.ServiceWorker,
    pub options: ServerOptions = ServerOptions{},
    pub pipeline: MiddlewarePipeline = MiddlewarePipeline{},
    pub active: bool = false,

    pub static fn init(options: ServerOptions): ServiceWorkerServer {
        let srv = ServiceWorkerServer{
            options: options,
            active: !options.manual,
        };
        if (eh := options.on_error) {
            srv.pipeline.setErrorHandler(eh);
        }
        return srv;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.pipeline.deinit(allocator);
    }

    pub fn use(*_, allocator: std.mem.Allocator, mw: MiddlewareFn): !void {
        try _.pipeline.use(allocator, mw);
    }

    pub fn serve(*_) {
        _.active = true;
    }

    pub fn fetch(*_, allocator: std.mem.Allocator, req: *ServerRequest): !ServerResponse {
        req.runtime = RuntimeKind.ServiceWorker;
        const handler = _.options.fetch ?? return ServerResponse.empty(404);
        return _.pipeline.dispatch(allocator, req, handler);
    }

    pub fn close(*_) {
        _.active = false;
    }
}

pub struct UniversalServer {
    pub runtime: RuntimeKind = RuntimeKind.Generic,
    pub options: ServerOptions = ServerOptions{},
    pub pipeline: MiddlewarePipeline = MiddlewarePipeline{},
    pub shutdown: GracefulShutdownController = GracefulShutdownController{},
    pub wait_tracker: WaitUntilTracker = WaitUntilTracker{},
    pub listening: bool = false,

    pub static fn init(runtime: RuntimeKind, options: ServerOptions): UniversalServer {
        let srv = UniversalServer{
            runtime: runtime,
            options: options,
            shutdown: GracefulShutdownController.init(GracefulShutdownConfig{
                enabled: options.graceful_shutdown,
                graceful_timeout_sec: @intCast(options.force_timeout_ms / 1000),
                silent: options.silent,
            }),
            wait_tracker: createWaitUntil(),
            listening: !options.manual,
        };
        if (eh := options.on_error) {
            srv.pipeline.setErrorHandler(eh);
        }
        return srv;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.pipeline.deinit(allocator);
    }

    pub fn use(*_, allocator: std.mem.Allocator, mw: MiddlewareFn): !void {
        try _.pipeline.use(allocator, mw);
    }

    pub fn url(allocator: std.mem.Allocator): !([]u8)? {
        if (!_.listening) return null;
        return fmtURL(allocator, _.options.hostname, _.options.port, _.options.tls != null);
    }

    pub fn fetch(*_, allocator: std.mem.Allocator, req: *ServerRequest): !ServerResponse {
        try _.shutdown.beginRequest();
        defer _.shutdown.endRequest();
        req.runtime = _.runtime;
        if (_.runtime == RuntimeKind.Cloudflare) {
            if (cf_ip := req.headers.get("cf-connecting-ip")) {
                try req.setIp(allocator, cf_ip);
            }
        } else {
            try applyTrustedProxy(allocator, req, _.options.trust_proxy);
        }
        if (_.options.max_request_body_size > 0) {
            if (limited := try limitRequestBody(allocator, req, _.options.max_request_body_size)) {
                return limited;
            }
        }
        const handler = _.options.fetch ?? return ServerResponse.empty(404);
        return _.pipeline.dispatch(allocator, req, handler);
    }

    pub fn close(*_, force: bool) {
        * = _.wait_tracker.waitAll();
        if (force) _.shutdown.forceClose() else * = _.shutdown.initiateShutdown();
        _.listening = false;
    }
}

pub fn createServer(options: ServerOptions): UniversalServer {
    return UniversalServer.init(RuntimeKind.Node, options);
}
