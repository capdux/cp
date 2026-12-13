// packages/utoipa-gen/src/ext_frameworks.cp — Web framework route extractors (Axum, Actix-Web, Rocket) & auto_types
// Ported 1:1 from crates.io/utoipa-gen@6.0.1 (src/ext.rs, src/ext/{axum,actix,rocket,auto_types}.rs)

import { Vec } from "cap:collections";
import { TextBuf, trimAscii, strEq, strStartsWith } from "./text_buf.cp";
import { ParameterIn } from "./into_params.cp";
import { HttpMethod, parseHttpMethod } from "./path_operation.cp";
import { ParsedTypeTree } from "./schema_type.cp";

/// Web framework flavor supported by utoipa's `ext` feature flags.
pub enum FrameworkKind {
    Generic,
    Axum,
    ActixWeb,
    Rocket,
}

/// Classification of an extracted handler argument.
pub enum ExtractorArgKind {
    PathParam,
    QueryParam,
    HeaderParam,
    CookieParam,
    JsonBody,
    FormBody,
    MultipartBody,
    BytesBody,
    TextBody,
    IgnoredState,
}

/// Single handler argument extracted from a framework route signature.
pub struct ExtractedArg {
    pub name: string;
    pub inner_type: string;
    pub kind: ExtractorArgKind;
    pub required: bool;

    pub static fn new(name: string, inner_type: string, kind: ExtractorArgKind, required: bool): ExtractedArg {
        return ExtractedArg {
            name: name,
            inner_type: inner_type,
            kind: kind,
            required: required,
        };
    }

    pub fn toParameterIn(): ParameterIn? {
        match (_.kind) {
            ExtractorArgKind.PathParam => return ParameterIn.Path,
            ExtractorArgKind.QueryParam => return ParameterIn.Query,
            ExtractorArgKind.HeaderParam => return ParameterIn.Header,
            ExtractorArgKind.CookieParam => return ParameterIn.Cookie,
            ExtractorArgKind.JsonBody => return null,
            ExtractorArgKind.FormBody => return null,
            ExtractorArgKind.MultipartBody => return null,
            ExtractorArgKind.BytesBody => return null,
            ExtractorArgKind.TextBody => return null,
            ExtractorArgKind.IgnoredState => return null,
        }
    }
}

/// Normalizes Axum path syntax (`"/users/:id/posts/:post_id"`) into OpenAPI `{param}` syntax
/// (`"/users/{id}/posts/{post_id}"`).
pub fn normalizeAxumPath(axum_path: string, out: *TextBuf) {
    out.clear();
    let i: usize = 0;
    while (i < axum_path.len) {
        if (axum_path[i] == 58) {
            // ':' param
            let start = i + 1;
            let end = start;
            while (end < axum_path.len && axum_path[end] != 47) {
                end += 1;
            }
            out.pushByte(123); // '{'
            out.pushStr(axum_path[start..end]);
            out.pushByte(125); // '}'
            i = end;
        } else if (axum_path[i] == 42) {
            // '*wildcard'
            let start = i + 1;
            let end = start;
            while (end < axum_path.len && axum_path[end] != 47) {
                end += 1;
            }
            out.pushByte(123);
            out.pushStr(axum_path[start..end]);
            out.pushByte(125);
            i = end;
        } else {
            out.pushByte(axum_path[i]);
            i += 1;
        }
    }
}

