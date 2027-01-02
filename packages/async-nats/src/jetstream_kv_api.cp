// JetStream Key-Value Store Configuration, Watch Options, Status, History, and Mirror DTOs
const std = @import("std");
import { OwnedBytes } from "cap:col";
import { NatsErr } from "./errors.cp";

fn appendJsonStr(alloc: std.mem.Allocator, out: *OwnedBytes, s: string): !void {
    * = alloc;
    out.appendByte('"')?;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c == '"') { out.appendSlice("\\\"")?; }
        else if (c == '\\') { out.appendSlice("\\\\")?; }
        else if (c == '\n') { out.appendSlice("\\n")?; }
        else if (c == '\r') { out.appendSlice("\\r")?; }
        else if (c == '\t') { out.appendSlice("\\t")?; }
        else { out.appendByte(c)?; }
        i += 1;
    }
    out.appendByte('"')?;
}

fn appendJsonI64(alloc: std.mem.Allocator, out: *OwnedBytes, v: i64): !void {
    * = alloc;
    let buf: [32]u8 = [0; 32];
    const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch return NatsErr.OutOfMemory;
    out.appendSlice(s)?;
}

fn appendJsonU64(alloc: std.mem.Allocator, out: *OwnedBytes, v: u64): !void {
    * = alloc;
    let buf: [32]u8 = [0; 32];
    const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch return NatsErr.OutOfMemory;
    out.appendSlice(s)?;
}

pub struct KvBucketConfig {
    pub bucket: string = "";
    pub description: string = "";
    pub max_value_size: i32 = -1;
    pub history: i64 = 1;
    pub max_age_ns: u64 = 0;
    pub max_bytes: i64 = -1;
    pub storage_memory: bool = false;
    pub num_replicas: usize = 1;
    pub compression: bool = false;
    pub limit_markers_ns: u64 = 0;
    pub placement_cluster: string = "";
    pub republish_src: string = "";
    pub republish_dest: string = "";

    pub static fn init(): KvBucketConfig {
        return KvBucketConfig{};
    }

    pub fn withBucket(*_, val: string): *KvBucketConfig {
        _.bucket = val;
        return _;
    }

    pub fn withDescription(*_, val: string): *KvBucketConfig {
        _.description = val;
        return _;
    }

    pub fn withMaxValueSize(*_, val: i32): *KvBucketConfig {
        _.max_value_size = val;
        return _;
    }

    pub fn withHistory(*_, val: i64): *KvBucketConfig {
        _.history = val;
        return _;
    }

    pub fn withMaxAgeNs(*_, val: u64): *KvBucketConfig {
        _.max_age_ns = val;
        return _;
    }

    pub fn withMaxBytes(*_, val: i64): *KvBucketConfig {
        _.max_bytes = val;
        return _;
    }

    pub fn withStorageMemory(*_, val: bool): *KvBucketConfig {
        _.storage_memory = val;
        return _;
    }

    pub fn withNumReplicas(*_, val: usize): *KvBucketConfig {
        _.num_replicas = val;
        return _;
    }

    pub fn withCompression(*_, val: bool): *KvBucketConfig {
        _.compression = val;
        return _;
    }

    pub fn withLimitMarkersNs(*_, val: u64): *KvBucketConfig {
        _.limit_markers_ns = val;
        return _;
    }

    pub fn withPlacementCluster(*_, val: string): *KvBucketConfig {
        _.placement_cluster = val;
        return _;
    }

    pub fn withRepublishSrc(*_, val: string): *KvBucketConfig {
        _.republish_src = val;
        return _;
    }

    pub fn withRepublishDest(*_, val: string): *KvBucketConfig {
        _.republish_dest = val;
        return _;
    }

    pub fn eql(other: KvBucketConfig): bool {
        if (!std.mem.eql(u8, _.bucket, other.bucket)) { return false; }
        if (!std.mem.eql(u8, _.description, other.description)) { return false; }
        if (_.max_value_size != other.max_value_size) { return false; }
        if (_.history != other.history) { return false; }
        if (_.max_age_ns != other.max_age_ns) { return false; }
        if (_.max_bytes != other.max_bytes) { return false; }
        if (_.storage_memory != other.storage_memory) { return false; }
        if (_.num_replicas != other.num_replicas) { return false; }
        if (_.compression != other.compression) { return false; }
        if (_.limit_markers_ns != other.limit_markers_ns) { return false; }
        if (!std.mem.eql(u8, _.placement_cluster, other.placement_cluster)) { return false; }
        if (!std.mem.eql(u8, _.republish_src, other.republish_src)) { return false; }
        if (!std.mem.eql(u8, _.republish_dest, other.republish_dest)) { return false; }
        return true;
    }

