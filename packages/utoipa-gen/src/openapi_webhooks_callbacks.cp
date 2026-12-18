// packages/utoipa-gen/src/openapi_webhooks_callbacks.cp — OpenAPI 3.1 Webhooks, Callbacks, Runtime Expressions, and Multi-Method PathItems
// Ported from crates.io/utoipa-gen@6.0.1 OpenAPI 3.1 path/callback/webhook specifications

import { CpVec } from "cap:col";
import { TextBuf, trimAscii, strEq, strStartsWith } from "./text_buf.cp";
import { DiagnosticBag, UtoipaErrorCode } from "./diagnostics.cp";
import { HttpMethod, httpMethodName, OperationSpec } from "./path_operation.cp";
import { ParameterSpec } from "./into_params.cp";

/// OpenAPI 3.1 Runtime Expression kinds used in Links and Callbacks
/// (RFC / OpenAPI 3.1 Runtime Expression grammar: `$url`, `$method`, `$statusCode`, `$request.*`, `$response.*`).
pub enum RuntimeExprKind {
    Url,
    Method,
    StatusCode,
    RequestHeader,
    RequestQuery,
    RequestPath,
    RequestBody,
    ResponseHeader,
    ResponseBody,
    Invalid,
}

/// Parsed OpenAPI 3.1 runtime expression (e.g. `$response.body#/id` or `$request.header.X-Req-Id`).
pub struct RuntimeExpression {
    pub raw: string;
    pub kind: RuntimeExprKind;
    pub target_name: string;
    pub json_pointer: string;

    pub static fn parse(raw: string): RuntimeExpression {
        let s = trimAscii(raw);
        if (strEq(s, "$url")) {
            return RuntimeExpression { raw: s, kind: RuntimeExprKind.Url, target_name: "", json_pointer: "" };
        }
        if (strEq(s, "$method")) {
            return RuntimeExpression { raw: s, kind: RuntimeExprKind.Method, target_name: "", json_pointer: "" };
        }
        if (strEq(s, "$statusCode")) {
            return RuntimeExpression { raw: s, kind: RuntimeExprKind.StatusCode, target_name: "", json_pointer: "" };
        }
        if (strStartsWith(s, "$request.header.")) {
            return RuntimeExpression { raw: s, kind: RuntimeExprKind.RequestHeader, target_name: s[16..s.len], json_pointer: "" };
        }
        if (strStartsWith(s, "$request.query.")) {
            return RuntimeExpression { raw: s, kind: RuntimeExprKind.RequestQuery, target_name: s[15..s.len], json_pointer: "" };
        }
        if (strStartsWith(s, "$request.path.")) {
            return RuntimeExpression { raw: s, kind: RuntimeExprKind.RequestPath, target_name: s[14..s.len], json_pointer: "" };
        }
        if (strStartsWith(s, "$request.body#")) {
            return RuntimeExpression { raw: s, kind: RuntimeExprKind.RequestBody, target_name: "", json_pointer: s[14..s.len] };
        }
        if (strEq(s, "$request.body")) {
            return RuntimeExpression { raw: s, kind: RuntimeExprKind.RequestBody, target_name: "", json_pointer: "" };
        }
        if (strStartsWith(s, "$response.header.")) {
            return RuntimeExpression { raw: s, kind: RuntimeExprKind.ResponseHeader, target_name: s[17..s.len], json_pointer: "" };
        }
        if (strStartsWith(s, "$response.body#")) {
            return RuntimeExpression { raw: s, kind: RuntimeExprKind.ResponseBody, target_name: "", json_pointer: s[15..s.len] };
        }
        if (strEq(s, "$response.body")) {
            return RuntimeExpression { raw: s, kind: RuntimeExprKind.ResponseBody, target_name: "", json_pointer: "" };
        }
        return RuntimeExpression { raw: s, kind: RuntimeExprKind.Invalid, target_name: "", json_pointer: "" };
    }

