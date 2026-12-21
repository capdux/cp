// Sentry ClientOptions, applyDefaults(), Integrations, Scope, Client, Hub, ClientInitGuard, and init().
// Faithful 1:1 port of `crates.io/sentry@0.49.6/src/{init.rs,defaults.rs}` + core Client/Hub/Scope API.

const std = @import("std");
import { ManagedVec } from "cap:col";

const builtin = @import("builtin");
import { eqIgnoreCase } from "cap:ascii";
import { Dsn, DEFAULT_USER_AGENT } from "./dsn.cp";
import {
    Level, User, Breadcrumb, KeyValue, ExceptionValue, SentryEvent,
    SessionUpdate, SessionMode, SessionStatus, Transaction, Envelope, nowUnixSec,
} from "./protocol.cp";
import {
    TransportKind, TlsProvider, HttpTransportConfig, TransportHandle,
    DefaultTransportFactory, DEFAULT_CHANNEL_CAPACITY, DEFAULT_SHUTDOWN_TIMEOUT_MS,
} from "./transport.cp";

pub enum IntegrationKind {
    AttachStacktrace, DebugImages, Context, Panic, ProcessStacktrace, Custom,

    pub fn defaultName(): []const u8 {
        if (_ == IntegrationKind.AttachStacktrace) return "attach-stacktrace";
        if (_ == IntegrationKind.DebugImages) return "debug-images";
        if (_ == IntegrationKind.Context) return "contexts";
        if (_ == IntegrationKind.Panic) return "panic";
        if (_ == IntegrationKind.ProcessStacktrace) return "process-stacktrace";
        return "custom";
    }
}

pub struct Integration {
    pub name: []const u8, pub kind: IntegrationKind, pub enabled: bool,

    pub static fn builtin(kind: IntegrationKind): Integration { return Integration { name: kind.defaultName(), kind: kind, enabled: true }; }
    pub static fn custom(name: []const u8): Integration { return Integration { name: name, kind: IntegrationKind.Custom, enabled: true }; }
}

pub struct ClientOptions {
    pub alloc: std.mem.Allocator, pub dsn: ([]const u8)?, pub release: ([]const u8)?,
    pub environment: ([]const u8)?, pub dist: ([]const u8)?, pub server_name: ([]const u8)?,
    pub user_agent: []const u8, pub sample_rate: f32, pub traces_sample_rate: f32,
    pub max_breadcrumbs: usize, pub attach_stacktrace: bool, pub send_default_pii: bool,
    pub debug: bool, pub default_integrations: bool, pub auto_session_tracking: bool,
    pub session_mode: SessionMode, pub shutdown_timeout_ms: u64,
    pub http_proxy: ([]const u8)?, pub https_proxy: ([]const u8)?, pub accept_invalid_certs: bool,
    pub transport_kind: TransportKind, pub transport_channel_capacity: usize,
    pub tls_provider: TlsProvider, pub gzip_enabled: bool,
    pub integrations: std.ArrayList(Integration), pub owned_strings: std.ArrayList([]u8),

    pub static fn new(alloc: std.mem.Allocator): ClientOptions {
        return ClientOptions {
            alloc: alloc, dsn: null, release: null, environment: null, dist: null,
            server_name: null, user_agent: DEFAULT_USER_AGENT, sample_rate: 1.0,
            traces_sample_rate: 0.0, max_breadcrumbs: 100, attach_stacktrace: false,
            send_default_pii: false, debug: false, default_integrations: true,
            auto_session_tracking: false, session_mode: SessionMode.Application,
            shutdown_timeout_ms: DEFAULT_SHUTDOWN_TIMEOUT_MS, http_proxy: null,
            https_proxy: null, accept_invalid_certs: false, transport_kind: TransportKind.Reqwest,
            transport_channel_capacity: DEFAULT_CHANNEL_CAPACITY, tls_provider: TlsProvider.NativeTls,
            gzip_enabled: false, integrations: std.ArrayList(Integration).empty,
            owned_strings: std.ArrayList([]u8).empty,
        };
    }

    pub fn deinit(*_) {
        _.integrations.deinit(_.alloc);
        let i: usize = 0;
        while (i < _.owned_strings.items.len) { unsafe { _.alloc.free(_.owned_strings.items[i]); } i += 1; }
        _.owned_strings.deinit(_.alloc);
    }

