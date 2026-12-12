// NATS 2.12 Atomic Batch Publish, Direct Batch Get, Scheduled Messages, and Message TTL DTOs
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

pub struct BatchPublishConfigDto {
    pub batch_id: string = "";
    pub stream: string = "";
    pub max_messages: usize = 1000;
    pub expected_last_seq: u64 = 0;
    pub expected_last_msg_id: string = "";
    pub timeout_ms: u64 = 10000;
    pub atomic: bool = true;

    pub static fn init(): BatchPublishConfigDto { return BatchPublishConfigDto{}; }

    pub fn setBatchId(*_, val: string): *BatchPublishConfigDto {
        _.batch_id = val;
        return _;
    }

    pub fn getBatchId(): string {
        return _.batch_id;
    }

    pub fn setStream(*_, val: string): *BatchPublishConfigDto {
        _.stream = val;
        return _;
    }

    pub fn getStream(): string {
        return _.stream;
    }

    pub fn setMaxMessages(*_, val: usize): *BatchPublishConfigDto {
        _.max_messages = val;
        return _;
    }

    pub fn getMaxMessages(): usize {
        return _.max_messages;
    }

    pub fn setExpectedLastSeq(*_, val: u64): *BatchPublishConfigDto {
        _.expected_last_seq = val;
        return _;
    }

    pub fn getExpectedLastSeq(): u64 {
        return _.expected_last_seq;
    }

    pub fn setExpectedLastMsgId(*_, val: string): *BatchPublishConfigDto {
        _.expected_last_msg_id = val;
        return _;
    }

    pub fn getExpectedLastMsgId(): string {
        return _.expected_last_msg_id;
    }

    pub fn setTimeoutMs(*_, val: u64): *BatchPublishConfigDto {
        _.timeout_ms = val;
        return _;
    }

    pub fn getTimeoutMs(): u64 {
        return _.timeout_ms;
    }

    pub fn setAtomic(*_, val: bool): *BatchPublishConfigDto {
        _.atomic = val;
        return _;
    }

    pub fn getAtomic(): bool {
        return _.atomic;
    }

    pub fn reset(*_) {
        _.batch_id = "";
        _.stream = "";
        _.max_messages = 1000;
        _.expected_last_seq = 0;
        _.expected_last_msg_id = "";
        _.timeout_ms = 10000;
        _.atomic = true;
    }