/// Normalizes Rocket route syntax (`"/users/<id>?<page>&<limit>"`) into OpenAPI path template
/// (`"/users/{id}"`) and collects query parameter names into `query_params_out`.
pub fn normalizeRocketPath(rocket_path: string, path_out: *TextBuf, query_params_out: *Vec<string>) {
    path_out.clear();
    let q_pos: usize = rocket_path.len;
    let i: usize = 0;
    while (i < rocket_path.len) {
        if (rocket_path[i] == 63) {
            q_pos = i;
            break;
        }
        i += 1;
    }

    // Path segment: convert `<name>` or `<name..>` to `{name}`
    i = 0;
    while (i < q_pos) {
        if (rocket_path[i] == 60) {
            let start = i + 1;
            let end = start;
            while (end < q_pos && rocket_path[end] != 62) {
                end += 1;
            }
            let raw_name = rocket_path[start..end];
            if (raw_name.len >= 2 && raw_name[raw_name.len - 1] == 46 && raw_name[raw_name.len - 2] == 46) {
                raw_name = raw_name[0..raw_name.len - 2];
            }
            path_out.pushByte(123);
            path_out.pushStr(raw_name);
            path_out.pushByte(125);
            if (end < q_pos) { i = end + 1; } else { i = end; }
        } else {
            path_out.pushByte(rocket_path[i]);
            i += 1;
        }
    }

    // Query segment: extract `<name>` params
    if (q_pos + 1 < rocket_path.len) {
        let j = q_pos + 1;
        while (j < rocket_path.len) {
            if (rocket_path[j] == 60) {
                let start = j + 1;
                let end = start;
                while (end < rocket_path.len && rocket_path[end] != 62) {
                    end += 1;
                }
                if (end > start) {
                    query_params_out.push(rocket_path[start..end]);
                }
                if (end < rocket_path.len) { j = end + 1; } else { j = end; }
            } else {
                j += 1;
            }
        }
    }
}

/// Classifies a framework handler parameter type (e.g. `axum::extract::Path<u64>`, `web::Json<User>`,
/// `Query<Filter>`, `State<AppState>`) into an `ExtractedArg`.
pub fn classifyHandlerArg(framework: FrameworkKind, arg_name: string, raw_type: string): ExtractedArg {
    * = framework;
    let tree = ParsedTypeTree.parse(raw_type);
    let base = tree.base_name;
    let inner = tree.inner_type;
    if (inner.len == 0) {
        inner = raw_type;
    }

    if (strEq(base, "Path")) {
        return ExtractedArg.new(arg_name, inner, ExtractorArgKind.PathParam, true);
    }
    if (strEq(base, "Query")) {
        return ExtractedArg.new(arg_name, inner, ExtractorArgKind.QueryParam, false);
    }
    if (strEq(base, "Json")) {
        return ExtractedArg.new(arg_name, inner, ExtractorArgKind.JsonBody, true);
    }
    if (strEq(base, "Form")) {
        return ExtractedArg.new(arg_name, inner, ExtractorArgKind.FormBody, true);
    }
    if (strEq(base, "Multipart")) {
        return ExtractedArg.new(arg_name, inner, ExtractorArgKind.MultipartBody, true);
    }
    if (strEq(base, "Bytes")) {
        return ExtractedArg.new(arg_name, "Vec<u8>", ExtractorArgKind.BytesBody, true);
    }
    if (strEq(base, "State") || strEq(base, "Data") || strEq(base, "Extension") || strEq(base, "HttpRequest")) {
        return ExtractedArg.new(arg_name, inner, ExtractorArgKind.IgnoredState, false);
    }
    return ExtractedArg.new(arg_name, raw_type, ExtractorArgKind.PathParam, true);
}

/// Checks if an Actix-Web attribute macro name is a valid HTTP route macro (`#[get]`, `#[post]`, ...).
pub fn isValidActixRouteAttr(attr_name: string): bool {
    return parseHttpMethod(attr_name) != null;
}

/// Checks if a Rocket attribute macro name is a valid HTTP route macro.
pub fn isValidRocketRouteAttr(attr_name: string): bool {
    return parseHttpMethod(attr_name) != null;
}

/// Extracts the inner response type from a handler return type like `Result<Json<User>, ApiError>`
/// (matching `src/ext/auto_types.rs::parse_fn_operation_responses`).
pub fn extractAutoResponseType(return_type: string): string {
    let t1 = ParsedTypeTree.parse(return_type);
    let ok_ty = return_type;
    if (strEq(t1.base_name, "Result") && t1.inner_type.len > 0) {
        ok_ty = t1.inner_type;
    }
    let t2 = ParsedTypeTree.parse(ok_ty);
    if (strEq(t2.base_name, "Json") && t2.inner_type.len > 0) {
        return t2.inner_type;
    }
    return ok_ty;
}