    pub fn withDsn(*_, dsn: []const u8): *ClientOptions { _.dsn = dsn; return _; }
    pub fn withRelease(*_, rel: []const u8): *ClientOptions { _.release = rel; return _; }
    pub fn withEnvironment(*_, env: []const u8): *ClientOptions { _.environment = env; return _; }
    pub fn withSampleRate(*_, rate: f32): *ClientOptions { _.sample_rate = rate; return _; }
    pub fn withTracesSampleRate(*_, rate: f32): *ClientOptions { _.traces_sample_rate = rate; return _; }
    pub fn withDefaultIntegrations(*_, enabled: bool): *ClientOptions { _.default_integrations = enabled; return _; }
    pub fn withAutoSessionTracking(*_, enabled: bool): *ClientOptions { _.auto_session_tracking = enabled; return _; }
    pub fn withSessionMode(*_, mode: SessionMode): *ClientOptions { _.session_mode = mode; return _; }
    pub fn withShutdownTimeoutMs(*_, ms: u64): *ClientOptions { _.shutdown_timeout_ms = ms; return _; }
    pub fn withTransportKind(*_, kind: TransportKind): *ClientOptions { _.transport_kind = kind; return _; }
    pub fn withChannelCapacity(*_, cap: usize): *ClientOptions { _.transport_channel_capacity = if (cap == 0) 1 else cap; return _; }
    pub fn addIntegration(*_, integration: Integration): !void { try _.integrations.append(_.alloc, integration); }
}

fn readEnvOwned(opts: *ClientOptions, name: []const u8): ([]const u8)? {
    if (name.len >= 128) return null;
    let name_buf: [129]u8 = undefined;
    @memcpy(name_buf[0..name.len], name);
    name_buf[name.len] = 0;
    const raw = (unsafe { std.c.getenv(@ptrCast(&name_buf[0])) }) orelse return null;
    const slice = std.mem.span(raw);
    if (slice.len == 0) return null;
    const val = unsafe { opts.alloc.dupe(u8, slice) } catch return null;
    opts.owned_strings.append(opts.alloc, val) catch { unsafe { opts.alloc.free(val); } return null; };
    return val;
}

/// Apply default client options (faithful port of `defaults.rs::apply_defaults`).
pub fn applyDefaults(opts: *ClientOptions): !void {
    if (opts.default_integrations) {
        let ordered = std.ArrayList(Integration).empty;
        errdefer ordered.deinit(opts.alloc);
        try ordered.append(opts.alloc, Integration.builtin(IntegrationKind.AttachStacktrace));
        try ordered.append(opts.alloc, Integration.builtin(IntegrationKind.DebugImages));
        try ordered.append(opts.alloc, Integration.builtin(IntegrationKind.Context));
        try ordered.append(opts.alloc, Integration.builtin(IntegrationKind.Panic));
        try ordered.append(opts.alloc, Integration.builtin(IntegrationKind.ProcessStacktrace));
        try ordered.appendSlice(opts.alloc, opts.integrations.items);
        opts.integrations.deinit(opts.alloc);
        opts.integrations = ordered;
    }
    if (opts.dsn == null) {
        if (raw_dsn := readEnvOwned(opts, "SENTRY_DSN")) {
            let parsed = Dsn.parse(opts.alloc, raw_dsn);
            if (parsed.ok) { parsed.dsn.deinit(); opts.dsn = raw_dsn; }
        }
    }
    if (opts.release == null) opts.release = readEnvOwned(opts, "SENTRY_RELEASE");
    if (opts.environment == null) {
        opts.environment = readEnvOwned(opts, "SENTRY_ENVIRONMENT") orelse (if (builtin.mode == .debug) "development" else "production");
    }
    if (opts.http_proxy == null) opts.http_proxy = readEnvOwned(opts, "HTTP_PROXY") orelse readEnvOwned(opts, "http_proxy");
    if (opts.https_proxy == null) opts.https_proxy = readEnvOwned(opts, "HTTPS_PROXY") orelse readEnvOwned(opts, "https_proxy") orelse opts.http_proxy;
    if (ssl_verify := readEnvOwned(opts, "SSL_VERIFY")) {
        if (eqIgnoreCase(ssl_verify, "false") || std.mem.eql(u8, ssl_verify, "0")) { opts.accept_invalid_certs = true; }
        else if (eqIgnoreCase(ssl_verify, "true") || std.mem.eql(u8, ssl_verify, "1")) { opts.accept_invalid_certs = false; }
    }
}

