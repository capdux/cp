// JetStream KV Key Validator, Revision History, Watcher State Machine, and Bucket Operations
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

pub struct KvWatcherState {
    pub bucket: string = "";
    pub key_filter: string = ">";
    pub last_revision: u64 = 0;
    pub initial_done: bool = false;
    pub events_emitted: u64 = 0;
    pub ignore_deletes: bool = false;
    pub include_history: bool = false;
    pub meta_only: bool = false;
    pub stopped: bool = false;

    pub static fn init(): KvWatcherState { return KvWatcherState{}; }

    pub fn setBucket(*_, val: string): *KvWatcherState {
        _.bucket = val;
        return _;
    }

    pub fn getBucket(): string {
        return _.bucket;
    }

    pub fn setKeyFilter(*_, val: string): *KvWatcherState {
        _.key_filter = val;
        return _;
    }

    pub fn getKeyFilter(): string {
        return _.key_filter;
    }

    pub fn setLastRevision(*_, val: u64): *KvWatcherState {
        _.last_revision = val;
        return _;
    }

    pub fn getLastRevision(): u64 {
        return _.last_revision;
    }

    pub fn setInitialDone(*_, val: bool): *KvWatcherState {
        _.initial_done = val;
        return _;
    }

    pub fn getInitialDone(): bool {
        return _.initial_done;
    }

    pub fn setEventsEmitted(*_, val: u64): *KvWatcherState {
        _.events_emitted = val;
        return _;
    }

    pub fn getEventsEmitted(): u64 {
        return _.events_emitted;
    }

    pub fn setIgnoreDeletes(*_, val: bool): *KvWatcherState {
        _.ignore_deletes = val;
        return _;
    }

    pub fn getIgnoreDeletes(): bool {
        return _.ignore_deletes;
    }

    pub fn setIncludeHistory(*_, val: bool): *KvWatcherState {
        _.include_history = val;
        return _;
    }

    pub fn getIncludeHistory(): bool {
        return _.include_history;
    }

    pub fn setMetaOnly(*_, val: bool): *KvWatcherState {
        _.meta_only = val;
        return _;
    }

    pub fn getMetaOnly(): bool {
        return _.meta_only;
    }

    pub fn setStopped(*_, val: bool): *KvWatcherState {
        _.stopped = val;
        return _;
    }

    pub fn getStopped(): bool {
        return _.stopped;
    }

    pub fn reset(*_) {
        _.bucket = "";
        _.key_filter = ">";
        _.last_revision = 0;
        _.initial_done = false;
        _.events_emitted = 0;
        _.ignore_deletes = false;
        _.include_history = false;
        _.meta_only = false;
        _.stopped = false;
    }

