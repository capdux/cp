// packages/utoipa-gen/src/path_response.cp — HTTP status codes, Response, Header, Link, and IntoResponses
// Ported 1:1 from crates.io/utoipa-gen@6.0.1 (src/path/{response,response/header,response/link,response/derive,status}.rs)

import { CpVec } from "cap:col";
import { TextBuf, strEq, parseUsize } from "./text_buf.cp";
import { DiagnosticBag, UtoipaErrorCode } from "./diagnostics.cp";
import { SchemaFeatures } from "./features_validation.cp";
import { emitTypeSchemaJson } from "./component_schema.cp";
import { MediaTypeSpec } from "./path_media_body.cp";

/// Maps standard HTTP status codes (or constant names like `"OK"`, `"NOT_FOUND"`)
/// to canonical 3-digit status code strings.
pub fn normalizeStatusCode(raw: string): string? {
    if (strEq(raw, "default") || strEq(raw, "1XX") || strEq(raw, "2XX") || strEq(raw, "3XX") || strEq(raw, "4XX") || strEq(raw, "5XX")) {
        return raw;
    }
    if (strEq(raw, "CONTINUE")) { return "100"; }
    if (strEq(raw, "SWITCHING_PROTOCOLS")) { return "101"; }
    if (strEq(raw, "OK")) { return "200"; }
    if (strEq(raw, "CREATED")) { return "201"; }
    if (strEq(raw, "ACCEPTED")) { return "202"; }
    if (strEq(raw, "NO_CONTENT")) { return "204"; }
    if (strEq(raw, "PARTIAL_CONTENT")) { return "206"; }
    if (strEq(raw, "MOVED_PERMANENTLY")) { return "301"; }
    if (strEq(raw, "FOUND")) { return "302"; }
    if (strEq(raw, "SEE_OTHER")) { return "303"; }
    if (strEq(raw, "NOT_MODIFIED")) { return "304"; }
    if (strEq(raw, "TEMPORARY_REDIRECT")) { return "307"; }
    if (strEq(raw, "PERMANENT_REDIRECT")) { return "308"; }
    if (strEq(raw, "BAD_REQUEST")) { return "400"; }
    if (strEq(raw, "UNAUTHORIZED")) { return "401"; }
    if (strEq(raw, "PAYMENT_REQUIRED")) { return "402"; }
    if (strEq(raw, "FORBIDDEN")) { return "403"; }
    if (strEq(raw, "NOT_FOUND")) { return "404"; }
    if (strEq(raw, "METHOD_NOT_ALLOWED")) { return "405"; }
    if (strEq(raw, "NOT_ACCEPTABLE")) { return "406"; }
    if (strEq(raw, "REQUEST_TIMEOUT")) { return "408"; }
    if (strEq(raw, "CONFLICT")) { return "409"; }
    if (strEq(raw, "GONE")) { return "410"; }
    if (strEq(raw, "PAYLOAD_TOO_LARGE")) { return "413"; }
    if (strEq(raw, "UNSUPPORTED_MEDIA_TYPE")) { return "415"; }
    if (strEq(raw, "UNPROCESSABLE_ENTITY")) { return "422"; }
    if (strEq(raw, "TOO_MANY_REQUESTS")) { return "429"; }
    if (strEq(raw, "INTERNAL_SERVER_ERROR")) { return "500"; }
    if (strEq(raw, "NOT_IMPLEMENTED")) { return "501"; }
    if (strEq(raw, "BAD_GATEWAY")) { return "502"; }
    if (strEq(raw, "SERVICE_UNAVAILABLE")) { return "503"; }
    if (strEq(raw, "GATEWAY_TIMEOUT")) { return "504"; }
    if (num := parseUsize(raw)) {
        if (num >= 100 && num <= 599) {
            return raw;
        }
    }
    return null;
}

/// OpenAPI Response Header object (`src/path/response/header.rs::Header`).
pub struct HeaderSpec {
    pub name: string;
    pub type_name: string;
    pub description: string;
    pub required: bool;
    pub deprecated: bool;

