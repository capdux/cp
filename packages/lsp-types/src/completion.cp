// LSP Completion types (`lsp-types::completion`)

const std = @import("std");
import { JsonValue } from "cap:json";
import {
    Command,
    Documentation,
    MarkupKind,
    PartialResultParams,
    Range,
    TagSupport,
    TextDocumentPositionParams,
    TextDocumentRegistrationOptions,
    TextEdit,
    WorkDoneProgressOptions,
    WorkDoneProgressParams,
} from "./position.cp";
import {
    JsonObjectBuilder,
    jsonI32,
    jsonArray,
    getRequiredStr,
    getOptStr,
    getOptBool,
    getOptI32,
} from "./json_helpers.cp";

/// Defines how to interpret the insert text in a completion item.
pub struct InsertTextFormat {
    value: i32 = 1,

    pub const PLAIN_TEXT: InsertTextFormat = .{ value: 1 };
    pub const SNIPPET: InsertTextFormat = .{ value: 2 };

    pub fn eql(other: InsertTextFormat): bool {
        return _.value == other.value;
    }

    pub fn toJson(): JsonValue {
        return jsonI32(_.value);
    }

    pub static fn fromJson(val: JsonValue): InsertTextFormat! {
        const n = val.asNumber() ?? return error.ExpectedNumber;
        return InsertTextFormat{ value: @intFromFloat(n) };
    }
}

/// The kind of a completion entry (1..25).
pub struct CompletionItemKind {
    value: i32 = 1,

    pub const TEXT: CompletionItemKind = .{ value: 1 };
    pub const METHOD: CompletionItemKind = .{ value: 2 };
    pub const FUNCTION: CompletionItemKind = .{ value: 3 };
    pub const CONSTRUCTOR: CompletionItemKind = .{ value: 4 };
    pub const FIELD: CompletionItemKind = .{ value: 5 };
    pub const VARIABLE: CompletionItemKind = .{ value: 6 };
    pub const CLASS: CompletionItemKind = .{ value: 7 };
    pub const INTERFACE: CompletionItemKind = .{ value: 8 };
    pub const MODULE: CompletionItemKind = .{ value: 9 };
    pub const PROPERTY: CompletionItemKind = .{ value: 10 };
    pub const UNIT: CompletionItemKind = .{ value: 11 };
    pub const VALUE: CompletionItemKind = .{ value: 12 };
    pub const ENUM: CompletionItemKind = .{ value: 13 };
    pub const KEYWORD: CompletionItemKind = .{ value: 14 };
    pub const SNIPPET: CompletionItemKind = .{ value: 15 };
    pub const COLOR: CompletionItemKind = .{ value: 16 };
    pub const FILE: CompletionItemKind = .{ value: 17 };
    pub const REFERENCE: CompletionItemKind = .{ value: 18 };
    pub const FOLDER: CompletionItemKind = .{ value: 19 };
    pub const ENUM_MEMBER: CompletionItemKind = .{ value: 20 };
    pub const CONSTANT: CompletionItemKind = .{ value: 21 };
    pub const STRUCT: CompletionItemKind = .{ value: 22 };
    pub const EVENT: CompletionItemKind = .{ value: 23 };
    pub const OPERATOR: CompletionItemKind = .{ value: 24 };
    pub const TYPE_PARAMETER: CompletionItemKind = .{ value: 25 };

    pub fn eql(other: CompletionItemKind): bool {
        return _.value == other.value;
    }

    pub fn name(): []const u8 {
        return switch (_.value) {
            1 => "Text",
            2 => "Method",
            3 => "Function",
            4 => "Constructor",
            5 => "Field",
            6 => "Variable",
            7 => "Class",
            8 => "Interface",
            9 => "Module",
            10 => "Property",
            11 => "Unit",
            12 => "Value",
            13 => "Enum",
            14 => "Keyword",
            15 => "Snippet",
            16 => "Color",
            17 => "File",
            18 => "Reference",
            19 => "Folder",
            20 => "EnumMember",
            21 => "Constant",
            22 => "Struct",
            23 => "Event",
            24 => "Operator",
            25 => "TypeParameter",
            else => "Unknown",
        };
    }

    pub fn toJson(): JsonValue {
        return jsonI32(_.value);
    }

    pub static fn fromJson(val: JsonValue): CompletionItemKind! {
        const n = val.asNumber() ?? return error.ExpectedNumber;
        return CompletionItemKind{ value: @intFromFloat(n) };
    }
}

/// How whitespace and indentation is handled during completion item insertion (@since 3.16.0).
pub struct InsertTextMode {
    value: i32 = 1,

    pub const AS_IS: InsertTextMode = .{ value: 1 };
    pub const ADJUST_INDENTATION: InsertTextMode = .{ value: 2 };

    pub fn eql(other: InsertTextMode): bool {
        return _.value == other.value;
    }

