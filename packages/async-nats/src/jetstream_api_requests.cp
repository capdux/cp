// JetStream REST-over-NATS API Request/Response DTOs (Stream, Consumer, Snapshot, Restore, DirectGet)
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

pub struct StreamCreateRequest {
    pub name: string = "";
    pub description: string = "";
    pub retention: string = "limits";
    pub discard: string = "old";
    pub storage: string = "file";
    pub compression: string = "none";
    pub max_consumers: i64 = -1;
    pub max_msgs: i64 = -1;
    pub max_bytes: i64 = -1;
    pub max_age_ns: u64 = 0;
    pub max_msgs_per_subject: i64 = -1;
    pub max_msg_size: i32 = -1;
    pub num_replicas: usize = 1;
    pub duplicate_window_ns: u64 = 120000000000;
    pub allow_direct: bool = true;
    pub allow_rollup_hdrs: bool = false;
    pub deny_delete: bool = false;
    pub deny_purge: bool = false;
    pub sealed: bool = false;

    pub static fn init(): StreamCreateRequest { return StreamCreateRequest{}; }

    pub fn setName(*_, val: string): *StreamCreateRequest {
        _.name = val;
        return _;
    }

    pub fn getName(): string {
        return _.name;
    }

    pub fn setDescription(*_, val: string): *StreamCreateRequest {
        _.description = val;
        return _;
    }

    pub fn getDescription(): string {
        return _.description;
    }

    pub fn setRetention(*_, val: string): *StreamCreateRequest {
        _.retention = val;
        return _;
    }

    pub fn getRetention(): string {
        return _.retention;
    }

    pub fn setDiscard(*_, val: string): *StreamCreateRequest {
        _.discard = val;
        return _;
    }

    pub fn getDiscard(): string {
        return _.discard;
    }

    pub fn setStorage(*_, val: string): *StreamCreateRequest {
        _.storage = val;
        return _;
    }

    pub fn getStorage(): string {
        return _.storage;
    }

    pub fn setCompression(*_, val: string): *StreamCreateRequest {
        _.compression = val;
        return _;
    }

    pub fn getCompression(): string {
        return _.compression;
    }

    pub fn setMaxConsumers(*_, val: i64): *StreamCreateRequest {
        _.max_consumers = val;
        return _;
    }

    pub fn getMaxConsumers(): i64 {
        return _.max_consumers;
    }

    pub fn setMaxMsgs(*_, val: i64): *StreamCreateRequest {
        _.max_msgs = val;
        return _;
    }

    pub fn getMaxMsgs(): i64 {
        return _.max_msgs;
    }

    pub fn setMaxBytes(*_, val: i64): *StreamCreateRequest {
        _.max_bytes = val;
        return _;
    }

    pub fn getMaxBytes(): i64 {
        return _.max_bytes;
    }

    pub fn setMaxAgeNs(*_, val: u64): *StreamCreateRequest {
        _.max_age_ns = val;
        return _;
    }

    pub fn getMaxAgeNs(): u64 {
        return _.max_age_ns;
    }

    pub fn setMaxMsgsPerSubject(*_, val: i64): *StreamCreateRequest {
        _.max_msgs_per_subject = val;
        return _;
    }

    pub fn getMaxMsgsPerSubject(): i64 {
        return _.max_msgs_per_subject;
    }

    pub fn setMaxMsgSize(*_, val: i32): *StreamCreateRequest {
        _.max_msg_size = val;
        return _;
    }

    pub fn getMaxMsgSize(): i32 {
        return _.max_msg_size;
    }

    pub fn setNumReplicas(*_, val: usize): *StreamCreateRequest {
        _.num_replicas = val;
        return _;
    }

    pub fn getNumReplicas(): usize {
        return _.num_replicas;
    }

    pub fn setDuplicateWindowNs(*_, val: u64): *StreamCreateRequest {
        _.duplicate_window_ns = val;
        return _;
    }

    pub fn getDuplicateWindowNs(): u64 {
        return _.duplicate_window_ns;
    }

    pub fn setAllowDirect(*_, val: bool): *StreamCreateRequest {
        _.allow_direct = val;
        return _;
    }

    pub fn getAllowDirect(): bool {
        return _.allow_direct;
    }

    pub fn setAllowRollupHdrs(*_, val: bool): *StreamCreateRequest {
        _.allow_rollup_hdrs = val;
        return _;
    }

