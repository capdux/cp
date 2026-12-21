// LSP Inlay Hint types (`lsp-types::inlay_hint`)

const std = @import("std");
import { JsonValue } from "cap:json";
import {
    Command,
    LSPAny,
    Location,
    MarkupContent,
    Position,
    Range,
    StaticRegistrationOptions,
    TextDocumentIdentifier,
    TextDocumentRegistrationOptions,
    TextEdit,
    WorkDoneProgressOptions,
    WorkDoneProgressParams,
} from "./position.cp";
import { JsonObjectBuilder, jsonI32, jsonStr, jsonArray } from "./json_helpers.cp";

/// Inlay hint resolve client capabilities (@since 3.17.0).
pub struct InlayHintResolveClientCapabilities {
    properties: []const []const u8 = &.{},
}

/// Inlay hint client capabilities (@since 3.17.0).
pub struct InlayHintClientCapabilities {
    dynamic_registration: bool? = null,
    resolve_support: InlayHintResolveClientCapabilities? = null,
}

/// Workspace client capabilities specific to inlay hints (@since 3.17.0).
pub struct InlayHintWorkspaceClientCapabilities {
    refresh_support: bool? = null,
}

/// Inlay hint options used during static registration (@since 3.17.0).
pub struct InlayHintOptions {
    work_done_progress_options: WorkDoneProgressOptions = .{},
    resolve_provider: bool? = null,
}

/// Inlay hint registration options (@since 3.17.0).
pub struct InlayHintRegistrationOptions {
    inlay_hint_options: InlayHintOptions = .{},
    text_document_registration_options: TextDocumentRegistrationOptions = .{},
    static_registration_options: StaticRegistrationOptions = .{},
}

/// Server capability for inlay hint provider.
pub union(enum) InlayHintServerCapabilities {
    Options: InlayHintOptions,
    RegistrationOptions: InlayHintRegistrationOptions,
}

/// Parameters for `textDocument/inlayHint` (@since 3.17.0).
pub struct InlayHintParams {
    work_done_progress_params: WorkDoneProgressParams = .{},
    text_document: TextDocumentIdentifier = .{},
    range: Range = .{},
}

/// Inlay hint kinds (@since 3.17.0).
pub struct InlayHintKind {
    value: i32 = 1,

    /// An inlay hint for a type annotation.
    pub const TYPE: InlayHintKind = .{ value: 1 };
    /// An inlay hint for a parameter.
    pub const PARAMETER: InlayHintKind = .{ value: 2 };

    pub fn eql(other: InlayHintKind): bool {
        return _.value == other.value;
    }

    pub fn toJson(): JsonValue {
        return jsonI32(_.value);
    }
}

/// Tooltip for an inlay hint or label part.
pub union(enum) InlayHintTooltip {
    String: []const u8,
    MarkupContent: MarkupContent,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        return switch (_) {
            .String s => jsonStr(s),
            .MarkupContent mc => mc.toJson(allocator),
        };
    }
}

pub type InlayHintLabelPartTooltip = InlayHintTooltip;

/// An interactive label part for an inlay hint (@since 3.17.0).
pub struct InlayHintLabelPart {
    value: []const u8 = "",
    tooltip: InlayHintLabelPartTooltip? = null,
    location: Location? = null,
    command: Command? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putStr("value", _.value);
        if (tt := _.tooltip) {
            try b.put("tooltip", try tt.toJson(allocator));
        }
        if (loc := _.location) {
            try b.put("location", try loc.toJson(allocator));
        }
        if (cmd := _.command) {
            try b.put("command", try cmd.toJson(allocator));
        }
        return b.build();
    }
}

/// Label of an inlay hint: either a plain string or an array of `InlayHintLabelPart`.
pub union(enum) InlayHintLabel {
    String: []const u8,
    LabelParts: []const InlayHintLabelPart,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        return switch (_) {
            .String s => jsonStr(s),
            .LabelParts parts => {
                let arr = try unsafe { allocator.alloc(JsonValue, parts.len) };
                let i: usize = 0;
                while (i < parts.len) {
                    arr[i] = try parts[i].toJson(allocator);
                    i += 1;
                }
                return jsonArray(arr);
            },
        };
    }
}

/// Inlay hint information (@since 3.17.0).
pub struct InlayHint {
    position: Position = .{},
    label: InlayHintLabel = .{ String: "" },
    kind: InlayHintKind? = null,
    text_edits: ([]const TextEdit)? = null,
    tooltip: InlayHintTooltip? = null,
    padding_left: bool? = null,
    padding_right: bool? = null,
    data: LSPAny? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("position", try _.position.toJson(allocator));
        try b.put("label", try _.label.toJson(allocator));
        if (k := _.kind) {
            try b.put("kind", k.toJson());
        }
        if (edits := _.text_edits) {
            let arr = try unsafe { allocator.alloc(JsonValue, edits.len) };
            let i: usize = 0;
            while (i < edits.len) {
                arr[i] = try edits[i].toJson(allocator);
                i += 1;
            }
            try b.put("textEdits", jsonArray(arr));
        }
        if (tt := _.tooltip) {
            try b.put("tooltip", try tt.toJson(allocator));
        }
        try b.putOptBool("paddingLeft", _.padding_left);
        try b.putOptBool("paddingRight", _.padding_right);
        try b.putOptJson("data", _.data);
        return b.build();
    }
}