    pub fn toJson(): JsonValue {
        return jsonI32(_.value);
    }
}

/// Completion item tags.
pub struct CompletionItemTag {
    value: i32 = 1,

    pub const DEPRECATED: CompletionItemTag = .{ value: 1 };

    pub fn eql(other: CompletionItemTag): bool {
        return _.value == other.value;
    }

    pub fn toJson(): JsonValue {
        return jsonI32(_.value);
    }
}

/// Completion item resolve support capability (@since 3.16.0).
pub struct CompletionItemCapabilityResolveSupport {
    properties: []const []const u8 = &.{},
}

/// Supported insert text modes.
pub struct InsertTextModeSupport {
    value_set: []const InsertTextMode = &.{},
}

/// Client capabilities for `CompletionItem`.
pub struct CompletionItemCapability {
    snippet_support: bool? = null,
    commit_characters_support: bool? = null,
    documentation_format: ([]const MarkupKind)? = null,
    deprecated_support: bool? = null,
    preselect_support: bool? = null,
    tag_support: TagSupport(CompletionItemTag)? = null,
    insert_replace_support: bool? = null,
    resolve_support: CompletionItemCapabilityResolveSupport? = null,
    insert_text_mode_support: InsertTextModeSupport? = null,
    label_details_support: bool? = null,
}

/// Supported `CompletionItemKind` values.
pub struct CompletionItemKindCapability {
    value_set: ([]const CompletionItemKind)? = null,
}

/// Client capabilities for `CompletionList` (@since 3.17.0).
pub struct CompletionListCapability {
    item_defaults: ([]const []const u8)? = null,
}

/// Client capabilities for `textDocument/completion`.
pub struct CompletionClientCapabilities {
    dynamic_registration: bool? = null,
    completion_item: CompletionItemCapability? = null,
    completion_item_kind: CompletionItemKindCapability? = null,
    context_support: bool? = null,
    insert_text_mode: InsertTextMode? = null,
    completion_list: CompletionListCapability? = null,
}

/// A special text edit to provide an insert and a replace operation (@since 3.16.0).
pub struct InsertReplaceEdit {
    new_text: []const u8 = "",
    insert: Range = .{},
    replace: Range = .{},

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putStr("newText", _.new_text);
        try b.put("insert", try _.insert.toJson(allocator));
        try b.put("replace", try _.replace.toJson(allocator));
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): InsertReplaceEdit! {
        const ins = val.get("insert") ?? return error.MissingField;
        const rep = val.get("replace") ?? return error.MissingField;
        return InsertReplaceEdit{
            new_text: try getRequiredStr(val, "newText"),
            insert: try Range.fromJson(ins),
            replace: try Range.fromJson(rep),
        };
    }
}

/// Either a `TextEdit` or an `InsertReplaceEdit`.
pub union(enum) CompletionTextEdit {
    Edit: TextEdit,
    InsertAndReplace: InsertReplaceEdit,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        return switch (_) {
            .Edit e => e.toJson(allocator),
            .InsertAndReplace ir => ir.toJson(allocator),
        };
    }
}

/// Server-side `CompletionItem` capabilities (@since 3.17.0).
pub struct CompletionOptionsCompletionItem {
    label_details_support: bool? = null,
}

/// Completion server options.
pub struct CompletionOptions {
    resolve_provider: bool? = null,
    trigger_characters: ([]const []const u8)? = null,
    all_commit_characters: ([]const []const u8)? = null,
    work_done_progress_options: WorkDoneProgressOptions = .{},
    completion_item: CompletionOptionsCompletionItem? = null,
}

/// Completion registration options.
pub struct CompletionRegistrationOptions {
    text_document_registration_options: TextDocumentRegistrationOptions = .{},
    completion_options: CompletionOptions = .{},
}

/// How a completion was triggered.
pub struct CompletionTriggerKind {
    value: i32 = 1,

    pub const INVOKED: CompletionTriggerKind = .{ value: 1 };
    pub const TRIGGER_CHARACTER: CompletionTriggerKind = .{ value: 2 };
    pub const TRIGGER_FOR_INCOMPLETE_COMPLETIONS: CompletionTriggerKind = .{ value: 3 };

    pub fn eql(other: CompletionTriggerKind): bool {
        return _.value == other.value;
    }

    pub fn toJson(): JsonValue {
        return jsonI32(_.value);
    }
}

/// Additional context for a completion request.
pub struct CompletionContext {
    trigger_kind: CompletionTriggerKind = CompletionTriggerKind.INVOKED,
    trigger_character: ([]const u8)? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("triggerKind", _.trigger_kind.toJson());
        try b.putOptStr("triggerCharacter", _.trigger_character);
        return b.build();
    }
}

