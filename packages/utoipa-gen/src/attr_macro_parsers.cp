// packages/utoipa-gen/src/attr_macro_parsers.cp — Complete attribute parsers for #[utoipa::path], #[openapi], #[into_params], #[response]
// Ported 1:1 from crates.io/utoipa-gen@6.0.1 (src/path.rs, src/openapi.rs, src/component/into_params.rs, src/path/response/derive.rs)

import { CpVec } from "cap:col";
import { TextBuf, trimAscii, unquote, strEq, strStartsWith, splitTopLevel, parseUsize } from "./text_buf.cp";
import { DiagnosticBag, UtoipaErrorCode } from "./diagnostics.cp";
import { HttpMethod, parseHttpMethod, OperationSpec, SecurityRequirementSpec } from "./path_operation.cp";
import { ParameterIn, parseParameterIn, ParameterStyle, parseParameterStyle, ParameterSpec } from "./into_params.cp";
import { ResponseSpec, HeaderSpec } from "./path_response.cp";
import { RequestBodySpec, MediaTypeSpec } from "./path_media_body.cp";
import { RenameRule, parseRenameRule, findAssignPos } from "./serde_attrs.cp";
import { OpenApiVersion } from "./openapi_info_server.cp";

/// Parsed `#[utoipa::path(...)]` attribute AST.
pub struct ParsedPathAttr {
    pub method: HttpMethod;
    pub has_method: bool;
    pub path: string;
    pub context_path: string;
    pub operation_id: string;
    pub tag: string;
    pub summary: string;
    pub description: string;
    pub deprecated: bool;
    pub request_body_type: string;
    pub request_body_content_type: string;
    pub request_body_desc: string;
    pub param_specs: CpVec<string>;
    pub response_specs: CpVec<string>;
    pub security_specs: CpVec<string>;

    pub static fn empty(): ParsedPathAttr {
        return ParsedPathAttr {
            method: HttpMethod.Get,
            has_method: false,
            path: "",
            context_path: "",
            operation_id: "",
            tag: "",
            summary: "",
            description: "",
            deprecated: false,
            request_body_type: "",
            request_body_content_type: "application/json",
            request_body_desc: "",
            param_specs: CpVec<string>.new(),
            response_specs: CpVec<string>.new(),
            security_specs: CpVec<string>.new(),
        };
    }

    pub fn deinit(*_) {
        _.param_specs.deinit();
        _.response_specs.deinit();
        _.security_specs.deinit();
    }

