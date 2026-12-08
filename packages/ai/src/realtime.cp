// Realtime Bidirectional Audio/Text Session Engine
// (1:1 port of ai@7.1.1 src/realtime/*).

import { strEq } from "cap:ascii";
import { JSONValue, JSONEntry, parseJson, stringifyJson } from "./types.cp";
import { ToolSet } from "./tool.cp";
import { generatePrefixedId, encodeBase64, decodeBase64, currentTimeMs, eqlIgnoreCase } from "./util.cp";
const std = @import("std");

pub enum RealtimeSessionState {
    Disconnected,
    Connecting,
    Connected,
    Reconnecting,
    Closing,
    Closed,
    Error,
}

pub fn realtimeStateName(s: RealtimeSessionState): string {
    switch (s) {
        .Disconnected => return "disconnected",
        .Connecting => return "connecting",
        .Connected => return "connected",
        .Reconnecting => return "reconnecting",
        .Closing => return "closing",
        .Closed => return "closed",
        .Error => return "error",
    }
}

pub enum TurnDetectionMode {
    None,
    ServerVad,
    SemanticVad,
}

pub fn turnDetectionModeName(m: TurnDetectionMode): string {
    switch (m) {
        .None => return "none",
        .ServerVad => return "server_vad",
        .SemanticVad => return "semantic_vad",
    }
}

pub struct VadConfig {
    mode: TurnDetectionMode = .ServerVad,
    threshold: f64 = 0.5,
    prefix_padding_ms: u32 = 300,
    silence_duration_ms: u32 = 500,
    create_response: bool = true,
    interrupt_response: bool = true,
    eagerness: string = "auto",
}

pub enum RealtimeAudioFormat {
    Pcm16,
    G711Ulaw,
    G711Alaw,
}

pub fn realtimeAudioFormatName(f: RealtimeAudioFormat): string {
    switch (f) {
        .Pcm16 => return "pcm16",
        .G711Ulaw => return "g711_ulaw",
        .G711Alaw => return "g711_alaw",
    }
}

pub struct RealtimeSessionConfig {
    model: string = "gpt-4o-realtime",
    voice: string = "alloy",
    instructions: string = "",
    enable_audio: bool = true,
    enable_text: bool = true,
    input_audio_format: RealtimeAudioFormat = .Pcm16,
    output_audio_format: RealtimeAudioFormat = .Pcm16,
    sample_rate_hz: u32 = 24000,
    turn_detection: VadConfig = VadConfig{},
    temperature: f64 = 0.8,
    max_response_output_tokens: u64? = null,
}

pub enum RealtimeEventKind {
    SessionUpdate,
    SessionCreated,
    SessionUpdated,
    InputAudioBufferAppend,
    InputAudioBufferCommit,
    InputAudioBufferClear,
    InputAudioBufferCommitted,
    InputAudioBufferSpeechStarted,
    InputAudioBufferSpeechStopped,
    ConversationItemCreate,
    ConversationItemCreated,
    ConversationItemDelete,
    ResponseCreate,
    ResponseCancel,
    ResponseCreated,
    ResponseDone,
    ResponseTextDelta,
    ResponseTextDone,
    ResponseAudioDelta,
    ResponseAudioDone,
    ResponseAudioTranscriptDelta,
    ResponseFunctionCallArgumentsDelta,
    ResponseFunctionCallArgumentsDone,
    RateLimitsUpdated,
    Error,
}

