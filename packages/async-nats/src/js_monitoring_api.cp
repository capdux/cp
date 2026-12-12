// NATS $SYS Monitoring & Telemetry DTOs (Varz, Connz, Routez, Subsz, Gatewayz, Leafz, Jsz, Raftz)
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

pub struct ServerVarzDto {
    pub server_id: string = "";
    pub server_name: string = "";
    pub version: string = "2.10.0";
    pub proto: i32 = 1;
    pub cores: usize = 1;
    pub mem_bytes: u64 = 0;
    pub connections: usize = 0;
    pub total_connections: u64 = 0;
    pub routes: usize = 0;
    pub remotes: usize = 0;
    pub leafnodes: usize = 0;
    pub in_msgs: u64 = 0;
    pub out_msgs: u64 = 0;
    pub in_bytes: u64 = 0;
    pub out_bytes: u64 = 0;
    pub slow_consumers: u64 = 0;
    pub subscriptions: u32 = 0;
    pub uptime_secs: u64 = 0;

    pub static fn init(): ServerVarzDto { return ServerVarzDto{}; }

    pub fn setServerId(*_, val: string): *ServerVarzDto {
        _.server_id = val;
        return _;
    }

    pub fn getServerId(): string {
        return _.server_id;
    }

    pub fn setServerName(*_, val: string): *ServerVarzDto {
        _.server_name = val;
        return _;
    }

    pub fn getServerName(): string {
        return _.server_name;
    }

    pub fn setVersion(*_, val: string): *ServerVarzDto {
        _.version = val;
        return _;
    }

    pub fn getVersion(): string {
        return _.version;
    }

    pub fn setProto(*_, val: i32): *ServerVarzDto {
        _.proto = val;
        return _;
    }

    pub fn getProto(): i32 {
        return _.proto;
    }

    pub fn setCores(*_, val: usize): *ServerVarzDto {
        _.cores = val;
        return _;
    }

    pub fn getCores(): usize {
        return _.cores;
    }

    pub fn setMemBytes(*_, val: u64): *ServerVarzDto {
        _.mem_bytes = val;
        return _;
    }

    pub fn getMemBytes(): u64 {
        return _.mem_bytes;
    }

    pub fn setConnections(*_, val: usize): *ServerVarzDto {
        _.connections = val;
        return _;
    }

    pub fn getConnections(): usize {
        return _.connections;
    }

    pub fn setTotalConnections(*_, val: u64): *ServerVarzDto {
        _.total_connections = val;
        return _;
    }

    pub fn getTotalConnections(): u64 {
        return _.total_connections;
    }

    pub fn setRoutes(*_, val: usize): *ServerVarzDto {
        _.routes = val;
        return _;
    }

    pub fn getRoutes(): usize {
        return _.routes;
    }

    pub fn setRemotes(*_, val: usize): *ServerVarzDto {
        _.remotes = val;
        return _;
    }

    pub fn getRemotes(): usize {
        return _.remotes;
    }

    pub fn setLeafnodes(*_, val: usize): *ServerVarzDto {
        _.leafnodes = val;
        return _;
    }

    pub fn getLeafnodes(): usize {
        return _.leafnodes;
    }

    pub fn setInMsgs(*_, val: u64): *ServerVarzDto {
        _.in_msgs = val;
        return _;
    }

    pub fn getInMsgs(): u64 {
        return _.in_msgs;
    }

    pub fn setOutMsgs(*_, val: u64): *ServerVarzDto {
        _.out_msgs = val;
        return _;
    }

    pub fn getOutMsgs(): u64 {
        return _.out_msgs;
    }

    pub fn setInBytes(*_, val: u64): *ServerVarzDto {
        _.in_bytes = val;
        return _;
    }

    pub fn getInBytes(): u64 {
        return _.in_bytes;
    }

    pub fn setOutBytes(*_, val: u64): *ServerVarzDto {
        _.out_bytes = val;
        return _;
    }

    pub fn getOutBytes(): u64 {
        return _.out_bytes;
    }

    pub fn setSlowConsumers(*_, val: u64): *ServerVarzDto {
        _.slow_consumers = val;
        return _;
    }

    pub fn getSlowConsumers(): u64 {
        return _.slow_consumers;
    }

    pub fn setSubscriptions(*_, val: u32): *ServerVarzDto {
        _.subscriptions = val;
        return _;
    }

    pub fn getSubscriptions(): u32 {
        return _.subscriptions;
    }

    pub fn setUptimeSecs(*_, val: u64): *ServerVarzDto {
        _.uptime_secs = val;
        return _;
    }

    pub fn getUptimeSecs(): u64 {
        return _.uptime_secs;
    }

    pub fn reset(*_) {
        _.server_id = "";
        _.server_name = "";
        _.version = "2.10.0";
        _.proto = 1;
        _.cores = 1;
        _.mem_bytes = 0;
        _.connections = 0;
        _.total_connections = 0;
        _.routes = 0;
        _.remotes = 0;
        _.leafnodes = 0;
        _.in_msgs = 0;
        _.out_msgs = 0;
        _.in_bytes = 0;
        _.out_bytes = 0;
        _.slow_consumers = 0;
        _.subscriptions = 0;
        _.uptime_secs = 0;
    }

