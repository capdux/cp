// JetStream Pull & Ordered Consumer API DTOs, PullRequest/Batch/Fetch/Messages Builders & JSON Codecs
const std = @import("std");
import { NatsErr } from "./errors.cp";

fn appendJsonStr(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: string): !void {
    out.append(alloc, '"')?;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c == '"') { out.appendSlice(alloc, "\\\"")?; }
        else if (c == '\\') { out.appendSlice(alloc, "\\\\")?; }
        else if (c == '\n') { out.appendSlice(alloc, "\\n")?; }
        else if (c == '\r') { out.appendSlice(alloc, "\\r")?; }
        else if (c == '\t') { out.appendSlice(alloc, "\\t")?; }
        else { out.append(alloc, c)?; }
        i += 1;
    }
    out.append(alloc, '"')?;
}

fn appendJsonI64(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: i64): !void {
    let buf: [32]u8 = [0; 32];
    const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch return NatsErr.OutOfMemory;
    out.appendSlice(alloc, s)?;
}

fn appendJsonU64(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: u64): !void {
    let buf: [32]u8 = [0; 32];
    const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch return NatsErr.OutOfMemory;
    out.appendSlice(alloc, s)?;
}

pub struct PullRequestPayload {
    pub batch: usize = 1;
    pub expires_ns: u64 = 30000000000;
    pub no_wait: bool = false;
    pub max_bytes: usize = 0;
    pub idle_heartbeat_ns: u64 = 5000000000;
    pub min_pending: u64 = 0;
    pub min_ack_pending: u64 = 0;
    pub priority_group: string = "";
    pub priority: u8 = 0;

    pub static fn init(): PullRequestPayload {
        return PullRequestPayload{};
    }

    pub fn withBatch(*_, val: usize): *PullRequestPayload {
        _.batch = val;
        return _;
    }

    pub fn withExpiresNs(*_, val: u64): *PullRequestPayload {
        _.expires_ns = val;
        return _;
    }

    pub fn withNoWait(*_, val: bool): *PullRequestPayload {
        _.no_wait = val;
        return _;
    }

    pub fn withMaxBytes(*_, val: usize): *PullRequestPayload {
        _.max_bytes = val;
        return _;
    }

    pub fn withIdleHeartbeatNs(*_, val: u64): *PullRequestPayload {
        _.idle_heartbeat_ns = val;
        return _;
    }

    pub fn withMinPending(*_, val: u64): *PullRequestPayload {
        _.min_pending = val;
        return _;
    }

    pub fn withMinAckPending(*_, val: u64): *PullRequestPayload {
        _.min_ack_pending = val;
        return _;
    }

    pub fn withPriorityGroup(*_, val: string): *PullRequestPayload {
        _.priority_group = val;
        return _;
    }

    pub fn withPriority(*_, val: u8): *PullRequestPayload {
        _.priority = val;
        return _;
    }

    pub fn eql(other: PullRequestPayload): bool {
        if (_.batch != other.batch) { return false; }
        if (_.expires_ns != other.expires_ns) { return false; }
        if (_.no_wait != other.no_wait) { return false; }
        if (_.max_bytes != other.max_bytes) { return false; }
        if (_.idle_heartbeat_ns != other.idle_heartbeat_ns) { return false; }
        if (_.min_pending != other.min_pending) { return false; }
        if (_.min_ack_pending != other.min_ack_pending) { return false; }
        if (!std.mem.eql(u8, _.priority_group, other.priority_group)) { return false; }
        if (_.priority != other.priority) { return false; }
        return true;
    }