pub fn realtimeEventName(k: RealtimeEventKind): string {
    switch (k) {
        .SessionUpdate => return "session.update",
        .SessionCreated => return "session.created",
        .SessionUpdated => return "session.updated",
        .InputAudioBufferAppend => return "input_audio_buffer.append",
        .InputAudioBufferCommit => return "input_audio_buffer.commit",
        .InputAudioBufferClear => return "input_audio_buffer.clear",
        .InputAudioBufferCommitted => return "input_audio_buffer.committed",
        .InputAudioBufferSpeechStarted => return "input_audio_buffer.speech_started",
        .InputAudioBufferSpeechStopped => return "input_audio_buffer.speech_stopped",
        .ConversationItemCreate => return "conversation.item.create",
        .ConversationItemCreated => return "conversation.item.created",
        .ConversationItemDelete => return "conversation.item.delete",
        .ResponseCreate => return "response.create",
        .ResponseCancel => return "response.cancel",
        .ResponseCreated => return "response.created",
        .ResponseDone => return "response.done",
        .ResponseTextDelta => return "response.text.delta",
        .ResponseTextDone => return "response.text.done",
        .ResponseAudioDelta => return "response.audio.delta",
        .ResponseAudioDone => return "response.audio.done",
        .ResponseAudioTranscriptDelta => return "response.audio_transcript.delta",
        .ResponseFunctionCallArgumentsDelta => return "response.function_call_arguments.delta",
        .ResponseFunctionCallArgumentsDone => return "response.function_call_arguments.done",
        .RateLimitsUpdated => return "rate_limits.updated",
        .Error => return "error",
    }
}

pub fn parseRealtimeEventKind(name: string): RealtimeEventKind? {
    if (strEq(name, "session.update")) return .SessionUpdate;
    if (strEq(name, "session.created")) return .SessionCreated;
    if (strEq(name, "session.updated")) return .SessionUpdated;
    if (strEq(name, "input_audio_buffer.append")) return .InputAudioBufferAppend;
    if (strEq(name, "input_audio_buffer.commit")) return .InputAudioBufferCommit;
    if (strEq(name, "input_audio_buffer.clear")) return .InputAudioBufferClear;
    if (strEq(name, "input_audio_buffer.committed")) return .InputAudioBufferCommitted;
    if (strEq(name, "input_audio_buffer.speech_started")) return .InputAudioBufferSpeechStarted;
    if (strEq(name, "input_audio_buffer.speech_stopped")) return .InputAudioBufferSpeechStopped;
    if (strEq(name, "conversation.item.create")) return .ConversationItemCreate;
    if (strEq(name, "conversation.item.created")) return .ConversationItemCreated;
    if (strEq(name, "conversation.item.delete")) return .ConversationItemDelete;
    if (strEq(name, "response.create")) return .ResponseCreate;
    if (strEq(name, "response.cancel")) return .ResponseCancel;
    if (strEq(name, "response.created")) return .ResponseCreated;
    if (strEq(name, "response.done")) return .ResponseDone;
    if (strEq(name, "response.text.delta")) return .ResponseTextDelta;
    if (strEq(name, "response.text.done")) return .ResponseTextDone;
    if (strEq(name, "response.audio.delta")) return .ResponseAudioDelta;
    if (strEq(name, "response.audio.done")) return .ResponseAudioDone;
    if (strEq(name, "response.audio_transcript.delta")) return .ResponseAudioTranscriptDelta;
    if (strEq(name, "response.function_call_arguments.delta")) return .ResponseFunctionCallArgumentsDelta;
    if (strEq(name, "response.function_call_arguments.done")) return .ResponseFunctionCallArgumentsDone;
    if (strEq(name, "rate_limits.updated")) return .RateLimitsUpdated;
    if (strEq(name, "error")) return .Error;
    return null;
}

pub struct RealtimeEvent {
    event_id: string = "",
    kind: RealtimeEventKind = .SessionUpdated,
    item_id: string = "",
    response_id: string = "",
    role: string = "",
    delta: string = "",
    audio_base64: string = "",
    tool_call_id: string = "",
    tool_name: string = "",
    arguments_json: string = "",
    error_message: string = "",
    timestamp_ms: i64 = 0,

