// LSP Moniker types (`lsp-types::moniker`)

const std = @import("std");
import { JsonValue } from "cap:json";
import {
    DynamicRegistrationClientCapabilities,
    PartialResultParams,
    TextDocumentPositionParams,
    TextDocumentRegistrationOptions,
    WorkDoneProgressOptions,
    WorkDoneProgressParams,
} from "./position.cp";
import { JsonObjectBuilder, jsonStr, getRequiredStr, getOptStr } from "./json_helpers.cp";

pub type MonikerClientCapabilities = DynamicRegistrationClientCapabilities;

/// Moniker server options.
pub struct MonikerOptions {
    work_done_progress_options: WorkDoneProgressOptions = .{},
}

/// Moniker registration options.
pub struct MonikerRegistrationOptions {
    text_document_registration_options: TextDocumentRegistrationOptions = .{},
    moniker_options: MonikerOptions = .{},
}

/// Server capability for moniker provider.
pub union(enum) MonikerServerCapabilities {
    Options: MonikerOptions,
    RegistrationOptions: MonikerRegistrationOptions,
}

/// Moniker uniqueness level to define scope of the moniker.
pub enum UniquenessLevel {
    Document,
    Project,
    Group,
    Scheme,
    Global,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Document => "document",
            .Project => "project",
            .Group => "group",
            .Scheme => "scheme",
            .Global => "global",
        };
    }

    pub static fn fromStr(s: []const u8): UniquenessLevel! {
        if (std.mem.eql(u8, s, "document")) return .Document;
        if (std.mem.eql(u8, s, "project")) return .Project;
        if (std.mem.eql(u8, s, "group")) return .Group;
        if (std.mem.eql(u8, s, "scheme")) return .Scheme;
        if (std.mem.eql(u8, s, "global")) return .Global;
        return error.InvalidVariant;
    }

    pub fn toJson(): JsonValue {
        return jsonStr(_.asStr());
    }
}

/// The moniker kind.
pub enum MonikerKind {
    Import,
    Export,
    Local,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Import => "import",
            .Export => "export",
            .Local => "local",
        };
    }

    pub static fn fromStr(s: []const u8): MonikerKind! {
        if (std.mem.eql(u8, s, "import")) return .Import;
        if (std.mem.eql(u8, s, "export")) return .Export;
        if (std.mem.eql(u8, s, "local")) return .Local;
        return error.InvalidVariant;
    }

    pub fn toJson(): JsonValue {
        return jsonStr(_.asStr());
    }
}

/// Parameters for `textDocument/moniker`.
pub struct MonikerParams {
    text_document_position_params: TextDocumentPositionParams = .{},
    work_done_progress_params: WorkDoneProgressParams = .{},
    partial_result_params: PartialResultParams = .{},
}

/// Moniker definition matching LSIF 0.5 moniker specification.
pub struct Moniker {
    scheme: []const u8 = "",
    identifier: []const u8 = "",
    unique: UniquenessLevel = .Document,
    kind: MonikerKind? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putStr("scheme", _.scheme);
        try b.putStr("identifier", _.identifier);
        try b.put("unique", _.unique.toJson());
        if (k := _.kind) {
            try b.put("kind", k.toJson());
        }
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): Moniker! {
        let kind: MonikerKind? = null;
        if (ks := getOptStr(val, "kind")) {
            kind = try MonikerKind.fromStr(ks);
        }
        return Moniker{
            scheme: try getRequiredStr(val, "scheme"),
            identifier: try getRequiredStr(val, "identifier"),
            unique: try UniquenessLevel.fromStr(try getRequiredStr(val, "unique")),
            kind: kind,
        };
    }
}
