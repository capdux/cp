// Realtime Event Reducer, Session State Store, Event Channel & Turn Lifecycle Manager
// (1:1 port of ai@7.1.1 src/realtime/realtime-event-reducer.ts,
//  realtime-session-state.ts, realtime-event-channel.ts).
// Pure deterministic state transitions over all 25 RealtimeEventKind variants,
// pub/sub topic-filtered event bus with ring buffer replay, and barge-in/latency tracking.

import { strEq } from "cap:ascii";
import {
    JSONValue,
    JSONEntry,
    stringifyJson,
} from "./types.cp";
import {
    RealtimeSessionState,
    RealtimeSessionConfig,
    RealtimeEventKind,
    RealtimeEvent,
    RealtimeConversationItem,
    realtimeStateName,
    realtimeEventName,
} from "./realtime.cp";
import { currentTimeMs, decodeBase64 } from "./util.cp";
const std = @import("std");

import { ManagedVec, OwnedBytes } from "cap:col";

// ============================================================================
// SECTION 1: Audio Playback Queue & Transcript / Tool / RateLimit Records
// ============================================================================

pub struct AudioPlaybackChunk {
    seq: u64 = 0,
    response_id: string = "",
    item_id: string = "",
    audio_base64: string = "",
    byte_len: usize = 0,
    enqueued_ms: i64 = 0,
}

pub struct AudioPlaybackQueue {
    chunks: ManagedVec<AudioPlaybackChunk> = ManagedVec<AudioPlaybackChunk>.init(std.heap.page_allocator),
    read_index: usize = 0,
    next_seq: u64 = 1,
    total_bytes_enqueued: u64 = 0,
    total_bytes_dropped: u64 = 0,
    sample_rate_hz: u32 = 24000,
    bytes_per_sample: u32 = 2,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.chunks.deinit();
        _.read_index = 0;
    }

    pub fn len(): usize {
        if (_.read_index >= _.chunks.items.len) return 0;
        return _.chunks.items.len - _.read_index;
    }

    pub fn isEmpty(): bool {
        return _.len() == 0;
    }

    pub fn push(
        *_,
        allocator: std.mem.Allocator,
        response_id: string,
        item_id: string,
        audio_base64: string,
        ts_ms: i64
    ): !u64 {
        if (_.chunks.capacity() == 0) _.chunks.alloc = allocator;
        let est_bytes: usize = (audio_base64.len * 3) / 4;
        let seq = _.next_seq;
        _.next_seq += 1;
        try _.chunks.push(AudioPlaybackChunk{
            seq: seq,
            response_id: response_id,
            item_id: item_id,
            audio_base64: audio_base64,
            byte_len: est_bytes,
            enqueued_ms: ts_ms,
        });
        let est_u64: u64 = @intCast(est_bytes);
        _.total_bytes_enqueued += est_u64;
        return seq;
    }

    pub fn pop(*_): AudioPlaybackChunk? {
        if (_.read_index >= _.chunks.items.len) return null;
        let item = _.chunks.items[_.read_index];
        _.read_index += 1;
        if (_.read_index >= _.chunks.items.len) {
            _.chunks.clearRetainingCapacity();
            _.read_index = 0;
        }
        return item;
    }

    pub fn bufferedBytes(): usize {
        let total: usize = 0;
        let i = _.read_index;
        while (i < _.chunks.items.len) {
            total += _.chunks.items[i].byte_len;
            i += 1;
        }
        return total;
    }

    pub fn bufferedDurationMs(): f64 {
        let bytes = _.bufferedBytes();
        if (bytes == 0 || _.sample_rate_hz == 0 || _.bytes_per_sample == 0) return 0.0;
        let bytes_per_sec: f64 = @floatFromInt(_.sample_rate_hz * _.bytes_per_sample);
        let bytes_f: f64 = @floatFromInt(bytes);
        return (bytes_f / bytes_per_sec) * 1000.0;
    }

    pub fn clearOnBargeIn(*_): usize {
        let dropped = _.bufferedBytes();
        let dropped_u64: u64 = @intCast(dropped);
        _.total_bytes_dropped += dropped_u64;
        _.chunks.clearRetainingCapacity();
        _.read_index = 0;
        return dropped;
    }
}

pub struct TranscriptEntry {
    id: string = "",
    role: string = "user",
    text: string = "",
    timestamp_ms: i64 = 0,
    is_final: bool = false,
    is_audio_transcript: bool = false,
}

pub struct PendingToolCall {
    call_id: string = "",
    item_id: string = "",
    response_id: string = "",
    name: string = "",
    arguments_buf: OwnedBytes = OwnedBytes.init(std.heap.page_allocator),
    is_complete: bool = false,
    started_ms: i64 = 0,
    completed_ms: i64 = 0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.arguments_buf.deinit();
    }

    pub fn argumentsJson(): string {
        if (_.arguments_buf.items.len == 0) return "{}";
        return _.arguments_buf.items;
    }
}

pub struct RateLimitEntry {
    name: string = "",
    limit: i64 = 0,
    remaining: i64 = 0,
    reset_seconds: f64 = 0.0,
    updated_ms: i64 = 0,

    pub fn utilizationRatio(): f64 {
        if (_.limit <= 0) return 0.0;
        let used = _.limit - _.remaining;
        if (used <= 0) return 0.0;
        let u_f: f64 = @floatFromInt(used);
        let l_f: f64 = @floatFromInt(_.limit);
        return u_f / l_f;
    }
}

pub struct RealtimeErrorRecord {
    event_id: string = "",
    message: string = "",
    timestamp_ms: i64 = 0,
    during_response_id: string = "",
    during_turn_id: string = "",
}

// ============================================================================
// SECTION 2: Turn Lifecycle Manager, Barge-In Tracker & Latency Metrics
// ============================================================================

pub enum TurnStatus {
    Idle,
    Listening,
    Committed,
    Responding,
    Completed,
    Interrupted,
    Failed,
}

pub fn turnStatusName(s: TurnStatus): string {
    switch (s) {
        .Idle => return "idle",
        .Listening => return "listening",
        .Committed => return "committed",
        .Responding => return "responding",
        .Completed => return "completed",
        .Interrupted => return "interrupted",
        .Failed => return "failed",
    }
}

pub struct TurnRecord {
    turn_id: string = "",
    sequence_number: u64 = 0,
    status: TurnStatus = .Idle,
    user_item_id: string = "",
    response_id: string = "",
    user_transcript: string = "",
    assistant_transcript: string = "",
    speech_start_ms: i64 = 0,
    speech_end_ms: i64 = 0,
    committed_ms: i64 = 0,
    response_start_ms: i64 = 0,
    first_text_ms: i64 = 0,
    first_audio_ms: i64 = 0,
    completed_ms: i64 = 0,
    was_barge_in: bool = false,
    tool_calls_invoked: usize = 0,
    input_audio_bytes: u64 = 0,
    output_audio_bytes: u64 = 0,

