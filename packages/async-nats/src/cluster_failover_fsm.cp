// NATS Cluster Topology Discovery, Failover ServerPool, Leafnode Routing, and Reconnect FSM
const std = @import("std");
import { NatsErr } from "./errors.cp";

fn pushJsonStr(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: string): !void {
    out.append(alloc, '"')?;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c == '"') { out.appendSlice(alloc, "\\\"")?; }
        else if (c == '\\') { out.appendSlice(alloc, "\\\\")?; }
        else if (c == '\n') { out.appendSlice(alloc, "\\n")?; }
        else if (c == '\r') { out.appendSlice(alloc, "\\r")?; }
        else { out.append(alloc, c)?; }
        i += 1;
    }
    out.append(alloc, '"')?;
}

fn pushJsonU64(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: u64): !void {
    let buf: [32]u8 = [0; 32];
    const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch return NatsErr.OutOfMemory;
    out.appendSlice(alloc, s)?;
}

fn pushJsonI64(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: i64): !void {
    let buf: [32]u8 = [0; 32];
    const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch return NatsErr.OutOfMemory;
    out.appendSlice(alloc, s)?;
}

pub struct ClusterNodeRecord {
    pub server_id: string = "";
    pub server_name: string = "";
    pub url: string = "";
    pub cluster_name: string = "";
    pub is_leaf: bool = false;
    pub is_gateway: bool = false;
    pub rtt_us: u64 = 0;
    pub consecutive_failures: usize = 0;
    pub reachable: bool = true;

    pub static fn init(): ClusterNodeRecord { return ClusterNodeRecord{}; }

    pub fn setServerId(*_, val: string): *ClusterNodeRecord {
        _.server_id = val;
        return _;
    }

    pub fn getServerId(): string {
        return _.server_id;
    }

    pub fn setServerName(*_, val: string): *ClusterNodeRecord {
        _.server_name = val;
        return _;
    }

    pub fn getServerName(): string {
        return _.server_name;
    }

    pub fn setUrl(*_, val: string): *ClusterNodeRecord {
        _.url = val;
        return _;
    }

    pub fn getUrl(): string {
        return _.url;
    }

    pub fn setClusterName(*_, val: string): *ClusterNodeRecord {
        _.cluster_name = val;
        return _;
    }

    pub fn getClusterName(): string {
        return _.cluster_name;
    }

    pub fn setIsLeaf(*_, val: bool): *ClusterNodeRecord {
        _.is_leaf = val;
        return _;
    }

    pub fn getIsLeaf(): bool {
        return _.is_leaf;
    }

    pub fn setIsGateway(*_, val: bool): *ClusterNodeRecord {
        _.is_gateway = val;
        return _;
    }

    pub fn getIsGateway(): bool {
        return _.is_gateway;
    }

    pub fn setRttUs(*_, val: u64): *ClusterNodeRecord {
        _.rtt_us = val;
        return _;
    }

    pub fn getRttUs(): u64 {
        return _.rtt_us;
    }

    pub fn setConsecutiveFailures(*_, val: usize): *ClusterNodeRecord {
        _.consecutive_failures = val;
        return _;
    }

    pub fn getConsecutiveFailures(): usize {
        return _.consecutive_failures;
    }

    pub fn setReachable(*_, val: bool): *ClusterNodeRecord {
        _.reachable = val;
        return _;
    }

    pub fn getReachable(): bool {
        return _.reachable;
    }

    pub fn reset(*_) {
        _.server_id = "";
        _.server_name = "";
        _.url = "";
        _.cluster_name = "";
        _.is_leaf = false;
        _.is_gateway = false;
        _.rtt_us = 0;
        _.consecutive_failures = 0;
        _.reachable = true;
    }

