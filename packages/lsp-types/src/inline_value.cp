// LSP Inline Value types (`lsp-types::inline_value`)

const std = @import("std");
import { JsonValue } from "cap:json";
import {
    DynamicRegistrationClientCapabilities,
    Range,
    StaticRegistrationOptions,
    TextDocumentIdentifier,
    TextDocumentRegistrationOptions,
    WorkDoneProgressOptions,
    WorkDoneProgressParams,
} from "./position.cp";
import { JsonObjectBuilder, getRequiredStr, getOptStr, getRequiredBool } from "./json_helpers.cp";

pub type InlineValueClientCapabilities = DynamicRegistrationClientCapabilities;

/// Inline value options (@since 3.17.0).
pub struct InlineValueOptions {
    work_done_progress_options: WorkDoneProgressOptions = .{},
}

/// Inline value registration options (@since 3.17.0).
pub struct InlineValueRegistrationOptions {
    inline_value_options: InlineValueOptions = .{},
    text_document_registration_options: TextDocumentRegistrationOptions = .{},
    static_registration_options: StaticRegistrationOptions = .{},
}

/// Server capability for inline value provider.
pub union(enum) InlineValueServerCapabilities {
    Options: InlineValueOptions,
    RegistrationOptions: InlineValueRegistrationOptions,
}

/// Context for `textDocument/inlineValue` (@since 3.17.0).
pub struct InlineValueContext {
    frame_id: i32 = 0,
    stopped_location: Range = .{},
}

/// Parameters for `textDocument/inlineValue` (@since 3.17.0).
pub struct InlineValueParams {
    work_done_progress_params: WorkDoneProgressParams = .{},
    text_document: TextDocumentIdentifier = .{},
    range: Range = .{},
    context: InlineValueContext = .{},
}

/// Provide inline value as text (@since 3.17.0).
pub struct InlineValueText {
    range: Range = .{},
    text: []const u8 = "",

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("range", try _.range.toJson(allocator));
        try b.putStr("text", _.text);
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): InlineValueText! {
        const rv = val.get("range") ?? return error.MissingField;
        return InlineValueText{
            range: try Range.fromJson(rv),
            text: try getRequiredStr(val, "text"),
        };
    }
}

/// Provide inline value through a variable lookup (@since 3.17.0).
pub struct InlineValueVariableLookup {
    range: Range = .{},
    variable_name: ([]const u8)? = null,
    case_sensitive_lookup: bool = false,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("range", try _.range.toJson(allocator));
        try b.putOptStr("variableName", _.variable_name);
        try b.putBool("caseSensitiveLookup", _.case_sensitive_lookup);
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): InlineValueVariableLookup! {
        const rv = val.get("range") ?? return error.MissingField;
        return InlineValueVariableLookup{
            range: try Range.fromJson(rv),
            variable_name: getOptStr(val, "variableName"),
            case_sensitive_lookup: try getRequiredBool(val, "caseSensitiveLookup"),
        };
    }
}

/// Provide an inline value through an expression evaluation (@since 3.17.0).
pub struct InlineValueEvaluatableExpression {
    range: Range = .{},
    expression: ([]const u8)? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("range", try _.range.toJson(allocator));
        try b.putOptStr("expression", _.expression);
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): InlineValueEvaluatableExpression! {
        const rv = val.get("range") ?? return error.MissingField;
        return InlineValueEvaluatableExpression{
            range: try Range.fromJson(rv),
            expression: getOptStr(val, "expression"),
        };
    }
}

/// Combined inline value union (@since 3.17.0).
pub union(enum) InlineValue {
    Text: InlineValueText,
    VariableLookup: InlineValueVariableLookup,
    EvaluatableExpression: InlineValueEvaluatableExpression,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        return switch (_) {
            .Text t => t.toJson(allocator),
            .VariableLookup vl => vl.toJson(allocator),
            .EvaluatableExpression ee => ee.toJson(allocator),
        };
    }
}

/// Workspace client capabilities specific to inline values (@since 3.17.0).
pub struct InlineValueWorkspaceClientCapabilities {
    refresh_support: bool? = null,
}