    pub fn speechDurationMs(): i64 {
        if (_.speech_start_ms <= 0 || _.speech_end_ms <= _.speech_start_ms) return 0;
        return _.speech_end_ms - _.speech_start_ms;
    }

    pub fn timeToFirstTextMs(): i64 {
        let anchor = if (_.speech_end_ms > 0) _.speech_end_ms
        else if (_.committed_ms > 0) _.committed_ms
        else _.response_start_ms;
        if (anchor <= 0 || _.first_text_ms <= anchor) return 0;
        return _.first_text_ms - anchor;
    }

    pub fn timeToFirstAudioMs(): i64 {
        let anchor = if (_.speech_end_ms > 0) _.speech_end_ms
        else if (_.committed_ms > 0) _.committed_ms
        else _.response_start_ms;
        if (anchor <= 0 || _.first_audio_ms <= anchor) return 0;
        return _.first_audio_ms - anchor;
    }

    pub fn totalTurnDurationMs(): i64 {
        let start = if (_.speech_start_ms > 0) _.speech_start_ms
        else if (_.committed_ms > 0) _.committed_ms
        else _.response_start_ms;
        if (start <= 0 || _.completed_ms <= start) return 0;
        return _.completed_ms - start;
    }
}

pub struct BargeInRecord {
    turn_id: string = "",
    cancelled_response_id: string = "",
    timestamp_ms: i64 = 0,
    buffered_audio_dropped_bytes: usize = 0,
    assistant_chars_before_cut: usize = 0,
}

pub struct TurnLatencyPercentiles {
    count: usize = 0,
    min_ms: i64 = 0,
    p50_ms: i64 = 0,
    p90_ms: i64 = 0,
    p99_ms: i64 = 0,
    max_ms: i64 = 0,
    mean_ms: f64 = 0.0,
}

fn sortI64Slice(vals: []i64) {
    if (vals.len < 2) return;
    let i: usize = 1;
    while (i < vals.len) {
        let key = vals[i];
        let j = i;
        while (j > 0 && vals[j - 1] > key) {
            vals[j] = vals[j - 1];
            j -= 1;
        }
        vals[j] = key;
        i += 1;
    }
}

pub fn computeTurnLatencyPercentiles(
    allocator: std.mem.Allocator,
    samples: []const i64
): !TurnLatencyPercentiles {
    if (samples.len == 0) return TurnLatencyPercentiles{};
    let copy = try unsafe { allocator.alloc(i64, samples.len) };
    defer { unsafe { allocator.free(copy); } }

    let sum: i64 = 0;
    let i: usize = 0;
    while (i < samples.len) {
        copy[i] = samples[i];
        sum += samples[i];
        i += 1;
    }
    sortI64Slice(copy);

    let n = copy.len;
    let p50_idx = (n - 1) * 50 / 100;
    let p90_idx = (n - 1) * 90 / 100;
    let p99_idx = (n - 1) * 99 / 100;
    let sum_f: f64 = @floatFromInt(sum);
    let n_f: f64 = @floatFromInt(n);

    return TurnLatencyPercentiles{
        count: n,
        min_ms: copy[0],
        p50_ms: copy[p50_idx],
        p90_ms: copy[p90_idx],
        p99_ms: copy[p99_idx],
        max_ms: copy[n - 1],
        mean_ms: sum_f / n_f,
    };
}

pub struct TurnHistory {
    records: ManagedVec<TurnRecord> = ManagedVec<TurnRecord>.init(std.heap.page_allocator),
    barge_ins: ManagedVec<BargeInRecord> = ManagedVec<BargeInRecord>.init(std.heap.page_allocator),
    next_sequence: u64 = 1,
    max_records: usize = 500,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.records.deinit();
        _.barge_ins.deinit();
    }

    pub fn startTurn(
        *_,
        allocator: std.mem.Allocator,
        ts_ms: i64,
        was_barge_in: bool
    ): !*TurnRecord {
        if (_.records.capacity() == 0) _.records.alloc = allocator;
        let seq = _.next_sequence;
        _.next_sequence += 1;
        let tid = try std.fmt.allocPrint(allocator, "turn-{d}", .{seq});

        if (_.max_records > 0 && _.records.items.len >= _.max_records) {
            * = _.records.orderedRemove(0);
        }

        try _.records.push(TurnRecord{
            turn_id: tid,
            sequence_number: seq,
            status: .Listening,
            speech_start_ms: ts_ms,
            was_barge_in: was_barge_in,
        });
        return &_.records.items[_.records.items.len - 1];
    }

    pub fn latestTurnPtr(*_): (*TurnRecord)? {
        if (_.records.items.len == 0) return null;
        return &_.records.items[_.records.items.len - 1];
    }

    pub fn findTurn(turn_id: string): TurnRecord? {
        for (rec of _.records.items) {
            if (strEq(rec.turn_id, turn_id)) return rec;
        }
        return null;
    }

    pub fn recordBargeIn(
        *_,
        allocator: std.mem.Allocator,
        turn_id: string,
        cancelled_response_id: string,
        ts_ms: i64,
        dropped_bytes: usize,
        chars_before_cut: usize
    ): !void {
        if (_.barge_ins.capacity() == 0) _.barge_ins.alloc = allocator;
        try _.barge_ins.push(BargeInRecord{
            turn_id: turn_id,
            cancelled_response_id: cancelled_response_id,
            timestamp_ms: ts_ms,
            buffered_audio_dropped_bytes: dropped_bytes,
            assistant_chars_before_cut: chars_before_cut,
        });
    }

    pub fn toJsonReport(allocator: std.mem.Allocator): !string {
        let audio_p = try _.firstAudioLatencyPercentiles(allocator);
        let dur_p = try _.turnDurationPercentiles(allocator);

        let lat_e = try unsafe { allocator.alloc(JSONEntry, 5) };
        lat_e[0] = JSONEntry{ key: "count", value: JSONValue.fromInt(@intCast(audio_p.count)) };
        lat_e[1] = JSONEntry{ key: "minMs", value: JSONValue.fromInt(audio_p.min_ms) };
        lat_e[2] = JSONEntry{ key: "p50Ms", value: JSONValue.fromInt(audio_p.p50_ms) };
        lat_e[3] = JSONEntry{ key: "p90Ms", value: JSONValue.fromInt(audio_p.p90_ms) };
        lat_e[4] = JSONEntry{ key: "p99Ms", value: JSONValue.fromInt(audio_p.p99_ms) };

        let dur_e = try unsafe { allocator.alloc(JSONEntry, 5) };
        dur_e[0] = JSONEntry{ key: "count", value: JSONValue.fromInt(@intCast(dur_p.count)) };
        dur_e[1] = JSONEntry{ key: "minMs", value: JSONValue.fromInt(dur_p.min_ms) };
        dur_e[2] = JSONEntry{ key: "p50Ms", value: JSONValue.fromInt(dur_p.p50_ms) };
        dur_e[3] = JSONEntry{ key: "p90Ms", value: JSONValue.fromInt(dur_p.p90_ms) };
        dur_e[4] = JSONEntry{ key: "p99Ms", value: JSONValue.fromInt(dur_p.p99_ms) };

        let root_e = try unsafe { allocator.alloc(JSONEntry, 5) };
        root_e[0] = JSONEntry{ key: "totalTurns", value: JSONValue.fromInt(@intCast(_.records.items.len)) };
        root_e[1] = JSONEntry{ key: "bargeInCount", value: JSONValue.fromInt(@intCast(_.barge_ins.items.len)) };
        root_e[2] = JSONEntry{ key: "bargeInRate", value: JSONValue.fromFloat(_.bargeInRate()) };
        root_e[3] = JSONEntry{ key: "firstAudioLatency", value: JSONValue.fromObject(lat_e) };
        root_e[4] = JSONEntry{ key: "turnDuration", value: JSONValue.fromObject(dur_e) };
        return try stringifyJson(allocator, JSONValue.fromObject(root_e));
    }

    pub fn bargeInRate(): f64 {
        if (_.records.items.len == 0) return 0.0;
        let b_f: f64 = @floatFromInt(_.barge_ins.items.len);
        let t_f: f64 = @floatFromInt(_.records.items.len);
        return b_f / t_f;
    }

    pub fn firstAudioLatencyPercentiles(allocator: std.mem.Allocator): !TurnLatencyPercentiles {
        let samples = ManagedVec<i64>.init(allocator);
        for (rec of _.records.items) {
            let lat = rec.timeToFirstAudioMs();
            if (lat > 0) try samples.push(lat);
        }
        return try computeTurnLatencyPercentiles(allocator, samples.items);
    }

    pub fn turnDurationPercentiles(allocator: std.mem.Allocator): !TurnLatencyPercentiles {
        let samples = ManagedVec<i64>.init(allocator);
        for (rec of _.records.items) {
            let dur = rec.totalTurnDurationMs();
            if (dur > 0) try samples.push(dur);
        }
        return try computeTurnLatencyPercentiles(allocator, samples.items);
    }
}