    pub fn validate(): !void {
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"batch\":")?;
        appendJsonU64(alloc, &out, _.batch as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"expires_ns\":")?;
        appendJsonU64(alloc, &out, _.expires_ns as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"no_wait\":")?;
        out.appendSlice(alloc, if (_.no_wait) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_bytes\":")?;
        appendJsonU64(alloc, &out, _.max_bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"idle_heartbeat_ns\":")?;
        appendJsonU64(alloc, &out, _.idle_heartbeat_ns as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"min_pending\":")?;
        appendJsonU64(alloc, &out, _.min_pending as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"min_ack_pending\":")?;
        appendJsonU64(alloc, &out, _.min_ack_pending as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"priority_group\":")?;
        appendJsonStr(alloc, &out, _.priority_group)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"priority\":")?;
        appendJsonU64(alloc, &out, _.priority as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct FetchOptions {
    pub max_messages: usize = 500;
    pub max_bytes: usize = 0;
    pub expires_ms: u64 = 30000;
    pub idle_heartbeat_ms: u64 = 5000;
    pub no_wait: bool = false;
    pub min_pending: u64 = 0;

    pub static fn init(): FetchOptions {
        return FetchOptions{};
    }

    pub fn withMaxMessages(*_, val: usize): *FetchOptions {
        _.max_messages = val;
        return _;
    }

    pub fn withMaxBytes(*_, val: usize): *FetchOptions {
        _.max_bytes = val;
        return _;
    }

    pub fn withExpiresMs(*_, val: u64): *FetchOptions {
        _.expires_ms = val;
        return _;
    }

    pub fn withIdleHeartbeatMs(*_, val: u64): *FetchOptions {
        _.idle_heartbeat_ms = val;
        return _;
    }

    pub fn withNoWait(*_, val: bool): *FetchOptions {
        _.no_wait = val;
        return _;
    }

    pub fn withMinPending(*_, val: u64): *FetchOptions {
        _.min_pending = val;
        return _;
    }

    pub fn eql(other: FetchOptions): bool {
        if (_.max_messages != other.max_messages) { return false; }
        if (_.max_bytes != other.max_bytes) { return false; }
        if (_.expires_ms != other.expires_ms) { return false; }
        if (_.idle_heartbeat_ms != other.idle_heartbeat_ms) { return false; }
        if (_.no_wait != other.no_wait) { return false; }
        if (_.min_pending != other.min_pending) { return false; }
        return true;
    }

    pub fn validate(): !void {
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"max_messages\":")?;
        appendJsonU64(alloc, &out, _.max_messages as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_bytes\":")?;
        appendJsonU64(alloc, &out, _.max_bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"expires_ms\":")?;
        appendJsonU64(alloc, &out, _.expires_ms as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"idle_heartbeat_ms\":")?;
        appendJsonU64(alloc, &out, _.idle_heartbeat_ms as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"no_wait\":")?;
        out.appendSlice(alloc, if (_.no_wait) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"min_pending\":")?;
        appendJsonU64(alloc, &out, _.min_pending as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct BatchOptions {
    pub max_messages: usize = 200;
    pub max_bytes: usize = 0;
    pub expires_ms: u64 = 30000;
    pub idle_heartbeat_ms: u64 = 5000;
    pub no_wait: bool = false;
    pub min_ack_pending: u64 = 0;

    pub static fn init(): BatchOptions {
        return BatchOptions{};
    }

    pub fn withMaxMessages(*_, val: usize): *BatchOptions {
        _.max_messages = val;
        return _;
    }

    pub fn withMaxBytes(*_, val: usize): *BatchOptions {
        _.max_bytes = val;
        return _;
    }

    pub fn withExpiresMs(*_, val: u64): *BatchOptions {
        _.expires_ms = val;
        return _;
    }

    pub fn withIdleHeartbeatMs(*_, val: u64): *BatchOptions {
        _.idle_heartbeat_ms = val;
        return _;
    }

    pub fn withNoWait(*_, val: bool): *BatchOptions {
        _.no_wait = val;
        return _;
    }

    pub fn withMinAckPending(*_, val: u64): *BatchOptions {
        _.min_ack_pending = val;
        return _;
    }

    pub fn eql(other: BatchOptions): bool {
        if (_.max_messages != other.max_messages) { return false; }
        if (_.max_bytes != other.max_bytes) { return false; }
        if (_.expires_ms != other.expires_ms) { return false; }
        if (_.idle_heartbeat_ms != other.idle_heartbeat_ms) { return false; }
        if (_.no_wait != other.no_wait) { return false; }
        if (_.min_ack_pending != other.min_ack_pending) { return false; }
        return true;
    }

    pub fn validate(): !void {
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"max_messages\":")?;
        appendJsonU64(alloc, &out, _.max_messages as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_bytes\":")?;
        appendJsonU64(alloc, &out, _.max_bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"expires_ms\":")?;
        appendJsonU64(alloc, &out, _.expires_ms as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"idle_heartbeat_ms\":")?;
        appendJsonU64(alloc, &out, _.idle_heartbeat_ms as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"no_wait\":")?;
        out.appendSlice(alloc, if (_.no_wait) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"min_ack_pending\":")?;
        appendJsonU64(alloc, &out, _.min_ack_pending as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct MessagesStreamOptions {
    pub max_messages: usize = 500;
    pub max_bytes: usize = 0;
    pub expires_ms: u64 = 30000;
    pub idle_heartbeat_ms: u64 = 5000;
    pub threshold_messages: usize = 250;
    pub threshold_bytes: usize = 0;
    pub max_missed_heartbeats: usize = 2;

    pub static fn init(): MessagesStreamOptions {
        return MessagesStreamOptions{};
    }

    pub fn withMaxMessages(*_, val: usize): *MessagesStreamOptions {
        _.max_messages = val;
        return _;
    }

    pub fn withMaxBytes(*_, val: usize): *MessagesStreamOptions {
        _.max_bytes = val;
        return _;
    }

    pub fn withExpiresMs(*_, val: u64): *MessagesStreamOptions {
        _.expires_ms = val;
        return _;
    }

    pub fn withIdleHeartbeatMs(*_, val: u64): *MessagesStreamOptions {
        _.idle_heartbeat_ms = val;
        return _;
    }

    pub fn withThresholdMessages(*_, val: usize): *MessagesStreamOptions {
        _.threshold_messages = val;
        return _;
    }

    pub fn withThresholdBytes(*_, val: usize): *MessagesStreamOptions {
        _.threshold_bytes = val;
        return _;
    }

    pub fn withMaxMissedHeartbeats(*_, val: usize): *MessagesStreamOptions {
        _.max_missed_heartbeats = val;
        return _;
    }

    pub fn eql(other: MessagesStreamOptions): bool {
        if (_.max_messages != other.max_messages) { return false; }
        if (_.max_bytes != other.max_bytes) { return false; }
        if (_.expires_ms != other.expires_ms) { return false; }
        if (_.idle_heartbeat_ms != other.idle_heartbeat_ms) { return false; }
        if (_.threshold_messages != other.threshold_messages) { return false; }
        if (_.threshold_bytes != other.threshold_bytes) { return false; }
        if (_.max_missed_heartbeats != other.max_missed_heartbeats) { return false; }
        return true;
    }

    pub fn validate(): !void {
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"max_messages\":")?;
        appendJsonU64(alloc, &out, _.max_messages as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_bytes\":")?;
        appendJsonU64(alloc, &out, _.max_bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"expires_ms\":")?;
        appendJsonU64(alloc, &out, _.expires_ms as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"idle_heartbeat_ms\":")?;
        appendJsonU64(alloc, &out, _.idle_heartbeat_ms as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"threshold_messages\":")?;
        appendJsonU64(alloc, &out, _.threshold_messages as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"threshold_bytes\":")?;
        appendJsonU64(alloc, &out, _.threshold_bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_missed_heartbeats\":")?;
        appendJsonU64(alloc, &out, _.max_missed_heartbeats as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct OrderedConsumerConfig {
    pub filter_subject: string = "";
    pub deliver_policy_code: u8 = 0;
    pub opt_start_seq: u64 = 1;
    pub opt_start_time_ns: i64 = 0;
    pub headers_only: bool = false;
    pub max_reset_attempts: usize = 5;
    pub description: string = "";
    pub name_prefix: string = "ordered";

    pub static fn init(): OrderedConsumerConfig {
        return OrderedConsumerConfig{};
    }

    pub fn withFilterSubject(*_, val: string): *OrderedConsumerConfig {
        _.filter_subject = val;
        return _;
    }

    pub fn withDeliverPolicyCode(*_, val: u8): *OrderedConsumerConfig {
        _.deliver_policy_code = val;
        return _;
    }

    pub fn withOptStartSeq(*_, val: u64): *OrderedConsumerConfig {
        _.opt_start_seq = val;
        return _;
    }

    pub fn withOptStartTimeNs(*_, val: i64): *OrderedConsumerConfig {
        _.opt_start_time_ns = val;
        return _;
    }

    pub fn withHeadersOnly(*_, val: bool): *OrderedConsumerConfig {
        _.headers_only = val;
        return _;
    }

    pub fn withMaxResetAttempts(*_, val: usize): *OrderedConsumerConfig {
        _.max_reset_attempts = val;
        return _;
    }

    pub fn withDescription(*_, val: string): *OrderedConsumerConfig {
        _.description = val;
        return _;
    }

    pub fn withNamePrefix(*_, val: string): *OrderedConsumerConfig {
        _.name_prefix = val;
        return _;
    }

    pub fn eql(other: OrderedConsumerConfig): bool {
        if (!std.mem.eql(u8, _.filter_subject, other.filter_subject)) { return false; }
        if (_.deliver_policy_code != other.deliver_policy_code) { return false; }
        if (_.opt_start_seq != other.opt_start_seq) { return false; }
        if (_.opt_start_time_ns != other.opt_start_time_ns) { return false; }
        if (_.headers_only != other.headers_only) { return false; }
        if (_.max_reset_attempts != other.max_reset_attempts) { return false; }
        if (!std.mem.eql(u8, _.description, other.description)) { return false; }
        if (!std.mem.eql(u8, _.name_prefix, other.name_prefix)) { return false; }
        return true;
    }

    pub fn validate(): !void {
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"filter_subject\":")?;
        appendJsonStr(alloc, &out, _.filter_subject)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"deliver_policy_code\":")?;
        appendJsonU64(alloc, &out, _.deliver_policy_code as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"opt_start_seq\":")?;
        appendJsonU64(alloc, &out, _.opt_start_seq as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"opt_start_time_ns\":")?;
        appendJsonI64(alloc, &out, _.opt_start_time_ns as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"headers_only\":")?;
        out.appendSlice(alloc, if (_.headers_only) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_reset_attempts\":")?;
        appendJsonU64(alloc, &out, _.max_reset_attempts as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"description\":")?;
        appendJsonStr(alloc, &out, _.description)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"name_prefix\":")?;
        appendJsonStr(alloc, &out, _.name_prefix)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct PullConsumerConfigDto {
    pub durable_name: string = "";
    pub name: string = "";
    pub description: string = "";
    pub filter_subject: string = "";
    pub ack_wait_ns: u64 = 30000000000;
    pub max_deliver: i64 = -1;
    pub max_ack_pending: i64 = 1000;
    pub max_waiting: i64 = 512;
    pub max_batch: i64 = 0;
    pub max_bytes: i64 = 0;
    pub max_expires_ns: u64 = 0;
    pub inactive_threshold_ns: u64 = 5000000000;
    pub num_replicas: usize = 0;
    pub memory_storage: bool = false;
    pub headers_only: bool = false;
    pub pause_until_ns: i64 = 0;
    pub priority_policy: string = "";

    pub static fn init(): PullConsumerConfigDto {
        return PullConsumerConfigDto{};
    }

    pub fn withDurableName(*_, val: string): *PullConsumerConfigDto {
        _.durable_name = val;
        return _;
    }

    pub fn withName(*_, val: string): *PullConsumerConfigDto {
        _.name = val;
        return _;
    }

    pub fn withDescription(*_, val: string): *PullConsumerConfigDto {
        _.description = val;
        return _;
    }

    pub fn withFilterSubject(*_, val: string): *PullConsumerConfigDto {
        _.filter_subject = val;
        return _;
    }

    pub fn withAckWaitNs(*_, val: u64): *PullConsumerConfigDto {
        _.ack_wait_ns = val;
        return _;
    }

    pub fn withMaxDeliver(*_, val: i64): *PullConsumerConfigDto {
        _.max_deliver = val;
        return _;
    }

    pub fn withMaxAckPending(*_, val: i64): *PullConsumerConfigDto {
        _.max_ack_pending = val;
        return _;
    }

    pub fn withMaxWaiting(*_, val: i64): *PullConsumerConfigDto {
        _.max_waiting = val;
        return _;
    }

    pub fn withMaxBatch(*_, val: i64): *PullConsumerConfigDto {
        _.max_batch = val;
        return _;
    }

    pub fn withMaxBytes(*_, val: i64): *PullConsumerConfigDto {
        _.max_bytes = val;
        return _;
    }

    pub fn withMaxExpiresNs(*_, val: u64): *PullConsumerConfigDto {
        _.max_expires_ns = val;
        return _;
    }

    pub fn withInactiveThresholdNs(*_, val: u64): *PullConsumerConfigDto {
        _.inactive_threshold_ns = val;
        return _;
    }

    pub fn withNumReplicas(*_, val: usize): *PullConsumerConfigDto {
        _.num_replicas = val;
        return _;
    }

    pub fn withMemoryStorage(*_, val: bool): *PullConsumerConfigDto {
        _.memory_storage = val;
        return _;
    }

    pub fn withHeadersOnly(*_, val: bool): *PullConsumerConfigDto {
        _.headers_only = val;
        return _;
    }

    pub fn withPauseUntilNs(*_, val: i64): *PullConsumerConfigDto {
        _.pause_until_ns = val;
        return _;
    }

    pub fn withPriorityPolicy(*_, val: string): *PullConsumerConfigDto {
        _.priority_policy = val;
        return _;
    }

    pub fn eql(other: PullConsumerConfigDto): bool {
        if (!std.mem.eql(u8, _.durable_name, other.durable_name)) { return false; }
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (!std.mem.eql(u8, _.description, other.description)) { return false; }
        if (!std.mem.eql(u8, _.filter_subject, other.filter_subject)) { return false; }
        if (_.ack_wait_ns != other.ack_wait_ns) { return false; }
        if (_.max_deliver != other.max_deliver) { return false; }
        if (_.max_ack_pending != other.max_ack_pending) { return false; }
        if (_.max_waiting != other.max_waiting) { return false; }
        if (_.max_batch != other.max_batch) { return false; }
        if (_.max_bytes != other.max_bytes) { return false; }
        if (_.max_expires_ns != other.max_expires_ns) { return false; }
        if (_.inactive_threshold_ns != other.inactive_threshold_ns) { return false; }
        if (_.num_replicas != other.num_replicas) { return false; }
        if (_.memory_storage != other.memory_storage) { return false; }
        if (_.headers_only != other.headers_only) { return false; }
        if (_.pause_until_ns != other.pause_until_ns) { return false; }
        if (!std.mem.eql(u8, _.priority_policy, other.priority_policy)) { return false; }
        return true;
    }

    pub fn validate(): !void {
        if (_.name.len == 0) { return NatsErr.InvalidSubject; }
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"durable_name\":")?;
        appendJsonStr(alloc, &out, _.durable_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"name\":")?;
        appendJsonStr(alloc, &out, _.name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"description\":")?;
        appendJsonStr(alloc, &out, _.description)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"filter_subject\":")?;
        appendJsonStr(alloc, &out, _.filter_subject)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"ack_wait_ns\":")?;
        appendJsonU64(alloc, &out, _.ack_wait_ns as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_deliver\":")?;
        appendJsonI64(alloc, &out, _.max_deliver as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_ack_pending\":")?;
        appendJsonI64(alloc, &out, _.max_ack_pending as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_waiting\":")?;
        appendJsonI64(alloc, &out, _.max_waiting as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_batch\":")?;
        appendJsonI64(alloc, &out, _.max_batch as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_bytes\":")?;
        appendJsonI64(alloc, &out, _.max_bytes as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_expires_ns\":")?;
        appendJsonU64(alloc, &out, _.max_expires_ns as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"inactive_threshold_ns\":")?;
        appendJsonU64(alloc, &out, _.inactive_threshold_ns as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"num_replicas\":")?;
        appendJsonU64(alloc, &out, _.num_replicas as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"memory_storage\":")?;
        out.appendSlice(alloc, if (_.memory_storage) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"headers_only\":")?;
        out.appendSlice(alloc, if (_.headers_only) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"pause_until_ns\":")?;
        appendJsonI64(alloc, &out, _.pause_until_ns as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"priority_policy\":")?;
        appendJsonStr(alloc, &out, _.priority_policy)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ConsumerSequenceInfo {
    pub consumer_seq: u64 = 0;
    pub stream_seq: u64 = 0;
    pub last_active_ns: i64 = 0;

    pub static fn init(): ConsumerSequenceInfo {
        return ConsumerSequenceInfo{};
    }

    pub fn withConsumerSeq(*_, val: u64): *ConsumerSequenceInfo {
        _.consumer_seq = val;
        return _;
    }

    pub fn withStreamSeq(*_, val: u64): *ConsumerSequenceInfo {
        _.stream_seq = val;
        return _;
    }

    pub fn withLastActiveNs(*_, val: i64): *ConsumerSequenceInfo {
        _.last_active_ns = val;
        return _;
    }

    pub fn eql(other: ConsumerSequenceInfo): bool {
        if (_.consumer_seq != other.consumer_seq) { return false; }
        if (_.stream_seq != other.stream_seq) { return false; }
        if (_.last_active_ns != other.last_active_ns) { return false; }
        return true;
    }

    pub fn validate(): !void {
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"consumer_seq\":")?;
        appendJsonU64(alloc, &out, _.consumer_seq as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"stream_seq\":")?;
        appendJsonU64(alloc, &out, _.stream_seq as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"last_active_ns\":")?;
        appendJsonI64(alloc, &out, _.last_active_ns as i64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ConsumerInfoDto {
    pub stream_name: string = "";
    pub name: string = "";
    pub created_ns: i64 = 0;
    pub delivered_consumer_seq: u64 = 0;
    pub delivered_stream_seq: u64 = 0;
    pub ack_floor_consumer_seq: u64 = 0;
    pub ack_floor_stream_seq: u64 = 0;
    pub num_ack_pending: usize = 0;
    pub num_redelivered: u64 = 0;
    pub num_waiting: usize = 0;
    pub num_pending: u64 = 0;
    pub paused: bool = false;
    pub pause_remaining_ns: u64 = 0;

    pub static fn init(): ConsumerInfoDto {
        return ConsumerInfoDto{};
    }

    pub fn withStreamName(*_, val: string): *ConsumerInfoDto {
        _.stream_name = val;
        return _;
    }

    pub fn withName(*_, val: string): *ConsumerInfoDto {
        _.name = val;
        return _;
    }

    pub fn withCreatedNs(*_, val: i64): *ConsumerInfoDto {
        _.created_ns = val;
        return _;
    }

    pub fn withDeliveredConsumerSeq(*_, val: u64): *ConsumerInfoDto {
        _.delivered_consumer_seq = val;
        return _;
    }

    pub fn withDeliveredStreamSeq(*_, val: u64): *ConsumerInfoDto {
        _.delivered_stream_seq = val;
        return _;
    }

    pub fn withAckFloorConsumerSeq(*_, val: u64): *ConsumerInfoDto {
        _.ack_floor_consumer_seq = val;
        return _;
    }

    pub fn withAckFloorStreamSeq(*_, val: u64): *ConsumerInfoDto {
        _.ack_floor_stream_seq = val;
        return _;
    }

    pub fn withNumAckPending(*_, val: usize): *ConsumerInfoDto {
        _.num_ack_pending = val;
        return _;
    }

    pub fn withNumRedelivered(*_, val: u64): *ConsumerInfoDto {
        _.num_redelivered = val;
        return _;
    }

    pub fn withNumWaiting(*_, val: usize): *ConsumerInfoDto {
        _.num_waiting = val;
        return _;
    }

    pub fn withNumPending(*_, val: u64): *ConsumerInfoDto {
        _.num_pending = val;
        return _;
    }

    pub fn withPaused(*_, val: bool): *ConsumerInfoDto {
        _.paused = val;
        return _;
    }

    pub fn withPauseRemainingNs(*_, val: u64): *ConsumerInfoDto {
        _.pause_remaining_ns = val;
        return _;
    }

    pub fn eql(other: ConsumerInfoDto): bool {
        if (!std.mem.eql(u8, _.stream_name, other.stream_name)) { return false; }
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (_.created_ns != other.created_ns) { return false; }
        if (_.delivered_consumer_seq != other.delivered_consumer_seq) { return false; }
        if (_.delivered_stream_seq != other.delivered_stream_seq) { return false; }
        if (_.ack_floor_consumer_seq != other.ack_floor_consumer_seq) { return false; }
        if (_.ack_floor_stream_seq != other.ack_floor_stream_seq) { return false; }
        if (_.num_ack_pending != other.num_ack_pending) { return false; }
        if (_.num_redelivered != other.num_redelivered) { return false; }
        if (_.num_waiting != other.num_waiting) { return false; }
        if (_.num_pending != other.num_pending) { return false; }
        if (_.paused != other.paused) { return false; }
        if (_.pause_remaining_ns != other.pause_remaining_ns) { return false; }
        return true;
    }

    pub fn validate(): !void {
        if (_.stream_name.len == 0) { return NatsErr.InvalidSubject; }
        if (_.name.len == 0) { return NatsErr.InvalidSubject; }
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"stream_name\":")?;
        appendJsonStr(alloc, &out, _.stream_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"name\":")?;
        appendJsonStr(alloc, &out, _.name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"created_ns\":")?;
        appendJsonI64(alloc, &out, _.created_ns as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"delivered_consumer_seq\":")?;
        appendJsonU64(alloc, &out, _.delivered_consumer_seq as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"delivered_stream_seq\":")?;
        appendJsonU64(alloc, &out, _.delivered_stream_seq as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"ack_floor_consumer_seq\":")?;
        appendJsonU64(alloc, &out, _.ack_floor_consumer_seq as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"ack_floor_stream_seq\":")?;
        appendJsonU64(alloc, &out, _.ack_floor_stream_seq as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"num_ack_pending\":")?;
        appendJsonU64(alloc, &out, _.num_ack_pending as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"num_redelivered\":")?;
        appendJsonU64(alloc, &out, _.num_redelivered as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"num_waiting\":")?;
        appendJsonU64(alloc, &out, _.num_waiting as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"num_pending\":")?;
        appendJsonU64(alloc, &out, _.num_pending as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"paused\":")?;
        out.appendSlice(alloc, if (_.paused) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"pause_remaining_ns\":")?;
        appendJsonU64(alloc, &out, _.pause_remaining_ns as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ConsumerPauseRequest {
    pub pause_until_ns: i64 = 0;

    pub static fn init(): ConsumerPauseRequest {
        return ConsumerPauseRequest{};
    }

    pub fn withPauseUntilNs(*_, val: i64): *ConsumerPauseRequest {
        _.pause_until_ns = val;
        return _;
    }

    pub fn eql(other: ConsumerPauseRequest): bool {
        if (_.pause_until_ns != other.pause_until_ns) { return false; }
        return true;
    }

    pub fn validate(): !void {
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"pause_until_ns\":")?;
        appendJsonI64(alloc, &out, _.pause_until_ns as i64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ConsumerPauseResponse {
    pub paused: bool = false;
    pub pause_until_ns: i64 = 0;
    pub pause_remaining_ns: u64 = 0;

    pub static fn init(): ConsumerPauseResponse {
        return ConsumerPauseResponse{};
    }

    pub fn withPaused(*_, val: bool): *ConsumerPauseResponse {
        _.paused = val;
        return _;
    }

    pub fn withPauseUntilNs(*_, val: i64): *ConsumerPauseResponse {
        _.pause_until_ns = val;
        return _;
    }

    pub fn withPauseRemainingNs(*_, val: u64): *ConsumerPauseResponse {
        _.pause_remaining_ns = val;
        return _;
    }

    pub fn eql(other: ConsumerPauseResponse): bool {
        if (_.paused != other.paused) { return false; }
        if (_.pause_until_ns != other.pause_until_ns) { return false; }
        if (_.pause_remaining_ns != other.pause_remaining_ns) { return false; }
        return true;
    }

    pub fn validate(): !void {
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"paused\":")?;
        out.appendSlice(alloc, if (_.paused) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"pause_until_ns\":")?;
        appendJsonI64(alloc, &out, _.pause_until_ns as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"pause_remaining_ns\":")?;
        appendJsonU64(alloc, &out, _.pause_remaining_ns as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct HeartbeatMonitorState {
    pub interval_ms: u64 = 5000;
    pub missed_count: usize = 0;
    pub max_missed: usize = 2;
    pub last_seen_ms: u64 = 0;
    pub total_received: u64 = 0;
    pub active: bool = true;

    pub static fn init(): HeartbeatMonitorState {
        return HeartbeatMonitorState{};
    }

    pub fn withIntervalMs(*_, val: u64): *HeartbeatMonitorState {
        _.interval_ms = val;
        return _;
    }

    pub fn withMissedCount(*_, val: usize): *HeartbeatMonitorState {
        _.missed_count = val;
        return _;
    }

    pub fn withMaxMissed(*_, val: usize): *HeartbeatMonitorState {
        _.max_missed = val;
        return _;
    }

    pub fn withLastSeenMs(*_, val: u64): *HeartbeatMonitorState {
        _.last_seen_ms = val;
        return _;
    }

    pub fn withTotalReceived(*_, val: u64): *HeartbeatMonitorState {
        _.total_received = val;
        return _;
    }

    pub fn withActive(*_, val: bool): *HeartbeatMonitorState {
        _.active = val;
        return _;
    }

    pub fn eql(other: HeartbeatMonitorState): bool {
        if (_.interval_ms != other.interval_ms) { return false; }
        if (_.missed_count != other.missed_count) { return false; }
        if (_.max_missed != other.max_missed) { return false; }
        if (_.last_seen_ms != other.last_seen_ms) { return false; }
        if (_.total_received != other.total_received) { return false; }
        if (_.active != other.active) { return false; }
        return true;
    }

    pub fn validate(): !void {
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"interval_ms\":")?;
        appendJsonU64(alloc, &out, _.interval_ms as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"missed_count\":")?;
        appendJsonU64(alloc, &out, _.missed_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_missed\":")?;
        appendJsonU64(alloc, &out, _.max_missed as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"last_seen_ms\":")?;
        appendJsonU64(alloc, &out, _.last_seen_ms as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"total_received\":")?;
        appendJsonU64(alloc, &out, _.total_received as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"active\":")?;
        out.appendSlice(alloc, if (_.active) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

