// JetStream System Advisory Events ($JS.EVENT.ADVISORY.*) and Leader Election Telemetry DTOs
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

pub struct AdvisoryStreamLeaderElected {
    pub stream: string = "";
    pub leader: string = "";
    pub cluster: string = "";
    pub domain: string = "";
    pub replicas: usize = 3;
    pub timestamp_ns: i64 = 0;

    pub static fn init(): AdvisoryStreamLeaderElected { return AdvisoryStreamLeaderElected{}; }

    pub fn setStream(*_, val: string): *AdvisoryStreamLeaderElected {
        _.stream = val;
        return _;
    }

    pub fn getStream(): string {
        return _.stream;
    }

    pub fn setLeader(*_, val: string): *AdvisoryStreamLeaderElected {
        _.leader = val;
        return _;
    }

    pub fn getLeader(): string {
        return _.leader;
    }

    pub fn setCluster(*_, val: string): *AdvisoryStreamLeaderElected {
        _.cluster = val;
        return _;
    }

    pub fn getCluster(): string {
        return _.cluster;
    }

    pub fn setDomain(*_, val: string): *AdvisoryStreamLeaderElected {
        _.domain = val;
        return _;
    }

    pub fn getDomain(): string {
        return _.domain;
    }

    pub fn setReplicas(*_, val: usize): *AdvisoryStreamLeaderElected {
        _.replicas = val;
        return _;
    }

    pub fn getReplicas(): usize {
        return _.replicas;
    }

    pub fn setTimestampNs(*_, val: i64): *AdvisoryStreamLeaderElected {
        _.timestamp_ns = val;
        return _;
    }

    pub fn getTimestampNs(): i64 {
        return _.timestamp_ns;
    }

    pub fn reset(*_) {
        _.stream = "";
        _.leader = "";
        _.cluster = "";
        _.domain = "";
        _.replicas = 3;
        _.timestamp_ns = 0;
    }

