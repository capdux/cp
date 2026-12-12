// JetStream Ordered Consumer Sequence Tracker, Auto-Reset FSM, Ack Batcher, and Flow Control Window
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

pub struct OrderedConsumerState {
    pub stream_name: string = "";
    pub current_consumer: string = "";
    pub expected_consumer_seq: u64 = 1;
    pub last_stream_seq: u64 = 0;
    pub reset_count: u64 = 0;
    pub max_resets: u64 = 10;
    pub missed_heartbeats: usize = 0;
    pub active: bool = true;

    pub static fn init(): OrderedConsumerState { return OrderedConsumerState{}; }

    pub fn setStreamName(*_, val: string): *OrderedConsumerState {
        _.stream_name = val;
        return _;
    }

    pub fn getStreamName(): string {
        return _.stream_name;
    }

    pub fn setCurrentConsumer(*_, val: string): *OrderedConsumerState {
        _.current_consumer = val;
        return _;
    }

    pub fn getCurrentConsumer(): string {
        return _.current_consumer;
    }

    pub fn setExpectedConsumerSeq(*_, val: u64): *OrderedConsumerState {
        _.expected_consumer_seq = val;
        return _;
    }

    pub fn getExpectedConsumerSeq(): u64 {
        return _.expected_consumer_seq;
    }

    pub fn setLastStreamSeq(*_, val: u64): *OrderedConsumerState {
        _.last_stream_seq = val;
        return _;
    }

    pub fn getLastStreamSeq(): u64 {
        return _.last_stream_seq;
    }

    pub fn setResetCount(*_, val: u64): *OrderedConsumerState {
        _.reset_count = val;
        return _;
    }

    pub fn getResetCount(): u64 {
        return _.reset_count;
    }

    pub fn setMaxResets(*_, val: u64): *OrderedConsumerState {
        _.max_resets = val;
        return _;
    }

    pub fn getMaxResets(): u64 {
        return _.max_resets;
    }

    pub fn setMissedHeartbeats(*_, val: usize): *OrderedConsumerState {
        _.missed_heartbeats = val;
        return _;
    }

    pub fn getMissedHeartbeats(): usize {
        return _.missed_heartbeats;
    }

    pub fn setActive(*_, val: bool): *OrderedConsumerState {
        _.active = val;
        return _;
    }

    pub fn getActive(): bool {
        return _.active;
    }

    pub fn reset(*_) {
        _.stream_name = "";
        _.current_consumer = "";
        _.expected_consumer_seq = 1;
        _.last_stream_seq = 0;
        _.reset_count = 0;
        _.max_resets = 10;
        _.missed_heartbeats = 0;
        _.active = true;
    }

