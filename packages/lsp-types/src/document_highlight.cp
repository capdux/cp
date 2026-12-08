// LSP Document Highlight types (`lsp-types::document_highlight`)

const std = @import("std");
import { JsonValue } from "cap:json";
import {
    DynamicRegistrationClientCapabilities,
    PartialResultParams,
    Range,
    TextDocumentPositionParams,
    WorkDoneProgressParams,
} from "./position.cp";
import { JsonObjectBuilder, jsonI32 } from "./json_helpers.cp";

pub type DocumentHighlightClientCapabilities = DynamicRegistrationClientCapabilities;

/// Parameters for `textDocument/documentHighlight`.
pub struct DocumentHighlightParams {
    text_document_position_params: TextDocumentPositionParams = .{},
    work_done_progress_params: WorkDoneProgressParams = .{},
    partial_result_params: PartialResultParams = .{},
}

/// A document highlight kind.
pub struct DocumentHighlightKind {
    value: i32 = 1,

    /// A textual occurrence.
    pub const TEXT: DocumentHighlightKind = .{ value: 1 };
    /// Read-access of a symbol, like reading a variable.
    pub const READ: DocumentHighlightKind = .{ value: 2 };
    /// Write-access of a symbol, like writing to a variable.
    pub const WRITE: DocumentHighlightKind = .{ value: 3 };

    pub fn eql(other: DocumentHighlightKind): bool {
        return _.value == other.value;
    }

    pub fn toJson(): JsonValue {
        return jsonI32(_.value);
    }

    pub static fn fromJson(val: JsonValue): DocumentHighlightKind! {
        const n = val.asNumber() ?? return error.ExpectedNumber;
        return DocumentHighlightKind{ value: @intFromFloat(n) };
    }
}

/// A document highlight is a range inside a text document which deserves special attention.
pub struct DocumentHighlight {
    range: Range = .{},
    kind: DocumentHighlightKind? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("range", try _.range.toJson(allocator));
        if (k := _.kind) {
            try b.put("kind", k.toJson());
        }
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): DocumentHighlight! {
        const rv = val.get("range") ?? return error.MissingField;
        let kind: DocumentHighlightKind? = null;
        if (kv := val.get("kind")) {
            kind = try DocumentHighlightKind.fromJson(kv);
        }
        return DocumentHighlight{
            range: try Range.fromJson(rv),
            kind: kind,
        };
    }
}
