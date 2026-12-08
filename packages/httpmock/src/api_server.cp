// packages/httpmock/src/api_server.cp
// Primary user-facing `MockServer` API facade: start/connect, mock registration,
// YAML playback, forwarding/proxy rules, traffic recording, raw HTTP/1.1 handling,
// and server lifecycle management.
// Mirrors crates.io/httpmock@0.9.0 src/api/server.rs.
const std = @import("std");
import { HttpMockRequest, HttpMockResponse } from "./common_types.cp";
import {
    MockDefinition,
    ForwardingRuleConfig,
    ProxyRuleConfig,
    RecordingRuleConfig,
} from "./common_model.cp";
import { parseHttp1Request, serializeHttp1Response } from "./common_util.cp";
import { ServerStats } from "./server_state.cp";
import { ForwardTransportFn } from "./server_handler.cp";
import { MockServerConfig, MockServerHttpsConfig } from "./server_builder_tls.cp";
import { When } from "./api_spec_when.cp";
import { Then } from "./api_spec_then.cp";
import { ServerAdapter } from "./api_adapter.cp";
import { Mock } from "./api_mock.cp";
import {
    ForwardingRule,
    ForwardingRuleBuilder,
    ProxyRule,
    ProxyRuleBuilder,
    Recording,
    RecordingRuleBuilder,
} from "./api_proxy_record.cp";

/// Specification callback type for `server.mock(...)` convenience registration.
pub type MockSpecFn = *const fn (*When, *Then) anyerror!void;

pub fn invokeMockSpec(f: MockSpecFn, w: *When, t: *Then): anyerror!void {
    try f(w, t);
}

/// High-level HTTP mock server facade mirroring `httpmock::MockServer`.
pub struct MockServer {
    alloc: std.mem.Allocator,
    adapter: ServerAdapter,

    /// Start a local in-process mock server with default configuration (`127.0.0.1:8080`).
    pub static fn start(alloc: std.mem.Allocator): MockServer! {
        return MockServer {
            alloc: alloc,
            adapter: try ServerAdapter.initLocal(alloc),
        };
    }

    /// Start a local in-process mock server with a custom `MockServerConfig`.
    pub static fn startWithConfig(
        alloc: std.mem.Allocator,
        config: MockServerConfig,
    ): MockServer! {
        return MockServer {
            alloc: alloc,
            adapter: try ServerAdapter.initLocalWithConfig(alloc, config),
        };
    }

    /// Start a local HTTPS-configured mock server.
    pub static fn startHttps(
        alloc: std.mem.Allocator,
        https_cfg: MockServerHttpsConfig,
    ): MockServer! {
        let cfg = try MockServerConfig.initDefault(alloc);
        cfg.port = 8443;
        cfg.https = https_cfg;
        return try MockServer.startWithConfig(alloc, cfg);
    }

    /// Connect to a remote standalone httpmock server at `host:port`.
    pub static fn connect(
        alloc: std.mem.Allocator,
        host_in: []const u8,
        port_in: u16,
    ): MockServer! {
        return MockServer {
            alloc: alloc,
            adapter: try ServerAdapter.initRemote(alloc, host_in, port_in, false),
        };
    }

    /// Connect to a remote standalone HTTPS httpmock server at `host:port`.
    pub static fn connectHttps(
        alloc: std.mem.Allocator,
        host_in: []const u8,
        port_in: u16,
    ): MockServer! {
        return MockServer {
            alloc: alloc,
            adapter: try ServerAdapter.initRemote(alloc, host_in, port_in, true),
        };
    }

    pub fn deinit(*_) {
        _.adapter.deinit();
    }

    // ------------------------------------------------------------------------
    // Addressing & URL Helpers
    // ------------------------------------------------------------------------

    pub fn host(): []const u8 {
        return _.adapter.host();
    }

    pub fn port(): u16 {
        return _.adapter.port();
    }

    pub fn isHttps(): bool {
        return _.adapter.isHttps();
    }

    pub fn address(alloc: std.mem.Allocator): []u8! {
        return try std.fmt.allocPrint(alloc, "{s}:{d}", .{ _.host(), _.port() });
    }

    pub fn baseUrl(alloc: std.mem.Allocator): []u8! {
        const sch: []const u8 = if (_.isHttps()) "https" else "http";
        return try std.fmt.allocPrint(alloc, "{s}://{s}:{d}", .{ sch, _.host(), _.port() });
    }

