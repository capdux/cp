// LSP Inline Completion types (`lsp-types::inline_completion`, @since 3.18.0)

const std = @import("std");
import { JsonValue } from "cap:json";
import {
    Command,
    Range,
    StaticRegistrationOptions,
    TextDocumentPositionParams,
    TextDocumentRegistrationOptions,
    WorkDoneProgressOptions,
    WorkDoneProgressParams,
} from "./position.cp";
import { InsertTextFormat } from "./completion.cp";
import { JsonObjectBuilder, jsonI32, jsonArray, getRequiredStr, getOptStr } from "./json_helpers.cp";

/// Client capabilities specific to inline completions (@since 3.18.0).
pub struct InlineCompletionClientCapabilities {
    dynamic_registration: bool? = null,
}

/// Inline completion server options (@since 3.18.0).
pub struct InlineCompletionOptions {
    work_done_progress_options: WorkDoneProgressOptions = .{},
}

/// Inline completion registration options (@since 3.18.0).
pub struct InlineCompletionRegistrationOptions {
    inline_completion_options: InlineCompletionOptions = .{},
    text_document_registration_options: TextDocumentRegistrationOptions = .{},
    static_registration_options: StaticRegistrationOptions = .{},
}

/// Describes how an inline completion provider was triggered (@since 3.18.0).
pub struct InlineCompletionTriggerKind {
    value: i32 = 1,

    pub const INVOKED: InlineCompletionTriggerKind = .{ value: 1 };
    pub const AUTOMATIC: InlineCompletionTriggerKind = .{ value: 2 };

    pub fn eql(other: InlineCompletionTriggerKind): bool {
        return _.value == other.value;
    }

    pub fn toJson(): JsonValue {
        return jsonI32(_.value);
    }
}

/// Describes the currently selected completion item (@since 3.18.0).
pub struct SelectedCompletionInfo {
    range: Range = .{},
    text: []const u8 = "",
}

/// Context for `textDocument/inlineCompletion` (@since 3.18.0).
pub struct InlineCompletionContext {
    trigger_kind: InlineCompletionTriggerKind = InlineCompletionTriggerKind.INVOKED,
    selected_completion_info: SelectedCompletionInfo? = null,
}

/// Parameters for `textDocument/inlineCompletion` (@since 3.18.0).
pub struct InlineCompletionParams {
    work_done_progress_params: WorkDoneProgressParams = .{},
    text_document_position: TextDocumentPositionParams = .{},
    context: InlineCompletionContext = .{},
}

/// An inline completion item (@since 3.18.0).
pub struct InlineCompletionItem {
    insert_text: []const u8 = "",
    filter_text: ([]const u8)? = null,
    range: Range? = null,
    command: Command? = null,
    insert_text_format: InsertTextFormat? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putStr("insertText", _.insert_text);
        try b.putOptStr("filterText", _.filter_text);
        if (r := _.range) {
            try b.put("range", try r.toJson(allocator));
        }
        if (cmd := _.command) {
            try b.put("command", try cmd.toJson(allocator));
        }
        if (itf := _.insert_text_format) {
            try b.put("insertTextFormat", itf.toJson());
        }
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): InlineCompletionItem! {
        let range: Range? = null;
        if (rv := val.get("range")) {
            range = try Range.fromJson(rv);
        }
        let itf: InsertTextFormat? = null;
        if (fv := val.get("insertTextFormat")) {
            itf = try InsertTextFormat.fromJson(fv);
        }
        return InlineCompletionItem{
            insert_text: try getRequiredStr(val, "insertText"),
            filter_text: getOptStr(val, "filterText"),
            range: range,
            insert_text_format: itf,
        };
    }
}

/// A collection of inline completion items (@since 3.18.0).
pub struct InlineCompletionList {
    items: []const InlineCompletionItem = &.{},

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        let arr = try unsafe { allocator.alloc(JsonValue, _.items.len) };
        let i: usize = 0;
        while (i < _.items.len) {
            arr[i] = try _.items[i].toJson(allocator);
            i += 1;
        }
        try b.put("items", jsonArray(arr));
        return b.build();
    }
}

/// Response for `textDocument/inlineCompletion` (@since 3.18.0).
pub union(enum) InlineCompletionResponse {
    Array: []const InlineCompletionItem,
    List: InlineCompletionList,
}
