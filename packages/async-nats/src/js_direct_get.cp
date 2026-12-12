// JetStream Direct Get, Multi-Last Batch Retrieval, and Stream Sequence Cursor DTOs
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

pub struct DirectGetBySeqReq {
    pub stream: string = "";
    pub seq: u64 = 1;
    pub include_headers: bool = true;

    pub static fn init(): DirectGetBySeqReq { return DirectGetBySeqReq{}; }

    pub fn setStream(*_, val: string): *DirectGetBySeqReq {
        _.stream = val;
        return _;
    }

    pub fn getStream(): string {
        return _.stream;
    }

    pub fn setSeq(*_, val: u64): *DirectGetBySeqReq {
        _.seq = val;
        return _;
    }

    pub fn getSeq(): u64 {
        return _.seq;
    }

    pub fn setIncludeHeaders(*_, val: bool): *DirectGetBySeqReq {
        _.include_headers = val;
        return _;
    }

    pub fn getIncludeHeaders(): bool {
        return _.include_headers;
    }

    pub fn reset(*_) {
        _.stream = "";
        _.seq = 1;
        _.include_headers = true;
    }

    pub fn eql(other: DirectGetBySeqReq): bool {
        if (!std.mem.eql(u8, _.stream, other.stream)) { return false; }
        if (_.seq != other.seq) { return false; }
        if (_.include_headers != other.include_headers) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"stream\":")?;
        pushJsonStr(alloc, &out, _.stream)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"seq\":")?;
        pushJsonU64(alloc, &out, _.seq as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"include_headers\":")?;
        out.appendSlice(alloc, if (_.include_headers) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct DirectGetLastBySubjectReq {
    pub stream: string = "";
    pub last_by_subj: string = "";
    pub include_headers: bool = true;

    pub static fn init(): DirectGetLastBySubjectReq { return DirectGetLastBySubjectReq{}; }

    pub fn setStream(*_, val: string): *DirectGetLastBySubjectReq {
        _.stream = val;
        return _;
    }

    pub fn getStream(): string {
        return _.stream;
    }

    pub fn setLastBySubj(*_, val: string): *DirectGetLastBySubjectReq {
        _.last_by_subj = val;
        return _;
    }

    pub fn getLastBySubj(): string {
        return _.last_by_subj;
    }

    pub fn setIncludeHeaders(*_, val: bool): *DirectGetLastBySubjectReq {
        _.include_headers = val;
        return _;
    }

    pub fn getIncludeHeaders(): bool {
        return _.include_headers;
    }

    pub fn reset(*_) {
        _.stream = "";
        _.last_by_subj = "";
        _.include_headers = true;
    }

    pub fn eql(other: DirectGetLastBySubjectReq): bool {
        if (!std.mem.eql(u8, _.stream, other.stream)) { return false; }
        if (!std.mem.eql(u8, _.last_by_subj, other.last_by_subj)) { return false; }
        if (_.include_headers != other.include_headers) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"stream\":")?;
        pushJsonStr(alloc, &out, _.stream)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"last_by_subj\":")?;
        pushJsonStr(alloc, &out, _.last_by_subj)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"include_headers\":")?;
        out.appendSlice(alloc, if (_.include_headers) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct DirectGetNextBySubjectReq {
    pub stream: string = "";
    pub next_by_subj: string = "";
    pub start_seq: u64 = 1;

    pub static fn init(): DirectGetNextBySubjectReq { return DirectGetNextBySubjectReq{}; }

    pub fn setStream(*_, val: string): *DirectGetNextBySubjectReq {
        _.stream = val;
        return _;
    }

    pub fn getStream(): string {
        return _.stream;
    }

    pub fn setNextBySubj(*_, val: string): *DirectGetNextBySubjectReq {
        _.next_by_subj = val;
        return _;
    }

    pub fn getNextBySubj(): string {
        return _.next_by_subj;
    }

    pub fn setStartSeq(*_, val: u64): *DirectGetNextBySubjectReq {
        _.start_seq = val;
        return _;
    }

    pub fn getStartSeq(): u64 {
        return _.start_seq;
    }

    pub fn reset(*_) {
        _.stream = "";
        _.next_by_subj = "";
        _.start_seq = 1;
    }

    pub fn eql(other: DirectGetNextBySubjectReq): bool {
        if (!std.mem.eql(u8, _.stream, other.stream)) { return false; }
        if (!std.mem.eql(u8, _.next_by_subj, other.next_by_subj)) { return false; }
        if (_.start_seq != other.start_seq) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"stream\":")?;
        pushJsonStr(alloc, &out, _.stream)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"next_by_subj\":")?;
        pushJsonStr(alloc, &out, _.next_by_subj)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"start_seq\":")?;
        pushJsonU64(alloc, &out, _.start_seq as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct DirectGetStartTimeReq {
    pub stream: string = "";
    pub start_time_rfc3339: string = "";
    pub subject_filter: string = "";

    pub static fn init(): DirectGetStartTimeReq { return DirectGetStartTimeReq{}; }

    pub fn setStream(*_, val: string): *DirectGetStartTimeReq {
        _.stream = val;
        return _;
    }

    pub fn getStream(): string {
        return _.stream;
    }

    pub fn setStartTimeRfc3339(*_, val: string): *DirectGetStartTimeReq {
        _.start_time_rfc3339 = val;
        return _;
    }

    pub fn getStartTimeRfc3339(): string {
        return _.start_time_rfc3339;
    }

    pub fn setSubjectFilter(*_, val: string): *DirectGetStartTimeReq {
        _.subject_filter = val;
        return _;
    }

    pub fn getSubjectFilter(): string {
        return _.subject_filter;
    }

    pub fn reset(*_) {
        _.stream = "";
        _.start_time_rfc3339 = "";
        _.subject_filter = "";
    }

    pub fn eql(other: DirectGetStartTimeReq): bool {
        if (!std.mem.eql(u8, _.stream, other.stream)) { return false; }
        if (!std.mem.eql(u8, _.start_time_rfc3339, other.start_time_rfc3339)) { return false; }
        if (!std.mem.eql(u8, _.subject_filter, other.subject_filter)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"stream\":")?;
        pushJsonStr(alloc, &out, _.stream)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"start_time_rfc3339\":")?;
        pushJsonStr(alloc, &out, _.start_time_rfc3339)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"subject_filter\":")?;
        pushJsonStr(alloc, &out, _.subject_filter)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct DirectGetResponseMeta {
    pub stream: string = "";
    pub subject: string = "";
    pub sequence: u64 = 0;
    pub timestamp_rfc3339: string = "";
    pub payload_len: usize = 0;
    pub last_seq: u64 = 0;

    pub static fn init(): DirectGetResponseMeta { return DirectGetResponseMeta{}; }

    pub fn setStream(*_, val: string): *DirectGetResponseMeta {
        _.stream = val;
        return _;
    }

    pub fn getStream(): string {
        return _.stream;
    }

    pub fn setSubject(*_, val: string): *DirectGetResponseMeta {
        _.subject = val;
        return _;
    }

    pub fn getSubject(): string {
        return _.subject;
    }

    pub fn setSequence(*_, val: u64): *DirectGetResponseMeta {
        _.sequence = val;
        return _;
    }

    pub fn getSequence(): u64 {
        return _.sequence;
    }

    pub fn setTimestampRfc3339(*_, val: string): *DirectGetResponseMeta {
        _.timestamp_rfc3339 = val;
        return _;
    }

    pub fn getTimestampRfc3339(): string {
        return _.timestamp_rfc3339;
    }

    pub fn setPayloadLen(*_, val: usize): *DirectGetResponseMeta {
        _.payload_len = val;
        return _;
    }

    pub fn getPayloadLen(): usize {
        return _.payload_len;
    }

    pub fn setLastSeq(*_, val: u64): *DirectGetResponseMeta {
        _.last_seq = val;
        return _;
    }

    pub fn getLastSeq(): u64 {
        return _.last_seq;
    }

    pub fn reset(*_) {
        _.stream = "";
        _.subject = "";
        _.sequence = 0;
        _.timestamp_rfc3339 = "";
        _.payload_len = 0;
        _.last_seq = 0;
    }

    pub fn eql(other: DirectGetResponseMeta): bool {
        if (!std.mem.eql(u8, _.stream, other.stream)) { return false; }
        if (!std.mem.eql(u8, _.subject, other.subject)) { return false; }
        if (_.sequence != other.sequence) { return false; }
        if (!std.mem.eql(u8, _.timestamp_rfc3339, other.timestamp_rfc3339)) { return false; }
        if (_.payload_len != other.payload_len) { return false; }
        if (_.last_seq != other.last_seq) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"stream\":")?;
        pushJsonStr(alloc, &out, _.stream)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"subject\":")?;
        pushJsonStr(alloc, &out, _.subject)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"sequence\":")?;
        pushJsonU64(alloc, &out, _.sequence as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"timestamp_rfc3339\":")?;
        pushJsonStr(alloc, &out, _.timestamp_rfc3339)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"payload_len\":")?;
        pushJsonU64(alloc, &out, _.payload_len as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"last_seq\":")?;
        pushJsonU64(alloc, &out, _.last_seq as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct StreamCursorState {
    pub stream: string = "";
    pub current_seq: u64 = 0;
    pub end_seq: u64 = 0;
    pub batch_size: usize = 100;
    pub messages_read: u64 = 0;
    pub exhausted: bool = false;

    pub static fn init(): StreamCursorState { return StreamCursorState{}; }

    pub fn setStream(*_, val: string): *StreamCursorState {
        _.stream = val;
        return _;
    }

    pub fn getStream(): string {
        return _.stream;
    }

    pub fn setCurrentSeq(*_, val: u64): *StreamCursorState {
        _.current_seq = val;
        return _;
    }

    pub fn getCurrentSeq(): u64 {
        return _.current_seq;
    }

    pub fn setEndSeq(*_, val: u64): *StreamCursorState {
        _.end_seq = val;
        return _;
    }

    pub fn getEndSeq(): u64 {
        return _.end_seq;
    }

    pub fn setBatchSize(*_, val: usize): *StreamCursorState {
        _.batch_size = val;
        return _;
    }

    pub fn getBatchSize(): usize {
        return _.batch_size;
    }

    pub fn setMessagesRead(*_, val: u64): *StreamCursorState {
        _.messages_read = val;
        return _;
    }

    pub fn getMessagesRead(): u64 {
        return _.messages_read;
    }

    pub fn setExhausted(*_, val: bool): *StreamCursorState {
        _.exhausted = val;
        return _;
    }

    pub fn getExhausted(): bool {
        return _.exhausted;
    }

    pub fn reset(*_) {
        _.stream = "";
        _.current_seq = 0;
        _.end_seq = 0;
        _.batch_size = 100;
        _.messages_read = 0;
        _.exhausted = false;
    }

    pub fn eql(other: StreamCursorState): bool {
        if (!std.mem.eql(u8, _.stream, other.stream)) { return false; }
        if (_.current_seq != other.current_seq) { return false; }
        if (_.end_seq != other.end_seq) { return false; }
        if (_.batch_size != other.batch_size) { return false; }
        if (_.messages_read != other.messages_read) { return false; }
        if (_.exhausted != other.exhausted) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"stream\":")?;
        pushJsonStr(alloc, &out, _.stream)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"current_seq\":")?;
        pushJsonU64(alloc, &out, _.current_seq as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"end_seq\":")?;
        pushJsonU64(alloc, &out, _.end_seq as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"batch_size\":")?;
        pushJsonU64(alloc, &out, _.batch_size as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"messages_read\":")?;
        pushJsonU64(alloc, &out, _.messages_read as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"exhausted\":")?;
        out.appendSlice(alloc, if (_.exhausted) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct SubjectSummaryEntry {
    pub stream: string = "";
    pub subject: string = "";
    pub message_count: u64 = 0;
    pub first_seq: u64 = 0;
    pub last_seq: u64 = 0;
    pub bytes: u64 = 0;

    pub static fn init(): SubjectSummaryEntry { return SubjectSummaryEntry{}; }

    pub fn setStream(*_, val: string): *SubjectSummaryEntry {
        _.stream = val;
        return _;
    }

    pub fn getStream(): string {
        return _.stream;
    }

    pub fn setSubject(*_, val: string): *SubjectSummaryEntry {
        _.subject = val;
        return _;
    }

    pub fn getSubject(): string {
        return _.subject;
    }

    pub fn setMessageCount(*_, val: u64): *SubjectSummaryEntry {
        _.message_count = val;
        return _;
    }

    pub fn getMessageCount(): u64 {
        return _.message_count;
    }

    pub fn setFirstSeq(*_, val: u64): *SubjectSummaryEntry {
        _.first_seq = val;
        return _;
    }

    pub fn getFirstSeq(): u64 {
        return _.first_seq;
    }

    pub fn setLastSeq(*_, val: u64): *SubjectSummaryEntry {
        _.last_seq = val;
        return _;
    }

    pub fn getLastSeq(): u64 {
        return _.last_seq;
    }

    pub fn setBytes(*_, val: u64): *SubjectSummaryEntry {
        _.bytes = val;
        return _;
    }

    pub fn getBytes(): u64 {
        return _.bytes;
    }

    pub fn reset(*_) {
        _.stream = "";
        _.subject = "";
        _.message_count = 0;
        _.first_seq = 0;
        _.last_seq = 0;
        _.bytes = 0;
    }

    pub fn eql(other: SubjectSummaryEntry): bool {
        if (!std.mem.eql(u8, _.stream, other.stream)) { return false; }
        if (!std.mem.eql(u8, _.subject, other.subject)) { return false; }
        if (_.message_count != other.message_count) { return false; }
        if (_.first_seq != other.first_seq) { return false; }
        if (_.last_seq != other.last_seq) { return false; }
        if (_.bytes != other.bytes) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"stream\":")?;
        pushJsonStr(alloc, &out, _.stream)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"subject\":")?;
        pushJsonStr(alloc, &out, _.subject)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"message_count\":")?;
        pushJsonU64(alloc, &out, _.message_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"first_seq\":")?;
        pushJsonU64(alloc, &out, _.first_seq as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"last_seq\":")?;
        pushJsonU64(alloc, &out, _.last_seq as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"bytes\":")?;
        pushJsonU64(alloc, &out, _.bytes as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct StreamRepublishEvent {
    pub stream: string = "";
    pub orig_subject: string = "";
    pub dest_subject: string = "";
    pub sequence: u64 = 0;
    pub size: usize = 0;
    pub headers_only: bool = false;

    pub static fn init(): StreamRepublishEvent { return StreamRepublishEvent{}; }

    pub fn setStream(*_, val: string): *StreamRepublishEvent {
        _.stream = val;
        return _;
    }

    pub fn getStream(): string {
        return _.stream;
    }

    pub fn setOrigSubject(*_, val: string): *StreamRepublishEvent {
        _.orig_subject = val;
        return _;
    }

    pub fn getOrigSubject(): string {
        return _.orig_subject;
    }

    pub fn setDestSubject(*_, val: string): *StreamRepublishEvent {
        _.dest_subject = val;
        return _;
    }

    pub fn getDestSubject(): string {
        return _.dest_subject;
    }

    pub fn setSequence(*_, val: u64): *StreamRepublishEvent {
        _.sequence = val;
        return _;
    }

    pub fn getSequence(): u64 {
        return _.sequence;
    }

    pub fn setSize(*_, val: usize): *StreamRepublishEvent {
        _.size = val;
        return _;
    }

    pub fn getSize(): usize {
        return _.size;
    }

    pub fn setHeadersOnly(*_, val: bool): *StreamRepublishEvent {
        _.headers_only = val;
        return _;
    }

    pub fn getHeadersOnly(): bool {
        return _.headers_only;
    }

    pub fn reset(*_) {
        _.stream = "";
        _.orig_subject = "";
        _.dest_subject = "";
        _.sequence = 0;
        _.size = 0;
        _.headers_only = false;
    }

    pub fn eql(other: StreamRepublishEvent): bool {
        if (!std.mem.eql(u8, _.stream, other.stream)) { return false; }
        if (!std.mem.eql(u8, _.orig_subject, other.orig_subject)) { return false; }
        if (!std.mem.eql(u8, _.dest_subject, other.dest_subject)) { return false; }
        if (_.sequence != other.sequence) { return false; }
        if (_.size != other.size) { return false; }
        if (_.headers_only != other.headers_only) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"stream\":")?;
        pushJsonStr(alloc, &out, _.stream)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"orig_subject\":")?;
        pushJsonStr(alloc, &out, _.orig_subject)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"dest_subject\":")?;
        pushJsonStr(alloc, &out, _.dest_subject)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"sequence\":")?;
        pushJsonU64(alloc, &out, _.sequence as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"size\":")?;
        pushJsonU64(alloc, &out, _.size as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"headers_only\":")?;
        out.appendSlice(alloc, if (_.headers_only) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct StreamMirrorSyncState {
    pub stream: string = "";
    pub source_stream: string = "";
    pub synced_seq: u64 = 0;
    pub lag: u64 = 0;
    pub active_ns: u64 = 0;
    pub error_msg: string = "";

    pub static fn init(): StreamMirrorSyncState { return StreamMirrorSyncState{}; }

    pub fn setStream(*_, val: string): *StreamMirrorSyncState {
        _.stream = val;
        return _;
    }

    pub fn getStream(): string {
        return _.stream;
    }

    pub fn setSourceStream(*_, val: string): *StreamMirrorSyncState {
        _.source_stream = val;
        return _;
    }

    pub fn getSourceStream(): string {
        return _.source_stream;
    }

    pub fn setSyncedSeq(*_, val: u64): *StreamMirrorSyncState {
        _.synced_seq = val;
        return _;
    }

    pub fn getSyncedSeq(): u64 {
        return _.synced_seq;
    }

    pub fn setLag(*_, val: u64): *StreamMirrorSyncState {
        _.lag = val;
        return _;
    }

    pub fn getLag(): u64 {
        return _.lag;
    }

    pub fn setActiveNs(*_, val: u64): *StreamMirrorSyncState {
        _.active_ns = val;
        return _;
    }

    pub fn getActiveNs(): u64 {
        return _.active_ns;
    }

    pub fn setErrorMsg(*_, val: string): *StreamMirrorSyncState {
        _.error_msg = val;
        return _;
    }

    pub fn getErrorMsg(): string {
        return _.error_msg;
    }

    pub fn reset(*_) {
        _.stream = "";
        _.source_stream = "";
        _.synced_seq = 0;
        _.lag = 0;
        _.active_ns = 0;
        _.error_msg = "";
    }

    pub fn eql(other: StreamMirrorSyncState): bool {
        if (!std.mem.eql(u8, _.stream, other.stream)) { return false; }
        if (!std.mem.eql(u8, _.source_stream, other.source_stream)) { return false; }
        if (_.synced_seq != other.synced_seq) { return false; }
        if (_.lag != other.lag) { return false; }
        if (_.active_ns != other.active_ns) { return false; }
        if (!std.mem.eql(u8, _.error_msg, other.error_msg)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"stream\":")?;
        pushJsonStr(alloc, &out, _.stream)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"source_stream\":")?;
        pushJsonStr(alloc, &out, _.source_stream)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"synced_seq\":")?;
        pushJsonU64(alloc, &out, _.synced_seq as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"lag\":")?;
        pushJsonU64(alloc, &out, _.lag as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"active_ns\":")?;
        pushJsonU64(alloc, &out, _.active_ns as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"error_msg\":")?;
        pushJsonStr(alloc, &out, _.error_msg)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct StreamSourceSyncState {
    pub stream: string = "";
    pub source_name: string = "";
    pub filter_subject: string = "";
    pub synced_seq: u64 = 0;
    pub lag: u64 = 0;
    pub active_ns: u64 = 0;

    pub static fn init(): StreamSourceSyncState { return StreamSourceSyncState{}; }

    pub fn setStream(*_, val: string): *StreamSourceSyncState {
        _.stream = val;
        return _;
    }

    pub fn getStream(): string {
        return _.stream;
    }

    pub fn setSourceName(*_, val: string): *StreamSourceSyncState {
        _.source_name = val;
        return _;
    }

    pub fn getSourceName(): string {
        return _.source_name;
    }

    pub fn setFilterSubject(*_, val: string): *StreamSourceSyncState {
        _.filter_subject = val;
        return _;
    }

    pub fn getFilterSubject(): string {
        return _.filter_subject;
    }

    pub fn setSyncedSeq(*_, val: u64): *StreamSourceSyncState {
        _.synced_seq = val;
        return _;
    }

    pub fn getSyncedSeq(): u64 {
        return _.synced_seq;
    }

    pub fn setLag(*_, val: u64): *StreamSourceSyncState {
        _.lag = val;
        return _;
    }

    pub fn getLag(): u64 {
        return _.lag;
    }

    pub fn setActiveNs(*_, val: u64): *StreamSourceSyncState {
        _.active_ns = val;
        return _;
    }

    pub fn getActiveNs(): u64 {
        return _.active_ns;
    }

    pub fn reset(*_) {
        _.stream = "";
        _.source_name = "";
        _.filter_subject = "";
        _.synced_seq = 0;
        _.lag = 0;
        _.active_ns = 0;
    }

    pub fn eql(other: StreamSourceSyncState): bool {
        if (!std.mem.eql(u8, _.stream, other.stream)) { return false; }
        if (!std.mem.eql(u8, _.source_name, other.source_name)) { return false; }
        if (!std.mem.eql(u8, _.filter_subject, other.filter_subject)) { return false; }
        if (_.synced_seq != other.synced_seq) { return false; }
        if (_.lag != other.lag) { return false; }
        if (_.active_ns != other.active_ns) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"stream\":")?;
        pushJsonStr(alloc, &out, _.stream)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"source_name\":")?;
        pushJsonStr(alloc, &out, _.source_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"filter_subject\":")?;
        pushJsonStr(alloc, &out, _.filter_subject)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"synced_seq\":")?;
        pushJsonU64(alloc, &out, _.synced_seq as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"lag\":")?;
        pushJsonU64(alloc, &out, _.lag as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"active_ns\":")?;
        pushJsonU64(alloc, &out, _.active_ns as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