// ============================================================================
// SECTION 3: Active Turn, Active Response & RealtimeReducedState
// ============================================================================

pub enum ActiveResponseStatus {
    Idle,
    Created,
    StreamingText,
    StreamingAudio,
    StreamingToolCall,
    Completed,
    Cancelled,
    Failed,
}

pub fn activeResponseStatusName(s: ActiveResponseStatus): string {
    switch (s) {
        .Idle => return "idle",
        .Created => return "created",
        .StreamingText => return "streaming_text",
        .StreamingAudio => return "streaming_audio",
        .StreamingToolCall => return "streaming_tool_call",
        .Completed => return "completed",
        .Cancelled => return "cancelled",
        .Failed => return "failed",
    }
}

pub struct ActiveTurnState {
    turn_id: string = "",
    item_id: string = "",
    is_active: bool = false,
    is_speaking: bool = false,
    speech_started_ms: i64 = 0,
    speech_stopped_ms: i64 = 0,
    committed_ms: i64 = 0,
    audio_bytes_buffered: u64 = 0,
    audio_chunks_buffered: usize = 0,
    was_barge_in: bool = false,
}

pub struct ActiveResponseState {
    response_id: string = "",
    status: ActiveResponseStatus = .Idle,
    started_ms: i64 = 0,
    first_text_ms: i64 = 0,
    first_audio_ms: i64 = 0,
    finished_ms: i64 = 0,
    text_buf: OwnedBytes = OwnedBytes.init(std.heap.page_allocator),
    transcript_buf: OwnedBytes = OwnedBytes.init(std.heap.page_allocator),
    audio_chunks_received: usize = 0,
    audio_bytes_received: u64 = 0,
    is_cancelled: bool = false,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.text_buf.deinit();
        _.transcript_buf.deinit();
    }

    pub fn resetForNewResponse(*_, response_id: string, ts_ms: i64) {
        _.response_id = response_id;
        _.status = .Created;
        _.started_ms = ts_ms;
        _.first_text_ms = 0;
        _.first_audio_ms = 0;
        _.finished_ms = 0;
        _.text_buf.clearRetainingCapacity();
        _.transcript_buf.clearRetainingCapacity();
        _.audio_chunks_received = 0;
        _.audio_bytes_received = 0;
        _.is_cancelled = false;
    }

    pub fn isInFlight(): bool {
        return _.status == .Created ||
            _.status == .StreamingText ||
            _.status == .StreamingAudio ||
            _.status == .StreamingToolCall;
    }
}

pub struct RealtimeSessionMetrics {
    total_events: u64 = 0,
    total_turns: u64 = 0,
    total_responses: u64 = 0,
    completed_responses: u64 = 0,
    cancelled_responses: u64 = 0,
    barge_in_count: u64 = 0,
    total_tool_calls: u64 = 0,
    total_errors: u64 = 0,
    total_input_audio_bytes: u64 = 0,
    total_output_audio_bytes: u64 = 0,
    cumulative_first_text_latency_ms: i64 = 0,
    first_text_latency_samples: u64 = 0,
    cumulative_first_audio_latency_ms: i64 = 0,
    first_audio_latency_samples: u64 = 0,
    last_event_ms: i64 = 0,

    pub fn avgFirstTextLatencyMs(): f64 {
        if (_.first_text_latency_samples == 0) return 0.0;
        let s: f64 = @floatFromInt(_.cumulative_first_text_latency_ms);
        let n: f64 = @floatFromInt(_.first_text_latency_samples);
        return s / n;
    }

    pub fn avgFirstAudioLatencyMs(): f64 {
        if (_.first_audio_latency_samples == 0) return 0.0;
        let s: f64 = @floatFromInt(_.cumulative_first_audio_latency_ms);
        let n: f64 = @floatFromInt(_.first_audio_latency_samples);
        return s / n;
    }
}

