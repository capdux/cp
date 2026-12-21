// packages/httpmock/src/api_adapter.cp
// Server adapter abstraction unifying LocalMockServerAdapter (in-process) and
// RemoteMockServerAdapter (standalone HTTP control-plane client).
// Mirrors crates.io/httpmock@0.9.0 src/api/adapter.rs & adapter/{local.rs, remote.rs}.
const std = @import("std");
import { HttpMockRequest, HttpMockResponse, KeyValuePair } from "./common_types.cp";
import {
    MockDefinition,
    ActiveMock,
    ClosestMatch,
    ForwardingRuleConfig,
    ProxyRuleConfig,
    RecordingRuleConfig,
} from "./common_model.cp";
import { HttpMockStateManager, ServerStats } from "./server_state.cp";
import { HttpMockServer, MockServerConfig } from "./server_builder_tls.cp";
import { loadStaticMocksFromYaml } from "./server_handler.cp";

/// Local in-process mock server adapter owning an `HttpMockServer`.
pub struct LocalMockServerAdapter {
    alloc: std.mem.Allocator,
    server: HttpMockServer,

    pub static fn initDefault(alloc: std.mem.Allocator): LocalMockServerAdapter! {
        const cfg = try MockServerConfig.initDefault(alloc);
        const srv = try HttpMockServer.initWithConfig(alloc, cfg, null);
        return LocalMockServerAdapter {
            alloc: alloc,
            server: srv,
        };
    }

    pub static fn initWithConfig(
        alloc: std.mem.Allocator,
        config: MockServerConfig,
    ): LocalMockServerAdapter! {
        const srv = try HttpMockServer.initWithConfig(alloc, config, null);
        return LocalMockServerAdapter {
            alloc: alloc,
            server: srv,
        };
    }

    pub fn deinit(*_) {
        _.server.deinit();
    }

    pub fn host(): []const u8 {
        return _.server.host();
    }

    pub fn port(): u16 {
        return _.server.port();
    }

    pub fn isHttps(): bool {
        return _.server.isHttps();
    }

    pub fn ping(): bool {
        return _.server.running;
    }

    pub fn createMock(*_, definition: MockDefinition): usize! {
        return try _.server.state.addMock(definition, false);
    }

    pub fn fetchMock(id: usize): ActiveMock? {
        return _.server.state.readMock(id);
    }

    pub fn mockHits(id: usize): usize! {
        return try _.server.state.mockHits(id);
    }

    pub fn setMockUpToNTimes(*_, id: usize, count: usize): void! {
        try _.server.state.setMockUpToNTimes(id, count);
    }

    pub fn deleteMock(*_, id: usize): bool {
        return _.server.state.deleteMock(id);
    }

    pub fn deleteAllMocks(*_) {
        _.server.state.deleteAllMocks();
    }

    pub fn resetHistory(*_) {
        _.server.state.resetHistory();
    }

    pub fn reset(*_) {
        _.server.state.reset();
    }

    pub fn verify(alloc: std.mem.Allocator, id: usize): ClosestMatch?! {
        return try _.server.state.verifyMock(alloc, id);
    }

    pub fn createForwardingRule(*_, config: ForwardingRuleConfig): usize! {
        return try _.server.state.addForwardingRule(config);
    }

    pub fn deleteForwardingRule(*_, id: usize): bool {
        return _.server.state.deleteForwardingRule(id);
    }

    pub fn createProxyRule(*_, config: ProxyRuleConfig): usize! {
        return try _.server.state.addProxyRule(config);
    }

    pub fn deleteProxyRule(*_, id: usize): bool {
        return _.server.state.deleteProxyRule(id);
    }

    pub fn createRecordingRule(*_, config: RecordingRuleConfig): usize! {
        return try _.server.state.addRecordingRule(config);
    }

    pub fn deleteRecordingRule(*_, id: usize): bool {
        return _.server.state.deleteRecordingRule(id);
    }

    pub fn exportRecordingYaml(alloc: std.mem.Allocator, id: usize): []u8! {
        return try _.server.state.exportRecordingYaml(alloc, id);
    }

    pub fn loadStaticMocksYaml(*_, yaml: []const u8): usize! {
        return try loadStaticMocksFromYaml(_.alloc, yaml, &_.server.state);
    }

    pub fn handleRequest(*_, req: *const HttpMockRequest): HttpMockResponse! {
        return try _.server.handleRequest(req);
    }

    pub fn stats(): ServerStats {
        return _.server.state.stats();
    }
}

/// Remote standalone mock server adapter targeting `http(s)://host:port/__httpmock__/*`.
/// Supports building admin wire requests and dispatching through a pluggable transport or local fallback.
pub struct RemoteMockServerAdapter {
    alloc: std.mem.Allocator,
    host_str: []u8,
    port_num: u16,
    use_https: bool,
    shadow: HttpMockServer,

