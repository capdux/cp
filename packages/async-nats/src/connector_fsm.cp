// NATS Connector State Machine, Server Pool, TLS/WebSocket Options, and Reconnect Telemetry
const std = @import("std");
import { NatsErr } from "./errors.cp";

fn appendJsonStr(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: string): !void {
    out.append(alloc, '"')?;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c == '"') { out.appendSlice(alloc, "\\\"")?; }
        else if (c == '\\') { out.appendSlice(alloc, "\\\\")?; }
        else if (c == '\n') { out.appendSlice(alloc, "\\n")?; }
        else if (c == '\r') { out.appendSlice(alloc, "\\r")?; }
        else if (c == '\t') { out.appendSlice(alloc, "\\t")?; }
        else { out.append(alloc, c)?; }
        i += 1;
    }
    out.append(alloc, '"')?;
}

fn appendJsonI64(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: i64): !void {
    let buf: [32]u8 = [0; 32];
    const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch return NatsErr.OutOfMemory;
    out.appendSlice(alloc, s)?;
}

fn appendJsonU64(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: u64): !void {
    let buf: [32]u8 = [0; 32];
    const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch return NatsErr.OutOfMemory;
    out.appendSlice(alloc, s)?;
}

pub struct TlsConfigDto {
    pub tls_required: bool = false;
    pub tls_first: bool = false;
    pub ca_cert_path: string = "";
    pub client_cert_path: string = "";
    pub client_key_path: string = "";
    pub server_name: string = "";
    pub danger_accept_invalid_certs: bool = false;

    pub static fn init(): TlsConfigDto {
        return TlsConfigDto{};
    }

    pub fn withTlsRequired(*_, val: bool): *TlsConfigDto {
        _.tls_required = val;
        return _;
    }

    pub fn withTlsFirst(*_, val: bool): *TlsConfigDto {
        _.tls_first = val;
        return _;
    }

    pub fn withCaCertPath(*_, val: string): *TlsConfigDto {
        _.ca_cert_path = val;
        return _;
    }

    pub fn withClientCertPath(*_, val: string): *TlsConfigDto {
        _.client_cert_path = val;
        return _;
    }

    pub fn withClientKeyPath(*_, val: string): *TlsConfigDto {
        _.client_key_path = val;
        return _;
    }

    pub fn withServerName(*_, val: string): *TlsConfigDto {
        _.server_name = val;
        return _;
    }

    pub fn withDangerAcceptInvalidCerts(*_, val: bool): *TlsConfigDto {
        _.danger_accept_invalid_certs = val;
        return _;
    }

    pub fn eql(other: TlsConfigDto): bool {
        if (_.tls_required != other.tls_required) { return false; }
        if (_.tls_first != other.tls_first) { return false; }
        if (!std.mem.eql(u8, _.ca_cert_path, other.ca_cert_path)) { return false; }
        if (!std.mem.eql(u8, _.client_cert_path, other.client_cert_path)) { return false; }
        if (!std.mem.eql(u8, _.client_key_path, other.client_key_path)) { return false; }
        if (!std.mem.eql(u8, _.server_name, other.server_name)) { return false; }
        if (_.danger_accept_invalid_certs != other.danger_accept_invalid_certs) { return false; }
        return true;
    }