pub struct RealtimeReducedState {
    session_id: string = "",
    status: RealtimeSessionState = .Disconnected,
    config: RealtimeSessionConfig = RealtimeSessionConfig{},
    active_turn: ActiveTurnState = ActiveTurnState{},
    active_response: ActiveResponseState = ActiveResponseState{},
    playback_queue: AudioPlaybackQueue = AudioPlaybackQueue{},
    items: ManagedVec<RealtimeConversationItem> = ManagedVec<RealtimeConversationItem>.init(std.heap.page_allocator),
    transcripts: ManagedVec<TranscriptEntry> = ManagedVec<TranscriptEntry>.init(std.heap.page_allocator),
    pending_tool_calls: ManagedVec<PendingToolCall> = ManagedVec<PendingToolCall>.init(std.heap.page_allocator),
    rate_limits: ManagedVec<RateLimitEntry> = ManagedVec<RateLimitEntry>.init(std.heap.page_allocator),
    error_log: ManagedVec<RealtimeErrorRecord> = ManagedVec<RealtimeErrorRecord>.init(std.heap.page_allocator),
    turn_history: TurnHistory = TurnHistory{},
    metrics: RealtimeSessionMetrics = RealtimeSessionMetrics{},
    session_created_ms: i64 = 0,
    session_updated_count: u64 = 0,
    max_error_log: usize = 200,
    max_transcripts: usize = 1000,