    pub fn eql(other: ClusterNodeRecord): bool {
        if (!std.mem.eql(u8, _.server_id, other.server_id)) { return false; }
        if (!std.mem.eql(u8, _.server_name, other.server_name)) { return false; }
        if (!std.mem.eql(u8, _.url, other.url)) { return false; }
        if (!std.mem.eql(u8, _.cluster_name, other.cluster_name)) { return false; }
        if (_.is_leaf != other.is_leaf) { return false; }
        if (_.is_gateway != other.is_gateway) { return false; }
        if (_.rtt_us != other.rtt_us) { return false; }
        if (_.consecutive_failures != other.consecutive_failures) { return false; }
        if (_.reachable != other.reachable) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"server_id\":")?;
        pushJsonStr(alloc, &out, _.server_id)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"server_name\":")?;
        pushJsonStr(alloc, &out, _.server_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"url\":")?;
        pushJsonStr(alloc, &out, _.url)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"cluster_name\":")?;
        pushJsonStr(alloc, &out, _.cluster_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"is_leaf\":")?;
        out.appendSlice(alloc, if (_.is_leaf) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"is_gateway\":")?;
        out.appendSlice(alloc, if (_.is_gateway) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"rtt_us\":")?;
        pushJsonU64(alloc, &out, _.rtt_us as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"consecutive_failures\":")?;
        pushJsonU64(alloc, &out, _.consecutive_failures as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"reachable\":")?;
        out.appendSlice(alloc, if (_.reachable) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct FailoverPolicy {
    pub max_reconnects: usize = 60;
    pub base_backoff_ms: u64 = 100;
    pub max_backoff_ms: u64 = 4000;
    pub shuffle_servers: bool = true;
    pub prefer_same_zone: bool = false;
    pub zone_name: string = "";

    pub static fn init(): FailoverPolicy { return FailoverPolicy{}; }

    pub fn setMaxReconnects(*_, val: usize): *FailoverPolicy {
        _.max_reconnects = val;
        return _;
    }

    pub fn getMaxReconnects(): usize {
        return _.max_reconnects;
    }

    pub fn setBaseBackoffMs(*_, val: u64): *FailoverPolicy {
        _.base_backoff_ms = val;
        return _;
    }

    pub fn getBaseBackoffMs(): u64 {
        return _.base_backoff_ms;
    }

    pub fn setMaxBackoffMs(*_, val: u64): *FailoverPolicy {
        _.max_backoff_ms = val;
        return _;
    }

    pub fn getMaxBackoffMs(): u64 {
        return _.max_backoff_ms;
    }

    pub fn setShuffleServers(*_, val: bool): *FailoverPolicy {
        _.shuffle_servers = val;
        return _;
    }

    pub fn getShuffleServers(): bool {
        return _.shuffle_servers;
    }

    pub fn setPreferSameZone(*_, val: bool): *FailoverPolicy {
        _.prefer_same_zone = val;
        return _;
    }

    pub fn getPreferSameZone(): bool {
        return _.prefer_same_zone;
    }

    pub fn setZoneName(*_, val: string): *FailoverPolicy {
        _.zone_name = val;
        return _;
    }

    pub fn getZoneName(): string {
        return _.zone_name;
    }

    pub fn reset(*_) {
        _.max_reconnects = 60;
        _.base_backoff_ms = 100;
        _.max_backoff_ms = 4000;
        _.shuffle_servers = true;
        _.prefer_same_zone = false;
        _.zone_name = "";
    }

    pub fn eql(other: FailoverPolicy): bool {
        if (_.max_reconnects != other.max_reconnects) { return false; }
        if (_.base_backoff_ms != other.base_backoff_ms) { return false; }
        if (_.max_backoff_ms != other.max_backoff_ms) { return false; }
        if (_.shuffle_servers != other.shuffle_servers) { return false; }
        if (_.prefer_same_zone != other.prefer_same_zone) { return false; }
        if (!std.mem.eql(u8, _.zone_name, other.zone_name)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"max_reconnects\":")?;
        pushJsonU64(alloc, &out, _.max_reconnects as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"base_backoff_ms\":")?;
        pushJsonU64(alloc, &out, _.base_backoff_ms as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_backoff_ms\":")?;
        pushJsonU64(alloc, &out, _.max_backoff_ms as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"shuffle_servers\":")?;
        out.appendSlice(alloc, if (_.shuffle_servers) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"prefer_same_zone\":")?;
        out.appendSlice(alloc, if (_.prefer_same_zone) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"zone_name\":")?;
        pushJsonStr(alloc, &out, _.zone_name)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ClusterTopologySnapshot {
    pub cluster_name: string = "";
    pub known_servers: usize = 0;
    pub discovered_servers: usize = 0;
    pub active_server_idx: usize = 0;
    pub failover_count: u64 = 0;
    pub topology_version: u64 = 0;

    pub static fn init(): ClusterTopologySnapshot { return ClusterTopologySnapshot{}; }

    pub fn setClusterName(*_, val: string): *ClusterTopologySnapshot {
        _.cluster_name = val;
        return _;
    }

    pub fn getClusterName(): string {
        return _.cluster_name;
    }

    pub fn setKnownServers(*_, val: usize): *ClusterTopologySnapshot {
        _.known_servers = val;
        return _;
    }

    pub fn getKnownServers(): usize {
        return _.known_servers;
    }

    pub fn setDiscoveredServers(*_, val: usize): *ClusterTopologySnapshot {
        _.discovered_servers = val;
        return _;
    }

    pub fn getDiscoveredServers(): usize {
        return _.discovered_servers;
    }

    pub fn setActiveServerIdx(*_, val: usize): *ClusterTopologySnapshot {
        _.active_server_idx = val;
        return _;
    }

    pub fn getActiveServerIdx(): usize {
        return _.active_server_idx;
    }

    pub fn setFailoverCount(*_, val: u64): *ClusterTopologySnapshot {
        _.failover_count = val;
        return _;
    }

    pub fn getFailoverCount(): u64 {
        return _.failover_count;
    }

    pub fn setTopologyVersion(*_, val: u64): *ClusterTopologySnapshot {
        _.topology_version = val;
        return _;
    }

    pub fn getTopologyVersion(): u64 {
        return _.topology_version;
    }

    pub fn reset(*_) {
        _.cluster_name = "";
        _.known_servers = 0;
        _.discovered_servers = 0;
        _.active_server_idx = 0;
        _.failover_count = 0;
        _.topology_version = 0;
    }

    pub fn eql(other: ClusterTopologySnapshot): bool {
        if (!std.mem.eql(u8, _.cluster_name, other.cluster_name)) { return false; }
        if (_.known_servers != other.known_servers) { return false; }
        if (_.discovered_servers != other.discovered_servers) { return false; }
        if (_.active_server_idx != other.active_server_idx) { return false; }
        if (_.failover_count != other.failover_count) { return false; }
        if (_.topology_version != other.topology_version) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"cluster_name\":")?;
        pushJsonStr(alloc, &out, _.cluster_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"known_servers\":")?;
        pushJsonU64(alloc, &out, _.known_servers as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"discovered_servers\":")?;
        pushJsonU64(alloc, &out, _.discovered_servers as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"active_server_idx\":")?;
        pushJsonU64(alloc, &out, _.active_server_idx as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"failover_count\":")?;
        pushJsonU64(alloc, &out, _.failover_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"topology_version\":")?;
        pushJsonU64(alloc, &out, _.topology_version as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct LeafnodeBridgeConfig {
    pub hub_url: string = "";
    pub domain: string = "";
    pub account: string = "";
    pub tls_required: bool = true;
    pub compression: bool = false;

    pub static fn init(): LeafnodeBridgeConfig { return LeafnodeBridgeConfig{}; }

    pub fn setHubUrl(*_, val: string): *LeafnodeBridgeConfig {
        _.hub_url = val;
        return _;
    }

    pub fn getHubUrl(): string {
        return _.hub_url;
    }

    pub fn setDomain(*_, val: string): *LeafnodeBridgeConfig {
        _.domain = val;
        return _;
    }

    pub fn getDomain(): string {
        return _.domain;
    }

    pub fn setAccount(*_, val: string): *LeafnodeBridgeConfig {
        _.account = val;
        return _;
    }

    pub fn getAccount(): string {
        return _.account;
    }

    pub fn setTlsRequired(*_, val: bool): *LeafnodeBridgeConfig {
        _.tls_required = val;
        return _;
    }

    pub fn getTlsRequired(): bool {
        return _.tls_required;
    }

    pub fn setCompression(*_, val: bool): *LeafnodeBridgeConfig {
        _.compression = val;
        return _;
    }

    pub fn getCompression(): bool {
        return _.compression;
    }

    pub fn reset(*_) {
        _.hub_url = "";
        _.domain = "";
        _.account = "";
        _.tls_required = true;
        _.compression = false;
    }

    pub fn eql(other: LeafnodeBridgeConfig): bool {
        if (!std.mem.eql(u8, _.hub_url, other.hub_url)) { return false; }
        if (!std.mem.eql(u8, _.domain, other.domain)) { return false; }
        if (!std.mem.eql(u8, _.account, other.account)) { return false; }
        if (_.tls_required != other.tls_required) { return false; }
        if (_.compression != other.compression) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"hub_url\":")?;
        pushJsonStr(alloc, &out, _.hub_url)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"domain\":")?;
        pushJsonStr(alloc, &out, _.domain)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"account\":")?;
        pushJsonStr(alloc, &out, _.account)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"tls_required\":")?;
        out.appendSlice(alloc, if (_.tls_required) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"compression\":")?;
        out.appendSlice(alloc, if (_.compression) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct GatewayRouteConfig {
    pub gateway_name: string = "";
    pub remote_cluster: string = "";
    pub remote_url: string = "";
    pub rtt_us: u64 = 0;
    pub active: bool = true;

    pub static fn init(): GatewayRouteConfig { return GatewayRouteConfig{}; }

    pub fn setGatewayName(*_, val: string): *GatewayRouteConfig {
        _.gateway_name = val;
        return _;
    }

    pub fn getGatewayName(): string {
        return _.gateway_name;
    }

    pub fn setRemoteCluster(*_, val: string): *GatewayRouteConfig {
        _.remote_cluster = val;
        return _;
    }

    pub fn getRemoteCluster(): string {
        return _.remote_cluster;
    }

    pub fn setRemoteUrl(*_, val: string): *GatewayRouteConfig {
        _.remote_url = val;
        return _;
    }

    pub fn getRemoteUrl(): string {
        return _.remote_url;
    }

    pub fn setRttUs(*_, val: u64): *GatewayRouteConfig {
        _.rtt_us = val;
        return _;
    }

    pub fn getRttUs(): u64 {
        return _.rtt_us;
    }

    pub fn setActive(*_, val: bool): *GatewayRouteConfig {
        _.active = val;
        return _;
    }

    pub fn getActive(): bool {
        return _.active;
    }

    pub fn reset(*_) {
        _.gateway_name = "";
        _.remote_cluster = "";
        _.remote_url = "";
        _.rtt_us = 0;
        _.active = true;
    }

    pub fn eql(other: GatewayRouteConfig): bool {
        if (!std.mem.eql(u8, _.gateway_name, other.gateway_name)) { return false; }
        if (!std.mem.eql(u8, _.remote_cluster, other.remote_cluster)) { return false; }
        if (!std.mem.eql(u8, _.remote_url, other.remote_url)) { return false; }
        if (_.rtt_us != other.rtt_us) { return false; }
        if (_.active != other.active) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"gateway_name\":")?;
        pushJsonStr(alloc, &out, _.gateway_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"remote_cluster\":")?;
        pushJsonStr(alloc, &out, _.remote_cluster)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"remote_url\":")?;
        pushJsonStr(alloc, &out, _.remote_url)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"rtt_us\":")?;
        pushJsonU64(alloc, &out, _.rtt_us as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"active\":")?;
        out.appendSlice(alloc, if (_.active) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct JetStreamDomainRoute {
    pub domain: string = "";
    pub api_prefix: string = "$JS.API";
    pub deliver_prefix: string = "";
    pub hub_domain: string = "";
    pub is_leaf: bool = false;

    pub static fn init(): JetStreamDomainRoute { return JetStreamDomainRoute{}; }

    pub fn setDomain(*_, val: string): *JetStreamDomainRoute {
        _.domain = val;
        return _;
    }

    pub fn getDomain(): string {
        return _.domain;
    }

    pub fn setApiPrefix(*_, val: string): *JetStreamDomainRoute {
        _.api_prefix = val;
        return _;
    }

    pub fn getApiPrefix(): string {
        return _.api_prefix;
    }

    pub fn setDeliverPrefix(*_, val: string): *JetStreamDomainRoute {
        _.deliver_prefix = val;
        return _;
    }

    pub fn getDeliverPrefix(): string {
        return _.deliver_prefix;
    }

    pub fn setHubDomain(*_, val: string): *JetStreamDomainRoute {
        _.hub_domain = val;
        return _;
    }

    pub fn getHubDomain(): string {
        return _.hub_domain;
    }

    pub fn setIsLeaf(*_, val: bool): *JetStreamDomainRoute {
        _.is_leaf = val;
        return _;
    }

    pub fn getIsLeaf(): bool {
        return _.is_leaf;
    }

    pub fn reset(*_) {
        _.domain = "";
        _.api_prefix = "$JS.API";
        _.deliver_prefix = "";
        _.hub_domain = "";
        _.is_leaf = false;
    }

    pub fn eql(other: JetStreamDomainRoute): bool {
        if (!std.mem.eql(u8, _.domain, other.domain)) { return false; }
        if (!std.mem.eql(u8, _.api_prefix, other.api_prefix)) { return false; }
        if (!std.mem.eql(u8, _.deliver_prefix, other.deliver_prefix)) { return false; }
        if (!std.mem.eql(u8, _.hub_domain, other.hub_domain)) { return false; }
        if (_.is_leaf != other.is_leaf) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"domain\":")?;
        pushJsonStr(alloc, &out, _.domain)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"api_prefix\":")?;
        pushJsonStr(alloc, &out, _.api_prefix)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"deliver_prefix\":")?;
        pushJsonStr(alloc, &out, _.deliver_prefix)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"hub_domain\":")?;
        pushJsonStr(alloc, &out, _.hub_domain)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"is_leaf\":")?;
        out.appendSlice(alloc, if (_.is_leaf) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ClientSessionAudit {
    pub client_id: u64 = 0;
    pub client_name: string = "";
    pub connected_server: string = "";
    pub connected_at_ms: u64 = 0;
    pub reconnects: u64 = 0;
    pub subs_count: usize = 0;

    pub static fn init(): ClientSessionAudit { return ClientSessionAudit{}; }

    pub fn setClientId(*_, val: u64): *ClientSessionAudit {
        _.client_id = val;
        return _;
    }

    pub fn getClientId(): u64 {
        return _.client_id;
    }

    pub fn setClientName(*_, val: string): *ClientSessionAudit {
        _.client_name = val;
        return _;
    }

    pub fn getClientName(): string {
        return _.client_name;
    }

    pub fn setConnectedServer(*_, val: string): *ClientSessionAudit {
        _.connected_server = val;
        return _;
    }

    pub fn getConnectedServer(): string {
        return _.connected_server;
    }

    pub fn setConnectedAtMs(*_, val: u64): *ClientSessionAudit {
        _.connected_at_ms = val;
        return _;
    }

    pub fn getConnectedAtMs(): u64 {
        return _.connected_at_ms;
    }

    pub fn setReconnects(*_, val: u64): *ClientSessionAudit {
        _.reconnects = val;
        return _;
    }

    pub fn getReconnects(): u64 {
        return _.reconnects;
    }

    pub fn setSubsCount(*_, val: usize): *ClientSessionAudit {
        _.subs_count = val;
        return _;
    }

    pub fn getSubsCount(): usize {
        return _.subs_count;
    }

    pub fn reset(*_) {
        _.client_id = 0;
        _.client_name = "";
        _.connected_server = "";
        _.connected_at_ms = 0;
        _.reconnects = 0;
        _.subs_count = 0;
    }

    pub fn eql(other: ClientSessionAudit): bool {
        if (_.client_id != other.client_id) { return false; }
        if (!std.mem.eql(u8, _.client_name, other.client_name)) { return false; }
        if (!std.mem.eql(u8, _.connected_server, other.connected_server)) { return false; }
        if (_.connected_at_ms != other.connected_at_ms) { return false; }
        if (_.reconnects != other.reconnects) { return false; }
        if (_.subs_count != other.subs_count) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"client_id\":")?;
        pushJsonU64(alloc, &out, _.client_id as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"client_name\":")?;
        pushJsonStr(alloc, &out, _.client_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"connected_server\":")?;
        pushJsonStr(alloc, &out, _.connected_server)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"connected_at_ms\":")?;
        pushJsonU64(alloc, &out, _.connected_at_ms as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"reconnects\":")?;
        pushJsonU64(alloc, &out, _.reconnects as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"subs_count\":")?;
        pushJsonU64(alloc, &out, _.subs_count as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct BackpressureState {
    pub pending_write_bytes: usize = 0;
    pub high_watermark_bytes: usize = 1048576;
    pub low_watermark_bytes: usize = 262144;
    pub paused: bool = false;
    pub pause_events: u64 = 0;

    pub static fn init(): BackpressureState { return BackpressureState{}; }

    pub fn setPendingWriteBytes(*_, val: usize): *BackpressureState {
        _.pending_write_bytes = val;
        return _;
    }

    pub fn getPendingWriteBytes(): usize {
        return _.pending_write_bytes;
    }

    pub fn setHighWatermarkBytes(*_, val: usize): *BackpressureState {
        _.high_watermark_bytes = val;
        return _;
    }

    pub fn getHighWatermarkBytes(): usize {
        return _.high_watermark_bytes;
    }

    pub fn setLowWatermarkBytes(*_, val: usize): *BackpressureState {
        _.low_watermark_bytes = val;
        return _;
    }

    pub fn getLowWatermarkBytes(): usize {
        return _.low_watermark_bytes;
    }

    pub fn setPaused(*_, val: bool): *BackpressureState {
        _.paused = val;
        return _;
    }

    pub fn getPaused(): bool {
        return _.paused;
    }

    pub fn setPauseEvents(*_, val: u64): *BackpressureState {
        _.pause_events = val;
        return _;
    }

    pub fn getPauseEvents(): u64 {
        return _.pause_events;
    }

    pub fn reset(*_) {
        _.pending_write_bytes = 0;
        _.high_watermark_bytes = 1048576;
        _.low_watermark_bytes = 262144;
        _.paused = false;
        _.pause_events = 0;
    }

    pub fn eql(other: BackpressureState): bool {
        if (_.pending_write_bytes != other.pending_write_bytes) { return false; }
        if (_.high_watermark_bytes != other.high_watermark_bytes) { return false; }
        if (_.low_watermark_bytes != other.low_watermark_bytes) { return false; }
        if (_.paused != other.paused) { return false; }
        if (_.pause_events != other.pause_events) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"pending_write_bytes\":")?;
        pushJsonU64(alloc, &out, _.pending_write_bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"high_watermark_bytes\":")?;
        pushJsonU64(alloc, &out, _.high_watermark_bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"low_watermark_bytes\":")?;
        pushJsonU64(alloc, &out, _.low_watermark_bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"paused\":")?;
        out.appendSlice(alloc, if (_.paused) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"pause_events\":")?;
        pushJsonU64(alloc, &out, _.pause_events as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