    pub fn eql(other: KvWatcherState): bool {
        if (!std.mem.eql(u8, _.bucket, other.bucket)) { return false; }
        if (!std.mem.eql(u8, _.key_filter, other.key_filter)) { return false; }
        if (_.last_revision != other.last_revision) { return false; }
        if (_.initial_done != other.initial_done) { return false; }
        if (_.events_emitted != other.events_emitted) { return false; }
        if (_.ignore_deletes != other.ignore_deletes) { return false; }
        if (_.include_history != other.include_history) { return false; }
        if (_.meta_only != other.meta_only) { return false; }
        if (_.stopped != other.stopped) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"bucket\":")?;
        pushJsonStr(alloc, &out, _.bucket)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"key_filter\":")?;
        pushJsonStr(alloc, &out, _.key_filter)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"last_revision\":")?;
        pushJsonU64(alloc, &out, _.last_revision as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"initial_done\":")?;
        out.appendSlice(alloc, if (_.initial_done) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"events_emitted\":")?;
        pushJsonU64(alloc, &out, _.events_emitted as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"ignore_deletes\":")?;
        out.appendSlice(alloc, if (_.ignore_deletes) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"include_history\":")?;
        out.appendSlice(alloc, if (_.include_history) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"meta_only\":")?;
        out.appendSlice(alloc, if (_.meta_only) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"stopped\":")?;
        out.appendSlice(alloc, if (_.stopped) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct KvKeyStats {
    pub bucket: string = "";
    pub key: string = "";
    pub revisions: usize = 0;
    pub latest_revision: u64 = 0;
    pub total_bytes: u64 = 0;
    pub is_deleted: bool = false;

    pub static fn init(): KvKeyStats { return KvKeyStats{}; }

    pub fn setBucket(*_, val: string): *KvKeyStats {
        _.bucket = val;
        return _;
    }

    pub fn getBucket(): string {
        return _.bucket;
    }

    pub fn setKey(*_, val: string): *KvKeyStats {
        _.key = val;
        return _;
    }

    pub fn getKey(): string {
        return _.key;
    }

    pub fn setRevisions(*_, val: usize): *KvKeyStats {
        _.revisions = val;
        return _;
    }

    pub fn getRevisions(): usize {
        return _.revisions;
    }

    pub fn setLatestRevision(*_, val: u64): *KvKeyStats {
        _.latest_revision = val;
        return _;
    }

    pub fn getLatestRevision(): u64 {
        return _.latest_revision;
    }

    pub fn setTotalBytes(*_, val: u64): *KvKeyStats {
        _.total_bytes = val;
        return _;
    }

    pub fn getTotalBytes(): u64 {
        return _.total_bytes;
    }

    pub fn setIsDeleted(*_, val: bool): *KvKeyStats {
        _.is_deleted = val;
        return _;
    }

    pub fn getIsDeleted(): bool {
        return _.is_deleted;
    }

    pub fn reset(*_) {
        _.bucket = "";
        _.key = "";
        _.revisions = 0;
        _.latest_revision = 0;
        _.total_bytes = 0;
        _.is_deleted = false;
    }

    pub fn eql(other: KvKeyStats): bool {
        if (!std.mem.eql(u8, _.bucket, other.bucket)) { return false; }
        if (!std.mem.eql(u8, _.key, other.key)) { return false; }
        if (_.revisions != other.revisions) { return false; }
        if (_.latest_revision != other.latest_revision) { return false; }
        if (_.total_bytes != other.total_bytes) { return false; }
        if (_.is_deleted != other.is_deleted) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"bucket\":")?;
        pushJsonStr(alloc, &out, _.bucket)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"key\":")?;
        pushJsonStr(alloc, &out, _.key)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"revisions\":")?;
        pushJsonU64(alloc, &out, _.revisions as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"latest_revision\":")?;
        pushJsonU64(alloc, &out, _.latest_revision as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"total_bytes\":")?;
        pushJsonU64(alloc, &out, _.total_bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"is_deleted\":")?;
        out.appendSlice(alloc, if (_.is_deleted) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct KvBatchPutItem {
    pub key: string = "";
    pub value_len: usize = 0;
    pub expected_revision: u64 = 0;
    pub ttl_secs: u64 = 0;

    pub static fn init(): KvBatchPutItem { return KvBatchPutItem{}; }

    pub fn setKey(*_, val: string): *KvBatchPutItem {
        _.key = val;
        return _;
    }

    pub fn getKey(): string {
        return _.key;
    }

    pub fn setValueLen(*_, val: usize): *KvBatchPutItem {
        _.value_len = val;
        return _;
    }

    pub fn getValueLen(): usize {
        return _.value_len;
    }

    pub fn setExpectedRevision(*_, val: u64): *KvBatchPutItem {
        _.expected_revision = val;
        return _;
    }

    pub fn getExpectedRevision(): u64 {
        return _.expected_revision;
    }

    pub fn setTtlSecs(*_, val: u64): *KvBatchPutItem {
        _.ttl_secs = val;
        return _;
    }

    pub fn getTtlSecs(): u64 {
        return _.ttl_secs;
    }

    pub fn reset(*_) {
        _.key = "";
        _.value_len = 0;
        _.expected_revision = 0;
        _.ttl_secs = 0;
    }

    pub fn eql(other: KvBatchPutItem): bool {
        if (!std.mem.eql(u8, _.key, other.key)) { return false; }
        if (_.value_len != other.value_len) { return false; }
        if (_.expected_revision != other.expected_revision) { return false; }
        if (_.ttl_secs != other.ttl_secs) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"key\":")?;
        pushJsonStr(alloc, &out, _.key)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"value_len\":")?;
        pushJsonU64(alloc, &out, _.value_len as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"expected_revision\":")?;
        pushJsonU64(alloc, &out, _.expected_revision as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"ttl_secs\":")?;
        pushJsonU64(alloc, &out, _.ttl_secs as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct KvBatchPutResult {
    pub total_items: usize = 0;
    pub succeeded: usize = 0;
    pub failed: usize = 0;
    pub last_revision: u64 = 0;

    pub static fn init(): KvBatchPutResult { return KvBatchPutResult{}; }

    pub fn setTotalItems(*_, val: usize): *KvBatchPutResult {
        _.total_items = val;
        return _;
    }

    pub fn getTotalItems(): usize {
        return _.total_items;
    }

    pub fn setSucceeded(*_, val: usize): *KvBatchPutResult {
        _.succeeded = val;
        return _;
    }

    pub fn getSucceeded(): usize {
        return _.succeeded;
    }

    pub fn setFailed(*_, val: usize): *KvBatchPutResult {
        _.failed = val;
        return _;
    }

    pub fn getFailed(): usize {
        return _.failed;
    }

    pub fn setLastRevision(*_, val: u64): *KvBatchPutResult {
        _.last_revision = val;
        return _;
    }

    pub fn getLastRevision(): u64 {
        return _.last_revision;
    }

    pub fn reset(*_) {
        _.total_items = 0;
        _.succeeded = 0;
        _.failed = 0;
        _.last_revision = 0;
    }

    pub fn eql(other: KvBatchPutResult): bool {
        if (_.total_items != other.total_items) { return false; }
        if (_.succeeded != other.succeeded) { return false; }
        if (_.failed != other.failed) { return false; }
        if (_.last_revision != other.last_revision) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"total_items\":")?;
        pushJsonU64(alloc, &out, _.total_items as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"succeeded\":")?;
        pushJsonU64(alloc, &out, _.succeeded as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"failed\":")?;
        pushJsonU64(alloc, &out, _.failed as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"last_revision\":")?;
        pushJsonU64(alloc, &out, _.last_revision as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct KvCompactionStats {
    pub bucket: string = "";
    pub keys_scanned: usize = 0;
    pub tombstones_purged: u64 = 0;
    pub bytes_reclaimed: u64 = 0;

    pub static fn init(): KvCompactionStats { return KvCompactionStats{}; }

    pub fn setBucket(*_, val: string): *KvCompactionStats {
        _.bucket = val;
        return _;
    }

    pub fn getBucket(): string {
        return _.bucket;
    }

    pub fn setKeysScanned(*_, val: usize): *KvCompactionStats {
        _.keys_scanned = val;
        return _;
    }

    pub fn getKeysScanned(): usize {
        return _.keys_scanned;
    }

    pub fn setTombstonesPurged(*_, val: u64): *KvCompactionStats {
        _.tombstones_purged = val;
        return _;
    }

    pub fn getTombstonesPurged(): u64 {
        return _.tombstones_purged;
    }

    pub fn setBytesReclaimed(*_, val: u64): *KvCompactionStats {
        _.bytes_reclaimed = val;
        return _;
    }

    pub fn getBytesReclaimed(): u64 {
        return _.bytes_reclaimed;
    }

    pub fn reset(*_) {
        _.bucket = "";
        _.keys_scanned = 0;
        _.tombstones_purged = 0;
        _.bytes_reclaimed = 0;
    }

    pub fn eql(other: KvCompactionStats): bool {
        if (!std.mem.eql(u8, _.bucket, other.bucket)) { return false; }
        if (_.keys_scanned != other.keys_scanned) { return false; }
        if (_.tombstones_purged != other.tombstones_purged) { return false; }
        if (_.bytes_reclaimed != other.bytes_reclaimed) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"bucket\":")?;
        pushJsonStr(alloc, &out, _.bucket)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"keys_scanned\":")?;
        pushJsonU64(alloc, &out, _.keys_scanned as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"tombstones_purged\":")?;
        pushJsonU64(alloc, &out, _.tombstones_purged as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"bytes_reclaimed\":")?;
        pushJsonU64(alloc, &out, _.bytes_reclaimed as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct KvSnapshotEntry {
    pub key: string = "";
    pub revision: u64 = 0;
    pub created_ns: i64 = 0;
    pub value_len: usize = 0;
    pub operation_code: u8 = 0;

    pub static fn init(): KvSnapshotEntry { return KvSnapshotEntry{}; }

    pub fn setKey(*_, val: string): *KvSnapshotEntry {
        _.key = val;
        return _;
    }

    pub fn getKey(): string {
        return _.key;
    }

    pub fn setRevision(*_, val: u64): *KvSnapshotEntry {
        _.revision = val;
        return _;
    }

    pub fn getRevision(): u64 {
        return _.revision;
    }

    pub fn setCreatedNs(*_, val: i64): *KvSnapshotEntry {
        _.created_ns = val;
        return _;
    }

    pub fn getCreatedNs(): i64 {
        return _.created_ns;
    }

    pub fn setValueLen(*_, val: usize): *KvSnapshotEntry {
        _.value_len = val;
        return _;
    }

    pub fn getValueLen(): usize {
        return _.value_len;
    }

    pub fn setOperationCode(*_, val: u8): *KvSnapshotEntry {
        _.operation_code = val;
        return _;
    }

    pub fn getOperationCode(): u8 {
        return _.operation_code;
    }

    pub fn reset(*_) {
        _.key = "";
        _.revision = 0;
        _.created_ns = 0;
        _.value_len = 0;
        _.operation_code = 0;
    }

    pub fn eql(other: KvSnapshotEntry): bool {
        if (!std.mem.eql(u8, _.key, other.key)) { return false; }
        if (_.revision != other.revision) { return false; }
        if (_.created_ns != other.created_ns) { return false; }
        if (_.value_len != other.value_len) { return false; }
        if (_.operation_code != other.operation_code) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"key\":")?;
        pushJsonStr(alloc, &out, _.key)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"revision\":")?;
        pushJsonU64(alloc, &out, _.revision as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"created_ns\":")?;
        pushJsonI64(alloc, &out, _.created_ns as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"value_len\":")?;
        pushJsonU64(alloc, &out, _.value_len as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"operation_code\":")?;
        pushJsonU64(alloc, &out, _.operation_code as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct KvReplicationStatus {
    pub bucket: string = "";
    pub source_bucket: string = "";
    pub lag_messages: u64 = 0;
    pub active_ns: u64 = 0;
    pub healthy: bool = true;

    pub static fn init(): KvReplicationStatus { return KvReplicationStatus{}; }

    pub fn setBucket(*_, val: string): *KvReplicationStatus {
        _.bucket = val;
        return _;
    }

    pub fn getBucket(): string {
        return _.bucket;
    }

    pub fn setSourceBucket(*_, val: string): *KvReplicationStatus {
        _.source_bucket = val;
        return _;
    }

    pub fn getSourceBucket(): string {
        return _.source_bucket;
    }

    pub fn setLagMessages(*_, val: u64): *KvReplicationStatus {
        _.lag_messages = val;
        return _;
    }

    pub fn getLagMessages(): u64 {
        return _.lag_messages;
    }

    pub fn setActiveNs(*_, val: u64): *KvReplicationStatus {
        _.active_ns = val;
        return _;
    }

    pub fn getActiveNs(): u64 {
        return _.active_ns;
    }

    pub fn setHealthy(*_, val: bool): *KvReplicationStatus {
        _.healthy = val;
        return _;
    }

    pub fn getHealthy(): bool {
        return _.healthy;
    }

    pub fn reset(*_) {
        _.bucket = "";
        _.source_bucket = "";
        _.lag_messages = 0;
        _.active_ns = 0;
        _.healthy = true;
    }

    pub fn eql(other: KvReplicationStatus): bool {
        if (!std.mem.eql(u8, _.bucket, other.bucket)) { return false; }
        if (!std.mem.eql(u8, _.source_bucket, other.source_bucket)) { return false; }
        if (_.lag_messages != other.lag_messages) { return false; }
        if (_.active_ns != other.active_ns) { return false; }
        if (_.healthy != other.healthy) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"bucket\":")?;
        pushJsonStr(alloc, &out, _.bucket)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"source_bucket\":")?;
        pushJsonStr(alloc, &out, _.source_bucket)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"lag_messages\":")?;
        pushJsonU64(alloc, &out, _.lag_messages as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"active_ns\":")?;
        pushJsonU64(alloc, &out, _.active_ns as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"healthy\":")?;
        out.appendSlice(alloc, if (_.healthy) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct KvTtlMarker {
    pub key: string = "";
    pub revision: u64 = 0;
    pub expires_at_ns: i64 = 0;
    pub reason: string = "MaxAge";

    pub static fn init(): KvTtlMarker { return KvTtlMarker{}; }

    pub fn setKey(*_, val: string): *KvTtlMarker {
        _.key = val;
        return _;
    }

    pub fn getKey(): string {
        return _.key;
    }

    pub fn setRevision(*_, val: u64): *KvTtlMarker {
        _.revision = val;
        return _;
    }

    pub fn getRevision(): u64 {
        return _.revision;
    }

    pub fn setExpiresAtNs(*_, val: i64): *KvTtlMarker {
        _.expires_at_ns = val;
        return _;
    }

    pub fn getExpiresAtNs(): i64 {
        return _.expires_at_ns;
    }

    pub fn setReason(*_, val: string): *KvTtlMarker {
        _.reason = val;
        return _;
    }

    pub fn getReason(): string {
        return _.reason;
    }

    pub fn reset(*_) {
        _.key = "";
        _.revision = 0;
        _.expires_at_ns = 0;
        _.reason = "MaxAge";
    }

    pub fn eql(other: KvTtlMarker): bool {
        if (!std.mem.eql(u8, _.key, other.key)) { return false; }
        if (_.revision != other.revision) { return false; }
        if (_.expires_at_ns != other.expires_at_ns) { return false; }
        if (!std.mem.eql(u8, _.reason, other.reason)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"key\":")?;
        pushJsonStr(alloc, &out, _.key)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"revision\":")?;
        pushJsonU64(alloc, &out, _.revision as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"expires_at_ns\":")?;
        pushJsonI64(alloc, &out, _.expires_at_ns as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"reason\":")?;
        pushJsonStr(alloc, &out, _.reason)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct KvAuditRecord {
    pub bucket: string = "";
    pub key: string = "";
    pub action: string = "PUT";
    pub revision: u64 = 0;
    pub actor: string = "";
    pub timestamp_ns: i64 = 0;

    pub static fn init(): KvAuditRecord { return KvAuditRecord{}; }

    pub fn setBucket(*_, val: string): *KvAuditRecord {
        _.bucket = val;
        return _;
    }

    pub fn getBucket(): string {
        return _.bucket;
    }

    pub fn setKey(*_, val: string): *KvAuditRecord {
        _.key = val;
        return _;
    }

    pub fn getKey(): string {
        return _.key;
    }

    pub fn setAction(*_, val: string): *KvAuditRecord {
        _.action = val;
        return _;
    }

    pub fn getAction(): string {
        return _.action;
    }

    pub fn setRevision(*_, val: u64): *KvAuditRecord {
        _.revision = val;
        return _;
    }

    pub fn getRevision(): u64 {
        return _.revision;
    }

    pub fn setActor(*_, val: string): *KvAuditRecord {
        _.actor = val;
        return _;
    }

    pub fn getActor(): string {
        return _.actor;
    }

    pub fn setTimestampNs(*_, val: i64): *KvAuditRecord {
        _.timestamp_ns = val;
        return _;
    }

    pub fn getTimestampNs(): i64 {
        return _.timestamp_ns;
    }

    pub fn reset(*_) {
        _.bucket = "";
        _.key = "";
        _.action = "PUT";
        _.revision = 0;
        _.actor = "";
        _.timestamp_ns = 0;
    }

    pub fn eql(other: KvAuditRecord): bool {
        if (!std.mem.eql(u8, _.bucket, other.bucket)) { return false; }
        if (!std.mem.eql(u8, _.key, other.key)) { return false; }
        if (!std.mem.eql(u8, _.action, other.action)) { return false; }
        if (_.revision != other.revision) { return false; }
        if (!std.mem.eql(u8, _.actor, other.actor)) { return false; }
        if (_.timestamp_ns != other.timestamp_ns) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"bucket\":")?;
        pushJsonStr(alloc, &out, _.bucket)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"key\":")?;
        pushJsonStr(alloc, &out, _.key)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"action\":")?;
        pushJsonStr(alloc, &out, _.action)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"revision\":")?;
        pushJsonU64(alloc, &out, _.revision as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"actor\":")?;
        pushJsonStr(alloc, &out, _.actor)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"timestamp_ns\":")?;
        pushJsonI64(alloc, &out, _.timestamp_ns as i64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct KvQuotaLimits {
    pub max_keys: i64 = -1;
    pub max_value_bytes: i32 = -1;
    pub max_bucket_bytes: i64 = -1;
    pub max_history_per_key: u8 = 64;

    pub static fn init(): KvQuotaLimits { return KvQuotaLimits{}; }

    pub fn setMaxKeys(*_, val: i64): *KvQuotaLimits {
        _.max_keys = val;
        return _;
    }

    pub fn getMaxKeys(): i64 {
        return _.max_keys;
    }

    pub fn setMaxValueBytes(*_, val: i32): *KvQuotaLimits {
        _.max_value_bytes = val;
        return _;
    }

    pub fn getMaxValueBytes(): i32 {
        return _.max_value_bytes;
    }

    pub fn setMaxBucketBytes(*_, val: i64): *KvQuotaLimits {
        _.max_bucket_bytes = val;
        return _;
    }

    pub fn getMaxBucketBytes(): i64 {
        return _.max_bucket_bytes;
    }

    pub fn setMaxHistoryPerKey(*_, val: u8): *KvQuotaLimits {
        _.max_history_per_key = val;
        return _;
    }

    pub fn getMaxHistoryPerKey(): u8 {
        return _.max_history_per_key;
    }

    pub fn reset(*_) {
        _.max_keys = -1;
        _.max_value_bytes = -1;
        _.max_bucket_bytes = -1;
        _.max_history_per_key = 64;
    }

    pub fn eql(other: KvQuotaLimits): bool {
        if (_.max_keys != other.max_keys) { return false; }
        if (_.max_value_bytes != other.max_value_bytes) { return false; }
        if (_.max_bucket_bytes != other.max_bucket_bytes) { return false; }
        if (_.max_history_per_key != other.max_history_per_key) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"max_keys\":")?;
        pushJsonI64(alloc, &out, _.max_keys as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_value_bytes\":")?;
        pushJsonI64(alloc, &out, _.max_value_bytes as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_bucket_bytes\":")?;
        pushJsonI64(alloc, &out, _.max_bucket_bytes as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_history_per_key\":")?;
        pushJsonU64(alloc, &out, _.max_history_per_key as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

// Validate a NATS JetStream KV key (allowed: a-z A-Z 0-9 _ - / = . and no leading/trailing dot)
pub fn isValidKvKey(key: string): bool {
    if (key.len == 0) { return false; }
    if (key[0] == '.' || key[key.len - 1] == '.') { return false; }
    let prev_dot = false;
    let i: usize = 0;
    while (i < key.len) {
        const c = key[i];
        const ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                   c == '_' || c == '-' || c == '/' || c == '=' || c == '.';
        if (!ok) { return false; }
        if (c == '.') {
            if (prev_dot) { return false; }
            prev_dot = true;
        } else {
            prev_dot = false;
        }
        i += 1;
    }
    return true;
}

pub fn isValidKvBucketName(bucket: string): bool {
    if (bucket.len == 0) { return false; }
    let i: usize = 0;
    while (i < bucket.len) {
        const c = bucket[i];
        const ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                   c == '_' || c == '-';
        if (!ok) { return false; }
        i += 1;
    }
    return true;
}