    pub static fn new(name: string, type_name: string, description: string): HeaderSpec {
        return HeaderSpec {
            name: name,
            type_name: type_name,
            description: description,
            required: false,
            deprecated: false,
        };
    }

    pub fn emitJson(refs_out: *CpVec<string>, out: *TextBuf, diags: *DiagnosticBag) {
        if (_.name.len == 0) {
            diags.pushError(UtoipaErrorCode.InvalidHeaderName, "header name cannot be empty");
        }
        out.pushStr("{");
        let prev = false;
        if (_.description.len > 0) { out.pushJsonKvStr("description", _.description, prev); prev = true; }
        if (_.required) { out.pushJsonKvBool("required", true, prev); prev = true; }
        if (_.deprecated) { out.pushJsonKvBool("deprecated", true, prev); prev = true; }
        if (prev) { out.pushStr(", "); }
        out.pushStr("\"schema\": ");
        let feat = SchemaFeatures.empty();
        defer feat.deinit();
        emitTypeSchemaJson(_.type_name, feat, refs_out, out);
        out.pushStr("}");
    }
}

/// Parameter mapping inside an OpenAPI Link object (`src/path/response/link.rs::LinkParameter`).
pub struct LinkParameter {
    pub name: string;
    pub expression: string;
}

/// OpenAPI Link object (`src/path/response/link.rs::Link`).
pub struct LinkSpec {
    pub name: string;
    pub operation_ref: string;
    pub operation_id: string;
    pub description: string;
    pub request_body_expr: string;
    pub parameters: CpVec<LinkParameter>;

    pub static fn toOperationId(name: string, operation_id: string, description: string): LinkSpec {
        return LinkSpec {
            name: name,
            operation_ref: "",
            operation_id: operation_id,
            description: description,
            request_body_expr: "",
            parameters: CpVec<LinkParameter>.new(),
        };
    }

    pub fn deinit(*_) {
        _.parameters.deinit();
    }

    pub fn addParameter(*_, name: string, expr: string) {
        _.parameters.push(LinkParameter { name: name, expression: expr });
    }

    pub fn emitJson(out: *TextBuf, diags: *DiagnosticBag) {
        if (_.operation_id.len == 0 && _.operation_ref.len == 0) {
            diags.pushError(UtoipaErrorCode.InvalidLinkTarget, _.name);
        }
        out.pushStr("{");
        let prev = false;
        if (_.operation_ref.len > 0) { out.pushJsonKvStr("operationRef", _.operation_ref, prev); prev = true; }
        if (_.operation_id.len > 0) { out.pushJsonKvStr("operationId", _.operation_id, prev); prev = true; }
        if (_.description.len > 0) { out.pushJsonKvStr("description", _.description, prev); prev = true; }
        if (_.request_body_expr.len > 0) { out.pushJsonKvStr("requestBody", _.request_body_expr, prev); prev = true; }
        if (_.parameters.len > 0) {
            if (prev) { out.pushStr(", "); }
            out.pushStr("\"parameters\": {");
            let i: usize = 0;
            while (i < _.parameters.len) {
                if (i > 0) { out.pushStr(", "); }
                out.pushJsonString(_.parameters.data[i].name);
                out.pushStr(": ");
                out.pushJsonString(_.parameters.data[i].expression);
                i += 1;
            }
            out.pushStr("}");
        }
        out.pushStr("}");
    }
}

/// OpenAPI Response object (`src/path/response.rs::ResponseValue`).
pub struct ResponseSpec {
    pub status: string;
    pub description: string;
    pub response_ref: string;
    pub contents: CpVec<MediaTypeSpec>;
    pub headers: CpVec<HeaderSpec>;
    pub links: CpVec<LinkSpec>;

    pub static fn new(status: string, description: string): ResponseSpec {
        return ResponseSpec {
            status: status,
            description: description,
            response_ref: "",
            contents: CpVec<MediaTypeSpec>.new(),
            headers: CpVec<HeaderSpec>.new(),
            links: CpVec<LinkSpec>.new(),
        };
    }

    pub static fn withJsonBody(status: string, description: string, body_type: string): ResponseSpec {
        let r = ResponseSpec.new(status, description);
        r.contents.push(MediaTypeSpec.new("application/json", body_type));
        return r;
    }