    pub static fn init(config: RealtimeSessionConfig): RealtimeReducedState {
        return RealtimeReducedState{
            config: config,
            status: .Connecting,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.active_response.deinit(allocator);
        _.playback_queue.deinit(allocator);
        _.items.deinit();
        _.transcripts.deinit();
        for (*tc of _.pending_tool_calls.items) {
            tc.deinit(allocator);
        }
        _.pending_tool_calls.deinit();
        _.rate_limits.deinit();
        _.error_log.deinit();
        _.turn_history.deinit(allocator);
    }

    pub fn findPendingToolCallPtr(*_, call_id: string): (*PendingToolCall)? {
        let i: usize = 0;
        while (i < _.pending_tool_calls.items.len) {
            if (strEq(_.pending_tool_calls.items[i].call_id, call_id)) {
                return &_.pending_tool_calls.items[i];
            }
            i += 1;
        }
        return null;
    }

    pub fn completedToolCallCount(): usize {
        let count: usize = 0;
        for (tc of _.pending_tool_calls.items) {
            if (tc.is_complete) count += 1;
        }
        return count;
    }

    pub fn upsertRateLimit(
        *_,
        allocator: std.mem.Allocator,
        name: string,
        limit: i64,
        remaining: i64,
        reset_seconds: f64,
        ts_ms: i64
    ): !void {
        let i: usize = 0;
        while (i < _.rate_limits.items.len) {
            if (strEq(_.rate_limits.items[i].name, name)) {
                _.rate_limits.items[i].limit = limit;
                _.rate_limits.items[i].remaining = remaining;
                _.rate_limits.items[i].reset_seconds = reset_seconds;
                _.rate_limits.items[i].updated_ms = ts_ms;
                return;
            }
            i += 1;
        }
        if (_.rate_limits.capacity() == 0) _.rate_limits.alloc = allocator;
        try _.rate_limits.push(RateLimitEntry{
            name: name,
            limit: limit,
            remaining: remaining,
            reset_seconds: reset_seconds,
            updated_ms: ts_ms,
        });
    }

    pub fn toSummaryJson(allocator: std.mem.Allocator): !string {
        let entries = ManagedVec<JSONEntry>.init(allocator);

        try entries.push(JSONEntry{ key: "sessionId", value: JSONValue.fromString(_.session_id) });
        try entries.push(JSONEntry{ key: "status", value: JSONValue.fromString(realtimeStateName(_.status)) });
        try entries.push(JSONEntry{ key: "responseStatus", value: JSONValue.fromString(activeResponseStatusName(_.active_response.status)) });
        try entries.push(JSONEntry{ key: "totalEvents", value: JSONValue.fromInt(@intCast(_.metrics.total_events)) });
        try entries.push(JSONEntry{ key: "totalTurns", value: JSONValue.fromInt(@intCast(_.metrics.total_turns)) });
        try entries.push(JSONEntry{ key: "bargeInCount", value: JSONValue.fromInt(@intCast(_.metrics.barge_in_count)) });
        try entries.push(JSONEntry{ key: "itemCount", value: JSONValue.fromInt(@intCast(_.items.items.len)) });
        try entries.push(JSONEntry{ key: "transcriptCount", value: JSONValue.fromInt(@intCast(_.transcripts.items.len)) });
        try entries.push(JSONEntry{ key: "pendingToolCalls", value: JSONValue.fromInt(@intCast(_.pending_tool_calls.items.len)) });
        try entries.push(JSONEntry{ key: "bufferedAudioBytes", value: JSONValue.fromInt(@intCast(_.playback_queue.bufferedBytes())) });
        try entries.push(JSONEntry{ key: "errorCount", value: JSONValue.fromInt(@intCast(_.error_log.items.len)) });
        return try stringifyJson(allocator, JSONValue.fromObject(entries.items));
    }
}

// ============================================================================
// SECTION 4: Pure State Reducer (All 25 RealtimeEventKind Variants)
// ============================================================================

pub enum RealtimeEventTopic {
    All,
    Session,
    InputAudio,
    Conversation,
    ResponseText,
    ResponseAudio,
    ToolCalls,
    RateLimits,
    Errors,
}

pub fn realtimeEventTopicName(t: RealtimeEventTopic): string {
    switch (t) {
        .All => return "all",
        .Session => return "session",
        .InputAudio => return "input_audio",
        .Conversation => return "conversation",
        .ResponseText => return "response_text",
        .ResponseAudio => return "response_audio",
        .ToolCalls => return "tool_calls",
        .RateLimits => return "rate_limits",
        .Errors => return "errors",
    }
}

pub fn classifyEventTopic(kind: RealtimeEventKind): RealtimeEventTopic {
    switch (kind) {
        .SessionUpdate, .SessionCreated, .SessionUpdated => return .Session,
        .InputAudioBufferAppend, .InputAudioBufferCommit, .InputAudioBufferClear,
        .InputAudioBufferCommitted, .InputAudioBufferSpeechStarted, .InputAudioBufferSpeechStopped => return .InputAudio,
        .ConversationItemCreate, .ConversationItemCreated, .ConversationItemDelete => return .Conversation,
        .ResponseCreate, .ResponseCancel, .ResponseCreated, .ResponseDone,
        .ResponseTextDelta, .ResponseTextDone => return .ResponseText,
        .ResponseAudioDelta, .ResponseAudioDone, .ResponseAudioTranscriptDelta => return .ResponseAudio,
        .ResponseFunctionCallArgumentsDelta, .ResponseFunctionCallArgumentsDone => return .ToolCalls,
        .RateLimitsUpdated => return .RateLimits,
        .Error => return .Errors,
    }
}

pub struct ReduceOutcome {
    previous_status: RealtimeSessionState = .Disconnected,
    next_status: RealtimeSessionState = .Disconnected,
    topic: RealtimeEventTopic = .Session,
    state_changed: bool = false,
    triggered_barge_in: bool = false,
    dropped_audio_bytes: usize = 0,
    completed_response_id: string = "",
    ready_tool_call_id: string = "",
}

fn appendTranscriptBounded(
    allocator: std.mem.Allocator,
    state: *RealtimeReducedState,
    entry: TranscriptEntry
): !void {
    if (state.transcripts.capacity() == 0) state.transcripts.alloc = allocator;
    if (state.max_transcripts > 0 && state.transcripts.items.len >= state.max_transcripts) {
        * = state.transcripts.orderedRemove(0);
    }
    try state.transcripts.push(entry);
}

fn appendErrorBounded(
    allocator: std.mem.Allocator,
    state: *RealtimeReducedState,
    rec: RealtimeErrorRecord
): !void {
    if (state.error_log.capacity() == 0) state.error_log.alloc = allocator;
    if (state.max_error_log > 0 && state.error_log.items.len >= state.max_error_log) {
        * = state.error_log.orderedRemove(0);
    }
    try state.error_log.push(rec);
}

pub fn reduceRealtimeEvent(
    allocator: std.mem.Allocator,
    state: *RealtimeReducedState,
    event: RealtimeEvent
): !ReduceOutcome {
    let ts = if (event.timestamp_ms > 0) event.timestamp_ms else currentTimeMs();
    let prev_status = state.status;
    let topic = classifyEventTopic(event.kind);

    state.metrics.total_events += 1;
    state.metrics.last_event_ms = ts;

    let outcome = ReduceOutcome{
        previous_status: prev_status,
        next_status: prev_status,
        topic: topic,
        state_changed: true,
    };

    switch (event.kind) {
        .SessionCreated => {
            if (event.event_id.len > 0 && state.session_id.len == 0) {
                state.session_id = event.event_id;
            }
            state.session_created_ms = ts;
            state.status = .Connected;
        },
        .SessionUpdate => {
            state.session_updated_count += 1;
            if (state.status == .Disconnected) state.status = .Connecting;
        },
        .SessionUpdated => {
            state.session_updated_count += 1;
            if (state.status == .Connecting || state.status == .Disconnected) {
                state.status = .Connected;
            }
        },
        .InputAudioBufferAppend => {
            let est_bytes: u64 = @intCast((event.audio_base64.len * 3) / 4);
            state.active_turn.audio_bytes_buffered += est_bytes;
            state.active_turn.audio_chunks_buffered += 1;
            state.metrics.total_input_audio_bytes += est_bytes;
            if (turn := state.turn_history.latestTurnPtr()) {
                if (turn.status == .Listening) {
                    turn.input_audio_bytes += est_bytes;
                }
            }
        },
        .InputAudioBufferClear => {
            state.active_turn.audio_bytes_buffered = 0;
            state.active_turn.audio_chunks_buffered = 0;
            state.active_turn.is_speaking = false;
            if (state.status == .Listening) state.status = .Connected;
        },
        .InputAudioBufferCommit => {
            state.active_turn.committed_ms = ts;
            state.active_turn.is_speaking = false;
            if (turn := state.turn_history.latestTurnPtr()) {
                if (turn.status == .Listening) {
                    turn.committed_ms = ts;
                    turn.status = .Committed;
                }
            }
        },
        .InputAudioBufferCommitted => {
            state.active_turn.committed_ms = ts;
            state.active_turn.item_id = event.item_id;
            state.active_turn.audio_bytes_buffered = 0;
            state.active_turn.audio_chunks_buffered = 0;
            if (turn := state.turn_history.latestTurnPtr()) {
                turn.user_item_id = event.item_id;
                turn.committed_ms = ts;
                if (turn.status == .Listening) turn.status = .Committed;
            }
        },
        .InputAudioBufferSpeechStarted => {
            // Detect barge-in if assistant response is currently in-flight or playing audio
            let is_barge_in = state.active_response.isInFlight() || !state.playback_queue.isEmpty();
            if (is_barge_in) {
                let dropped = state.playback_queue.clearOnBargeIn();
                let chars_spoken = state.active_response.text_buf.items.len + state.active_response.transcript_buf.items.len;
                let cancelled_id = state.active_response.response_id;
                state.active_response.is_cancelled = true;
                state.active_response.status = .Cancelled;
                state.active_response.finished_ms = ts;
                state.metrics.barge_in_count += 1;
                state.metrics.cancelled_responses += 1;

                if (prev_turn := state.turn_history.latestTurnPtr()) {
                    if (prev_turn.status == .Responding) {
                        prev_turn.status = .Interrupted;
                        prev_turn.completed_ms = ts;
                    }
                }
                try state.turn_history.recordBargeIn(
                    allocator,
                    state.active_turn.turn_id,
                    cancelled_id,
                    ts,
                    dropped,
                    chars_spoken
                );
                outcome.triggered_barge_in = true;
                outcome.dropped_audio_bytes = dropped;
            }

            let new_turn = try state.turn_history.startTurn(allocator, ts, is_barge_in);
            state.metrics.total_turns += 1;
            state.active_turn = ActiveTurnState{
                turn_id: new_turn.turn_id,
                item_id: event.item_id,
                is_active: true,
                is_speaking: true,
                speech_started_ms: ts,
                was_barge_in: is_barge_in,
            };
            state.status = .Listening;
        },
        .InputAudioBufferSpeechStopped => {
            state.active_turn.is_speaking = false;
            state.active_turn.speech_stopped_ms = ts;
            if (turn := state.turn_history.latestTurnPtr()) {
                turn.speech_end_ms = ts;
            }
            if (state.status == .Listening) state.status = .Thinking;
        },
        .ConversationItemCreate, .ConversationItemCreated => {
            let role = if (event.role.len > 0) event.role else "user";
            let id = if (event.item_id.len > 0) event.item_id else event.event_id;
            let found = false;
            let i: usize = 0;
            while (i < state.items.items.len) {
                if (id.len > 0 && strEq(state.items.items[i].id, id)) {
                    if (event.delta.len > 0) state.items.items[i].text = event.delta;
                    state.items.items[i].is_complete = true;
                    found = true;
                    break;
                }
                i += 1;
            }
            if (!found) {
                if (state.items.capacity() == 0) state.items.alloc = allocator;
                try state.items.push(RealtimeConversationItem{
                    id: id,
                    role: role,
                    text: event.delta,
                    is_complete: event.kind == .ConversationItemCreated,
                });
            }
            if (event.delta.len > 0) {
                try appendTranscriptBounded(allocator, state, TranscriptEntry{
                    id: id,
                    role: role,
                    text: event.delta,
                    timestamp_ms: ts,
                    is_final: true,
                    is_audio_transcript: false,
                });
                if (strEq(role, "user")) {
                    if (turn := state.turn_history.latestTurnPtr()) {
                        turn.user_transcript = event.delta;
                    }
                }
            }
        },
        .ConversationItemDelete => {
            if (event.item_id.len > 0) {
                let i: usize = 0;
                while (i < state.items.items.len) {
                    if (strEq(state.items.items[i].id, event.item_id)) {
                        * = state.items.orderedRemove(i);
                        break;
                    }
                    i += 1;
                }
            }
        },
        .ResponseCreate => {
            state.status = .Thinking;
        },
        .ResponseCreated => {
            let rid = if (event.response_id.len > 0) event.response_id else event.event_id;
            state.active_response.resetForNewResponse(rid, ts);
            state.metrics.total_responses += 1;
            state.status = .Thinking;
            if (turn := state.turn_history.latestTurnPtr()) {
                turn.response_id = rid;
                turn.response_start_ms = ts;
                turn.status = .Responding;
            }
        },
        .ResponseCancel => {
            if (state.active_response.isInFlight()) {
                let dropped = state.playback_queue.clearOnBargeIn();
                state.active_response.is_cancelled = true;
                state.active_response.status = .Cancelled;
                state.active_response.finished_ms = ts;
                state.metrics.cancelled_responses += 1;
                outcome.dropped_audio_bytes = dropped;
                if (turn := state.turn_history.latestTurnPtr()) {
                    if (turn.status == .Responding) {
                        turn.status = .Interrupted;
                        turn.completed_ms = ts;
                    }
                }
            }
            state.status = .Connected;
        },
        .ResponseTextDelta => {
            if (state.active_response.first_text_ms == 0) {
                state.active_response.first_text_ms = ts;
                if (turn := state.turn_history.latestTurnPtr()) {
                    turn.first_text_ms = ts;
                    let lat = turn.timeToFirstTextMs();
                    if (lat > 0) {
                        state.metrics.cumulative_first_text_latency_ms += lat;
                        state.metrics.first_text_latency_samples += 1;
                    }
                }
            }
            state.active_response.status = .StreamingText;
            if (event.delta.len > 0) {
                if (state.active_response.text_buf.capacity() == 0) state.active_response.text_buf.alloc = allocator;
                try state.active_response.text_buf.appendSlice(event.delta);
            }
            state.status = .Speaking;
        },
        .ResponseTextDone => {
            let final_text = if (event.delta.len > 0)
                event.delta
            else
                try unsafe { allocator.dupe(u8, state.active_response.text_buf.items) };
            if (final_text.len > 0) {
                try appendTranscriptBounded(allocator, state, TranscriptEntry{
                    id: if (event.item_id.len > 0) event.item_id else state.active_response.response_id,
                    role: "assistant",
                    text: final_text,
                    timestamp_ms: ts,
                    is_final: true,
                    is_audio_transcript: false,
                });
                if (turn := state.turn_history.latestTurnPtr()) {
                    turn.assistant_transcript = final_text;
                }
            }
        },
        .ResponseAudioDelta => {
            if (state.active_response.first_audio_ms == 0) {
                state.active_response.first_audio_ms = ts;
                if (turn := state.turn_history.latestTurnPtr()) {
                    turn.first_audio_ms = ts;
                    let lat = turn.timeToFirstAudioMs();
                    if (lat > 0) {
                        state.metrics.cumulative_first_audio_latency_ms += lat;
                        state.metrics.first_audio_latency_samples += 1;
                    }
                }
            }
            state.active_response.status = .StreamingAudio;
            state.active_response.audio_chunks_received += 1;
            let est_bytes: u64 = @intCast((event.audio_base64.len * 3) / 4);
            state.active_response.audio_bytes_received += est_bytes;
            state.metrics.total_output_audio_bytes += est_bytes;
            if (turn := state.turn_history.latestTurnPtr()) {
                turn.output_audio_bytes += est_bytes;
            }
            if (event.audio_base64.len > 0 && !state.active_response.is_cancelled) {
                * = try state.playback_queue.push(
                    allocator,
                    state.active_response.response_id,
                    event.item_id,
                    event.audio_base64,
                    ts
                );
            }
            state.status = .Speaking;
        },
        .ResponseAudioDone => {
            if (state.active_response.transcript_buf.items.len > 0) {
                let copy = try unsafe { allocator.dupe(u8, state.active_response.transcript_buf.items) };
                try appendTranscriptBounded(allocator, state, TranscriptEntry{
                    id: if (event.item_id.len > 0) event.item_id else state.active_response.response_id,
                    role: "assistant",
                    text: copy,
                    timestamp_ms: ts,
                    is_final: true,
                    is_audio_transcript: true,
                });
                if (turn := state.turn_history.latestTurnPtr()) {
                    if (turn.assistant_transcript.len == 0) {
                        turn.assistant_transcript = copy;
                    }
                }
            }
        },
        .ResponseAudioTranscriptDelta => {
            if (event.delta.len > 0) {
                if (state.active_response.transcript_buf.capacity() == 0) state.active_response.transcript_buf.alloc = allocator;
                try state.active_response.transcript_buf.appendSlice(event.delta);
            }
        },
        .ResponseFunctionCallArgumentsDelta => {
            state.active_response.status = .StreamingToolCall;
            let cid = if (event.tool_call_id.len > 0) event.tool_call_id else event.item_id;
            if (tc := state.findPendingToolCallPtr(cid)) {
                if (event.tool_name.len > 0 && tc.name.len == 0) tc.name = event.tool_name;
                if (event.delta.len > 0) {
                    if (tc.arguments_buf.capacity() == 0) tc.arguments_buf.alloc = allocator;
                    try tc.arguments_buf.appendSlice(event.delta);
                }
            } else {
                let new_tc = PendingToolCall{
                    call_id: cid,
                    item_id: event.item_id,
                    response_id: state.active_response.response_id,
                    name: event.tool_name,
                    arguments_buf: OwnedBytes.init(allocator),
                    started_ms: ts,
                };
                if (event.delta.len > 0) {
                    try new_tc.arguments_buf.appendSlice(event.delta);
                }
                if (state.pending_tool_calls.capacity() == 0) state.pending_tool_calls.alloc = allocator;
                try state.pending_tool_calls.push(new_tc);
                state.metrics.total_tool_calls += 1;
            }
        },
        .ResponseFunctionCallArgumentsDone => {
            let cid = if (event.tool_call_id.len > 0) event.tool_call_id else event.item_id;
            if (tc := state.findPendingToolCallPtr(cid)) {
                if (event.tool_name.len > 0) tc.name = event.tool_name;
                if (event.arguments_json.len > 0) {
                    if (tc.arguments_buf.capacity() == 0) tc.arguments_buf.alloc = allocator;
                    tc.arguments_buf.clearRetainingCapacity();
                    try tc.arguments_buf.appendSlice(event.arguments_json);
                }
                tc.is_complete = true;
                tc.completed_ms = ts;
            } else {
                let new_tc = PendingToolCall{
                    call_id: cid,
                    item_id: event.item_id,
                    response_id: state.active_response.response_id,
                    name: event.tool_name,
                    arguments_buf: OwnedBytes.init(allocator),
                    is_complete: true,
                    started_ms: ts,
                    completed_ms: ts,
                };
                if (event.arguments_json.len > 0) {
                    try new_tc.arguments_buf.appendSlice(event.arguments_json);
                }
                if (state.pending_tool_calls.capacity() == 0) state.pending_tool_calls.alloc = allocator;
                try state.pending_tool_calls.push(new_tc);
                state.metrics.total_tool_calls += 1;
            }
            if (turn := state.turn_history.latestTurnPtr()) {
                turn.tool_calls_invoked += 1;
            }
            outcome.ready_tool_call_id = cid;
        },
        .ResponseDone => {
            let rid = if (event.response_id.len > 0) event.response_id else state.active_response.response_id;
            if (!state.active_response.is_cancelled) {
                state.active_response.status = .Completed;
                state.metrics.completed_responses += 1;
            }
            state.active_response.finished_ms = ts;
            state.active_turn.is_active = false;
            if (turn := state.turn_history.latestTurnPtr()) {
                if (turn.status == .Responding || turn.status == .Committed) {
                    turn.status = .Completed;
                    turn.completed_ms = ts;
                }
            }
            state.status = .Connected;
            outcome.completed_response_id = rid;
        },
        .RateLimitsUpdated => {
            let name = if (event.item_id.len > 0) event.item_id else "requests";
            try state.upsertRateLimit(allocator, name, 0, 0, 0.0, ts);
        },
        .Error => {
            state.metrics.total_errors += 1;
            try appendErrorBounded(allocator, state, RealtimeErrorRecord{
                event_id: event.event_id,
                message: if (event.error_message.len > 0) event.error_message else "Realtime protocol error",
                timestamp_ms: ts,
                during_response_id: state.active_response.response_id,
                during_turn_id: state.active_turn.turn_id,
            });
            if (state.active_response.isInFlight()) {
                state.active_response.status = .Failed;
                state.active_response.finished_ms = ts;
            }
            if (turn := state.turn_history.latestTurnPtr()) {
                if (turn.status == .Responding || turn.status == .Listening) {
                    turn.status = .Failed;
                    turn.completed_ms = ts;
                }
            }
            state.status = .Error;
        },
    }

    outcome.next_status = state.status;
    return outcome;
}

pub fn reduceRealtimeEvents(
    allocator: std.mem.Allocator,
    state: *RealtimeReducedState,
    events: []const RealtimeEvent
): ![]const ReduceOutcome {
    let outcomes = ManagedVec<ReduceOutcome>.init(allocator);
    for (ev of events) {
        let o = try reduceRealtimeEvent(allocator, state, ev);
        try outcomes.push(o);
    }
    return try outcomes.toOwnedSlice();
}

// ============================================================================
// SECTION 5: RealtimeEventChannel Pub/Sub Event Bus with Ring Buffer Replay
// ============================================================================

pub type ChannelHandlerFn = fn (usize, u64, RealtimeEvent) void;

pub struct ChannelSubscriber {
    id: u64 = 0,
    topic: RealtimeEventTopic = .All,
    kind_filter: RealtimeEventKind? = null,
    active: bool = true,
    ctx: usize = 0,
    handler: ChannelHandlerFn? = null,
    delivered_count: u64 = 0,