    pub fn validate(): !void {
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"tls_required\":")?;
        out.appendSlice(alloc, if (_.tls_required) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"tls_first\":")?;
        out.appendSlice(alloc, if (_.tls_first) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"ca_cert_path\":")?;
        appendJsonStr(alloc, &out, _.ca_cert_path)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"client_cert_path\":")?;
        appendJsonStr(alloc, &out, _.client_cert_path)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"client_key_path\":")?;
        appendJsonStr(alloc, &out, _.client_key_path)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"server_name\":")?;
        appendJsonStr(alloc, &out, _.server_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"danger_accept_invalid_certs\":")?;
        out.appendSlice(alloc, if (_.danger_accept_invalid_certs) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ReconnectConfigDto {
    pub max_reconnects: usize = 60;
    pub initial_delay_ms: u64 = 100;
    pub max_delay_ms: u64 = 4000;
    pub jitter_ms: u64 = 50;
    pub retry_on_initial_connect: bool = false;
    pub retain_servers_order: bool = false;
    pub ignore_discovered_servers: bool = false;

    pub static fn init(): ReconnectConfigDto {
        return ReconnectConfigDto{};
    }

    pub fn withMaxReconnects(*_, val: usize): *ReconnectConfigDto {
        _.max_reconnects = val;
        return _;
    }

    pub fn withInitialDelayMs(*_, val: u64): *ReconnectConfigDto {
        _.initial_delay_ms = val;
        return _;
    }

    pub fn withMaxDelayMs(*_, val: u64): *ReconnectConfigDto {
        _.max_delay_ms = val;
        return _;
    }

    pub fn withJitterMs(*_, val: u64): *ReconnectConfigDto {
        _.jitter_ms = val;
        return _;
    }

    pub fn withRetryOnInitialConnect(*_, val: bool): *ReconnectConfigDto {
        _.retry_on_initial_connect = val;
        return _;
    }

    pub fn withRetainServersOrder(*_, val: bool): *ReconnectConfigDto {
        _.retain_servers_order = val;
        return _;
    }

    pub fn withIgnoreDiscoveredServers(*_, val: bool): *ReconnectConfigDto {
        _.ignore_discovered_servers = val;
        return _;
    }

    pub fn eql(other: ReconnectConfigDto): bool {
        if (_.max_reconnects != other.max_reconnects) { return false; }
        if (_.initial_delay_ms != other.initial_delay_ms) { return false; }
        if (_.max_delay_ms != other.max_delay_ms) { return false; }
        if (_.jitter_ms != other.jitter_ms) { return false; }
        if (_.retry_on_initial_connect != other.retry_on_initial_connect) { return false; }
        if (_.retain_servers_order != other.retain_servers_order) { return false; }
        if (_.ignore_discovered_servers != other.ignore_discovered_servers) { return false; }
        return true;
    }

    pub fn validate(): !void {
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"max_reconnects\":")?;
        appendJsonU64(alloc, &out, _.max_reconnects as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"initial_delay_ms\":")?;
        appendJsonU64(alloc, &out, _.initial_delay_ms as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_delay_ms\":")?;
        appendJsonU64(alloc, &out, _.max_delay_ms as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"jitter_ms\":")?;
        appendJsonU64(alloc, &out, _.jitter_ms as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"retry_on_initial_connect\":")?;
        out.appendSlice(alloc, if (_.retry_on_initial_connect) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"retain_servers_order\":")?;
        out.appendSlice(alloc, if (_.retain_servers_order) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"ignore_discovered_servers\":")?;
        out.appendSlice(alloc, if (_.ignore_discovered_servers) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ServerPoolEntry {
    pub url: string = "";
    pub host: string = "127.0.0.1";
    pub port: u16 = 4222;
    pub discovered: bool = false;
    pub reconnect_attempts: usize = 0;
    pub last_attempt_ms: u64 = 0;
    pub is_tls: bool = false;
    pub is_ws: bool = false;

    pub static fn init(): ServerPoolEntry {
        return ServerPoolEntry{};
    }

    pub fn withUrl(*_, val: string): *ServerPoolEntry {
        _.url = val;
        return _;
    }

    pub fn withHost(*_, val: string): *ServerPoolEntry {
        _.host = val;
        return _;
    }

    pub fn withPort(*_, val: u16): *ServerPoolEntry {
        _.port = val;
        return _;
    }

    pub fn withDiscovered(*_, val: bool): *ServerPoolEntry {
        _.discovered = val;
        return _;
    }

    pub fn withReconnectAttempts(*_, val: usize): *ServerPoolEntry {
        _.reconnect_attempts = val;
        return _;
    }

    pub fn withLastAttemptMs(*_, val: u64): *ServerPoolEntry {
        _.last_attempt_ms = val;
        return _;
    }

    pub fn withIsTls(*_, val: bool): *ServerPoolEntry {
        _.is_tls = val;
        return _;
    }

    pub fn withIsWs(*_, val: bool): *ServerPoolEntry {
        _.is_ws = val;
        return _;
    }

    pub fn eql(other: ServerPoolEntry): bool {
        if (!std.mem.eql(u8, _.url, other.url)) { return false; }
        if (!std.mem.eql(u8, _.host, other.host)) { return false; }
        if (_.port != other.port) { return false; }
        if (_.discovered != other.discovered) { return false; }
        if (_.reconnect_attempts != other.reconnect_attempts) { return false; }
        if (_.last_attempt_ms != other.last_attempt_ms) { return false; }
        if (_.is_tls != other.is_tls) { return false; }
        if (_.is_ws != other.is_ws) { return false; }
        return true;
    }

    pub fn validate(): !void {
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"url\":")?;
        appendJsonStr(alloc, &out, _.url)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"host\":")?;
        appendJsonStr(alloc, &out, _.host)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"port\":")?;
        appendJsonU64(alloc, &out, _.port as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"discovered\":")?;
        out.appendSlice(alloc, if (_.discovered) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"reconnect_attempts\":")?;
        appendJsonU64(alloc, &out, _.reconnect_attempts as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"last_attempt_ms\":")?;
        appendJsonU64(alloc, &out, _.last_attempt_ms as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"is_tls\":")?;
        out.appendSlice(alloc, if (_.is_tls) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"is_ws\":")?;
        out.appendSlice(alloc, if (_.is_ws) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ConnectionMetrics {
    pub in_bytes: u64 = 0;
    pub out_bytes: u64 = 0;
    pub in_msgs: u64 = 0;
    pub out_msgs: u64 = 0;
    pub reconnects: u64 = 0;
    pub pings_sent: u64 = 0;
    pub pongs_received: u64 = 0;
    pub rtt_us: u64 = 0;
    pub flushes: u64 = 0;
    pub pending_bytes: usize = 0;

    pub static fn init(): ConnectionMetrics {
        return ConnectionMetrics{};
    }

    pub fn withInBytes(*_, val: u64): *ConnectionMetrics {
        _.in_bytes = val;
        return _;
    }

    pub fn withOutBytes(*_, val: u64): *ConnectionMetrics {
        _.out_bytes = val;
        return _;
    }

    pub fn withInMsgs(*_, val: u64): *ConnectionMetrics {
        _.in_msgs = val;
        return _;
    }

    pub fn withOutMsgs(*_, val: u64): *ConnectionMetrics {
        _.out_msgs = val;
        return _;
    }

    pub fn withReconnects(*_, val: u64): *ConnectionMetrics {
        _.reconnects = val;
        return _;
    }

    pub fn withPingsSent(*_, val: u64): *ConnectionMetrics {
        _.pings_sent = val;
        return _;
    }

    pub fn withPongsReceived(*_, val: u64): *ConnectionMetrics {
        _.pongs_received = val;
        return _;
    }

    pub fn withRttUs(*_, val: u64): *ConnectionMetrics {
        _.rtt_us = val;
        return _;
    }

    pub fn withFlushes(*_, val: u64): *ConnectionMetrics {
        _.flushes = val;
        return _;
    }

    pub fn withPendingBytes(*_, val: usize): *ConnectionMetrics {
        _.pending_bytes = val;
        return _;
    }

    pub fn eql(other: ConnectionMetrics): bool {
        if (_.in_bytes != other.in_bytes) { return false; }
        if (_.out_bytes != other.out_bytes) { return false; }
        if (_.in_msgs != other.in_msgs) { return false; }
        if (_.out_msgs != other.out_msgs) { return false; }
        if (_.reconnects != other.reconnects) { return false; }
        if (_.pings_sent != other.pings_sent) { return false; }
        if (_.pongs_received != other.pongs_received) { return false; }
        if (_.rtt_us != other.rtt_us) { return false; }
        if (_.flushes != other.flushes) { return false; }
        if (_.pending_bytes != other.pending_bytes) { return false; }
        return true;
    }

    pub fn validate(): !void {
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"in_bytes\":")?;
        appendJsonU64(alloc, &out, _.in_bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"out_bytes\":")?;
        appendJsonU64(alloc, &out, _.out_bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"in_msgs\":")?;
        appendJsonU64(alloc, &out, _.in_msgs as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"out_msgs\":")?;
        appendJsonU64(alloc, &out, _.out_msgs as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"reconnects\":")?;
        appendJsonU64(alloc, &out, _.reconnects as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"pings_sent\":")?;
        appendJsonU64(alloc, &out, _.pings_sent as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"pongs_received\":")?;
        appendJsonU64(alloc, &out, _.pongs_received as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"rtt_us\":")?;
        appendJsonU64(alloc, &out, _.rtt_us as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"flushes\":")?;
        appendJsonU64(alloc, &out, _.flushes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"pending_bytes\":")?;
        appendJsonU64(alloc, &out, _.pending_bytes as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ClientCapabilities {
    pub headers: bool = true;
    pub no_responders: bool = true;
    pub echo: bool = true;
    pub verbose: bool = false;
    pub pedantic: bool = false;
    pub jetstream: bool = true;
    pub max_payload: usize = 1048576;
    pub protocol_version: u8 = 1;

    pub static fn init(): ClientCapabilities {
        return ClientCapabilities{};
    }

    pub fn withHeaders(*_, val: bool): *ClientCapabilities {
        _.headers = val;
        return _;
    }

    pub fn withNoResponders(*_, val: bool): *ClientCapabilities {
        _.no_responders = val;
        return _;
    }

    pub fn withEcho(*_, val: bool): *ClientCapabilities {
        _.echo = val;
        return _;
    }

    pub fn withVerbose(*_, val: bool): *ClientCapabilities {
        _.verbose = val;
        return _;
    }

    pub fn withPedantic(*_, val: bool): *ClientCapabilities {
        _.pedantic = val;
        return _;
    }

    pub fn withJetstream(*_, val: bool): *ClientCapabilities {
        _.jetstream = val;
        return _;
    }

    pub fn withMaxPayload(*_, val: usize): *ClientCapabilities {
        _.max_payload = val;
        return _;
    }

    pub fn withProtocolVersion(*_, val: u8): *ClientCapabilities {
        _.protocol_version = val;
        return _;
    }

    pub fn eql(other: ClientCapabilities): bool {
        if (_.headers != other.headers) { return false; }
        if (_.no_responders != other.no_responders) { return false; }
        if (_.echo != other.echo) { return false; }
        if (_.verbose != other.verbose) { return false; }
        if (_.pedantic != other.pedantic) { return false; }
        if (_.jetstream != other.jetstream) { return false; }
        if (_.max_payload != other.max_payload) { return false; }
        if (_.protocol_version != other.protocol_version) { return false; }
        return true;
    }

    pub fn validate(): !void {
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"headers\":")?;
        out.appendSlice(alloc, if (_.headers) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"no_responders\":")?;
        out.appendSlice(alloc, if (_.no_responders) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"echo\":")?;
        out.appendSlice(alloc, if (_.echo) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"verbose\":")?;
        out.appendSlice(alloc, if (_.verbose) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"pedantic\":")?;
        out.appendSlice(alloc, if (_.pedantic) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"jetstream\":")?;
        out.appendSlice(alloc, if (_.jetstream) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_payload\":")?;
        appendJsonU64(alloc, &out, _.max_payload as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"protocol_version\":")?;
        appendJsonU64(alloc, &out, _.protocol_version as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct SlowConsumerConfig {
    pub max_pending_msgs: usize = 65536;
    pub max_pending_bytes: usize = 67108864;
    pub dropped_msgs: u64 = 0;
    pub dropped_bytes: u64 = 0;

    pub static fn init(): SlowConsumerConfig {
        return SlowConsumerConfig{};
    }

    pub fn withMaxPendingMsgs(*_, val: usize): *SlowConsumerConfig {
        _.max_pending_msgs = val;
        return _;
    }

    pub fn withMaxPendingBytes(*_, val: usize): *SlowConsumerConfig {
        _.max_pending_bytes = val;
        return _;
    }

    pub fn withDroppedMsgs(*_, val: u64): *SlowConsumerConfig {
        _.dropped_msgs = val;
        return _;
    }

    pub fn withDroppedBytes(*_, val: u64): *SlowConsumerConfig {
        _.dropped_bytes = val;
        return _;
    }

    pub fn eql(other: SlowConsumerConfig): bool {
        if (_.max_pending_msgs != other.max_pending_msgs) { return false; }
        if (_.max_pending_bytes != other.max_pending_bytes) { return false; }
        if (_.dropped_msgs != other.dropped_msgs) { return false; }
        if (_.dropped_bytes != other.dropped_bytes) { return false; }
        return true;
    }

    pub fn validate(): !void {
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"max_pending_msgs\":")?;
        appendJsonU64(alloc, &out, _.max_pending_msgs as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_pending_bytes\":")?;
        appendJsonU64(alloc, &out, _.max_pending_bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"dropped_msgs\":")?;
        appendJsonU64(alloc, &out, _.dropped_msgs as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"dropped_bytes\":")?;
        appendJsonU64(alloc, &out, _.dropped_bytes as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct DrainState {
    pub draining: bool = false;
    pub subs_unsubscribed: usize = 0;
    pub pending_flushed: bool = false;
    pub timeout_ms: u64 = 30000;
    pub completed: bool = false;

    pub static fn init(): DrainState {
        return DrainState{};
    }

    pub fn withDraining(*_, val: bool): *DrainState {
        _.draining = val;
        return _;
    }

    pub fn withSubsUnsubscribed(*_, val: usize): *DrainState {
        _.subs_unsubscribed = val;
        return _;
    }

    pub fn withPendingFlushed(*_, val: bool): *DrainState {
        _.pending_flushed = val;
        return _;
    }

    pub fn withTimeoutMs(*_, val: u64): *DrainState {
        _.timeout_ms = val;
        return _;
    }

    pub fn withCompleted(*_, val: bool): *DrainState {
        _.completed = val;
        return _;
    }

    pub fn eql(other: DrainState): bool {
        if (_.draining != other.draining) { return false; }
        if (_.subs_unsubscribed != other.subs_unsubscribed) { return false; }
        if (_.pending_flushed != other.pending_flushed) { return false; }
        if (_.timeout_ms != other.timeout_ms) { return false; }
        if (_.completed != other.completed) { return false; }
        return true;
    }

    pub fn validate(): !void {
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"draining\":")?;
        out.appendSlice(alloc, if (_.draining) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"subs_unsubscribed\":")?;
        appendJsonU64(alloc, &out, _.subs_unsubscribed as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"pending_flushed\":")?;
        out.appendSlice(alloc, if (_.pending_flushed) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"timeout_ms\":")?;
        appendJsonU64(alloc, &out, _.timeout_ms as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"completed\":")?;
        out.appendSlice(alloc, if (_.completed) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct WebSocketFrameConfig {
    pub mask_client_frames: bool = true;
    pub max_frame_size: usize = 16777216;
    pub ping_interval_ms: u64 = 30000;
    pub subprotocol: string = "nats";

    pub static fn init(): WebSocketFrameConfig {
        return WebSocketFrameConfig{};
    }

    pub fn withMaskClientFrames(*_, val: bool): *WebSocketFrameConfig {
        _.mask_client_frames = val;
        return _;
    }

    pub fn withMaxFrameSize(*_, val: usize): *WebSocketFrameConfig {
        _.max_frame_size = val;
        return _;
    }

    pub fn withPingIntervalMs(*_, val: u64): *WebSocketFrameConfig {
        _.ping_interval_ms = val;
        return _;
    }

    pub fn withSubprotocol(*_, val: string): *WebSocketFrameConfig {
        _.subprotocol = val;
        return _;
    }

    pub fn eql(other: WebSocketFrameConfig): bool {
        if (_.mask_client_frames != other.mask_client_frames) { return false; }
        if (_.max_frame_size != other.max_frame_size) { return false; }
        if (_.ping_interval_ms != other.ping_interval_ms) { return false; }
        if (!std.mem.eql(u8, _.subprotocol, other.subprotocol)) { return false; }
        return true;
    }

    pub fn validate(): !void {
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"mask_client_frames\":")?;
        out.appendSlice(alloc, if (_.mask_client_frames) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_frame_size\":")?;
        appendJsonU64(alloc, &out, _.max_frame_size as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"ping_interval_ms\":")?;
        appendJsonU64(alloc, &out, _.ping_interval_ms as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"subprotocol\":")?;
        appendJsonStr(alloc, &out, _.subprotocol)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