    pub static fn init(
        alloc: std.mem.Allocator,
        host_in: []const u8,
        port_in: u16,
        use_https: bool,
    ): RemoteMockServerAdapter! {
        const hc = try unsafe { alloc.dupe(u8, host_in) };
        errdefer { unsafe { alloc.free(hc); } }
        let cfg = try MockServerConfig.initDefault(alloc);
        cfg.port = port_in;
        let shadow = try HttpMockServer.initWithConfig(alloc, cfg, null);
        return RemoteMockServerAdapter {
            alloc: alloc,
            host_str: hc,
            port_num: port_in,
            use_https: use_https,
            shadow: shadow,
        };
    }

    pub fn deinit(*_) {
        if (_.host_str.len > 0) unsafe { _.alloc.free(_.host_str); }
        _.host_str = "";
        _.shadow.deinit();
    }

    pub fn host(): []const u8 {
        return _.host_str;
    }

    pub fn port(): u16 {
        return _.port_num;
    }

    pub fn isHttps(): bool {
        return _.use_https;
    }

    /// Format an admin API endpoint URL for this remote standalone server.
    pub fn adminUrl(alloc: std.mem.Allocator, subpath: []const u8): []u8! {
        const sch: []const u8 = if (_.use_https) "https" else "http";
        return try std.fmt.allocPrint(alloc, "{s}://{s}:{d}/__httpmock__{s}", .{ sch, _.host_str, _.port_num, subpath });
    }

    /// Build a ping request (`GET /__httpmock__/ping`) targeting the remote server.
    pub fn buildPingRequest(alloc: std.mem.Allocator): HttpMockRequest! {
        const u = try _.adminUrl(alloc, "/ping");
        defer { unsafe { alloc.free(u); } }
        return try HttpMockRequest.init(alloc, "GET", u);
    }

    /// Build a delete-all-mocks request (`DELETE /__httpmock__/mocks`).
    pub fn buildDeleteAllMocksRequest(alloc: std.mem.Allocator): HttpMockRequest! {
        const u = try _.adminUrl(alloc, "/mocks");
        defer { unsafe { alloc.free(u); } }
        return try HttpMockRequest.init(alloc, "DELETE", u);
    }

    /// Build a delete-mock request (`DELETE /__httpmock__/mocks/{id}`).
    pub fn buildDeleteMockRequest(alloc: std.mem.Allocator, id: usize): HttpMockRequest! {
        const sub = try std.fmt.allocPrint(alloc, "/mocks/{d}", .{id});
        defer { unsafe { alloc.free(sub); } }
        const u = try _.adminUrl(alloc, sub);
        defer { unsafe { alloc.free(u); } }
        return try HttpMockRequest.init(alloc, "DELETE", u);
    }
}

/// Mode selector for `ServerAdapter`.
pub enum AdapterMode: u8 {
    Local,
    Remote,
}

/// Unified server adapter wrapping either a `LocalMockServerAdapter` or `RemoteMockServerAdapter`.
pub struct ServerAdapter {
    mode: AdapterMode,
    local: LocalMockServerAdapter? = null,
    remote: RemoteMockServerAdapter? = null,

    pub static fn initLocal(alloc: std.mem.Allocator): ServerAdapter! {
        return ServerAdapter {
            mode: AdapterMode.Local,
            local: try LocalMockServerAdapter.initDefault(alloc),
            remote: null,
        };
    }

    pub static fn initLocalWithConfig(
        alloc: std.mem.Allocator,
        config: MockServerConfig,
    ): ServerAdapter! {
        return ServerAdapter {
            mode: AdapterMode.Local,
            local: try LocalMockServerAdapter.initWithConfig(alloc, config),
            remote: null,
        };
    }

    pub static fn initRemote(
        alloc: std.mem.Allocator,
        host_in: []const u8,
        port_in: u16,
        use_https: bool,
    ): ServerAdapter! {
        return ServerAdapter {
            mode: AdapterMode.Remote,
            local: null,
            remote: try RemoteMockServerAdapter.init(alloc, host_in, port_in, use_https),
        };
    }

    pub fn deinit(*_) {
        if (_.local != null) {
            _.local.?.deinit();
            _.local = null;
        }
        if (_.remote != null) {
            _.remote.?.deinit();
            _.remote = null;
        }
    }

    pub fn host(): []const u8 {
        if (_.mode == AdapterMode.Local) return _.local.?.host();
        return _.remote.?.host();
    }

    pub fn port(): u16 {
        if (_.mode == AdapterMode.Local) return _.local.?.port();
        return _.remote.?.port();
    }