    pub fn eql(other: BatchPublishConfigDto): bool {
        if (!std.mem.eql(u8, _.batch_id, other.batch_id)) { return false; }
        if (!std.mem.eql(u8, _.stream, other.stream)) { return false; }
        if (_.max_messages != other.max_messages) { return false; }
        if (_.expected_last_seq != other.expected_last_seq) { return false; }
        if (!std.mem.eql(u8, _.expected_last_msg_id, other.expected_last_msg_id)) { return false; }
        if (_.timeout_ms != other.timeout_ms) { return false; }
        if (_.atomic != other.atomic) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"batch_id\":")?;
        pushJsonStr(alloc, &out, _.batch_id)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"stream\":")?;
        pushJsonStr(alloc, &out, _.stream)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_messages\":")?;
        pushJsonU64(alloc, &out, _.max_messages as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"expected_last_seq\":")?;
        pushJsonU64(alloc, &out, _.expected_last_seq as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"expected_last_msg_id\":")?;
        pushJsonStr(alloc, &out, _.expected_last_msg_id)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"timeout_ms\":")?;
        pushJsonU64(alloc, &out, _.timeout_ms as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"atomic\":")?;
        out.appendSlice(alloc, if (_.atomic) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct BatchPublishAckDto {
    pub stream: string = "";
    pub batch_id: string = "";
    pub batch_size: usize = 0;
    pub last_seq: u64 = 0;
    pub domain: string = "";
    pub committed: bool = true;

    pub static fn init(): BatchPublishAckDto { return BatchPublishAckDto{}; }

    pub fn setStream(*_, val: string): *BatchPublishAckDto {
        _.stream = val;
        return _;
    }

    pub fn getStream(): string {
        return _.stream;
    }

    pub fn setBatchId(*_, val: string): *BatchPublishAckDto {
        _.batch_id = val;
        return _;
    }

    pub fn getBatchId(): string {
        return _.batch_id;
    }

    pub fn setBatchSize(*_, val: usize): *BatchPublishAckDto {
        _.batch_size = val;
        return _;
    }

    pub fn getBatchSize(): usize {
        return _.batch_size;
    }

    pub fn setLastSeq(*_, val: u64): *BatchPublishAckDto {
        _.last_seq = val;
        return _;
    }

    pub fn getLastSeq(): u64 {
        return _.last_seq;
    }

    pub fn setDomain(*_, val: string): *BatchPublishAckDto {
        _.domain = val;
        return _;
    }

    pub fn getDomain(): string {
        return _.domain;
    }

    pub fn setCommitted(*_, val: bool): *BatchPublishAckDto {
        _.committed = val;
        return _;
    }

    pub fn getCommitted(): bool {
        return _.committed;
    }

    pub fn reset(*_) {
        _.stream = "";
        _.batch_id = "";
        _.batch_size = 0;
        _.last_seq = 0;
        _.domain = "";
        _.committed = true;
    }

    pub fn eql(other: BatchPublishAckDto): bool {
        if (!std.mem.eql(u8, _.stream, other.stream)) { return false; }
        if (!std.mem.eql(u8, _.batch_id, other.batch_id)) { return false; }
        if (_.batch_size != other.batch_size) { return false; }
        if (_.last_seq != other.last_seq) { return false; }
        if (!std.mem.eql(u8, _.domain, other.domain)) { return false; }
        if (_.committed != other.committed) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"stream\":")?;
        pushJsonStr(alloc, &out, _.stream)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"batch_id\":")?;
        pushJsonStr(alloc, &out, _.batch_id)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"batch_size\":")?;
        pushJsonU64(alloc, &out, _.batch_size as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"last_seq\":")?;
        pushJsonU64(alloc, &out, _.last_seq as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"domain\":")?;
        pushJsonStr(alloc, &out, _.domain)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"committed\":")?;
        out.appendSlice(alloc, if (_.committed) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct BatchMessageHeaderDto {
    pub batch_id: string = "";
    pub batch_seq: u64 = 0;
    pub commit: bool = false;
    pub msg_id: string = "";
    pub ttl_secs: u64 = 0;

    pub static fn init(): BatchMessageHeaderDto { return BatchMessageHeaderDto{}; }

    pub fn setBatchId(*_, val: string): *BatchMessageHeaderDto {
        _.batch_id = val;
        return _;
    }

    pub fn getBatchId(): string {
        return _.batch_id;
    }

    pub fn setBatchSeq(*_, val: u64): *BatchMessageHeaderDto {
        _.batch_seq = val;
        return _;
    }

    pub fn getBatchSeq(): u64 {
        return _.batch_seq;
    }

    pub fn setCommit(*_, val: bool): *BatchMessageHeaderDto {
        _.commit = val;
        return _;
    }

    pub fn getCommit(): bool {
        return _.commit;
    }

    pub fn setMsgId(*_, val: string): *BatchMessageHeaderDto {
        _.msg_id = val;
        return _;
    }

    pub fn getMsgId(): string {
        return _.msg_id;
    }

    pub fn setTtlSecs(*_, val: u64): *BatchMessageHeaderDto {
        _.ttl_secs = val;
        return _;
    }

    pub fn getTtlSecs(): u64 {
        return _.ttl_secs;
    }

    pub fn reset(*_) {
        _.batch_id = "";
        _.batch_seq = 0;
        _.commit = false;
        _.msg_id = "";
        _.ttl_secs = 0;
    }

    pub fn eql(other: BatchMessageHeaderDto): bool {
        if (!std.mem.eql(u8, _.batch_id, other.batch_id)) { return false; }
        if (_.batch_seq != other.batch_seq) { return false; }
        if (_.commit != other.commit) { return false; }
        if (!std.mem.eql(u8, _.msg_id, other.msg_id)) { return false; }
        if (_.ttl_secs != other.ttl_secs) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"batch_id\":")?;
        pushJsonStr(alloc, &out, _.batch_id)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"batch_seq\":")?;
        pushJsonU64(alloc, &out, _.batch_seq as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"commit\":")?;
        out.appendSlice(alloc, if (_.commit) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"msg_id\":")?;
        pushJsonStr(alloc, &out, _.msg_id)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"ttl_secs\":")?;
        pushJsonU64(alloc, &out, _.ttl_secs as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct DirectBatchGetRequestDto {
    pub stream: string = "";
    pub subject_filter: string = "";
    pub start_seq: u64 = 1;
    pub batch: usize = 100;
    pub max_bytes: usize = 1048576;
    pub up_to_seq: u64 = 0;
    pub up_to_time_ns: i64 = 0;
    pub multi_last: bool = false;

    pub static fn init(): DirectBatchGetRequestDto { return DirectBatchGetRequestDto{}; }

    pub fn setStream(*_, val: string): *DirectBatchGetRequestDto {
        _.stream = val;
        return _;
    }

    pub fn getStream(): string {
        return _.stream;
    }

    pub fn setSubjectFilter(*_, val: string): *DirectBatchGetRequestDto {
        _.subject_filter = val;
        return _;
    }

    pub fn getSubjectFilter(): string {
        return _.subject_filter;
    }

    pub fn setStartSeq(*_, val: u64): *DirectBatchGetRequestDto {
        _.start_seq = val;
        return _;
    }

    pub fn getStartSeq(): u64 {
        return _.start_seq;
    }

    pub fn setBatch(*_, val: usize): *DirectBatchGetRequestDto {
        _.batch = val;
        return _;
    }

    pub fn getBatch(): usize {
        return _.batch;
    }

    pub fn setMaxBytes(*_, val: usize): *DirectBatchGetRequestDto {
        _.max_bytes = val;
        return _;
    }

    pub fn getMaxBytes(): usize {
        return _.max_bytes;
    }

    pub fn setUpToSeq(*_, val: u64): *DirectBatchGetRequestDto {
        _.up_to_seq = val;
        return _;
    }

    pub fn getUpToSeq(): u64 {
        return _.up_to_seq;
    }

    pub fn setUpToTimeNs(*_, val: i64): *DirectBatchGetRequestDto {
        _.up_to_time_ns = val;
        return _;
    }

    pub fn getUpToTimeNs(): i64 {
        return _.up_to_time_ns;
    }

    pub fn setMultiLast(*_, val: bool): *DirectBatchGetRequestDto {
        _.multi_last = val;
        return _;
    }

    pub fn getMultiLast(): bool {
        return _.multi_last;
    }

    pub fn reset(*_) {
        _.stream = "";
        _.subject_filter = "";
        _.start_seq = 1;
        _.batch = 100;
        _.max_bytes = 1048576;
        _.up_to_seq = 0;
        _.up_to_time_ns = 0;
        _.multi_last = false;
    }

    pub fn eql(other: DirectBatchGetRequestDto): bool {
        if (!std.mem.eql(u8, _.stream, other.stream)) { return false; }
        if (!std.mem.eql(u8, _.subject_filter, other.subject_filter)) { return false; }
        if (_.start_seq != other.start_seq) { return false; }
        if (_.batch != other.batch) { return false; }
        if (_.max_bytes != other.max_bytes) { return false; }
        if (_.up_to_seq != other.up_to_seq) { return false; }
        if (_.up_to_time_ns != other.up_to_time_ns) { return false; }
        if (_.multi_last != other.multi_last) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"stream\":")?;
        pushJsonStr(alloc, &out, _.stream)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"subject_filter\":")?;
        pushJsonStr(alloc, &out, _.subject_filter)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"start_seq\":")?;
        pushJsonU64(alloc, &out, _.start_seq as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"batch\":")?;
        pushJsonU64(alloc, &out, _.batch as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_bytes\":")?;
        pushJsonU64(alloc, &out, _.max_bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"up_to_seq\":")?;
        pushJsonU64(alloc, &out, _.up_to_seq as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"up_to_time_ns\":")?;
        pushJsonI64(alloc, &out, _.up_to_time_ns as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"multi_last\":")?;
        out.appendSlice(alloc, if (_.multi_last) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ScheduledMessageConfigDto {
    pub subject: string = "";
    pub target_subject: string = "";
    pub schedule_expr: string = "";
    pub ttl_secs: u64 = 0;
    pub msg_id: string = "";
    pub enabled: bool = true;

    pub static fn init(): ScheduledMessageConfigDto { return ScheduledMessageConfigDto{}; }

    pub fn setSubject(*_, val: string): *ScheduledMessageConfigDto {
        _.subject = val;
        return _;
    }

    pub fn getSubject(): string {
        return _.subject;
    }

    pub fn setTargetSubject(*_, val: string): *ScheduledMessageConfigDto {
        _.target_subject = val;
        return _;
    }

    pub fn getTargetSubject(): string {
        return _.target_subject;
    }

    pub fn setScheduleExpr(*_, val: string): *ScheduledMessageConfigDto {
        _.schedule_expr = val;
        return _;
    }

    pub fn getScheduleExpr(): string {
        return _.schedule_expr;
    }

    pub fn setTtlSecs(*_, val: u64): *ScheduledMessageConfigDto {
        _.ttl_secs = val;
        return _;
    }

    pub fn getTtlSecs(): u64 {
        return _.ttl_secs;
    }

    pub fn setMsgId(*_, val: string): *ScheduledMessageConfigDto {
        _.msg_id = val;
        return _;
    }

    pub fn getMsgId(): string {
        return _.msg_id;
    }

    pub fn setEnabled(*_, val: bool): *ScheduledMessageConfigDto {
        _.enabled = val;
        return _;
    }

    pub fn getEnabled(): bool {
        return _.enabled;
    }

    pub fn reset(*_) {
        _.subject = "";
        _.target_subject = "";
        _.schedule_expr = "";
        _.ttl_secs = 0;
        _.msg_id = "";
        _.enabled = true;
    }

    pub fn eql(other: ScheduledMessageConfigDto): bool {
        if (!std.mem.eql(u8, _.subject, other.subject)) { return false; }
        if (!std.mem.eql(u8, _.target_subject, other.target_subject)) { return false; }
        if (!std.mem.eql(u8, _.schedule_expr, other.schedule_expr)) { return false; }
        if (_.ttl_secs != other.ttl_secs) { return false; }
        if (!std.mem.eql(u8, _.msg_id, other.msg_id)) { return false; }
        if (_.enabled != other.enabled) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"subject\":")?;
        pushJsonStr(alloc, &out, _.subject)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"target_subject\":")?;
        pushJsonStr(alloc, &out, _.target_subject)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"schedule_expr\":")?;
        pushJsonStr(alloc, &out, _.schedule_expr)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"ttl_secs\":")?;
        pushJsonU64(alloc, &out, _.ttl_secs as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"msg_id\":")?;
        pushJsonStr(alloc, &out, _.msg_id)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"enabled\":")?;
        out.appendSlice(alloc, if (_.enabled) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct MessageTtlPolicyDto {
    pub stream: string = "";
    pub default_ttl_secs: u64 = 0;
    pub max_ttl_secs: u64 = 0;
    pub allow_per_msg_ttl: bool = true;
    pub delete_marker_ttl_secs: u64 = 0;

    pub static fn init(): MessageTtlPolicyDto { return MessageTtlPolicyDto{}; }

    pub fn setStream(*_, val: string): *MessageTtlPolicyDto {
        _.stream = val;
        return _;
    }

    pub fn getStream(): string {
        return _.stream;
    }

    pub fn setDefaultTtlSecs(*_, val: u64): *MessageTtlPolicyDto {
        _.default_ttl_secs = val;
        return _;
    }

    pub fn getDefaultTtlSecs(): u64 {
        return _.default_ttl_secs;
    }

    pub fn setMaxTtlSecs(*_, val: u64): *MessageTtlPolicyDto {
        _.max_ttl_secs = val;
        return _;
    }

    pub fn getMaxTtlSecs(): u64 {
        return _.max_ttl_secs;
    }

    pub fn setAllowPerMsgTtl(*_, val: bool): *MessageTtlPolicyDto {
        _.allow_per_msg_ttl = val;
        return _;
    }

    pub fn getAllowPerMsgTtl(): bool {
        return _.allow_per_msg_ttl;
    }

    pub fn setDeleteMarkerTtlSecs(*_, val: u64): *MessageTtlPolicyDto {
        _.delete_marker_ttl_secs = val;
        return _;
    }

    pub fn getDeleteMarkerTtlSecs(): u64 {
        return _.delete_marker_ttl_secs;
    }

    pub fn reset(*_) {
        _.stream = "";
        _.default_ttl_secs = 0;
        _.max_ttl_secs = 0;
        _.allow_per_msg_ttl = true;
        _.delete_marker_ttl_secs = 0;
    }

    pub fn eql(other: MessageTtlPolicyDto): bool {
        if (!std.mem.eql(u8, _.stream, other.stream)) { return false; }
        if (_.default_ttl_secs != other.default_ttl_secs) { return false; }
        if (_.max_ttl_secs != other.max_ttl_secs) { return false; }
        if (_.allow_per_msg_ttl != other.allow_per_msg_ttl) { return false; }
        if (_.delete_marker_ttl_secs != other.delete_marker_ttl_secs) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"stream\":")?;
        pushJsonStr(alloc, &out, _.stream)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"default_ttl_secs\":")?;
        pushJsonU64(alloc, &out, _.default_ttl_secs as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_ttl_secs\":")?;
        pushJsonU64(alloc, &out, _.max_ttl_secs as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"allow_per_msg_ttl\":")?;
        out.appendSlice(alloc, if (_.allow_per_msg_ttl) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"delete_marker_ttl_secs\":")?;
        pushJsonU64(alloc, &out, _.delete_marker_ttl_secs as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct StreamRollupConfigDto {
    pub stream: string = "";
    pub subject: string = "";
    pub rollup_scope: string = "sub";
    pub allow_rollup: bool = true;
    pub last_rollup_seq: u64 = 0;

    pub static fn init(): StreamRollupConfigDto { return StreamRollupConfigDto{}; }

    pub fn setStream(*_, val: string): *StreamRollupConfigDto {
        _.stream = val;
        return _;
    }

    pub fn getStream(): string {
        return _.stream;
    }

    pub fn setSubject(*_, val: string): *StreamRollupConfigDto {
        _.subject = val;
        return _;
    }

    pub fn getSubject(): string {
        return _.subject;
    }

    pub fn setRollupScope(*_, val: string): *StreamRollupConfigDto {
        _.rollup_scope = val;
        return _;
    }

    pub fn getRollupScope(): string {
        return _.rollup_scope;
    }

    pub fn setAllowRollup(*_, val: bool): *StreamRollupConfigDto {
        _.allow_rollup = val;
        return _;
    }

    pub fn getAllowRollup(): bool {
        return _.allow_rollup;
    }

    pub fn setLastRollupSeq(*_, val: u64): *StreamRollupConfigDto {
        _.last_rollup_seq = val;
        return _;
    }

    pub fn getLastRollupSeq(): u64 {
        return _.last_rollup_seq;
    }

    pub fn reset(*_) {
        _.stream = "";
        _.subject = "";
        _.rollup_scope = "sub";
        _.allow_rollup = true;
        _.last_rollup_seq = 0;
    }

    pub fn eql(other: StreamRollupConfigDto): bool {
        if (!std.mem.eql(u8, _.stream, other.stream)) { return false; }
        if (!std.mem.eql(u8, _.subject, other.subject)) { return false; }
        if (!std.mem.eql(u8, _.rollup_scope, other.rollup_scope)) { return false; }
        if (_.allow_rollup != other.allow_rollup) { return false; }
        if (_.last_rollup_seq != other.last_rollup_seq) { return false; }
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
        out.appendSlice(alloc, "\"rollup_scope\":")?;
        pushJsonStr(alloc, &out, _.rollup_scope)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"allow_rollup\":")?;
        out.appendSlice(alloc, if (_.allow_rollup) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"last_rollup_seq\":")?;
        pushJsonU64(alloc, &out, _.last_rollup_seq as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct CounterStreamConfigDto {
    pub stream: string = "";
    pub subject: string = "";
    pub increment_by: i64 = 1;
    pub current_total: i64 = 0;
    pub allow_counters: bool = true;

    pub static fn init(): CounterStreamConfigDto { return CounterStreamConfigDto{}; }

    pub fn setStream(*_, val: string): *CounterStreamConfigDto {
        _.stream = val;
        return _;
    }

    pub fn getStream(): string {
        return _.stream;
    }

    pub fn setSubject(*_, val: string): *CounterStreamConfigDto {
        _.subject = val;
        return _;
    }

    pub fn getSubject(): string {
        return _.subject;
    }

    pub fn setIncrementBy(*_, val: i64): *CounterStreamConfigDto {
        _.increment_by = val;
        return _;
    }

    pub fn getIncrementBy(): i64 {
        return _.increment_by;
    }

    pub fn setCurrentTotal(*_, val: i64): *CounterStreamConfigDto {
        _.current_total = val;
        return _;
    }

    pub fn getCurrentTotal(): i64 {
        return _.current_total;
    }

    pub fn setAllowCounters(*_, val: bool): *CounterStreamConfigDto {
        _.allow_counters = val;
        return _;
    }

    pub fn getAllowCounters(): bool {
        return _.allow_counters;
    }

    pub fn reset(*_) {
        _.stream = "";
        _.subject = "";
        _.increment_by = 1;
        _.current_total = 0;
        _.allow_counters = true;
    }

    pub fn eql(other: CounterStreamConfigDto): bool {
        if (!std.mem.eql(u8, _.stream, other.stream)) { return false; }
        if (!std.mem.eql(u8, _.subject, other.subject)) { return false; }
        if (_.increment_by != other.increment_by) { return false; }
        if (_.current_total != other.current_total) { return false; }
        if (_.allow_counters != other.allow_counters) { return false; }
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
        out.appendSlice(alloc, "\"increment_by\":")?;
        pushJsonI64(alloc, &out, _.increment_by as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"current_total\":")?;
        pushJsonI64(alloc, &out, _.current_total as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"allow_counters\":")?;
        out.appendSlice(alloc, if (_.allow_counters) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

