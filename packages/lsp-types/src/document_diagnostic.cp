// LSP Document Diagnostic Pull types (`lsp-types::document_diagnostic`, @since 3.17.0)

const std = @import("std");
import { JsonValue } from "cap:json";
import { Uri } from "./uri.cp";
import {
    Diagnostic,
    PartialResultParams,
    StaticRegistrationOptions,
    TextDocumentIdentifier,
    TextDocumentRegistrationOptions,
    WorkDoneProgressOptions,
    WorkDoneProgressParams,
} from "./position.cp";
import { JsonObjectBuilder, jsonArray, getRequiredStr, getOptStr } from "./json_helpers.cp";

/// Client capabilities specific to diagnostic pull requests (@since 3.17.0).
pub struct DiagnosticClientCapabilities {
    dynamic_registration: bool? = null,
    related_document_support: bool? = null,
}

/// Diagnostic server options (@since 3.17.0).
pub struct DiagnosticOptions {
    identifier: ([]const u8)? = null,
    inter_file_dependencies: bool = false,
    workspace_diagnostics: bool = false,
    work_done_progress_options: WorkDoneProgressOptions = .{},
}

/// Diagnostic registration options (@since 3.17.0).
pub struct DiagnosticRegistrationOptions {
    text_document_registration_options: TextDocumentRegistrationOptions = .{},
    diagnostic_options: DiagnosticOptions = .{},
    static_registration_options: StaticRegistrationOptions = .{},
}

/// Server capability for diagnostic pull provider.
pub union(enum) DiagnosticServerCapabilities {
    Options: DiagnosticOptions,
    RegistrationOptions: DiagnosticRegistrationOptions,
}

/// Parameters of `textDocument/diagnostic` (@since 3.17.0).
pub struct DocumentDiagnosticParams {
    text_document: TextDocumentIdentifier = .{},
    identifier: ([]const u8)? = null,
    previous_result_id: ([]const u8)? = null,
    work_done_progress_params: WorkDoneProgressParams = .{},
    partial_result_params: PartialResultParams = .{},
}

/// A diagnostic report with a full set of problems (@since 3.17.0).
pub struct FullDocumentDiagnosticReport {
    result_id: ([]const u8)? = null,
    items: []const Diagnostic = &.{},

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putStr("kind", "full");
        try b.putOptStr("resultId", _.result_id);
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

/// A diagnostic report indicating the last returned report is still accurate (@since 3.17.0).
pub struct UnchangedDocumentDiagnosticReport {
    result_id: []const u8 = "",

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putStr("kind", "unchanged");
        try b.putStr("resultId", _.result_id);
        return b.build();
    }
}

/// Document diagnostic report kind (`"full"` | `"unchanged"`, @since 3.17.0).
pub union(enum) DocumentDiagnosticReportKind {
    Full: FullDocumentDiagnosticReport,
    Unchanged: UnchangedDocumentDiagnosticReport,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        return switch (_) {
            .Full f => f.toJson(allocator),
            .Unchanged u => u.toJson(allocator),
        };
    }
}

/// Entry pairing a related document URI with its diagnostic report.
pub struct RelatedDocumentDiagnosticEntry {
    uri: Uri = .{},
    report: DocumentDiagnosticReportKind = .{ Full: .{} },
}

/// A full diagnostic report with optional related documents (@since 3.17.0).
pub struct RelatedFullDocumentDiagnosticReport {
    related_documents: ([]const RelatedDocumentDiagnosticEntry)? = null,
    full_document_diagnostic_report: FullDocumentDiagnosticReport = .{},
}

/// An unchanged diagnostic report with optional related documents (@since 3.17.0).
pub struct RelatedUnchangedDocumentDiagnosticReport {
    related_documents: ([]const RelatedDocumentDiagnosticEntry)? = null,
    unchanged_document_diagnostic_report: UnchangedDocumentDiagnosticReport = .{},
}

/// The result of a document diagnostic pull request (@since 3.17.0).
pub union(enum) DocumentDiagnosticReport {
    Full: RelatedFullDocumentDiagnosticReport,
    Unchanged: RelatedUnchangedDocumentDiagnosticReport,
}

/// Partial result for a document diagnostic report (@since 3.17.0).
pub struct DocumentDiagnosticReportPartialResult {
    related_documents: ([]const RelatedDocumentDiagnosticEntry)? = null,
}

/// Combined result or partial result for `textDocument/diagnostic`.
pub union(enum) DocumentDiagnosticReportResult {
    Report: DocumentDiagnosticReport,
    Partial: DocumentDiagnosticReportPartialResult,
}

/// Cancellation data returned from a diagnostic request (@since 3.17.0).
pub struct DiagnosticServerCancellationData {
    retrigger_request: bool = true,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putBool("retriggerRequest", _.retrigger_request);
        return b.build();
    }
}
