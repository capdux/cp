// Relay Cursor Connections, Base64 Opaque Cursors, PageInfo, and Edge Slicing
const std = @import("std");
import { OwnedBytes } from "cap:col";
import { GqlErr } from "./value.cp";

fn pushGqlU64(out: *OwnedBytes, v: u64): !void {
    let buf: [32]u8 = [0; 32];
    const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch return GqlErr.OutOfMemory;
    out.appendSlice(s)?;
}

fn pushGqlI64(out: *OwnedBytes, v: i64): !void {
    let buf: [32]u8 = [0; 32];
    const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch return GqlErr.OutOfMemory;
    out.appendSlice(s)?;
}

fn appendEscapedJsonOwned(out: *OwnedBytes, s: string): !void {
    out.appendByte('"')?;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        switch (c) {
            '"' => out.appendSlice("\\\"")?,
            '\\' => out.appendSlice("\\\\")?,
            '\n' => out.appendSlice("\\n")?,
            '\r' => out.appendSlice("\\r")?,
            '\t' => out.appendSlice("\\t")?,
            else => out.appendByte(c)?,
        }
        i += 1;
    }
    out.appendByte('"')?;
}

pub struct ConnectionArgsDto {
    pub after: string = "";
    pub before: string = "";
    pub first: usize = 0;
    pub last: usize = 0;
    pub has_after: bool = false;
    pub has_before: bool = false;
    pub has_first: bool = false;
    pub has_last: bool = false;

    pub static fn init(): ConnectionArgsDto { return ConnectionArgsDto{}; }

    pub fn withAfter(*_, val: string): *ConnectionArgsDto {
        _.after = val;
        return _;
    }

    pub fn getAfter(): string {
        return _.after;
    }

    pub fn withBefore(*_, val: string): *ConnectionArgsDto {
        _.before = val;
        return _;
    }

    pub fn getBefore(): string {
        return _.before;
    }

    pub fn withFirst(*_, val: usize): *ConnectionArgsDto {
        _.first = val;
        return _;
    }

    pub fn getFirst(): usize {
        return _.first;
    }

    pub fn withLast(*_, val: usize): *ConnectionArgsDto {
        _.last = val;
        return _;
    }

    pub fn getLast(): usize {
        return _.last;
    }

    pub fn withHasAfter(*_, val: bool): *ConnectionArgsDto {
        _.has_after = val;
        return _;
    }

    pub fn getHasAfter(): bool {
        return _.has_after;
    }

    pub fn withHasBefore(*_, val: bool): *ConnectionArgsDto {
        _.has_before = val;
        return _;
    }

    pub fn getHasBefore(): bool {
        return _.has_before;
    }

    pub fn withHasFirst(*_, val: bool): *ConnectionArgsDto {
        _.has_first = val;
        return _;
    }

    pub fn getHasFirst(): bool {
        return _.has_first;
    }

    pub fn withHasLast(*_, val: bool): *ConnectionArgsDto {
        _.has_last = val;
        return _;
    }

    pub fn getHasLast(): bool {
        return _.has_last;
    }

    pub fn reset(*_) {
        _.after = "";
        _.before = "";
        _.first = 0;
        _.last = 0;
        _.has_after = false;
        _.has_before = false;
        _.has_first = false;
        _.has_last = false;
    }