    pub fn eql(other: OrderedConsumerState): bool {
        if (!std.mem.eql(u8, _.stream_name, other.stream_name)) { return false; }
        if (!std.mem.eql(u8, _.current_consumer, other.current_consumer)) { return false; }
        if (_.expected_consumer_seq != other.expected_consumer_seq) { return false; }
        if (_.last_stream_seq != other.last_stream_seq) { return false; }
        if (_.reset_count != other.reset_count) { return false; }
        if (_.max_resets != other.max_resets) { return false; }
        if (_.missed_heartbeats != other.missed_heartbeats) { return false; }
        if (_.active != other.active) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"stream_name\":")?;
        pushJsonStr(alloc, &out, _.stream_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"current_consumer\":")?;
        pushJsonStr(alloc, &out, _.current_consumer)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"expected_consumer_seq\":")?;
        pushJsonU64(alloc, &out, _.expected_consumer_seq as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"last_stream_seq\":")?;
        pushJsonU64(alloc, &out, _.last_stream_seq as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"reset_count\":")?;
        pushJsonU64(alloc, &out, _.reset_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_resets\":")?;
        pushJsonU64(alloc, &out, _.max_resets as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"missed_heartbeats\":")?;
        pushJsonU64(alloc, &out, _.missed_heartbeats as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"active\":")?;
        out.appendSlice(alloc, if (_.active) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct AckBatchState {
    pub max_batch: usize = 100;
    pub pending_acks: usize = 0;
    pub flushed_acks: u64 = 0;
    pub failed_acks: u64 = 0;
    pub flush_interval_ms: u64 = 100;
    pub double_ack: bool = false;

    pub static fn init(): AckBatchState { return AckBatchState{}; }

    pub fn setMaxBatch(*_, val: usize): *AckBatchState {
        _.max_batch = val;
        return _;
    }

    pub fn getMaxBatch(): usize {
        return _.max_batch;
    }

    pub fn setPendingAcks(*_, val: usize): *AckBatchState {
        _.pending_acks = val;
        return _;
    }

    pub fn getPendingAcks(): usize {
        return _.pending_acks;
    }

    pub fn setFlushedAcks(*_, val: u64): *AckBatchState {
        _.flushed_acks = val;
        return _;
    }

    pub fn getFlushedAcks(): u64 {
        return _.flushed_acks;
    }

    pub fn setFailedAcks(*_, val: u64): *AckBatchState {
        _.failed_acks = val;
        return _;
    }

    pub fn getFailedAcks(): u64 {
        return _.failed_acks;
    }

    pub fn setFlushIntervalMs(*_, val: u64): *AckBatchState {
        _.flush_interval_ms = val;
        return _;
    }

    pub fn getFlushIntervalMs(): u64 {
        return _.flush_interval_ms;
    }

    pub fn setDoubleAck(*_, val: bool): *AckBatchState {
        _.double_ack = val;
        return _;
    }

    pub fn getDoubleAck(): bool {
        return _.double_ack;
    }

    pub fn reset(*_) {
        _.max_batch = 100;
        _.pending_acks = 0;
        _.flushed_acks = 0;
        _.failed_acks = 0;
        _.flush_interval_ms = 100;
        _.double_ack = false;
    }

    pub fn eql(other: AckBatchState): bool {
        if (_.max_batch != other.max_batch) { return false; }
        if (_.pending_acks != other.pending_acks) { return false; }
        if (_.flushed_acks != other.flushed_acks) { return false; }
        if (_.failed_acks != other.failed_acks) { return false; }
        if (_.flush_interval_ms != other.flush_interval_ms) { return false; }
        if (_.double_ack != other.double_ack) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"max_batch\":")?;
        pushJsonU64(alloc, &out, _.max_batch as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"pending_acks\":")?;
        pushJsonU64(alloc, &out, _.pending_acks as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"flushed_acks\":")?;
        pushJsonU64(alloc, &out, _.flushed_acks as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"failed_acks\":")?;
        pushJsonU64(alloc, &out, _.failed_acks as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"flush_interval_ms\":")?;
        pushJsonU64(alloc, &out, _.flush_interval_ms as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"double_ack\":")?;
        out.appendSlice(alloc, if (_.double_ack) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct RedeliveryPolicy {
    pub max_deliver: i64 = 5;
    pub base_backoff_ms: u64 = 500;
    pub max_backoff_ms: u64 = 30000;
    pub jitter_pct: u8 = 10;
    pub ack_wait_ms: u64 = 30000;

    pub static fn init(): RedeliveryPolicy { return RedeliveryPolicy{}; }

    pub fn setMaxDeliver(*_, val: i64): *RedeliveryPolicy {
        _.max_deliver = val;
        return _;
    }

    pub fn getMaxDeliver(): i64 {
        return _.max_deliver;
    }

    pub fn setBaseBackoffMs(*_, val: u64): *RedeliveryPolicy {
        _.base_backoff_ms = val;
        return _;
    }

    pub fn getBaseBackoffMs(): u64 {
        return _.base_backoff_ms;
    }

    pub fn setMaxBackoffMs(*_, val: u64): *RedeliveryPolicy {
        _.max_backoff_ms = val;
        return _;
    }

    pub fn getMaxBackoffMs(): u64 {
        return _.max_backoff_ms;
    }

    pub fn setJitterPct(*_, val: u8): *RedeliveryPolicy {
        _.jitter_pct = val;
        return _;
    }

    pub fn getJitterPct(): u8 {
        return _.jitter_pct;
    }

    pub fn setAckWaitMs(*_, val: u64): *RedeliveryPolicy {
        _.ack_wait_ms = val;
        return _;
    }

    pub fn getAckWaitMs(): u64 {
        return _.ack_wait_ms;
    }

    pub fn reset(*_) {
        _.max_deliver = 5;
        _.base_backoff_ms = 500;
        _.max_backoff_ms = 30000;
        _.jitter_pct = 10;
        _.ack_wait_ms = 30000;
    }

    pub fn eql(other: RedeliveryPolicy): bool {
        if (_.max_deliver != other.max_deliver) { return false; }
        if (_.base_backoff_ms != other.base_backoff_ms) { return false; }
        if (_.max_backoff_ms != other.max_backoff_ms) { return false; }
        if (_.jitter_pct != other.jitter_pct) { return false; }
        if (_.ack_wait_ms != other.ack_wait_ms) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"max_deliver\":")?;
        pushJsonI64(alloc, &out, _.max_deliver as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"base_backoff_ms\":")?;
        pushJsonU64(alloc, &out, _.base_backoff_ms as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_backoff_ms\":")?;
        pushJsonU64(alloc, &out, _.max_backoff_ms as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"jitter_pct\":")?;
        pushJsonU64(alloc, &out, _.jitter_pct as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"ack_wait_ms\":")?;
        pushJsonU64(alloc, &out, _.ack_wait_ms as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct FlowControlWindow {
    pub window_bytes: u64 = 67108864;
    pub in_flight_bytes: u64 = 0;
    pub in_flight_msgs: u64 = 0;
    pub max_in_flight_msgs: u64 = 1000;
    pub fc_replies_sent: u64 = 0;
    pub throttled: bool = false;

    pub static fn init(): FlowControlWindow { return FlowControlWindow{}; }

    pub fn setWindowBytes(*_, val: u64): *FlowControlWindow {
        _.window_bytes = val;
        return _;
    }

    pub fn getWindowBytes(): u64 {
        return _.window_bytes;
    }

    pub fn setInFlightBytes(*_, val: u64): *FlowControlWindow {
        _.in_flight_bytes = val;
        return _;
    }

    pub fn getInFlightBytes(): u64 {
        return _.in_flight_bytes;
    }

    pub fn setInFlightMsgs(*_, val: u64): *FlowControlWindow {
        _.in_flight_msgs = val;
        return _;
    }

    pub fn getInFlightMsgs(): u64 {
        return _.in_flight_msgs;
    }

    pub fn setMaxInFlightMsgs(*_, val: u64): *FlowControlWindow {
        _.max_in_flight_msgs = val;
        return _;
    }

    pub fn getMaxInFlightMsgs(): u64 {
        return _.max_in_flight_msgs;
    }

    pub fn setFcRepliesSent(*_, val: u64): *FlowControlWindow {
        _.fc_replies_sent = val;
        return _;
    }

    pub fn getFcRepliesSent(): u64 {
        return _.fc_replies_sent;
    }

    pub fn setThrottled(*_, val: bool): *FlowControlWindow {
        _.throttled = val;
        return _;
    }

    pub fn getThrottled(): bool {
        return _.throttled;
    }

    pub fn reset(*_) {
        _.window_bytes = 67108864;
        _.in_flight_bytes = 0;
        _.in_flight_msgs = 0;
        _.max_in_flight_msgs = 1000;
        _.fc_replies_sent = 0;
        _.throttled = false;
    }

    pub fn eql(other: FlowControlWindow): bool {
        if (_.window_bytes != other.window_bytes) { return false; }
        if (_.in_flight_bytes != other.in_flight_bytes) { return false; }
        if (_.in_flight_msgs != other.in_flight_msgs) { return false; }
        if (_.max_in_flight_msgs != other.max_in_flight_msgs) { return false; }
        if (_.fc_replies_sent != other.fc_replies_sent) { return false; }
        if (_.throttled != other.throttled) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"window_bytes\":")?;
        pushJsonU64(alloc, &out, _.window_bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"in_flight_bytes\":")?;
        pushJsonU64(alloc, &out, _.in_flight_bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"in_flight_msgs\":")?;
        pushJsonU64(alloc, &out, _.in_flight_msgs as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_in_flight_msgs\":")?;
        pushJsonU64(alloc, &out, _.max_in_flight_msgs as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"fc_replies_sent\":")?;
        pushJsonU64(alloc, &out, _.fc_replies_sent as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"throttled\":")?;
        out.appendSlice(alloc, if (_.throttled) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ConsumerHealthSnapshot {
    pub stream_name: string = "";
    pub consumer_name: string = "";
    pub delivered_rate_mps: u64 = 0;
    pub ack_rate_mps: u64 = 0;
    pub pending_count: u64 = 0;
    pub redelivered_count: u64 = 0;
    pub stalled: bool = false;

    pub static fn init(): ConsumerHealthSnapshot { return ConsumerHealthSnapshot{}; }

    pub fn setStreamName(*_, val: string): *ConsumerHealthSnapshot {
        _.stream_name = val;
        return _;
    }

    pub fn getStreamName(): string {
        return _.stream_name;
    }

    pub fn setConsumerName(*_, val: string): *ConsumerHealthSnapshot {
        _.consumer_name = val;
        return _;
    }

    pub fn getConsumerName(): string {
        return _.consumer_name;
    }

    pub fn setDeliveredRateMps(*_, val: u64): *ConsumerHealthSnapshot {
        _.delivered_rate_mps = val;
        return _;
    }

    pub fn getDeliveredRateMps(): u64 {
        return _.delivered_rate_mps;
    }

    pub fn setAckRateMps(*_, val: u64): *ConsumerHealthSnapshot {
        _.ack_rate_mps = val;
        return _;
    }

    pub fn getAckRateMps(): u64 {
        return _.ack_rate_mps;
    }

    pub fn setPendingCount(*_, val: u64): *ConsumerHealthSnapshot {
        _.pending_count = val;
        return _;
    }

    pub fn getPendingCount(): u64 {
        return _.pending_count;
    }

    pub fn setRedeliveredCount(*_, val: u64): *ConsumerHealthSnapshot {
        _.redelivered_count = val;
        return _;
    }

    pub fn getRedeliveredCount(): u64 {
        return _.redelivered_count;
    }

    pub fn setStalled(*_, val: bool): *ConsumerHealthSnapshot {
        _.stalled = val;
        return _;
    }

    pub fn getStalled(): bool {
        return _.stalled;
    }

    pub fn reset(*_) {
        _.stream_name = "";
        _.consumer_name = "";
        _.delivered_rate_mps = 0;
        _.ack_rate_mps = 0;
        _.pending_count = 0;
        _.redelivered_count = 0;
        _.stalled = false;
    }

    pub fn eql(other: ConsumerHealthSnapshot): bool {
        if (!std.mem.eql(u8, _.stream_name, other.stream_name)) { return false; }
        if (!std.mem.eql(u8, _.consumer_name, other.consumer_name)) { return false; }
        if (_.delivered_rate_mps != other.delivered_rate_mps) { return false; }
        if (_.ack_rate_mps != other.ack_rate_mps) { return false; }
        if (_.pending_count != other.pending_count) { return false; }
        if (_.redelivered_count != other.redelivered_count) { return false; }
        if (_.stalled != other.stalled) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"stream_name\":")?;
        pushJsonStr(alloc, &out, _.stream_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"consumer_name\":")?;
        pushJsonStr(alloc, &out, _.consumer_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"delivered_rate_mps\":")?;
        pushJsonU64(alloc, &out, _.delivered_rate_mps as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"ack_rate_mps\":")?;
        pushJsonU64(alloc, &out, _.ack_rate_mps as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"pending_count\":")?;
        pushJsonU64(alloc, &out, _.pending_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"redelivered_count\":")?;
        pushJsonU64(alloc, &out, _.redelivered_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"stalled\":")?;
        out.appendSlice(alloc, if (_.stalled) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct PriorityGroupState {
    pub group_name: string = "";
    pub pinned_client_id: string = "";
    pub priority_level: u8 = 0;
    pub pin_ttl_ms: u64 = 60000;
    pub active: bool = true;

    pub static fn init(): PriorityGroupState { return PriorityGroupState{}; }

    pub fn setGroupName(*_, val: string): *PriorityGroupState {
        _.group_name = val;
        return _;
    }

    pub fn getGroupName(): string {
        return _.group_name;
    }

    pub fn setPinnedClientId(*_, val: string): *PriorityGroupState {
        _.pinned_client_id = val;
        return _;
    }

    pub fn getPinnedClientId(): string {
        return _.pinned_client_id;
    }

    pub fn setPriorityLevel(*_, val: u8): *PriorityGroupState {
        _.priority_level = val;
        return _;
    }

    pub fn getPriorityLevel(): u8 {
        return _.priority_level;
    }

    pub fn setPinTtlMs(*_, val: u64): *PriorityGroupState {
        _.pin_ttl_ms = val;
        return _;
    }

    pub fn getPinTtlMs(): u64 {
        return _.pin_ttl_ms;
    }

    pub fn setActive(*_, val: bool): *PriorityGroupState {
        _.active = val;
        return _;
    }

    pub fn getActive(): bool {
        return _.active;
    }

    pub fn reset(*_) {
        _.group_name = "";
        _.pinned_client_id = "";
        _.priority_level = 0;
        _.pin_ttl_ms = 60000;
        _.active = true;
    }

    pub fn eql(other: PriorityGroupState): bool {
        if (!std.mem.eql(u8, _.group_name, other.group_name)) { return false; }
        if (!std.mem.eql(u8, _.pinned_client_id, other.pinned_client_id)) { return false; }
        if (_.priority_level != other.priority_level) { return false; }
        if (_.pin_ttl_ms != other.pin_ttl_ms) { return false; }
        if (_.active != other.active) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"group_name\":")?;
        pushJsonStr(alloc, &out, _.group_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"pinned_client_id\":")?;
        pushJsonStr(alloc, &out, _.pinned_client_id)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"priority_level\":")?;
        pushJsonU64(alloc, &out, _.priority_level as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"pin_ttl_ms\":")?;
        pushJsonU64(alloc, &out, _.pin_ttl_ms as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"active\":")?;
        out.appendSlice(alloc, if (_.active) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ConsumerMetricsCounters {
    pub fetched_batches: u64 = 0;
    pub fetched_msgs: u64 = 0;
    pub acked_msgs: u64 = 0;
    pub naked_msgs: u64 = 0;
    pub termed_msgs: u64 = 0;
    pub progress_pings: u64 = 0;
    pub heartbeat_timeouts: u64 = 0;
    pub resets: u64 = 0;

    pub static fn init(): ConsumerMetricsCounters { return ConsumerMetricsCounters{}; }

    pub fn setFetchedBatches(*_, val: u64): *ConsumerMetricsCounters {
        _.fetched_batches = val;
        return _;
    }

    pub fn getFetchedBatches(): u64 {
        return _.fetched_batches;
    }

    pub fn setFetchedMsgs(*_, val: u64): *ConsumerMetricsCounters {
        _.fetched_msgs = val;
        return _;
    }

    pub fn getFetchedMsgs(): u64 {
        return _.fetched_msgs;
    }

    pub fn setAckedMsgs(*_, val: u64): *ConsumerMetricsCounters {
        _.acked_msgs = val;
        return _;
    }

    pub fn getAckedMsgs(): u64 {
        return _.acked_msgs;
    }

    pub fn setNakedMsgs(*_, val: u64): *ConsumerMetricsCounters {
        _.naked_msgs = val;
        return _;
    }

    pub fn getNakedMsgs(): u64 {
        return _.naked_msgs;
    }

    pub fn setTermedMsgs(*_, val: u64): *ConsumerMetricsCounters {
        _.termed_msgs = val;
        return _;
    }

    pub fn getTermedMsgs(): u64 {
        return _.termed_msgs;
    }

    pub fn setProgressPings(*_, val: u64): *ConsumerMetricsCounters {
        _.progress_pings = val;
        return _;
    }

    pub fn getProgressPings(): u64 {
        return _.progress_pings;
    }

    pub fn setHeartbeatTimeouts(*_, val: u64): *ConsumerMetricsCounters {
        _.heartbeat_timeouts = val;
        return _;
    }

    pub fn getHeartbeatTimeouts(): u64 {
        return _.heartbeat_timeouts;
    }

    pub fn setResets(*_, val: u64): *ConsumerMetricsCounters {
        _.resets = val;
        return _;
    }

    pub fn getResets(): u64 {
        return _.resets;
    }

    pub fn reset(*_) {
        _.fetched_batches = 0;
        _.fetched_msgs = 0;
        _.acked_msgs = 0;
        _.naked_msgs = 0;
        _.termed_msgs = 0;
        _.progress_pings = 0;
        _.heartbeat_timeouts = 0;
        _.resets = 0;
    }

    pub fn eql(other: ConsumerMetricsCounters): bool {
        if (_.fetched_batches != other.fetched_batches) { return false; }
        if (_.fetched_msgs != other.fetched_msgs) { return false; }
        if (_.acked_msgs != other.acked_msgs) { return false; }
        if (_.naked_msgs != other.naked_msgs) { return false; }
        if (_.termed_msgs != other.termed_msgs) { return false; }
        if (_.progress_pings != other.progress_pings) { return false; }
        if (_.heartbeat_timeouts != other.heartbeat_timeouts) { return false; }
        if (_.resets != other.resets) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"fetched_batches\":")?;
        pushJsonU64(alloc, &out, _.fetched_batches as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"fetched_msgs\":")?;
        pushJsonU64(alloc, &out, _.fetched_msgs as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"acked_msgs\":")?;
        pushJsonU64(alloc, &out, _.acked_msgs as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"naked_msgs\":")?;
        pushJsonU64(alloc, &out, _.naked_msgs as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"termed_msgs\":")?;
        pushJsonU64(alloc, &out, _.termed_msgs as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"progress_pings\":")?;
        pushJsonU64(alloc, &out, _.progress_pings as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"heartbeat_timeouts\":")?;
        pushJsonU64(alloc, &out, _.heartbeat_timeouts as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"resets\":")?;
        pushJsonU64(alloc, &out, _.resets as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct StreamConsumerBinding {
    pub stream_name: string = "";
    pub consumer_name: string = "";
    pub durable: bool = true;
    pub is_pull: bool = true;
    pub filter_subject: string = "";
    pub created_ns: i64 = 0;

    pub static fn init(): StreamConsumerBinding { return StreamConsumerBinding{}; }

    pub fn setStreamName(*_, val: string): *StreamConsumerBinding {
        _.stream_name = val;
        return _;
    }

    pub fn getStreamName(): string {
        return _.stream_name;
    }

    pub fn setConsumerName(*_, val: string): *StreamConsumerBinding {
        _.consumer_name = val;
        return _;
    }

    pub fn getConsumerName(): string {
        return _.consumer_name;
    }

    pub fn setDurable(*_, val: bool): *StreamConsumerBinding {
        _.durable = val;
        return _;
    }

    pub fn getDurable(): bool {
        return _.durable;
    }

    pub fn setIsPull(*_, val: bool): *StreamConsumerBinding {
        _.is_pull = val;
        return _;
    }

    pub fn getIsPull(): bool {
        return _.is_pull;
    }

    pub fn setFilterSubject(*_, val: string): *StreamConsumerBinding {
        _.filter_subject = val;
        return _;
    }

    pub fn getFilterSubject(): string {
        return _.filter_subject;
    }

    pub fn setCreatedNs(*_, val: i64): *StreamConsumerBinding {
        _.created_ns = val;
        return _;
    }

    pub fn getCreatedNs(): i64 {
        return _.created_ns;
    }

    pub fn reset(*_) {
        _.stream_name = "";
        _.consumer_name = "";
        _.durable = true;
        _.is_pull = true;
        _.filter_subject = "";
        _.created_ns = 0;
    }

    pub fn eql(other: StreamConsumerBinding): bool {
        if (!std.mem.eql(u8, _.stream_name, other.stream_name)) { return false; }
        if (!std.mem.eql(u8, _.consumer_name, other.consumer_name)) { return false; }
        if (_.durable != other.durable) { return false; }
        if (_.is_pull != other.is_pull) { return false; }
        if (!std.mem.eql(u8, _.filter_subject, other.filter_subject)) { return false; }
        if (_.created_ns != other.created_ns) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"stream_name\":")?;
        pushJsonStr(alloc, &out, _.stream_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"consumer_name\":")?;
        pushJsonStr(alloc, &out, _.consumer_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"durable\":")?;
        out.appendSlice(alloc, if (_.durable) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"is_pull\":")?;
        out.appendSlice(alloc, if (_.is_pull) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"filter_subject\":")?;
        pushJsonStr(alloc, &out, _.filter_subject)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"created_ns\":")?;
        pushJsonI64(alloc, &out, _.created_ns as i64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