pub struct Scope {
    pub alloc: std.mem.Allocator, pub level: Level?, pub transaction: ([]const u8)?, pub user: User?,
    pub tags: std.ArrayList(KeyValue), pub extra: std.ArrayList(KeyValue),
    pub breadcrumbs: std.ArrayList(Breadcrumb), pub max_breadcrumbs: usize, pub active_session: SessionUpdate?,

    pub static fn new(alloc: std.mem.Allocator): Scope {
        return Scope {
            alloc: alloc, level: null, transaction: null, user: null,
            tags: std.ArrayList(KeyValue).empty, extra: std.ArrayList(KeyValue).empty,
            breadcrumbs: std.ArrayList(Breadcrumb).empty, max_breadcrumbs: 100, active_session: null,
        };
    }

    pub fn deinit(*_) {
        _.tags.deinit(_.alloc); _.extra.deinit(_.alloc); _.breadcrumbs.deinit(_.alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): !Scope {
        let copy = Scope.new(alloc);
        errdefer copy.deinit();
        copy.level = _.level; copy.transaction = _.transaction; copy.user = _.user;
        copy.max_breadcrumbs = _.max_breadcrumbs; copy.active_session = _.active_session;
        try copy.tags.appendSlice(alloc, _.tags.items);
        try copy.extra.appendSlice(alloc, _.extra.items);
        try copy.breadcrumbs.appendSlice(alloc, _.breadcrumbs.items);
        return copy;
    }

    pub fn setTag(*_, key: []const u8, value: []const u8): !void {
        let i: usize = 0;
        while (i < _.tags.items.len) {
            if (std.mem.eql(u8, _.tags.items[i].key, key)) { _.tags.items[i].value = value; return; }
            i += 1;
        }
        try _.tags.append(_.alloc, KeyValue { key: key, value: value });
    }

    pub fn removeTag(*_, key: []const u8) {
        let i: usize = 0;
        while (i < _.tags.items.len) {
            if (std.mem.eql(u8, _.tags.items[i].key, key)) { * = _.tags.orderedRemove(i); return; }
            i += 1;
        }
    }

    pub fn setExtra(*_, key: []const u8, value: []const u8): !void {
        let i: usize = 0;
        while (i < _.extra.items.len) {
            if (std.mem.eql(u8, _.extra.items[i].key, key)) { _.extra.items[i].value = value; return; }
            i += 1;
        }
        try _.extra.append(_.alloc, KeyValue { key: key, value: value });
    }

    pub fn setUser(*_, user: User?) { _.user = user; }
    pub fn setLevel(*_, level: Level?) { _.level = level; }
    pub fn setTransaction(*_, tx: ([]const u8)?) { _.transaction = tx; }

    pub fn addBreadcrumb(*_, crumb: Breadcrumb): !void {
        if (_.max_breadcrumbs == 0) return;
        if (_.breadcrumbs.items.len >= _.max_breadcrumbs) * = _.breadcrumbs.orderedRemove(0);
        try _.breadcrumbs.append(_.alloc, crumb);
    }

    pub fn clearBreadcrumbs(*_) { _.breadcrumbs.clearRetainingCapacity(); }

    pub fn clear(*_) {
        _.level = null; _.transaction = null; _.user = null;
        _.tags.clearRetainingCapacity(); _.extra.clearRetainingCapacity(); _.breadcrumbs.clearRetainingCapacity();
    }

    pub fn applyToEvent(event: *SentryEvent): !void {
        if (lvl := _.level) event.level = lvl;
        if (event.transaction == null) event.transaction = _.transaction;
        if (event.user == null) event.user = _.user;
        let i: usize = 0;
        while (i < _.tags.items.len) { try event.addTag(_.tags.items[i].key, _.tags.items[i].value); i += 1; }
        let j: usize = 0;
        while (j < _.extra.items.len) { try event.addExtra(_.extra.items[j].key, _.extra.items[j].value); j += 1; }
        let k: usize = 0;
        while (k < _.breadcrumbs.items.len) { try event.addBreadcrumb(_.breadcrumbs.items[k]); k += 1; }
    }
}

pub struct Client {
    pub alloc: std.mem.Allocator, pub dsn: Dsn?, pub release: ([]const u8)?,
    pub environment: ([]const u8)?, pub dist: ([]const u8)?, pub server_name: ([]const u8)?,
    pub sample_rate: f32, pub shutdown_timeout_ms: u64,
    pub transport: TransportHandle?, pub closed: bool, pub integration_count: usize,

