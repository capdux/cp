// UI Message Model, Chat State Machine, Completion State & Experimental Object State
// (1:1 port of ai@7.1.1 src/ui/*).

import { strEq } from "cap:ascii";
import { JSONValue, Source, parseJson, stringifyJson } from "./types.cp";
import { CoreMessage, ContentPart, MessageRole, userPartsMessage, assistantPartsMessage, systemMessage } from "./prompt.cp";
import { parsePartialJson } from "./schema.cp";
import { generatePrefixedId, currentTimeMs } from "./util.cp";
const std = @import("std");

import { ManagedVec, OwnedBytes } from "cap:col";

pub enum UIMessageRole {
    System,
    User,
    Assistant,
}

pub fn uiMessageRoleName(role: UIMessageRole): string {
    switch (role) {
        .System => return "system",
        .User => return "user",
        .Assistant => return "assistant",
    }
}

pub enum UIMessagePartKind {
    Text,
    Reasoning,
    ToolInvocation,
    SourceUrl,
    SourceDocument,
    File,
    StepStart,
    Data,
}

pub enum ToolInvocationState {
    InputStreaming,
    InputAvailable,
    ApprovalRequested,
    ApprovalResponded,
    OutputAvailable,
    OutputError,
    OutputDenied,
}

pub fn toolInvocationStateName(s: ToolInvocationState): string {
    switch (s) {
        .InputStreaming => return "input-streaming",
        .InputAvailable => return "input-available",
        .ApprovalRequested => return "approval-requested",
        .ApprovalResponded => return "approval-responded",
        .OutputAvailable => return "output-available",
        .OutputError => return "output-error",
        .OutputDenied => return "output-denied",
    }
}

pub struct UIMessagePart {
    kind: UIMessagePartKind = .Text,
    text: string = "",
    state_streaming: bool = false,
    tool_call_id: string = "",
    tool_name: string = "",
    tool_state: ToolInvocationState = .InputAvailable,
    input: JSONValue = JSONValue.nil(),
    output: JSONValue = JSONValue.nil(),
    error_text: string = "",
    approval_id: string = "",
    approved: bool? = null,
    url: string = "",
    title: string = "",
    media_type: string = "",
    filename: string = "",
    data_type: string = "",
    data: JSONValue = JSONValue.nil(),

    pub static fn textPart(t: string): UIMessagePart {
        return UIMessagePart{ kind: .Text, text: t };
    }

    pub static fn reasoningPart(t: string): UIMessagePart {
        return UIMessagePart{ kind: .Reasoning, text: t };
    }

    pub static fn stepStart(): UIMessagePart {
        return UIMessagePart{ kind: .StepStart };
    }

    pub static fn toolPart(call_id: string, name: string, input: JSONValue): UIMessagePart {
        return UIMessagePart{
            kind: .ToolInvocation,
            tool_call_id: call_id,
            tool_name: name,
            tool_state: .InputAvailable,
            input: input,
        };
    }

    pub static fn sourceUrlPart(url: string, title: string): UIMessagePart {
        return UIMessagePart{ kind: .SourceUrl, url: url, title: title };
    }

    pub static fn dataPart(data_type: string, data: JSONValue): UIMessagePart {
        return UIMessagePart{ kind: .Data, data_type: data_type, data: data };
    }
}

pub struct UIMessage {
    id: string = "",
    role: UIMessageRole = .User,
    parts: ManagedVec<UIMessagePart> = ManagedVec<UIMessagePart>.init(std.heap.page_allocator),
    metadata: JSONValue = JSONValue.nil(),
    created_at_ms: i64 = 0,

    pub static fn create(allocator: std.mem.Allocator, role: UIMessageRole, text: string): !UIMessage {
        let mid = try generatePrefixedId(allocator, "msg", 12);
        let msg = UIMessage{
            id: mid,
            role: role,
            parts: ManagedVec<UIMessagePart>.init(allocator),
            created_at_ms: currentTimeMs(),
        };
        if (text.len > 0) {
            try msg.parts.push(UIMessagePart.textPart(text));
        }
        return msg;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.parts.deinit();
    }

    pub fn appendPart(*_, allocator: std.mem.Allocator, part: UIMessagePart)! {
        if (_.parts.buf.len == 0) _.parts.alloc = allocator;
        try _.parts.push(part);
    }

    pub fn getText(allocator: std.mem.Allocator): !string {
        let buf = OwnedBytes.init(allocator);
        for (p of _.parts.items) {
            if (p.kind == .Text) {
                try buf.appendSlice(p.text);
            }
        }
        return try buf.toOwnedSlice();
    }

    pub fn hasPendingToolCalls(): bool {
        for (p of _.parts.items) {
            if (p.kind == .ToolInvocation) {
                if (p.tool_state == .InputAvailable || p.tool_state == .ApprovalRequested) {
                    return true;
                }
            }
        }
        return false;
    }
}

// ============================================================================
// Chat State Machine (1:1 port of ai@7.1.1 src/ui/chat.ts)
// ============================================================================

