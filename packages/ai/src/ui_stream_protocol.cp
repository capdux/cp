// UI Message Stream Protocol Extensions: Legacy Data Stream v0 Codec, Keep-Alive SSE,
// Stream Reader/Accumulator & Outcome Classifier
// (1:1 port of ai@7.1.1 src/ui-message-stream/create-sse-stream-with-keep-alive.ts,
// read-ui-message-stream.ts, handle-ui-message-stream-finish.ts, ui-message-stream-outcome.ts,
// get-model-tool-error-text.ts, get-response-ui-message-id.ts).

import { strEq } from "cap:ascii";
import { JSONValue, JSONEntry, parseJson, stringifyJson } from "./types.cp";
import { UIMessage, UIMessageRole, UIMessagePart } from "./ui.cp";
import {
    UIMessageStreamPart,
    UIMessageStreamPartKind,
    UIMessageStream,
    encodeUIMessageStreamPartJson,
    decodeUIMessageStreamPartJson,
} from "./ui_message_stream.cp";
import { formatSseComment, formatSseData, trimWhitespace, generatePrefixedId } from "./util.cp";
const std = @import("std");

import { OwnedBytes } from "cap:col";

// ============================================================================
// UI Message Stream Outcome & Response ID Helpers
// ============================================================================

pub enum UIMessageStreamOutcome {
    Finished,
    Aborted,
    Errored,
    Incomplete,
}

pub fn classifyUIMessageStreamOutcome(parts: []const UIMessageStreamPart): UIMessageStreamOutcome {
    let i = parts.len;
    while (i > 0) {
        i -= 1;
        switch (parts[i].kind) {
            .Finish => return .Finished,
            .Abort => return .Aborted,
            .Error => return .Errored,
            else => {},
        }
    }
    return .Incomplete;
}

pub fn getResponseUIMessageId(
    allocator: std.mem.Allocator,
    original_messages: []const UIMessage,
    explicit_id: string?
): !string {
    if (eid := explicit_id) {
        if (eid.len > 0) return eid;
    }
    if (original_messages.len > 0) {
        let last = original_messages[original_messages.len - 1];
        if (last.role == .Assistant && last.id.len > 0) {
            return last.id;
        }
    }
    return try generatePrefixedId(allocator, "msg", 12);
}

pub fn getModelToolErrorText(error_message: string, fallback: string): string {
    if (error_message.len > 0) return error_message;
    if (fallback.len > 0) return fallback;
    return "An error occurred while executing the tool.";
}

// ============================================================================
// Read UI Message Stream -> Materialized UIMessage Snapshot Sequence
// (1:1 port of src/ui-message-stream/read-ui-message-stream.ts)
// ============================================================================

pub struct ReadUIStreamResult {
    message: UIMessage,
    outcome: UIMessageStreamOutcome = .Incomplete,
    error_text: string = "",
    finish_reason: string = "",
    step_count: usize = 0,
}

pub fn readUIMessageStreamToMessage(
    allocator: std.mem.Allocator,
    parts: []const UIMessageStreamPart,
    fallback_id: string
): !ReadUIStreamResult {
    let mid = if (fallback_id.len > 0) fallback_id else try generatePrefixedId(allocator, "msg", 12);
    let msg = UIMessage{
        id: mid,
        role: .Assistant,
    };
    let outcome: UIMessageStreamOutcome = .Incomplete;
    let err_txt: string = "";
    let fin_reason: string = "";
    let steps: usize = 0;

    for (p of parts) {
        switch (p.kind) {
            .Start => {
                if (p.message_id.len > 0) msg.id = p.message_id;
            },
            .StartStep => {
                steps += 1;
                try msg.parts.append(allocator, UIMessagePart.stepStart());
            },
            .TextDelta => {
                if (msg.parts.items.len > 0 && msg.parts.items[msg.parts.items.len - 1].kind == .Text) {
                    let prev = msg.parts.items[msg.parts.items.len - 1].text;
                    msg.parts.items[msg.parts.items.len - 1].text = try std.fmt.allocPrint(allocator, "{s}{s}", .{ prev, p.delta });
                } else {
                    try msg.parts.append(allocator, UIMessagePart.textPart(p.delta));
                }
            },
            .ReasoningDelta => {
                if (msg.parts.items.len > 0 && msg.parts.items[msg.parts.items.len - 1].kind == .Reasoning) {
                    let prev = msg.parts.items[msg.parts.items.len - 1].text;
                    msg.parts.items[msg.parts.items.len - 1].text = try std.fmt.allocPrint(allocator, "{s}{s}", .{ prev, p.delta });
                } else {
                    try msg.parts.append(allocator, UIMessagePart.reasoningPart(p.delta));
                }
            },
            .ToolInputAvailable => {
                try msg.parts.append(allocator, UIMessagePart.toolPart(p.tool_call_id, p.tool_name, p.input));
            },
            .ToolOutputAvailable => {
                let idx: usize = 0;
                while (idx < msg.parts.items.len) {
                    if (msg.parts.items[idx].kind == .ToolInvocation && strEq(msg.parts.items[idx].tool_call_id, p.tool_call_id)) {
                        msg.parts.items[idx].output = p.output;
                        msg.parts.items[idx].tool_state = .OutputAvailable;
                        break;
                    }
                    idx += 1;
                }
            },
            .ToolOutputError => {
                let idx: usize = 0;
                while (idx < msg.parts.items.len) {
                    if (msg.parts.items[idx].kind == .ToolInvocation && strEq(msg.parts.items[idx].tool_call_id, p.tool_call_id)) {
                        msg.parts.items[idx].error_text = p.error_text;
                        msg.parts.items[idx].tool_state = .OutputError;
                        break;
                    }
                    idx += 1;
                }
            },
            .SourceUrl => {
                try msg.parts.append(allocator, UIMessagePart.sourceUrlPart(p.url, p.title));
            },
            .Data => {
                try msg.parts.append(allocator, UIMessagePart.dataPart("data", p.data));
            },
            .MessageMetadata => {
                msg.metadata = p.data;
            },
            .Error => {
                outcome = .Errored;
                err_txt = p.error_text;
            },
            .Abort => {
                outcome = .Aborted;
            },
            .Finish => {
                outcome = .Finished;
                fin_reason = p.finish_reason;
            },
            else => {},
        }
    }

    return ReadUIStreamResult{
        message: msg,
        outcome: outcome,
        error_text: err_txt,
        finish_reason: fin_reason,
        step_count: steps,
    };
}