    pub fn toJson(allocator: std.mem.Allocator): !string {
        let entries = std.ArrayListUnmanaged(JSONEntry).empty;
        defer entries.deinit(allocator);
        try entries.append(allocator, JSONEntry{ key: "type", value: JSONValue.fromString(realtimeEventName(_.kind)) });
        if (_.event_id.len > 0) {
            try entries.append(allocator, JSONEntry{ key: "event_id", value: JSONValue.fromString(_.event_id) });
        }
        if (_.item_id.len > 0) {
            try entries.append(allocator, JSONEntry{ key: "item_id", value: JSONValue.fromString(_.item_id) });
        }
        if (_.response_id.len > 0) {
            try entries.append(allocator, JSONEntry{ key: "response_id", value: JSONValue.fromString(_.response_id) });
        }
        if (_.delta.len > 0) {
            try entries.append(allocator, JSONEntry{ key: "delta", value: JSONValue.fromString(_.delta) });
        }
        if (_.audio_base64.len > 0) {
            try entries.append(allocator, JSONEntry{ key: "audio", value: JSONValue.fromString(_.audio_base64) });
        }
        if (_.tool_call_id.len > 0) {
            try entries.append(allocator, JSONEntry{ key: "call_id", value: JSONValue.fromString(_.tool_call_id) });
        }
        if (_.tool_name.len > 0) {
            try entries.append(allocator, JSONEntry{ key: "name", value: JSONValue.fromString(_.tool_name) });
        }
        if (_.arguments_json.len > 0) {
            try entries.append(allocator, JSONEntry{ key: "arguments", value: JSONValue.fromString(_.arguments_json) });
        }
        if (_.error_message.len > 0) {
            try entries.append(allocator, JSONEntry{ key: "error", value: JSONValue.fromString(_.error_message) });
        }
        return try stringifyJson(allocator, JSONValue.fromObject(entries.items));
    }
}

pub fn parseRealtimeEventJson(allocator: std.mem.Allocator, raw: string): !RealtimeEvent {
    let obj = try parseJson(allocator, raw);
    let type_str = obj.getStringField("type") orelse return error.MissingEventType;
    let kind = parseRealtimeEventKind(type_str) orelse return error.UnknownRealtimeEvent;
    return RealtimeEvent{
        event_id: obj.getStringField("event_id") orelse "",
        kind: kind,
        item_id: obj.getStringField("item_id") orelse "",
        response_id: obj.getStringField("response_id") orelse "",
        role: obj.getStringField("role") orelse "",
        delta: obj.getStringField("delta") orelse "",
        audio_base64: obj.getStringField("audio") orelse "",
        tool_call_id: obj.getStringField("call_id") orelse "",
        tool_name: obj.getStringField("name") orelse "",
        arguments_json: obj.getStringField("arguments") orelse "",
        error_message: obj.getStringField("error") orelse "",
        timestamp_ms: currentTimeMs(),
    };
}

pub struct RealtimeConversationItem {
    id: string = "",
    role: string = "user",
    text: string = "",
    audio_bytes_len: usize = 0,
    is_complete: bool = true,
}

pub struct RealtimeSession {
    session_id: string = "",
    state: RealtimeSessionState = .Disconnected,
    config: RealtimeSessionConfig = RealtimeSessionConfig{},
    is_user_speaking: bool = false,
    is_response_active: bool = false,
    active_response_id: string = "",
    input_audio_buf: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty,
    output_audio_buf: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty,
    transcript_buf: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty,
    conversation: std.ArrayListUnmanaged(RealtimeConversationItem) = std.ArrayListUnmanaged(RealtimeConversationItem).empty,
    outbound_events: std.ArrayListUnmanaged(RealtimeEvent) = std.ArrayListUnmanaged(RealtimeEvent).empty,
    inbound_events: std.ArrayListUnmanaged(RealtimeEvent) = std.ArrayListUnmanaged(RealtimeEvent).empty,
    last_error: string = "",