/// Parameters for `textDocument/completion`.
pub struct CompletionParams {
    text_document_position: TextDocumentPositionParams = .{},
    work_done_progress_params: WorkDoneProgressParams = .{},
    partial_result_params: PartialResultParams = .{},
    context: CompletionContext? = null,
}

/// Additional details for a completion item label (@since 3.17.0).
pub struct CompletionItemLabelDetails {
    detail: ([]const u8)? = null,
    description: ([]const u8)? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putOptStr("detail", _.detail);
        try b.putOptStr("description", _.description);
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): CompletionItemLabelDetails {
        return CompletionItemLabelDetails{
            detail: getOptStr(val, "detail"),
            description: getOptStr(val, "description"),
        };
    }
}

/// A single completion suggestion item.
pub struct CompletionItem {
    label: []const u8 = "",
    label_details: CompletionItemLabelDetails? = null,
    kind: CompletionItemKind? = null,
    detail: ([]const u8)? = null,
    documentation: Documentation? = null,
    deprecated: bool? = null,
    preselect: bool? = null,
    sort_text: ([]const u8)? = null,
    filter_text: ([]const u8)? = null,
    insert_text: ([]const u8)? = null,
    insert_text_format: InsertTextFormat? = null,
    insert_text_mode: InsertTextMode? = null,
    text_edit: CompletionTextEdit? = null,
    additional_text_edits: ([]const TextEdit)? = null,
    command: Command? = null,
    commit_characters: ([]const []const u8)? = null,
    data: JsonValue? = null,
    tags: ([]const CompletionItemTag)? = null,

    pub static fn newSimple(label: []const u8, detail: []const u8): CompletionItem {
        return CompletionItem{
            label: label,
            detail: detail,
        };
    }

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putStr("label", _.label);
        if (ld := _.label_details) {
            try b.put("labelDetails", try ld.toJson(allocator));
        }
        if (k := _.kind) {
            try b.put("kind", k.toJson());
        }
        try b.putOptStr("detail", _.detail);
        if (doc := _.documentation) {
            try b.put("documentation", try doc.toJson(allocator));
        }
        try b.putOptBool("deprecated", _.deprecated);
        try b.putOptBool("preselect", _.preselect);
        try b.putOptStr("sortText", _.sort_text);
        try b.putOptStr("filterText", _.filter_text);
        try b.putOptStr("insertText", _.insert_text);
        if (itf := _.insert_text_format) {
            try b.put("insertTextFormat", itf.toJson());
        }
        if (itm := _.insert_text_mode) {
            try b.put("insertTextMode", itm.toJson());
        }
        if (te := _.text_edit) {
            try b.put("textEdit", try te.toJson(allocator));
        }
        if (ate := _.additional_text_edits) {
            let arr = try unsafe { allocator.alloc(JsonValue, ate.len) };
            let i: usize = 0;
            while (i < ate.len) {
                arr[i] = try ate[i].toJson(allocator);
                i += 1;
            }
            try b.put("additionalTextEdits", jsonArray(arr));
        }
        if (cmd := _.command) {
            try b.put("command", try cmd.toJson(allocator));
        }
        try b.putOptStrSlice("commitCharacters", _.commit_characters);
        try b.putOptJson("data", _.data);
        if (tgs := _.tags) {
            let arr = try unsafe { allocator.alloc(JsonValue, tgs.len) };
            let i: usize = 0;
            while (i < tgs.len) {
                arr[i] = tgs[i].toJson();
                i += 1;
            }
            try b.put("tags", jsonArray(arr));
        }
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): CompletionItem! {
        let kind: CompletionItemKind? = null;
        if (kv := val.get("kind")) {
            kind = try CompletionItemKind.fromJson(kv);
        }
        let itf: InsertTextFormat? = null;
        if (fv := val.get("insertTextFormat")) {
            itf = try InsertTextFormat.fromJson(fv);
        }
        let ld: CompletionItemLabelDetails? = null;
        if (ldv := val.get("labelDetails")) {
            ld = CompletionItemLabelDetails.fromJson(ldv);
        }
        return CompletionItem{
            label: try getRequiredStr(val, "label"),
            label_details: ld,
            kind: kind,
            detail: getOptStr(val, "detail"),
            deprecated: getOptBool(val, "deprecated"),
            preselect: getOptBool(val, "preselect"),
            sort_text: getOptStr(val, "sortText"),
            filter_text: getOptStr(val, "filterText"),
            insert_text: getOptStr(val, "insertText"),
            insert_text_format: itf,
            data: val.get("data"),
        };
    }
}

/// Represents a collection of completion items.
pub struct CompletionList {
    is_incomplete: bool = false,
    items: []const CompletionItem = &.{},

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putBool("isIncomplete", _.is_incomplete);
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

/// Result of `textDocument/completion`.
pub union(enum) CompletionResponse {
    Array: []const CompletionItem,
    List: CompletionList,
}
