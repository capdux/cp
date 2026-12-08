// UI Message Stream Protocol v1 (SSE Encoding/Decoding, Writer, Response)
// (1:1 port of ai@7.1.1 src/ui-message-stream/*).

import { strEq } from "cap:ascii";
import { JSONValue, JSONEntry, parseJson, stringifyJson } from "./types.cp";
import { TextStreamPart, TextStreamPartKind } from "./text_stream.cp";
import { HeaderPair, SseEvent, formatSseData, parseSseStream, appendEscapedJsonString } from "./util.cp";
const std = @import("std");

pub const UI_MESSAGE_STREAM_PROTOCOL_HEADER: string = "x-vercel-ai-ui-message-stream";
pub const UI_MESSAGE_STREAM_PROTOCOL_VERSION: string = "v1";
pub const UI_MESSAGE_STREAM_DONE_MARKER: string = "[DONE]";

pub enum UIMessageStreamPartKind {
    Start,
    StartStep,
    TextStart,
    TextDelta,
    TextEnd,
    ReasoningStart,
    ReasoningDelta,
    ReasoningEnd,
    SourceUrl,
    SourceDocument,
    File,
    ToolInputStart,
    ToolInputDelta,
    ToolInputAvailable,
    ToolInputError,
    ToolOutputAvailable,
    ToolOutputError,
    ToolOutputDenied,
    ToolApprovalRequest,
    Data,
    Error,
    FinishStep,
    Finish,
    Abort,
    MessageMetadata,
}

pub fn uiStreamPartKindName(kind: UIMessageStreamPartKind): string {
    switch (kind) {
        .Start => return "start",
        .StartStep => return "start-step",
        .TextStart => return "text-start",
        .TextDelta => return "text-delta",
        .TextEnd => return "text-end",
        .ReasoningStart => return "reasoning-start",
        .ReasoningDelta => return "reasoning-delta",
        .ReasoningEnd => return "reasoning-end",
        .SourceUrl => return "source-url",
        .SourceDocument => return "source-document",
        .File => return "file",
        .ToolInputStart => return "tool-input-start",
        .ToolInputDelta => return "tool-input-delta",
        .ToolInputAvailable => return "tool-input-available",
        .ToolInputError => return "tool-input-error",
        .ToolOutputAvailable => return "tool-output-available",
        .ToolOutputError => return "tool-output-error",
        .ToolOutputDenied => return "tool-output-denied",
        .ToolApprovalRequest => return "tool-approval-request",
        .Data => return "data",
        .Error => return "error",
        .FinishStep => return "finish-step",
        .Finish => return "finish",
        .Abort => return "abort",
        .MessageMetadata => return "message-metadata",
    }
}

pub fn parseUIStreamPartKind(s: string): UIMessageStreamPartKind? {
    if (strEq(s, "start")) return .Start;
    if (strEq(s, "start-step")) return .StartStep;
    if (strEq(s, "text-start")) return .TextStart;
    if (strEq(s, "text-delta")) return .TextDelta;
    if (strEq(s, "text-end")) return .TextEnd;
    if (strEq(s, "reasoning-start")) return .ReasoningStart;
    if (strEq(s, "reasoning-delta")) return .ReasoningDelta;
    if (strEq(s, "reasoning-end")) return .ReasoningEnd;
    if (strEq(s, "source-url")) return .SourceUrl;
    if (strEq(s, "source-document")) return .SourceDocument;
    if (strEq(s, "file")) return .File;
    if (strEq(s, "tool-input-start")) return .ToolInputStart;
    if (strEq(s, "tool-input-delta")) return .ToolInputDelta;
    if (strEq(s, "tool-input-available")) return .ToolInputAvailable;
    if (strEq(s, "tool-input-error")) return .ToolInputError;
    if (strEq(s, "tool-output-available")) return .ToolOutputAvailable;
    if (strEq(s, "tool-output-error")) return .ToolOutputError;
    if (strEq(s, "tool-output-denied")) return .ToolOutputDenied;
    if (strEq(s, "tool-approval-request")) return .ToolApprovalRequest;
    if (strEq(s, "data")) return .Data;
    if (strEq(s, "error")) return .Error;
    if (strEq(s, "finish-step")) return .FinishStep;
    if (strEq(s, "finish")) return .Finish;
    if (strEq(s, "abort")) return .Abort;
    if (strEq(s, "message-metadata")) return .MessageMetadata;
    return null;
}

pub struct UIMessageStreamPart {
    kind: UIMessageStreamPartKind = .TextDelta,
    id: string = "",
    message_id: string = "",
    delta: string = "",
    tool_call_id: string = "",
    tool_name: string = "",
    input: JSONValue = JSONValue.nil(),
    output: JSONValue = JSONValue.nil(),
    error_text: string = "",
    url: string = "",
    title: string = "",
    media_type: string = "",
    data: JSONValue = JSONValue.nil(),
    finish_reason: string = "",
}

