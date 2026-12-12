// JetStream Push Consumer, Flow Control, Advisory Events, and Stream Mirror/Source Telemetry DTOs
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

pub struct PushConsumerConfigDto {
    pub durable_name: string = "";
    pub name: string = "";
    pub description: string = "";
    pub deliver_subject: string = "";
    pub deliver_group: string = "";
    pub filter_subject: string = "";
    pub ack_wait_ns: u64 = 30000000000;
    pub max_deliver: i64 = -1;
    pub max_ack_pending: i64 = 1000;
    pub rate_limit_bps: u64 = 0;
    pub flow_control: bool = false;
    pub idle_heartbeat_ns: u64 = 0;
    pub headers_only: bool = false;
    pub inactive_threshold_ns: u64 = 5000000000;
    pub num_replicas: usize = 0;
    pub memory_storage: bool = false;
    pub opt_start_seq: u64 = 0;

    pub static fn init(): PushConsumerConfigDto {
        return PushConsumerConfigDto{};
    }

    pub fn withDurableName(*_, val: string): *PushConsumerConfigDto {
        _.durable_name = val;
        return _;
    }

    pub fn withName(*_, val: string): *PushConsumerConfigDto {
        _.name = val;
        return _;
    }

    pub fn withDescription(*_, val: string): *PushConsumerConfigDto {
        _.description = val;
        return _;
    }

    pub fn withDeliverSubject(*_, val: string): *PushConsumerConfigDto {
        _.deliver_subject = val;
        return _;
    }

    pub fn withDeliverGroup(*_, val: string): *PushConsumerConfigDto {
        _.deliver_group = val;
        return _;
    }

    pub fn withFilterSubject(*_, val: string): *PushConsumerConfigDto {
        _.filter_subject = val;
        return _;
    }

    pub fn withAckWaitNs(*_, val: u64): *PushConsumerConfigDto {
        _.ack_wait_ns = val;
        return _;
    }

    pub fn withMaxDeliver(*_, val: i64): *PushConsumerConfigDto {
        _.max_deliver = val;
        return _;
    }

    pub fn withMaxAckPending(*_, val: i64): *PushConsumerConfigDto {
        _.max_ack_pending = val;
        return _;
    }

    pub fn withRateLimitBps(*_, val: u64): *PushConsumerConfigDto {
        _.rate_limit_bps = val;
        return _;
    }

    pub fn withFlowControl(*_, val: bool): *PushConsumerConfigDto {
        _.flow_control = val;
        return _;
    }

    pub fn withIdleHeartbeatNs(*_, val: u64): *PushConsumerConfigDto {
        _.idle_heartbeat_ns = val;
        return _;
    }

    pub fn withHeadersOnly(*_, val: bool): *PushConsumerConfigDto {
        _.headers_only = val;
        return _;
    }

    pub fn withInactiveThresholdNs(*_, val: u64): *PushConsumerConfigDto {
        _.inactive_threshold_ns = val;
        return _;
    }

    pub fn withNumReplicas(*_, val: usize): *PushConsumerConfigDto {
        _.num_replicas = val;
        return _;
    }

    pub fn withMemoryStorage(*_, val: bool): *PushConsumerConfigDto {
        _.memory_storage = val;
        return _;
    }

    pub fn withOptStartSeq(*_, val: u64): *PushConsumerConfigDto {
        _.opt_start_seq = val;
        return _;
    }

