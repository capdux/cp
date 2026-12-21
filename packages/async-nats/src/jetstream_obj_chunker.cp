// JetStream Object Store Chunked Writer/Reader, SHA-256 Base64URL Digest, and Link Resolution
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

pub struct ObjectChunkHeader {
    pub nuid: string = "";
    pub chunk_idx: usize = 0;
    pub chunk_len: usize = 0;
    pub total_chunks: usize = 0;
    pub is_final: bool = false;

    pub static fn init(): ObjectChunkHeader { return ObjectChunkHeader{}; }

    pub fn setNuid(*_, val: string): *ObjectChunkHeader {
        _.nuid = val;
        return _;
    }

    pub fn getNuid(): string {
        return _.nuid;
    }

    pub fn setChunkIdx(*_, val: usize): *ObjectChunkHeader {
        _.chunk_idx = val;
        return _;
    }

    pub fn getChunkIdx(): usize {
        return _.chunk_idx;
    }

    pub fn setChunkLen(*_, val: usize): *ObjectChunkHeader {
        _.chunk_len = val;
        return _;
    }

    pub fn getChunkLen(): usize {
        return _.chunk_len;
    }

    pub fn setTotalChunks(*_, val: usize): *ObjectChunkHeader {
        _.total_chunks = val;
        return _;
    }

    pub fn getTotalChunks(): usize {
        return _.total_chunks;
    }

    pub fn setIsFinal(*_, val: bool): *ObjectChunkHeader {
        _.is_final = val;
        return _;
    }

    pub fn getIsFinal(): bool {
        return _.is_final;
    }

    pub fn reset(*_) {
        _.nuid = "";
        _.chunk_idx = 0;
        _.chunk_len = 0;
        _.total_chunks = 0;
        _.is_final = false;
    }