pub enum ChatStatus {
    Ready,
    Submitted,
    Streaming,
    Error,
}

pub fn chatStatusName(s: ChatStatus): string {
    switch (s) {
        .Ready => return "ready",
        .Submitted => return "submitted",
        .Streaming => return "streaming",
        .Error => return "error",
    }
}

pub struct Chat {
    id: string = "",
    status: ChatStatus = .Ready,
    messages: ManagedVec<UIMessage> = ManagedVec<UIMessage>.init(std.heap.page_allocator),
    error_message: string = "",

    pub static fn init(allocator: std.mem.Allocator, id_opt: string?): !Chat {
        let cid = if (id := id_opt) id else try generatePrefixedId(allocator, "chat", 10);
        return Chat{
            id: cid,
            messages: ManagedVec<UIMessage>.init(allocator),
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (m of _.messages.items) {
            let mut_m = m;
            mut_m.deinit(allocator);
        }
        _.messages.deinit();
    }

    pub fn sendUserMessage(*_, allocator: std.mem.Allocator, text: string)! {
        let msg = try UIMessage.create(allocator, .User, text);
        if (_.messages.buf.len == 0) _.messages.alloc = allocator;
        try _.messages.push(msg);
        _.status = .Submitted;
        _.error_message = "";
    }

    pub fn beginAssistantStream(*_, allocator: std.mem.Allocator, message_id_opt: string?)! {
        let mid = if (id := message_id_opt) id else try generatePrefixedId(allocator, "msg", 12);
        if (_.messages.buf.len == 0) _.messages.alloc = allocator;
        try _.messages.push(UIMessage{
            id: mid,
            role: .Assistant,
            parts: ManagedVec<UIMessagePart>.init(allocator),
            created_at_ms: currentTimeMs(),
        });
        _.status = .Streaming;
    }

    pub fn appendAssistantTextDelta(*_, allocator: std.mem.Allocator, delta: string)! {
        if (_.messages.items.len == 0) {
            try _.beginAssistantStream(allocator, null);
        }
        let last_idx = _.messages.items.len - 1;
        let parts = &_.messages.items[last_idx].parts;
        if (parts.items.len > 0 && parts.items[parts.items.len - 1].kind == .Text) {
            let prev = parts.items[parts.items.len - 1].text;
            let joined = try std.fmt.allocPrint(allocator, "{s}{s}", .{ prev, delta });
            parts.items[parts.items.len - 1].text = joined;
        } else {
            if (parts.buf.len == 0) parts.alloc = allocator;
            try parts.push(UIMessagePart{ kind: .Text, text: delta, state_streaming: true });
        }
        _.status = .Streaming;
    }

    pub fn appendAssistantReasoningDelta(*_, allocator: std.mem.Allocator, delta: string)! {
        if (_.messages.items.len == 0) {
            try _.beginAssistantStream(allocator, null);
        }
        let last_idx = _.messages.items.len - 1;
        let parts = &_.messages.items[last_idx].parts;
        if (parts.items.len > 0 && parts.items[parts.items.len - 1].kind == .Reasoning) {
            let prev = parts.items[parts.items.len - 1].text;
            let joined = try std.fmt.allocPrint(allocator, "{s}{s}", .{ prev, delta });
            parts.items[parts.items.len - 1].text = joined;
        } else {
            if (parts.buf.len == 0) parts.alloc = allocator;
            try parts.push(UIMessagePart{ kind: .Reasoning, text: delta, state_streaming: true });
        }
    }

    pub fn addToolCall(*_, allocator: std.mem.Allocator, tool_call_id: string, tool_name: string, input: JSONValue)! {
        if (_.messages.items.len == 0) {
            try _.beginAssistantStream(allocator, null);
        }
        let last_idx = _.messages.items.len - 1;
        if (_.messages.items[last_idx].parts.buf.len == 0) _.messages.items[last_idx].parts.alloc = allocator;
        try _.messages.items[last_idx].parts.push(UIMessagePart.toolPart(tool_call_id, tool_name, input));
    }

    pub fn addToolOutput(*_, tool_call_id: string, output: JSONValue, is_error: bool, error_text: string): bool {
        let mi = _.messages.items.len;
        while (mi > 0) {
            mi -= 1;
            let parts = _.messages.items[mi].parts.items;
            let pi: usize = 0;
            while (pi < parts.len) {
                if (parts[pi].kind == .ToolInvocation && strEq(parts[pi].tool_call_id, tool_call_id)) {
                    parts[pi].output = output;
                    parts[pi].tool_state = if (is_error) .OutputError else .OutputAvailable;
                    parts[pi].error_text = error_text;
                    return true;
                }
                pi += 1;
            }
        }
        return false;
    }

    pub fn addToolApprovalResponse(*_, approval_id: string, approved: bool): bool {
        let mi = _.messages.items.len;
        while (mi > 0) {
            mi -= 1;
            let parts = _.messages.items[mi].parts.items;
            let pi: usize = 0;
            while (pi < parts.len) {
                if (parts[pi].kind == .ToolInvocation &&
                    (strEq(parts[pi].approval_id, approval_id) || strEq(parts[pi].tool_call_id, approval_id))) {
                    parts[pi].approved = approved;
                    parts[pi].tool_state = if (approved) .ApprovalResponded else .OutputDenied;
                    return true;
                }
                pi += 1;
            }
        }
        return false;
    }

    pub fn finishStream(*_) {
        if (_.messages.items.len > 0) {
            let last_idx = _.messages.items.len - 1;
            let parts = _.messages.items[last_idx].parts.items;
            let i: usize = 0;
            while (i < parts.len) {
                parts[i].state_streaming = false;
                i += 1;
            }
        }
        _.status = .Ready;
    }

    pub fn setError(*_, msg: string) {
        _.status = .Error;
        _.error_message = msg;
    }

    pub fn clearError(*_) {
        _.error_message = "";
        if (_.status == .Error) _.status = .Ready;
    }

    pub fn stop(*_) {
        _.finishStream();
    }

    pub fn messageCount(): usize {
        return _.messages.items.len;
    }

    pub fn lastAssistantMessageIsCompleteWithToolCalls(): bool {
        if (_.messages.items.len == 0) return false;
        let last = _.messages.items[_.messages.items.len - 1];
        if (last.role != .Assistant) return false;
        let has_tool: bool = false;
        for (p of last.parts.items) {
            if (p.kind == .ToolInvocation) {
                has_tool = true;
                if (p.tool_state != .OutputAvailable && p.tool_state != .OutputError && p.tool_state != .OutputDenied) {
                    return false;
                }
            }
        }
        return has_tool;
    }
}

pub fn convertUIMessagesToCoreMessages(
    allocator: std.mem.Allocator,
    ui_messages: []const UIMessage
): ![]CoreMessage {
    let out = ManagedVec<CoreMessage>.init(allocator);
    for (um of ui_messages) {
        switch (um.role) {
            .System => {
                let text = try um.getText(allocator);
                try out.push(systemMessage(text));
            },
            .User => {
                let parts = ManagedVec<ContentPart>.init(allocator);
                for (p of um.parts.items) {
                    if (p.kind == .Text) try parts.push(ContentPart.textPart(p.text));
                }
                try out.push(userPartsMessage(try parts.toOwnedSlice()));
            },
            .Assistant => {
                let parts = ManagedVec<ContentPart>.init(allocator);
                for (p of um.parts.items) {
                    switch (p.kind) {
                        .Text => try parts.push(ContentPart.textPart(p.text)),
                        .Reasoning => try parts.push(ContentPart.reasoningPart(p.text, "")),
                        .ToolInvocation => {
                            let inp_json = try stringifyJson(allocator, p.input);
                            try parts.push(ContentPart.toolCallPart(p.tool_call_id, p.tool_name, p.input, inp_json));
                        },
                        else => {},
                    }
                }
                try out.push(assistantPartsMessage(try parts.toOwnedSlice()));
            },
        }
    }
    return try out.toOwnedSlice();
}

// ============================================================================
// CompletionState & ExperimentalObjectState (useCompletion / useObject)
// ============================================================================

pub struct CompletionState {
    input: string = "",
    completion: OwnedBytes = OwnedBytes.init(std.heap.page_allocator),
    is_loading: bool = false,
    error_message: string = "",

