// Prompt & Message Standardization, Conversion & Pruning
// (1:1 port of ai@7.1.1 src/prompt/* & src/generate-text/prune-messages.ts).

import { strEq } from "cap:ascii";
import { AIError, invalidPromptError, invalidMessageRoleError, messageConversionError } from "./errors.cp";
import { JSONValue, ProviderMetadata, ModelPromptMessage, parseJson, stringifyJson } from "./types.cp";
import { eqlIgnoreCase, parseDataUrl, isHttpUrl, isDataUrl, detectMediaType, estimateTokens } from "./util.cp";
const std = @import("std");

pub enum MessageRole {
    System,
    User,
    Assistant,
    Tool,
}

pub fn messageRoleName(role: MessageRole): string {
    switch (role) {
        .System => return "system",
        .User => return "user",
        .Assistant => return "assistant",
        .Tool => return "tool",
    }
}

pub fn parseMessageRole(s: string): MessageRole? {
    if (eqlIgnoreCase(s, "system")) return .System;
    if (eqlIgnoreCase(s, "user")) return .User;
    if (eqlIgnoreCase(s, "assistant")) return .Assistant;
    if (eqlIgnoreCase(s, "tool")) return .Tool;
    return null;
}

pub enum ContentPartKind {
    Text,
    Image,
    File,
    Reasoning,
    RedactedReasoning,
    ToolCall,
    ToolResult,
    ToolApprovalRequest,
    ToolApprovalResponse,
}

pub struct ContentPart {
    kind: ContentPartKind = .Text,
    text: string = "",
    data_bytes: []const u8 = [],
    data_url: string = "",
    media_type: string = "",
    filename: string = "",
    signature: string = "",
    tool_call_id: string = "",
    tool_name: string = "",
    tool_input: JSONValue = JSONValue.nil(),
    tool_input_json: string = "",
    tool_output: JSONValue = JSONValue.nil(),
    tool_output_json: string = "",
    is_error: bool = false,
    approval_id: string = "",
    approved: bool = false,
    approval_reason: string = "",
    provider_options: ProviderMetadata = ProviderMetadata.empty(),

    pub static fn textPart(t: string): ContentPart {
        return ContentPart{ kind: .Text, text: t };
    }

    pub static fn reasoningPart(t: string, sig: string): ContentPart {
        return ContentPart{ kind: .Reasoning, text: t, signature: sig };
    }

    pub static fn redactedReasoningPart(data: string): ContentPart {
        return ContentPart{ kind: .RedactedReasoning, text: data };
    }

    pub static fn imageUrlPart(url: string, media_type: string): ContentPart {
        return ContentPart{ kind: .Image, data_url: url, media_type: media_type };
    }

    pub static fn imageBytesPart(bytes: []const u8, media_type: string): ContentPart {
        let mt = if (media_type.len > 0) media_type else detectMediaType(bytes);
        return ContentPart{ kind: .Image, data_bytes: bytes, media_type: mt };
    }

    pub static fn filePart(bytes: []const u8, media_type: string, filename: string): ContentPart {
        let mt = if (media_type.len > 0) media_type else detectMediaType(bytes);
        return ContentPart{ kind: .File, data_bytes: bytes, media_type: mt, filename: filename };
    }

    pub static fn toolCallPart(id: string, name: string, input: JSONValue, input_json: string): ContentPart {
        return ContentPart{
            kind: .ToolCall,
            tool_call_id: id,
            tool_name: name,
            tool_input: input,
            tool_input_json: input_json,
        };
    }

    pub static fn toolResultPart(id: string, name: string, output: JSONValue, output_json: string, is_err: bool): ContentPart {
        return ContentPart{
            kind: .ToolResult,
            tool_call_id: id,
            tool_name: name,
            tool_output: output,
            tool_output_json: output_json,
            is_error: is_err,
        };
    }
}

pub struct CoreMessage {
    role: MessageRole = .User,
    content_text: string = "",
    parts: []const ContentPart = [],
    provider_options: ProviderMetadata = ProviderMetadata.empty(),

    pub fn hasParts(): bool {
        return _.parts.len > 0;
    }