    pub fn eql(other: AdvisoryStreamLeaderElected): bool {
        if (!std.mem.eql(u8, _.stream, other.stream)) { return false; }
        if (!std.mem.eql(u8, _.leader, other.leader)) { return false; }
        if (!std.mem.eql(u8, _.cluster, other.cluster)) { return false; }
        if (!std.mem.eql(u8, _.domain, other.domain)) { return false; }
        if (_.replicas != other.replicas) { return false; }
        if (_.timestamp_ns != other.timestamp_ns) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"stream\":")?;
        pushJsonStr(alloc, &out, _.stream)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"leader\":")?;
        pushJsonStr(alloc, &out, _.leader)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"cluster\":")?;
        pushJsonStr(alloc, &out, _.cluster)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"domain\":")?;
        pushJsonStr(alloc, &out, _.domain)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"replicas\":")?;
        pushJsonU64(alloc, &out, _.replicas as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"timestamp_ns\":")?;
        pushJsonI64(alloc, &out, _.timestamp_ns as i64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct AdvisoryStreamQuorumLost {
    pub stream: string = "";
    pub cluster: string = "";
    pub domain: string = "";
    pub replicas: usize = 3;
    pub timestamp_ns: i64 = 0;

    pub static fn init(): AdvisoryStreamQuorumLost { return AdvisoryStreamQuorumLost{}; }

    pub fn setStream(*_, val: string): *AdvisoryStreamQuorumLost {
        _.stream = val;
        return _;
    }

    pub fn getStream(): string {
        return _.stream;
    }

    pub fn setCluster(*_, val: string): *AdvisoryStreamQuorumLost {
        _.cluster = val;
        return _;
    }

    pub fn getCluster(): string {
        return _.cluster;
    }

    pub fn setDomain(*_, val: string): *AdvisoryStreamQuorumLost {
        _.domain = val;
        return _;
    }

    pub fn getDomain(): string {
        return _.domain;
    }

    pub fn setReplicas(*_, val: usize): *AdvisoryStreamQuorumLost {
        _.replicas = val;
        return _;
    }

    pub fn getReplicas(): usize {
        return _.replicas;
    }

    pub fn setTimestampNs(*_, val: i64): *AdvisoryStreamQuorumLost {
        _.timestamp_ns = val;
        return _;
    }

    pub fn getTimestampNs(): i64 {
        return _.timestamp_ns;
    }

    pub fn reset(*_) {
        _.stream = "";
        _.cluster = "";
        _.domain = "";
        _.replicas = 3;
        _.timestamp_ns = 0;
    }

    pub fn eql(other: AdvisoryStreamQuorumLost): bool {
        if (!std.mem.eql(u8, _.stream, other.stream)) { return false; }
        if (!std.mem.eql(u8, _.cluster, other.cluster)) { return false; }
        if (!std.mem.eql(u8, _.domain, other.domain)) { return false; }
        if (_.replicas != other.replicas) { return false; }
        if (_.timestamp_ns != other.timestamp_ns) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"stream\":")?;
        pushJsonStr(alloc, &out, _.stream)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"cluster\":")?;
        pushJsonStr(alloc, &out, _.cluster)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"domain\":")?;
        pushJsonStr(alloc, &out, _.domain)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"replicas\":")?;
        pushJsonU64(alloc, &out, _.replicas as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"timestamp_ns\":")?;
        pushJsonI64(alloc, &out, _.timestamp_ns as i64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct AdvisoryConsumerLeaderElected {
    pub stream: string = "";
    pub consumer: string = "";
    pub leader: string = "";
    pub cluster: string = "";
    pub replicas: usize = 3;
    pub timestamp_ns: i64 = 0;

    pub static fn init(): AdvisoryConsumerLeaderElected { return AdvisoryConsumerLeaderElected{}; }

    pub fn setStream(*_, val: string): *AdvisoryConsumerLeaderElected {
        _.stream = val;
        return _;
    }

    pub fn getStream(): string {
        return _.stream;
    }

    pub fn setConsumer(*_, val: string): *AdvisoryConsumerLeaderElected {
        _.consumer = val;
        return _;
    }

    pub fn getConsumer(): string {
        return _.consumer;
    }

    pub fn setLeader(*_, val: string): *AdvisoryConsumerLeaderElected {
        _.leader = val;
        return _;
    }

    pub fn getLeader(): string {
        return _.leader;
    }

    pub fn setCluster(*_, val: string): *AdvisoryConsumerLeaderElected {
        _.cluster = val;
        return _;
    }

    pub fn getCluster(): string {
        return _.cluster;
    }

    pub fn setReplicas(*_, val: usize): *AdvisoryConsumerLeaderElected {
        _.replicas = val;
        return _;
    }

    pub fn getReplicas(): usize {
        return _.replicas;
    }

    pub fn setTimestampNs(*_, val: i64): *AdvisoryConsumerLeaderElected {
        _.timestamp_ns = val;
        return _;
    }

    pub fn getTimestampNs(): i64 {
        return _.timestamp_ns;
    }

    pub fn reset(*_) {
        _.stream = "";
        _.consumer = "";
        _.leader = "";
        _.cluster = "";
        _.replicas = 3;
        _.timestamp_ns = 0;
    }

    pub fn eql(other: AdvisoryConsumerLeaderElected): bool {
        if (!std.mem.eql(u8, _.stream, other.stream)) { return false; }
        if (!std.mem.eql(u8, _.consumer, other.consumer)) { return false; }
        if (!std.mem.eql(u8, _.leader, other.leader)) { return false; }
        if (!std.mem.eql(u8, _.cluster, other.cluster)) { return false; }
        if (_.replicas != other.replicas) { return false; }
        if (_.timestamp_ns != other.timestamp_ns) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"stream\":")?;
        pushJsonStr(alloc, &out, _.stream)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"consumer\":")?;
        pushJsonStr(alloc, &out, _.consumer)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"leader\":")?;
        pushJsonStr(alloc, &out, _.leader)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"cluster\":")?;
        pushJsonStr(alloc, &out, _.cluster)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"replicas\":")?;
        pushJsonU64(alloc, &out, _.replicas as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"timestamp_ns\":")?;
        pushJsonI64(alloc, &out, _.timestamp_ns as i64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct AdvisoryConsumerQuorumLost {
    pub stream: string = "";
    pub consumer: string = "";
    pub cluster: string = "";
    pub replicas: usize = 3;
    pub timestamp_ns: i64 = 0;

    pub static fn init(): AdvisoryConsumerQuorumLost { return AdvisoryConsumerQuorumLost{}; }

    pub fn setStream(*_, val: string): *AdvisoryConsumerQuorumLost {
        _.stream = val;
        return _;
    }

    pub fn getStream(): string {
        return _.stream;
    }

    pub fn setConsumer(*_, val: string): *AdvisoryConsumerQuorumLost {
        _.consumer = val;
        return _;
    }

    pub fn getConsumer(): string {
        return _.consumer;
    }

    pub fn setCluster(*_, val: string): *AdvisoryConsumerQuorumLost {
        _.cluster = val;
        return _;
    }

    pub fn getCluster(): string {
        return _.cluster;
    }

    pub fn setReplicas(*_, val: usize): *AdvisoryConsumerQuorumLost {
        _.replicas = val;
        return _;
    }

    pub fn getReplicas(): usize {
        return _.replicas;
    }

    pub fn setTimestampNs(*_, val: i64): *AdvisoryConsumerQuorumLost {
        _.timestamp_ns = val;
        return _;
    }

    pub fn getTimestampNs(): i64 {
        return _.timestamp_ns;
    }

    pub fn reset(*_) {
        _.stream = "";
        _.consumer = "";
        _.cluster = "";
        _.replicas = 3;
        _.timestamp_ns = 0;
    }

    pub fn eql(other: AdvisoryConsumerQuorumLost): bool {
        if (!std.mem.eql(u8, _.stream, other.stream)) { return false; }
        if (!std.mem.eql(u8, _.consumer, other.consumer)) { return false; }
        if (!std.mem.eql(u8, _.cluster, other.cluster)) { return false; }
        if (_.replicas != other.replicas) { return false; }
        if (_.timestamp_ns != other.timestamp_ns) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"stream\":")?;
        pushJsonStr(alloc, &out, _.stream)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"consumer\":")?;
        pushJsonStr(alloc, &out, _.consumer)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"cluster\":")?;
        pushJsonStr(alloc, &out, _.cluster)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"replicas\":")?;
        pushJsonU64(alloc, &out, _.replicas as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"timestamp_ns\":")?;
        pushJsonI64(alloc, &out, _.timestamp_ns as i64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct AdvisoryConsumerPaused {
    pub stream: string = "";
    pub consumer: string = "";
    pub paused: bool = true;
    pub pause_until_ns: i64 = 0;
    pub domain: string = "";
    pub timestamp_ns: i64 = 0;

    pub static fn init(): AdvisoryConsumerPaused { return AdvisoryConsumerPaused{}; }

    pub fn setStream(*_, val: string): *AdvisoryConsumerPaused {
        _.stream = val;
        return _;
    }

    pub fn getStream(): string {
        return _.stream;
    }

    pub fn setConsumer(*_, val: string): *AdvisoryConsumerPaused {
        _.consumer = val;
        return _;
    }

    pub fn getConsumer(): string {
        return _.consumer;
    }

    pub fn setPaused(*_, val: bool): *AdvisoryConsumerPaused {
        _.paused = val;
        return _;
    }

    pub fn getPaused(): bool {
        return _.paused;
    }

    pub fn setPauseUntilNs(*_, val: i64): *AdvisoryConsumerPaused {
        _.pause_until_ns = val;
        return _;
    }

    pub fn getPauseUntilNs(): i64 {
        return _.pause_until_ns;
    }

    pub fn setDomain(*_, val: string): *AdvisoryConsumerPaused {
        _.domain = val;
        return _;
    }

    pub fn getDomain(): string {
        return _.domain;
    }

    pub fn setTimestampNs(*_, val: i64): *AdvisoryConsumerPaused {
        _.timestamp_ns = val;
        return _;
    }

    pub fn getTimestampNs(): i64 {
        return _.timestamp_ns;
    }

    pub fn reset(*_) {
        _.stream = "";
        _.consumer = "";
        _.paused = true;
        _.pause_until_ns = 0;
        _.domain = "";
        _.timestamp_ns = 0;
    }

    pub fn eql(other: AdvisoryConsumerPaused): bool {
        if (!std.mem.eql(u8, _.stream, other.stream)) { return false; }
        if (!std.mem.eql(u8, _.consumer, other.consumer)) { return false; }
        if (_.paused != other.paused) { return false; }
        if (_.pause_until_ns != other.pause_until_ns) { return false; }
        if (!std.mem.eql(u8, _.domain, other.domain)) { return false; }
        if (_.timestamp_ns != other.timestamp_ns) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"stream\":")?;
        pushJsonStr(alloc, &out, _.stream)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"consumer\":")?;
        pushJsonStr(alloc, &out, _.consumer)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"paused\":")?;
        out.appendSlice(alloc, if (_.paused) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"pause_until_ns\":")?;
        pushJsonI64(alloc, &out, _.pause_until_ns as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"domain\":")?;
        pushJsonStr(alloc, &out, _.domain)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"timestamp_ns\":")?;
        pushJsonI64(alloc, &out, _.timestamp_ns as i64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct AdvisoryConsumerPinned {
    pub stream: string = "";
    pub consumer: string = "";
    pub group: string = "";
    pub pinned_id: string = "";
    pub domain: string = "";
    pub timestamp_ns: i64 = 0;

    pub static fn init(): AdvisoryConsumerPinned { return AdvisoryConsumerPinned{}; }

    pub fn setStream(*_, val: string): *AdvisoryConsumerPinned {
        _.stream = val;
        return _;
    }

    pub fn getStream(): string {
        return _.stream;
    }

    pub fn setConsumer(*_, val: string): *AdvisoryConsumerPinned {
        _.consumer = val;
        return _;
    }

    pub fn getConsumer(): string {
        return _.consumer;
    }

    pub fn setGroup(*_, val: string): *AdvisoryConsumerPinned {
        _.group = val;
        return _;
    }

    pub fn getGroup(): string {
        return _.group;
    }

    pub fn setPinnedId(*_, val: string): *AdvisoryConsumerPinned {
        _.pinned_id = val;
        return _;
    }

    pub fn getPinnedId(): string {
        return _.pinned_id;
    }

    pub fn setDomain(*_, val: string): *AdvisoryConsumerPinned {
        _.domain = val;
        return _;
    }

    pub fn getDomain(): string {
        return _.domain;
    }

    pub fn setTimestampNs(*_, val: i64): *AdvisoryConsumerPinned {
        _.timestamp_ns = val;
        return _;
    }

    pub fn getTimestampNs(): i64 {
        return _.timestamp_ns;
    }

    pub fn reset(*_) {
        _.stream = "";
        _.consumer = "";
        _.group = "";
        _.pinned_id = "";
        _.domain = "";
        _.timestamp_ns = 0;
    }

    pub fn eql(other: AdvisoryConsumerPinned): bool {
        if (!std.mem.eql(u8, _.stream, other.stream)) { return false; }
        if (!std.mem.eql(u8, _.consumer, other.consumer)) { return false; }
        if (!std.mem.eql(u8, _.group, other.group)) { return false; }
        if (!std.mem.eql(u8, _.pinned_id, other.pinned_id)) { return false; }
        if (!std.mem.eql(u8, _.domain, other.domain)) { return false; }
        if (_.timestamp_ns != other.timestamp_ns) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"stream\":")?;
        pushJsonStr(alloc, &out, _.stream)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"consumer\":")?;
        pushJsonStr(alloc, &out, _.consumer)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"group\":")?;
        pushJsonStr(alloc, &out, _.group)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"pinned_id\":")?;
        pushJsonStr(alloc, &out, _.pinned_id)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"domain\":")?;
        pushJsonStr(alloc, &out, _.domain)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"timestamp_ns\":")?;
        pushJsonI64(alloc, &out, _.timestamp_ns as i64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct AdvisoryStreamMsgDeleted {
    pub stream: string = "";
    pub sequence: u64 = 0;
    pub bytes: u64 = 0;
    pub reason: string = "delete";
    pub domain: string = "";
    pub timestamp_ns: i64 = 0;

    pub static fn init(): AdvisoryStreamMsgDeleted { return AdvisoryStreamMsgDeleted{}; }

    pub fn setStream(*_, val: string): *AdvisoryStreamMsgDeleted {
        _.stream = val;
        return _;
    }

    pub fn getStream(): string {
        return _.stream;
    }

    pub fn setSequence(*_, val: u64): *AdvisoryStreamMsgDeleted {
        _.sequence = val;
        return _;
    }

    pub fn getSequence(): u64 {
        return _.sequence;
    }

    pub fn setBytes(*_, val: u64): *AdvisoryStreamMsgDeleted {
        _.bytes = val;
        return _;
    }

    pub fn getBytes(): u64 {
        return _.bytes;
    }

    pub fn setReason(*_, val: string): *AdvisoryStreamMsgDeleted {
        _.reason = val;
        return _;
    }

    pub fn getReason(): string {
        return _.reason;
    }

    pub fn setDomain(*_, val: string): *AdvisoryStreamMsgDeleted {
        _.domain = val;
        return _;
    }

    pub fn getDomain(): string {
        return _.domain;
    }

    pub fn setTimestampNs(*_, val: i64): *AdvisoryStreamMsgDeleted {
        _.timestamp_ns = val;
        return _;
    }

    pub fn getTimestampNs(): i64 {
        return _.timestamp_ns;
    }

    pub fn reset(*_) {
        _.stream = "";
        _.sequence = 0;
        _.bytes = 0;
        _.reason = "delete";
        _.domain = "";
        _.timestamp_ns = 0;
    }

    pub fn eql(other: AdvisoryStreamMsgDeleted): bool {
        if (!std.mem.eql(u8, _.stream, other.stream)) { return false; }
        if (_.sequence != other.sequence) { return false; }
        if (_.bytes != other.bytes) { return false; }
        if (!std.mem.eql(u8, _.reason, other.reason)) { return false; }
        if (!std.mem.eql(u8, _.domain, other.domain)) { return false; }
        if (_.timestamp_ns != other.timestamp_ns) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"stream\":")?;
        pushJsonStr(alloc, &out, _.stream)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"sequence\":")?;
        pushJsonU64(alloc, &out, _.sequence as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"bytes\":")?;
        pushJsonU64(alloc, &out, _.bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"reason\":")?;
        pushJsonStr(alloc, &out, _.reason)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"domain\":")?;
        pushJsonStr(alloc, &out, _.domain)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"timestamp_ns\":")?;
        pushJsonI64(alloc, &out, _.timestamp_ns as i64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct AdvisoryDomainExtension {
    pub domain: string = "";
    pub account: string = "";
    pub server: string = "";
    pub cluster: string = "";
    pub timestamp_ns: i64 = 0;

    pub static fn init(): AdvisoryDomainExtension { return AdvisoryDomainExtension{}; }

    pub fn setDomain(*_, val: string): *AdvisoryDomainExtension {
        _.domain = val;
        return _;
    }

    pub fn getDomain(): string {
        return _.domain;
    }

    pub fn setAccount(*_, val: string): *AdvisoryDomainExtension {
        _.account = val;
        return _;
    }

    pub fn getAccount(): string {
        return _.account;
    }

    pub fn setServer(*_, val: string): *AdvisoryDomainExtension {
        _.server = val;
        return _;
    }

    pub fn getServer(): string {
        return _.server;
    }

    pub fn setCluster(*_, val: string): *AdvisoryDomainExtension {
        _.cluster = val;
        return _;
    }

    pub fn getCluster(): string {
        return _.cluster;
    }

    pub fn setTimestampNs(*_, val: i64): *AdvisoryDomainExtension {
        _.timestamp_ns = val;
        return _;
    }

    pub fn getTimestampNs(): i64 {
        return _.timestamp_ns;
    }

    pub fn reset(*_) {
        _.domain = "";
        _.account = "";
        _.server = "";
        _.cluster = "";
        _.timestamp_ns = 0;
    }

    pub fn eql(other: AdvisoryDomainExtension): bool {
        if (!std.mem.eql(u8, _.domain, other.domain)) { return false; }
        if (!std.mem.eql(u8, _.account, other.account)) { return false; }
        if (!std.mem.eql(u8, _.server, other.server)) { return false; }
        if (!std.mem.eql(u8, _.cluster, other.cluster)) { return false; }
        if (_.timestamp_ns != other.timestamp_ns) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"domain\":")?;
        pushJsonStr(alloc, &out, _.domain)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"account\":")?;
        pushJsonStr(alloc, &out, _.account)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"server\":")?;
        pushJsonStr(alloc, &out, _.server)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"cluster\":")?;
        pushJsonStr(alloc, &out, _.cluster)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"timestamp_ns\":")?;
        pushJsonI64(alloc, &out, _.timestamp_ns as i64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct AdvisoryServerRemoved {
    pub server: string = "";
    pub cluster: string = "";
    pub domain: string = "";
    pub timestamp_ns: i64 = 0;

    pub static fn init(): AdvisoryServerRemoved { return AdvisoryServerRemoved{}; }

    pub fn setServer(*_, val: string): *AdvisoryServerRemoved {
        _.server = val;
        return _;
    }

    pub fn getServer(): string {
        return _.server;
    }

    pub fn setCluster(*_, val: string): *AdvisoryServerRemoved {
        _.cluster = val;
        return _;
    }

    pub fn getCluster(): string {
        return _.cluster;
    }

    pub fn setDomain(*_, val: string): *AdvisoryServerRemoved {
        _.domain = val;
        return _;
    }

    pub fn getDomain(): string {
        return _.domain;
    }

    pub fn setTimestampNs(*_, val: i64): *AdvisoryServerRemoved {
        _.timestamp_ns = val;
        return _;
    }

    pub fn getTimestampNs(): i64 {
        return _.timestamp_ns;
    }

    pub fn reset(*_) {
        _.server = "";
        _.cluster = "";
        _.domain = "";
        _.timestamp_ns = 0;
    }

    pub fn eql(other: AdvisoryServerRemoved): bool {
        if (!std.mem.eql(u8, _.server, other.server)) { return false; }
        if (!std.mem.eql(u8, _.cluster, other.cluster)) { return false; }
        if (!std.mem.eql(u8, _.domain, other.domain)) { return false; }
        if (_.timestamp_ns != other.timestamp_ns) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"server\":")?;
        pushJsonStr(alloc, &out, _.server)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"cluster\":")?;
        pushJsonStr(alloc, &out, _.cluster)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"domain\":")?;
        pushJsonStr(alloc, &out, _.domain)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"timestamp_ns\":")?;
        pushJsonI64(alloc, &out, _.timestamp_ns as i64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct AdvisoryConsumerDeliveryAck {
    pub stream: string = "";
    pub consumer: string = "";
    pub stream_seq: u64 = 0;
    pub consumer_seq: u64 = 0;
    pub deliveries: u64 = 1;
    pub delay_ns: u64 = 0;

    pub static fn init(): AdvisoryConsumerDeliveryAck { return AdvisoryConsumerDeliveryAck{}; }

    pub fn setStream(*_, val: string): *AdvisoryConsumerDeliveryAck {
        _.stream = val;
        return _;
    }

    pub fn getStream(): string {
        return _.stream;
    }

    pub fn setConsumer(*_, val: string): *AdvisoryConsumerDeliveryAck {
        _.consumer = val;
        return _;
    }

    pub fn getConsumer(): string {
        return _.consumer;
    }

    pub fn setStreamSeq(*_, val: u64): *AdvisoryConsumerDeliveryAck {
        _.stream_seq = val;
        return _;
    }

    pub fn getStreamSeq(): u64 {
        return _.stream_seq;
    }

    pub fn setConsumerSeq(*_, val: u64): *AdvisoryConsumerDeliveryAck {
        _.consumer_seq = val;
        return _;
    }

    pub fn getConsumerSeq(): u64 {
        return _.consumer_seq;
    }

    pub fn setDeliveries(*_, val: u64): *AdvisoryConsumerDeliveryAck {
        _.deliveries = val;
        return _;
    }

    pub fn getDeliveries(): u64 {
        return _.deliveries;
    }

    pub fn setDelayNs(*_, val: u64): *AdvisoryConsumerDeliveryAck {
        _.delay_ns = val;
        return _;
    }

    pub fn getDelayNs(): u64 {
        return _.delay_ns;
    }

    pub fn reset(*_) {
        _.stream = "";
        _.consumer = "";
        _.stream_seq = 0;
        _.consumer_seq = 0;
        _.deliveries = 1;
        _.delay_ns = 0;
    }

    pub fn eql(other: AdvisoryConsumerDeliveryAck): bool {
        if (!std.mem.eql(u8, _.stream, other.stream)) { return false; }
        if (!std.mem.eql(u8, _.consumer, other.consumer)) { return false; }
        if (_.stream_seq != other.stream_seq) { return false; }
        if (_.consumer_seq != other.consumer_seq) { return false; }
        if (_.deliveries != other.deliveries) { return false; }
        if (_.delay_ns != other.delay_ns) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"stream\":")?;
        pushJsonStr(alloc, &out, _.stream)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"consumer\":")?;
        pushJsonStr(alloc, &out, _.consumer)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"stream_seq\":")?;
        pushJsonU64(alloc, &out, _.stream_seq as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"consumer_seq\":")?;
        pushJsonU64(alloc, &out, _.consumer_seq as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"deliveries\":")?;
        pushJsonU64(alloc, &out, _.deliveries as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"delay_ns\":")?;
        pushJsonU64(alloc, &out, _.delay_ns as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

