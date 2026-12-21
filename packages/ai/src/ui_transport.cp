// UI Chat Transports, Stream Processors & UI Message Validators
// (1:1 port of ai@7.1.1 src/ui/chat-transport.ts, default-chat-transport.ts,
// direct-chat-transport.ts, http-chat-transport.ts, text-stream-chat-transport.ts,
// websocket-chat-transport.ts, process-text-stream.ts, process-ui-message-stream.ts,
// transform-text-to-ui-message-stream.ts, validate-ui-messages.ts).

import { strEq } from "cap:ascii";
import { AIError, apiCallError, APICallErrorParams, invalidArgumentError } from "./errors.cp";
import { JSONValue, JSONEntry, LanguageModelV2, stringifyJson } from "./types.cp";
import { UIMessage, UIMessagePart, UIMessageRole, UIMessagePartKind, Chat, convertUIMessagesToCoreMessages } from "./ui.cp";
import { UIMessageStreamPart, UIMessageStreamPartKind, parseUIMessageStreamSse, textStreamPartsToUIMessageStream } from "./ui_message_stream.cp";
import { streamText, StreamTextOptions } from "./stream_text.cp";
import { HeaderPair, generatePrefixedId } from "./util.cp";
const std = @import("std");

// ============================================================================
// UI Message Validation (validate-ui-messages.ts)
// ============================================================================

pub struct UIMessageValidationIssue {
    message_index: usize = 0,
    part_index: usize? = null,
    message: string = "",
}

pub struct UIMessageValidationResult {
    valid: bool = true,
    issues: []const UIMessageValidationIssue = [],
}

pub fn validateUIMessages(
    allocator: std.mem.Allocator,
    messages: []const UIMessage
): !UIMessageValidationResult {
    let issues = std.ArrayListUnmanaged(UIMessageValidationIssue).empty;
    errdefer issues.deinit(allocator);

    let i: usize = 0;
    while (i < messages.len) {
        let m = messages[i];
        if (m.id.len == 0) {
            try issues.append(allocator, UIMessageValidationIssue{
                message_index: i,
                message: "UIMessage must have a non-empty id",
            });
        }
        let j: usize = 0;
        while (j < m.parts.items.len) {
            let p = m.parts.items[j];
            if (p.kind == .ToolInvocation) {
                if (p.tool_call_id.len == 0) {
                    try issues.append(allocator, UIMessageValidationIssue{
                        message_index: i,
                        part_index: j,
                        message: "ToolInvocation part must have a non-empty tool_call_id",
                    });
                }
                if (p.tool_name.len == 0) {
                    try issues.append(allocator, UIMessageValidationIssue{
                        message_index: i,
                        part_index: j,
                        message: "ToolInvocation part must have a non-empty tool_name",
                    });
                }
            } else if (p.kind == .SourceUrl && p.url.len == 0) {
                try issues.append(allocator, UIMessageValidationIssue{
                    message_index: i,
                    part_index: j,
                    message: "SourceUrl part must have a non-empty url",
                });
            }
            j += 1;
        }
        i += 1;
    }

    let owned = try issues.toOwnedSlice(allocator);
    return UIMessageValidationResult{
        valid: owned.len == 0,
        issues: owned,
    };
}

// ============================================================================
// Process UI Message Stream & Text Stream into Chat State
// ============================================================================

pub fn processUIMessageStreamParts(
    allocator: std.mem.Allocator,
    chat: *Chat,
    parts: []const UIMessageStreamPart
)! {
    let started: bool = false;
    for (p of parts) {
        switch (p.kind) {
            .Start => {
                try chat.beginAssistantStream(allocator, if (p.message_id.len > 0) p.message_id else null);
                started = true;
            },
            .TextDelta => {
                if (!started) {
                    try chat.beginAssistantStream(allocator, null);
                    started = true;
                }
                try chat.appendAssistantTextDelta(allocator, p.delta);
            },
            .ReasoningDelta => {
                if (!started) {
                    try chat.beginAssistantStream(allocator, null);
                    started = true;
                }
                try chat.appendAssistantReasoningDelta(allocator, p.delta);
            },
            .ToolInputAvailable => {
                if (!started) {
                    try chat.beginAssistantStream(allocator, null);
                    started = true;
                }
                try chat.addToolCall(allocator, p.tool_call_id, p.tool_name, p.input);
            },
            .ToolOutputAvailable => {
                * = chat.addToolOutput(p.tool_call_id, p.output, false, "");
            },
            .ToolOutputError => {
                * = chat.addToolOutput(p.tool_call_id, JSONValue.nil(), true, p.error_text);
            },
            .SourceUrl => {
                if (!started) {
                    try chat.beginAssistantStream(allocator, null);
                    started = true;
                }
                let last_idx = chat.messages.items.len - 1;
                try chat.messages.items[last_idx].parts.append(allocator, UIMessagePart.sourceUrlPart(p.url, p.title));
            },
            .Data => {
                if (!started) {
                    try chat.beginAssistantStream(allocator, null);
                    started = true;
                }
                let last_idx = chat.messages.items.len - 1;
                try chat.messages.items[last_idx].parts.append(allocator, UIMessagePart.dataPart("data", p.data));
            },
            .Error => {
                chat.setError(p.error_text);
                return;
            },
            .Finish, .Abort => {
                chat.finishStream();
            },
            else => {},
        }
    }
    if (chat.status == .Streaming) {
        chat.finishStream();
    }
}