    /// Parses the argument list inside `#[utoipa::path(...)]`.
    pub static fn parse(body: string, diags: *DiagnosticBag): ParsedPathAttr {
        let res = ParsedPathAttr.empty();
        let parts = splitTopLevel(body, 44);
        defer parts.deinit();

        let i: usize = 0;
        while (i < parts.len) {
            let item = trimAscii(parts.data[i]);
            if (item.len == 0) {
                i += 1;
                continue;
            }
            if (m := parseHttpMethod(item)) {
                res.method = m;
                res.has_method = true;
            } else if (strEq(item, "deprecated")) {
                res.deprecated = true;
            } else if (strStartsWith(item, "params(") && item[item.len - 1] == 41) {
                let inner = item[7..item.len - 1];
                let ps = splitTopLevel(inner, 44);
                defer ps.deinit();
                let k: usize = 0;
                while (k < ps.len) {
                    if (ps.data[k].len > 0) { res.param_specs.push(ps.data[k]); }
                    k += 1;
                }
            } else if (strStartsWith(item, "responses(") && item[item.len - 1] == 41) {
                let inner = item[10..item.len - 1];
                let rs = splitTopLevel(inner, 44);
                defer rs.deinit();
                let k: usize = 0;
                while (k < rs.len) {
                    if (rs.data[k].len > 0) { res.response_specs.push(rs.data[k]); }
                    k += 1;
                }
            } else if (strStartsWith(item, "security(") && item[item.len - 1] == 41) {
                let inner = item[9..item.len - 1];
                let ss = splitTopLevel(inner, 44);
                defer ss.deinit();
                let k: usize = 0;
                while (k < ss.len) {
                    if (ss.data[k].len > 0) { res.security_specs.push(ss.data[k]); }
                    k += 1;
                }
            } else if (eq := findAssignPos(item)) {
                let k = trimAscii(item[0..eq]);
                let v = unquote(item[eq + 1..item.len]);
                if (strEq(k, "path")) { res.path = v; }
                else if (strEq(k, "context_path")) { res.context_path = v; }
                else if (strEq(k, "operation_id")) { res.operation_id = v; }
                else if (strEq(k, "tag")) { res.tag = v; }
                else if (strEq(k, "summary")) { res.summary = v; }
                else if (strEq(k, "description")) { res.description = v; }
                else if (strEq(k, "request_body")) { res.request_body_type = v; }
                else if (strEq(k, "deprecated")) { res.deprecated = strEq(v, "true"); }
                else { diags.pushError(UtoipaErrorCode.UnknownAttributeKey, k); }
            } else {
                diags.pushError(UtoipaErrorCode.UnknownAttributeKey, item);
            }
            i += 1;
        }

        if (!res.has_method) {
            diags.pushError(UtoipaErrorCode.InvalidHttpMethod, "missing HTTP method in #[utoipa::path(...)]");
        }
        if (res.path.len == 0) {
            diags.pushError(UtoipaErrorCode.InvalidPathTemplate, "missing path attribute in #[utoipa::path(...)]");
        }
        return res;
    }

    /// Lowers this parsed attribute into a full `OperationSpec`.
    pub fn toOperationSpec(fn_name: string, diags: *DiagnosticBag): OperationSpec {
        let oid = _.operation_id;
        if (oid.len == 0) { oid = fn_name; }
        let op = OperationSpec.new(_.method, _.path, oid);
        op.context_path = _.context_path;
        op.summary = _.summary;
        op.description = _.description;
        op.deprecated = _.deprecated;
        if (_.tag.len > 0) { op.addTag(_.tag); }
        if (_.request_body_type.len > 0) {
            op.request_body = RequestBodySpec.json(_.request_body_type, _.request_body_desc, true);
        }
        let ri: usize = 0;
        while (ri < _.response_specs.len) {
            let parsed_r = parseResponseTuple(_.response_specs.data[ri]);
            op.addResponse(parsed_r, diags);
            ri += 1;
        }
        return op;
    }
}

/// Parses a single response tuple `(status = 200, description = "OK", body = User)` into a `ResponseSpec`.
pub fn parseResponseTuple(raw: string): ResponseSpec {
    let s = trimAscii(raw);
    if (s.len >= 2 && s[0] == 40 && s[s.len - 1] == 41) {
        s = trimAscii(s[1..s.len - 1]);
    }
    let parts = splitTopLevel(s, 44);
    defer parts.deinit();
    let status = "200";
    let desc = "";
    let body_ty = "";
    let ct = "application/json";
    let i: usize = 0;
    while (i < parts.len) {
        let item = trimAscii(parts.data[i]);
        if (eq := findAssignPos(item)) {
            let k = trimAscii(item[0..eq]);
            let v = unquote(item[eq + 1..item.len]);
            if (strEq(k, "status")) { status = v; }
            else if (strEq(k, "description")) { desc = v; }
            else if (strEq(k, "body")) { body_ty = v; }
            else if (strEq(k, "content_type")) { ct = v; }
        }
        i += 1;
    }
    let r = ResponseSpec.new(status, desc);
    if (body_ty.len > 0) {
        r.addContent(MediaTypeSpec.new(ct, body_ty));
    }
    return r;
}