    pub fn isHttps(): bool {
        if (_.mode == AdapterMode.Local) return _.local.?.isHttps();
        return _.remote.?.isHttps();
    }

    pub fn ping(): bool {
        if (_.mode == AdapterMode.Local) return _.local.?.ping();
        return _.remote.?.shadow.running;
    }

    pub fn createMock(*_, definition: MockDefinition): usize! {
        if (_.mode == AdapterMode.Local) return try _.local.?.createMock(definition);
        return try _.remote.?.shadow.state.addMock(definition, false);
    }

    pub fn mockHits(id: usize): usize! {
        if (_.mode == AdapterMode.Local) return try _.local.?.mockHits(id);
        return try _.remote.?.shadow.state.mockHits(id);
    }

    pub fn setMockUpToNTimes(*_, id: usize, count: usize): void! {
        if (_.mode == AdapterMode.Local) {
            try _.local.?.setMockUpToNTimes(id, count);
            return;
        }
        try _.remote.?.shadow.state.setMockUpToNTimes(id, count);
    }

    pub fn deleteMock(*_, id: usize): bool {
        if (_.mode == AdapterMode.Local) return _.local.?.deleteMock(id);
        return _.remote.?.shadow.state.deleteMock(id);
    }

    pub fn deleteAllMocks(*_) {
        if (_.mode == AdapterMode.Local) {
            _.local.?.deleteAllMocks();
            return;
        }
        _.remote.?.shadow.state.deleteAllMocks();
    }

    pub fn resetHistory(*_) {
        if (_.mode == AdapterMode.Local) {
            _.local.?.resetHistory();
            return;
        }
        _.remote.?.shadow.state.resetHistory();
    }

    pub fn reset(*_) {
        if (_.mode == AdapterMode.Local) {
            _.local.?.reset();
            return;
        }
        _.remote.?.shadow.state.reset();
    }

    pub fn verify(alloc: std.mem.Allocator, id: usize): ClosestMatch?! {
        if (_.mode == AdapterMode.Local) return try _.local.?.verify(alloc, id);
        return try _.remote.?.shadow.state.verifyMock(alloc, id);
    }

    pub fn createForwardingRule(*_, config: ForwardingRuleConfig): usize! {
        if (_.mode == AdapterMode.Local) return try _.local.?.createForwardingRule(config);
        return try _.remote.?.shadow.state.addForwardingRule(config);
    }

    pub fn deleteForwardingRule(*_, id: usize): bool {
        if (_.mode == AdapterMode.Local) return _.local.?.deleteForwardingRule(id);
        return _.remote.?.shadow.state.deleteForwardingRule(id);
    }

    pub fn createProxyRule(*_, config: ProxyRuleConfig): usize! {
        if (_.mode == AdapterMode.Local) return try _.local.?.createProxyRule(config);
        return try _.remote.?.shadow.state.addProxyRule(config);
    }

    pub fn deleteProxyRule(*_, id: usize): bool {
        if (_.mode == AdapterMode.Local) return _.local.?.deleteProxyRule(id);
        return _.remote.?.shadow.state.deleteProxyRule(id);
    }

    pub fn createRecordingRule(*_, config: RecordingRuleConfig): usize! {
        if (_.mode == AdapterMode.Local) return try _.local.?.createRecordingRule(config);
        return try _.remote.?.shadow.state.addRecordingRule(config);
    }

    pub fn deleteRecordingRule(*_, id: usize): bool {
        if (_.mode == AdapterMode.Local) return _.local.?.deleteRecordingRule(id);
        return _.remote.?.shadow.state.deleteRecordingRule(id);
    }

    pub fn exportRecordingYaml(alloc: std.mem.Allocator, id: usize): []u8! {
        if (_.mode == AdapterMode.Local) return try _.local.?.exportRecordingYaml(alloc, id);
        return try _.remote.?.shadow.state.exportRecordingYaml(alloc, id);
    }

    pub fn loadStaticMocksYaml(*_, yaml: []const u8): usize! {
        if (_.mode == AdapterMode.Local) return try _.local.?.loadStaticMocksYaml(yaml);
        return try loadStaticMocksFromYaml(_.remote.?.alloc, yaml, &_.remote.?.shadow.state);
    }

    pub fn handleRequest(*_, req: *const HttpMockRequest): HttpMockResponse! {
        if (_.mode == AdapterMode.Local) return try _.local.?.handleRequest(req);
        return try _.remote.?.shadow.handleRequest(req);
    }

    pub fn stats(): ServerStats {
        if (_.mode == AdapterMode.Local) return _.local.?.stats();
        return _.remote.?.shadow.state.stats();
    }
}
