// GraphQL HTTP Batching, Incremental Delivery (multipart/mixed), and SSE Event Stream DTOs
const std = @import("std");
import { GqlErr, appendEscapedJsonString } from "./value.cp";

fn pushGqlU64(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: u64): !void {
    let buf: [32]u8 = [0; 32];
    const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch return GqlErr.OutOfMemory;
    out.appendSlice(alloc, s)?;
}

fn pushGqlI64(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: i64): !void {
    let buf: [32]u8 = [0; 32];
    const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch return GqlErr.OutOfMemory;
    out.appendSlice(alloc, s)?;
}

pub struct MultipartMixedConfig {
    pub boundary: string = "graphql";
    pub chunk_flush: bool = true;
    pub max_chunks: usize = 1024;

    pub static fn init(): MultipartMixedConfig { return MultipartMixedConfig{}; }

    pub fn withBoundary(*_, val: string): *MultipartMixedConfig {
        _.boundary = val;
        return _;
    }

    pub fn getBoundary(): string {
        return _.boundary;
    }

    pub fn withChunkFlush(*_, val: bool): *MultipartMixedConfig {
        _.chunk_flush = val;
        return _;
    }

    pub fn getChunkFlush(): bool {
        return _.chunk_flush;
    }

    pub fn withMaxChunks(*_, val: usize): *MultipartMixedConfig {
        _.max_chunks = val;
        return _;
    }

    pub fn getMaxChunks(): usize {
        return _.max_chunks;
    }

    pub fn reset(*_) {
        _.boundary = "graphql";
        _.chunk_flush = true;
        _.max_chunks = 1024;
    }

