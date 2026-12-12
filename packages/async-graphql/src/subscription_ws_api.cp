// GraphQL Subscriptions & WebSocket Protocol FSM (graphql-transport-ws & graphql-ws)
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

pub struct WsSessionConfig {
    pub protocol: string = "graphql-transport-ws";
    pub init_timeout_ms: u64 = 10000;
    pub keepalive_ms: u64 = 30000;
    pub max_subscriptions: usize = 64;

    pub static fn init(): WsSessionConfig { return WsSessionConfig{}; }

    pub fn withProtocol(*_, val: string): *WsSessionConfig {
        _.protocol = val;
        return _;
    }

    pub fn getProtocol(): string {
        return _.protocol;
    }

    pub fn withInitTimeoutMs(*_, val: u64): *WsSessionConfig {
        _.init_timeout_ms = val;
        return _;
    }

    pub fn getInitTimeoutMs(): u64 {
        return _.init_timeout_ms;
    }

    pub fn withKeepaliveMs(*_, val: u64): *WsSessionConfig {
        _.keepalive_ms = val;
        return _;
    }

    pub fn getKeepaliveMs(): u64 {
        return _.keepalive_ms;
    }

    pub fn withMaxSubscriptions(*_, val: usize): *WsSessionConfig {
        _.max_subscriptions = val;
        return _;
    }

    pub fn getMaxSubscriptions(): usize {
        return _.max_subscriptions;
    }

    pub fn reset(*_) {
        _.protocol = "graphql-transport-ws";
        _.init_timeout_ms = 10000;
        _.keepalive_ms = 30000;
        _.max_subscriptions = 64;
    }