    pub fn eql(other: ServerVarzDto): bool {
        if (!std.mem.eql(u8, _.server_id, other.server_id)) { return false; }
        if (!std.mem.eql(u8, _.server_name, other.server_name)) { return false; }
        if (!std.mem.eql(u8, _.version, other.version)) { return false; }
        if (_.proto != other.proto) { return false; }
        if (_.cores != other.cores) { return false; }
        if (_.mem_bytes != other.mem_bytes) { return false; }
        if (_.connections != other.connections) { return false; }
        if (_.total_connections != other.total_connections) { return false; }
        if (_.routes != other.routes) { return false; }
        if (_.remotes != other.remotes) { return false; }
        if (_.leafnodes != other.leafnodes) { return false; }
        if (_.in_msgs != other.in_msgs) { return false; }
        if (_.out_msgs != other.out_msgs) { return false; }
        if (_.in_bytes != other.in_bytes) { return false; }
        if (_.out_bytes != other.out_bytes) { return false; }
        if (_.slow_consumers != other.slow_consumers) { return false; }
        if (_.subscriptions != other.subscriptions) { return false; }
        if (_.uptime_secs != other.uptime_secs) { return false; }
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
        out.appendSlice(alloc, "\"version\":")?;
        pushJsonStr(alloc, &out, _.version)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"proto\":")?;
        pushJsonI64(alloc, &out, _.proto as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"cores\":")?;
        pushJsonU64(alloc, &out, _.cores as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"mem_bytes\":")?;
        pushJsonU64(alloc, &out, _.mem_bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"connections\":")?;
        pushJsonU64(alloc, &out, _.connections as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"total_connections\":")?;
        pushJsonU64(alloc, &out, _.total_connections as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"routes\":")?;
        pushJsonU64(alloc, &out, _.routes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"remotes\":")?;
        pushJsonU64(alloc, &out, _.remotes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"leafnodes\":")?;
        pushJsonU64(alloc, &out, _.leafnodes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"in_msgs\":")?;
        pushJsonU64(alloc, &out, _.in_msgs as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"out_msgs\":")?;
        pushJsonU64(alloc, &out, _.out_msgs as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"in_bytes\":")?;
        pushJsonU64(alloc, &out, _.in_bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"out_bytes\":")?;
        pushJsonU64(alloc, &out, _.out_bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"slow_consumers\":")?;
        pushJsonU64(alloc, &out, _.slow_consumers as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"subscriptions\":")?;
        pushJsonU64(alloc, &out, _.subscriptions as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"uptime_secs\":")?;
        pushJsonU64(alloc, &out, _.uptime_secs as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ServerConnInfoDto {
    pub cid: u64 = 0;
    pub kind: string = "Client";
    pub ip: string = "127.0.0.1";
    pub port: u16 = 0;
    pub name: string = "";
    pub lang: string = "cp";
    pub version: string = "0.53.0";
    pub account: string = "$G";
    pub in_msgs: u64 = 0;
    pub out_msgs: u64 = 0;
    pub in_bytes: u64 = 0;
    pub out_bytes: u64 = 0;
    pub pending_bytes: usize = 0;
    pub subscriptions: u32 = 0;
    pub rtt_us: u64 = 0;

    pub static fn init(): ServerConnInfoDto { return ServerConnInfoDto{}; }

    pub fn setCid(*_, val: u64): *ServerConnInfoDto {
        _.cid = val;
        return _;
    }

    pub fn getCid(): u64 {
        return _.cid;
    }

    pub fn setKind(*_, val: string): *ServerConnInfoDto {
        _.kind = val;
        return _;
    }

    pub fn getKind(): string {
        return _.kind;
    }

    pub fn setIp(*_, val: string): *ServerConnInfoDto {
        _.ip = val;
        return _;
    }

    pub fn getIp(): string {
        return _.ip;
    }

    pub fn setPort(*_, val: u16): *ServerConnInfoDto {
        _.port = val;
        return _;
    }

    pub fn getPort(): u16 {
        return _.port;
    }

    pub fn setName(*_, val: string): *ServerConnInfoDto {
        _.name = val;
        return _;
    }

    pub fn getName(): string {
        return _.name;
    }

    pub fn setLang(*_, val: string): *ServerConnInfoDto {
        _.lang = val;
        return _;
    }

    pub fn getLang(): string {
        return _.lang;
    }

    pub fn setVersion(*_, val: string): *ServerConnInfoDto {
        _.version = val;
        return _;
    }

    pub fn getVersion(): string {
        return _.version;
    }

    pub fn setAccount(*_, val: string): *ServerConnInfoDto {
        _.account = val;
        return _;
    }

    pub fn getAccount(): string {
        return _.account;
    }

    pub fn setInMsgs(*_, val: u64): *ServerConnInfoDto {
        _.in_msgs = val;
        return _;
    }

    pub fn getInMsgs(): u64 {
        return _.in_msgs;
    }

    pub fn setOutMsgs(*_, val: u64): *ServerConnInfoDto {
        _.out_msgs = val;
        return _;
    }

    pub fn getOutMsgs(): u64 {
        return _.out_msgs;
    }

    pub fn setInBytes(*_, val: u64): *ServerConnInfoDto {
        _.in_bytes = val;
        return _;
    }

    pub fn getInBytes(): u64 {
        return _.in_bytes;
    }

    pub fn setOutBytes(*_, val: u64): *ServerConnInfoDto {
        _.out_bytes = val;
        return _;
    }

    pub fn getOutBytes(): u64 {
        return _.out_bytes;
    }

    pub fn setPendingBytes(*_, val: usize): *ServerConnInfoDto {
        _.pending_bytes = val;
        return _;
    }

    pub fn getPendingBytes(): usize {
        return _.pending_bytes;
    }

    pub fn setSubscriptions(*_, val: u32): *ServerConnInfoDto {
        _.subscriptions = val;
        return _;
    }

    pub fn getSubscriptions(): u32 {
        return _.subscriptions;
    }

    pub fn setRttUs(*_, val: u64): *ServerConnInfoDto {
        _.rtt_us = val;
        return _;
    }

    pub fn getRttUs(): u64 {
        return _.rtt_us;
    }

    pub fn reset(*_) {
        _.cid = 0;
        _.kind = "Client";
        _.ip = "127.0.0.1";
        _.port = 0;
        _.name = "";
        _.lang = "cp";
        _.version = "0.53.0";
        _.account = "$G";
        _.in_msgs = 0;
        _.out_msgs = 0;
        _.in_bytes = 0;
        _.out_bytes = 0;
        _.pending_bytes = 0;
        _.subscriptions = 0;
        _.rtt_us = 0;
    }

    pub fn eql(other: ServerConnInfoDto): bool {
        if (_.cid != other.cid) { return false; }
        if (!std.mem.eql(u8, _.kind, other.kind)) { return false; }
        if (!std.mem.eql(u8, _.ip, other.ip)) { return false; }
        if (_.port != other.port) { return false; }
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (!std.mem.eql(u8, _.lang, other.lang)) { return false; }
        if (!std.mem.eql(u8, _.version, other.version)) { return false; }
        if (!std.mem.eql(u8, _.account, other.account)) { return false; }
        if (_.in_msgs != other.in_msgs) { return false; }
        if (_.out_msgs != other.out_msgs) { return false; }
        if (_.in_bytes != other.in_bytes) { return false; }
        if (_.out_bytes != other.out_bytes) { return false; }
        if (_.pending_bytes != other.pending_bytes) { return false; }
        if (_.subscriptions != other.subscriptions) { return false; }
        if (_.rtt_us != other.rtt_us) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"cid\":")?;
        pushJsonU64(alloc, &out, _.cid as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"kind\":")?;
        pushJsonStr(alloc, &out, _.kind)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"ip\":")?;
        pushJsonStr(alloc, &out, _.ip)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"port\":")?;
        pushJsonU64(alloc, &out, _.port as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"name\":")?;
        pushJsonStr(alloc, &out, _.name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"lang\":")?;
        pushJsonStr(alloc, &out, _.lang)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"version\":")?;
        pushJsonStr(alloc, &out, _.version)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"account\":")?;
        pushJsonStr(alloc, &out, _.account)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"in_msgs\":")?;
        pushJsonU64(alloc, &out, _.in_msgs as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"out_msgs\":")?;
        pushJsonU64(alloc, &out, _.out_msgs as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"in_bytes\":")?;
        pushJsonU64(alloc, &out, _.in_bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"out_bytes\":")?;
        pushJsonU64(alloc, &out, _.out_bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"pending_bytes\":")?;
        pushJsonU64(alloc, &out, _.pending_bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"subscriptions\":")?;
        pushJsonU64(alloc, &out, _.subscriptions as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"rtt_us\":")?;
        pushJsonU64(alloc, &out, _.rtt_us as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ServerSubszDto {
    pub num_subscriptions: u32 = 0;
    pub num_cache: u32 = 0;
    pub num_inserts: u64 = 0;
    pub num_removes: u64 = 0;
    pub num_matches: u64 = 0;
    pub cache_hit_rate_bps: u32 = 0;
    pub max_fanout: u32 = 0;
    pub avg_fanout_x100: u32 = 0;

    pub static fn init(): ServerSubszDto { return ServerSubszDto{}; }

    pub fn setNumSubscriptions(*_, val: u32): *ServerSubszDto {
        _.num_subscriptions = val;
        return _;
    }

    pub fn getNumSubscriptions(): u32 {
        return _.num_subscriptions;
    }

    pub fn setNumCache(*_, val: u32): *ServerSubszDto {
        _.num_cache = val;
        return _;
    }

    pub fn getNumCache(): u32 {
        return _.num_cache;
    }

    pub fn setNumInserts(*_, val: u64): *ServerSubszDto {
        _.num_inserts = val;
        return _;
    }

    pub fn getNumInserts(): u64 {
        return _.num_inserts;
    }

    pub fn setNumRemoves(*_, val: u64): *ServerSubszDto {
        _.num_removes = val;
        return _;
    }

    pub fn getNumRemoves(): u64 {
        return _.num_removes;
    }

    pub fn setNumMatches(*_, val: u64): *ServerSubszDto {
        _.num_matches = val;
        return _;
    }

    pub fn getNumMatches(): u64 {
        return _.num_matches;
    }

    pub fn setCacheHitRateBps(*_, val: u32): *ServerSubszDto {
        _.cache_hit_rate_bps = val;
        return _;
    }

    pub fn getCacheHitRateBps(): u32 {
        return _.cache_hit_rate_bps;
    }

    pub fn setMaxFanout(*_, val: u32): *ServerSubszDto {
        _.max_fanout = val;
        return _;
    }

    pub fn getMaxFanout(): u32 {
        return _.max_fanout;
    }

    pub fn setAvgFanoutX100(*_, val: u32): *ServerSubszDto {
        _.avg_fanout_x100 = val;
        return _;
    }

    pub fn getAvgFanoutX100(): u32 {
        return _.avg_fanout_x100;
    }

    pub fn reset(*_) {
        _.num_subscriptions = 0;
        _.num_cache = 0;
        _.num_inserts = 0;
        _.num_removes = 0;
        _.num_matches = 0;
        _.cache_hit_rate_bps = 0;
        _.max_fanout = 0;
        _.avg_fanout_x100 = 0;
    }

    pub fn eql(other: ServerSubszDto): bool {
        if (_.num_subscriptions != other.num_subscriptions) { return false; }
        if (_.num_cache != other.num_cache) { return false; }
        if (_.num_inserts != other.num_inserts) { return false; }
        if (_.num_removes != other.num_removes) { return false; }
        if (_.num_matches != other.num_matches) { return false; }
        if (_.cache_hit_rate_bps != other.cache_hit_rate_bps) { return false; }
        if (_.max_fanout != other.max_fanout) { return false; }
        if (_.avg_fanout_x100 != other.avg_fanout_x100) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"num_subscriptions\":")?;
        pushJsonU64(alloc, &out, _.num_subscriptions as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"num_cache\":")?;
        pushJsonU64(alloc, &out, _.num_cache as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"num_inserts\":")?;
        pushJsonU64(alloc, &out, _.num_inserts as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"num_removes\":")?;
        pushJsonU64(alloc, &out, _.num_removes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"num_matches\":")?;
        pushJsonU64(alloc, &out, _.num_matches as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"cache_hit_rate_bps\":")?;
        pushJsonU64(alloc, &out, _.cache_hit_rate_bps as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_fanout\":")?;
        pushJsonU64(alloc, &out, _.max_fanout as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"avg_fanout_x100\":")?;
        pushJsonU64(alloc, &out, _.avg_fanout_x100 as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ServerRouteInfoDto {
    pub rid: u64 = 0;
    pub remote_id: string = "";
    pub remote_name: string = "";
    pub ip: string = "";
    pub port: u16 = 6222;
    pub pending_size: usize = 0;
    pub in_msgs: u64 = 0;
    pub out_msgs: u64 = 0;
    pub in_bytes: u64 = 0;
    pub out_bytes: u64 = 0;
    pub subscriptions: u32 = 0;

    pub static fn init(): ServerRouteInfoDto { return ServerRouteInfoDto{}; }

    pub fn setRid(*_, val: u64): *ServerRouteInfoDto {
        _.rid = val;
        return _;
    }

    pub fn getRid(): u64 {
        return _.rid;
    }

    pub fn setRemoteId(*_, val: string): *ServerRouteInfoDto {
        _.remote_id = val;
        return _;
    }

    pub fn getRemoteId(): string {
        return _.remote_id;
    }

    pub fn setRemoteName(*_, val: string): *ServerRouteInfoDto {
        _.remote_name = val;
        return _;
    }

    pub fn getRemoteName(): string {
        return _.remote_name;
    }

    pub fn setIp(*_, val: string): *ServerRouteInfoDto {
        _.ip = val;
        return _;
    }

    pub fn getIp(): string {
        return _.ip;
    }

    pub fn setPort(*_, val: u16): *ServerRouteInfoDto {
        _.port = val;
        return _;
    }

    pub fn getPort(): u16 {
        return _.port;
    }

    pub fn setPendingSize(*_, val: usize): *ServerRouteInfoDto {
        _.pending_size = val;
        return _;
    }

    pub fn getPendingSize(): usize {
        return _.pending_size;
    }

    pub fn setInMsgs(*_, val: u64): *ServerRouteInfoDto {
        _.in_msgs = val;
        return _;
    }

    pub fn getInMsgs(): u64 {
        return _.in_msgs;
    }

    pub fn setOutMsgs(*_, val: u64): *ServerRouteInfoDto {
        _.out_msgs = val;
        return _;
    }

    pub fn getOutMsgs(): u64 {
        return _.out_msgs;
    }

    pub fn setInBytes(*_, val: u64): *ServerRouteInfoDto {
        _.in_bytes = val;
        return _;
    }

    pub fn getInBytes(): u64 {
        return _.in_bytes;
    }

    pub fn setOutBytes(*_, val: u64): *ServerRouteInfoDto {
        _.out_bytes = val;
        return _;
    }

    pub fn getOutBytes(): u64 {
        return _.out_bytes;
    }

    pub fn setSubscriptions(*_, val: u32): *ServerRouteInfoDto {
        _.subscriptions = val;
        return _;
    }

    pub fn getSubscriptions(): u32 {
        return _.subscriptions;
    }

    pub fn reset(*_) {
        _.rid = 0;
        _.remote_id = "";
        _.remote_name = "";
        _.ip = "";
        _.port = 6222;
        _.pending_size = 0;
        _.in_msgs = 0;
        _.out_msgs = 0;
        _.in_bytes = 0;
        _.out_bytes = 0;
        _.subscriptions = 0;
    }

    pub fn eql(other: ServerRouteInfoDto): bool {
        if (_.rid != other.rid) { return false; }
        if (!std.mem.eql(u8, _.remote_id, other.remote_id)) { return false; }
        if (!std.mem.eql(u8, _.remote_name, other.remote_name)) { return false; }
        if (!std.mem.eql(u8, _.ip, other.ip)) { return false; }
        if (_.port != other.port) { return false; }
        if (_.pending_size != other.pending_size) { return false; }
        if (_.in_msgs != other.in_msgs) { return false; }
        if (_.out_msgs != other.out_msgs) { return false; }
        if (_.in_bytes != other.in_bytes) { return false; }
        if (_.out_bytes != other.out_bytes) { return false; }
        if (_.subscriptions != other.subscriptions) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"rid\":")?;
        pushJsonU64(alloc, &out, _.rid as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"remote_id\":")?;
        pushJsonStr(alloc, &out, _.remote_id)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"remote_name\":")?;
        pushJsonStr(alloc, &out, _.remote_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"ip\":")?;
        pushJsonStr(alloc, &out, _.ip)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"port\":")?;
        pushJsonU64(alloc, &out, _.port as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"pending_size\":")?;
        pushJsonU64(alloc, &out, _.pending_size as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"in_msgs\":")?;
        pushJsonU64(alloc, &out, _.in_msgs as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"out_msgs\":")?;
        pushJsonU64(alloc, &out, _.out_msgs as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"in_bytes\":")?;
        pushJsonU64(alloc, &out, _.in_bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"out_bytes\":")?;
        pushJsonU64(alloc, &out, _.out_bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"subscriptions\":")?;
        pushJsonU64(alloc, &out, _.subscriptions as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct JetStreamServerJszDto {
    pub server_id: string = "";
    pub cluster_name: string = "";
    pub memory_bytes: u64 = 0;
    pub storage_bytes: u64 = 0;
    pub reserved_memory: u64 = 0;
    pub reserved_storage: u64 = 0;
    pub accounts: usize = 0;
    pub streams: usize = 0;
    pub consumers: usize = 0;
    pub messages: u64 = 0;
    pub bytes: u64 = 0;
    pub api_total: u64 = 0;
    pub api_errors: u64 = 0;
    pub ha_assets: usize = 0;
    pub meta_leader: string = "";

    pub static fn init(): JetStreamServerJszDto { return JetStreamServerJszDto{}; }

    pub fn setServerId(*_, val: string): *JetStreamServerJszDto {
        _.server_id = val;
        return _;
    }

    pub fn getServerId(): string {
        return _.server_id;
    }

    pub fn setClusterName(*_, val: string): *JetStreamServerJszDto {
        _.cluster_name = val;
        return _;
    }

    pub fn getClusterName(): string {
        return _.cluster_name;
    }

    pub fn setMemoryBytes(*_, val: u64): *JetStreamServerJszDto {
        _.memory_bytes = val;
        return _;
    }

    pub fn getMemoryBytes(): u64 {
        return _.memory_bytes;
    }

    pub fn setStorageBytes(*_, val: u64): *JetStreamServerJszDto {
        _.storage_bytes = val;
        return _;
    }

    pub fn getStorageBytes(): u64 {
        return _.storage_bytes;
    }

    pub fn setReservedMemory(*_, val: u64): *JetStreamServerJszDto {
        _.reserved_memory = val;
        return _;
    }

    pub fn getReservedMemory(): u64 {
        return _.reserved_memory;
    }

    pub fn setReservedStorage(*_, val: u64): *JetStreamServerJszDto {
        _.reserved_storage = val;
        return _;
    }

    pub fn getReservedStorage(): u64 {
        return _.reserved_storage;
    }

    pub fn setAccounts(*_, val: usize): *JetStreamServerJszDto {
        _.accounts = val;
        return _;
    }

    pub fn getAccounts(): usize {
        return _.accounts;
    }

    pub fn setStreams(*_, val: usize): *JetStreamServerJszDto {
        _.streams = val;
        return _;
    }

    pub fn getStreams(): usize {
        return _.streams;
    }

    pub fn setConsumers(*_, val: usize): *JetStreamServerJszDto {
        _.consumers = val;
        return _;
    }

    pub fn getConsumers(): usize {
        return _.consumers;
    }

    pub fn setMessages(*_, val: u64): *JetStreamServerJszDto {
        _.messages = val;
        return _;
    }

    pub fn getMessages(): u64 {
        return _.messages;
    }

    pub fn setBytes(*_, val: u64): *JetStreamServerJszDto {
        _.bytes = val;
        return _;
    }

    pub fn getBytes(): u64 {
        return _.bytes;
    }

    pub fn setApiTotal(*_, val: u64): *JetStreamServerJszDto {
        _.api_total = val;
        return _;
    }

    pub fn getApiTotal(): u64 {
        return _.api_total;
    }

    pub fn setApiErrors(*_, val: u64): *JetStreamServerJszDto {
        _.api_errors = val;
        return _;
    }

    pub fn getApiErrors(): u64 {
        return _.api_errors;
    }

    pub fn setHaAssets(*_, val: usize): *JetStreamServerJszDto {
        _.ha_assets = val;
        return _;
    }

    pub fn getHaAssets(): usize {
        return _.ha_assets;
    }

    pub fn setMetaLeader(*_, val: string): *JetStreamServerJszDto {
        _.meta_leader = val;
        return _;
    }

    pub fn getMetaLeader(): string {
        return _.meta_leader;
    }

    pub fn reset(*_) {
        _.server_id = "";
        _.cluster_name = "";
        _.memory_bytes = 0;
        _.storage_bytes = 0;
        _.reserved_memory = 0;
        _.reserved_storage = 0;
        _.accounts = 0;
        _.streams = 0;
        _.consumers = 0;
        _.messages = 0;
        _.bytes = 0;
        _.api_total = 0;
        _.api_errors = 0;
        _.ha_assets = 0;
        _.meta_leader = "";
    }

    pub fn eql(other: JetStreamServerJszDto): bool {
        if (!std.mem.eql(u8, _.server_id, other.server_id)) { return false; }
        if (!std.mem.eql(u8, _.cluster_name, other.cluster_name)) { return false; }
        if (_.memory_bytes != other.memory_bytes) { return false; }
        if (_.storage_bytes != other.storage_bytes) { return false; }
        if (_.reserved_memory != other.reserved_memory) { return false; }
        if (_.reserved_storage != other.reserved_storage) { return false; }
        if (_.accounts != other.accounts) { return false; }
        if (_.streams != other.streams) { return false; }
        if (_.consumers != other.consumers) { return false; }
        if (_.messages != other.messages) { return false; }
        if (_.bytes != other.bytes) { return false; }
        if (_.api_total != other.api_total) { return false; }
        if (_.api_errors != other.api_errors) { return false; }
        if (_.ha_assets != other.ha_assets) { return false; }
        if (!std.mem.eql(u8, _.meta_leader, other.meta_leader)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"server_id\":")?;
        pushJsonStr(alloc, &out, _.server_id)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"cluster_name\":")?;
        pushJsonStr(alloc, &out, _.cluster_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"memory_bytes\":")?;
        pushJsonU64(alloc, &out, _.memory_bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"storage_bytes\":")?;
        pushJsonU64(alloc, &out, _.storage_bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"reserved_memory\":")?;
        pushJsonU64(alloc, &out, _.reserved_memory as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"reserved_storage\":")?;
        pushJsonU64(alloc, &out, _.reserved_storage as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"accounts\":")?;
        pushJsonU64(alloc, &out, _.accounts as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"streams\":")?;
        pushJsonU64(alloc, &out, _.streams as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"consumers\":")?;
        pushJsonU64(alloc, &out, _.consumers as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"messages\":")?;
        pushJsonU64(alloc, &out, _.messages as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"bytes\":")?;
        pushJsonU64(alloc, &out, _.bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"api_total\":")?;
        pushJsonU64(alloc, &out, _.api_total as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"api_errors\":")?;
        pushJsonU64(alloc, &out, _.api_errors as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"ha_assets\":")?;
        pushJsonU64(alloc, &out, _.ha_assets as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"meta_leader\":")?;
        pushJsonStr(alloc, &out, _.meta_leader)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct RaftGroupStatusDto {
    pub group_name: string = "";
    pub leader: string = "";
    pub term: u64 = 0;
    pub commit_index: u64 = 0;
    pub applied_index: u64 = 0;
    pub peers: usize = 3;
    pub quorum: bool = true;
    pub catching_up: bool = false;

    pub static fn init(): RaftGroupStatusDto { return RaftGroupStatusDto{}; }

    pub fn setGroupName(*_, val: string): *RaftGroupStatusDto {
        _.group_name = val;
        return _;
    }

    pub fn getGroupName(): string {
        return _.group_name;
    }

    pub fn setLeader(*_, val: string): *RaftGroupStatusDto {
        _.leader = val;
        return _;
    }

    pub fn getLeader(): string {
        return _.leader;
    }

    pub fn setTerm(*_, val: u64): *RaftGroupStatusDto {
        _.term = val;
        return _;
    }

    pub fn getTerm(): u64 {
        return _.term;
    }

    pub fn setCommitIndex(*_, val: u64): *RaftGroupStatusDto {
        _.commit_index = val;
        return _;
    }

    pub fn getCommitIndex(): u64 {
        return _.commit_index;
    }

    pub fn setAppliedIndex(*_, val: u64): *RaftGroupStatusDto {
        _.applied_index = val;
        return _;
    }

    pub fn getAppliedIndex(): u64 {
        return _.applied_index;
    }

    pub fn setPeers(*_, val: usize): *RaftGroupStatusDto {
        _.peers = val;
        return _;
    }

    pub fn getPeers(): usize {
        return _.peers;
    }

    pub fn setQuorum(*_, val: bool): *RaftGroupStatusDto {
        _.quorum = val;
        return _;
    }

    pub fn getQuorum(): bool {
        return _.quorum;
    }

    pub fn setCatchingUp(*_, val: bool): *RaftGroupStatusDto {
        _.catching_up = val;
        return _;
    }

    pub fn getCatchingUp(): bool {
        return _.catching_up;
    }

    pub fn reset(*_) {
        _.group_name = "";
        _.leader = "";
        _.term = 0;
        _.commit_index = 0;
        _.applied_index = 0;
        _.peers = 3;
        _.quorum = true;
        _.catching_up = false;
    }

    pub fn eql(other: RaftGroupStatusDto): bool {
        if (!std.mem.eql(u8, _.group_name, other.group_name)) { return false; }
        if (!std.mem.eql(u8, _.leader, other.leader)) { return false; }
        if (_.term != other.term) { return false; }
        if (_.commit_index != other.commit_index) { return false; }
        if (_.applied_index != other.applied_index) { return false; }
        if (_.peers != other.peers) { return false; }
        if (_.quorum != other.quorum) { return false; }
        if (_.catching_up != other.catching_up) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"group_name\":")?;
        pushJsonStr(alloc, &out, _.group_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"leader\":")?;
        pushJsonStr(alloc, &out, _.leader)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"term\":")?;
        pushJsonU64(alloc, &out, _.term as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"commit_index\":")?;
        pushJsonU64(alloc, &out, _.commit_index as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"applied_index\":")?;
        pushJsonU64(alloc, &out, _.applied_index as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"peers\":")?;
        pushJsonU64(alloc, &out, _.peers as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"quorum\":")?;
        out.appendSlice(alloc, if (_.quorum) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"catching_up\":")?;
        out.appendSlice(alloc, if (_.catching_up) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct SysAccountStatzDto {
    pub account: string = "";
    pub conns: usize = 0;
    pub leafnodes: usize = 0;
    pub total_conns: u64 = 0;
    pub num_subs: u32 = 0;
    pub sent_msgs: u64 = 0;
    pub sent_bytes: u64 = 0;
    pub recv_msgs: u64 = 0;
    pub recv_bytes: u64 = 0;
    pub slow_consumers: u64 = 0;

    pub static fn init(): SysAccountStatzDto { return SysAccountStatzDto{}; }

    pub fn setAccount(*_, val: string): *SysAccountStatzDto {
        _.account = val;
        return _;
    }

    pub fn getAccount(): string {
        return _.account;
    }

    pub fn setConns(*_, val: usize): *SysAccountStatzDto {
        _.conns = val;
        return _;
    }

    pub fn getConns(): usize {
        return _.conns;
    }

    pub fn setLeafnodes(*_, val: usize): *SysAccountStatzDto {
        _.leafnodes = val;
        return _;
    }

    pub fn getLeafnodes(): usize {
        return _.leafnodes;
    }

    pub fn setTotalConns(*_, val: u64): *SysAccountStatzDto {
        _.total_conns = val;
        return _;
    }

    pub fn getTotalConns(): u64 {
        return _.total_conns;
    }

    pub fn setNumSubs(*_, val: u32): *SysAccountStatzDto {
        _.num_subs = val;
        return _;
    }

    pub fn getNumSubs(): u32 {
        return _.num_subs;
    }

    pub fn setSentMsgs(*_, val: u64): *SysAccountStatzDto {
        _.sent_msgs = val;
        return _;
    }

    pub fn getSentMsgs(): u64 {
        return _.sent_msgs;
    }

    pub fn setSentBytes(*_, val: u64): *SysAccountStatzDto {
        _.sent_bytes = val;
        return _;
    }

    pub fn getSentBytes(): u64 {
        return _.sent_bytes;
    }

    pub fn setRecvMsgs(*_, val: u64): *SysAccountStatzDto {
        _.recv_msgs = val;
        return _;
    }

    pub fn getRecvMsgs(): u64 {
        return _.recv_msgs;
    }

    pub fn setRecvBytes(*_, val: u64): *SysAccountStatzDto {
        _.recv_bytes = val;
        return _;
    }

    pub fn getRecvBytes(): u64 {
        return _.recv_bytes;
    }

    pub fn setSlowConsumers(*_, val: u64): *SysAccountStatzDto {
        _.slow_consumers = val;
        return _;
    }

    pub fn getSlowConsumers(): u64 {
        return _.slow_consumers;
    }

    pub fn reset(*_) {
        _.account = "";
        _.conns = 0;
        _.leafnodes = 0;
        _.total_conns = 0;
        _.num_subs = 0;
        _.sent_msgs = 0;
        _.sent_bytes = 0;
        _.recv_msgs = 0;
        _.recv_bytes = 0;
        _.slow_consumers = 0;
    }

    pub fn eql(other: SysAccountStatzDto): bool {
        if (!std.mem.eql(u8, _.account, other.account)) { return false; }
        if (_.conns != other.conns) { return false; }
        if (_.leafnodes != other.leafnodes) { return false; }
        if (_.total_conns != other.total_conns) { return false; }
        if (_.num_subs != other.num_subs) { return false; }
        if (_.sent_msgs != other.sent_msgs) { return false; }
        if (_.sent_bytes != other.sent_bytes) { return false; }
        if (_.recv_msgs != other.recv_msgs) { return false; }
        if (_.recv_bytes != other.recv_bytes) { return false; }
        if (_.slow_consumers != other.slow_consumers) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"account\":")?;
        pushJsonStr(alloc, &out, _.account)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"conns\":")?;
        pushJsonU64(alloc, &out, _.conns as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"leafnodes\":")?;
        pushJsonU64(alloc, &out, _.leafnodes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"total_conns\":")?;
        pushJsonU64(alloc, &out, _.total_conns as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"num_subs\":")?;
        pushJsonU64(alloc, &out, _.num_subs as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"sent_msgs\":")?;
        pushJsonU64(alloc, &out, _.sent_msgs as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"sent_bytes\":")?;
        pushJsonU64(alloc, &out, _.sent_bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"recv_msgs\":")?;
        pushJsonU64(alloc, &out, _.recv_msgs as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"recv_bytes\":")?;
        pushJsonU64(alloc, &out, _.recv_bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"slow_consumers\":")?;
        pushJsonU64(alloc, &out, _.slow_consumers as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct SysHealthzDto {
    pub status: string = "ok";
    pub js_enabled: bool = true;
    pub js_meta_ok: bool = true;
    pub accounts_ok: bool = true;
    pub streams_ok: bool = true;
    pub consumers_ok: bool = true;

    pub static fn init(): SysHealthzDto { return SysHealthzDto{}; }

    pub fn setStatus(*_, val: string): *SysHealthzDto {
        _.status = val;
        return _;
    }

    pub fn getStatus(): string {
        return _.status;
    }

    pub fn setJsEnabled(*_, val: bool): *SysHealthzDto {
        _.js_enabled = val;
        return _;
    }

    pub fn getJsEnabled(): bool {
        return _.js_enabled;
    }

    pub fn setJsMetaOk(*_, val: bool): *SysHealthzDto {
        _.js_meta_ok = val;
        return _;
    }

    pub fn getJsMetaOk(): bool {
        return _.js_meta_ok;
    }

    pub fn setAccountsOk(*_, val: bool): *SysHealthzDto {
        _.accounts_ok = val;
        return _;
    }

    pub fn getAccountsOk(): bool {
        return _.accounts_ok;
    }

    pub fn setStreamsOk(*_, val: bool): *SysHealthzDto {
        _.streams_ok = val;
        return _;
    }

    pub fn getStreamsOk(): bool {
        return _.streams_ok;
    }

    pub fn setConsumersOk(*_, val: bool): *SysHealthzDto {
        _.consumers_ok = val;
        return _;
    }

    pub fn getConsumersOk(): bool {
        return _.consumers_ok;
    }

    pub fn reset(*_) {
        _.status = "ok";
        _.js_enabled = true;
        _.js_meta_ok = true;
        _.accounts_ok = true;
        _.streams_ok = true;
        _.consumers_ok = true;
    }

    pub fn eql(other: SysHealthzDto): bool {
        if (!std.mem.eql(u8, _.status, other.status)) { return false; }
        if (_.js_enabled != other.js_enabled) { return false; }
        if (_.js_meta_ok != other.js_meta_ok) { return false; }
        if (_.accounts_ok != other.accounts_ok) { return false; }
        if (_.streams_ok != other.streams_ok) { return false; }
        if (_.consumers_ok != other.consumers_ok) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"status\":")?;
        pushJsonStr(alloc, &out, _.status)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"js_enabled\":")?;
        out.appendSlice(alloc, if (_.js_enabled) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"js_meta_ok\":")?;
        out.appendSlice(alloc, if (_.js_meta_ok) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"accounts_ok\":")?;
        out.appendSlice(alloc, if (_.accounts_ok) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"streams_ok\":")?;
        out.appendSlice(alloc, if (_.streams_ok) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"consumers_ok\":")?;
        out.appendSlice(alloc, if (_.consumers_ok) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

