// LSP Folding Range types (`lsp-types::folding_range`)

const std = @import("std");
import { JsonValue } from "cap:json";
import {
    PartialResultParams,
    TextDocumentIdentifier,
    WorkDoneProgressParams,
} from "./position.cp";
import { StaticTextDocumentColorProviderOptions } from "./color.cp";
import {
    JsonObjectBuilder,
    jsonStr,
    getRequiredU32,
    getOptU32,
    getOptStr,
} from "./json_helpers.cp";

/// Parameters for `textDocument/foldingRange`.
pub struct FoldingRangeParams {
    text_document: TextDocumentIdentifier = .{},
    work_done_progress_params: WorkDoneProgressParams = .{},
    partial_result_params: PartialResultParams = .{},
}

/// Empty folding provider options.
pub struct FoldingProviderOptions {}

/// Server capability for folding range provider.
pub union(enum) FoldingRangeProviderCapability {
    Simple: bool,
    FoldingProvider: FoldingProviderOptions,
    Options: StaticTextDocumentColorProviderOptions,
}

/// Enum of known folding range kinds.
pub enum FoldingRangeKind {
    Comment,
    Imports,
    Region,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Comment => "comment",
            .Imports => "imports",
            .Region => "region",
        };
    }

    pub static fn fromStr(s: []const u8): FoldingRangeKind! {
        if (std.mem.eql(u8, s, "comment")) return .Comment;
        if (std.mem.eql(u8, s, "imports")) return .Imports;
        if (std.mem.eql(u8, s, "region")) return .Region;
        return error.InvalidVariant;
    }

    pub fn toJson(): JsonValue {
        return jsonStr(_.asStr());
    }
}

/// Supported folding range kinds capability.
pub struct FoldingRangeKindCapability {
    value_set: ([]const FoldingRangeKind)? = null,
}

/// Specific folding range capability options (@since 3.17.0).
pub struct FoldingRangeCapability {
    collapsed_text: bool? = null,
}

/// Client capabilities for `textDocument/foldingRange`.
pub struct FoldingRangeClientCapabilities {
    dynamic_registration: bool? = null,
    range_limit: u32? = null,
    line_folding_only: bool? = null,
    folding_range_kind: FoldingRangeKindCapability? = null,
    folding_range: FoldingRangeCapability? = null,
}

/// Represents a folding range inside a text document.
pub struct FoldingRange {
    start_line: u32 = 0,
    start_character: u32? = null,
    end_line: u32 = 0,
    end_character: u32? = null,
    kind: FoldingRangeKind? = null,
    collapsed_text: ([]const u8)? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putU32("startLine", _.start_line);
        try b.putOptU32("startCharacter", _.start_character);
        try b.putU32("endLine", _.end_line);
        try b.putOptU32("endCharacter", _.end_character);
        if (k := _.kind) {
            try b.put("kind", k.toJson());
        }
        try b.putOptStr("collapsedText", _.collapsed_text);
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): FoldingRange! {
        let kind: FoldingRangeKind? = null;
        if (ks := getOptStr(val, "kind")) {
            kind = try FoldingRangeKind.fromStr(ks);
        }
        return FoldingRange{
            start_line: try getRequiredU32(val, "startLine"),
            start_character: getOptU32(val, "startCharacter"),
            end_line: try getRequiredU32(val, "endLine"),
            end_character: getOptU32(val, "endCharacter"),
            kind: kind,
            collapsed_text: getOptStr(val, "collapsedText"),
        };
    }
}