    pub fn getAllowRollupHdrs(): bool {
        return _.allow_rollup_hdrs;
    }

    pub fn setDenyDelete(*_, val: bool): *StreamCreateRequest {
        _.deny_delete = val;
        return _;
    }

    pub fn getDenyDelete(): bool {
        return _.deny_delete;
    }

    pub fn setDenyPurge(*_, val: bool): *StreamCreateRequest {
        _.deny_purge = val;
        return _;
    }

    pub fn getDenyPurge(): bool {
        return _.deny_purge;
    }

    pub fn setSealed(*_, val: bool): *StreamCreateRequest {
        _.sealed = val;
        return _;
    }

    pub fn getSealed(): bool {
        return _.sealed;
    }

    pub fn reset(*_) {
        _.name = "";
        _.description = "";
        _.retention = "limits";
        _.discard = "old";
        _.storage = "file";
        _.compression = "none";
        _.max_consumers = -1;
        _.max_msgs = -1;
        _.max_bytes = -1;
        _.max_age_ns = 0;
        _.max_msgs_per_subject = -1;
        _.max_msg_size = -1;
        _.num_replicas = 1;
        _.duplicate_window_ns = 120000000000;
        _.allow_direct = true;
        _.allow_rollup_hdrs = false;
        _.deny_delete = false;
        _.deny_purge = false;
        _.sealed = false;
    }