    pub fn eql(other: MultipartMixedConfig): bool {
        if (!std.mem.eql(u8, _.boundary, other.boundary)) { return false; }
        if (_.chunk_flush != other.chunk_flush) { return false; }
        if (_.max_chunks != other.max_chunks) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"boundary\":")?;
        appendEscapedJsonString(alloc, &out, _.boundary)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"chunk_flush\":")?;
        out.appendSlice(alloc, if (_.chunk_flush) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_chunks\":")?;
        pushGqlU64(alloc, &out, _.max_chunks as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct MultipartChunkMeta {
    pub index: usize = 0;
    pub has_next: bool = false;
    pub byte_len: usize = 0;
    pub is_initial: bool = false;

    pub static fn init(): MultipartChunkMeta { return MultipartChunkMeta{}; }

    pub fn withIndex(*_, val: usize): *MultipartChunkMeta {
        _.index = val;
        return _;
    }

    pub fn getIndex(): usize {
        return _.index;
    }

    pub fn withHasNext(*_, val: bool): *MultipartChunkMeta {
        _.has_next = val;
        return _;
    }

    pub fn getHasNext(): bool {
        return _.has_next;
    }

    pub fn withByteLen(*_, val: usize): *MultipartChunkMeta {
        _.byte_len = val;
        return _;
    }

    pub fn getByteLen(): usize {
        return _.byte_len;
    }

    pub fn withIsInitial(*_, val: bool): *MultipartChunkMeta {
        _.is_initial = val;
        return _;
    }

    pub fn getIsInitial(): bool {
        return _.is_initial;
    }

    pub fn reset(*_) {
        _.index = 0;
        _.has_next = false;
        _.byte_len = 0;
        _.is_initial = false;
    }

    pub fn eql(other: MultipartChunkMeta): bool {
        if (_.index != other.index) { return false; }
        if (_.has_next != other.has_next) { return false; }
        if (_.byte_len != other.byte_len) { return false; }
        if (_.is_initial != other.is_initial) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"index\":")?;
        pushGqlU64(alloc, &out, _.index as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"has_next\":")?;
        out.appendSlice(alloc, if (_.has_next) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"byte_len\":")?;
        pushGqlU64(alloc, &out, _.byte_len as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"is_initial\":")?;
        out.appendSlice(alloc, if (_.is_initial) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct SseEventEnvelope {
    pub event_name: string = "next";
    pub data_len: usize = 0;
    pub retry_ms: u64 = 3000;
    pub is_complete: bool = false;

    pub static fn init(): SseEventEnvelope { return SseEventEnvelope{}; }

    pub fn withEventName(*_, val: string): *SseEventEnvelope {
        _.event_name = val;
        return _;
    }

    pub fn getEventName(): string {
        return _.event_name;
    }

    pub fn withDataLen(*_, val: usize): *SseEventEnvelope {
        _.data_len = val;
        return _;
    }

    pub fn getDataLen(): usize {
        return _.data_len;
    }

    pub fn withRetryMs(*_, val: u64): *SseEventEnvelope {
        _.retry_ms = val;
        return _;
    }

    pub fn getRetryMs(): u64 {
        return _.retry_ms;
    }

    pub fn withIsComplete(*_, val: bool): *SseEventEnvelope {
        _.is_complete = val;
        return _;
    }

    pub fn getIsComplete(): bool {
        return _.is_complete;
    }

    pub fn reset(*_) {
        _.event_name = "next";
        _.data_len = 0;
        _.retry_ms = 3000;
        _.is_complete = false;
    }

    pub fn eql(other: SseEventEnvelope): bool {
        if (!std.mem.eql(u8, _.event_name, other.event_name)) { return false; }
        if (_.data_len != other.data_len) { return false; }
        if (_.retry_ms != other.retry_ms) { return false; }
        if (_.is_complete != other.is_complete) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"event_name\":")?;
        appendEscapedJsonString(alloc, &out, _.event_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"data_len\":")?;
        pushGqlU64(alloc, &out, _.data_len as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"retry_ms\":")?;
        pushGqlU64(alloc, &out, _.retry_ms as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"is_complete\":")?;
        out.appendSlice(alloc, if (_.is_complete) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct BatchItemExecution {
    pub index: usize = 0;
    pub operation_name: string = "";
    pub succeeded: bool = true;
    pub error_count: usize = 0;
    pub duration_us: u64 = 0;

    pub static fn init(): BatchItemExecution { return BatchItemExecution{}; }

    pub fn withIndex(*_, val: usize): *BatchItemExecution {
        _.index = val;
        return _;
    }

    pub fn getIndex(): usize {
        return _.index;
    }

    pub fn withOperationName(*_, val: string): *BatchItemExecution {
        _.operation_name = val;
        return _;
    }

    pub fn getOperationName(): string {
        return _.operation_name;
    }

    pub fn withSucceeded(*_, val: bool): *BatchItemExecution {
        _.succeeded = val;
        return _;
    }

    pub fn getSucceeded(): bool {
        return _.succeeded;
    }

    pub fn withErrorCount(*_, val: usize): *BatchItemExecution {
        _.error_count = val;
        return _;
    }

    pub fn getErrorCount(): usize {
        return _.error_count;
    }

    pub fn withDurationUs(*_, val: u64): *BatchItemExecution {
        _.duration_us = val;
        return _;
    }

    pub fn getDurationUs(): u64 {
        return _.duration_us;
    }

    pub fn reset(*_) {
        _.index = 0;
        _.operation_name = "";
        _.succeeded = true;
        _.error_count = 0;
        _.duration_us = 0;
    }

    pub fn eql(other: BatchItemExecution): bool {
        if (_.index != other.index) { return false; }
        if (!std.mem.eql(u8, _.operation_name, other.operation_name)) { return false; }
        if (_.succeeded != other.succeeded) { return false; }
        if (_.error_count != other.error_count) { return false; }
        if (_.duration_us != other.duration_us) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"index\":")?;
        pushGqlU64(alloc, &out, _.index as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"operation_name\":")?;
        appendEscapedJsonString(alloc, &out, _.operation_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"succeeded\":")?;
        out.appendSlice(alloc, if (_.succeeded) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"error_count\":")?;
        pushGqlU64(alloc, &out, _.error_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"duration_us\":")?;
        pushGqlU64(alloc, &out, _.duration_us as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct BatchResponseMeta {
    pub total_items: usize = 0;
    pub ok_items: usize = 0;
    pub err_items: usize = 0;
    pub total_bytes: usize = 0;

    pub static fn init(): BatchResponseMeta { return BatchResponseMeta{}; }

    pub fn withTotalItems(*_, val: usize): *BatchResponseMeta {
        _.total_items = val;
        return _;
    }

    pub fn getTotalItems(): usize {
        return _.total_items;
    }

    pub fn withOkItems(*_, val: usize): *BatchResponseMeta {
        _.ok_items = val;
        return _;
    }

    pub fn getOkItems(): usize {
        return _.ok_items;
    }

    pub fn withErrItems(*_, val: usize): *BatchResponseMeta {
        _.err_items = val;
        return _;
    }

    pub fn getErrItems(): usize {
        return _.err_items;
    }

    pub fn withTotalBytes(*_, val: usize): *BatchResponseMeta {
        _.total_bytes = val;
        return _;
    }

    pub fn getTotalBytes(): usize {
        return _.total_bytes;
    }

    pub fn reset(*_) {
        _.total_items = 0;
        _.ok_items = 0;
        _.err_items = 0;
        _.total_bytes = 0;
    }

    pub fn eql(other: BatchResponseMeta): bool {
        if (_.total_items != other.total_items) { return false; }
        if (_.ok_items != other.ok_items) { return false; }
        if (_.err_items != other.err_items) { return false; }
        if (_.total_bytes != other.total_bytes) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"total_items\":")?;
        pushGqlU64(alloc, &out, _.total_items as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"ok_items\":")?;
        pushGqlU64(alloc, &out, _.ok_items as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"err_items\":")?;
        pushGqlU64(alloc, &out, _.err_items as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"total_bytes\":")?;
        pushGqlU64(alloc, &out, _.total_bytes as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct IncrementalPatchEntry {
    pub label: string = "";
    pub path: string = "";
    pub is_stream: bool = false;
    pub data_bytes: usize = 0;

    pub static fn init(): IncrementalPatchEntry { return IncrementalPatchEntry{}; }

    pub fn withLabel(*_, val: string): *IncrementalPatchEntry {
        _.label = val;
        return _;
    }

    pub fn getLabel(): string {
        return _.label;
    }

    pub fn withPath(*_, val: string): *IncrementalPatchEntry {
        _.path = val;
        return _;
    }

    pub fn getPath(): string {
        return _.path;
    }

    pub fn withIsStream(*_, val: bool): *IncrementalPatchEntry {
        _.is_stream = val;
        return _;
    }

    pub fn getIsStream(): bool {
        return _.is_stream;
    }

    pub fn withDataBytes(*_, val: usize): *IncrementalPatchEntry {
        _.data_bytes = val;
        return _;
    }

    pub fn getDataBytes(): usize {
        return _.data_bytes;
    }

    pub fn reset(*_) {
        _.label = "";
        _.path = "";
        _.is_stream = false;
        _.data_bytes = 0;
    }

    pub fn eql(other: IncrementalPatchEntry): bool {
        if (!std.mem.eql(u8, _.label, other.label)) { return false; }
        if (!std.mem.eql(u8, _.path, other.path)) { return false; }
        if (_.is_stream != other.is_stream) { return false; }
        if (_.data_bytes != other.data_bytes) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"label\":")?;
        appendEscapedJsonString(alloc, &out, _.label)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"path\":")?;
        appendEscapedJsonString(alloc, &out, _.path)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"is_stream\":")?;
        out.appendSlice(alloc, if (_.is_stream) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"data_bytes\":")?;
        pushGqlU64(alloc, &out, _.data_bytes as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct StreamDeliveryCursor {
    pub stream_id: u64 = 0;
    pub next_index: usize = 0;
    pub total_emitted: u64 = 0;
    pub closed: bool = false;

    pub static fn init(): StreamDeliveryCursor { return StreamDeliveryCursor{}; }

    pub fn withStreamId(*_, val: u64): *StreamDeliveryCursor {
        _.stream_id = val;
        return _;
    }

    pub fn getStreamId(): u64 {
        return _.stream_id;
    }

    pub fn withNextIndex(*_, val: usize): *StreamDeliveryCursor {
        _.next_index = val;
        return _;
    }

    pub fn getNextIndex(): usize {
        return _.next_index;
    }

    pub fn withTotalEmitted(*_, val: u64): *StreamDeliveryCursor {
        _.total_emitted = val;
        return _;
    }

    pub fn getTotalEmitted(): u64 {
        return _.total_emitted;
    }

    pub fn withClosed(*_, val: bool): *StreamDeliveryCursor {
        _.closed = val;
        return _;
    }

    pub fn getClosed(): bool {
        return _.closed;
    }

    pub fn reset(*_) {
        _.stream_id = 0;
        _.next_index = 0;
        _.total_emitted = 0;
        _.closed = false;
    }

    pub fn eql(other: StreamDeliveryCursor): bool {
        if (_.stream_id != other.stream_id) { return false; }
        if (_.next_index != other.next_index) { return false; }
        if (_.total_emitted != other.total_emitted) { return false; }
        if (_.closed != other.closed) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"stream_id\":")?;
        pushGqlU64(alloc, &out, _.stream_id as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"next_index\":")?;
        pushGqlU64(alloc, &out, _.next_index as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"total_emitted\":")?;
        pushGqlU64(alloc, &out, _.total_emitted as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"closed\":")?;
        out.appendSlice(alloc, if (_.closed) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct HttpKeepAliveMeta {
    pub enabled: bool = true;
    pub timeout_secs: u64 = 60;
    pub max_requests: usize = 1000;

    pub static fn init(): HttpKeepAliveMeta { return HttpKeepAliveMeta{}; }

    pub fn withEnabled(*_, val: bool): *HttpKeepAliveMeta {
        _.enabled = val;
        return _;
    }

    pub fn getEnabled(): bool {
        return _.enabled;
    }

    pub fn withTimeoutSecs(*_, val: u64): *HttpKeepAliveMeta {
        _.timeout_secs = val;
        return _;
    }

    pub fn getTimeoutSecs(): u64 {
        return _.timeout_secs;
    }

    pub fn withMaxRequests(*_, val: usize): *HttpKeepAliveMeta {
        _.max_requests = val;
        return _;
    }

    pub fn getMaxRequests(): usize {
        return _.max_requests;
    }

    pub fn reset(*_) {
        _.enabled = true;
        _.timeout_secs = 60;
        _.max_requests = 1000;
    }

    pub fn eql(other: HttpKeepAliveMeta): bool {
        if (_.enabled != other.enabled) { return false; }
        if (_.timeout_secs != other.timeout_secs) { return false; }
        if (_.max_requests != other.max_requests) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"enabled\":")?;
        out.appendSlice(alloc, if (_.enabled) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"timeout_secs\":")?;
        pushGqlU64(alloc, &out, _.timeout_secs as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_requests\":")?;
        pushGqlU64(alloc, &out, _.max_requests as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct GraphqlResponseEnvelope {
    pub has_data: bool = true;
    pub has_errors: bool = false;
    pub has_extensions: bool = false;
    pub byte_len: usize = 0;

    pub static fn init(): GraphqlResponseEnvelope { return GraphqlResponseEnvelope{}; }

    pub fn withHasData(*_, val: bool): *GraphqlResponseEnvelope {
        _.has_data = val;
        return _;
    }

    pub fn getHasData(): bool {
        return _.has_data;
    }

    pub fn withHasErrors(*_, val: bool): *GraphqlResponseEnvelope {
        _.has_errors = val;
        return _;
    }

    pub fn getHasErrors(): bool {
        return _.has_errors;
    }

    pub fn withHasExtensions(*_, val: bool): *GraphqlResponseEnvelope {
        _.has_extensions = val;
        return _;
    }

    pub fn getHasExtensions(): bool {
        return _.has_extensions;
    }

    pub fn withByteLen(*_, val: usize): *GraphqlResponseEnvelope {
        _.byte_len = val;
        return _;
    }

    pub fn getByteLen(): usize {
        return _.byte_len;
    }

    pub fn reset(*_) {
        _.has_data = true;
        _.has_errors = false;
        _.has_extensions = false;
        _.byte_len = 0;
    }

    pub fn eql(other: GraphqlResponseEnvelope): bool {
        if (_.has_data != other.has_data) { return false; }
        if (_.has_errors != other.has_errors) { return false; }
        if (_.has_extensions != other.has_extensions) { return false; }
        if (_.byte_len != other.byte_len) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"has_data\":")?;
        out.appendSlice(alloc, if (_.has_data) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"has_errors\":")?;
        out.appendSlice(alloc, if (_.has_errors) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"has_extensions\":")?;
        out.appendSlice(alloc, if (_.has_extensions) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"byte_len\":")?;
        pushGqlU64(alloc, &out, _.byte_len as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct TransportProtocolStats {
    pub http_post_reqs: u64 = 0;
    pub http_get_reqs: u64 = 0;
    pub ws_sessions: u64 = 0;
    pub sse_streams: u64 = 0;

    pub static fn init(): TransportProtocolStats { return TransportProtocolStats{}; }

    pub fn withHttpPostReqs(*_, val: u64): *TransportProtocolStats {
        _.http_post_reqs = val;
        return _;
    }

    pub fn getHttpPostReqs(): u64 {
        return _.http_post_reqs;
    }

    pub fn withHttpGetReqs(*_, val: u64): *TransportProtocolStats {
        _.http_get_reqs = val;
        return _;
    }

    pub fn getHttpGetReqs(): u64 {
        return _.http_get_reqs;
    }

    pub fn withWsSessions(*_, val: u64): *TransportProtocolStats {
        _.ws_sessions = val;
        return _;
    }

    pub fn getWsSessions(): u64 {
        return _.ws_sessions;
    }

    pub fn withSseStreams(*_, val: u64): *TransportProtocolStats {
        _.sse_streams = val;
        return _;
    }

    pub fn getSseStreams(): u64 {
        return _.sse_streams;
    }

    pub fn reset(*_) {
        _.http_post_reqs = 0;
        _.http_get_reqs = 0;
        _.ws_sessions = 0;
        _.sse_streams = 0;
    }

    pub fn eql(other: TransportProtocolStats): bool {
        if (_.http_post_reqs != other.http_post_reqs) { return false; }
        if (_.http_get_reqs != other.http_get_reqs) { return false; }
        if (_.ws_sessions != other.ws_sessions) { return false; }
        if (_.sse_streams != other.sse_streams) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"http_post_reqs\":")?;
        pushGqlU64(alloc, &out, _.http_post_reqs as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"http_get_reqs\":")?;
        pushGqlU64(alloc, &out, _.http_get_reqs as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"ws_sessions\":")?;
        pushGqlU64(alloc, &out, _.ws_sessions as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"sse_streams\":")?;
        pushGqlU64(alloc, &out, _.sse_streams as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct MultipartUploadPart {
    pub field_name: string = "";
    pub filename: string = "";
    pub content_type: string = "application/octet-stream";
    pub size: usize = 0;

    pub static fn init(): MultipartUploadPart { return MultipartUploadPart{}; }

    pub fn withFieldName(*_, val: string): *MultipartUploadPart {
        _.field_name = val;
        return _;
    }

    pub fn getFieldName(): string {
        return _.field_name;
    }

    pub fn withFilename(*_, val: string): *MultipartUploadPart {
        _.filename = val;
        return _;
    }

    pub fn getFilename(): string {
        return _.filename;
    }

    pub fn withContentType(*_, val: string): *MultipartUploadPart {
        _.content_type = val;
        return _;
    }

    pub fn getContentType(): string {
        return _.content_type;
    }

    pub fn withSize(*_, val: usize): *MultipartUploadPart {
        _.size = val;
        return _;
    }

    pub fn getSize(): usize {
        return _.size;
    }

    pub fn reset(*_) {
        _.field_name = "";
        _.filename = "";
        _.content_type = "application/octet-stream";
        _.size = 0;
    }

    pub fn eql(other: MultipartUploadPart): bool {
        if (!std.mem.eql(u8, _.field_name, other.field_name)) { return false; }
        if (!std.mem.eql(u8, _.filename, other.filename)) { return false; }
        if (!std.mem.eql(u8, _.content_type, other.content_type)) { return false; }
        if (_.size != other.size) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"field_name\":")?;
        appendEscapedJsonString(alloc, &out, _.field_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"filename\":")?;
        appendEscapedJsonString(alloc, &out, _.filename)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"content_type\":")?;
        appendEscapedJsonString(alloc, &out, _.content_type)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"size\":")?;
        pushGqlU64(alloc, &out, _.size as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct GraphqlOverHttpStatus {
    pub http_code: u16 = 200;
    pub is_request_error: bool = false;
    pub is_execution_error: bool = false;

    pub static fn init(): GraphqlOverHttpStatus { return GraphqlOverHttpStatus{}; }

    pub fn withHttpCode(*_, val: u16): *GraphqlOverHttpStatus {
        _.http_code = val;
        return _;
    }

    pub fn getHttpCode(): u16 {
        return _.http_code;
    }

    pub fn withIsRequestError(*_, val: bool): *GraphqlOverHttpStatus {
        _.is_request_error = val;
        return _;
    }

    pub fn getIsRequestError(): bool {
        return _.is_request_error;
    }

    pub fn withIsExecutionError(*_, val: bool): *GraphqlOverHttpStatus {
        _.is_execution_error = val;
        return _;
    }

    pub fn getIsExecutionError(): bool {
        return _.is_execution_error;
    }

    pub fn reset(*_) {
        _.http_code = 200;
        _.is_request_error = false;
        _.is_execution_error = false;
    }

    pub fn eql(other: GraphqlOverHttpStatus): bool {
        if (_.http_code != other.http_code) { return false; }
        if (_.is_request_error != other.is_request_error) { return false; }
        if (_.is_execution_error != other.is_execution_error) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"http_code\":")?;
        pushGqlU64(alloc, &out, _.http_code as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"is_request_error\":")?;
        out.appendSlice(alloc, if (_.is_request_error) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"is_execution_error\":")?;
        out.appendSlice(alloc, if (_.is_execution_error) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct PersistedQueryHitStats {
    pub apq_requests: u64 = 0;
    pub apq_hits: u64 = 0;
    pub apq_misses: u64 = 0;
    pub apq_registrations: u64 = 0;

    pub static fn init(): PersistedQueryHitStats { return PersistedQueryHitStats{}; }

    pub fn withApqRequests(*_, val: u64): *PersistedQueryHitStats {
        _.apq_requests = val;
        return _;
    }

    pub fn getApqRequests(): u64 {
        return _.apq_requests;
    }

    pub fn withApqHits(*_, val: u64): *PersistedQueryHitStats {
        _.apq_hits = val;
        return _;
    }

    pub fn getApqHits(): u64 {
        return _.apq_hits;
    }

    pub fn withApqMisses(*_, val: u64): *PersistedQueryHitStats {
        _.apq_misses = val;
        return _;
    }

    pub fn getApqMisses(): u64 {
        return _.apq_misses;
    }

    pub fn withApqRegistrations(*_, val: u64): *PersistedQueryHitStats {
        _.apq_registrations = val;
        return _;
    }

    pub fn getApqRegistrations(): u64 {
        return _.apq_registrations;
    }

    pub fn reset(*_) {
        _.apq_requests = 0;
        _.apq_hits = 0;
        _.apq_misses = 0;
        _.apq_registrations = 0;
    }

    pub fn eql(other: PersistedQueryHitStats): bool {
        if (_.apq_requests != other.apq_requests) { return false; }
        if (_.apq_hits != other.apq_hits) { return false; }
        if (_.apq_misses != other.apq_misses) { return false; }
        if (_.apq_registrations != other.apq_registrations) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"apq_requests\":")?;
        pushGqlU64(alloc, &out, _.apq_requests as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"apq_hits\":")?;
        pushGqlU64(alloc, &out, _.apq_hits as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"apq_misses\":")?;
        pushGqlU64(alloc, &out, _.apq_misses as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"apq_registrations\":")?;
        pushGqlU64(alloc, &out, _.apq_registrations as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct SchemaReloadEvent {
    pub old_version: u64 = 0;
    pub new_version: u64 = 1;
    pub types_changed: usize = 0;
    pub timestamp_ms: u64 = 0;

    pub static fn init(): SchemaReloadEvent { return SchemaReloadEvent{}; }

    pub fn withOldVersion(*_, val: u64): *SchemaReloadEvent {
        _.old_version = val;
        return _;
    }

    pub fn getOldVersion(): u64 {
        return _.old_version;
    }

    pub fn withNewVersion(*_, val: u64): *SchemaReloadEvent {
        _.new_version = val;
        return _;
    }

    pub fn getNewVersion(): u64 {
        return _.new_version;
    }

    pub fn withTypesChanged(*_, val: usize): *SchemaReloadEvent {
        _.types_changed = val;
        return _;
    }

    pub fn getTypesChanged(): usize {
        return _.types_changed;
    }

    pub fn withTimestampMs(*_, val: u64): *SchemaReloadEvent {
        _.timestamp_ms = val;
        return _;
    }

    pub fn getTimestampMs(): u64 {
        return _.timestamp_ms;
    }

    pub fn reset(*_) {
        _.old_version = 0;
        _.new_version = 1;
        _.types_changed = 0;
        _.timestamp_ms = 0;
    }

    pub fn eql(other: SchemaReloadEvent): bool {
        if (_.old_version != other.old_version) { return false; }
        if (_.new_version != other.new_version) { return false; }
        if (_.types_changed != other.types_changed) { return false; }
        if (_.timestamp_ms != other.timestamp_ms) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"old_version\":")?;
        pushGqlU64(alloc, &out, _.old_version as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"new_version\":")?;
        pushGqlU64(alloc, &out, _.new_version as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"types_changed\":")?;
        pushGqlU64(alloc, &out, _.types_changed as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"timestamp_ms\":")?;
        pushGqlU64(alloc, &out, _.timestamp_ms as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