    pub fn isEmpty(): bool {
        return _.content_text.len == 0 && _.parts.len == 0;
    }

    pub fn extractText(allocator: std.mem.Allocator): !string {
        if (_.parts.len == 0) {
            return try allocator.dupe(u8, _.content_text);
        }
        let buf = std.ArrayListUnmanaged(u8).empty;
        errdefer buf.deinit(allocator);
        if (_.content_text.len > 0) {
            try buf.appendSlice(allocator, _.content_text);
        }
        for (p of _.parts) {
            if (p.kind == .Text && p.text.len > 0) {
                try buf.appendSlice(allocator, p.text);
            }
        }
        return try buf.toOwnedSlice(allocator);
    }

    pub fn extractReasoning(allocator: std.mem.Allocator): !string {
        let buf = std.ArrayListUnmanaged(u8).empty;
        errdefer buf.deinit(allocator);
        for (p of _.parts) {
            if (p.kind == .Reasoning && p.text.len > 0) {
                try buf.appendSlice(allocator, p.text);
            }
        }
        return try buf.toOwnedSlice(allocator);
    }

    pub fn estimateTokenCount(): u64 {
        let total: u64 = 4; // role framing overhead
        if (_.content_text.len > 0) {
            total += estimateTokens(_.content_text);
        }
        for (p of _.parts) {
            switch (p.kind) {
                .Text, .Reasoning => total += estimateTokens(p.text),
                .ToolCall => total += estimateTokens(p.tool_name) + estimateTokens(p.tool_input_json) + 8,
                .ToolResult => total += estimateTokens(p.tool_name) + estimateTokens(p.tool_output_json) + 8,
                .Image => total += 256,
                .File => total += 128,
                else => total += 4,
            }
        }
        return total;
    }
}

pub fn systemMessage(text: string): CoreMessage {
    return CoreMessage{ role: .System, content_text: text };
}

pub fn userMessage(text: string): CoreMessage {
    return CoreMessage{ role: .User, content_text: text };
}

pub fn userPartsMessage(parts: []const ContentPart): CoreMessage {
    return CoreMessage{ role: .User, parts: parts };
}

pub fn assistantMessage(text: string): CoreMessage {
    return CoreMessage{ role: .Assistant, content_text: text };
}

pub fn assistantPartsMessage(parts: []const ContentPart): CoreMessage {
    return CoreMessage{ role: .Assistant, parts: parts };
}

pub fn toolResultMessage(parts: []const ContentPart): CoreMessage {
    return CoreMessage{ role: .Tool, parts: parts };
}

// ============================================================================
// Prompt Standardization & Validation (standardizePrompt / validatePrompt)
// ============================================================================

pub struct PromptInput {
    system: string? = null,
    prompt: string? = null,
    messages: []const CoreMessage = [],
}

pub enum PromptMode {
    Prompt,
    Messages,
}

pub struct StandardizedPrompt {
    mode: PromptMode = .Prompt,
    system: string = "",
    messages: []const CoreMessage = [],
}

pub struct PromptValidationResult {
    valid: bool = true,
    err_info: AIError? = null,
}

pub fn validatePrompt(allocator: std.mem.Allocator, input: PromptInput): !PromptValidationResult {
    let has_prompt = input.prompt != null;
    let has_messages = input.messages.len > 0;
    if (has_prompt && has_messages) {
        let e = try invalidPromptError(
            allocator,
            "prompt+messages",
            "prompt and messages cannot both be provided",
            ""
        );
        return PromptValidationResult{ valid: false, err_info: e };
    }
    if (!has_prompt && !has_messages) {
        let e = try invalidPromptError(
            allocator,
            "empty",
            "either prompt or messages must be provided",
            ""
        );
        return PromptValidationResult{ valid: false, err_info: e };
    }
    for (msg of input.messages) {
        if (msg.role == .Tool) {
            for (p of msg.parts) {
                if (p.kind != .ToolResult && p.kind != .ToolApprovalResponse) {
                    let e = try invalidPromptError(
                        allocator,
                        "tool_message",
                        "tool role message may only contain tool-result or tool-approval-response parts",
                        ""
                    );
                    return PromptValidationResult{ valid: false, err_info: e };
                }
            }
        }
        if (msg.role == .System && msg.parts.len > 0) {
            for (p of msg.parts) {
                if (p.kind != .Text) {
                    let e = try invalidPromptError(
                        allocator,
                        "system_message",
                        "system role message may only contain text content",
                        ""
                    );
                    return PromptValidationResult{ valid: false, err_info: e };
                }
            }
        }
    }
    return PromptValidationResult{ valid: true, err_info: null };
}