    pub fn eql(other: WsSessionConfig): bool {
        if (!std.mem.eql(u8, _.protocol, other.protocol)) { return false; }
        if (_.init_timeout_ms != other.init_timeout_ms) { return false; }
        if (_.keepalive_ms != other.keepalive_ms) { return false; }
        if (_.max_subscriptions != other.max_subscriptions) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"protocol\":")?;
        appendEscapedJsonString(alloc, &out, _.protocol)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"init_timeout_ms\":")?;
        pushGqlU64(alloc, &out, _.init_timeout_ms as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"keepalive_ms\":")?;
        pushGqlU64(alloc, &out, _.keepalive_ms as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_subscriptions\":")?;
        pushGqlU64(alloc, &out, _.max_subscriptions as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct WsSessionState {
    pub initialized: bool = false;
    pub closed: bool = false;
    pub active_subs: usize = 0;
    pub messages_in: u64 = 0;
    pub messages_out: u64 = 0;
    pub pings_sent: u64 = 0;
    pub pongs_recv: u64 = 0;

    pub static fn init(): WsSessionState { return WsSessionState{}; }

    pub fn withInitialized(*_, val: bool): *WsSessionState {
        _.initialized = val;
        return _;
    }

    pub fn getInitialized(): bool {
        return _.initialized;
    }

    pub fn withClosed(*_, val: bool): *WsSessionState {
        _.closed = val;
        return _;
    }

    pub fn getClosed(): bool {
        return _.closed;
    }

    pub fn withActiveSubs(*_, val: usize): *WsSessionState {
        _.active_subs = val;
        return _;
    }

    pub fn getActiveSubs(): usize {
        return _.active_subs;
    }

    pub fn withMessagesIn(*_, val: u64): *WsSessionState {
        _.messages_in = val;
        return _;
    }

    pub fn getMessagesIn(): u64 {
        return _.messages_in;
    }

    pub fn withMessagesOut(*_, val: u64): *WsSessionState {
        _.messages_out = val;
        return _;
    }

    pub fn getMessagesOut(): u64 {
        return _.messages_out;
    }

    pub fn withPingsSent(*_, val: u64): *WsSessionState {
        _.pings_sent = val;
        return _;
    }

    pub fn getPingsSent(): u64 {
        return _.pings_sent;
    }

    pub fn withPongsRecv(*_, val: u64): *WsSessionState {
        _.pongs_recv = val;
        return _;
    }

    pub fn getPongsRecv(): u64 {
        return _.pongs_recv;
    }

    pub fn reset(*_) {
        _.initialized = false;
        _.closed = false;
        _.active_subs = 0;
        _.messages_in = 0;
        _.messages_out = 0;
        _.pings_sent = 0;
        _.pongs_recv = 0;
    }

    pub fn eql(other: WsSessionState): bool {
        if (_.initialized != other.initialized) { return false; }
        if (_.closed != other.closed) { return false; }
        if (_.active_subs != other.active_subs) { return false; }
        if (_.messages_in != other.messages_in) { return false; }
        if (_.messages_out != other.messages_out) { return false; }
        if (_.pings_sent != other.pings_sent) { return false; }
        if (_.pongs_recv != other.pongs_recv) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"initialized\":")?;
        out.appendSlice(alloc, if (_.initialized) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"closed\":")?;
        out.appendSlice(alloc, if (_.closed) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"active_subs\":")?;
        pushGqlU64(alloc, &out, _.active_subs as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"messages_in\":")?;
        pushGqlU64(alloc, &out, _.messages_in as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"messages_out\":")?;
        pushGqlU64(alloc, &out, _.messages_out as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"pings_sent\":")?;
        pushGqlU64(alloc, &out, _.pings_sent as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"pongs_recv\":")?;
        pushGqlU64(alloc, &out, _.pongs_recv as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ActiveSubscriptionMeta {
    pub id: string = "";
    pub operation_name: string = "";
    pub events_emitted: u64 = 0;
    pub errors_emitted: u64 = 0;
    pub completed: bool = false;

    pub static fn init(): ActiveSubscriptionMeta { return ActiveSubscriptionMeta{}; }

    pub fn withId(*_, val: string): *ActiveSubscriptionMeta {
        _.id = val;
        return _;
    }

    pub fn getId(): string {
        return _.id;
    }

    pub fn withOperationName(*_, val: string): *ActiveSubscriptionMeta {
        _.operation_name = val;
        return _;
    }

    pub fn getOperationName(): string {
        return _.operation_name;
    }

    pub fn withEventsEmitted(*_, val: u64): *ActiveSubscriptionMeta {
        _.events_emitted = val;
        return _;
    }

    pub fn getEventsEmitted(): u64 {
        return _.events_emitted;
    }

    pub fn withErrorsEmitted(*_, val: u64): *ActiveSubscriptionMeta {
        _.errors_emitted = val;
        return _;
    }

    pub fn getErrorsEmitted(): u64 {
        return _.errors_emitted;
    }

    pub fn withCompleted(*_, val: bool): *ActiveSubscriptionMeta {
        _.completed = val;
        return _;
    }

    pub fn getCompleted(): bool {
        return _.completed;
    }

    pub fn reset(*_) {
        _.id = "";
        _.operation_name = "";
        _.events_emitted = 0;
        _.errors_emitted = 0;
        _.completed = false;
    }

    pub fn eql(other: ActiveSubscriptionMeta): bool {
        if (!std.mem.eql(u8, _.id, other.id)) { return false; }
        if (!std.mem.eql(u8, _.operation_name, other.operation_name)) { return false; }
        if (_.events_emitted != other.events_emitted) { return false; }
        if (_.errors_emitted != other.errors_emitted) { return false; }
        if (_.completed != other.completed) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"id\":")?;
        appendEscapedJsonString(alloc, &out, _.id)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"operation_name\":")?;
        appendEscapedJsonString(alloc, &out, _.operation_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"events_emitted\":")?;
        pushGqlU64(alloc, &out, _.events_emitted as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"errors_emitted\":")?;
        pushGqlU64(alloc, &out, _.errors_emitted as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"completed\":")?;
        out.appendSlice(alloc, if (_.completed) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct WsCloseReason {
    pub code: u16 = 1000;
    pub reason: string = "Normal Closure";
    pub protocol_error: bool = false;

    pub static fn init(): WsCloseReason { return WsCloseReason{}; }

    pub fn withCode(*_, val: u16): *WsCloseReason {
        _.code = val;
        return _;
    }

    pub fn getCode(): u16 {
        return _.code;
    }

    pub fn withReason(*_, val: string): *WsCloseReason {
        _.reason = val;
        return _;
    }

    pub fn getReason(): string {
        return _.reason;
    }

    pub fn withProtocolError(*_, val: bool): *WsCloseReason {
        _.protocol_error = val;
        return _;
    }

    pub fn getProtocolError(): bool {
        return _.protocol_error;
    }

    pub fn reset(*_) {
        _.code = 1000;
        _.reason = "Normal Closure";
        _.protocol_error = false;
    }

    pub fn eql(other: WsCloseReason): bool {
        if (_.code != other.code) { return false; }
        if (!std.mem.eql(u8, _.reason, other.reason)) { return false; }
        if (_.protocol_error != other.protocol_error) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"code\":")?;
        pushGqlU64(alloc, &out, _.code as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"reason\":")?;
        appendEscapedJsonString(alloc, &out, _.reason)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"protocol_error\":")?;
        out.appendSlice(alloc, if (_.protocol_error) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct SubscriptionEventMeta {
    pub sub_id: string = "";
    pub seq: u64 = 0;
    pub payload_bytes: usize = 0;
    pub timestamp_ms: u64 = 0;

    pub static fn init(): SubscriptionEventMeta { return SubscriptionEventMeta{}; }

    pub fn withSubId(*_, val: string): *SubscriptionEventMeta {
        _.sub_id = val;
        return _;
    }

    pub fn getSubId(): string {
        return _.sub_id;
    }

    pub fn withSeq(*_, val: u64): *SubscriptionEventMeta {
        _.seq = val;
        return _;
    }

    pub fn getSeq(): u64 {
        return _.seq;
    }

    pub fn withPayloadBytes(*_, val: usize): *SubscriptionEventMeta {
        _.payload_bytes = val;
        return _;
    }

    pub fn getPayloadBytes(): usize {
        return _.payload_bytes;
    }

    pub fn withTimestampMs(*_, val: u64): *SubscriptionEventMeta {
        _.timestamp_ms = val;
        return _;
    }

    pub fn getTimestampMs(): u64 {
        return _.timestamp_ms;
    }

    pub fn reset(*_) {
        _.sub_id = "";
        _.seq = 0;
        _.payload_bytes = 0;
        _.timestamp_ms = 0;
    }

    pub fn eql(other: SubscriptionEventMeta): bool {
        if (!std.mem.eql(u8, _.sub_id, other.sub_id)) { return false; }
        if (_.seq != other.seq) { return false; }
        if (_.payload_bytes != other.payload_bytes) { return false; }
        if (_.timestamp_ms != other.timestamp_ms) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"sub_id\":")?;
        appendEscapedJsonString(alloc, &out, _.sub_id)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"seq\":")?;
        pushGqlU64(alloc, &out, _.seq as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"payload_bytes\":")?;
        pushGqlU64(alloc, &out, _.payload_bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"timestamp_ms\":")?;
        pushGqlU64(alloc, &out, _.timestamp_ms as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct SubscriptionFilterSpec {
    pub topic: string = "";
    pub field_name: string = "";
    pub match_value: string = "";
    pub active: bool = true;

    pub static fn init(): SubscriptionFilterSpec { return SubscriptionFilterSpec{}; }

    pub fn withTopic(*_, val: string): *SubscriptionFilterSpec {
        _.topic = val;
        return _;
    }

    pub fn getTopic(): string {
        return _.topic;
    }

    pub fn withFieldName(*_, val: string): *SubscriptionFilterSpec {
        _.field_name = val;
        return _;
    }

    pub fn getFieldName(): string {
        return _.field_name;
    }

    pub fn withMatchValue(*_, val: string): *SubscriptionFilterSpec {
        _.match_value = val;
        return _;
    }

    pub fn getMatchValue(): string {
        return _.match_value;
    }

    pub fn withActive(*_, val: bool): *SubscriptionFilterSpec {
        _.active = val;
        return _;
    }

    pub fn getActive(): bool {
        return _.active;
    }

    pub fn reset(*_) {
        _.topic = "";
        _.field_name = "";
        _.match_value = "";
        _.active = true;
    }

    pub fn eql(other: SubscriptionFilterSpec): bool {
        if (!std.mem.eql(u8, _.topic, other.topic)) { return false; }
        if (!std.mem.eql(u8, _.field_name, other.field_name)) { return false; }
        if (!std.mem.eql(u8, _.match_value, other.match_value)) { return false; }
        if (_.active != other.active) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"topic\":")?;
        appendEscapedJsonString(alloc, &out, _.topic)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"field_name\":")?;
        appendEscapedJsonString(alloc, &out, _.field_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"match_value\":")?;
        appendEscapedJsonString(alloc, &out, _.match_value)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"active\":")?;
        out.appendSlice(alloc, if (_.active) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct WsKeepAliveState {
    pub interval_ms: u64 = 30000;
    pub outstanding_pings: usize = 0;
    pub last_activity_ms: u64 = 0;
    pub timed_out: bool = false;

    pub static fn init(): WsKeepAliveState { return WsKeepAliveState{}; }

    pub fn withIntervalMs(*_, val: u64): *WsKeepAliveState {
        _.interval_ms = val;
        return _;
    }

    pub fn getIntervalMs(): u64 {
        return _.interval_ms;
    }

    pub fn withOutstandingPings(*_, val: usize): *WsKeepAliveState {
        _.outstanding_pings = val;
        return _;
    }

    pub fn getOutstandingPings(): usize {
        return _.outstanding_pings;
    }

    pub fn withLastActivityMs(*_, val: u64): *WsKeepAliveState {
        _.last_activity_ms = val;
        return _;
    }

    pub fn getLastActivityMs(): u64 {
        return _.last_activity_ms;
    }

    pub fn withTimedOut(*_, val: bool): *WsKeepAliveState {
        _.timed_out = val;
        return _;
    }

    pub fn getTimedOut(): bool {
        return _.timed_out;
    }

    pub fn reset(*_) {
        _.interval_ms = 30000;
        _.outstanding_pings = 0;
        _.last_activity_ms = 0;
        _.timed_out = false;
    }

    pub fn eql(other: WsKeepAliveState): bool {
        if (_.interval_ms != other.interval_ms) { return false; }
        if (_.outstanding_pings != other.outstanding_pings) { return false; }
        if (_.last_activity_ms != other.last_activity_ms) { return false; }
        if (_.timed_out != other.timed_out) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"interval_ms\":")?;
        pushGqlU64(alloc, &out, _.interval_ms as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"outstanding_pings\":")?;
        pushGqlU64(alloc, &out, _.outstanding_pings as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"last_activity_ms\":")?;
        pushGqlU64(alloc, &out, _.last_activity_ms as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"timed_out\":")?;
        out.appendSlice(alloc, if (_.timed_out) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct SseStreamConfig {
    pub retry_ms: u64 = 3000;
    pub keepalive_secs: u64 = 15;
    pub events_sent: u64 = 0;
    pub active: bool = true;

    pub static fn init(): SseStreamConfig { return SseStreamConfig{}; }

    pub fn withRetryMs(*_, val: u64): *SseStreamConfig {
        _.retry_ms = val;
        return _;
    }

    pub fn getRetryMs(): u64 {
        return _.retry_ms;
    }

    pub fn withKeepaliveSecs(*_, val: u64): *SseStreamConfig {
        _.keepalive_secs = val;
        return _;
    }

    pub fn getKeepaliveSecs(): u64 {
        return _.keepalive_secs;
    }

    pub fn withEventsSent(*_, val: u64): *SseStreamConfig {
        _.events_sent = val;
        return _;
    }

    pub fn getEventsSent(): u64 {
        return _.events_sent;
    }

    pub fn withActive(*_, val: bool): *SseStreamConfig {
        _.active = val;
        return _;
    }

    pub fn getActive(): bool {
        return _.active;
    }

    pub fn reset(*_) {
        _.retry_ms = 3000;
        _.keepalive_secs = 15;
        _.events_sent = 0;
        _.active = true;
    }

    pub fn eql(other: SseStreamConfig): bool {
        if (_.retry_ms != other.retry_ms) { return false; }
        if (_.keepalive_secs != other.keepalive_secs) { return false; }
        if (_.events_sent != other.events_sent) { return false; }
        if (_.active != other.active) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"retry_ms\":")?;
        pushGqlU64(alloc, &out, _.retry_ms as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"keepalive_secs\":")?;
        pushGqlU64(alloc, &out, _.keepalive_secs as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"events_sent\":")?;
        pushGqlU64(alloc, &out, _.events_sent as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"active\":")?;
        out.appendSlice(alloc, if (_.active) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct SubscriptionBrokerStats {
    pub total_subscribers: usize = 0;
    pub total_topics: usize = 0;
    pub events_published: u64 = 0;
    pub events_delivered: u64 = 0;

    pub static fn init(): SubscriptionBrokerStats { return SubscriptionBrokerStats{}; }

    pub fn withTotalSubscribers(*_, val: usize): *SubscriptionBrokerStats {
        _.total_subscribers = val;
        return _;
    }

    pub fn getTotalSubscribers(): usize {
        return _.total_subscribers;
    }

    pub fn withTotalTopics(*_, val: usize): *SubscriptionBrokerStats {
        _.total_topics = val;
        return _;
    }

    pub fn getTotalTopics(): usize {
        return _.total_topics;
    }

    pub fn withEventsPublished(*_, val: u64): *SubscriptionBrokerStats {
        _.events_published = val;
        return _;
    }

    pub fn getEventsPublished(): u64 {
        return _.events_published;
    }

    pub fn withEventsDelivered(*_, val: u64): *SubscriptionBrokerStats {
        _.events_delivered = val;
        return _;
    }

    pub fn getEventsDelivered(): u64 {
        return _.events_delivered;
    }

    pub fn reset(*_) {
        _.total_subscribers = 0;
        _.total_topics = 0;
        _.events_published = 0;
        _.events_delivered = 0;
    }

    pub fn eql(other: SubscriptionBrokerStats): bool {
        if (_.total_subscribers != other.total_subscribers) { return false; }
        if (_.total_topics != other.total_topics) { return false; }
        if (_.events_published != other.events_published) { return false; }
        if (_.events_delivered != other.events_delivered) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"total_subscribers\":")?;
        pushGqlU64(alloc, &out, _.total_subscribers as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"total_topics\":")?;
        pushGqlU64(alloc, &out, _.total_topics as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"events_published\":")?;
        pushGqlU64(alloc, &out, _.events_published as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"events_delivered\":")?;
        pushGqlU64(alloc, &out, _.events_delivered as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct WsInitPayloadMeta {
    pub has_auth_token: bool = false;
    pub client_name: string = "";
    pub client_version: string = "";

    pub static fn init(): WsInitPayloadMeta { return WsInitPayloadMeta{}; }

    pub fn withHasAuthToken(*_, val: bool): *WsInitPayloadMeta {
        _.has_auth_token = val;
        return _;
    }

    pub fn getHasAuthToken(): bool {
        return _.has_auth_token;
    }

    pub fn withClientName(*_, val: string): *WsInitPayloadMeta {
        _.client_name = val;
        return _;
    }

    pub fn getClientName(): string {
        return _.client_name;
    }

    pub fn withClientVersion(*_, val: string): *WsInitPayloadMeta {
        _.client_version = val;
        return _;
    }

    pub fn getClientVersion(): string {
        return _.client_version;
    }

    pub fn reset(*_) {
        _.has_auth_token = false;
        _.client_name = "";
        _.client_version = "";
    }

    pub fn eql(other: WsInitPayloadMeta): bool {
        if (_.has_auth_token != other.has_auth_token) { return false; }
        if (!std.mem.eql(u8, _.client_name, other.client_name)) { return false; }
        if (!std.mem.eql(u8, _.client_version, other.client_version)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"has_auth_token\":")?;
        out.appendSlice(alloc, if (_.has_auth_token) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"client_name\":")?;
        appendEscapedJsonString(alloc, &out, _.client_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"client_version\":")?;
        appendEscapedJsonString(alloc, &out, _.client_version)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

