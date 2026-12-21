// Language Server Index Format (LSIF 0.6.0) graph types (`lsp-types::lsif`)

const std = @import("std");
import { JsonValue } from "cap:json";
import { Uri } from "./uri.cp";
import {
    Diagnostic,
    Location,
    NumberOrString,
    Range,
    SymbolKind,
} from "./position.cp";
import { DocumentSymbol } from "./document_symbols.cp";
import { DocumentLink } from "./document_link.cp";
import { FoldingRange } from "./folding_range.cp";
import { Hover } from "./hover.cp";
import { Moniker } from "./moniker.cp";
import {
    JsonObjectBuilder,
    jsonStr,
    jsonArray,
    getRequiredStr,
    getOptStr,
} from "./json_helpers.cp";

pub type Id = NumberOrString;

/// Either a `Location` or an LSIF range `Id`.
pub union(enum) LocationOrRangeId {
    Location: Location,
    RangeId: Id,
}

/// Information about the tool that generated an LSIF dump.
pub struct ToolInfo {
    name: []const u8 = "",
    args: []const []const u8 = &.{},
    version: ([]const u8)? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putStr("name", _.name);
        if (_.args.len > 0) {
            try b.putStrSlice("args", _.args);
        }
        try b.putOptStr("version", _.version);
        return b.build();
    }
}

/// LSIF string encoding (`"utf-16"`).
pub enum Encoding {
    Utf16,

    pub fn asStr(): []const u8 {
        return "utf-16";
    }

    pub fn toJson(): JsonValue {
        return jsonStr("utf-16");
    }
}

/// Range-based document symbol node in LSIF.
pub struct RangeBasedDocumentSymbol {
    id: Id = .{ Number: 0 },
    children: []const RangeBasedDocumentSymbol = &.{},
}

/// Either full `DocumentSymbol[]` or `RangeBasedDocumentSymbol[]`.
pub union(enum) DocumentSymbolOrRangeBasedVec {
    DocumentSymbol: []const DocumentSymbol,
    RangeBased: []const RangeBasedDocumentSymbol,
}

/// LSIF definition tag attached to a range vertex.
pub struct DefinitionTag {
    text: []const u8 = "",
    kind: SymbolKind = SymbolKind.FUNCTION,
    deprecated: bool = false,
    full_range: Range = .{},
    detail: ([]const u8)? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putStr("type", "definition");
        try b.putStr("text", _.text);
        try b.put("kind", _.kind.toJson());
        if (_.deprecated) {
            try b.putBool("deprecated", true);
        }
        try b.put("fullRange", try _.full_range.toJson(allocator));
        try b.putOptStr("detail", _.detail);
        return b.build();
    }
}

/// LSIF declaration tag attached to a range vertex.
pub struct DeclarationTag {
    text: []const u8 = "",
    kind: SymbolKind = SymbolKind.FUNCTION,
    deprecated: bool = false,
    full_range: Range = .{},
    detail: ([]const u8)? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putStr("type", "declaration");
        try b.putStr("text", _.text);
        try b.put("kind", _.kind.toJson());
        try b.putBool("deprecated", _.deprecated);
        try b.put("fullRange", try _.full_range.toJson(allocator));
        try b.putOptStr("detail", _.detail);
        return b.build();
    }
}

/// LSIF reference tag attached to a range vertex.
pub struct ReferenceTag {
    text: []const u8 = "",

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putStr("type", "reference");
        try b.putStr("text", _.text);
        return b.build();
    }
}

/// LSIF unknown tag attached to a range vertex.
pub struct UnknownTag {
    text: []const u8 = "",

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putStr("type", "unknown");
        try b.putStr("text", _.text);
        return b.build();
    }
}

/// Tagged union of LSIF range tags.
pub union(enum) RangeTag {
    Definition: DefinitionTag,
    Declaration: DeclarationTag,
    Reference: ReferenceTag,
    Unknown: UnknownTag,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        return switch (_) {
            .Definition d => d.toJson(allocator),
            .Declaration d => d.toJson(allocator),
            .Reference r => r.toJson(allocator),
            .Unknown u => u.toJson(allocator),
        };
    }
}

/// LSIF range vertex payload.
pub struct RangeVertex {
    range: Range = .{},
    tag: RangeTag? = null,
}

/// LSIF event kind (`"begin"` | `"end"`).
pub enum EventKind {
    Begin,
    End,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Begin => "begin",
            .End => "end",
        };
    }
}

/// LSIF event scope (`"document"` | `"project"`).
pub enum EventScope {
    Document,
    Project,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Document => "document",
            .Project => "project",
        };
    }
}

/// LSIF `$event` vertex payload.
pub struct Event {
    kind: EventKind = .Begin,
    scope: EventScope = .Document,
    data: Id = .{ Number: 0 },
}

/// LSIF document vertex payload.
pub struct Document {
    uri: Uri = .{},
    language_id: []const u8 = "",

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putStr("label", "document");
        try b.put("uri", _.uri.toJson());
        try b.putStr("languageId", _.language_id);
        return b.build();
    }
}

/// LSIF resultSet vertex payload.
pub struct ResultSet {
    key: ([]const u8)? = null,
}

/// LSIF project vertex payload.
pub struct Project {
    resource: Uri? = null,
    content: ([]const u8)? = null,
    kind: []const u8 = "",
}

/// LSIF metaData vertex payload.
pub struct MetaData {
    version: []const u8 = "0.6.0",
    project_root: Uri = .{},
    position_encoding: Encoding = .Utf16,
    tool_info: ToolInfo? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putStr("label", "metaData");
        try b.putStr("version", _.version);
        try b.put("projectRoot", _.project_root.toJson());
        try b.put("positionEncoding", _.position_encoding.toJson());
        if (ti := _.tool_info) {
            try b.put("toolInfo", try ti.toJson(allocator));
        }
        return b.build();
    }
}

