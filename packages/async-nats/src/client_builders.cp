// NATS Publish/Request/Subscribe Builders, RequestMux Config, and JetStream Publish Options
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

pub struct PublishOptionsDto {
    pub subject: string = "";
    pub reply: string = "";
    pub msg_id: string = "";
    pub expected_stream: string = "";
    pub expected_last_seq: u64 = 0;
    pub expected_last_subject_seq: u64 = 0;
    pub expected_last_msg_id: string = "";
    pub ttl_secs: u64 = 0;
    pub double_ack: bool = false;

    pub static fn init(): PublishOptionsDto {
        return PublishOptionsDto{};
    }

    pub fn withSubject(*_, val: string): *PublishOptionsDto {
        _.subject = val;
        return _;
    }

    pub fn withReply(*_, val: string): *PublishOptionsDto {
        _.reply = val;
        return _;
    }

    pub fn withMsgId(*_, val: string): *PublishOptionsDto {
        _.msg_id = val;
        return _;
    }

    pub fn withExpectedStream(*_, val: string): *PublishOptionsDto {
        _.expected_stream = val;
        return _;
    }

    pub fn withExpectedLastSeq(*_, val: u64): *PublishOptionsDto {
        _.expected_last_seq = val;
        return _;
    }

    pub fn withExpectedLastSubjectSeq(*_, val: u64): *PublishOptionsDto {
        _.expected_last_subject_seq = val;
        return _;
    }

    pub fn withExpectedLastMsgId(*_, val: string): *PublishOptionsDto {
        _.expected_last_msg_id = val;
        return _;
    }

    pub fn withTtlSecs(*_, val: u64): *PublishOptionsDto {
        _.ttl_secs = val;
        return _;
    }

    pub fn withDoubleAck(*_, val: bool): *PublishOptionsDto {
        _.double_ack = val;
        return _;
    }

    pub fn eql(other: PublishOptionsDto): bool {
        if (!std.mem.eql(u8, _.subject, other.subject)) { return false; }
        if (!std.mem.eql(u8, _.reply, other.reply)) { return false; }
        if (!std.mem.eql(u8, _.msg_id, other.msg_id)) { return false; }
        if (!std.mem.eql(u8, _.expected_stream, other.expected_stream)) { return false; }
        if (_.expected_last_seq != other.expected_last_seq) { return false; }
        if (_.expected_last_subject_seq != other.expected_last_subject_seq) { return false; }
        if (!std.mem.eql(u8, _.expected_last_msg_id, other.expected_last_msg_id)) { return false; }
        if (_.ttl_secs != other.ttl_secs) { return false; }
        if (_.double_ack != other.double_ack) { return false; }
        return true;
    }

