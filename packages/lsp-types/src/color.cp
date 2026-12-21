// LSP Document Color types (`lsp-types::color`)

const std = @import("std");
import { JsonValue } from "cap:json";
import {
    DocumentSelector,
    DynamicRegistrationClientCapabilities,
    PartialResultParams,
    Range,
    TextDocumentIdentifier,
    TextEdit,
    WorkDoneProgressParams,
} from "./position.cp";
import {
    JsonObjectBuilder,
    jsonArray,
    getRequiredF64,
    getRequiredStr,
} from "./json_helpers.cp";

pub type DocumentColorClientCapabilities = DynamicRegistrationClientCapabilities;

/// Empty options struct for color provider.
pub struct ColorProviderOptions {}

/// Static text document color provider options.
pub struct StaticTextDocumentColorProviderOptions {
    document_selector: DocumentSelector? = null,
    id: ([]const u8)? = null,
}

/// Server capability for color provider.
pub union(enum) ColorProviderCapability {
    Simple: bool,
    ColorProvider: ColorProviderOptions,
    Options: StaticTextDocumentColorProviderOptions,
}

/// Parameters for `textDocument/documentColor`.
pub struct DocumentColorParams {
    text_document: TextDocumentIdentifier = .{},
    work_done_progress_params: WorkDoneProgressParams = .{},
    partial_result_params: PartialResultParams = .{},
}

/// Represents a color in RGBA space where each channel is in [0.0, 1.0].
pub struct Color {
    red: f32 = 0.0,
    green: f32 = 0.0,
    blue: f32 = 0.0,
    alpha: f32 = 1.0,

    pub static fn rgba(r: f32, g: f32, b: f32, a: f32): Color {
        return Color{ red: r, green: g, blue: b, alpha: a };
    }

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putF64("red", @floatCast(_.red));
        try b.putF64("green", @floatCast(_.green));
        try b.putF64("blue", @floatCast(_.blue));
        try b.putF64("alpha", @floatCast(_.alpha));
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): Color! {
        return Color{
            red: @floatCast(try getRequiredF64(val, "red")),
            green: @floatCast(try getRequiredF64(val, "green")),
            blue: @floatCast(try getRequiredF64(val, "blue")),
            alpha: @floatCast(try getRequiredF64(val, "alpha")),
        };
    }
}

/// A color range inside a document.
pub struct ColorInformation {
    range: Range = .{},
    color: Color = .{},

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("range", try _.range.toJson(allocator));
        try b.put("color", try _.color.toJson(allocator));
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): ColorInformation! {
        const rv = val.get("range") ?? return error.MissingField;
        const cv = val.get("color") ?? return error.MissingField;
        return ColorInformation{
            range: try Range.fromJson(rv),
            color: try Color.fromJson(cv),
        };
    }
}

/// Parameters for `textDocument/colorPresentation`.
pub struct ColorPresentationParams {
    text_document: TextDocumentIdentifier = .{},
    color: Color = .{},
    range: Range = .{},
    work_done_progress_params: WorkDoneProgressParams = .{},
    partial_result_params: PartialResultParams = .{},
}

/// Presentation of a color value in a document.
pub struct ColorPresentation {
    label: []const u8 = "",
    text_edit: TextEdit? = null,
    additional_text_edits: ([]const TextEdit)? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putStr("label", _.label);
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
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): ColorPresentation! {
        let te: TextEdit? = null;
        if (tev := val.get("textEdit")) {
            te = try TextEdit.fromJson(tev);
        }
        return ColorPresentation{
            label: try getRequiredStr(val, "label"),
            text_edit: te,
        };
    }
}