    pub fn eql(other: ConnectionArgsDto): bool {
        if (!std.mem.eql(u8, _.after, other.after)) { return false; }
        if (!std.mem.eql(u8, _.before, other.before)) { return false; }
        if (_.first != other.first) { return false; }
        if (_.last != other.last) { return false; }
        if (_.has_after != other.has_after) { return false; }
        if (_.has_before != other.has_before) { return false; }
        if (_.has_first != other.has_first) { return false; }
        if (_.has_last != other.has_last) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"after\":")?;
        appendEscapedJsonOwned(&out, _.after)?;
        out.appendByte(',')?;
        out.appendSlice("\"before\":")?;
        appendEscapedJsonOwned(&out, _.before)?;
        out.appendByte(',')?;
        out.appendSlice("\"first\":")?;
        pushGqlU64(&out, _.first as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"last\":")?;
        pushGqlU64(&out, _.last as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"has_after\":")?;
        out.appendSlice(if (_.has_after) "true" else "false")?;
        out.appendByte(',')?;
        out.appendSlice("\"has_before\":")?;
        out.appendSlice(if (_.has_before) "true" else "false")?;
        out.appendByte(',')?;
        out.appendSlice("\"has_first\":")?;
        out.appendSlice(if (_.has_first) "true" else "false")?;
        out.appendByte(',')?;
        out.appendSlice("\"has_last\":")?;
        out.appendSlice(if (_.has_last) "true" else "false")?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct PageInfoDto {
    pub has_previous_page: bool = false;
    pub has_next_page: bool = false;
    pub start_cursor: string = "";
    pub end_cursor: string = "";

    pub static fn init(): PageInfoDto { return PageInfoDto{}; }

    pub fn withHasPreviousPage(*_, val: bool): *PageInfoDto {
        _.has_previous_page = val;
        return _;
    }

    pub fn getHasPreviousPage(): bool {
        return _.has_previous_page;
    }

    pub fn withHasNextPage(*_, val: bool): *PageInfoDto {
        _.has_next_page = val;
        return _;
    }

    pub fn getHasNextPage(): bool {
        return _.has_next_page;
    }

    pub fn withStartCursor(*_, val: string): *PageInfoDto {
        _.start_cursor = val;
        return _;
    }

    pub fn getStartCursor(): string {
        return _.start_cursor;
    }

    pub fn withEndCursor(*_, val: string): *PageInfoDto {
        _.end_cursor = val;
        return _;
    }

    pub fn getEndCursor(): string {
        return _.end_cursor;
    }

    pub fn reset(*_) {
        _.has_previous_page = false;
        _.has_next_page = false;
        _.start_cursor = "";
        _.end_cursor = "";
    }

    pub fn eql(other: PageInfoDto): bool {
        if (_.has_previous_page != other.has_previous_page) { return false; }
        if (_.has_next_page != other.has_next_page) { return false; }
        if (!std.mem.eql(u8, _.start_cursor, other.start_cursor)) { return false; }
        if (!std.mem.eql(u8, _.end_cursor, other.end_cursor)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"has_previous_page\":")?;
        out.appendSlice(if (_.has_previous_page) "true" else "false")?;
        out.appendByte(',')?;
        out.appendSlice("\"has_next_page\":")?;
        out.appendSlice(if (_.has_next_page) "true" else "false")?;
        out.appendByte(',')?;
        out.appendSlice("\"start_cursor\":")?;
        appendEscapedJsonOwned(&out, _.start_cursor)?;
        out.appendByte(',')?;
        out.appendSlice("\"end_cursor\":")?;
        appendEscapedJsonOwned(&out, _.end_cursor)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct EdgeMetaDto {
    pub cursor: string = "";
    pub node_type: string = "";
    pub index: usize = 0;

    pub static fn init(): EdgeMetaDto { return EdgeMetaDto{}; }

    pub fn withCursor(*_, val: string): *EdgeMetaDto {
        _.cursor = val;
        return _;
    }

    pub fn getCursor(): string {
        return _.cursor;
    }

    pub fn withNodeType(*_, val: string): *EdgeMetaDto {
        _.node_type = val;
        return _;
    }

    pub fn getNodeType(): string {
        return _.node_type;
    }

    pub fn withIndex(*_, val: usize): *EdgeMetaDto {
        _.index = val;
        return _;
    }

    pub fn getIndex(): usize {
        return _.index;
    }

    pub fn reset(*_) {
        _.cursor = "";
        _.node_type = "";
        _.index = 0;
    }

    pub fn eql(other: EdgeMetaDto): bool {
        if (!std.mem.eql(u8, _.cursor, other.cursor)) { return false; }
        if (!std.mem.eql(u8, _.node_type, other.node_type)) { return false; }
        if (_.index != other.index) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"cursor\":")?;
        appendEscapedJsonOwned(&out, _.cursor)?;
        out.appendByte(',')?;
        out.appendSlice("\"node_type\":")?;
        appendEscapedJsonOwned(&out, _.node_type)?;
        out.appendByte(',')?;
        out.appendSlice("\"index\":")?;
        pushGqlU64(&out, _.index as u64)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct ConnectionSliceWindow {
    pub total_count: usize = 0;
    pub start_idx: usize = 0;
    pub end_idx: usize = 0;
    pub has_prev: bool = false;
    pub has_next: bool = false;

    pub static fn init(): ConnectionSliceWindow { return ConnectionSliceWindow{}; }

    pub fn withTotalCount(*_, val: usize): *ConnectionSliceWindow {
        _.total_count = val;
        return _;
    }

    pub fn getTotalCount(): usize {
        return _.total_count;
    }

    pub fn withStartIdx(*_, val: usize): *ConnectionSliceWindow {
        _.start_idx = val;
        return _;
    }

    pub fn getStartIdx(): usize {
        return _.start_idx;
    }

    pub fn withEndIdx(*_, val: usize): *ConnectionSliceWindow {
        _.end_idx = val;
        return _;
    }

    pub fn getEndIdx(): usize {
        return _.end_idx;
    }

    pub fn withHasPrev(*_, val: bool): *ConnectionSliceWindow {
        _.has_prev = val;
        return _;
    }

    pub fn getHasPrev(): bool {
        return _.has_prev;
    }

    pub fn withHasNext(*_, val: bool): *ConnectionSliceWindow {
        _.has_next = val;
        return _;
    }

    pub fn getHasNext(): bool {
        return _.has_next;
    }

    pub fn reset(*_) {
        _.total_count = 0;
        _.start_idx = 0;
        _.end_idx = 0;
        _.has_prev = false;
        _.has_next = false;
    }

    pub fn eql(other: ConnectionSliceWindow): bool {
        if (_.total_count != other.total_count) { return false; }
        if (_.start_idx != other.start_idx) { return false; }
        if (_.end_idx != other.end_idx) { return false; }
        if (_.has_prev != other.has_prev) { return false; }
        if (_.has_next != other.has_next) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"total_count\":")?;
        pushGqlU64(&out, _.total_count as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"start_idx\":")?;
        pushGqlU64(&out, _.start_idx as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"end_idx\":")?;
        pushGqlU64(&out, _.end_idx as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"has_prev\":")?;
        out.appendSlice(if (_.has_prev) "true" else "false")?;
        out.appendByte(',')?;
        out.appendSlice("\"has_next\":")?;
        out.appendSlice(if (_.has_next) "true" else "false")?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct CursorCodecConfig {
    pub prefix: string = "cursor:";
    pub base64_encoded: bool = true;
    pub max_cursor_len: usize = 256;

    pub static fn init(): CursorCodecConfig { return CursorCodecConfig{}; }

    pub fn withPrefix(*_, val: string): *CursorCodecConfig {
        _.prefix = val;
        return _;
    }

    pub fn getPrefix(): string {
        return _.prefix;
    }

    pub fn withBase64Encoded(*_, val: bool): *CursorCodecConfig {
        _.base64_encoded = val;
        return _;
    }

    pub fn getBase64Encoded(): bool {
        return _.base64_encoded;
    }

    pub fn withMaxCursorLen(*_, val: usize): *CursorCodecConfig {
        _.max_cursor_len = val;
        return _;
    }

    pub fn getMaxCursorLen(): usize {
        return _.max_cursor_len;
    }

    pub fn reset(*_) {
        _.prefix = "cursor:";
        _.base64_encoded = true;
        _.max_cursor_len = 256;
    }

    pub fn eql(other: CursorCodecConfig): bool {
        if (!std.mem.eql(u8, _.prefix, other.prefix)) { return false; }
        if (_.base64_encoded != other.base64_encoded) { return false; }
        if (_.max_cursor_len != other.max_cursor_len) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"prefix\":")?;
        appendEscapedJsonOwned(&out, _.prefix)?;
        out.appendByte(',')?;
        out.appendSlice("\"base64_encoded\":")?;
        out.appendSlice(if (_.base64_encoded) "true" else "false")?;
        out.appendByte(',')?;
        out.appendSlice("\"max_cursor_len\":")?;
        pushGqlU64(&out, _.max_cursor_len as u64)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct RelayNodeIdMeta {
    pub type_name: string = "";
    pub local_id: string = "";
    pub global_id: string = "";

    pub static fn init(): RelayNodeIdMeta { return RelayNodeIdMeta{}; }

    pub fn withTypeName(*_, val: string): *RelayNodeIdMeta {
        _.type_name = val;
        return _;
    }

    pub fn getTypeName(): string {
        return _.type_name;
    }

    pub fn withLocalId(*_, val: string): *RelayNodeIdMeta {
        _.local_id = val;
        return _;
    }

    pub fn getLocalId(): string {
        return _.local_id;
    }

    pub fn withGlobalId(*_, val: string): *RelayNodeIdMeta {
        _.global_id = val;
        return _;
    }

    pub fn getGlobalId(): string {
        return _.global_id;
    }

    pub fn reset(*_) {
        _.type_name = "";
        _.local_id = "";
        _.global_id = "";
    }

    pub fn eql(other: RelayNodeIdMeta): bool {
        if (!std.mem.eql(u8, _.type_name, other.type_name)) { return false; }
        if (!std.mem.eql(u8, _.local_id, other.local_id)) { return false; }
        if (!std.mem.eql(u8, _.global_id, other.global_id)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"type_name\":")?;
        appendEscapedJsonOwned(&out, _.type_name)?;
        out.appendByte(',')?;
        out.appendSlice("\"local_id\":")?;
        appendEscapedJsonOwned(&out, _.local_id)?;
        out.appendByte(',')?;
        out.appendSlice("\"global_id\":")?;
        appendEscapedJsonOwned(&out, _.global_id)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct PaginationLimits {
    pub default_page_size: usize = 20;
    pub max_page_size: usize = 100;
    pub allow_backward: bool = true;

    pub static fn init(): PaginationLimits { return PaginationLimits{}; }

    pub fn withDefaultPageSize(*_, val: usize): *PaginationLimits {
        _.default_page_size = val;
        return _;
    }

    pub fn getDefaultPageSize(): usize {
        return _.default_page_size;
    }

    pub fn withMaxPageSize(*_, val: usize): *PaginationLimits {
        _.max_page_size = val;
        return _;
    }

    pub fn getMaxPageSize(): usize {
        return _.max_page_size;
    }

    pub fn withAllowBackward(*_, val: bool): *PaginationLimits {
        _.allow_backward = val;
        return _;
    }

    pub fn getAllowBackward(): bool {
        return _.allow_backward;
    }

    pub fn reset(*_) {
        _.default_page_size = 20;
        _.max_page_size = 100;
        _.allow_backward = true;
    }

    pub fn eql(other: PaginationLimits): bool {
        if (_.default_page_size != other.default_page_size) { return false; }
        if (_.max_page_size != other.max_page_size) { return false; }
        if (_.allow_backward != other.allow_backward) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"default_page_size\":")?;
        pushGqlU64(&out, _.default_page_size as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"max_page_size\":")?;
        pushGqlU64(&out, _.max_page_size as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"allow_backward\":")?;
        out.appendSlice(if (_.allow_backward) "true" else "false")?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct ConnectionMetrics {
    pub queries: u64 = 0;
    pub total_edges_returned: u64 = 0;
    pub cursor_errors: u64 = 0;

    pub static fn init(): ConnectionMetrics { return ConnectionMetrics{}; }

    pub fn withQueries(*_, val: u64): *ConnectionMetrics {
        _.queries = val;
        return _;
    }

    pub fn getQueries(): u64 {
        return _.queries;
    }

    pub fn withTotalEdgesReturned(*_, val: u64): *ConnectionMetrics {
        _.total_edges_returned = val;
        return _;
    }

    pub fn getTotalEdgesReturned(): u64 {
        return _.total_edges_returned;
    }

    pub fn withCursorErrors(*_, val: u64): *ConnectionMetrics {
        _.cursor_errors = val;
        return _;
    }

    pub fn getCursorErrors(): u64 {
        return _.cursor_errors;
    }

    pub fn reset(*_) {
        _.queries = 0;
        _.total_edges_returned = 0;
        _.cursor_errors = 0;
    }

    pub fn eql(other: ConnectionMetrics): bool {
        if (_.queries != other.queries) { return false; }
        if (_.total_edges_returned != other.total_edges_returned) { return false; }
        if (_.cursor_errors != other.cursor_errors) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"queries\":")?;
        pushGqlU64(&out, _.queries as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"total_edges_returned\":")?;
        pushGqlU64(&out, _.total_edges_returned as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"cursor_errors\":")?;
        pushGqlU64(&out, _.cursor_errors as u64)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct EmptyAdditionalFields {
    pub reserved: u8 = 0;

    pub static fn init(): EmptyAdditionalFields { return EmptyAdditionalFields{}; }

    pub fn withReserved(*_, val: u8): *EmptyAdditionalFields {
        _.reserved = val;
        return _;
    }

    pub fn getReserved(): u8 {
        return _.reserved;
    }

    pub fn reset(*_) {
        _.reserved = 0;
    }

    pub fn eql(other: EmptyAdditionalFields): bool {
        if (_.reserved != other.reserved) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"reserved\":")?;
        pushGqlU64(&out, _.reserved as u64)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct CursorValidationResult {
    pub valid: bool = true;
    pub decoded_offset: usize = 0;
    pub error_msg: string = "";

    pub static fn init(): CursorValidationResult { return CursorValidationResult{}; }

    pub fn withValid(*_, val: bool): *CursorValidationResult {
        _.valid = val;
        return _;
    }

    pub fn getValid(): bool {
        return _.valid;
    }

    pub fn withDecodedOffset(*_, val: usize): *CursorValidationResult {
        _.decoded_offset = val;
        return _;
    }

    pub fn getDecodedOffset(): usize {
        return _.decoded_offset;
    }

    pub fn withErrorMsg(*_, val: string): *CursorValidationResult {
        _.error_msg = val;
        return _;
    }

    pub fn getErrorMsg(): string {
        return _.error_msg;
    }

    pub fn reset(*_) {
        _.valid = true;
        _.decoded_offset = 0;
        _.error_msg = "";
    }

    pub fn eql(other: CursorValidationResult): bool {
        if (_.valid != other.valid) { return false; }
        if (_.decoded_offset != other.decoded_offset) { return false; }
        if (!std.mem.eql(u8, _.error_msg, other.error_msg)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"valid\":")?;
        out.appendSlice(if (_.valid) "true" else "false")?;
        out.appendByte(',')?;
        out.appendSlice("\"decoded_offset\":")?;
        pushGqlU64(&out, _.decoded_offset as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"error_msg\":")?;
        appendEscapedJsonOwned(&out, _.error_msg)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