pub fn encodeUIMessageStreamPartJson(allocator: std.mem.Allocator, part: UIMessageStreamPart): !string {
    let entries = std.ArrayListUnmanaged(JSONEntry).empty;
    defer entries.deinit(allocator);
    try entries.append(allocator, JSONEntry{
        key: "type",
        value: JSONValue.fromString(uiStreamPartKindName(part.kind)),
    });
    if (part.id.len > 0) {
        try entries.append(allocator, JSONEntry{ key: "id", value: JSONValue.fromString(part.id) });
    }
    if (part.message_id.len > 0) {
        try entries.append(allocator, JSONEntry{ key: "messageId", value: JSONValue.fromString(part.message_id) });
    }
    if (part.delta.len > 0) {
        try entries.append(allocator, JSONEntry{ key: "delta", value: JSONValue.fromString(part.delta) });
    }
    if (part.tool_call_id.len > 0) {
        try entries.append(allocator, JSONEntry{ key: "toolCallId", value: JSONValue.fromString(part.tool_call_id) });
    }
    if (part.tool_name.len > 0) {
        try entries.append(allocator, JSONEntry{ key: "toolName", value: JSONValue.fromString(part.tool_name) });
    }
    if (!part.input.isNull()) {
        try entries.append(allocator, JSONEntry{ key: "input", value: part.input });
    }
    if (!part.output.isNull()) {
        try entries.append(allocator, JSONEntry{ key: "output", value: part.output });
    }
    if (part.error_text.len > 0) {
        try entries.append(allocator, JSONEntry{ key: "errorText", value: JSONValue.fromString(part.error_text) });
    }
    if (part.url.len > 0) {
        try entries.append(allocator, JSONEntry{ key: "url", value: JSONValue.fromString(part.url) });
    }
    if (part.title.len > 0) {
        try entries.append(allocator, JSONEntry{ key: "title", value: JSONValue.fromString(part.title) });
    }
    if (part.media_type.len > 0) {
        try entries.append(allocator, JSONEntry{ key: "mediaType", value: JSONValue.fromString(part.media_type) });
    }
    if (!part.data.isNull()) {
        try entries.append(allocator, JSONEntry{ key: "data", value: part.data });
    }
    if (part.finish_reason.len > 0) {
        try entries.append(allocator, JSONEntry{ key: "finishReason", value: JSONValue.fromString(part.finish_reason) });
    }
    return try stringifyJson(allocator, JSONValue.fromObject(entries.items));
}

pub fn decodeUIMessageStreamPartJson(allocator: std.mem.Allocator, raw_json: string): !UIMessageStreamPart {
    let obj = try parseJson(allocator, raw_json);
    let type_str = obj.getStringField("type") orelse return error.MissingStreamPartType;
    let kind = parseUIStreamPartKind(type_str) orelse return error.UnknownStreamPartType;
    return UIMessageStreamPart{
        kind: kind,
        id: obj.getStringField("id") orelse "",
        message_id: obj.getStringField("messageId") orelse "",
        delta: obj.getStringField("delta") orelse "",
        tool_call_id: obj.getStringField("toolCallId") orelse "",
        tool_name: obj.getStringField("toolName") orelse "",
        input: obj.getField("input") orelse JSONValue.nil(),
        output: obj.getField("output") orelse JSONValue.nil(),
        error_text: obj.getStringField("errorText") orelse "",
        url: obj.getStringField("url") orelse "",
        title: obj.getStringField("title") orelse "",
        media_type: obj.getStringField("mediaType") orelse "",
        data: obj.getField("data") orelse JSONValue.nil(),
        finish_reason: obj.getStringField("finishReason") orelse "",
    };
}

pub struct UIMessageStream {
    parts: std.ArrayListUnmanaged(UIMessageStreamPart) = std.ArrayListUnmanaged(UIMessageStreamPart).empty,
    closed: bool = false,