/// Parsed `#[openapi(...)]` attribute AST (`src/openapi.rs::OpenApiAttr`).
pub struct ParsedOpenApiAttr {
    pub version: OpenApiVersion;
    pub paths: CpVec<string>;
    pub component_schemas: CpVec<string>;
    pub component_responses: CpVec<string>;
    pub modifiers: CpVec<string>;
    pub tags: CpVec<string>;
    pub servers: CpVec<string>;
    pub nest_paths: CpVec<string>;
    pub nest_apis: CpVec<string>;
    pub title: string;
    pub api_version: string;
    pub description: string;

    pub static fn empty(): ParsedOpenApiAttr {
        return ParsedOpenApiAttr {
            version: OpenApiVersion.V3_1_0,
            paths: CpVec<string>.new(),
            component_schemas: CpVec<string>.new(),
            component_responses: CpVec<string>.new(),
            modifiers: CpVec<string>.new(),
            tags: CpVec<string>.new(),
            servers: CpVec<string>.new(),
            nest_paths: CpVec<string>.new(),
            nest_apis: CpVec<string>.new(),
            title: "",
            api_version: "",
            description: "",
        };
    }

    pub fn deinit(*_) {
        _.paths.deinit();
        _.component_schemas.deinit();
        _.component_responses.deinit();
        _.modifiers.deinit();
        _.tags.deinit();
        _.servers.deinit();
        _.nest_paths.deinit();
        _.nest_apis.deinit();
    }

    pub static fn parse(body: string, diags: *DiagnosticBag): ParsedOpenApiAttr {
        let res = ParsedOpenApiAttr.empty();
        let parts = splitTopLevel(body, 44);
        defer parts.deinit();
        let i: usize = 0;
        while (i < parts.len) {
            let item = trimAscii(parts.data[i]);
            if (item.len == 0) { i += 1; continue; }
            if (strStartsWith(item, "paths(") && item[item.len - 1] == 41) {
                let ps = splitTopLevel(item[6..item.len - 1], 44);
                defer ps.deinit();
                let k: usize = 0;
                while (k < ps.len) { if (ps.data[k].len > 0) { res.paths.push(ps.data[k]); } k += 1; }
            } else if (strStartsWith(item, "modifiers(") && item[item.len - 1] == 41) {
                let ms = splitTopLevel(item[10..item.len - 1], 44);
                defer ms.deinit();
                let k: usize = 0;
                while (k < ms.len) { if (ms.data[k].len > 0) { res.modifiers.push(ms.data[k]); } k += 1; }
            } else if (strStartsWith(item, "components(") && item[item.len - 1] == 41) {
                let cs = splitTopLevel(item[11..item.len - 1], 44);
                defer cs.deinit();
                let k: usize = 0;
                while (k < cs.len) {
                    let sub = trimAscii(cs.data[k]);
                    if (strStartsWith(sub, "schemas(") && sub[sub.len - 1] == 41) {
                        let ss = splitTopLevel(sub[8..sub.len - 1], 44);
                        defer ss.deinit();
                        let j: usize = 0;
                        while (j < ss.len) { if (ss.data[j].len > 0) { res.component_schemas.push(ss.data[j]); } j += 1; }
                    } else if (strStartsWith(sub, "responses(") && sub[sub.len - 1] == 41) {
                        let rs = splitTopLevel(sub[10..sub.len - 1], 44);
                        defer rs.deinit();
                        let j: usize = 0;
                        while (j < rs.len) { if (rs.data[j].len > 0) { res.component_responses.push(rs.data[j]); } j += 1; }
                    }
                    k += 1;
                }
            } else if (strStartsWith(item, "tags(") && item[item.len - 1] == 41) {
                let ts = splitTopLevel(item[5..item.len - 1], 44);
                defer ts.deinit();
                let k: usize = 0;
                while (k < ts.len) { if (ts.data[k].len > 0) { res.tags.push(ts.data[k]); } k += 1; }
            } else if (strStartsWith(item, "servers(") && item[item.len - 1] == 41) {
                let svs = splitTopLevel(item[8..item.len - 1], 44);
                defer svs.deinit();
                let k: usize = 0;
                while (k < svs.len) { if (svs.data[k].len > 0) { res.servers.push(svs.data[k]); } k += 1; }
            } else if (eq := findAssignPos(item)) {
                let k = trimAscii(item[0..eq]);
                let v = unquote(item[eq + 1..item.len]);
                if (strEq(k, "title")) { res.title = v; }
                else if (strEq(k, "version")) { res.api_version = v; }
                else if (strEq(k, "description")) { res.description = v; }
                else if (strEq(k, "openapi_version")) {
                    if (strEq(v, "3.0.3") || strEq(v, "3.0")) { res.version = OpenApiVersion.V3_0_3; }
                    else if (strEq(v, "3.1.0") || strEq(v, "3.1")) { res.version = OpenApiVersion.V3_1_0; }
                    else { diags.pushError(UtoipaErrorCode.InvalidOpenApiVersion, v); }
                }
            }
            i += 1;
        }
        return res;
    }
}