pub fn standardizePrompt(allocator: std.mem.Allocator, input: PromptInput): !StandardizedPrompt {
    let vr = try validatePrompt(allocator, input);
    if (!vr.valid) {
        return error.InvalidPrompt;
    }
    let sys_text: string = "";
    if (s := input.system) {
        sys_text = s;
    }
    if (p := input.prompt) {
        let msgs = try allocator.alloc(CoreMessage, 1);
        msgs[0] = userMessage(p);
        return StandardizedPrompt{
            mode: .Prompt,
            system: sys_text,
            messages: msgs,
        };
    }
    // Extract leading system messages if system wasn't explicitly set
    let out = std.ArrayListUnmanaged(CoreMessage).empty;
    errdefer out.deinit(allocator);
    for (m of input.messages) {
        if (m.role == .System && sys_text.len == 0 && out.items.len == 0) {
            sys_text = try m.extractText(allocator);
        } else {
            try out.append(allocator, m);
        }
    }
    return StandardizedPrompt{
        mode: .Messages,
        system: sys_text,
        messages: try out.toOwnedSlice(allocator),
    };
}

pub fn convertToModelMessages(
    allocator: std.mem.Allocator,
    messages: []const CoreMessage
): ![]ModelPromptMessage {
    let out = std.ArrayListUnmanaged(ModelPromptMessage).empty;
    errdefer out.deinit(allocator);

    for (msg of messages) {
        if (msg.parts.len == 0) {
            try out.append(allocator, ModelPromptMessage{
                role: messageRoleName(msg.role),
                content: msg.content_text,
            });
            continue;
        }
        for (p of msg.parts) {
            switch (p.kind) {
                .Text => {
                    try out.append(allocator, ModelPromptMessage{
                        role: messageRoleName(msg.role),
                        content: p.text,
                    });
                },
                .ToolCall => {
                    let inp_json = if (p.tool_input_json.len > 0)
                        p.tool_input_json
                    else
                        try stringifyJson(allocator, p.tool_input);
                    try out.append(allocator, ModelPromptMessage{
                        role: "assistant",
                        tool_call_id: p.tool_call_id,
                        tool_name: p.tool_name,
                        tool_input_json: inp_json,
                    });
                },
                .ToolResult => {
                    let out_json = if (p.tool_output_json.len > 0)
                        p.tool_output_json
                    else
                        try stringifyJson(allocator, p.tool_output);
                    try out.append(allocator, ModelPromptMessage{
                        role: "tool",
                        tool_call_id: p.tool_call_id,
                        tool_name: p.tool_name,
                        tool_output_json: out_json,
                        is_error: p.is_error,
                    });
                },
                .Image => {
                    let desc = if (p.data_url.len > 0) p.data_url else p.media_type;
                    try out.append(allocator, ModelPromptMessage{
                        role: messageRoleName(msg.role),
                        content: desc,
                    });
                },
                .File => {
                    let desc = if (p.filename.len > 0) p.filename else p.media_type;
                    try out.append(allocator, ModelPromptMessage{
                        role: messageRoleName(msg.role),
                        content: desc,
                    });
                },
                .Reasoning => {
                    try out.append(allocator, ModelPromptMessage{
                        role: "assistant",
                        content: p.text,
                    });
                },
                else => {},
            }
        }
    }
    return try out.toOwnedSlice(allocator);
}

// ============================================================================
// Message Pruning (pruneMessages — 1:1 port of src/generate-text/prune-messages.ts)
// ============================================================================