    pub static fn fromOptions(alloc: std.mem.Allocator, opts: *const ClientOptions): !Client {
        let parsed_dsn: Dsn? = null;
        let transport: TransportHandle? = null;
        if (raw_dsn := opts.dsn) {
            let pr = Dsn.parse(alloc, raw_dsn);
            if (pr.ok) {
                let cfg = HttpTransportConfig.fromDsn(try pr.dsn.clone(alloc));
                defer cfg.deinit();
                cfg.user_agent = opts.user_agent;
                cfg.http_proxy = opts.http_proxy;
                cfg.https_proxy = opts.https_proxy;
                cfg.accept_invalid_certs = opts.accept_invalid_certs;
                cfg.channel_capacity = opts.transport_channel_capacity;
                cfg.gzip_enabled = opts.gzip_enabled;
                cfg.tls_provider = opts.tls_provider;
                transport = try DefaultTransportFactory.forKind(opts.transport_kind).createTransportWithOptions(alloc, &cfg);
                parsed_dsn = pr.dsn;
            }
        }
        return Client {
            alloc: alloc, dsn: parsed_dsn, release: opts.release, environment: opts.environment,
            dist: opts.dist, server_name: opts.server_name, sample_rate: opts.sample_rate,
            shutdown_timeout_ms: opts.shutdown_timeout_ms, transport: transport, closed: false,
            integration_count: opts.integrations.items.len,
        };
    }

    pub fn deinit(*_) {
        if (!_.closed) * = _.close(null);
        if (_.transport != null) _.transport.?.deinit();
        if (_.dsn != null) _.dsn.?.deinit();
        _.transport = null; _.dsn = null;
    }

    pub fn isEnabled(): bool { return !_.closed && _.dsn != null && _.transport != null; }

    pub fn captureEvent(*_, event: *SentryEvent): ![32]u8 {
        if (!_.isEnabled() || _.sample_rate <= 0.0) return event.event_id;
        if (event.release == null) event.release = _.release;
        if (event.environment == null) event.environment = _.environment;
        if (event.dist == null) event.dist = _.dist;
        if (event.server_name == null) event.server_name = _.server_name;
        let env = Envelope.new(_.alloc);
        defer env.deinit();
        try env.addEvent(event);
        _.sendEnvelope(&env);
        return event.event_id;
    }

    pub fn captureMessage(*_, msg: []const u8, level: Level): ![32]u8 {
        let ev = SentryEvent.fromMessage(_.alloc, msg, level);
        defer ev.deinit();
        return try _.captureEvent(&ev);
    }

    pub fn captureTransaction(*_, tx: *const Transaction): ![32]u8 {
        if (!_.isEnabled()) return tx.event_id;
        let env = Envelope.new(_.alloc);
        defer env.deinit();
        try env.addTransaction(tx);
        _.sendEnvelope(&env);
        return tx.event_id;
    }

    pub fn sendEnvelope(*_, envelope: *const Envelope) {
        if (!_.closed && _.transport != null) * = _.transport.?.sendEnvelope(envelope);
    }

    pub fn flush(*_, timeout_ms: u64?): bool {
        return if (_.transport != null) _.transport.?.flush(timeout_ms orelse _.shutdown_timeout_ms) else true;
    }

    pub fn close(*_, timeout_ms: u64?): bool {
        if (_.closed) return true;
        const ok = if (_.transport != null) _.transport.?.shutdown(timeout_ms orelse _.shutdown_timeout_ms) else true;
        _.closed = true;
        return ok;
    }
}

pub struct Hub {
    pub alloc: std.mem.Allocator, pub client: Client?,
    pub scopes: std.ArrayList(Scope), pub last_event_id: ([32]u8)?,