    pub static fn init(allocator: std.mem.Allocator, cfg: RealtimeSessionConfig): !RealtimeSession {
        let sid = try generatePrefixedId(allocator, "sess", 12);
        return RealtimeSession{
            session_id: sid,
            state: .Disconnected,
            config: cfg,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.input_audio_buf.deinit(allocator);
        _.output_audio_buf.deinit(allocator);
        _.transcript_buf.deinit(allocator);
        _.conversation.deinit(allocator);
        _.outbound_events.deinit(allocator);
        _.inbound_events.deinit(allocator);
    }

    pub fn connect(*_, allocator: std.mem.Allocator)! {
        if (_.state == .Connected) return;
        _.state = .Connecting;
        let ev_id = try generatePrefixedId(allocator, "evt", 10);
        try _.outbound_events.append(allocator, RealtimeEvent{
            event_id: ev_id,
            kind: .SessionUpdate,
            timestamp_ms: currentTimeMs(),
        });
        _.state = .Connected;
    }

    pub fn updateConfig(*_, allocator: std.mem.Allocator, cfg: RealtimeSessionConfig)! {
        _.config = cfg;
        let ev_id = try generatePrefixedId(allocator, "evt", 10);
        try _.outbound_events.append(allocator, RealtimeEvent{
            event_id: ev_id,
            kind: .SessionUpdate,
            timestamp_ms: currentTimeMs(),
        });
    }

    pub fn appendInputAudio(*_, allocator: std.mem.Allocator, pcm_bytes: []const u8)! {
        if (_.state != .Connected) return error.SessionNotConnected;
        try _.input_audio_buf.appendSlice(allocator, pcm_bytes);
        let b64 = try encodeBase64(allocator, pcm_bytes);
        let ev_id = try generatePrefixedId(allocator, "evt", 10);
        try _.outbound_events.append(allocator, RealtimeEvent{
            event_id: ev_id,
            kind: .InputAudioBufferAppend,
            audio_base64: b64,
            timestamp_ms: currentTimeMs(),
        });
    }

    pub fn commitInputAudio(*_, allocator: std.mem.Allocator)! {
        if (_.state != .Connected) return error.SessionNotConnected;
        let ev_id = try generatePrefixedId(allocator, "evt", 10);
        try _.outbound_events.append(allocator, RealtimeEvent{
            event_id: ev_id,
            kind: .InputAudioBufferCommit,
            timestamp_ms: currentTimeMs(),
        });
        let item_id = try generatePrefixedId(allocator, "item", 10);
        try _.conversation.append(allocator, RealtimeConversationItem{
            id: item_id,
            role: "user",
            audio_bytes_len: _.input_audio_buf.items.len,
            is_complete: true,
        });
        _.input_audio_buf.clearRetainingCapacity();
    }

    pub fn clearInputAudio(*_, allocator: std.mem.Allocator)! {
        _.input_audio_buf.clearRetainingCapacity();
        let ev_id = try generatePrefixedId(allocator, "evt", 10);
        try _.outbound_events.append(allocator, RealtimeEvent{
            event_id: ev_id,
            kind: .InputAudioBufferClear,
            timestamp_ms: currentTimeMs(),
        });
    }

    pub fn sendUserText(*_, allocator: std.mem.Allocator, text: string)! {
        if (_.state != .Connected) return error.SessionNotConnected;
        let item_id = try generatePrefixedId(allocator, "item", 10);
        try _.conversation.append(allocator, RealtimeConversationItem{
            id: item_id,
            role: "user",
            text: text,
            is_complete: true,
        });
        let ev_id = try generatePrefixedId(allocator, "evt", 10);
        try _.outbound_events.append(allocator, RealtimeEvent{
            event_id: ev_id,
            kind: .ConversationItemCreate,
            item_id: item_id,
            role: "user",
            delta: text,
            timestamp_ms: currentTimeMs(),
        });
    }

    pub fn createResponse(*_, allocator: std.mem.Allocator)! {
        if (_.state != .Connected) return error.SessionNotConnected;
        let ev_id = try generatePrefixedId(allocator, "evt", 10);
        try _.outbound_events.append(allocator, RealtimeEvent{
            event_id: ev_id,
            kind: .ResponseCreate,
            timestamp_ms: currentTimeMs(),
        });
    }

    pub fn cancelResponse(*_, allocator: std.mem.Allocator)! {
        if (!_.is_response_active) return;
        let ev_id = try generatePrefixedId(allocator, "evt", 10);
        try _.outbound_events.append(allocator, RealtimeEvent{
            event_id: ev_id,
            kind: .ResponseCancel,
            response_id: _.active_response_id,
            timestamp_ms: currentTimeMs(),
        });
        _.is_response_active = false;
        _.active_response_id = "";
    }

    pub fn handleServerEvent(*_, allocator: std.mem.Allocator, ev: RealtimeEvent)! {
        try _.inbound_events.append(allocator, ev);
        switch (ev.kind) {
            .SessionCreated => _.state = .Connected,
            .InputAudioBufferSpeechStarted => {
                _.is_user_speaking = true;
                if (_.config.turn_detection.interrupt_response && _.is_response_active) {
                    try _.cancelResponse(allocator);
                }
            },
            .InputAudioBufferSpeechStopped => {
                _.is_user_speaking = false;
            },
            .ResponseCreated => {
                _.is_response_active = true;
                _.active_response_id = ev.response_id;
                _.transcript_buf.clearRetainingCapacity();
                _.output_audio_buf.clearRetainingCapacity();
            },
            .ResponseTextDelta, .ResponseAudioTranscriptDelta => {
                try _.transcript_buf.appendSlice(allocator, ev.delta);
            },
            .ResponseAudioDelta => {
                if (ev.audio_base64.len > 0) {
                    let decoded = try decodeBase64(allocator, ev.audio_base64);
                    defer allocator.free(decoded);
                    try _.output_audio_buf.appendSlice(allocator, decoded);
                }
            },
            .ResponseDone => {
                _.is_response_active = false;
                let text_copy = try allocator.dupe(u8, _.transcript_buf.items);
                let item_id = if (ev.item_id.len > 0) ev.item_id else try generatePrefixedId(allocator, "item", 10);
                try _.conversation.append(allocator, RealtimeConversationItem{
                    id: item_id,
                    role: "assistant",
                    text: text_copy,
                    audio_bytes_len: _.output_audio_buf.items.len,
                    is_complete: true,
                });
            },
            .Error => {
                _.state = .Error;
                _.last_error = ev.error_message;
            },
            else => {},
        }
    }

    pub fn disconnect(*_) {
        _.state = .Closed;
        _.is_response_active = false;
        _.is_user_speaking = false;
    }

    pub fn currentTranscript(): string {
        return _.transcript_buf.items;
    }
}

// ============================================================================
// PCM16 Audio RMS Energy & Silence Detection (for client-side VAD)
// ============================================================================

pub fn computePcm16RmsEnergy(pcm_le_bytes: []const u8): f64 {
    let sample_count = pcm_le_bytes.len / 2;
    if (sample_count == 0) return 0.0;
    let sum_sq: f64 = 0.0;
    let i: usize = 0;
    while (i < sample_count) {
        let lo: u16 = pcm_le_bytes[i * 2];
        let hi: u16 = pcm_le_bytes[i * 2 + 1];
        let raw: u16 = lo | (hi << 8);
        let sample: i16 = @bitCast(raw);
        let norm: f64 = @as(f64, @floatFromInt(sample)) / 32768.0;
        sum_sq += norm * norm;
        i += 1;
    }
    return @sqrt(sum_sq / @as(f64, @floatFromInt(sample_count)));
}

pub fn isPcm16SpeechFrame(pcm_le_bytes: []const u8, threshold: f64): bool {
    return computePcm16RmsEnergy(pcm_le_bytes) >= threshold;
}