    pub fn eql(other: ObjectChunkHeader): bool {
        if (!std.mem.eql(u8, _.nuid, other.nuid)) { return false; }
        if (_.chunk_idx != other.chunk_idx) { return false; }
        if (_.chunk_len != other.chunk_len) { return false; }
        if (_.total_chunks != other.total_chunks) { return false; }
        if (_.is_final != other.is_final) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"nuid\":")?;
        pushJsonStr(alloc, &out, _.nuid)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"chunk_idx\":")?;
        pushJsonU64(alloc, &out, _.chunk_idx as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"chunk_len\":")?;
        pushJsonU64(alloc, &out, _.chunk_len as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"total_chunks\":")?;
        pushJsonU64(alloc, &out, _.total_chunks as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"is_final\":")?;
        out.appendSlice(alloc, if (_.is_final) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ObjectStreamWriterState {
    pub bucket: string = "";
    pub name: string = "";
    pub nuid: string = "";
    pub chunk_size: usize = 131072;
    pub bytes_written: usize = 0;
    pub chunks_written: usize = 0;
    pub committed: bool = false;

    pub static fn init(): ObjectStreamWriterState { return ObjectStreamWriterState{}; }

    pub fn setBucket(*_, val: string): *ObjectStreamWriterState {
        _.bucket = val;
        return _;
    }

    pub fn getBucket(): string {
        return _.bucket;
    }

    pub fn setName(*_, val: string): *ObjectStreamWriterState {
        _.name = val;
        return _;
    }

    pub fn getName(): string {
        return _.name;
    }

    pub fn setNuid(*_, val: string): *ObjectStreamWriterState {
        _.nuid = val;
        return _;
    }

    pub fn getNuid(): string {
        return _.nuid;
    }

    pub fn setChunkSize(*_, val: usize): *ObjectStreamWriterState {
        _.chunk_size = val;
        return _;
    }

    pub fn getChunkSize(): usize {
        return _.chunk_size;
    }

    pub fn setBytesWritten(*_, val: usize): *ObjectStreamWriterState {
        _.bytes_written = val;
        return _;
    }

    pub fn getBytesWritten(): usize {
        return _.bytes_written;
    }

    pub fn setChunksWritten(*_, val: usize): *ObjectStreamWriterState {
        _.chunks_written = val;
        return _;
    }

    pub fn getChunksWritten(): usize {
        return _.chunks_written;
    }

    pub fn setCommitted(*_, val: bool): *ObjectStreamWriterState {
        _.committed = val;
        return _;
    }

    pub fn getCommitted(): bool {
        return _.committed;
    }

    pub fn reset(*_) {
        _.bucket = "";
        _.name = "";
        _.nuid = "";
        _.chunk_size = 131072;
        _.bytes_written = 0;
        _.chunks_written = 0;
        _.committed = false;
    }

    pub fn eql(other: ObjectStreamWriterState): bool {
        if (!std.mem.eql(u8, _.bucket, other.bucket)) { return false; }
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (!std.mem.eql(u8, _.nuid, other.nuid)) { return false; }
        if (_.chunk_size != other.chunk_size) { return false; }
        if (_.bytes_written != other.bytes_written) { return false; }
        if (_.chunks_written != other.chunks_written) { return false; }
        if (_.committed != other.committed) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"bucket\":")?;
        pushJsonStr(alloc, &out, _.bucket)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"name\":")?;
        pushJsonStr(alloc, &out, _.name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"nuid\":")?;
        pushJsonStr(alloc, &out, _.nuid)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"chunk_size\":")?;
        pushJsonU64(alloc, &out, _.chunk_size as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"bytes_written\":")?;
        pushJsonU64(alloc, &out, _.bytes_written as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"chunks_written\":")?;
        pushJsonU64(alloc, &out, _.chunks_written as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"committed\":")?;
        out.appendSlice(alloc, if (_.committed) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ObjectStreamReaderState {
    pub bucket: string = "";
    pub name: string = "";
    pub nuid: string = "";
    pub expected_size: usize = 0;
    pub expected_chunks: usize = 0;
    pub bytes_read: usize = 0;
    pub chunks_read: usize = 0;
    pub digest_verified: bool = false;

    pub static fn init(): ObjectStreamReaderState { return ObjectStreamReaderState{}; }

    pub fn setBucket(*_, val: string): *ObjectStreamReaderState {
        _.bucket = val;
        return _;
    }

    pub fn getBucket(): string {
        return _.bucket;
    }

    pub fn setName(*_, val: string): *ObjectStreamReaderState {
        _.name = val;
        return _;
    }

    pub fn getName(): string {
        return _.name;
    }

    pub fn setNuid(*_, val: string): *ObjectStreamReaderState {
        _.nuid = val;
        return _;
    }

    pub fn getNuid(): string {
        return _.nuid;
    }

    pub fn setExpectedSize(*_, val: usize): *ObjectStreamReaderState {
        _.expected_size = val;
        return _;
    }

    pub fn getExpectedSize(): usize {
        return _.expected_size;
    }

    pub fn setExpectedChunks(*_, val: usize): *ObjectStreamReaderState {
        _.expected_chunks = val;
        return _;
    }

    pub fn getExpectedChunks(): usize {
        return _.expected_chunks;
    }

    pub fn setBytesRead(*_, val: usize): *ObjectStreamReaderState {
        _.bytes_read = val;
        return _;
    }

    pub fn getBytesRead(): usize {
        return _.bytes_read;
    }

    pub fn setChunksRead(*_, val: usize): *ObjectStreamReaderState {
        _.chunks_read = val;
        return _;
    }

    pub fn getChunksRead(): usize {
        return _.chunks_read;
    }

    pub fn setDigestVerified(*_, val: bool): *ObjectStreamReaderState {
        _.digest_verified = val;
        return _;
    }

    pub fn getDigestVerified(): bool {
        return _.digest_verified;
    }

    pub fn reset(*_) {
        _.bucket = "";
        _.name = "";
        _.nuid = "";
        _.expected_size = 0;
        _.expected_chunks = 0;
        _.bytes_read = 0;
        _.chunks_read = 0;
        _.digest_verified = false;
    }

    pub fn eql(other: ObjectStreamReaderState): bool {
        if (!std.mem.eql(u8, _.bucket, other.bucket)) { return false; }
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (!std.mem.eql(u8, _.nuid, other.nuid)) { return false; }
        if (_.expected_size != other.expected_size) { return false; }
        if (_.expected_chunks != other.expected_chunks) { return false; }
        if (_.bytes_read != other.bytes_read) { return false; }
        if (_.chunks_read != other.chunks_read) { return false; }
        if (_.digest_verified != other.digest_verified) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"bucket\":")?;
        pushJsonStr(alloc, &out, _.bucket)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"name\":")?;
        pushJsonStr(alloc, &out, _.name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"nuid\":")?;
        pushJsonStr(alloc, &out, _.nuid)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"expected_size\":")?;
        pushJsonU64(alloc, &out, _.expected_size as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"expected_chunks\":")?;
        pushJsonU64(alloc, &out, _.expected_chunks as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"bytes_read\":")?;
        pushJsonU64(alloc, &out, _.bytes_read as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"chunks_read\":")?;
        pushJsonU64(alloc, &out, _.chunks_read as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"digest_verified\":")?;
        out.appendSlice(alloc, if (_.digest_verified) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ObjectWatcherState {
    pub bucket: string = "";
    pub include_history: bool = false;
    pub ignore_deletes: bool = true;
    pub events_seen: u64 = 0;
    pub stopped: bool = false;

    pub static fn init(): ObjectWatcherState { return ObjectWatcherState{}; }

    pub fn setBucket(*_, val: string): *ObjectWatcherState {
        _.bucket = val;
        return _;
    }

    pub fn getBucket(): string {
        return _.bucket;
    }

    pub fn setIncludeHistory(*_, val: bool): *ObjectWatcherState {
        _.include_history = val;
        return _;
    }

    pub fn getIncludeHistory(): bool {
        return _.include_history;
    }

    pub fn setIgnoreDeletes(*_, val: bool): *ObjectWatcherState {
        _.ignore_deletes = val;
        return _;
    }

    pub fn getIgnoreDeletes(): bool {
        return _.ignore_deletes;
    }

    pub fn setEventsSeen(*_, val: u64): *ObjectWatcherState {
        _.events_seen = val;
        return _;
    }

    pub fn getEventsSeen(): u64 {
        return _.events_seen;
    }

    pub fn setStopped(*_, val: bool): *ObjectWatcherState {
        _.stopped = val;
        return _;
    }

    pub fn getStopped(): bool {
        return _.stopped;
    }

    pub fn reset(*_) {
        _.bucket = "";
        _.include_history = false;
        _.ignore_deletes = true;
        _.events_seen = 0;
        _.stopped = false;
    }

    pub fn eql(other: ObjectWatcherState): bool {
        if (!std.mem.eql(u8, _.bucket, other.bucket)) { return false; }
        if (_.include_history != other.include_history) { return false; }
        if (_.ignore_deletes != other.ignore_deletes) { return false; }
        if (_.events_seen != other.events_seen) { return false; }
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
        out.appendSlice(alloc, "\"include_history\":")?;
        out.appendSlice(alloc, if (_.include_history) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"ignore_deletes\":")?;
        out.appendSlice(alloc, if (_.ignore_deletes) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"events_seen\":")?;
        pushJsonU64(alloc, &out, _.events_seen as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"stopped\":")?;
        out.appendSlice(alloc, if (_.stopped) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ObjectLinkTarget {
    pub source_bucket: string = "";
    pub source_name: string = "";
    pub target_bucket: string = "";
    pub target_name: string = "";
    pub is_bucket_link: bool = false;

    pub static fn init(): ObjectLinkTarget { return ObjectLinkTarget{}; }

    pub fn setSourceBucket(*_, val: string): *ObjectLinkTarget {
        _.source_bucket = val;
        return _;
    }

    pub fn getSourceBucket(): string {
        return _.source_bucket;
    }

    pub fn setSourceName(*_, val: string): *ObjectLinkTarget {
        _.source_name = val;
        return _;
    }

    pub fn getSourceName(): string {
        return _.source_name;
    }

    pub fn setTargetBucket(*_, val: string): *ObjectLinkTarget {
        _.target_bucket = val;
        return _;
    }

    pub fn getTargetBucket(): string {
        return _.target_bucket;
    }

    pub fn setTargetName(*_, val: string): *ObjectLinkTarget {
        _.target_name = val;
        return _;
    }

    pub fn getTargetName(): string {
        return _.target_name;
    }

    pub fn setIsBucketLink(*_, val: bool): *ObjectLinkTarget {
        _.is_bucket_link = val;
        return _;
    }

    pub fn getIsBucketLink(): bool {
        return _.is_bucket_link;
    }

    pub fn reset(*_) {
        _.source_bucket = "";
        _.source_name = "";
        _.target_bucket = "";
        _.target_name = "";
        _.is_bucket_link = false;
    }

    pub fn eql(other: ObjectLinkTarget): bool {
        if (!std.mem.eql(u8, _.source_bucket, other.source_bucket)) { return false; }
        if (!std.mem.eql(u8, _.source_name, other.source_name)) { return false; }
        if (!std.mem.eql(u8, _.target_bucket, other.target_bucket)) { return false; }
        if (!std.mem.eql(u8, _.target_name, other.target_name)) { return false; }
        if (_.is_bucket_link != other.is_bucket_link) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"source_bucket\":")?;
        pushJsonStr(alloc, &out, _.source_bucket)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"source_name\":")?;
        pushJsonStr(alloc, &out, _.source_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"target_bucket\":")?;
        pushJsonStr(alloc, &out, _.target_bucket)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"target_name\":")?;
        pushJsonStr(alloc, &out, _.target_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"is_bucket_link\":")?;
        out.appendSlice(alloc, if (_.is_bucket_link) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ObjectRetentionPolicy {
    pub max_age_ns: u64 = 0;
    pub max_bytes: i64 = -1;
    pub max_object_size: i64 = -1;
    pub allow_overwrite: bool = true;

    pub static fn init(): ObjectRetentionPolicy { return ObjectRetentionPolicy{}; }

    pub fn setMaxAgeNs(*_, val: u64): *ObjectRetentionPolicy {
        _.max_age_ns = val;
        return _;
    }

    pub fn getMaxAgeNs(): u64 {
        return _.max_age_ns;
    }

    pub fn setMaxBytes(*_, val: i64): *ObjectRetentionPolicy {
        _.max_bytes = val;
        return _;
    }

    pub fn getMaxBytes(): i64 {
        return _.max_bytes;
    }

    pub fn setMaxObjectSize(*_, val: i64): *ObjectRetentionPolicy {
        _.max_object_size = val;
        return _;
    }

    pub fn getMaxObjectSize(): i64 {
        return _.max_object_size;
    }

    pub fn setAllowOverwrite(*_, val: bool): *ObjectRetentionPolicy {
        _.allow_overwrite = val;
        return _;
    }

    pub fn getAllowOverwrite(): bool {
        return _.allow_overwrite;
    }

    pub fn reset(*_) {
        _.max_age_ns = 0;
        _.max_bytes = -1;
        _.max_object_size = -1;
        _.allow_overwrite = true;
    }

    pub fn eql(other: ObjectRetentionPolicy): bool {
        if (_.max_age_ns != other.max_age_ns) { return false; }
        if (_.max_bytes != other.max_bytes) { return false; }
        if (_.max_object_size != other.max_object_size) { return false; }
        if (_.allow_overwrite != other.allow_overwrite) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"max_age_ns\":")?;
        pushJsonU64(alloc, &out, _.max_age_ns as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_bytes\":")?;
        pushJsonI64(alloc, &out, _.max_bytes as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_object_size\":")?;
        pushJsonI64(alloc, &out, _.max_object_size as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"allow_overwrite\":")?;
        out.appendSlice(alloc, if (_.allow_overwrite) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ObjectAuditEntry {
    pub bucket: string = "";
    pub object_name: string = "";
    pub action: string = "PUT";
    pub size: usize = 0;
    pub digest: string = "";
    pub timestamp_ns: i64 = 0;

    pub static fn init(): ObjectAuditEntry { return ObjectAuditEntry{}; }

    pub fn setBucket(*_, val: string): *ObjectAuditEntry {
        _.bucket = val;
        return _;
    }

    pub fn getBucket(): string {
        return _.bucket;
    }

    pub fn setObjectName(*_, val: string): *ObjectAuditEntry {
        _.object_name = val;
        return _;
    }

    pub fn getObjectName(): string {
        return _.object_name;
    }

    pub fn setAction(*_, val: string): *ObjectAuditEntry {
        _.action = val;
        return _;
    }

    pub fn getAction(): string {
        return _.action;
    }

    pub fn setSize(*_, val: usize): *ObjectAuditEntry {
        _.size = val;
        return _;
    }

    pub fn getSize(): usize {
        return _.size;
    }

    pub fn setDigest(*_, val: string): *ObjectAuditEntry {
        _.digest = val;
        return _;
    }

    pub fn getDigest(): string {
        return _.digest;
    }

    pub fn setTimestampNs(*_, val: i64): *ObjectAuditEntry {
        _.timestamp_ns = val;
        return _;
    }

    pub fn getTimestampNs(): i64 {
        return _.timestamp_ns;
    }

    pub fn reset(*_) {
        _.bucket = "";
        _.object_name = "";
        _.action = "PUT";
        _.size = 0;
        _.digest = "";
        _.timestamp_ns = 0;
    }

    pub fn eql(other: ObjectAuditEntry): bool {
        if (!std.mem.eql(u8, _.bucket, other.bucket)) { return false; }
        if (!std.mem.eql(u8, _.object_name, other.object_name)) { return false; }
        if (!std.mem.eql(u8, _.action, other.action)) { return false; }
        if (_.size != other.size) { return false; }
        if (!std.mem.eql(u8, _.digest, other.digest)) { return false; }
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
        out.appendSlice(alloc, "\"object_name\":")?;
        pushJsonStr(alloc, &out, _.object_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"action\":")?;
        pushJsonStr(alloc, &out, _.action)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"size\":")?;
        pushJsonU64(alloc, &out, _.size as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"digest\":")?;
        pushJsonStr(alloc, &out, _.digest)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"timestamp_ns\":")?;
        pushJsonI64(alloc, &out, _.timestamp_ns as i64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ObjectIntegrityReport {
    pub bucket: string = "";
    pub objects_checked: usize = 0;
    pub chunks_checked: usize = 0;
    pub corrupt_objects: usize = 0;
    pub missing_chunks: usize = 0;
    pub healthy: bool = true;

    pub static fn init(): ObjectIntegrityReport { return ObjectIntegrityReport{}; }

    pub fn setBucket(*_, val: string): *ObjectIntegrityReport {
        _.bucket = val;
        return _;
    }

    pub fn getBucket(): string {
        return _.bucket;
    }

    pub fn setObjectsChecked(*_, val: usize): *ObjectIntegrityReport {
        _.objects_checked = val;
        return _;
    }

    pub fn getObjectsChecked(): usize {
        return _.objects_checked;
    }

    pub fn setChunksChecked(*_, val: usize): *ObjectIntegrityReport {
        _.chunks_checked = val;
        return _;
    }

    pub fn getChunksChecked(): usize {
        return _.chunks_checked;
    }

    pub fn setCorruptObjects(*_, val: usize): *ObjectIntegrityReport {
        _.corrupt_objects = val;
        return _;
    }

    pub fn getCorruptObjects(): usize {
        return _.corrupt_objects;
    }

    pub fn setMissingChunks(*_, val: usize): *ObjectIntegrityReport {
        _.missing_chunks = val;
        return _;
    }

    pub fn getMissingChunks(): usize {
        return _.missing_chunks;
    }

    pub fn setHealthy(*_, val: bool): *ObjectIntegrityReport {
        _.healthy = val;
        return _;
    }

    pub fn getHealthy(): bool {
        return _.healthy;
    }

    pub fn reset(*_) {
        _.bucket = "";
        _.objects_checked = 0;
        _.chunks_checked = 0;
        _.corrupt_objects = 0;
        _.missing_chunks = 0;
        _.healthy = true;
    }

    pub fn eql(other: ObjectIntegrityReport): bool {
        if (!std.mem.eql(u8, _.bucket, other.bucket)) { return false; }
        if (_.objects_checked != other.objects_checked) { return false; }
        if (_.chunks_checked != other.chunks_checked) { return false; }
        if (_.corrupt_objects != other.corrupt_objects) { return false; }
        if (_.missing_chunks != other.missing_chunks) { return false; }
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
        out.appendSlice(alloc, "\"objects_checked\":")?;
        pushJsonU64(alloc, &out, _.objects_checked as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"chunks_checked\":")?;
        pushJsonU64(alloc, &out, _.chunks_checked as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"corrupt_objects\":")?;
        pushJsonU64(alloc, &out, _.corrupt_objects as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"missing_chunks\":")?;
        pushJsonU64(alloc, &out, _.missing_chunks as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"healthy\":")?;
        out.appendSlice(alloc, if (_.healthy) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

// Format SHA-256 digest as JetStream Object Store standard 'SHA-256=<base64url>' string
pub fn formatObjectDigest(alloc: std.mem.Allocator, sha256_bytes: [32]u8): ![]u8 {
    const b64_len = std.base64.url_safe.Encoder.calcSize(32);
    let out = unsafe { alloc.alloc(u8, 8 + b64_len) }?;
    @memcpy(out[0..8], "SHA-256=");
    * = std.base64.url_safe.Encoder.encode(out[8..], &sha256_bytes);
    return out;
}