/// LSIF repository descriptor inside `PackageInformation`.
pub struct Repository {
    kind: []const u8 = "",
    url: []const u8 = "",
    commit_id: ([]const u8)? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putStr("type", _.kind);
        try b.putStr("url", _.url);
        try b.putOptStr("commitId", _.commit_id);
        return b.build();
    }
}

/// LSIF packageInformation vertex payload.
pub struct PackageInformation {
    name: []const u8 = "",
    manager: []const u8 = "",
    uri: Uri? = null,
    content: ([]const u8)? = null,
    repository: Repository? = null,
    version: ([]const u8)? = null,
}

/// LSIF vertex payload tagged by `label`.
pub union(enum) Vertex {
    MetaData: MetaData,
    Project: Project,
    Document: Document,
    Range: RangeVertex,
    ResultSet: ResultSet,
    Moniker: Moniker,
    PackageInformation: PackageInformation,
    Event: Event,
    DefinitionResult: void,
    DeclarationResult: void,
    TypeDefinitionResult: void,
    ReferenceResult: void,
    ImplementationResult: void,
    FoldingRangeResult: []const FoldingRange,
    HoverResult: Hover,
    DocumentSymbolResult: DocumentSymbolOrRangeBasedVec,
    DocumentLinkResult: []const DocumentLink,
    DiagnosticResult: []const Diagnostic,

    pub fn label(): []const u8 {
        return switch (_) {
            .MetaData => "metaData",
            .Project => "project",
            .Document => "document",
            .Range => "range",
            .ResultSet => "resultSet",
            .Moniker => "moniker",
            .PackageInformation => "packageInformation",
            .Event => "$event",
            .DefinitionResult => "definitionResult",
            .DeclarationResult => "declarationResult",
            .TypeDefinitionResult => "typeDefinitionResult",
            .ReferenceResult => "referenceResult",
            .ImplementationResult => "implementationResult",
            .FoldingRangeResult => "foldingRangeResult",
            .HoverResult => "hoverResult",
            .DocumentSymbolResult => "documentSymbolResult",
            .DocumentLinkResult => "documentLinkResult",
            .DiagnosticResult => "diagnosticResult",
        };
    }
}

/// Single-target LSIF edge endpoints (`inV` and `outV`).
pub struct EdgeData {
    in_v: Id = .{ Number: 0 },
    out_v: Id = .{ Number: 0 },

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("inV", _.in_v.toJson());
        try b.put("outV", _.out_v.toJson());
        return b.build();
    }
}

/// Multi-target LSIF edge endpoints (`inVs` and `outV`).
pub struct EdgeDataMultiIn {
    in_vs: []const Id = &.{},
    out_v: Id = .{ Number: 0 },

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        let arr = try unsafe { allocator.alloc(JsonValue, _.in_vs.len) };
        let i: usize = 0;
        while (i < _.in_vs.len) {
            arr[i] = _.in_vs[i].toJson();
            i += 1;
        }
        try b.put("inVs", jsonArray(arr));
        try b.put("outV", _.out_v.toJson());
        return b.build();
    }
}

/// Property discriminator on LSIF `item` edges.
pub enum ItemKind {
    Declarations,
    Definitions,
    References,
    ReferenceResults,
    ImplementationResults,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Declarations => "declarations",
            .Definitions => "definitions",
            .References => "references",
            .ReferenceResults => "referenceResults",
            .ImplementationResults => "implementationResults",
        };
    }
}

/// LSIF `item` edge payload.
pub struct Item {
    document: Id = .{ Number: 0 },
    property: ItemKind? = null,
    edge_data: EdgeDataMultiIn = .{},
}

/// LSIF edge payload tagged by `label`.
pub union(enum) Edge {
    Contains: EdgeDataMultiIn,
    Moniker: EdgeData,
    NextMoniker: EdgeData,
    Next: EdgeData,
    PackageInformation: EdgeData,
    Item: Item,
    Definition: EdgeData,
    Declaration: EdgeData,
    Hover: EdgeData,
    References: EdgeData,
    Implementation: EdgeData,
    TypeDefinition: EdgeData,
    FoldingRange: EdgeData,
    DocumentLink: EdgeData,
    DocumentSymbol: EdgeData,
    Diagnostic: EdgeData,

    pub fn label(): []const u8 {
        return switch (_) {
            .Contains => "contains",
            .Moniker => "moniker",
            .NextMoniker => "nextMoniker",
            .Next => "next",
            .PackageInformation => "packageInformation",
            .Item => "item",
            .Definition => "textDocument/definition",
            .Declaration => "textDocument/declaration",
            .Hover => "textDocument/hover",
            .References => "textDocument/references",
            .Implementation => "textDocument/implementation",
            .TypeDefinition => "textDocument/typeDefinition",
            .FoldingRange => "textDocument/foldingRange",
            .DocumentLink => "textDocument/documentLink",
            .DocumentSymbol => "textDocument/documentSymbol",
            .Diagnostic => "textDocument/diagnostic",
        };
    }
}

/// LSIF element: either a `Vertex` or an `Edge`.
pub union(enum) Element {
    Vertex: Vertex,
    Edge: Edge,
}

/// Top-level LSIF NDJSON entry combining `id` and `Element`.
pub struct Entry {
    id: Id = .{ Number: 0 },
    data: Element = .{ Vertex: .{ DefinitionResult: {} } },
}

/// Definition result type helper.
pub union(enum) DefinitionResultType {
    Scalar: LocationOrRangeId,
    Array: []const LocationOrRangeId,
}