    pub fn eql(other: StreamCreateRequest): bool {
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (!std.mem.eql(u8, _.description, other.description)) { return false; }
        if (!std.mem.eql(u8, _.retention, other.retention)) { return false; }
        if (!std.mem.eql(u8, _.discard, other.discard)) { return false; }
        if (!std.mem.eql(u8, _.storage, other.storage)) { return false; }
        if (!std.mem.eql(u8, _.compression, other.compression)) { return false; }
        if (_.max_consumers != other.max_consumers) { return false; }
        if (_.max_msgs != other.max_msgs) { return false; }
        if (_.max_bytes != other.max_bytes) { return false; }
        if (_.max_age_ns != other.max_age_ns) { return false; }
        if (_.max_msgs_per_subject != other.max_msgs_per_subject) { return false; }
        if (_.max_msg_size != other.max_msg_size) { return false; }
        if (_.num_replicas != other.num_replicas) { return false; }
        if (_.duplicate_window_ns != other.duplicate_window_ns) { return false; }
        if (_.allow_direct != other.allow_direct) { return false; }
        if (_.allow_rollup_hdrs != other.allow_rollup_hdrs) { return false; }
        if (_.deny_delete != other.deny_delete) { return false; }
        if (_.deny_purge != other.deny_purge) { return false; }
        if (_.sealed != other.sealed) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"name\":")?;
        pushJsonStr(alloc, &out, _.name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"description\":")?;
        pushJsonStr(alloc, &out, _.description)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"retention\":")?;
        pushJsonStr(alloc, &out, _.retention)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"discard\":")?;
        pushJsonStr(alloc, &out, _.discard)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"storage\":")?;
        pushJsonStr(alloc, &out, _.storage)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"compression\":")?;
        pushJsonStr(alloc, &out, _.compression)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_consumers\":")?;
        pushJsonI64(alloc, &out, _.max_consumers as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_msgs\":")?;
        pushJsonI64(alloc, &out, _.max_msgs as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_bytes\":")?;
        pushJsonI64(alloc, &out, _.max_bytes as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_age_ns\":")?;
        pushJsonU64(alloc, &out, _.max_age_ns as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_msgs_per_subject\":")?;
        pushJsonI64(alloc, &out, _.max_msgs_per_subject as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_msg_size\":")?;
        pushJsonI64(alloc, &out, _.max_msg_size as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"num_replicas\":")?;
        pushJsonU64(alloc, &out, _.num_replicas as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"duplicate_window_ns\":")?;
        pushJsonU64(alloc, &out, _.duplicate_window_ns as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"allow_direct\":")?;
        out.appendSlice(alloc, if (_.allow_direct) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"allow_rollup_hdrs\":")?;
        out.appendSlice(alloc, if (_.allow_rollup_hdrs) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"deny_delete\":")?;
        out.appendSlice(alloc, if (_.deny_delete) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"deny_purge\":")?;
        out.appendSlice(alloc, if (_.deny_purge) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"sealed\":")?;
        out.appendSlice(alloc, if (_.sealed) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct StreamListRequest {
    pub offset: usize = 0;
    pub subject_filter: string = "";

    pub static fn init(): StreamListRequest { return StreamListRequest{}; }

    pub fn setOffset(*_, val: usize): *StreamListRequest {
        _.offset = val;
        return _;
    }

    pub fn getOffset(): usize {
        return _.offset;
    }

    pub fn setSubjectFilter(*_, val: string): *StreamListRequest {
        _.subject_filter = val;
        return _;
    }

    pub fn getSubjectFilter(): string {
        return _.subject_filter;
    }

    pub fn reset(*_) {
        _.offset = 0;
        _.subject_filter = "";
    }

    pub fn eql(other: StreamListRequest): bool {
        if (_.offset != other.offset) { return false; }
        if (!std.mem.eql(u8, _.subject_filter, other.subject_filter)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"offset\":")?;
        pushJsonU64(alloc, &out, _.offset as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"subject_filter\":")?;
        pushJsonStr(alloc, &out, _.subject_filter)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct StreamListResponse {
    pub total: usize = 0;
    pub offset: usize = 0;
    pub limit: usize = 256;
    pub count: usize = 0;

    pub static fn init(): StreamListResponse { return StreamListResponse{}; }

    pub fn setTotal(*_, val: usize): *StreamListResponse {
        _.total = val;
        return _;
    }

    pub fn getTotal(): usize {
        return _.total;
    }

    pub fn setOffset(*_, val: usize): *StreamListResponse {
        _.offset = val;
        return _;
    }

    pub fn getOffset(): usize {
        return _.offset;
    }

    pub fn setLimit(*_, val: usize): *StreamListResponse {
        _.limit = val;
        return _;
    }

    pub fn getLimit(): usize {
        return _.limit;
    }

    pub fn setCount(*_, val: usize): *StreamListResponse {
        _.count = val;
        return _;
    }

    pub fn getCount(): usize {
        return _.count;
    }

    pub fn reset(*_) {
        _.total = 0;
        _.offset = 0;
        _.limit = 256;
        _.count = 0;
    }

    pub fn eql(other: StreamListResponse): bool {
        if (_.total != other.total) { return false; }
        if (_.offset != other.offset) { return false; }
        if (_.limit != other.limit) { return false; }
        if (_.count != other.count) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"total\":")?;
        pushJsonU64(alloc, &out, _.total as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"offset\":")?;
        pushJsonU64(alloc, &out, _.offset as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"limit\":")?;
        pushJsonU64(alloc, &out, _.limit as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"count\":")?;
        pushJsonU64(alloc, &out, _.count as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct StreamNamesRequest {
    pub offset: usize = 0;
    pub subject: string = "";

    pub static fn init(): StreamNamesRequest { return StreamNamesRequest{}; }

    pub fn setOffset(*_, val: usize): *StreamNamesRequest {
        _.offset = val;
        return _;
    }

    pub fn getOffset(): usize {
        return _.offset;
    }

    pub fn setSubject(*_, val: string): *StreamNamesRequest {
        _.subject = val;
        return _;
    }

    pub fn getSubject(): string {
        return _.subject;
    }

    pub fn reset(*_) {
        _.offset = 0;
        _.subject = "";
    }

    pub fn eql(other: StreamNamesRequest): bool {
        if (_.offset != other.offset) { return false; }
        if (!std.mem.eql(u8, _.subject, other.subject)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"offset\":")?;
        pushJsonU64(alloc, &out, _.offset as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"subject\":")?;
        pushJsonStr(alloc, &out, _.subject)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct StreamNamesResponse {
    pub total: usize = 0;
    pub offset: usize = 0;
    pub limit: usize = 1024;
    pub count: usize = 0;

    pub static fn init(): StreamNamesResponse { return StreamNamesResponse{}; }

    pub fn setTotal(*_, val: usize): *StreamNamesResponse {
        _.total = val;
        return _;
    }

    pub fn getTotal(): usize {
        return _.total;
    }

    pub fn setOffset(*_, val: usize): *StreamNamesResponse {
        _.offset = val;
        return _;
    }

    pub fn getOffset(): usize {
        return _.offset;
    }

    pub fn setLimit(*_, val: usize): *StreamNamesResponse {
        _.limit = val;
        return _;
    }

    pub fn getLimit(): usize {
        return _.limit;
    }

    pub fn setCount(*_, val: usize): *StreamNamesResponse {
        _.count = val;
        return _;
    }

    pub fn getCount(): usize {
        return _.count;
    }

    pub fn reset(*_) {
        _.total = 0;
        _.offset = 0;
        _.limit = 1024;
        _.count = 0;
    }

    pub fn eql(other: StreamNamesResponse): bool {
        if (_.total != other.total) { return false; }
        if (_.offset != other.offset) { return false; }
        if (_.limit != other.limit) { return false; }
        if (_.count != other.count) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"total\":")?;
        pushJsonU64(alloc, &out, _.total as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"offset\":")?;
        pushJsonU64(alloc, &out, _.offset as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"limit\":")?;
        pushJsonU64(alloc, &out, _.limit as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"count\":")?;
        pushJsonU64(alloc, &out, _.count as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct StreamSnapshotRequest {
    pub deliver_subject: string = "";
    pub no_consumers: bool = false;
    pub chunk_size: usize = 131072;
    pub jsck: bool = false;

    pub static fn init(): StreamSnapshotRequest { return StreamSnapshotRequest{}; }

    pub fn setDeliverSubject(*_, val: string): *StreamSnapshotRequest {
        _.deliver_subject = val;
        return _;
    }

    pub fn getDeliverSubject(): string {
        return _.deliver_subject;
    }

    pub fn setNoConsumers(*_, val: bool): *StreamSnapshotRequest {
        _.no_consumers = val;
        return _;
    }

    pub fn getNoConsumers(): bool {
        return _.no_consumers;
    }

    pub fn setChunkSize(*_, val: usize): *StreamSnapshotRequest {
        _.chunk_size = val;
        return _;
    }

    pub fn getChunkSize(): usize {
        return _.chunk_size;
    }

    pub fn setJsck(*_, val: bool): *StreamSnapshotRequest {
        _.jsck = val;
        return _;
    }

    pub fn getJsck(): bool {
        return _.jsck;
    }

    pub fn reset(*_) {
        _.deliver_subject = "";
        _.no_consumers = false;
        _.chunk_size = 131072;
        _.jsck = false;
    }

    pub fn eql(other: StreamSnapshotRequest): bool {
        if (!std.mem.eql(u8, _.deliver_subject, other.deliver_subject)) { return false; }
        if (_.no_consumers != other.no_consumers) { return false; }
        if (_.chunk_size != other.chunk_size) { return false; }
        if (_.jsck != other.jsck) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"deliver_subject\":")?;
        pushJsonStr(alloc, &out, _.deliver_subject)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"no_consumers\":")?;
        out.appendSlice(alloc, if (_.no_consumers) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"chunk_size\":")?;
        pushJsonU64(alloc, &out, _.chunk_size as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"jsck\":")?;
        out.appendSlice(alloc, if (_.jsck) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct StreamSnapshotResponse {
    pub stream_name: string = "";
    pub state_messages: u64 = 0;
    pub state_bytes: u64 = 0;
    pub last_seq: u64 = 0;

    pub static fn init(): StreamSnapshotResponse { return StreamSnapshotResponse{}; }

    pub fn setStreamName(*_, val: string): *StreamSnapshotResponse {
        _.stream_name = val;
        return _;
    }

    pub fn getStreamName(): string {
        return _.stream_name;
    }

    pub fn setStateMessages(*_, val: u64): *StreamSnapshotResponse {
        _.state_messages = val;
        return _;
    }

    pub fn getStateMessages(): u64 {
        return _.state_messages;
    }

    pub fn setStateBytes(*_, val: u64): *StreamSnapshotResponse {
        _.state_bytes = val;
        return _;
    }

    pub fn getStateBytes(): u64 {
        return _.state_bytes;
    }

    pub fn setLastSeq(*_, val: u64): *StreamSnapshotResponse {
        _.last_seq = val;
        return _;
    }

    pub fn getLastSeq(): u64 {
        return _.last_seq;
    }

    pub fn reset(*_) {
        _.stream_name = "";
        _.state_messages = 0;
        _.state_bytes = 0;
        _.last_seq = 0;
    }

    pub fn eql(other: StreamSnapshotResponse): bool {
        if (!std.mem.eql(u8, _.stream_name, other.stream_name)) { return false; }
        if (_.state_messages != other.state_messages) { return false; }
        if (_.state_bytes != other.state_bytes) { return false; }
        if (_.last_seq != other.last_seq) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"stream_name\":")?;
        pushJsonStr(alloc, &out, _.stream_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"state_messages\":")?;
        pushJsonU64(alloc, &out, _.state_messages as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"state_bytes\":")?;
        pushJsonU64(alloc, &out, _.state_bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"last_seq\":")?;
        pushJsonU64(alloc, &out, _.last_seq as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct StreamRestoreRequest {
    pub stream_name: string = "";
    pub state_messages: u64 = 0;
    pub state_bytes: u64 = 0;
    pub last_seq: u64 = 0;

    pub static fn init(): StreamRestoreRequest { return StreamRestoreRequest{}; }

    pub fn setStreamName(*_, val: string): *StreamRestoreRequest {
        _.stream_name = val;
        return _;
    }

    pub fn getStreamName(): string {
        return _.stream_name;
    }

    pub fn setStateMessages(*_, val: u64): *StreamRestoreRequest {
        _.state_messages = val;
        return _;
    }

    pub fn getStateMessages(): u64 {
        return _.state_messages;
    }

    pub fn setStateBytes(*_, val: u64): *StreamRestoreRequest {
        _.state_bytes = val;
        return _;
    }

    pub fn getStateBytes(): u64 {
        return _.state_bytes;
    }

    pub fn setLastSeq(*_, val: u64): *StreamRestoreRequest {
        _.last_seq = val;
        return _;
    }

    pub fn getLastSeq(): u64 {
        return _.last_seq;
    }

    pub fn reset(*_) {
        _.stream_name = "";
        _.state_messages = 0;
        _.state_bytes = 0;
        _.last_seq = 0;
    }

    pub fn eql(other: StreamRestoreRequest): bool {
        if (!std.mem.eql(u8, _.stream_name, other.stream_name)) { return false; }
        if (_.state_messages != other.state_messages) { return false; }
        if (_.state_bytes != other.state_bytes) { return false; }
        if (_.last_seq != other.last_seq) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"stream_name\":")?;
        pushJsonStr(alloc, &out, _.stream_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"state_messages\":")?;
        pushJsonU64(alloc, &out, _.state_messages as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"state_bytes\":")?;
        pushJsonU64(alloc, &out, _.state_bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"last_seq\":")?;
        pushJsonU64(alloc, &out, _.last_seq as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct StreamRestoreResponse {
    pub deliver_subject: string = "";
    pub accepted: bool = true;

    pub static fn init(): StreamRestoreResponse { return StreamRestoreResponse{}; }

    pub fn setDeliverSubject(*_, val: string): *StreamRestoreResponse {
        _.deliver_subject = val;
        return _;
    }

    pub fn getDeliverSubject(): string {
        return _.deliver_subject;
    }

    pub fn setAccepted(*_, val: bool): *StreamRestoreResponse {
        _.accepted = val;
        return _;
    }

    pub fn getAccepted(): bool {
        return _.accepted;
    }

    pub fn reset(*_) {
        _.deliver_subject = "";
        _.accepted = true;
    }

    pub fn eql(other: StreamRestoreResponse): bool {
        if (!std.mem.eql(u8, _.deliver_subject, other.deliver_subject)) { return false; }
        if (_.accepted != other.accepted) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"deliver_subject\":")?;
        pushJsonStr(alloc, &out, _.deliver_subject)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"accepted\":")?;
        out.appendSlice(alloc, if (_.accepted) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct StreamMsgGetRequest {
    pub seq: u64 = 0;
    pub last_by_subj: string = "";
    pub next_by_subj: string = "";

    pub static fn init(): StreamMsgGetRequest { return StreamMsgGetRequest{}; }

    pub fn setSeq(*_, val: u64): *StreamMsgGetRequest {
        _.seq = val;
        return _;
    }

    pub fn getSeq(): u64 {
        return _.seq;
    }

    pub fn setLastBySubj(*_, val: string): *StreamMsgGetRequest {
        _.last_by_subj = val;
        return _;
    }

    pub fn getLastBySubj(): string {
        return _.last_by_subj;
    }

    pub fn setNextBySubj(*_, val: string): *StreamMsgGetRequest {
        _.next_by_subj = val;
        return _;
    }

    pub fn getNextBySubj(): string {
        return _.next_by_subj;
    }

    pub fn reset(*_) {
        _.seq = 0;
        _.last_by_subj = "";
        _.next_by_subj = "";
    }

    pub fn eql(other: StreamMsgGetRequest): bool {
        if (_.seq != other.seq) { return false; }
        if (!std.mem.eql(u8, _.last_by_subj, other.last_by_subj)) { return false; }
        if (!std.mem.eql(u8, _.next_by_subj, other.next_by_subj)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"seq\":")?;
        pushJsonU64(alloc, &out, _.seq as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"last_by_subj\":")?;
        pushJsonStr(alloc, &out, _.last_by_subj)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"next_by_subj\":")?;
        pushJsonStr(alloc, &out, _.next_by_subj)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct StreamMsgGetResponse {
    pub subject: string = "";
    pub seq: u64 = 0;
    pub data_len: usize = 0;
    pub headers_len: usize = 0;
    pub time_rfc3339: string = "";

    pub static fn init(): StreamMsgGetResponse { return StreamMsgGetResponse{}; }

    pub fn setSubject(*_, val: string): *StreamMsgGetResponse {
        _.subject = val;
        return _;
    }

    pub fn getSubject(): string {
        return _.subject;
    }

    pub fn setSeq(*_, val: u64): *StreamMsgGetResponse {
        _.seq = val;
        return _;
    }

    pub fn getSeq(): u64 {
        return _.seq;
    }

    pub fn setDataLen(*_, val: usize): *StreamMsgGetResponse {
        _.data_len = val;
        return _;
    }

    pub fn getDataLen(): usize {
        return _.data_len;
    }

    pub fn setHeadersLen(*_, val: usize): *StreamMsgGetResponse {
        _.headers_len = val;
        return _;
    }

    pub fn getHeadersLen(): usize {
        return _.headers_len;
    }

    pub fn setTimeRfc3339(*_, val: string): *StreamMsgGetResponse {
        _.time_rfc3339 = val;
        return _;
    }

    pub fn getTimeRfc3339(): string {
        return _.time_rfc3339;
    }

    pub fn reset(*_) {
        _.subject = "";
        _.seq = 0;
        _.data_len = 0;
        _.headers_len = 0;
        _.time_rfc3339 = "";
    }

    pub fn eql(other: StreamMsgGetResponse): bool {
        if (!std.mem.eql(u8, _.subject, other.subject)) { return false; }
        if (_.seq != other.seq) { return false; }
        if (_.data_len != other.data_len) { return false; }
        if (_.headers_len != other.headers_len) { return false; }
        if (!std.mem.eql(u8, _.time_rfc3339, other.time_rfc3339)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"subject\":")?;
        pushJsonStr(alloc, &out, _.subject)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"seq\":")?;
        pushJsonU64(alloc, &out, _.seq as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"data_len\":")?;
        pushJsonU64(alloc, &out, _.data_len as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"headers_len\":")?;
        pushJsonU64(alloc, &out, _.headers_len as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"time_rfc3339\":")?;
        pushJsonStr(alloc, &out, _.time_rfc3339)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ConsumerListRequest {
    pub stream_name: string = "";
    pub offset: usize = 0;

    pub static fn init(): ConsumerListRequest { return ConsumerListRequest{}; }

    pub fn setStreamName(*_, val: string): *ConsumerListRequest {
        _.stream_name = val;
        return _;
    }

    pub fn getStreamName(): string {
        return _.stream_name;
    }

    pub fn setOffset(*_, val: usize): *ConsumerListRequest {
        _.offset = val;
        return _;
    }

    pub fn getOffset(): usize {
        return _.offset;
    }

    pub fn reset(*_) {
        _.stream_name = "";
        _.offset = 0;
    }

    pub fn eql(other: ConsumerListRequest): bool {
        if (!std.mem.eql(u8, _.stream_name, other.stream_name)) { return false; }
        if (_.offset != other.offset) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"stream_name\":")?;
        pushJsonStr(alloc, &out, _.stream_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"offset\":")?;
        pushJsonU64(alloc, &out, _.offset as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ConsumerListResponse {
    pub total: usize = 0;
    pub offset: usize = 0;
    pub limit: usize = 256;
    pub count: usize = 0;

    pub static fn init(): ConsumerListResponse { return ConsumerListResponse{}; }

    pub fn setTotal(*_, val: usize): *ConsumerListResponse {
        _.total = val;
        return _;
    }

    pub fn getTotal(): usize {
        return _.total;
    }

    pub fn setOffset(*_, val: usize): *ConsumerListResponse {
        _.offset = val;
        return _;
    }

    pub fn getOffset(): usize {
        return _.offset;
    }

    pub fn setLimit(*_, val: usize): *ConsumerListResponse {
        _.limit = val;
        return _;
    }

    pub fn getLimit(): usize {
        return _.limit;
    }

    pub fn setCount(*_, val: usize): *ConsumerListResponse {
        _.count = val;
        return _;
    }

    pub fn getCount(): usize {
        return _.count;
    }

    pub fn reset(*_) {
        _.total = 0;
        _.offset = 0;
        _.limit = 256;
        _.count = 0;
    }

    pub fn eql(other: ConsumerListResponse): bool {
        if (_.total != other.total) { return false; }
        if (_.offset != other.offset) { return false; }
        if (_.limit != other.limit) { return false; }
        if (_.count != other.count) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"total\":")?;
        pushJsonU64(alloc, &out, _.total as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"offset\":")?;
        pushJsonU64(alloc, &out, _.offset as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"limit\":")?;
        pushJsonU64(alloc, &out, _.limit as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"count\":")?;
        pushJsonU64(alloc, &out, _.count as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ConsumerDeleteResponse {
    pub success: bool = true;

    pub static fn init(): ConsumerDeleteResponse { return ConsumerDeleteResponse{}; }

    pub fn setSuccess(*_, val: bool): *ConsumerDeleteResponse {
        _.success = val;
        return _;
    }

    pub fn getSuccess(): bool {
        return _.success;
    }

    pub fn reset(*_) {
        _.success = true;
    }

    pub fn eql(other: ConsumerDeleteResponse): bool {
        if (_.success != other.success) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"success\":")?;
        out.appendSlice(alloc, if (_.success) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct StreamLeaderStepDownResponse {
    pub success: bool = true;

    pub static fn init(): StreamLeaderStepDownResponse { return StreamLeaderStepDownResponse{}; }

    pub fn setSuccess(*_, val: bool): *StreamLeaderStepDownResponse {
        _.success = val;
        return _;
    }

    pub fn getSuccess(): bool {
        return _.success;
    }

    pub fn reset(*_) {
        _.success = true;
    }

    pub fn eql(other: StreamLeaderStepDownResponse): bool {
        if (_.success != other.success) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"success\":")?;
        out.appendSlice(alloc, if (_.success) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct StreamPeerRemoveRequest {
    pub peer: string = "";

    pub static fn init(): StreamPeerRemoveRequest { return StreamPeerRemoveRequest{}; }

    pub fn setPeer(*_, val: string): *StreamPeerRemoveRequest {
        _.peer = val;
        return _;
    }

    pub fn getPeer(): string {
        return _.peer;
    }

    pub fn reset(*_) {
        _.peer = "";
    }

    pub fn eql(other: StreamPeerRemoveRequest): bool {
        if (!std.mem.eql(u8, _.peer, other.peer)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"peer\":")?;
        pushJsonStr(alloc, &out, _.peer)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct StreamPeerRemoveResponse {
    pub success: bool = true;

    pub static fn init(): StreamPeerRemoveResponse { return StreamPeerRemoveResponse{}; }

    pub fn setSuccess(*_, val: bool): *StreamPeerRemoveResponse {
        _.success = val;
        return _;
    }

    pub fn getSuccess(): bool {
        return _.success;
    }

    pub fn reset(*_) {
        _.success = true;
    }

    pub fn eql(other: StreamPeerRemoveResponse): bool {
        if (_.success != other.success) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"success\":")?;
        out.appendSlice(alloc, if (_.success) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ConsumerUnpinRequest {
    pub group: string = "";

    pub static fn init(): ConsumerUnpinRequest { return ConsumerUnpinRequest{}; }

    pub fn setGroup(*_, val: string): *ConsumerUnpinRequest {
        _.group = val;
        return _;
    }

    pub fn getGroup(): string {
        return _.group;
    }

    pub fn reset(*_) {
        _.group = "";
    }

    pub fn eql(other: ConsumerUnpinRequest): bool {
        if (!std.mem.eql(u8, _.group, other.group)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"group\":")?;
        pushJsonStr(alloc, &out, _.group)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