    pub fn eql(other: PushConsumerConfigDto): bool {
        if (!std.mem.eql(u8, _.durable_name, other.durable_name)) { return false; }
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (!std.mem.eql(u8, _.description, other.description)) { return false; }
        if (!std.mem.eql(u8, _.deliver_subject, other.deliver_subject)) { return false; }
        if (!std.mem.eql(u8, _.deliver_group, other.deliver_group)) { return false; }
        if (!std.mem.eql(u8, _.filter_subject, other.filter_subject)) { return false; }
        if (_.ack_wait_ns != other.ack_wait_ns) { return false; }
        if (_.max_deliver != other.max_deliver) { return false; }
        if (_.max_ack_pending != other.max_ack_pending) { return false; }
        if (_.rate_limit_bps != other.rate_limit_bps) { return false; }
        if (_.flow_control != other.flow_control) { return false; }
        if (_.idle_heartbeat_ns != other.idle_heartbeat_ns) { return false; }
        if (_.headers_only != other.headers_only) { return false; }
        if (_.inactive_threshold_ns != other.inactive_threshold_ns) { return false; }
        if (_.num_replicas != other.num_replicas) { return false; }
        if (_.memory_storage != other.memory_storage) { return false; }
        if (_.opt_start_seq != other.opt_start_seq) { return false; }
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
        out.appendSlice(alloc, "\"deliver_subject\":")?;
        appendJsonStr(alloc, &out, _.deliver_subject)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"deliver_group\":")?;
        appendJsonStr(alloc, &out, _.deliver_group)?;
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
        out.appendSlice(alloc, "\"rate_limit_bps\":")?;
        appendJsonU64(alloc, &out, _.rate_limit_bps as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"flow_control\":")?;
        out.appendSlice(alloc, if (_.flow_control) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"idle_heartbeat_ns\":")?;
        appendJsonU64(alloc, &out, _.idle_heartbeat_ns as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"headers_only\":")?;
        out.appendSlice(alloc, if (_.headers_only) "true" else "false")?;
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
        out.appendSlice(alloc, "\"opt_start_seq\":")?;
        appendJsonU64(alloc, &out, _.opt_start_seq as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct OrderedPushConfigDto {
    pub deliver_subject: string = "";
    pub filter_subject: string = "";
    pub headers_only: bool = false;
    pub idle_heartbeat_ns: u64 = 5000000000;
    pub opt_start_seq: u64 = 1;
    pub description: string = "";

    pub static fn init(): OrderedPushConfigDto {
        return OrderedPushConfigDto{};
    }

    pub fn withDeliverSubject(*_, val: string): *OrderedPushConfigDto {
        _.deliver_subject = val;
        return _;
    }

    pub fn withFilterSubject(*_, val: string): *OrderedPushConfigDto {
        _.filter_subject = val;
        return _;
    }

    pub fn withHeadersOnly(*_, val: bool): *OrderedPushConfigDto {
        _.headers_only = val;
        return _;
    }

    pub fn withIdleHeartbeatNs(*_, val: u64): *OrderedPushConfigDto {
        _.idle_heartbeat_ns = val;
        return _;
    }

    pub fn withOptStartSeq(*_, val: u64): *OrderedPushConfigDto {
        _.opt_start_seq = val;
        return _;
    }

    pub fn withDescription(*_, val: string): *OrderedPushConfigDto {
        _.description = val;
        return _;
    }

    pub fn eql(other: OrderedPushConfigDto): bool {
        if (!std.mem.eql(u8, _.deliver_subject, other.deliver_subject)) { return false; }
        if (!std.mem.eql(u8, _.filter_subject, other.filter_subject)) { return false; }
        if (_.headers_only != other.headers_only) { return false; }
        if (_.idle_heartbeat_ns != other.idle_heartbeat_ns) { return false; }
        if (_.opt_start_seq != other.opt_start_seq) { return false; }
        if (!std.mem.eql(u8, _.description, other.description)) { return false; }
        return true;
    }

    pub fn validate(): !void {
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"deliver_subject\":")?;
        appendJsonStr(alloc, &out, _.deliver_subject)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"filter_subject\":")?;
        appendJsonStr(alloc, &out, _.filter_subject)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"headers_only\":")?;
        out.appendSlice(alloc, if (_.headers_only) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"idle_heartbeat_ns\":")?;
        appendJsonU64(alloc, &out, _.idle_heartbeat_ns as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"opt_start_seq\":")?;
        appendJsonU64(alloc, &out, _.opt_start_seq as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"description\":")?;
        appendJsonStr(alloc, &out, _.description)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct FlowControlState {
    pub fc_subject: string = "";
    pub sent_acks: u64 = 0;
    pub pending_bytes: u64 = 0;
    pub max_pending_bytes: u64 = 67108864;
    pub paused: bool = false;

    pub static fn init(): FlowControlState {
        return FlowControlState{};
    }

    pub fn withFcSubject(*_, val: string): *FlowControlState {
        _.fc_subject = val;
        return _;
    }

    pub fn withSentAcks(*_, val: u64): *FlowControlState {
        _.sent_acks = val;
        return _;
    }

    pub fn withPendingBytes(*_, val: u64): *FlowControlState {
        _.pending_bytes = val;
        return _;
    }

    pub fn withMaxPendingBytes(*_, val: u64): *FlowControlState {
        _.max_pending_bytes = val;
        return _;
    }

    pub fn withPaused(*_, val: bool): *FlowControlState {
        _.paused = val;
        return _;
    }

    pub fn eql(other: FlowControlState): bool {
        if (!std.mem.eql(u8, _.fc_subject, other.fc_subject)) { return false; }
        if (_.sent_acks != other.sent_acks) { return false; }
        if (_.pending_bytes != other.pending_bytes) { return false; }
        if (_.max_pending_bytes != other.max_pending_bytes) { return false; }
        if (_.paused != other.paused) { return false; }
        return true;
    }

    pub fn validate(): !void {
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"fc_subject\":")?;
        appendJsonStr(alloc, &out, _.fc_subject)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"sent_acks\":")?;
        appendJsonU64(alloc, &out, _.sent_acks as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"pending_bytes\":")?;
        appendJsonU64(alloc, &out, _.pending_bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_pending_bytes\":")?;
        appendJsonU64(alloc, &out, _.max_pending_bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"paused\":")?;
        out.appendSlice(alloc, if (_.paused) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct AdvisoryConsumerMaxDeliveries {
    pub stream: string = "";
    pub consumer: string = "";
    pub stream_seq: u64 = 0;
    pub deliveries: u64 = 0;
    pub timestamp_ns: i64 = 0;

    pub static fn init(): AdvisoryConsumerMaxDeliveries {
        return AdvisoryConsumerMaxDeliveries{};
    }

    pub fn withStream(*_, val: string): *AdvisoryConsumerMaxDeliveries {
        _.stream = val;
        return _;
    }

    pub fn withConsumer(*_, val: string): *AdvisoryConsumerMaxDeliveries {
        _.consumer = val;
        return _;
    }

    pub fn withStreamSeq(*_, val: u64): *AdvisoryConsumerMaxDeliveries {
        _.stream_seq = val;
        return _;
    }

    pub fn withDeliveries(*_, val: u64): *AdvisoryConsumerMaxDeliveries {
        _.deliveries = val;
        return _;
    }

    pub fn withTimestampNs(*_, val: i64): *AdvisoryConsumerMaxDeliveries {
        _.timestamp_ns = val;
        return _;
    }

    pub fn eql(other: AdvisoryConsumerMaxDeliveries): bool {
        if (!std.mem.eql(u8, _.stream, other.stream)) { return false; }
        if (!std.mem.eql(u8, _.consumer, other.consumer)) { return false; }
        if (_.stream_seq != other.stream_seq) { return false; }
        if (_.deliveries != other.deliveries) { return false; }
        if (_.timestamp_ns != other.timestamp_ns) { return false; }
        return true;
    }

    pub fn validate(): !void {
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"stream\":")?;
        appendJsonStr(alloc, &out, _.stream)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"consumer\":")?;
        appendJsonStr(alloc, &out, _.consumer)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"stream_seq\":")?;
        appendJsonU64(alloc, &out, _.stream_seq as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"deliveries\":")?;
        appendJsonU64(alloc, &out, _.deliveries as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"timestamp_ns\":")?;
        appendJsonI64(alloc, &out, _.timestamp_ns as i64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct AdvisoryConsumerTerminated {
    pub stream: string = "";
    pub consumer: string = "";
    pub stream_seq: u64 = 0;
    pub consumer_seq: u64 = 0;
    pub reason: string = "";
    pub timestamp_ns: i64 = 0;

    pub static fn init(): AdvisoryConsumerTerminated {
        return AdvisoryConsumerTerminated{};
    }

    pub fn withStream(*_, val: string): *AdvisoryConsumerTerminated {
        _.stream = val;
        return _;
    }

    pub fn withConsumer(*_, val: string): *AdvisoryConsumerTerminated {
        _.consumer = val;
        return _;
    }

    pub fn withStreamSeq(*_, val: u64): *AdvisoryConsumerTerminated {
        _.stream_seq = val;
        return _;
    }

    pub fn withConsumerSeq(*_, val: u64): *AdvisoryConsumerTerminated {
        _.consumer_seq = val;
        return _;
    }

    pub fn withReason(*_, val: string): *AdvisoryConsumerTerminated {
        _.reason = val;
        return _;
    }

    pub fn withTimestampNs(*_, val: i64): *AdvisoryConsumerTerminated {
        _.timestamp_ns = val;
        return _;
    }

    pub fn eql(other: AdvisoryConsumerTerminated): bool {
        if (!std.mem.eql(u8, _.stream, other.stream)) { return false; }
        if (!std.mem.eql(u8, _.consumer, other.consumer)) { return false; }
        if (_.stream_seq != other.stream_seq) { return false; }
        if (_.consumer_seq != other.consumer_seq) { return false; }
        if (!std.mem.eql(u8, _.reason, other.reason)) { return false; }
        if (_.timestamp_ns != other.timestamp_ns) { return false; }
        return true;
    }

    pub fn validate(): !void {
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"stream\":")?;
        appendJsonStr(alloc, &out, _.stream)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"consumer\":")?;
        appendJsonStr(alloc, &out, _.consumer)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"stream_seq\":")?;
        appendJsonU64(alloc, &out, _.stream_seq as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"consumer_seq\":")?;
        appendJsonU64(alloc, &out, _.consumer_seq as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"reason\":")?;
        appendJsonStr(alloc, &out, _.reason)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"timestamp_ns\":")?;
        appendJsonI64(alloc, &out, _.timestamp_ns as i64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct AdvisoryStreamAction {
    pub stream: string = "";
    pub action: string = "";
    pub domain: string = "";
    pub timestamp_ns: i64 = 0;

    pub static fn init(): AdvisoryStreamAction {
        return AdvisoryStreamAction{};
    }

    pub fn withStream(*_, val: string): *AdvisoryStreamAction {
        _.stream = val;
        return _;
    }

    pub fn withAction(*_, val: string): *AdvisoryStreamAction {
        _.action = val;
        return _;
    }

    pub fn withDomain(*_, val: string): *AdvisoryStreamAction {
        _.domain = val;
        return _;
    }

    pub fn withTimestampNs(*_, val: i64): *AdvisoryStreamAction {
        _.timestamp_ns = val;
        return _;
    }

    pub fn eql(other: AdvisoryStreamAction): bool {
        if (!std.mem.eql(u8, _.stream, other.stream)) { return false; }
        if (!std.mem.eql(u8, _.action, other.action)) { return false; }
        if (!std.mem.eql(u8, _.domain, other.domain)) { return false; }
        if (_.timestamp_ns != other.timestamp_ns) { return false; }
        return true;
    }

    pub fn validate(): !void {
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"stream\":")?;
        appendJsonStr(alloc, &out, _.stream)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"action\":")?;
        appendJsonStr(alloc, &out, _.action)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"domain\":")?;
        appendJsonStr(alloc, &out, _.domain)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"timestamp_ns\":")?;
        appendJsonI64(alloc, &out, _.timestamp_ns as i64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct AdvisoryConsumerAction {
    pub stream: string = "";
    pub consumer: string = "";
    pub action: string = "";
    pub domain: string = "";
    pub timestamp_ns: i64 = 0;

    pub static fn init(): AdvisoryConsumerAction {
        return AdvisoryConsumerAction{};
    }

    pub fn withStream(*_, val: string): *AdvisoryConsumerAction {
        _.stream = val;
        return _;
    }

    pub fn withConsumer(*_, val: string): *AdvisoryConsumerAction {
        _.consumer = val;
        return _;
    }

    pub fn withAction(*_, val: string): *AdvisoryConsumerAction {
        _.action = val;
        return _;
    }

    pub fn withDomain(*_, val: string): *AdvisoryConsumerAction {
        _.domain = val;
        return _;
    }

    pub fn withTimestampNs(*_, val: i64): *AdvisoryConsumerAction {
        _.timestamp_ns = val;
        return _;
    }

    pub fn eql(other: AdvisoryConsumerAction): bool {
        if (!std.mem.eql(u8, _.stream, other.stream)) { return false; }
        if (!std.mem.eql(u8, _.consumer, other.consumer)) { return false; }
        if (!std.mem.eql(u8, _.action, other.action)) { return false; }
        if (!std.mem.eql(u8, _.domain, other.domain)) { return false; }
        if (_.timestamp_ns != other.timestamp_ns) { return false; }
        return true;
    }

    pub fn validate(): !void {
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"stream\":")?;
        appendJsonStr(alloc, &out, _.stream)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"consumer\":")?;
        appendJsonStr(alloc, &out, _.consumer)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"action\":")?;
        appendJsonStr(alloc, &out, _.action)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"domain\":")?;
        appendJsonStr(alloc, &out, _.domain)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"timestamp_ns\":")?;
        appendJsonI64(alloc, &out, _.timestamp_ns as i64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct AdvisoryApiAudit {
    pub server: string = "";
    pub client_id: u64 = 0;
    pub subject: string = "";
    pub account: string = "";
    pub timestamp_ns: i64 = 0;

    pub static fn init(): AdvisoryApiAudit {
        return AdvisoryApiAudit{};
    }

    pub fn withServer(*_, val: string): *AdvisoryApiAudit {
        _.server = val;
        return _;
    }

    pub fn withClientId(*_, val: u64): *AdvisoryApiAudit {
        _.client_id = val;
        return _;
    }

    pub fn withSubject(*_, val: string): *AdvisoryApiAudit {
        _.subject = val;
        return _;
    }

    pub fn withAccount(*_, val: string): *AdvisoryApiAudit {
        _.account = val;
        return _;
    }

    pub fn withTimestampNs(*_, val: i64): *AdvisoryApiAudit {
        _.timestamp_ns = val;
        return _;
    }

    pub fn eql(other: AdvisoryApiAudit): bool {
        if (!std.mem.eql(u8, _.server, other.server)) { return false; }
        if (_.client_id != other.client_id) { return false; }
        if (!std.mem.eql(u8, _.subject, other.subject)) { return false; }
        if (!std.mem.eql(u8, _.account, other.account)) { return false; }
        if (_.timestamp_ns != other.timestamp_ns) { return false; }
        return true;
    }

    pub fn validate(): !void {
        if (_.subject.len == 0) { return NatsErr.InvalidSubject; }
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"server\":")?;
        appendJsonStr(alloc, &out, _.server)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"client_id\":")?;
        appendJsonU64(alloc, &out, _.client_id as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"subject\":")?;
        appendJsonStr(alloc, &out, _.subject)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"account\":")?;
        appendJsonStr(alloc, &out, _.account)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"timestamp_ns\":")?;
        appendJsonI64(alloc, &out, _.timestamp_ns as i64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct AdvisorySnapshotComplete {
    pub stream: string = "";
    pub num_blks: u64 = 0;
    pub blk_size: u64 = 0;
    pub timestamp_ns: i64 = 0;

    pub static fn init(): AdvisorySnapshotComplete {
        return AdvisorySnapshotComplete{};
    }

    pub fn withStream(*_, val: string): *AdvisorySnapshotComplete {
        _.stream = val;
        return _;
    }

    pub fn withNumBlks(*_, val: u64): *AdvisorySnapshotComplete {
        _.num_blks = val;
        return _;
    }

    pub fn withBlkSize(*_, val: u64): *AdvisorySnapshotComplete {
        _.blk_size = val;
        return _;
    }

    pub fn withTimestampNs(*_, val: i64): *AdvisorySnapshotComplete {
        _.timestamp_ns = val;
        return _;
    }

    pub fn eql(other: AdvisorySnapshotComplete): bool {
        if (!std.mem.eql(u8, _.stream, other.stream)) { return false; }
        if (_.num_blks != other.num_blks) { return false; }
        if (_.blk_size != other.blk_size) { return false; }
        if (_.timestamp_ns != other.timestamp_ns) { return false; }
        return true;
    }

    pub fn validate(): !void {
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"stream\":")?;
        appendJsonStr(alloc, &out, _.stream)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"num_blks\":")?;
        appendJsonU64(alloc, &out, _.num_blks as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"blk_size\":")?;
        appendJsonU64(alloc, &out, _.blk_size as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"timestamp_ns\":")?;
        appendJsonI64(alloc, &out, _.timestamp_ns as i64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct AdvisoryRestoreComplete {
    pub stream: string = "";
    pub bytes: u64 = 0;
    pub start_ns: i64 = 0;
    pub end_ns: i64 = 0;

    pub static fn init(): AdvisoryRestoreComplete {
        return AdvisoryRestoreComplete{};
    }

    pub fn withStream(*_, val: string): *AdvisoryRestoreComplete {
        _.stream = val;
        return _;
    }

    pub fn withBytes(*_, val: u64): *AdvisoryRestoreComplete {
        _.bytes = val;
        return _;
    }

    pub fn withStartNs(*_, val: i64): *AdvisoryRestoreComplete {
        _.start_ns = val;
        return _;
    }

    pub fn withEndNs(*_, val: i64): *AdvisoryRestoreComplete {
        _.end_ns = val;
        return _;
    }

    pub fn eql(other: AdvisoryRestoreComplete): bool {
        if (!std.mem.eql(u8, _.stream, other.stream)) { return false; }
        if (_.bytes != other.bytes) { return false; }
        if (_.start_ns != other.start_ns) { return false; }
        if (_.end_ns != other.end_ns) { return false; }
        return true;
    }

    pub fn validate(): !void {
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"stream\":")?;
        appendJsonStr(alloc, &out, _.stream)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"bytes\":")?;
        appendJsonU64(alloc, &out, _.bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"start_ns\":")?;
        appendJsonI64(alloc, &out, _.start_ns as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"end_ns\":")?;
        appendJsonI64(alloc, &out, _.end_ns as i64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

