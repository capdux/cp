// LSP Window notifications & requests (`lsp-types::window`)

const std = @import("std");
import { JsonValue } from "cap:json";
import { Uri } from "./uri.cp";
import { Range } from "./position.cp";
import {
    JsonObjectBuilder,
    jsonI32,
    jsonBool,
    jsonStr,
    jsonArray,
    getRequiredStr,
    getRequiredI32,
    getRequiredBool,
    getOptBool,
} from "./json_helpers.cp";

/// Message type for `window/showMessage` and `window/logMessage`.
pub struct MessageType {
    value: i32 = 3,

    /// An error message.
    pub const ERROR: MessageType = .{ value: 1 };
    /// A warning message.
    pub const WARNING: MessageType = .{ value: 2 };
    /// An information message.
    pub const INFO: MessageType = .{ value: 3 };
    /// A log message.
    pub const LOG: MessageType = .{ value: 4 };

    pub fn eql(other: MessageType): bool {
        return _.value == other.value;
    }

    pub fn toJson(): JsonValue {
        return jsonI32(_.value);
    }
}

/// Window specific client capabilities.
pub struct WindowClientCapabilities {
    work_done_progress: bool? = null,
    show_message: ShowMessageRequestClientCapabilities? = null,
    show_document: ShowDocumentClientCapabilities? = null,
}

/// Show message request client capabilities.
pub struct ShowMessageRequestClientCapabilities {
    message_action_item: MessageActionItemCapabilities? = null,
}

/// Capabilities specific to `MessageActionItem`.
pub struct MessageActionItemCapabilities {
    additional_properties_support: bool? = null,
}

/// Additional attribute value on `MessageActionItem`.
pub union(enum) MessageActionItemProperty {
    String: []const u8,
    Boolean: bool,
    Integer: i32,
    Object: JsonValue,

    pub fn toJson(): JsonValue {
        return switch (_) {
            .String s => jsonStr(s),
            .Boolean b => jsonBool(b),
            .Integer n => jsonI32(n),
            .Object o => o,
        };
    }
}

/// Key-value property entry for `MessageActionItem`.
pub struct MessageActionItemPropEntry {
    key: []const u8 = "",
    value: MessageActionItemProperty = .{ Boolean: false },
}

/// Action item presented in `window/showMessageRequest`.
pub struct MessageActionItem {
    title: []const u8 = "",
    properties: []const MessageActionItemPropEntry = &.{},

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putStr("title", _.title);
        for (p of _.properties) {
            try b.put(p.key, p.value.toJson());
        }
        return b.build();
    }
}

/// Parameters for `window/logMessage`.
pub struct LogMessageParams {
    typ: MessageType = MessageType.INFO,
    message: []const u8 = "",

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("type", _.typ.toJson());
        try b.putStr("message", _.message);
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): LogMessageParams! {
        return LogMessageParams{
            typ: MessageType{ value: try getRequiredI32(val, "type") },
            message: try getRequiredStr(val, "message"),
        };
    }
}

/// Parameters for `window/showMessage`.
pub struct ShowMessageParams {
    typ: MessageType = MessageType.INFO,
    message: []const u8 = "",

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("type", _.typ.toJson());
        try b.putStr("message", _.message);
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): ShowMessageParams! {
        return ShowMessageParams{
            typ: MessageType{ value: try getRequiredI32(val, "type") },
            message: try getRequiredStr(val, "message"),
        };
    }
}

/// Parameters for `window/showMessageRequest`.
pub struct ShowMessageRequestParams {
    typ: MessageType = MessageType.INFO,
    message: []const u8 = "",
    actions: ([]const MessageActionItem)? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("type", _.typ.toJson());
        try b.putStr("message", _.message);
        if (acts := _.actions) {
            let arr = try unsafe { allocator.alloc(JsonValue, acts.len) };
            let i: usize = 0;
            while (i < acts.len) {
                arr[i] = try acts[i].toJson(allocator);
                i += 1;
            }
            try b.put("actions", jsonArray(arr));
        }
        return b.build();
    }
}

/// Client capabilities for the show document request.
pub struct ShowDocumentClientCapabilities {
    support: bool = false,
}

/// Params to show a document (@since 3.16.0).
pub struct ShowDocumentParams {
    uri: Uri = .{},
    external: bool? = null,
    take_focus: bool? = null,
    selection: Range? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("uri", _.uri.toJson());
        try b.putOptBool("external", _.external);
        try b.putOptBool("takeFocus", _.take_focus);
        if (sel := _.selection) {
            try b.put("selection", try sel.toJson(allocator));
        }
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): ShowDocumentParams! {
        const uv = val.get("uri") ?? return error.MissingField;
        let sel: Range? = null;
        if (sv := val.get("selection")) {
            sel = try Range.fromJson(sv);
        }
        return ShowDocumentParams{
            uri: try Uri.fromJson(uv),
            external: getOptBool(val, "external"),
            take_focus: getOptBool(val, "takeFocus"),
            selection: sel,
        };
    }
}

/// The result of a `window/showDocument` request (@since 3.16.0).
pub struct ShowDocumentResult {
    success: bool = false,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putBool("success", _.success);
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): ShowDocumentResult! {
        return ShowDocumentResult{
            success: try getRequiredBool(val, "success"),
        };
    }
}