    pub fn url(alloc: std.mem.Allocator, path: []const u8): []u8! {
        const sch: []const u8 = if (_.isHttps()) "https" else "http";
        if (path.len > 0 && path[0] == '/') {
            return try std.fmt.allocPrint(alloc, "{s}://{s}:{d}{s}", .{ sch, _.host(), _.port(), path });
        }
        return try std.fmt.allocPrint(alloc, "{s}://{s}:{d}/{s}", .{ sch, _.host(), _.port(), path });
    }

    pub fn ping(): bool {
        return _.adapter.ping();
    }

    // ------------------------------------------------------------------------
    // Mock Registration & Playback
    // ------------------------------------------------------------------------

    /// Register a mock using a `fn (*When, *Then) anyerror!void` specification callback.
    pub fn mock(*_, spec_fn: MockSpecFn): Mock! {
        let w = When.init(_.alloc);
        errdefer w.deinit();
        let t = Then.init(_.alloc);
        errdefer t.deinit();

        try invokeMockSpec(spec_fn, &w, &t);

        const def = MockDefinition {
            request: w.build(),
            response: t.build(),
            up_to_n_times: null,
        };
        const id = try _.adapter.createMock(def);
        return Mock { id: id, adapter: &_.adapter };
    }

    /// Register a mock directly from built `When` and `Then` builders.
    pub fn mockFromBuilders(*_, w: *When, t: *Then): Mock! {
        const def = MockDefinition {
            request: w.build(),
            response: t.build(),
            up_to_n_times: null,
        };
        const id = try _.adapter.createMock(def);
        return Mock { id: id, adapter: &_.adapter };
    }

    /// Register a mock directly from a `MockDefinition`.
    pub fn mockDefinition(*_, def: MockDefinition): Mock! {
        const id = try _.adapter.createMock(def);
        return Mock { id: id, adapter: &_.adapter };
    }

    /// Load one or more YAML mock definitions for playback (returns number of loaded mocks).
    pub fn playbackFromYaml(*_, yaml_content: []const u8): usize! {
        return try _.adapter.loadStaticMocksYaml(yaml_content);
    }

    // ------------------------------------------------------------------------
    // Forwarding, Proxy, and Recording Rules
    // ------------------------------------------------------------------------

    pub fn setForwardTransport(*_, transport: ForwardTransportFn) {
        if (_.adapter.local != null) {
            _.adapter.local.?.server.forward_transport = transport;
        } else if (_.adapter.remote != null) {
            _.adapter.remote.?.shadow.forward_transport = transport;
        }
    }

    pub fn forwardTo(*_, config: ForwardingRuleConfig): ForwardingRule! {
        const id = try _.adapter.createForwardingRule(config);
        return ForwardingRule { id: id, adapter: &_.adapter };
    }

    pub fn proxy(*_, config: ProxyRuleConfig): ProxyRule! {
        const id = try _.adapter.createProxyRule(config);
        return ProxyRule { id: id, adapter: &_.adapter };
    }

    pub fn record(*_, config: RecordingRuleConfig): Recording! {
        const id = try _.adapter.createRecordingRule(config);
        return Recording { id: id, adapter: &_.adapter };
    }

    // ------------------------------------------------------------------------
    // Request Dispatch & Server Maintenance
    // ------------------------------------------------------------------------

    /// Execute an `HttpMockRequest` directly against this mock server.
    pub fn handleRequest(*_, req: *const HttpMockRequest): HttpMockResponse! {
        return try _.adapter.handleRequest(req);
    }

    /// Parse a raw HTTP/1.1 wire request, dispatch it, and return the serialized HTTP/1.1 response.
    pub fn handleRawHttp1(*_, alloc: std.mem.Allocator, raw_request: []const u8): []u8! {
        let req = try parseHttp1Request(alloc, raw_request);
        defer req.deinit(alloc);
        let resp = try _.handleRequest(&req);
        defer resp.deinit(alloc);
        return try serializeHttp1Response(alloc, &resp);
    }

    /// Delete all dynamic mocks, history, forwarding/proxy rules, and recordings.
    pub fn reset(*_) {
        _.adapter.reset();
    }

    /// Delete all dynamic mocks (preserving static mocks).
    pub fn deleteAllMocks(*_) {
        _.adapter.deleteAllMocks();
    }

    /// Clear recorded request history.
    pub fn resetHistory(*_) {
        _.adapter.resetHistory();
    }

    pub fn stats(): ServerStats {
        return _.adapter.stats();
    }
}