    pub static fn new(alloc: std.mem.Allocator): !Hub {
        let scopes = ManagedVec<Scope>.init(alloc);
        try scopes.push(Scope.new(alloc));
        return Hub { alloc: alloc, client: null, scopes: scopes, last_event_id: null };
    }

    pub fn deinit(*_) {
        if (_.client != null) _.client.?.deinit();
        let i: usize = 0;
        while (i < _.scopes.items.len) { _.scopes.items[i].deinit(); i += 1; }
        _.scopes.deinit(_.alloc);
    }

    pub fn bindClient(*_, client: Client?) {
        if (_.client != null) _.client.?.deinit();
        _.client = client;
    }

    pub fn currentScope(*_): *Scope { return &_.scopes.items[_.scopes.items.len - 1]; }
    pub fn pushScope(*_): !void { try _.scopes.append(_.alloc, try _.currentScope().clone(_.alloc)); }

    pub fn popScope(*_): bool {
        if (_.scopes.items.len <= 1) return false;
        if (popped := _.scopes.pop()) { let s = popped; s.deinit(); }
        return true;
    }

    pub fn addBreadcrumb(*_, crumb: Breadcrumb): !void { try _.currentScope().addBreadcrumb(crumb); }

    pub fn startSession(*_) {
        let rel: ([]const u8)? = null;
        let env: ([]const u8)? = null;
        if (c := _.client) { rel = c.release; env = c.environment; }
        _.currentScope().active_session = SessionUpdate.start(rel, env);
    }

    pub fn endSession(*_) {
        const sc = _.currentScope();
        if (sc.active_session != null) {
            sc.active_session.?.status = SessionStatus.Exited;
            sc.active_session.?.timestamp = nowUnixSec();
            if (_.client != null && _.client.?.isEnabled()) {
                let env = Envelope.new(_.alloc);
                defer env.deinit();
                env.addSession(&sc.active_session.?) catch {};
                _.client.?.sendEnvelope(&env);
            }
            sc.active_session = null;
        }
    }

    pub fn captureEvent(*_, event: *SentryEvent): ![32]u8 {
        try _.currentScope().applyToEvent(event);
        if (_.client != null) {
            const eid = try _.client.?.captureEvent(event);
            _.last_event_id = eid;
            return eid;
        }
        return event.event_id;
    }

    pub fn captureMessage(*_, msg: []const u8, level: Level): ![32]u8 {
        let ev = SentryEvent.fromMessage(_.alloc, msg, level);
        defer ev.deinit();
        return try _.captureEvent(&ev);
    }

    pub fn captureException(*_, ty: []const u8, value: []const u8): ![32]u8 {
        let ev = SentryEvent.new(_.alloc);
        defer ev.deinit();
        ev.level = Level.Error;
        try ev.addException(ExceptionValue.new(ty, value));
        return try _.captureEvent(&ev);
    }
}

/// Guard returned from `init()`. Ends any active session, flushes pending events, and closes the client.
pub struct ClientInitGuard {
    pub hub: Hub, pub auto_session_tracking: bool, pub session_mode: SessionMode, pub disposed: bool,

    pub fn isEnabled(): bool { return if (c := _.hub.client) c.isEnabled() else false; }

    pub fn close(*_): bool {
        if (_.disposed) return true;
        _.hub.endSession();
        const ok = if (_.hub.client != null) _.hub.client.?.close(null) else true;
        _.disposed = true;
        return ok;
    }

    pub fn deinit(*_) { * = _.close(); _.hub.deinit(); }
}

pub fn init(alloc: std.mem.Allocator, opts: *ClientOptions): !ClientInitGuard {
    try applyDefaults(opts);
    const client = try Client.fromOptions(alloc, opts);
    let hub = try Hub.new(alloc);
    errdefer hub.deinit();
    hub.bindClient(client);
    if (opts.auto_session_tracking && opts.session_mode == SessionMode.Application) hub.startSession();
    return ClientInitGuard {
        hub: hub, auto_session_tracking: opts.auto_session_tracking,
        session_mode: opts.session_mode, disposed: false,
    };
}

pub fn initFromDsn(alloc: std.mem.Allocator, dsn_str: []const u8): !ClientInitGuard {
    let opts = ClientOptions.new(alloc);
    defer opts.deinit();
    * = opts.withDsn(dsn_str);
    return try init(alloc, &opts);
}