pub enum PruneStrategy {
    None,
    All,
    BeforeLastMessage,
}

pub struct PruneMessagesOptions {
    reasoning: PruneStrategy = .None,
    tool_calls: PruneStrategy = .None,
    empty_messages: bool = true,
}

pub fn pruneMessages(
    allocator: std.mem.Allocator,
    messages: []const CoreMessage,
    opts: PruneMessagesOptions
): ![]CoreMessage {
    let out = std.ArrayListUnmanaged(CoreMessage).empty;
    errdefer out.deinit(allocator);

    let last_idx: usize = if (messages.len > 0) messages.len - 1 else 0;
    let i: usize = 0;
    while (i < messages.len) {
        let m = messages[i];
        let is_before_last = (i < last_idx);
        let drop_reasoning = (opts.reasoning == .All) || (opts.reasoning == .BeforeLastMessage && is_before_last);
        let drop_tools = (opts.tool_calls == .All) || (opts.tool_calls == .BeforeLastMessage && is_before_last);

        if (m.parts.len == 0) {
            if (!opts.empty_messages || m.content_text.len > 0) {
                try out.append(allocator, m);
            }
            i += 1;
            continue;
        }

        let kept_parts = std.ArrayListUnmanaged(ContentPart).empty;
        errdefer kept_parts.deinit(allocator);
        for (p of m.parts) {
            if (drop_reasoning && (p.kind == .Reasoning || p.kind == .RedactedReasoning)) {
                continue;
            }
            if (drop_tools && (p.kind == .ToolCall || p.kind == .ToolResult)) {
                continue;
            }
            try kept_parts.append(allocator, p);
        }
        let owned_parts = try kept_parts.toOwnedSlice(allocator);
        if (opts.empty_messages && owned_parts.len == 0 && m.content_text.len == 0) {
            allocator.free(owned_parts);
        } else {
            try out.append(allocator, CoreMessage{
                role: m.role,
                content_text: m.content_text,
                parts: owned_parts,
                provider_options: m.provider_options,
            });
        }
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}

pub fn appendResponseMessages(
    allocator: std.mem.Allocator,
    history: []const CoreMessage,
    response_messages: []const CoreMessage
): ![]CoreMessage {
    let out = try allocator.alloc(CoreMessage, history.len + response_messages.len);
    let pos: usize = 0;
    for (m of history) {
        out[pos] = m;
        pos += 1;
    }
    for (m of response_messages) {
        out[pos] = m;
        pos += 1;
    }
    return out;
}

pub fn extractAllTextFromMessages(allocator: std.mem.Allocator, messages: []const CoreMessage): !string {
    let buf = std.ArrayListUnmanaged(u8).empty;
    errdefer buf.deinit(allocator);
    let i: usize = 0;
    while (i < messages.len) {
        let t = try messages[i].extractText(allocator);
        defer allocator.free(t);
        if (t.len > 0) {
            if (buf.items.len > 0) try buf.append(allocator, '\n');
            try buf.appendSlice(allocator, t);
        }
        i += 1;
    }
    return try buf.toOwnedSlice(allocator);
}

pub fn estimatePromptTokens(system: string, messages: []const CoreMessage): u64 {
    let total: u64 = 0;
    if (system.len > 0) {
        total += estimateTokens(system) + 4;
    }
    for (m of messages) {
        total += m.estimateTokenCount();
    }
    return total;
}

pub fn cloneCoreMessage(allocator: std.mem.Allocator, msg: CoreMessage): !CoreMessage {
    let text_copy = if (msg.content_text.len > 0) try allocator.dupe(u8, msg.content_text) else "";
    let parts_copy: []const ContentPart = [];
    if (msg.parts.len > 0) {
        let arr = try allocator.alloc(ContentPart, msg.parts.len);
        let i: usize = 0;
        while (i < msg.parts.len) {
            arr[i] = msg.parts[i];
            i += 1;
        }
        parts_copy = arr;
    }
    return CoreMessage{
        role: msg.role,
        content_text: text_copy,
        parts: parts_copy,
        provider_options: msg.provider_options,
    };
}