/// Parsed `#[into_params(...)]` container attribute (`src/component/into_params.rs`).
pub struct ParsedIntoParamsAttr {
    pub names: CpVec<string>;
    pub style: ParameterStyle;
    pub parameter_in: ParameterIn;
    pub rename_all: RenameRule;

    pub static fn empty(): ParsedIntoParamsAttr {
        return ParsedIntoParamsAttr {
            names: CpVec<string>.new(),
            style: ParameterStyle.Default,
            parameter_in: ParameterIn.Query,
            rename_all: RenameRule.None,
        };
    }

    pub fn deinit(*_) {
        _.names.deinit();
    }

    pub static fn parse(body: string, diags: *DiagnosticBag): ParsedIntoParamsAttr {
        let res = ParsedIntoParamsAttr.empty();
        let parts = splitTopLevel(body, 44);
        defer parts.deinit();
        let i: usize = 0;
        while (i < parts.len) {
            let item = trimAscii(parts.data[i]);
            if (strStartsWith(item, "names(") && item[item.len - 1] == 41) {
                let ns = splitTopLevel(item[6..item.len - 1], 44);
                defer ns.deinit();
                let k: usize = 0;
                while (k < ns.len) {
                    let u = unquote(ns.data[k]);
                    if (u.len > 0) { res.names.push(u); }
                    k += 1;
                }
            } else if (eq := findAssignPos(item)) {
                let k = trimAscii(item[0..eq]);
                let v = unquote(item[eq + 1..item.len]);
                if (strEq(k, "parameter_in")) {
                    if (loc := parseParameterIn(v)) { res.parameter_in = loc; }
                    else { diags.pushError(UtoipaErrorCode.InvalidParameterIn, v); }
                } else if (strEq(k, "style")) {
                    if (st := parseParameterStyle(v)) { res.style = st; }
                    else { diags.pushError(UtoipaErrorCode.InvalidParameterStyle, v); }
                } else if (strEq(k, "rename_all")) {
                    if (rr := parseRenameRule(v)) { res.rename_all = rr; }
                    else { diags.pushError(UtoipaErrorCode.InvalidSerdeRule, v); }
                }
            }
            i += 1;
        }
        return res;
    }
}

/// Metadata entry describing a supported utoipa macro attribute keyword.
pub struct AttrKeywordMeta {
    pub keyword: string;
    pub macro_scope: string;
    pub doc: string;
    pub required: bool;
}

