// LSP Document Formatting types (`lsp-types::formatting`)

const std = @import("std");
import { JsonValue } from "cap:json";
import {
    DocumentSelector,
    DynamicRegistrationClientCapabilities,
    Range,
    TextDocumentIdentifier,
    TextDocumentPositionParams,
    WorkDoneProgressParams,
} from "./position.cp";
import {
    JsonObjectBuilder,
    jsonBool,
    jsonI32,
    jsonStr,
    getRequiredU32,
    getRequiredBool,
    getOptBool,
} from "./json_helpers.cp";

pub type DocumentFormattingClientCapabilities = DynamicRegistrationClientCapabilities;
pub type DocumentRangeFormattingClientCapabilities = DynamicRegistrationClientCapabilities;
pub type DocumentOnTypeFormattingClientCapabilities = DynamicRegistrationClientCapabilities;

/// Format document on type options.
pub struct DocumentOnTypeFormattingOptions {
    first_trigger_character: []const u8 = "",
    more_trigger_character: ([]const []const u8)? = null,
}

/// Custom property value in `FormattingOptions`.
pub union(enum) FormattingProperty {
    Bool: bool,
    Number: i32,
    String: []const u8,

    pub fn toJson(): JsonValue {
        return switch (_) {
            .Bool b => jsonBool(b),
            .Number n => jsonI32(n),
            .String s => jsonStr(s),
        };
    }
}

/// Key-value pair for extra formatting properties.
pub struct FormattingPropertyEntry {
    key: []const u8 = "",
    value: FormattingProperty = .{ Bool: false },
}

/// Value-object describing what options formatting should use.
pub struct FormattingOptions {
    tab_size: u32 = 4,
    insert_spaces: bool = true,
    properties: []const FormattingPropertyEntry = &.{},
    trim_trailing_whitespace: bool? = null,
    insert_final_newline: bool? = null,
    trim_final_newlines: bool? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putU32("tabSize", _.tab_size);
        try b.putBool("insertSpaces", _.insert_spaces);
        for (p of _.properties) {
            try b.put(p.key, p.value.toJson());
        }
        try b.putOptBool("trimTrailingWhitespace", _.trim_trailing_whitespace);
        try b.putOptBool("insertFinalNewline", _.insert_final_newline);
        try b.putOptBool("trimFinalNewlines", _.trim_final_newlines);
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): FormattingOptions! {
        return FormattingOptions{
            tab_size: try getRequiredU32(val, "tabSize"),
            insert_spaces: try getRequiredBool(val, "insertSpaces"),
            trim_trailing_whitespace: getOptBool(val, "trimTrailingWhitespace"),
            insert_final_newline: getOptBool(val, "insertFinalNewline"),
            trim_final_newlines: getOptBool(val, "trimFinalNewlines"),
        };
    }
}

/// Parameters for `textDocument/formatting`.
pub struct DocumentFormattingParams {
    text_document: TextDocumentIdentifier = .{},
    options: FormattingOptions = .{},
    work_done_progress_params: WorkDoneProgressParams = .{},
}

/// Parameters for `textDocument/rangeFormatting`.
pub struct DocumentRangeFormattingParams {
    text_document: TextDocumentIdentifier = .{},
    range: Range = .{},
    options: FormattingOptions = .{},
    work_done_progress_params: WorkDoneProgressParams = .{},
}

/// Parameters for `textDocument/onTypeFormatting`.
pub struct DocumentOnTypeFormattingParams {
    text_document_position: TextDocumentPositionParams = .{},
    ch: []const u8 = "",
    options: FormattingOptions = .{},
}

/// Registration options for on-type formatting.
pub struct DocumentOnTypeFormattingRegistrationOptions {
    document_selector: DocumentSelector? = null,
    first_trigger_character: []const u8 = "",
    more_trigger_character: ([]const []const u8)? = null,
}