    pub static fn init(): CompletionState {
        return CompletionState{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.completion.deinit();
    }

    pub fn start(*_, prompt: string) {
        _.input = prompt;
        _.completion.clearRetainingCapacity();
        _.is_loading = true;
        _.error_message = "";
    }

    pub fn applyDelta(*_, allocator: std.mem.Allocator, delta: string)! {
        if (_.completion.buf.len == 0) _.completion.alloc = allocator;
        try _.completion.appendSlice(delta);
    }

    pub fn finish(*_) {
        _.is_loading = false;
    }

    pub fn fail(*_, msg: string) {
        _.is_loading = false;
        _.error_message = msg;
    }

    pub fn text(): string {
        return _.completion.items;
    }
}

pub struct ExperimentalObjectState {
    object: JSONValue? = null,
    raw_buffer: OwnedBytes = OwnedBytes.init(std.heap.page_allocator),
    is_loading: bool = false,
    error_message: string = "",

    pub static fn init(): ExperimentalObjectState {
        return ExperimentalObjectState{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.raw_buffer.deinit();
    }

    pub fn submit(*_) {
        _.object = null;
        _.raw_buffer.clearRetainingCapacity();
        _.is_loading = true;
        _.error_message = "";
    }

    pub fn applyJsonDelta(*_, allocator: std.mem.Allocator, delta: string)! {
        if (_.raw_buffer.buf.len == 0) _.raw_buffer.alloc = allocator;
        try _.raw_buffer.appendSlice(delta);
        let pr = try parsePartialJson(allocator, _.raw_buffer.items);
        if (val := pr.value) {
            _.object = val;
        }
    }

    pub fn finish(*_) {
        _.is_loading = false;
    }

    pub fn fail(*_, msg: string) {
        _.is_loading = false;
        _.error_message = msg;
    }
}