    pub static fn componentRef(status: string, ref_name: string): ResponseSpec {
        let r = ResponseSpec.new(status, "");
        r.response_ref = ref_name;
        return r;
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.contents.len) { _.contents.data[i].deinit(); i += 1; }
        _.contents.deinit();
        _.headers.deinit();
        i = 0;
        while (i < _.links.len) { _.links.data[i].deinit(); i += 1; }
        _.links.deinit();
    }

    pub fn addContent(*_, mt: MediaTypeSpec) {
        _.contents.push(mt);
    }

    pub fn addHeader(*_, hdr: HeaderSpec) {
        _.headers.push(hdr);
    }

    pub fn addLink(*_, link: LinkSpec) {
        _.links.push(link);
    }

    pub fn emitJson(refs_out: *CpVec<string>, out: *TextBuf, diags: *DiagnosticBag) {
        if (_.response_ref.len > 0) {
            out.pushStr("{\"$ref\": \"#/components/responses/");
            out.pushStr(_.response_ref);
            out.pushStr("\"}");
            return;
        }
        out.pushStr("{");
        out.pushJsonKvStr("description", _.description, false);
        if (_.headers.len > 0) {
            out.pushStr(", \"headers\": {");
            let i: usize = 0;
            while (i < _.headers.len) {
                if (i > 0) { out.pushStr(", "); }
                out.pushJsonString(_.headers.data[i].name);
                out.pushStr(": ");
                _.headers.data[i].emitJson(refs_out, out, diags);
                i += 1;
            }
            out.pushStr("}");
        }
        if (_.contents.len > 0) {
            out.pushStr(", \"content\": {");
            let i: usize = 0;
            while (i < _.contents.len) {
                if (i > 0) { out.pushStr(", "); }
                out.pushJsonString(_.contents.data[i].content_type);
                out.pushStr(": ");
                _.contents.data[i].emitJson(refs_out, out, diags);
                i += 1;
            }
            out.pushStr("}");
        }
        if (_.links.len > 0) {
            out.pushStr(", \"links\": {");
            let i: usize = 0;
            while (i < _.links.len) {
                if (i > 0) { out.pushStr(", "); }
                out.pushJsonString(_.links.data[i].name);
                out.pushStr(": ");
                _.links.data[i].emitJson(out, diags);
                i += 1;
            }
            out.pushStr("}");
        }
        out.pushStr("}");
    }
}

/// Collection of status-code keyed OpenAPI responses (`IntoResponses`).
pub struct ResponsesMap {
    pub items: CpVec<ResponseSpec>;

    pub static fn new(): ResponsesMap {
        return ResponsesMap { items: CpVec<ResponseSpec>.new() };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.items.len) {
            _.items.data[i].deinit();
            i += 1;
        }
        _.items.deinit();
    }

    pub fn add(*_, resp: ResponseSpec, diags: *DiagnosticBag) {
        if (norm := normalizeStatusCode(resp.status)) {
            let r = ResponseSpec {
                status: norm,
                description: resp.description,
                response_ref: resp.response_ref,
                contents: resp.contents,
                headers: resp.headers,
                links: resp.links,
            };
            let i: usize = 0;
            while (i < _.items.len) {
                if (strEq(_.items.data[i].status, norm)) {
                    diags.pushError(UtoipaErrorCode.DuplicateStatusCode, norm);
                    break;
                }
                i += 1;
            }
            _.items.push(r);
        } else {
            diags.pushError(UtoipaErrorCode.InvalidStatusCode, resp.status);
            _.items.push(resp);
        }
    }

    pub fn emitJson(refs_out: *CpVec<string>, out: *TextBuf, diags: *DiagnosticBag) {
        out.pushStr("{");
        let i: usize = 0;
        while (i < _.items.len) {
            if (i > 0) { out.pushStr(", "); }
            out.pushJsonString(_.items.data[i].status);
            out.pushStr(": ");
            _.items.data[i].emitJson(refs_out, out, diags);
            i += 1;
        }
        out.pushStr("}");
    }
}