    pub fn isValid(): bool {
        return _.kind != RuntimeExprKind.Invalid;
    }
}

/// Multi-method OpenAPI PathItem grouping multiple HTTP operations sharing the same URL template.
pub struct PathItemSpec {
    pub path_template: string;
    pub summary: string;
    pub description: string;
    pub operations: CpVec<OperationSpec>;
    pub shared_parameters: CpVec<ParameterSpec>;

    pub static fn new(path_template: string): PathItemSpec {
        return PathItemSpec {
            path_template: path_template,
            summary: "",
            description: "",
            operations: CpVec<OperationSpec>.new(),
            shared_parameters: CpVec<ParameterSpec>.new(),
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.operations.len) { _.operations.data[i].deinit(); i += 1; }
        _.operations.deinit();
        i = 0;
        while (i < _.shared_parameters.len) { _.shared_parameters.data[i].deinit(); i += 1; }
        _.shared_parameters.deinit();
    }

    pub fn addOperation(*_, op: OperationSpec) {
        _.operations.push(op);
    }

    pub fn addSharedParameter(*_, p: ParameterSpec) {
        _.shared_parameters.push(p);
    }

    pub fn hasMethod(m: HttpMethod): bool {
        let i: usize = 0;
        while (i < _.operations.len) {
            if (_.operations.data[i].method == m) { return true; }
            i += 1;
        }
        return false;
    }

    pub fn emitJson(refs_out: *CpVec<string>, out: *TextBuf, diags: *DiagnosticBag) {
        out.pushStr("{");
        let prev = false;
        if (_.summary.len > 0) { out.pushJsonKvStr("summary", _.summary, prev); prev = true; }
        if (_.description.len > 0) { out.pushJsonKvStr("description", _.description, prev); prev = true; }
        if (_.shared_parameters.len > 0) {
            if (prev) { out.pushStr(", "); }
            out.pushStr("\"parameters\": [");
            let pi: usize = 0;
            while (pi < _.shared_parameters.len) {
                if (pi > 0) { out.pushStr(", "); }
                _.shared_parameters.data[pi].emitJson(refs_out, out, diags);
                pi += 1;
            }
            out.pushStr("]");
            prev = true;
        }
        let i: usize = 0;
        while (i < _.operations.len) {
            if (prev) { out.pushStr(", "); }
            out.pushJsonString(httpMethodName(_.operations.data[i].method));
            out.pushStr(": ");
            _.operations.data[i].emitJson(refs_out, out, diags);
            prev = true;
            i += 1;
        }
        out.pushStr("}");
    }
}

/// OpenAPI 3.1 Webhook entry (named top-level PathItem triggered out-of-band).
pub struct WebhookSpec {
    pub event_name: string;
    pub item: PathItemSpec;

    pub static fn new(event_name: string): WebhookSpec {
        return WebhookSpec {
            event_name: event_name,
            item: PathItemSpec.new("/"),
        };
    }

    pub fn deinit(*_) {
        _.item.deinit();
    }

    pub fn emitJson(refs_out: *CpVec<string>, out: *TextBuf, diags: *DiagnosticBag) {
        _.item.emitJson(refs_out, out, diags);
    }
}

/// OpenAPI 3.1 Callback object mapping a runtime URL expression to a `PathItemSpec`.
pub struct CallbackSpec {
    pub name: string;
    pub url_expression: string;
    pub item: PathItemSpec;

    pub static fn new(name: string, url_expression: string): CallbackSpec {
        return CallbackSpec {
            name: name,
            url_expression: url_expression,
            item: PathItemSpec.new("/"),
        };
    }

    pub fn deinit(*_) {
        _.item.deinit();
    }

    pub fn emitJson(refs_out: *CpVec<string>, out: *TextBuf, diags: *DiagnosticBag) {
        out.pushStr("{");
        out.pushJsonString(_.url_expression);
        out.pushStr(": ");
        _.item.emitJson(refs_out, out, diags);
        out.pushStr("}");
    }
}
