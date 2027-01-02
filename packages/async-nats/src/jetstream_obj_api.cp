// JetStream Object Store Configuration, Metadata, Links, Watch Options, and Chunking DTOs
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

pub struct ObjectStoreConfigDto {
    pub bucket: string = "";
    pub description: string = "";
    pub max_age_ns: u64 = 0;
    pub max_bytes: i64 = -1;
    pub storage_memory: bool = false;
    pub num_replicas: usize = 1;
    pub compression: bool = false;
    pub chunk_size: usize = 131072;
    pub placement_cluster: string = "";

    pub static fn init(): ObjectStoreConfigDto {
        return ObjectStoreConfigDto{};
    }

    pub fn withBucket(*_, val: string): *ObjectStoreConfigDto {
        _.bucket = val;
        return _;
    }

    pub fn withDescription(*_, val: string): *ObjectStoreConfigDto {
        _.description = val;
        return _;
    }

    pub fn withMaxAgeNs(*_, val: u64): *ObjectStoreConfigDto {
        _.max_age_ns = val;
        return _;
    }

    pub fn withMaxBytes(*_, val: i64): *ObjectStoreConfigDto {
        _.max_bytes = val;
        return _;
    }

    pub fn withStorageMemory(*_, val: bool): *ObjectStoreConfigDto {
        _.storage_memory = val;
        return _;
    }

    pub fn withNumReplicas(*_, val: usize): *ObjectStoreConfigDto {
        _.num_replicas = val;
        return _;
    }

    pub fn withCompression(*_, val: bool): *ObjectStoreConfigDto {
        _.compression = val;
        return _;
    }

    pub fn withChunkSize(*_, val: usize): *ObjectStoreConfigDto {
        _.chunk_size = val;
        return _;
    }

    pub fn withPlacementCluster(*_, val: string): *ObjectStoreConfigDto {
        _.placement_cluster = val;
        return _;
    }