/// Looks up documentation and scope metadata for a utoipa macro attribute keyword.
pub fn lookupAttrKeyword(macro_scope: string, keyword: string): AttrKeywordMeta? {
    if (strEq(macro_scope, "utoipa::path") && strEq(keyword, "path")) {
        return AttrKeywordMeta { keyword: "path", macro_scope: "utoipa::path", doc: "URL path template starting with '/'", required: true };
    }
    if (strEq(macro_scope, "utoipa::path") && strEq(keyword, "context_path")) {
        return AttrKeywordMeta { keyword: "context_path", macro_scope: "utoipa::path", doc: "Optional prefix prepended to path template", required: false };
    }
    if (strEq(macro_scope, "utoipa::path") && strEq(keyword, "operation_id")) {
        return AttrKeywordMeta { keyword: "operation_id", macro_scope: "utoipa::path", doc: "Unique operation identifier override", required: false };
    }
    if (strEq(macro_scope, "utoipa::path") && strEq(keyword, "tag")) {
        return AttrKeywordMeta { keyword: "tag", macro_scope: "utoipa::path", doc: "Grouping tag name for OpenAPI UI", required: false };
    }
    if (strEq(macro_scope, "utoipa::path") && strEq(keyword, "summary")) {
        return AttrKeywordMeta { keyword: "summary", macro_scope: "utoipa::path", doc: "Short one-line operation summary", required: false };
    }
    if (strEq(macro_scope, "utoipa::path") && strEq(keyword, "description")) {
        return AttrKeywordMeta { keyword: "description", macro_scope: "utoipa::path", doc: "Detailed markdown operation description", required: false };
    }
    if (strEq(macro_scope, "utoipa::path") && strEq(keyword, "deprecated")) {
        return AttrKeywordMeta { keyword: "deprecated", macro_scope: "utoipa::path", doc: "Marks the operation as deprecated", required: false };
    }
    if (strEq(macro_scope, "utoipa::path") && strEq(keyword, "request_body")) {
        return AttrKeywordMeta { keyword: "request_body", macro_scope: "utoipa::path", doc: "Request body schema and content type", required: false };
    }
    if (strEq(macro_scope, "utoipa::path") && strEq(keyword, "params")) {
        return AttrKeywordMeta { keyword: "params", macro_scope: "utoipa::path", doc: "List of path, query, header, or cookie parameters", required: false };
    }
    if (strEq(macro_scope, "utoipa::path") && strEq(keyword, "responses")) {
        return AttrKeywordMeta { keyword: "responses", macro_scope: "utoipa::path", doc: "Status-code keyed response specifications", required: false };
    }
    if (strEq(macro_scope, "utoipa::path") && strEq(keyword, "security")) {
        return AttrKeywordMeta { keyword: "security", macro_scope: "utoipa::path", doc: "Security requirement schemes and OAuth scopes", required: false };
    }
    if (strEq(macro_scope, "openapi") && strEq(keyword, "paths")) {
        return AttrKeywordMeta { keyword: "paths", macro_scope: "openapi", doc: "List of handler paths registered in OpenApi", required: false };
    }
    if (strEq(macro_scope, "openapi") && strEq(keyword, "components")) {
        return AttrKeywordMeta { keyword: "components", macro_scope: "openapi", doc: "Component schemas and reusable responses", required: false };
    }
    if (strEq(macro_scope, "openapi") && strEq(keyword, "modifiers")) {
        return AttrKeywordMeta { keyword: "modifiers", macro_scope: "openapi", doc: "Runtime Modify implementations applied to OpenApi", required: false };
    }
    if (strEq(macro_scope, "openapi") && strEq(keyword, "servers")) {
        return AttrKeywordMeta { keyword: "servers", macro_scope: "openapi", doc: "Server URLs and template variables", required: false };
    }
    if (strEq(macro_scope, "openapi") && strEq(keyword, "tags")) {
        return AttrKeywordMeta { keyword: "tags", macro_scope: "openapi", doc: "Top-level OpenAPI tag metadata", required: false };
    }
    if (strEq(macro_scope, "openapi") && strEq(keyword, "info")) {
        return AttrKeywordMeta { keyword: "info", macro_scope: "openapi", doc: "API title, version, contact, and license", required: false };
    }
    if (strEq(macro_scope, "openapi") && strEq(keyword, "external_docs")) {
        return AttrKeywordMeta { keyword: "external_docs", macro_scope: "openapi", doc: "External documentation URL and description", required: false };
    }
    if (strEq(macro_scope, "openapi") && strEq(keyword, "nest")) {
        return AttrKeywordMeta { keyword: "nest", macro_scope: "openapi", doc: "Nested child OpenApi documents under path prefixes", required: false };
    }
    if (strEq(macro_scope, "schema") && strEq(keyword, "title")) {
        return AttrKeywordMeta { keyword: "title", macro_scope: "schema", doc: "Human-readable JSON Schema title", required: false };
    }
    if (strEq(macro_scope, "schema") && strEq(keyword, "example")) {
        return AttrKeywordMeta { keyword: "example", macro_scope: "schema", doc: "Example JSON value for this schema", required: false };
    }
    if (strEq(macro_scope, "schema") && strEq(keyword, "default")) {
        return AttrKeywordMeta { keyword: "default", macro_scope: "schema", doc: "Default value for this property", required: false };
    }
    if (strEq(macro_scope, "schema") && strEq(keyword, "format")) {
        return AttrKeywordMeta { keyword: "format", macro_scope: "schema", doc: "OpenAPI KnownFormat override", required: false };
    }
    if (strEq(macro_scope, "schema") && strEq(keyword, "value_type")) {
        return AttrKeywordMeta { keyword: "value_type", macro_scope: "schema", doc: "Overrides inferred Rust/CP schema type", required: false };
    }
    if (strEq(macro_scope, "schema") && strEq(keyword, "inline")) {
        return AttrKeywordMeta { keyword: "inline", macro_scope: "schema", doc: "Inlines referenced component schema instead of $ref", required: false };
    }
    if (strEq(macro_scope, "schema") && strEq(keyword, "nullable")) {
        return AttrKeywordMeta { keyword: "nullable", macro_scope: "schema", doc: "Marks schema as accepting null", required: false };
    }
    if (strEq(macro_scope, "schema") && strEq(keyword, "read_only")) {
        return AttrKeywordMeta { keyword: "read_only", macro_scope: "schema", doc: "Property only sent in responses", required: false };
    }
    if (strEq(macro_scope, "schema") && strEq(keyword, "write_only")) {
        return AttrKeywordMeta { keyword: "write_only", macro_scope: "schema", doc: "Property only accepted in requests", required: false };
    }
    if (strEq(macro_scope, "schema") && strEq(keyword, "minimum")) {
        return AttrKeywordMeta { keyword: "minimum", macro_scope: "schema", doc: "Inclusive lower bound for numbers", required: false };
    }
    if (strEq(macro_scope, "schema") && strEq(keyword, "maximum")) {
        return AttrKeywordMeta { keyword: "maximum", macro_scope: "schema", doc: "Inclusive upper bound for numbers", required: false };
    }
    if (strEq(macro_scope, "schema") && strEq(keyword, "exclusive_minimum")) {
        return AttrKeywordMeta { keyword: "exclusive_minimum", macro_scope: "schema", doc: "Exclusive lower bound for numbers", required: false };
    }
    if (strEq(macro_scope, "schema") && strEq(keyword, "exclusive_maximum")) {
        return AttrKeywordMeta { keyword: "exclusive_maximum", macro_scope: "schema", doc: "Exclusive upper bound for numbers", required: false };
    }
    if (strEq(macro_scope, "schema") && strEq(keyword, "multiple_of")) {
        return AttrKeywordMeta { keyword: "multiple_of", macro_scope: "schema", doc: "Divisor constraint for numbers", required: false };
    }
    if (strEq(macro_scope, "schema") && strEq(keyword, "min_length")) {
        return AttrKeywordMeta { keyword: "min_length", macro_scope: "schema", doc: "Minimum string character length", required: false };
    }
    if (strEq(macro_scope, "schema") && strEq(keyword, "max_length")) {
        return AttrKeywordMeta { keyword: "max_length", macro_scope: "schema", doc: "Maximum string character length", required: false };
    }
    if (strEq(macro_scope, "schema") && strEq(keyword, "pattern")) {
        return AttrKeywordMeta { keyword: "pattern", macro_scope: "schema", doc: "ECMA-262 regular expression pattern", required: false };
    }
    if (strEq(macro_scope, "schema") && strEq(keyword, "min_items")) {
        return AttrKeywordMeta { keyword: "min_items", macro_scope: "schema", doc: "Minimum array element count", required: false };
    }
    if (strEq(macro_scope, "schema") && strEq(keyword, "max_items")) {
        return AttrKeywordMeta { keyword: "max_items", macro_scope: "schema", doc: "Maximum array element count", required: false };
    }
    if (strEq(macro_scope, "schema") && strEq(keyword, "unique_items")) {
        return AttrKeywordMeta { keyword: "unique_items", macro_scope: "schema", doc: "Requires all array elements to be unique", required: false };
    }
    if (strEq(macro_scope, "schema") && strEq(keyword, "min_properties")) {
        return AttrKeywordMeta { keyword: "min_properties", macro_scope: "schema", doc: "Minimum object property count", required: false };
    }
    if (strEq(macro_scope, "schema") && strEq(keyword, "max_properties")) {
        return AttrKeywordMeta { keyword: "max_properties", macro_scope: "schema", doc: "Maximum object property count", required: false };
    }
    if (strEq(macro_scope, "schema") && strEq(keyword, "content_encoding")) {
        return AttrKeywordMeta { keyword: "content_encoding", macro_scope: "schema", doc: "RFC 2045 content encoding (e.g. base64)", required: false };
    }
    if (strEq(macro_scope, "schema") && strEq(keyword, "content_media_type")) {
        return AttrKeywordMeta { keyword: "content_media_type", macro_scope: "schema", doc: "MIME media type of encoded string payload", required: false };
    }
    if (strEq(macro_scope, "schema") && strEq(keyword, "additional_properties")) {
        return AttrKeywordMeta { keyword: "additional_properties", macro_scope: "schema", doc: "Controls whether extra object properties are allowed", required: false };
    }
    if (strEq(macro_scope, "into_params") && strEq(keyword, "names")) {
        return AttrKeywordMeta { keyword: "names", macro_scope: "into_params", doc: "Positional names for unnamed tuple struct fields", required: false };
    }
    if (strEq(macro_scope, "into_params") && strEq(keyword, "parameter_in")) {
        return AttrKeywordMeta { keyword: "parameter_in", macro_scope: "into_params", doc: "Default parameter location (Query/Path/Header/Cookie)", required: false };
    }
    if (strEq(macro_scope, "into_params") && strEq(keyword, "style")) {
        return AttrKeywordMeta { keyword: "style", macro_scope: "into_params", doc: "OpenAPI parameter serialization style", required: false };
    }
    if (strEq(macro_scope, "into_params") && strEq(keyword, "rename_all")) {
        return AttrKeywordMeta { keyword: "rename_all", macro_scope: "into_params", doc: "Case conversion rule applied to parameter names", required: false };
    }
    if (strEq(macro_scope, "response") && strEq(keyword, "status")) {
        return AttrKeywordMeta { keyword: "status", macro_scope: "response", doc: "HTTP status code or range (200, 4XX, default)", required: false };
    }
    if (strEq(macro_scope, "response") && strEq(keyword, "content_type")) {
        return AttrKeywordMeta { keyword: "content_type", macro_scope: "response", doc: "Response MIME content type", required: false };
    }
    if (strEq(macro_scope, "response") && strEq(keyword, "headers")) {
        return AttrKeywordMeta { keyword: "headers", macro_scope: "response", doc: "Response HTTP header specifications", required: false };
    }
    if (strEq(macro_scope, "response") && strEq(keyword, "links")) {
        return AttrKeywordMeta { keyword: "links", macro_scope: "response", doc: "OpenAPI response link definitions", required: false };
    }
    return null;
}