    pub fn matches(topic: RealtimeEventTopic, kind: RealtimeEventKind): bool {
        if (!_.active) return false;
        if (kf := _.kind_filter) {
            if (kf != kind) return false;
        }
        if (_.topic != .All && _.topic != topic) return false;
        return true;
    }
}

pub struct BufferedChannelEvent {
    seq: u64 = 0,
    topic: RealtimeEventTopic = .Session,
    event: RealtimeEvent = RealtimeEvent{},
}

pub struct RealtimeEventChannel {
    subscribers: ManagedVec<ChannelSubscriber> = ManagedVec<ChannelSubscriber>.init(std.heap.page_allocator),
    ring: []BufferedChannelEvent = [],
    ring_capacity: usize = 0,
    ring_head: usize = 0,
    ring_count: usize = 0,
    next_seq: u64 = 1,
    next_sub_id: u64 = 1,
    total_published: u64 = 0,
    total_delivered: u64 = 0,

    pub static fn init(allocator: std.mem.Allocator, ring_capacity: usize): !RealtimeEventChannel {
        let cap = if (ring_capacity == 0) 256 else ring_capacity;
        let ring = try unsafe { allocator.alloc(BufferedChannelEvent, cap) };
        let i: usize = 0;
        while (i < cap) {
            ring[i] = BufferedChannelEvent{};
            i += 1;
        }
        return RealtimeEventChannel{
            subscribers: ManagedVec<ChannelSubscriber>.init(allocator),
            ring: ring,
            ring_capacity: cap,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.subscribers.deinit();
        if (_.ring.len > 0) {
            unsafe { allocator.free(_.ring); }
            _.ring = [];
        }
        _.ring_capacity = 0;
        _.ring_head = 0;
        _.ring_count = 0;
    }

    pub fn subscribe(
        *_,
        allocator: std.mem.Allocator,
        topic: RealtimeEventTopic,
        kind_filter: RealtimeEventKind?,
        ctx: usize,
        handler: ChannelHandlerFn?
    ): !u64 {
        if (_.subscribers.capacity() == 0) _.subscribers.alloc = allocator;
        let sid = _.next_sub_id;
        _.next_sub_id += 1;
        try _.subscribers.push(ChannelSubscriber{
            id: sid,
            topic: topic,
            kind_filter: kind_filter,
            active: true,
            ctx: ctx,
            handler: handler,
        });
        return sid;
    }

    pub fn unsubscribe(*_, subscriber_id: u64): bool {
        let i: usize = 0;
        while (i < _.subscribers.items.len) {
            if (_.subscribers.items[i].id == subscriber_id) {
                _.subscribers.items[i].active = false;
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn pruneInactiveSubscribers(*_): usize {
        let removed: usize = 0;
        let i: usize = 0;
        while (i < _.subscribers.items.len) {
            if (!_.subscribers.items[i].active) {
                * = _.subscribers.orderedRemove(i);
                removed += 1;
            } else {
                i += 1;
            }
        }
        return removed;
    }

    pub fn activeSubscriberCount(): usize {
        let c: usize = 0;
        for (sub of _.subscribers.items) {
            if (sub.active) c += 1;
        }
        return c;
    }

    pub fn publish(*_, event: RealtimeEvent): u64 {
        let seq = _.next_seq;
        _.next_seq += 1;
        _.total_published += 1;
        let topic = classifyEventTopic(event.kind);

        // Push into ring buffer
        if (_.ring_capacity > 0) {
            let write_idx = (_.ring_head + _.ring_count) % _.ring_capacity;
            if (_.ring_count == _.ring_capacity) {
                _.ring_head = (_.ring_head + 1) % _.ring_capacity;
            } else {
                _.ring_count += 1;
            }
            _.ring[write_idx] = BufferedChannelEvent{
                seq: seq,
                topic: topic,
                event: event,
            };
        }

        // Fan out to matching active subscribers
        let i: usize = 0;
        while (i < _.subscribers.items.len) {
            if (_.subscribers.items[i].matches(topic, event.kind)) {
                _.subscribers.items[i].delivered_count += 1;
                _.total_delivered += 1;
                if (h := _.subscribers.items[i].handler) {
                    h(_.subscribers.items[i].ctx, seq, event);
                }
            }
            i += 1;
        }

        return seq;
    }

    pub fn latestSeq(): u64 {
        if (_.next_seq <= 1) return 0;
        return _.next_seq - 1;
    }

    pub fn replaySince(
        allocator: std.mem.Allocator,
        since_seq: u64,
        topic_filter: RealtimeEventTopic
    ): ![]const BufferedChannelEvent {
        let out = ManagedVec<BufferedChannelEvent>.init(allocator);

        let i: usize = 0;
        while (i < _.ring_count) {
            let idx = (_.ring_head + i) % _.ring_capacity;
            let item = _.ring[idx];
            if (item.seq > since_seq) {
                if (topic_filter == .All || item.topic == topic_filter) {
                    try out.push(item);
                }
            }
            i += 1;
        }
        return try out.toOwnedSlice();
    }

    pub fn replayLast(
        allocator: std.mem.Allocator,
        max_count: usize,
        topic_filter: RealtimeEventTopic
    ): ![]const BufferedChannelEvent {
        let all = try _.replaySince(allocator, 0, topic_filter);
        if (all.len <= max_count) return all;
        let start = all.len - max_count;
        let trimmed = try unsafe { allocator.dupe(BufferedChannelEvent, all[start..]) };
        unsafe { allocator.free(all); }
        return trimmed;
    }

    pub fn clearBuffer(*_) {
        _.ring_head = 0;
        _.ring_count = 0;
    }
}

pub struct StateValidationIssue {
    code: string = "",
    message: string = "",
    is_fatal: bool = false,
}

pub fn validateReducedState(
    allocator: std.mem.Allocator,
    state: RealtimeReducedState
): ![]const StateValidationIssue {
    let issues = ManagedVec<StateValidationIssue>.init(allocator);

    if (state.status == .Disconnected && state.active_response.isInFlight()) {
        try issues.push(StateValidationIssue{
            code: "IN_FLIGHT_WHILE_DISCONNECTED",
            message: "Active response is still in-flight while session is disconnected",
            is_fatal: true,
        });
    }
    if (state.active_response.is_cancelled && !state.playback_queue.isEmpty()) {
        try issues.push(StateValidationIssue{
            code: "AUDIO_QUEUED_AFTER_CANCEL",
            message: "Playback queue still contains audio chunks after response cancellation",
            is_fatal: false,
        });
    }
    if (state.status == .Listening && !state.active_turn.is_speaking) {
        try issues.push(StateValidationIssue{
            code: "LISTENING_WITHOUT_SPEECH",
            message: "Session status is Listening but active_turn.is_speaking is false",
            is_fatal: false,
        });
    }
    if (state.active_turn.speech_stopped_ms > 0 && state.active_turn.speech_started_ms > 0 &&
        state.active_turn.speech_stopped_ms < state.active_turn.speech_started_ms)
    {
        try issues.push(StateValidationIssue{
            code: "NEGATIVE_SPEECH_DURATION",
            message: "speech_stopped_ms precedes speech_started_ms",
            is_fatal: true,
        });
    }
    let incomplete_tools: usize = 0;
    for (tc of state.pending_tool_calls.items) {
        if (!tc.is_complete) incomplete_tools += 1;
    }
    if (incomplete_tools > 0 && state.active_response.status == .Completed) {
        try issues.push(StateValidationIssue{
            code: "ORPHAN_INCOMPLETE_TOOL_CALL",
            message: "Response completed while one or more tool calls remain incomplete",
            is_fatal: false,
        });
    }

    return try issues.toOwnedSlice();
}

// ============================================================================
// SECTION 6: Integrated Session Store (Channel + Reducer Pipeline)
// ============================================================================

pub struct RealtimeSessionStore {
    state: RealtimeReducedState,
    channel: RealtimeEventChannel,

    pub static fn init(
        allocator: std.mem.Allocator,
        config: RealtimeSessionConfig,
        ring_capacity: usize
    ): !RealtimeSessionStore {
        let ch = try RealtimeEventChannel.init(allocator, ring_capacity);
        return RealtimeSessionStore{
            state: RealtimeReducedState.init(config),
            channel: ch,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.state.deinit(allocator);
        _.channel.deinit(allocator);
    }

    pub fn dispatch(
        *_,
        allocator: std.mem.Allocator,
        event: RealtimeEvent
    ): !ReduceOutcome {
        let outcome = try reduceRealtimeEvent(allocator, &_.state, event);
        * = _.channel.publish(event);
        return outcome;
    }

    pub fn dispatchBatch(
        *_,
        allocator: std.mem.Allocator,
        events: []const RealtimeEvent
    ): ![]const ReduceOutcome {
        let out = ManagedVec<ReduceOutcome>.init(allocator);
        for (ev of events) {
            let o = try _.dispatch(allocator, ev);
            try out.push(o);
        }
        return try out.toOwnedSlice();
    }

    pub fn isHealthy(): bool {
        return _.state.status != .Error && _.state.status != .Disconnected;
    }
}
