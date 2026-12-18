// packages/utoipa-gen/src/path_operation.cp — HTTP methods, Path operations, Security requirements, and template validation
// Ported 1:1 from crates.io/utoipa-gen@6.0.1 (src/path.rs, src/path/handler.rs, src/security_requirement.rs)

import { CpVec } from "cap:col";
import { TextBuf, strEq, strStartsWith } from "./text_buf.cp";
import { DiagnosticBag, UtoipaErrorCode } from "./diagnostics.cp";
import { ParameterSpec, ParameterIn } from "./into_params.cp";
import { RequestBodySpec } from "./path_media_body.cp";
import { ResponsesMap, ResponseSpec } from "./path_response.cp";

/// HTTP methods supported by `#[utoipa::path(...)]` (`src/path.rs::HttpMethod`).
pub enum HttpMethod {
    Get,
    Post,
    Put,
    Delete,
    Options,
    Head,
    Patch,
    Trace,
    Connect,
}

/// Returns the lowercase OpenAPI path-item method key (`"get"`, `"post"`, ...).
pub fn httpMethodName(m: HttpMethod): string {
    match (m) {
        HttpMethod.Get => return "get",
        HttpMethod.Post => return "post",
        HttpMethod.Put => return "put",
        HttpMethod.Delete => return "delete",
        HttpMethod.Options => return "options",
        HttpMethod.Head => return "head",
        HttpMethod.Patch => return "patch",
        HttpMethod.Trace => return "trace",
        HttpMethod.Connect => return "connect",
    }
}

/// Parses an HTTP method string (case-insensitive common forms).
pub fn parseHttpMethod(raw: string): HttpMethod? {
    if (strEq(raw, "get") || strEq(raw, "GET") || strEq(raw, "Get")) { return HttpMethod.Get; }
    if (strEq(raw, "post") || strEq(raw, "POST") || strEq(raw, "Post")) { return HttpMethod.Post; }
    if (strEq(raw, "put") || strEq(raw, "PUT") || strEq(raw, "Put")) { return HttpMethod.Put; }
    if (strEq(raw, "delete") || strEq(raw, "DELETE") || strEq(raw, "Delete")) { return HttpMethod.Delete; }
    if (strEq(raw, "options") || strEq(raw, "OPTIONS") || strEq(raw, "Options")) { return HttpMethod.Options; }
    if (strEq(raw, "head") || strEq(raw, "HEAD") || strEq(raw, "Head")) { return HttpMethod.Head; }
    if (strEq(raw, "patch") || strEq(raw, "PATCH") || strEq(raw, "Patch")) { return HttpMethod.Patch; }
    if (strEq(raw, "trace") || strEq(raw, "TRACE") || strEq(raw, "Trace")) { return HttpMethod.Trace; }
    if (strEq(raw, "connect") || strEq(raw, "CONNECT") || strEq(raw, "Connect")) { return HttpMethod.Connect; }
    return null;
}

/// Formats a handler function identifier into utoipa's generated `__path_<fn_name>` symbol
/// (`src/path.rs::format_path_ident`).
pub fn formatPathIdent(fn_name: string, out: *TextBuf) {
    out.clear();
    out.pushStr("__path_");
    out.pushStr(fn_name);
}

/// Extracts all `{param}` placeholder names from an OpenAPI path template (e.g. `"/users/{id}/posts/{post_id}"`).
pub fn extractPathTemplateParams(template: string): CpVec<string> {
    let names = CpVec<string>.new();
    let i: usize = 0;
    while (i < template.len) {
        if (template[i] == 123) {
            let start = i + 1;
            let end = start;
            while (end < template.len && template[end] != 125) {
                end += 1;
            }
            if (end > start && end < template.len && template[end] == 125) {
                names.push(template[start..end]);
                i = end + 1;
                continue;
            }
        }
        i += 1;
    }
    return names;
}

/// Single security scheme + OAuth scopes pair (`src/security_requirement.rs::SecurityRequirementsAttrItem`).
pub struct SecurityRequirementSpec {
    pub scheme_name: string;
    pub scopes: CpVec<string>;

    pub static fn new(scheme_name: string): SecurityRequirementSpec {
        return SecurityRequirementSpec {
            scheme_name: scheme_name,
            scopes: CpVec<string>.new(),
        };
    }

    pub fn deinit(*_) {
        _.scopes.deinit();
    }

    pub fn addScope(*_, scope: string) {
        _.scopes.push(scope);
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        out.pushJsonString(_.scheme_name);
        out.pushStr(": [");
        let i: usize = 0;
        while (i < _.scopes.len) {
            if (i > 0) { out.pushStr(", "); }
            out.pushJsonString(_.scopes.data[i]);
            i += 1;
        }
        out.pushStr("]}");
    }
}

/// OpenAPI Operation specification generated from `#[utoipa::path(...)]`.
pub struct OperationSpec {
    pub method: HttpMethod;
    pub path_template: string;
    pub context_path: string;
    pub operation_id: string;
    pub summary: string;
    pub description: string;
    pub deprecated: bool;
    pub tags: CpVec<string>;
    pub parameters: CpVec<ParameterSpec>;
    pub request_body: RequestBodySpec?;
    pub responses: ResponsesMap;
    pub security: CpVec<SecurityRequirementSpec>;

