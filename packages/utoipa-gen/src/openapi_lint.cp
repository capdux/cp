// packages/utoipa-gen/src/openapi_lint.cp — OpenAPI 3.1 specification linter & best-practice rules
// Checks operationId, descriptions, tags, trailing slashes, info metadata, and unused components

import { Vec } from "cap:collections";
import { TextBuf, strEq, strEndsWith } from "./text_buf.cp";
import { OpenApiDocument } from "./openapi_info_server.cp";
import { DiagnosticBag } from "./diagnostics.cp";

/// Severity of an OpenAPI lint finding.
pub enum LintSeverity {
    Error,
    Warning,
    Info,
}

/// Single OpenAPI lint finding.
pub struct LintFinding {
    pub rule_id: string;
    pub severity: LintSeverity;
    pub path: string;
    pub message: string;
}

/// Collection of lint findings from `lintOpenApiDocument`.
pub struct LintReport {
    pub findings: Vec<LintFinding>;
    pub error_count: usize;
    pub warning_count: usize;
    pub info_count: usize;

    pub static fn empty(): LintReport {
        return LintReport {
            findings: Vec<LintFinding>.new(),
            error_count: 0,
            warning_count: 0,
            info_count: 0,
        };
    }

    pub fn deinit(*_) {
        _.findings.deinit();
    }

    pub fn add(*_, rule_id: string, sev: LintSeverity, path: string, message: string) {
        if (sev == LintSeverity.Error) { _.error_count += 1; }
        else if (sev == LintSeverity.Warning) { _.warning_count += 1; }
        else { _.info_count += 1; }
        _.findings.push(LintFinding {
            rule_id: rule_id,
            severity: sev,
            path: path,
            message: message,
        });
    }

    pub fn len(): usize {
        return _.findings.len;
    }

    pub fn isClean(): bool {
        return _.error_count == 0 && _.warning_count == 0;
    }
}

/// Runs Spectral/OpenAPI best-practice lint rules over `doc`.
pub fn lintOpenApiDocument(doc: OpenApiDocument): LintReport {
    let report = LintReport.empty();

    // Rule: info-contact
    if (doc.info.contact.isEmpty()) {
        report.add("info-contact", LintSeverity.Info, "/info", "API info should include contact metadata");
    }
    // Rule: info-license
    if (doc.info.license.isEmpty()) {
        report.add("info-license", LintSeverity.Info, "/info", "API info should include license metadata");
    }
    // Rule: info-description
    if (doc.info.description.len == 0) {
        report.add("info-description", LintSeverity.Warning, "/info", "API info should include a description");
    }

    // Rule: server-trailing-slash
    let i: usize = 0;
    while (i < doc.servers.len) {
        let url = doc.servers.data[i].url;
        if (url.len > 1 && strEndsWith(url, "/")) {
            report.add("server-trailing-slash", LintSeverity.Warning, url, "Server URL should not end with a trailing slash");
        }
        i += 1;
    }

    // Rule: tag-description
    i = 0;
    while (i < doc.tags.len) {
        if (doc.tags.data[i].description.len == 0) {
            report.add("tag-description", LintSeverity.Info, doc.tags.data[i].name, "Tag should have a description");
        }
        i += 1;
    }

    // Operation rules
    i = 0;
    while (i < doc.operations.len) {
        let op = doc.operations.data[i];
        if (op.operation_id.len == 0) {
            report.add("operation-operationId", LintSeverity.Warning, op.path_template, "Operation should define a unique operationId");
        }
        if (op.summary.len == 0 && op.description.len == 0) {
            report.add("operation-description", LintSeverity.Warning, op.path_template, "Operation should provide a summary or description");
        }
        if (op.tags.len == 0) {
            report.add("operation-tags", LintSeverity.Info, op.path_template, "Operation should belong to at least one tag");
        }
        if (op.path_template.len > 1 && strEndsWith(op.path_template, "/")) {
            report.add("path-no-trailing-slash", LintSeverity.Warning, op.path_template, "Path template should not end with a trailing slash");
        }
        if (op.responses.items.len == 0) {
            report.add("operation-responses", LintSeverity.Error, op.path_template, "Operation must define at least one response");
        }
        i += 1;
    }

    // Unused component schemas check
    let tmp = TextBuf.new();
    defer tmp.deinit();
    let diags = DiagnosticBag.new();
    defer diags.deinit();
    let refs = doc.emitJson(*tmp, *diags);
    defer refs.deinit();

    i = 0;
    while (i < doc.struct_schemas.len) {
        let sname = doc.struct_schemas.data[i].schemaName();
        let used = false;
        let k: usize = 0;
        while (k < refs.len) {
            if (strEq(refs.data[k], sname)) {
                used = true;
                break;
            }
            k += 1;
        }
        if (!used) {
            report.add("no-unused-components", LintSeverity.Info, sname, "Component schema is not referenced by any path or schema");
        }
        i += 1;
    }

    return report;
}