    pub static fn init(): UIMessageStream {
        return UIMessageStream{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.parts.deinit(allocator);
    }

    pub fn write(*_, allocator: std.mem.Allocator, part: UIMessageStreamPart)! {
        if (_.closed) return error.StreamClosed;
        try _.parts.append(allocator, part);
    }

    pub fn merge(*_, allocator: std.mem.Allocator, other_parts: []const UIMessageStreamPart)! {
        if (_.closed) return error.StreamClosed;
        for (p of other_parts) {
            try _.parts.append(allocator, p);
        }
    }

    pub fn close(*_) {
        _.closed = true;
    }

    pub fn toSseString(allocator: std.mem.Allocator): !string {
        let buf = std.ArrayListUnmanaged(u8).empty;
        errdefer buf.deinit(allocator);
        for (p of _.parts.items) {
            let json_str = try encodeUIMessageStreamPartJson(allocator, p);
            defer allocator.free(json_str);
            let sse = try formatSseData(allocator, json_str);
            defer allocator.free(sse);
            try buf.appendSlice(allocator, sse);
        }
        let done_sse = try formatSseData(allocator, UI_MESSAGE_STREAM_DONE_MARKER);
        defer allocator.free(done_sse);
        try buf.appendSlice(allocator, done_sse);
        return try buf.toOwnedSlice(allocator);
    }
}

pub fn createUIMessageStream(): UIMessageStream {
    return UIMessageStream.init();
}

pub fn parseUIMessageStreamSse(allocator: std.mem.Allocator, sse_raw: string): ![]UIMessageStreamPart {
    let events = try parseSseStream(allocator, sse_raw);
    defer allocator.free(events);

    let out = std.ArrayListUnmanaged(UIMessageStreamPart).empty;
    errdefer out.deinit(allocator);

    for (ev of events) {
        if (strEq(ev.data, UI_MESSAGE_STREAM_DONE_MARKER)) break;
        if (ev.data.len == 0) continue;
        let part = try decodeUIMessageStreamPartJson(allocator, ev.data);
        try out.append(allocator, part);
    }
    return try out.toOwnedSlice(allocator);
}

pub struct UIMessageStreamResponse {
    status: u16 = 200,
    headers: []const HeaderPair = [],
    body: string = "",
}

pub fn createUIMessageStreamHeaders(allocator: std.mem.Allocator): ![]HeaderPair {
    let headers = try allocator.alloc(HeaderPair, 4);
    headers[0] = HeaderPair{ name: "content-type", value: "text/event-stream; charset=utf-8" };
    headers[1] = HeaderPair{ name: "cache-control", value: "no-cache" };
    headers[2] = HeaderPair{ name: "connection", value: "keep-alive" };
    headers[3] = HeaderPair{ name: UI_MESSAGE_STREAM_PROTOCOL_HEADER, value: UI_MESSAGE_STREAM_PROTOCOL_VERSION };
    return headers;
}

pub fn createUIMessageStreamResponse(
    allocator: std.mem.Allocator,
    stream: *const UIMessageStream,
    status: u16
): !UIMessageStreamResponse {
    let body = try stream.toSseString(allocator);
    let headers = try createUIMessageStreamHeaders(allocator);
    return UIMessageStreamResponse{
        status: if (status == 0) 200 else status,
        headers: headers,
        body: body,
    };
}

pub fn textStreamPartsToUIMessageStream(
    allocator: std.mem.Allocator,
    parts: []const TextStreamPart,
    message_id: string
): !UIMessageStream {
    let ui_stream = UIMessageStream.init();
    errdefer ui_stream.deinit(allocator);

    for (p of parts) {
        switch (p.kind) {
            .Start => try ui_stream.write(allocator, UIMessageStreamPart{ kind: .Start, message_id: message_id }),
            .StartStep => try ui_stream.write(allocator, UIMessageStreamPart{ kind: .StartStep }),
            .TextStart => try ui_stream.write(allocator, UIMessageStreamPart{ kind: .TextStart, id: p.id }),
            .TextDelta => try ui_stream.write(allocator, UIMessageStreamPart{ kind: .TextDelta, id: p.id, delta: p.text }),
            .TextEnd => try ui_stream.write(allocator, UIMessageStreamPart{ kind: .TextEnd, id: p.id }),
            .ReasoningStart => try ui_stream.write(allocator, UIMessageStreamPart{ kind: .ReasoningStart, id: p.id }),
            .ReasoningDelta => try ui_stream.write(allocator, UIMessageStreamPart{ kind: .ReasoningDelta, id: p.id, delta: p.text }),
            .ReasoningEnd => try ui_stream.write(allocator, UIMessageStreamPart{ kind: .ReasoningEnd, id: p.id }),
            .ToolCall => {
                if (tc := p.tool_call) {
                    try ui_stream.write(allocator, UIMessageStreamPart{
                        kind: .ToolInputAvailable,
                        tool_call_id: tc.tool_call_id,
                        tool_name: tc.tool_name,
                        input: tc.input,
                    });
                }
            },
            .ToolResult => {
                if (tr := p.tool_result) {
                    if (tr.is_error) {
                        try ui_stream.write(allocator, UIMessageStreamPart{
                            kind: .ToolOutputError,
                            tool_call_id: tr.tool_call_id,
                            error_text: tr.error_message,
                        });
                    } else {
                        try ui_stream.write(allocator, UIMessageStreamPart{
                            kind: .ToolOutputAvailable,
                            tool_call_id: tr.tool_call_id,
                            output: tr.output,
                        });
                    }
                }
            },
            .Source => {
                if (src := p.source) {
                    try ui_stream.write(allocator, UIMessageStreamPart{
                        kind: .SourceUrl,
                        id: src.id,
                        url: src.url,
                        title: src.title,
                    });
                }
            },
            .Error => try ui_stream.write(allocator, UIMessageStreamPart{ kind: .Error, error_text: p.error_message }),
            .FinishStep => try ui_stream.write(allocator, UIMessageStreamPart{ kind: .FinishStep }),
            .Finish => try ui_stream.write(allocator, UIMessageStreamPart{ kind: .Finish }),
            .Abort => try ui_stream.write(allocator, UIMessageStreamPart{ kind: .Abort }),
            else => {},
        }
    }
    ui_stream.close();
    return ui_stream;
}