// ============================================================================
// Keep-Alive SSE Formatter (create-sse-stream-with-keep-alive.ts)
// ============================================================================

pub fn formatSseStreamWithKeepAlives(
    allocator: std.mem.Allocator,
    parts: []const UIMessageStreamPart,
    keep_alive_every_n_parts: usize
): !string {
    let buf = OwnedBytes.init(allocator);
    let interval = if (keep_alive_every_n_parts == 0) 10 else keep_alive_every_n_parts;
    let i: usize = 0;
    while (i < parts.len) {
        if (i > 0 && (i % interval) == 0) {
            let ka = try formatSseComment(allocator, "keep-alive");
            defer { unsafe { allocator.free(ka); } }
            try buf.appendSlice(ka);
        }
        let j = try encodeUIMessageStreamPartJson(allocator, parts[i]);
        defer { unsafe { allocator.free(j); } }
        let sse = try formatSseData(allocator, j);
        defer { unsafe { allocator.free(sse); } }
        try buf.appendSlice(sse);
        i += 1;
    }
    let done = try formatSseData(allocator, "[DONE]");
    defer { unsafe { allocator.free(done); } }
    try buf.appendSlice(done);
    return try buf.toOwnedSlice();
}

// ============================================================================
// Legacy Data Stream Protocol v0 Encoder / Decoder (`0:"text"\n`, `3:"err"\n`, `d:{...}\n`)
// ============================================================================

pub fn encodeLegacyDataStreamPart(allocator: std.mem.Allocator, part: UIMessageStreamPart): !string {
    switch (part.kind) {
        .TextDelta => {
            let s = try stringifyJson(allocator, JSONValue.fromString(part.delta));
            defer { unsafe { allocator.free(s); } }
            return try std.fmt.allocPrint(allocator, "0:{s}\n", .{s});
        },
        .ReasoningDelta => {
            let s = try stringifyJson(allocator, JSONValue.fromString(part.delta));
            defer { unsafe { allocator.free(s); } }
            return try std.fmt.allocPrint(allocator, "g:{s}\n", .{s});
        },
        .Error => {
            let s = try stringifyJson(allocator, JSONValue.fromString(part.error_text));
            defer { unsafe { allocator.free(s); } }
            return try std.fmt.allocPrint(allocator, "3:{s}\n", .{s});
        },
        .Data => {
            let s = try stringifyJson(allocator, part.data);
            defer { unsafe { allocator.free(s); } }
            return try std.fmt.allocPrint(allocator, "2:[{s}]\n", .{s});
        },
        .Finish => {
            let entries = [
                JSONEntry{ key: "finishReason", value: JSONValue.fromString(if (part.finish_reason.len > 0) part.finish_reason else "stop") },
            ];
            let s = try stringifyJson(allocator, JSONValue.fromObject(&entries));
            defer { unsafe { allocator.free(s); } }
            return try std.fmt.allocPrint(allocator, "d:{s}\n", .{s});
        },
        else => return try unsafe { allocator.dupe(u8, "") },
    }
}

pub fn decodeLegacyDataStreamLine(allocator: std.mem.Allocator, line: string): !UIMessageStreamPart? {
    let trimmed = trimWhitespace(line);
    if (trimmed.len < 2 || trimmed[1] != ':') return null;
    let code = trimmed[0];
    let payload = trimmed[2..];
    switch (code) {
        '0' => {
            let v = try parseJson(allocator, payload);
            return UIMessageStreamPart{ kind: .TextDelta, delta: v.asString() orelse "" };
        },
        'g' => {
            let v = try parseJson(allocator, payload);
            return UIMessageStreamPart{ kind: .ReasoningDelta, delta: v.asString() orelse "" };
        },
        '3' => {
            let v = try parseJson(allocator, payload);
            return UIMessageStreamPart{ kind: .Error, error_text: v.asString() orelse "" };
        },
        '2' => {
            let v = try parseJson(allocator, payload);
            return UIMessageStreamPart{ kind: .Data, data: v };
        },
        'd' => {
            let v = try parseJson(allocator, payload);
            return UIMessageStreamPart{ kind: .Finish, finish_reason: v.getStringField("finishReason") orelse "stop" };
        },
        else => return null,
    }
}