    pub fn validate(): !void {
        if (_.subject.len == 0) { return NatsErr.InvalidSubject; }
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"subject\":")?;
        appendJsonStr(alloc, &out, _.subject)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"reply\":")?;
        appendJsonStr(alloc, &out, _.reply)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"msg_id\":")?;
        appendJsonStr(alloc, &out, _.msg_id)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"expected_stream\":")?;
        appendJsonStr(alloc, &out, _.expected_stream)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"expected_last_seq\":")?;
        appendJsonU64(alloc, &out, _.expected_last_seq as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"expected_last_subject_seq\":")?;
        appendJsonU64(alloc, &out, _.expected_last_subject_seq as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"expected_last_msg_id\":")?;
        appendJsonStr(alloc, &out, _.expected_last_msg_id)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"ttl_secs\":")?;
        appendJsonU64(alloc, &out, _.ttl_secs as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"double_ack\":")?;
        out.appendSlice(alloc, if (_.double_ack) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct RequestOptionsDto {
    pub subject: string = "";
    pub timeout_ms: u64 = 10000;
    pub inbox_prefix: string = "_INBOX";
    pub has_headers: bool = false;
    pub max_retries: usize = 0;

    pub static fn init(): RequestOptionsDto {
        return RequestOptionsDto{};
    }

    pub fn withSubject(*_, val: string): *RequestOptionsDto {
        _.subject = val;
        return _;
    }

    pub fn withTimeoutMs(*_, val: u64): *RequestOptionsDto {
        _.timeout_ms = val;
        return _;
    }

    pub fn withInboxPrefix(*_, val: string): *RequestOptionsDto {
        _.inbox_prefix = val;
        return _;
    }

    pub fn withHasHeaders(*_, val: bool): *RequestOptionsDto {
        _.has_headers = val;
        return _;
    }

    pub fn withMaxRetries(*_, val: usize): *RequestOptionsDto {
        _.max_retries = val;
        return _;
    }

    pub fn eql(other: RequestOptionsDto): bool {
        if (!std.mem.eql(u8, _.subject, other.subject)) { return false; }
        if (_.timeout_ms != other.timeout_ms) { return false; }
        if (!std.mem.eql(u8, _.inbox_prefix, other.inbox_prefix)) { return false; }
        if (_.has_headers != other.has_headers) { return false; }
        if (_.max_retries != other.max_retries) { return false; }
        return true;
    }

    pub fn validate(): !void {
        if (_.subject.len == 0) { return NatsErr.InvalidSubject; }
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"subject\":")?;
        appendJsonStr(alloc, &out, _.subject)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"timeout_ms\":")?;
        appendJsonU64(alloc, &out, _.timeout_ms as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"inbox_prefix\":")?;
        appendJsonStr(alloc, &out, _.inbox_prefix)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"has_headers\":")?;
        out.appendSlice(alloc, if (_.has_headers) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_retries\":")?;
        appendJsonU64(alloc, &out, _.max_retries as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct SubscribeOptionsDto {
    pub subject: string = "";
    pub queue_group: string = "";
    pub max_messages: u64 = 0;
    pub buffer_capacity: usize = 65536;
    pub auto_unsubscribe: bool = false;

    pub static fn init(): SubscribeOptionsDto {
        return SubscribeOptionsDto{};
    }

    pub fn withSubject(*_, val: string): *SubscribeOptionsDto {
        _.subject = val;
        return _;
    }

    pub fn withQueueGroup(*_, val: string): *SubscribeOptionsDto {
        _.queue_group = val;
        return _;
    }

    pub fn withMaxMessages(*_, val: u64): *SubscribeOptionsDto {
        _.max_messages = val;
        return _;
    }

    pub fn withBufferCapacity(*_, val: usize): *SubscribeOptionsDto {
        _.buffer_capacity = val;
        return _;
    }

    pub fn withAutoUnsubscribe(*_, val: bool): *SubscribeOptionsDto {
        _.auto_unsubscribe = val;
        return _;
    }

    pub fn eql(other: SubscribeOptionsDto): bool {
        if (!std.mem.eql(u8, _.subject, other.subject)) { return false; }
        if (!std.mem.eql(u8, _.queue_group, other.queue_group)) { return false; }
        if (_.max_messages != other.max_messages) { return false; }
        if (_.buffer_capacity != other.buffer_capacity) { return false; }
        if (_.auto_unsubscribe != other.auto_unsubscribe) { return false; }
        return true;
    }

    pub fn validate(): !void {
        if (_.subject.len == 0) { return NatsErr.InvalidSubject; }
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"subject\":")?;
        appendJsonStr(alloc, &out, _.subject)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"queue_group\":")?;
        appendJsonStr(alloc, &out, _.queue_group)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_messages\":")?;
        appendJsonU64(alloc, &out, _.max_messages as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"buffer_capacity\":")?;
        appendJsonU64(alloc, &out, _.buffer_capacity as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"auto_unsubscribe\":")?;
        out.appendSlice(alloc, if (_.auto_unsubscribe) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct RequestMuxState {
    pub inbox_prefix: string = "_INBOX";
    pub active_requests: usize = 0;
    pub total_requests: u64 = 0;
    pub total_timeouts: u64 = 0;
    pub total_no_responders: u64 = 0;
    pub wildcard_sid: u64 = 0;

    pub static fn init(): RequestMuxState {
        return RequestMuxState{};
    }

    pub fn withInboxPrefix(*_, val: string): *RequestMuxState {
        _.inbox_prefix = val;
        return _;
    }

    pub fn withActiveRequests(*_, val: usize): *RequestMuxState {
        _.active_requests = val;
        return _;
    }

    pub fn withTotalRequests(*_, val: u64): *RequestMuxState {
        _.total_requests = val;
        return _;
    }

    pub fn withTotalTimeouts(*_, val: u64): *RequestMuxState {
        _.total_timeouts = val;
        return _;
    }

    pub fn withTotalNoResponders(*_, val: u64): *RequestMuxState {
        _.total_no_responders = val;
        return _;
    }

    pub fn withWildcardSid(*_, val: u64): *RequestMuxState {
        _.wildcard_sid = val;
        return _;
    }

    pub fn eql(other: RequestMuxState): bool {
        if (!std.mem.eql(u8, _.inbox_prefix, other.inbox_prefix)) { return false; }
        if (_.active_requests != other.active_requests) { return false; }
        if (_.total_requests != other.total_requests) { return false; }
        if (_.total_timeouts != other.total_timeouts) { return false; }
        if (_.total_no_responders != other.total_no_responders) { return false; }
        if (_.wildcard_sid != other.wildcard_sid) { return false; }
        return true;
    }

    pub fn validate(): !void {
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"inbox_prefix\":")?;
        appendJsonStr(alloc, &out, _.inbox_prefix)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"active_requests\":")?;
        appendJsonU64(alloc, &out, _.active_requests as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"total_requests\":")?;
        appendJsonU64(alloc, &out, _.total_requests as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"total_timeouts\":")?;
        appendJsonU64(alloc, &out, _.total_timeouts as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"total_no_responders\":")?;
        appendJsonU64(alloc, &out, _.total_no_responders as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"wildcard_sid\":")?;
        appendJsonU64(alloc, &out, _.wildcard_sid as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct AccountTierInfo {
    pub memory: u64 = 0;
    pub storage: u64 = 0;
    pub streams: usize = 0;
    pub consumers: usize = 0;
    pub max_memory: i64 = -1;
    pub max_storage: i64 = -1;
    pub max_streams: i64 = -1;
    pub max_consumers: i64 = -1;
    pub max_ack_pending: i64 = -1;

    pub static fn init(): AccountTierInfo {
        return AccountTierInfo{};
    }

    pub fn withMemory(*_, val: u64): *AccountTierInfo {
        _.memory = val;
        return _;
    }

    pub fn withStorage(*_, val: u64): *AccountTierInfo {
        _.storage = val;
        return _;
    }

    pub fn withStreams(*_, val: usize): *AccountTierInfo {
        _.streams = val;
        return _;
    }

    pub fn withConsumers(*_, val: usize): *AccountTierInfo {
        _.consumers = val;
        return _;
    }

    pub fn withMaxMemory(*_, val: i64): *AccountTierInfo {
        _.max_memory = val;
        return _;
    }

    pub fn withMaxStorage(*_, val: i64): *AccountTierInfo {
        _.max_storage = val;
        return _;
    }

    pub fn withMaxStreams(*_, val: i64): *AccountTierInfo {
        _.max_streams = val;
        return _;
    }

    pub fn withMaxConsumers(*_, val: i64): *AccountTierInfo {
        _.max_consumers = val;
        return _;
    }

    pub fn withMaxAckPending(*_, val: i64): *AccountTierInfo {
        _.max_ack_pending = val;
        return _;
    }

    pub fn eql(other: AccountTierInfo): bool {
        if (_.memory != other.memory) { return false; }
        if (_.storage != other.storage) { return false; }
        if (_.streams != other.streams) { return false; }
        if (_.consumers != other.consumers) { return false; }
        if (_.max_memory != other.max_memory) { return false; }
        if (_.max_storage != other.max_storage) { return false; }
        if (_.max_streams != other.max_streams) { return false; }
        if (_.max_consumers != other.max_consumers) { return false; }
        if (_.max_ack_pending != other.max_ack_pending) { return false; }
        return true;
    }

    pub fn validate(): !void {
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"memory\":")?;
        appendJsonU64(alloc, &out, _.memory as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"storage\":")?;
        appendJsonU64(alloc, &out, _.storage as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"streams\":")?;
        appendJsonU64(alloc, &out, _.streams as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"consumers\":")?;
        appendJsonU64(alloc, &out, _.consumers as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_memory\":")?;
        appendJsonI64(alloc, &out, _.max_memory as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_storage\":")?;
        appendJsonI64(alloc, &out, _.max_storage as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_streams\":")?;
        appendJsonI64(alloc, &out, _.max_streams as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_consumers\":")?;
        appendJsonI64(alloc, &out, _.max_consumers as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_ack_pending\":")?;
        appendJsonI64(alloc, &out, _.max_ack_pending as i64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ApiStatsInfo {
    pub total: u64 = 0;
    pub errors: u64 = 0;
    pub level: u8 = 1;
    pub inflight: u64 = 0;

    pub static fn init(): ApiStatsInfo {
        return ApiStatsInfo{};
    }

    pub fn withTotal(*_, val: u64): *ApiStatsInfo {
        _.total = val;
        return _;
    }

    pub fn withErrors(*_, val: u64): *ApiStatsInfo {
        _.errors = val;
        return _;
    }

    pub fn withLevel(*_, val: u8): *ApiStatsInfo {
        _.level = val;
        return _;
    }

    pub fn withInflight(*_, val: u64): *ApiStatsInfo {
        _.inflight = val;
        return _;
    }

    pub fn eql(other: ApiStatsInfo): bool {
        if (_.total != other.total) { return false; }
        if (_.errors != other.errors) { return false; }
        if (_.level != other.level) { return false; }
        if (_.inflight != other.inflight) { return false; }
        return true;
    }

    pub fn validate(): !void {
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"total\":")?;
        appendJsonU64(alloc, &out, _.total as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"errors\":")?;
        appendJsonU64(alloc, &out, _.errors as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"level\":")?;
        appendJsonU64(alloc, &out, _.level as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"inflight\":")?;
        appendJsonU64(alloc, &out, _.inflight as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct JetStreamAccountInfoDto {
    pub domain: string = "";
    pub memory: u64 = 0;
    pub storage: u64 = 0;
    pub reserved_memory: u64 = 0;
    pub reserved_storage: u64 = 0;
    pub streams: usize = 0;
    pub consumers: usize = 0;
    pub api_total: u64 = 0;
    pub api_errors: u64 = 0;

    pub static fn init(): JetStreamAccountInfoDto {
        return JetStreamAccountInfoDto{};
    }

    pub fn withDomain(*_, val: string): *JetStreamAccountInfoDto {
        _.domain = val;
        return _;
    }

    pub fn withMemory(*_, val: u64): *JetStreamAccountInfoDto {
        _.memory = val;
        return _;
    }

    pub fn withStorage(*_, val: u64): *JetStreamAccountInfoDto {
        _.storage = val;
        return _;
    }

    pub fn withReservedMemory(*_, val: u64): *JetStreamAccountInfoDto {
        _.reserved_memory = val;
        return _;
    }

    pub fn withReservedStorage(*_, val: u64): *JetStreamAccountInfoDto {
        _.reserved_storage = val;
        return _;
    }

    pub fn withStreams(*_, val: usize): *JetStreamAccountInfoDto {
        _.streams = val;
        return _;
    }

    pub fn withConsumers(*_, val: usize): *JetStreamAccountInfoDto {
        _.consumers = val;
        return _;
    }

    pub fn withApiTotal(*_, val: u64): *JetStreamAccountInfoDto {
        _.api_total = val;
        return _;
    }

    pub fn withApiErrors(*_, val: u64): *JetStreamAccountInfoDto {
        _.api_errors = val;
        return _;
    }

    pub fn eql(other: JetStreamAccountInfoDto): bool {
        if (!std.mem.eql(u8, _.domain, other.domain)) { return false; }
        if (_.memory != other.memory) { return false; }
        if (_.storage != other.storage) { return false; }
        if (_.reserved_memory != other.reserved_memory) { return false; }
        if (_.reserved_storage != other.reserved_storage) { return false; }
        if (_.streams != other.streams) { return false; }
        if (_.consumers != other.consumers) { return false; }
        if (_.api_total != other.api_total) { return false; }
        if (_.api_errors != other.api_errors) { return false; }
        return true;
    }

    pub fn validate(): !void {
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"domain\":")?;
        appendJsonStr(alloc, &out, _.domain)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"memory\":")?;
        appendJsonU64(alloc, &out, _.memory as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"storage\":")?;
        appendJsonU64(alloc, &out, _.storage as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"reserved_memory\":")?;
        appendJsonU64(alloc, &out, _.reserved_memory as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"reserved_storage\":")?;
        appendJsonU64(alloc, &out, _.reserved_storage as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"streams\":")?;
        appendJsonU64(alloc, &out, _.streams as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"consumers\":")?;
        appendJsonU64(alloc, &out, _.consumers as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"api_total\":")?;
        appendJsonU64(alloc, &out, _.api_total as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"api_errors\":")?;
        appendJsonU64(alloc, &out, _.api_errors as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct WireBufferStats {
    pub read_buf_cap: usize = 65536;
    pub write_buf_cap: usize = 65536;
    pub frames_parsed: u64 = 0;
    pub frames_encoded: u64 = 0;
    pub partial_reads: u64 = 0;
    pub protocol_errors: u64 = 0;

    pub static fn init(): WireBufferStats {
        return WireBufferStats{};
    }

    pub fn withReadBufCap(*_, val: usize): *WireBufferStats {
        _.read_buf_cap = val;
        return _;
    }

    pub fn withWriteBufCap(*_, val: usize): *WireBufferStats {
        _.write_buf_cap = val;
        return _;
    }

    pub fn withFramesParsed(*_, val: u64): *WireBufferStats {
        _.frames_parsed = val;
        return _;
    }

    pub fn withFramesEncoded(*_, val: u64): *WireBufferStats {
        _.frames_encoded = val;
        return _;
    }

    pub fn withPartialReads(*_, val: u64): *WireBufferStats {
        _.partial_reads = val;
        return _;
    }

    pub fn withProtocolErrors(*_, val: u64): *WireBufferStats {
        _.protocol_errors = val;
        return _;
    }

    pub fn eql(other: WireBufferStats): bool {
        if (_.read_buf_cap != other.read_buf_cap) { return false; }
        if (_.write_buf_cap != other.write_buf_cap) { return false; }
        if (_.frames_parsed != other.frames_parsed) { return false; }
        if (_.frames_encoded != other.frames_encoded) { return false; }
        if (_.partial_reads != other.partial_reads) { return false; }
        if (_.protocol_errors != other.protocol_errors) { return false; }
        return true;
    }

    pub fn validate(): !void {
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"read_buf_cap\":")?;
        appendJsonU64(alloc, &out, _.read_buf_cap as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"write_buf_cap\":")?;
        appendJsonU64(alloc, &out, _.write_buf_cap as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"frames_parsed\":")?;
        appendJsonU64(alloc, &out, _.frames_parsed as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"frames_encoded\":")?;
        appendJsonU64(alloc, &out, _.frames_encoded as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"partial_reads\":")?;
        appendJsonU64(alloc, &out, _.partial_reads as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"protocol_errors\":")?;
        appendJsonU64(alloc, &out, _.protocol_errors as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