pub fn processUIMessageSseString(
    allocator: std.mem.Allocator,
    chat: *Chat,
    sse_payload: string
)! {
    let parts = try parseUIMessageStreamSse(allocator, sse_payload);
    defer { unsafe { allocator.free(parts); } }
    try processUIMessageStreamParts(allocator, chat, parts);
}

pub fn processTextStreamIntoChat(
    allocator: std.mem.Allocator,
    chat: *Chat,
    text_chunks: []const string
)! {
    try chat.beginAssistantStream(allocator, null);
    for (chunk of text_chunks) {
        if (chunk.len > 0) {
            try chat.appendAssistantTextDelta(allocator, chunk);
        }
    }
    chat.finishStream();
}

pub fn transformTextChunksToUIStreamParts(
    allocator: std.mem.Allocator,
    chunks: []const string,
    message_id: string
): ![]UIMessageStreamPart {
    let out = std.ArrayListUnmanaged(UIMessageStreamPart).empty;
    errdefer out.deinit(allocator);
    let mid = if (message_id.len > 0) message_id else try generatePrefixedId(allocator, "msg", 12);
    try out.append(allocator, UIMessageStreamPart{ kind: .Start, message_id: mid });
    try out.append(allocator, UIMessageStreamPart{ kind: .TextStart, id: "txt-0" });
    for (c of chunks) {
        try out.append(allocator, UIMessageStreamPart{ kind: .TextDelta, id: "txt-0", delta: c });
    }
    try out.append(allocator, UIMessageStreamPart{ kind: .TextEnd, id: "txt-0" });
    try out.append(allocator, UIMessageStreamPart{ kind: .Finish, finish_reason: "stop" });
    return try out.toOwnedSlice(allocator);
}

// ============================================================================
// Chat Transports (DirectChatTransport, HttpChatTransportConfig, WebSocketChatTransportConfig)
// ============================================================================

pub enum ChatTransportKind {
    Direct,
    HttpSse,
    TextStream,
    WebSocket,
}

pub struct HttpChatTransportConfig {
    api_url: string = "/api/chat",
    headers: []const HeaderPair = [],
    credentials: string = "same-origin",
    send_extra_body: JSONValue = JSONValue.nil(),
}

pub struct HttpChatRequestPayload {
    url: string,
    method: string = "POST",
    headers: []const HeaderPair = [],
    body_json: string = "",
}

pub fn buildHttpChatRequest(
    allocator: std.mem.Allocator,
    cfg: HttpChatTransportConfig,
    chat_id: string,
    messages: []const UIMessage
): !HttpChatRequestPayload {
    let msg_vals = try unsafe { allocator.alloc(JSONValue, messages.len) };
    let i: usize = 0;
    while (i < messages.len) {
        let txt = try messages[i].getText(allocator);
        let role_str = switch (messages[i].role) {
            .System => "system",
            .User => "user",
            .Assistant => "assistant",
        };
        let entries = try unsafe { allocator.alloc(JSONEntry, 3) };
        entries[0] = JSONEntry{ key: "id", value: JSONValue.fromString(messages[i].id) };
        entries[1] = JSONEntry{ key: "role", value: JSONValue.fromString(role_str) };
        entries[2] = JSONEntry{ key: "content", value: JSONValue.fromString(txt) };
        msg_vals[i] = JSONValue.fromObject(entries);
        i += 1;
    }

    let root_entries = [
        JSONEntry{ key: "id", value: JSONValue.fromString(chat_id) },
        JSONEntry{ key: "messages", value: JSONValue.fromArray(msg_vals) },
    ];
    let body = try stringifyJson(allocator, JSONValue.fromObject(&root_entries));
    return HttpChatRequestPayload{
        url: cfg.api_url,
        method: "POST",
        headers: cfg.headers,
        body_json: body,
    };
}

pub struct DirectChatTransport {
    model: LanguageModelV2,
    system: string? = null,

    pub static fn init(model: LanguageModelV2, system: string?): DirectChatTransport {
        return DirectChatTransport{ model: model, system: system };
    }

    pub fn sendMessages(allocator: std.mem.Allocator, chat: *Chat)! {
        let core_msgs = try convertUIMessagesToCoreMessages(allocator, chat.messages.items);
        let stream_res = try streamText(allocator, StreamTextOptions{
            model: _.model,
            system: _.system,
            messages: core_msgs,
        });
        let mid = try generatePrefixedId(allocator, "msg", 12);
        let ui_stream = try textStreamPartsToUIMessageStream(allocator, stream_res.full_stream, mid);
        defer ui_stream.deinit(allocator);
        try processUIMessageStreamParts(allocator, chat, ui_stream.parts.items);
    }
}

pub fn createUIApiCallError(
    url: string,
    status_code: u16,
    response_body: string
): AIError {
    return apiCallError(APICallErrorParams{
        message: "UI Chat API call failed",
        url: url,
        status_code: status_code,
        response_body: response_body,
    });
}