    pub static fn new(method: HttpMethod, path_template: string, operation_id: string): OperationSpec {
        return OperationSpec {
            method: method,
            path_template: path_template,
            context_path: "",
            operation_id: operation_id,
            summary: "",
            description: "",
            deprecated: false,
            tags: CpVec<string>.new(),
            parameters: CpVec<ParameterSpec>.new(),
            request_body: null,
            responses: ResponsesMap.new(),
            security: CpVec<SecurityRequirementSpec>.new(),
        };
    }

    pub fn deinit(*_) {
        _.tags.deinit();
        let i: usize = 0;
        while (i < _.parameters.len) { _.parameters.data[i].deinit(); i += 1; }
        _.parameters.deinit();
        if (rb := _.request_body) {
            let mut_rb = rb;
            mut_rb.deinit();
        }
        _.responses.deinit();
        i = 0;
        while (i < _.security.len) { _.security.data[i].deinit(); i += 1; }
        _.security.deinit();
    }

    pub fn addTag(*_, tag: string) {
        _.tags.push(tag);
    }

    pub fn addParameter(*_, p: ParameterSpec) {
        _.parameters.push(p);
    }

    pub fn addResponse(*_, resp: ResponseSpec, diags: *DiagnosticBag) {
        _.responses.add(resp, diags);
    }

    pub fn addSecurity(*_, sec: SecurityRequirementSpec) {
        _.security.push(sec);
    }

    /// Formats the full path (`context_path` + `path_template`) into `out`.
    pub fn fullPath(out: *TextBuf) {
        out.clear();
        if (_.context_path.len > 0) {
            out.pushStr(_.context_path);
        }
        out.pushStr(_.path_template);
    }

    /// Validates that `path_template` starts with `/` and every `{param}` has a declared `ParameterIn.Path`.
    pub fn validate(diags: *DiagnosticBag): bool {
        let ok = true;
        if (!strStartsWith(_.path_template, "/")) {
            diags.pushError(UtoipaErrorCode.InvalidPathTemplate, _.path_template);
            ok = false;
        }
        let template_params = extractPathTemplateParams(_.path_template);
        defer template_params.deinit();
        let ti: usize = 0;
        while (ti < template_params.len) {
            let pname = template_params.data[ti];
            let found = false;
            let pi: usize = 0;
            while (pi < _.parameters.len) {
                if (_.parameters.data[pi].location == ParameterIn.Path && strEq(_.parameters.data[pi].name, pname)) {
                    found = true;
                    break;
                }
                pi += 1;
            }
            if (!found) {
                diags.pushError(UtoipaErrorCode.UnmatchedPathParam, pname);
                ok = false;
            }
            ti += 1;
        }
        return ok;
    }

    /// Emits this Operation object as OpenAPI JSON into `out`.
    pub fn emitJson(refs_out: *CpVec<string>, out: *TextBuf, diags: *DiagnosticBag) {
        * = _.validate(diags);
        out.pushStr("{");
        let prev = false;
        if (_.tags.len > 0) {
            out.pushStr("\"tags\": [");
            let i: usize = 0;
            while (i < _.tags.len) {
                if (i > 0) { out.pushStr(", "); }
                out.pushJsonString(_.tags.data[i]);
                i += 1;
            }
            out.pushStr("]");
            prev = true;
        }
        if (_.summary.len > 0) { out.pushJsonKvStr("summary", _.summary, prev); prev = true; }
        if (_.description.len > 0) { out.pushJsonKvStr("description", _.description, prev); prev = true; }
        if (_.operation_id.len > 0) { out.pushJsonKvStr("operationId", _.operation_id, prev); prev = true; }
        if (_.deprecated) { out.pushJsonKvBool("deprecated", true, prev); prev = true; }

        if (_.parameters.len > 0) {
            if (prev) { out.pushStr(", "); }
            out.pushStr("\"parameters\": [");
            let i: usize = 0;
            while (i < _.parameters.len) {
                if (i > 0) { out.pushStr(", "); }
                _.parameters.data[i].emitJson(refs_out, out, diags);
                i += 1;
            }
            out.pushStr("]");
            prev = true;
        }

        if (rb := _.request_body) {
            if (prev) { out.pushStr(", "); }
            out.pushStr("\"requestBody\": ");
            rb.emitJson(refs_out, out, diags);
            prev = true;
        }

        if (prev) { out.pushStr(", "); }
        out.pushStr("\"responses\": ");
        _.responses.emitJson(refs_out, out, diags);

        if (_.security.len > 0) {
            out.pushStr(", \"security\": [");
            let i: usize = 0;
            while (i < _.security.len) {
                if (i > 0) { out.pushStr(", "); }
                _.security.data[i].emitJson(out);
                i += 1;
            }
            out.pushStr("]");
        }
        out.pushStr("}");
    }
}