    pub fn validate(): !void {
        if (_.bucket.len == 0) { return NatsErr.InvalidSubject; }
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"bucket\":")?;
        appendJsonStr(alloc, &out, _.bucket)?;
        out.appendByte(',')?;
        out.appendSlice("\"description\":")?;
        appendJsonStr(alloc, &out, _.description)?;
        out.appendByte(',')?;
        out.appendSlice("\"max_value_size\":")?;
        appendJsonI64(alloc, &out, _.max_value_size as i64)?;
        out.appendByte(',')?;
        out.appendSlice("\"history\":")?;
        appendJsonI64(alloc, &out, _.history as i64)?;
        out.appendByte(',')?;
        out.appendSlice("\"max_age_ns\":")?;
        appendJsonU64(alloc, &out, _.max_age_ns as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"max_bytes\":")?;
        appendJsonI64(alloc, &out, _.max_bytes as i64)?;
        out.appendByte(',')?;
        out.appendSlice("\"storage_memory\":")?;
        out.appendSlice(if (_.storage_memory) "true" else "false")?;
        out.appendByte(',')?;
        out.appendSlice("\"num_replicas\":")?;
        appendJsonU64(alloc, &out, _.num_replicas as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"compression\":")?;
        out.appendSlice(if (_.compression) "true" else "false")?;
        out.appendByte(',')?;
        out.appendSlice("\"limit_markers_ns\":")?;
        appendJsonU64(alloc, &out, _.limit_markers_ns as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"placement_cluster\":")?;
        appendJsonStr(alloc, &out, _.placement_cluster)?;
        out.appendByte(',')?;
        out.appendSlice("\"republish_src\":")?;
        appendJsonStr(alloc, &out, _.republish_src)?;
        out.appendByte(',')?;
        out.appendSlice("\"republish_dest\":")?;
        appendJsonStr(alloc, &out, _.republish_dest)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct KvBucketStatus {
    pub bucket: string = "";
    pub values: u64 = 0;
    pub history: i64 = 1;
    pub ttl_ns: u64 = 0;
    pub bytes: u64 = 0;
    pub backing_store: string = "JetStream";
    pub is_compressed: bool = false;
    pub num_replicas: usize = 1;

    pub static fn init(): KvBucketStatus {
        return KvBucketStatus{};
    }

    pub fn withBucket(*_, val: string): *KvBucketStatus {
        _.bucket = val;
        return _;
    }

    pub fn withValues(*_, val: u64): *KvBucketStatus {
        _.values = val;
        return _;
    }

    pub fn withHistory(*_, val: i64): *KvBucketStatus {
        _.history = val;
        return _;
    }

    pub fn withTtlNs(*_, val: u64): *KvBucketStatus {
        _.ttl_ns = val;
        return _;
    }

    pub fn withBytes(*_, val: u64): *KvBucketStatus {
        _.bytes = val;
        return _;
    }

    pub fn withBackingStore(*_, val: string): *KvBucketStatus {
        _.backing_store = val;
        return _;
    }

    pub fn withIsCompressed(*_, val: bool): *KvBucketStatus {
        _.is_compressed = val;
        return _;
    }

    pub fn withNumReplicas(*_, val: usize): *KvBucketStatus {
        _.num_replicas = val;
        return _;
    }

    pub fn eql(other: KvBucketStatus): bool {
        if (!std.mem.eql(u8, _.bucket, other.bucket)) { return false; }
        if (_.values != other.values) { return false; }
        if (_.history != other.history) { return false; }
        if (_.ttl_ns != other.ttl_ns) { return false; }
        if (_.bytes != other.bytes) { return false; }
        if (!std.mem.eql(u8, _.backing_store, other.backing_store)) { return false; }
        if (_.is_compressed != other.is_compressed) { return false; }
        if (_.num_replicas != other.num_replicas) { return false; }
        return true;
    }

    pub fn validate(): !void {
        if (_.bucket.len == 0) { return NatsErr.InvalidSubject; }
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"bucket\":")?;
        appendJsonStr(alloc, &out, _.bucket)?;
        out.appendByte(',')?;
        out.appendSlice("\"values\":")?;
        appendJsonU64(alloc, &out, _.values as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"history\":")?;
        appendJsonI64(alloc, &out, _.history as i64)?;
        out.appendByte(',')?;
        out.appendSlice("\"ttl_ns\":")?;
        appendJsonU64(alloc, &out, _.ttl_ns as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"bytes\":")?;
        appendJsonU64(alloc, &out, _.bytes as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"backing_store\":")?;
        appendJsonStr(alloc, &out, _.backing_store)?;
        out.appendByte(',')?;
        out.appendSlice("\"is_compressed\":")?;
        out.appendSlice(if (_.is_compressed) "true" else "false")?;
        out.appendByte(',')?;
        out.appendSlice("\"num_replicas\":")?;
        appendJsonU64(alloc, &out, _.num_replicas as u64)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct KvWatchOptions {
    pub key_pattern: string = ">";
    pub include_history: bool = false;
    pub ignore_deletes: bool = false;
    pub meta_only: bool = false;
    pub updates_only: bool = false;
    pub resume_from_revision: u64 = 0;

    pub static fn init(): KvWatchOptions {
        return KvWatchOptions{};
    }

    pub fn withKeyPattern(*_, val: string): *KvWatchOptions {
        _.key_pattern = val;
        return _;
    }

    pub fn withIncludeHistory(*_, val: bool): *KvWatchOptions {
        _.include_history = val;
        return _;
    }

    pub fn withIgnoreDeletes(*_, val: bool): *KvWatchOptions {
        _.ignore_deletes = val;
        return _;
    }

    pub fn withMetaOnly(*_, val: bool): *KvWatchOptions {
        _.meta_only = val;
        return _;
    }

    pub fn withUpdatesOnly(*_, val: bool): *KvWatchOptions {
        _.updates_only = val;
        return _;
    }

    pub fn withResumeFromRevision(*_, val: u64): *KvWatchOptions {
        _.resume_from_revision = val;
        return _;
    }

    pub fn eql(other: KvWatchOptions): bool {
        if (!std.mem.eql(u8, _.key_pattern, other.key_pattern)) { return false; }
        if (_.include_history != other.include_history) { return false; }
        if (_.ignore_deletes != other.ignore_deletes) { return false; }
        if (_.meta_only != other.meta_only) { return false; }
        if (_.updates_only != other.updates_only) { return false; }
        if (_.resume_from_revision != other.resume_from_revision) { return false; }
        return true;
    }

    pub fn validate(): !void {
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"key_pattern\":")?;
        appendJsonStr(alloc, &out, _.key_pattern)?;
        out.appendByte(',')?;
        out.appendSlice("\"include_history\":")?;
        out.appendSlice(if (_.include_history) "true" else "false")?;
        out.appendByte(',')?;
        out.appendSlice("\"ignore_deletes\":")?;
        out.appendSlice(if (_.ignore_deletes) "true" else "false")?;
        out.appendByte(',')?;
        out.appendSlice("\"meta_only\":")?;
        out.appendSlice(if (_.meta_only) "true" else "false")?;
        out.appendByte(',')?;
        out.appendSlice("\"updates_only\":")?;
        out.appendSlice(if (_.updates_only) "true" else "false")?;
        out.appendByte(',')?;
        out.appendSlice("\"resume_from_revision\":")?;
        appendJsonU64(alloc, &out, _.resume_from_revision as u64)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct KvPurgeOptions {
    pub key: string = "";
    pub expected_last_revision: u64 = 0;
    pub keep_marker: bool = true;
    pub marker_ttl_ns: u64 = 0;

    pub static fn init(): KvPurgeOptions {
        return KvPurgeOptions{};
    }

    pub fn withKey(*_, val: string): *KvPurgeOptions {
        _.key = val;
        return _;
    }

    pub fn withExpectedLastRevision(*_, val: u64): *KvPurgeOptions {
        _.expected_last_revision = val;
        return _;
    }

    pub fn withKeepMarker(*_, val: bool): *KvPurgeOptions {
        _.keep_marker = val;
        return _;
    }

    pub fn withMarkerTtlNs(*_, val: u64): *KvPurgeOptions {
        _.marker_ttl_ns = val;
        return _;
    }

    pub fn eql(other: KvPurgeOptions): bool {
        if (!std.mem.eql(u8, _.key, other.key)) { return false; }
        if (_.expected_last_revision != other.expected_last_revision) { return false; }
        if (_.keep_marker != other.keep_marker) { return false; }
        if (_.marker_ttl_ns != other.marker_ttl_ns) { return false; }
        return true;
    }

    pub fn validate(): !void {
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"key\":")?;
        appendJsonStr(alloc, &out, _.key)?;
        out.appendByte(',')?;
        out.appendSlice("\"expected_last_revision\":")?;
        appendJsonU64(alloc, &out, _.expected_last_revision as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"keep_marker\":")?;
        out.appendSlice(if (_.keep_marker) "true" else "false")?;
        out.appendByte(',')?;
        out.appendSlice("\"marker_ttl_ns\":")?;
        appendJsonU64(alloc, &out, _.marker_ttl_ns as u64)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct KvEntryMeta {
    pub bucket: string = "";
    pub key: string = "";
    pub revision: u64 = 0;
    pub delta: u64 = 0;
    pub created_ns: i64 = 0;
    pub value_len: usize = 0;
    pub is_delete: bool = false;
    pub is_purge: bool = false;

    pub static fn init(): KvEntryMeta {
        return KvEntryMeta{};
    }

    pub fn withBucket(*_, val: string): *KvEntryMeta {
        _.bucket = val;
        return _;
    }

    pub fn withKey(*_, val: string): *KvEntryMeta {
        _.key = val;
        return _;
    }

    pub fn withRevision(*_, val: u64): *KvEntryMeta {
        _.revision = val;
        return _;
    }

    pub fn withDelta(*_, val: u64): *KvEntryMeta {
        _.delta = val;
        return _;
    }

    pub fn withCreatedNs(*_, val: i64): *KvEntryMeta {
        _.created_ns = val;
        return _;
    }

    pub fn withValueLen(*_, val: usize): *KvEntryMeta {
        _.value_len = val;
        return _;
    }

    pub fn withIsDelete(*_, val: bool): *KvEntryMeta {
        _.is_delete = val;
        return _;
    }

    pub fn withIsPurge(*_, val: bool): *KvEntryMeta {
        _.is_purge = val;
        return _;
    }

    pub fn eql(other: KvEntryMeta): bool {
        if (!std.mem.eql(u8, _.bucket, other.bucket)) { return false; }
        if (!std.mem.eql(u8, _.key, other.key)) { return false; }
        if (_.revision != other.revision) { return false; }
        if (_.delta != other.delta) { return false; }
        if (_.created_ns != other.created_ns) { return false; }
        if (_.value_len != other.value_len) { return false; }
        if (_.is_delete != other.is_delete) { return false; }
        if (_.is_purge != other.is_purge) { return false; }
        return true;
    }

    pub fn validate(): !void {
        if (_.bucket.len == 0) { return NatsErr.InvalidSubject; }
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"bucket\":")?;
        appendJsonStr(alloc, &out, _.bucket)?;
        out.appendByte(',')?;
        out.appendSlice("\"key\":")?;
        appendJsonStr(alloc, &out, _.key)?;
        out.appendByte(',')?;
        out.appendSlice("\"revision\":")?;
        appendJsonU64(alloc, &out, _.revision as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"delta\":")?;
        appendJsonU64(alloc, &out, _.delta as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"created_ns\":")?;
        appendJsonI64(alloc, &out, _.created_ns as i64)?;
        out.appendByte(',')?;
        out.appendSlice("\"value_len\":")?;
        appendJsonU64(alloc, &out, _.value_len as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"is_delete\":")?;
        out.appendSlice(if (_.is_delete) "true" else "false")?;
        out.appendByte(',')?;
        out.appendSlice("\"is_purge\":")?;
        out.appendSlice(if (_.is_purge) "true" else "false")?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct KvMirrorConfig {
    pub source_bucket: string = "";
    pub domain: string = "";
    pub external_api: string = "";
    pub opt_start_seq: u64 = 0;

    pub static fn init(): KvMirrorConfig {
        return KvMirrorConfig{};
    }

    pub fn withSourceBucket(*_, val: string): *KvMirrorConfig {
        _.source_bucket = val;
        return _;
    }

    pub fn withDomain(*_, val: string): *KvMirrorConfig {
        _.domain = val;
        return _;
    }

    pub fn withExternalApi(*_, val: string): *KvMirrorConfig {
        _.external_api = val;
        return _;
    }

    pub fn withOptStartSeq(*_, val: u64): *KvMirrorConfig {
        _.opt_start_seq = val;
        return _;
    }

    pub fn eql(other: KvMirrorConfig): bool {
        if (!std.mem.eql(u8, _.source_bucket, other.source_bucket)) { return false; }
        if (!std.mem.eql(u8, _.domain, other.domain)) { return false; }
        if (!std.mem.eql(u8, _.external_api, other.external_api)) { return false; }
        if (_.opt_start_seq != other.opt_start_seq) { return false; }
        return true;
    }

    pub fn validate(): !void {
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"source_bucket\":")?;
        appendJsonStr(alloc, &out, _.source_bucket)?;
        out.appendByte(',')?;
        out.appendSlice("\"domain\":")?;
        appendJsonStr(alloc, &out, _.domain)?;
        out.appendByte(',')?;
        out.appendSlice("\"external_api\":")?;
        appendJsonStr(alloc, &out, _.external_api)?;
        out.appendByte(',')?;
        out.appendSlice("\"opt_start_seq\":")?;
        appendJsonU64(alloc, &out, _.opt_start_seq as u64)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct KvMetricsSnapshot {
    pub puts: u64 = 0;
    pub creates: u64 = 0;
    pub updates: u64 = 0;
    pub deletes: u64 = 0;
    pub purges: u64 = 0;
    pub gets: u64 = 0;
    pub cas_conflicts: u64 = 0;
    pub watch_events: u64 = 0;

    pub static fn init(): KvMetricsSnapshot {
        return KvMetricsSnapshot{};
    }

    pub fn withPuts(*_, val: u64): *KvMetricsSnapshot {
        _.puts = val;
        return _;
    }

    pub fn withCreates(*_, val: u64): *KvMetricsSnapshot {
        _.creates = val;
        return _;
    }

    pub fn withUpdates(*_, val: u64): *KvMetricsSnapshot {
        _.updates = val;
        return _;
    }

    pub fn withDeletes(*_, val: u64): *KvMetricsSnapshot {
        _.deletes = val;
        return _;
    }

    pub fn withPurges(*_, val: u64): *KvMetricsSnapshot {
        _.purges = val;
        return _;
    }

    pub fn withGets(*_, val: u64): *KvMetricsSnapshot {
        _.gets = val;
        return _;
    }

    pub fn withCasConflicts(*_, val: u64): *KvMetricsSnapshot {
        _.cas_conflicts = val;
        return _;
    }

    pub fn withWatchEvents(*_, val: u64): *KvMetricsSnapshot {
        _.watch_events = val;
        return _;
    }

    pub fn eql(other: KvMetricsSnapshot): bool {
        if (_.puts != other.puts) { return false; }
        if (_.creates != other.creates) { return false; }
        if (_.updates != other.updates) { return false; }
        if (_.deletes != other.deletes) { return false; }
        if (_.purges != other.purges) { return false; }
        if (_.gets != other.gets) { return false; }
        if (_.cas_conflicts != other.cas_conflicts) { return false; }
        if (_.watch_events != other.watch_events) { return false; }
        return true;
    }

    pub fn validate(): !void {
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"puts\":")?;
        appendJsonU64(alloc, &out, _.puts as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"creates\":")?;
        appendJsonU64(alloc, &out, _.creates as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"updates\":")?;
        appendJsonU64(alloc, &out, _.updates as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"deletes\":")?;
        appendJsonU64(alloc, &out, _.deletes as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"purges\":")?;
        appendJsonU64(alloc, &out, _.purges as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"gets\":")?;
        appendJsonU64(alloc, &out, _.gets as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"cas_conflicts\":")?;
        appendJsonU64(alloc, &out, _.cas_conflicts as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"watch_events\":")?;
        appendJsonU64(alloc, &out, _.watch_events as u64)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