    pub fn eql(other: ObjectStoreConfigDto): bool {
        if (!std.mem.eql(u8, _.bucket, other.bucket)) { return false; }
        if (!std.mem.eql(u8, _.description, other.description)) { return false; }
        if (_.max_age_ns != other.max_age_ns) { return false; }
        if (_.max_bytes != other.max_bytes) { return false; }
        if (_.storage_memory != other.storage_memory) { return false; }
        if (_.num_replicas != other.num_replicas) { return false; }
        if (_.compression != other.compression) { return false; }
        if (_.chunk_size != other.chunk_size) { return false; }
        if (!std.mem.eql(u8, _.placement_cluster, other.placement_cluster)) { return false; }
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
        out.appendSlice("\"chunk_size\":")?;
        appendJsonU64(alloc, &out, _.chunk_size as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"placement_cluster\":")?;
        appendJsonStr(alloc, &out, _.placement_cluster)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct ObjectMetaDto {
    pub name: string = "";
    pub description: string = "";
    pub chunk_size: usize = 131072;
    pub content_type: string = "application/octet-stream";

    pub static fn init(): ObjectMetaDto {
        return ObjectMetaDto{};
    }

    pub fn withName(*_, val: string): *ObjectMetaDto {
        _.name = val;
        return _;
    }

    pub fn withDescription(*_, val: string): *ObjectMetaDto {
        _.description = val;
        return _;
    }

    pub fn withChunkSize(*_, val: usize): *ObjectMetaDto {
        _.chunk_size = val;
        return _;
    }

    pub fn withContentType(*_, val: string): *ObjectMetaDto {
        _.content_type = val;
        return _;
    }

    pub fn eql(other: ObjectMetaDto): bool {
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (!std.mem.eql(u8, _.description, other.description)) { return false; }
        if (_.chunk_size != other.chunk_size) { return false; }
        if (!std.mem.eql(u8, _.content_type, other.content_type)) { return false; }
        return true;
    }

    pub fn validate(): !void {
        if (_.name.len == 0) { return NatsErr.InvalidSubject; }
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"name\":")?;
        appendJsonStr(alloc, &out, _.name)?;
        out.appendByte(',')?;
        out.appendSlice("\"description\":")?;
        appendJsonStr(alloc, &out, _.description)?;
        out.appendByte(',')?;
        out.appendSlice("\"chunk_size\":")?;
        appendJsonU64(alloc, &out, _.chunk_size as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"content_type\":")?;
        appendJsonStr(alloc, &out, _.content_type)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct ObjectLinkDto {
    pub name: string = "";
    pub bucket: string = "";

    pub static fn init(): ObjectLinkDto {
        return ObjectLinkDto{};
    }

    pub fn withName(*_, val: string): *ObjectLinkDto {
        _.name = val;
        return _;
    }

    pub fn withBucket(*_, val: string): *ObjectLinkDto {
        _.bucket = val;
        return _;
    }

    pub fn eql(other: ObjectLinkDto): bool {
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (!std.mem.eql(u8, _.bucket, other.bucket)) { return false; }
        return true;
    }

    pub fn validate(): !void {
        if (_.name.len == 0) { return NatsErr.InvalidSubject; }
        if (_.bucket.len == 0) { return NatsErr.InvalidSubject; }
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"name\":")?;
        appendJsonStr(alloc, &out, _.name)?;
        out.appendByte(',')?;
        out.appendSlice("\"bucket\":")?;
        appendJsonStr(alloc, &out, _.bucket)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct ObjectInfoDto {
    pub name: string = "";
    pub bucket: string = "";
    pub nuid: string = "";
    pub size: usize = 0;
    pub chunks: usize = 0;
    pub modified_ns: i64 = 0;
    pub digest: string = "";
    pub deleted: bool = false;
    pub is_link: bool = false;

    pub static fn init(): ObjectInfoDto {
        return ObjectInfoDto{};
    }

    pub fn withName(*_, val: string): *ObjectInfoDto {
        _.name = val;
        return _;
    }

    pub fn withBucket(*_, val: string): *ObjectInfoDto {
        _.bucket = val;
        return _;
    }

    pub fn withNuid(*_, val: string): *ObjectInfoDto {
        _.nuid = val;
        return _;
    }

    pub fn withSize(*_, val: usize): *ObjectInfoDto {
        _.size = val;
        return _;
    }

    pub fn withChunks(*_, val: usize): *ObjectInfoDto {
        _.chunks = val;
        return _;
    }

    pub fn withModifiedNs(*_, val: i64): *ObjectInfoDto {
        _.modified_ns = val;
        return _;
    }

    pub fn withDigest(*_, val: string): *ObjectInfoDto {
        _.digest = val;
        return _;
    }

    pub fn withDeleted(*_, val: bool): *ObjectInfoDto {
        _.deleted = val;
        return _;
    }

    pub fn withIsLink(*_, val: bool): *ObjectInfoDto {
        _.is_link = val;
        return _;
    }

    pub fn eql(other: ObjectInfoDto): bool {
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (!std.mem.eql(u8, _.bucket, other.bucket)) { return false; }
        if (!std.mem.eql(u8, _.nuid, other.nuid)) { return false; }
        if (_.size != other.size) { return false; }
        if (_.chunks != other.chunks) { return false; }
        if (_.modified_ns != other.modified_ns) { return false; }
        if (!std.mem.eql(u8, _.digest, other.digest)) { return false; }
        if (_.deleted != other.deleted) { return false; }
        if (_.is_link != other.is_link) { return false; }
        return true;
    }

    pub fn validate(): !void {
        if (_.name.len == 0) { return NatsErr.InvalidSubject; }
        if (_.bucket.len == 0) { return NatsErr.InvalidSubject; }
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"name\":")?;
        appendJsonStr(alloc, &out, _.name)?;
        out.appendByte(',')?;
        out.appendSlice("\"bucket\":")?;
        appendJsonStr(alloc, &out, _.bucket)?;
        out.appendByte(',')?;
        out.appendSlice("\"nuid\":")?;
        appendJsonStr(alloc, &out, _.nuid)?;
        out.appendByte(',')?;
        out.appendSlice("\"size\":")?;
        appendJsonU64(alloc, &out, _.size as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"chunks\":")?;
        appendJsonU64(alloc, &out, _.chunks as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"modified_ns\":")?;
        appendJsonI64(alloc, &out, _.modified_ns as i64)?;
        out.appendByte(',')?;
        out.appendSlice("\"digest\":")?;
        appendJsonStr(alloc, &out, _.digest)?;
        out.appendByte(',')?;
        out.appendSlice("\"deleted\":")?;
        out.appendSlice(if (_.deleted) "true" else "false")?;
        out.appendByte(',')?;
        out.appendSlice("\"is_link\":")?;
        out.appendSlice(if (_.is_link) "true" else "false")?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct ObjectWatchOptions {
    pub include_history: bool = false;
    pub ignore_deletes: bool = true;
    pub updates_only: bool = false;

    pub static fn init(): ObjectWatchOptions {
        return ObjectWatchOptions{};
    }

    pub fn withIncludeHistory(*_, val: bool): *ObjectWatchOptions {
        _.include_history = val;
        return _;
    }

    pub fn withIgnoreDeletes(*_, val: bool): *ObjectWatchOptions {
        _.ignore_deletes = val;
        return _;
    }

    pub fn withUpdatesOnly(*_, val: bool): *ObjectWatchOptions {
        _.updates_only = val;
        return _;
    }

    pub fn eql(other: ObjectWatchOptions): bool {
        if (_.include_history != other.include_history) { return false; }
        if (_.ignore_deletes != other.ignore_deletes) { return false; }
        if (_.updates_only != other.updates_only) { return false; }
        return true;
    }

    pub fn validate(): !void {
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"include_history\":")?;
        out.appendSlice(if (_.include_history) "true" else "false")?;
        out.appendByte(',')?;
        out.appendSlice("\"ignore_deletes\":")?;
        out.appendSlice(if (_.ignore_deletes) "true" else "false")?;
        out.appendByte(',')?;
        out.appendSlice("\"updates_only\":")?;
        out.appendSlice(if (_.updates_only) "true" else "false")?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct ObjectStoreStatus {
    pub bucket: string = "";
    pub description: string = "";
    pub size: u64 = 0;
    pub sealed: bool = false;
    pub ttl_ns: u64 = 0;
    pub storage_memory: bool = false;
    pub num_replicas: usize = 1;
    pub is_compressed: bool = false;

    pub static fn init(): ObjectStoreStatus {
        return ObjectStoreStatus{};
    }

    pub fn withBucket(*_, val: string): *ObjectStoreStatus {
        _.bucket = val;
        return _;
    }

    pub fn withDescription(*_, val: string): *ObjectStoreStatus {
        _.description = val;
        return _;
    }

    pub fn withSize(*_, val: u64): *ObjectStoreStatus {
        _.size = val;
        return _;
    }

    pub fn withSealed(*_, val: bool): *ObjectStoreStatus {
        _.sealed = val;
        return _;
    }

    pub fn withTtlNs(*_, val: u64): *ObjectStoreStatus {
        _.ttl_ns = val;
        return _;
    }

    pub fn withStorageMemory(*_, val: bool): *ObjectStoreStatus {
        _.storage_memory = val;
        return _;
    }

    pub fn withNumReplicas(*_, val: usize): *ObjectStoreStatus {
        _.num_replicas = val;
        return _;
    }

    pub fn withIsCompressed(*_, val: bool): *ObjectStoreStatus {
        _.is_compressed = val;
        return _;
    }

    pub fn eql(other: ObjectStoreStatus): bool {
        if (!std.mem.eql(u8, _.bucket, other.bucket)) { return false; }
        if (!std.mem.eql(u8, _.description, other.description)) { return false; }
        if (_.size != other.size) { return false; }
        if (_.sealed != other.sealed) { return false; }
        if (_.ttl_ns != other.ttl_ns) { return false; }
        if (_.storage_memory != other.storage_memory) { return false; }
        if (_.num_replicas != other.num_replicas) { return false; }
        if (_.is_compressed != other.is_compressed) { return false; }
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
        out.appendSlice("\"size\":")?;
        appendJsonU64(alloc, &out, _.size as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"sealed\":")?;
        out.appendSlice(if (_.sealed) "true" else "false")?;
        out.appendByte(',')?;
        out.appendSlice("\"ttl_ns\":")?;
        appendJsonU64(alloc, &out, _.ttl_ns as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"storage_memory\":")?;
        out.appendSlice(if (_.storage_memory) "true" else "false")?;
        out.appendByte(',')?;
        out.appendSlice("\"num_replicas\":")?;
        appendJsonU64(alloc, &out, _.num_replicas as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"is_compressed\":")?;
        out.appendSlice(if (_.is_compressed) "true" else "false")?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct ObjectChunkProgress {
    pub object_name: string = "";
    pub chunk_index: usize = 0;
    pub total_chunks: usize = 0;
    pub bytes_transferred: usize = 0;
    pub total_bytes: usize = 0;
    pub completed: bool = false;

    pub static fn init(): ObjectChunkProgress {
        return ObjectChunkProgress{};
    }

    pub fn withObjectName(*_, val: string): *ObjectChunkProgress {
        _.object_name = val;
        return _;
    }

    pub fn withChunkIndex(*_, val: usize): *ObjectChunkProgress {
        _.chunk_index = val;
        return _;
    }

    pub fn withTotalChunks(*_, val: usize): *ObjectChunkProgress {
        _.total_chunks = val;
        return _;
    }

    pub fn withBytesTransferred(*_, val: usize): *ObjectChunkProgress {
        _.bytes_transferred = val;
        return _;
    }

    pub fn withTotalBytes(*_, val: usize): *ObjectChunkProgress {
        _.total_bytes = val;
        return _;
    }

    pub fn withCompleted(*_, val: bool): *ObjectChunkProgress {
        _.completed = val;
        return _;
    }

    pub fn eql(other: ObjectChunkProgress): bool {
        if (!std.mem.eql(u8, _.object_name, other.object_name)) { return false; }
        if (_.chunk_index != other.chunk_index) { return false; }
        if (_.total_chunks != other.total_chunks) { return false; }
        if (_.bytes_transferred != other.bytes_transferred) { return false; }
        if (_.total_bytes != other.total_bytes) { return false; }
        if (_.completed != other.completed) { return false; }
        return true;
    }

    pub fn validate(): !void {
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"object_name\":")?;
        appendJsonStr(alloc, &out, _.object_name)?;
        out.appendByte(',')?;
        out.appendSlice("\"chunk_index\":")?;
        appendJsonU64(alloc, &out, _.chunk_index as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"total_chunks\":")?;
        appendJsonU64(alloc, &out, _.total_chunks as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"bytes_transferred\":")?;
        appendJsonU64(alloc, &out, _.bytes_transferred as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"total_bytes\":")?;
        appendJsonU64(alloc, &out, _.total_bytes as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"completed\":")?;
        out.appendSlice(if (_.completed) "true" else "false")?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

