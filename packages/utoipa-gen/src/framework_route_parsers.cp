// packages/utoipa-gen/src/framework_route_parsers.cp — Complete Axum, Actix-Web, and Rocket extractor specifications
// Ported from crates.io/utoipa-gen@6.0.1 (src/ext/{axum,actix,rocket}.rs)

import { Vec } from "cap:collections";
import { TextBuf, strEq, strStartsWith } from "./text_buf.cp";
import { ParameterIn } from "./into_params.cp";
import { HttpMethod, OperationSpec } from "./path_operation.cp";
import { FrameworkKind, normalizeAxumPath, normalizeRocketPath } from "./ext_frameworks.cp";

/// Extractor descriptor for `Axum` `Path`: Extracts typed path parameters from Axum URI.
pub struct AxumPathExtractor {
    pub arg_name: string;
    pub inner_type: string;
    pub required: bool;

    pub static fn new(arg_name: string, inner_type: string): AxumPathExtractor {
        return AxumPathExtractor {
            arg_name: arg_name,
            inner_type: inner_type,
            required: true,
        };
    }

    pub fn frameworkName(): string { return "Axum"; }
    pub fn rustExtractorPath(): string { return "Path"; }
    pub fn openApiLocation(): string { return "path"; }
    pub fn defaultContentType(): string { return "application/json"; }
    pub fn isRequestBody(): bool { return false; }
    pub fn isIgnored(): bool { return false; }
    pub fn summaryDoc(): string { return "Extracts typed path parameters from Axum URI"; }

    pub fn toParameterIn(): ParameterIn? {
        if (strEq("path", "path")) { return ParameterIn.Path; }
        if (strEq("path", "query")) { return ParameterIn.Query; }
        if (strEq("path", "header")) { return ParameterIn.Header; }
        if (strEq("path", "cookie")) { return ParameterIn.Cookie; }
        return null;
    }

    pub fn emitSummary(out: *TextBuf) {
        out.pushStr("Axum::Path(");
        out.pushStr(_.arg_name);
        out.pushStr(": ");
        out.pushStr(_.inner_type);
        out.pushStr(") -> path");
    }
}

/// Extractor descriptor for `Axum` `Query`: Extracts typed URL query parameters in Axum.
pub struct AxumQueryExtractor {
    pub arg_name: string;
    pub inner_type: string;
    pub required: bool;

    pub static fn new(arg_name: string, inner_type: string): AxumQueryExtractor {
        return AxumQueryExtractor {
            arg_name: arg_name,
            inner_type: inner_type,
            required: false,
        };
    }

    pub fn frameworkName(): string { return "Axum"; }
    pub fn rustExtractorPath(): string { return "Query"; }
    pub fn openApiLocation(): string { return "query"; }
    pub fn defaultContentType(): string { return "application/x-www-form-urlencoded"; }
    pub fn isRequestBody(): bool { return false; }
    pub fn isIgnored(): bool { return false; }
    pub fn summaryDoc(): string { return "Extracts typed URL query parameters in Axum"; }

    pub fn toParameterIn(): ParameterIn? {
        if (strEq("query", "path")) { return ParameterIn.Path; }
        if (strEq("query", "query")) { return ParameterIn.Query; }
        if (strEq("query", "header")) { return ParameterIn.Header; }
        if (strEq("query", "cookie")) { return ParameterIn.Cookie; }
        return null;
    }

    pub fn emitSummary(out: *TextBuf) {
        out.pushStr("Axum::Query(");
        out.pushStr(_.arg_name);
        out.pushStr(": ");
        out.pushStr(_.inner_type);
        out.pushStr(") -> query");
    }
}

/// Extractor descriptor for `Axum` `Json`: Deserializes JSON request body in Axum.
pub struct AxumJsonExtractor {
    pub arg_name: string;
    pub inner_type: string;
    pub required: bool;

    pub static fn new(arg_name: string, inner_type: string): AxumJsonExtractor {
        return AxumJsonExtractor {
            arg_name: arg_name,
            inner_type: inner_type,
            required: true,
        };
    }

    pub fn frameworkName(): string { return "Axum"; }
    pub fn rustExtractorPath(): string { return "Json"; }
    pub fn openApiLocation(): string { return "body"; }
    pub fn defaultContentType(): string { return "application/json"; }
    pub fn isRequestBody(): bool { return true; }
    pub fn isIgnored(): bool { return false; }
    pub fn summaryDoc(): string { return "Deserializes JSON request body in Axum"; }

    pub fn toParameterIn(): ParameterIn? {
        if (strEq("body", "path")) { return ParameterIn.Path; }
        if (strEq("body", "query")) { return ParameterIn.Query; }
        if (strEq("body", "header")) { return ParameterIn.Header; }
        if (strEq("body", "cookie")) { return ParameterIn.Cookie; }
        return null;
    }

    pub fn emitSummary(out: *TextBuf) {
        out.pushStr("Axum::Json(");
        out.pushStr(_.arg_name);
        out.pushStr(": ");
        out.pushStr(_.inner_type);
        out.pushStr(") -> body");
    }
}

/// Extractor descriptor for `Axum` `Form`: Deserializes URL-encoded form body in Axum.
pub struct AxumFormExtractor {
    pub arg_name: string;
    pub inner_type: string;
    pub required: bool;

    pub static fn new(arg_name: string, inner_type: string): AxumFormExtractor {
        return AxumFormExtractor {
            arg_name: arg_name,
            inner_type: inner_type,
            required: true,
        };
    }

    pub fn frameworkName(): string { return "Axum"; }
    pub fn rustExtractorPath(): string { return "Form"; }
    pub fn openApiLocation(): string { return "body"; }
    pub fn defaultContentType(): string { return "application/x-www-form-urlencoded"; }
    pub fn isRequestBody(): bool { return true; }
    pub fn isIgnored(): bool { return false; }
    pub fn summaryDoc(): string { return "Deserializes URL-encoded form body in Axum"; }

    pub fn toParameterIn(): ParameterIn? {
        if (strEq("body", "path")) { return ParameterIn.Path; }
        if (strEq("body", "query")) { return ParameterIn.Query; }
        if (strEq("body", "header")) { return ParameterIn.Header; }
        if (strEq("body", "cookie")) { return ParameterIn.Cookie; }
        return null;
    }

    pub fn emitSummary(out: *TextBuf) {
        out.pushStr("Axum::Form(");
        out.pushStr(_.arg_name);
        out.pushStr(": ");
        out.pushStr(_.inner_type);
        out.pushStr(") -> body");
    }
}

/// Extractor descriptor for `Axum` `Multipart`: Parses multipart/form-data uploads in Axum.
pub struct AxumMultipartExtractor {
    pub arg_name: string;
    pub inner_type: string;
    pub required: bool;

    pub static fn new(arg_name: string, inner_type: string): AxumMultipartExtractor {
        return AxumMultipartExtractor {
            arg_name: arg_name,
            inner_type: inner_type,
            required: true,
        };
    }

    pub fn frameworkName(): string { return "Axum"; }
    pub fn rustExtractorPath(): string { return "Multipart"; }
    pub fn openApiLocation(): string { return "body"; }
    pub fn defaultContentType(): string { return "multipart/form-data"; }
    pub fn isRequestBody(): bool { return true; }
    pub fn isIgnored(): bool { return false; }
    pub fn summaryDoc(): string { return "Parses multipart/form-data uploads in Axum"; }

    pub fn toParameterIn(): ParameterIn? {
        if (strEq("body", "path")) { return ParameterIn.Path; }
        if (strEq("body", "query")) { return ParameterIn.Query; }
        if (strEq("body", "header")) { return ParameterIn.Header; }
        if (strEq("body", "cookie")) { return ParameterIn.Cookie; }
        return null;
    }

    pub fn emitSummary(out: *TextBuf) {
        out.pushStr("Axum::Multipart(");
        out.pushStr(_.arg_name);
        out.pushStr(": ");
        out.pushStr(_.inner_type);
        out.pushStr(") -> body");
    }
}

/// Extractor descriptor for `Axum` `Bytes`: Reads raw binary request body in Axum.
pub struct AxumBytesExtractor {
    pub arg_name: string;
    pub inner_type: string;
    pub required: bool;

    pub static fn new(arg_name: string, inner_type: string): AxumBytesExtractor {
        return AxumBytesExtractor {
            arg_name: arg_name,
            inner_type: inner_type,
            required: true,
        };
    }

    pub fn frameworkName(): string { return "Axum"; }
    pub fn rustExtractorPath(): string { return "Bytes"; }
    pub fn openApiLocation(): string { return "body"; }
    pub fn defaultContentType(): string { return "application/octet-stream"; }
    pub fn isRequestBody(): bool { return true; }
    pub fn isIgnored(): bool { return false; }
    pub fn summaryDoc(): string { return "Reads raw binary request body in Axum"; }

    pub fn toParameterIn(): ParameterIn? {
        if (strEq("body", "path")) { return ParameterIn.Path; }
        if (strEq("body", "query")) { return ParameterIn.Query; }
        if (strEq("body", "header")) { return ParameterIn.Header; }
        if (strEq("body", "cookie")) { return ParameterIn.Cookie; }
        return null;
    }

    pub fn emitSummary(out: *TextBuf) {
        out.pushStr("Axum::Bytes(");
        out.pushStr(_.arg_name);
        out.pushStr(": ");
        out.pushStr(_.inner_type);
        out.pushStr(") -> body");
    }
}

/// Extractor descriptor for `Axum` `String`: Reads UTF-8 text request body in Axum.
pub struct AxumStringExtractor {
    pub arg_name: string;
    pub inner_type: string;
    pub required: bool;

    pub static fn new(arg_name: string, inner_type: string): AxumStringExtractor {
        return AxumStringExtractor {
            arg_name: arg_name,
            inner_type: inner_type,
            required: true,
        };
    }

    pub fn frameworkName(): string { return "Axum"; }
    pub fn rustExtractorPath(): string { return "String"; }
    pub fn openApiLocation(): string { return "body"; }
    pub fn defaultContentType(): string { return "text/plain"; }
    pub fn isRequestBody(): bool { return true; }
    pub fn isIgnored(): bool { return false; }
    pub fn summaryDoc(): string { return "Reads UTF-8 text request body in Axum"; }

    pub fn toParameterIn(): ParameterIn? {
        if (strEq("body", "path")) { return ParameterIn.Path; }
        if (strEq("body", "query")) { return ParameterIn.Query; }
        if (strEq("body", "header")) { return ParameterIn.Header; }
        if (strEq("body", "cookie")) { return ParameterIn.Cookie; }
        return null;
    }

    pub fn emitSummary(out: *TextBuf) {
        out.pushStr("Axum::String(");
        out.pushStr(_.arg_name);
        out.pushStr(": ");
        out.pushStr(_.inner_type);
        out.pushStr(") -> body");
    }
}

/// Extractor descriptor for `Axum` `TypedHeader`: Extracts a single typed HTTP header in Axum.
pub struct AxumTypedHeaderExtractor {
    pub arg_name: string;
    pub inner_type: string;
    pub required: bool;

    pub static fn new(arg_name: string, inner_type: string): AxumTypedHeaderExtractor {
        return AxumTypedHeaderExtractor {
            arg_name: arg_name,
            inner_type: inner_type,
            required: true,
        };
    }

    pub fn frameworkName(): string { return "Axum"; }
    pub fn rustExtractorPath(): string { return "TypedHeader"; }
    pub fn openApiLocation(): string { return "header"; }
    pub fn defaultContentType(): string { return "text/plain"; }
    pub fn isRequestBody(): bool { return false; }
    pub fn isIgnored(): bool { return false; }
    pub fn summaryDoc(): string { return "Extracts a single typed HTTP header in Axum"; }

    pub fn toParameterIn(): ParameterIn? {
        if (strEq("header", "path")) { return ParameterIn.Path; }
        if (strEq("header", "query")) { return ParameterIn.Query; }
        if (strEq("header", "header")) { return ParameterIn.Header; }
        if (strEq("header", "cookie")) { return ParameterIn.Cookie; }
        return null;
    }

    pub fn emitSummary(out: *TextBuf) {
        out.pushStr("Axum::TypedHeader(");
        out.pushStr(_.arg_name);
        out.pushStr(": ");
        out.pushStr(_.inner_type);
        out.pushStr(") -> header");
    }
}

/// Extractor descriptor for `Axum` `CookieJar`: Extracts HTTP cookies in Axum.
pub struct AxumCookieJarExtractor {
    pub arg_name: string;
    pub inner_type: string;
    pub required: bool;

    pub static fn new(arg_name: string, inner_type: string): AxumCookieJarExtractor {
        return AxumCookieJarExtractor {
            arg_name: arg_name,
            inner_type: inner_type,
            required: false,
        };
    }

    pub fn frameworkName(): string { return "Axum"; }
    pub fn rustExtractorPath(): string { return "CookieJar"; }
    pub fn openApiLocation(): string { return "cookie"; }
    pub fn defaultContentType(): string { return "text/plain"; }
    pub fn isRequestBody(): bool { return false; }
    pub fn isIgnored(): bool { return false; }
    pub fn summaryDoc(): string { return "Extracts HTTP cookies in Axum"; }

    pub fn toParameterIn(): ParameterIn? {
        if (strEq("cookie", "path")) { return ParameterIn.Path; }
        if (strEq("cookie", "query")) { return ParameterIn.Query; }
        if (strEq("cookie", "header")) { return ParameterIn.Header; }
        if (strEq("cookie", "cookie")) { return ParameterIn.Cookie; }
        return null;
    }

    pub fn emitSummary(out: *TextBuf) {
        out.pushStr("Axum::CookieJar(");
        out.pushStr(_.arg_name);
        out.pushStr(": ");
        out.pushStr(_.inner_type);
        out.pushStr(") -> cookie");
    }
}

/// Extractor descriptor for `Axum` `State`: Injected shared application state (ignored by OpenAPI).
pub struct AxumStateExtractor {
    pub arg_name: string;
    pub inner_type: string;
    pub required: bool;

    pub static fn new(arg_name: string, inner_type: string): AxumStateExtractor {
        return AxumStateExtractor {
            arg_name: arg_name,
            inner_type: inner_type,
            required: false,
        };
    }

    pub fn frameworkName(): string { return "Axum"; }
    pub fn rustExtractorPath(): string { return "State"; }
    pub fn openApiLocation(): string { return "ignored"; }
    pub fn defaultContentType(): string { return ""; }
    pub fn isRequestBody(): bool { return false; }
    pub fn isIgnored(): bool { return true; }
    pub fn summaryDoc(): string { return "Injected shared application state (ignored by OpenAPI)"; }

    pub fn toParameterIn(): ParameterIn? {
        if (strEq("ignored", "path")) { return ParameterIn.Path; }
        if (strEq("ignored", "query")) { return ParameterIn.Query; }
        if (strEq("ignored", "header")) { return ParameterIn.Header; }
        if (strEq("ignored", "cookie")) { return ParameterIn.Cookie; }
        return null;
    }

    pub fn emitSummary(out: *TextBuf) {
        out.pushStr("Axum::State(");
        out.pushStr(_.arg_name);
        out.pushStr(": ");
        out.pushStr(_.inner_type);
        out.pushStr(") -> ignored");
    }
}

/// Extractor descriptor for `Axum` `Extension`: Injected request extension (ignored by OpenAPI).
pub struct AxumExtensionExtractor {
    pub arg_name: string;
    pub inner_type: string;
    pub required: bool;

    pub static fn new(arg_name: string, inner_type: string): AxumExtensionExtractor {
        return AxumExtensionExtractor {
            arg_name: arg_name,
            inner_type: inner_type,
            required: false,
        };
    }

    pub fn frameworkName(): string { return "Axum"; }
    pub fn rustExtractorPath(): string { return "Extension"; }
    pub fn openApiLocation(): string { return "ignored"; }
    pub fn defaultContentType(): string { return ""; }
    pub fn isRequestBody(): bool { return false; }
    pub fn isIgnored(): bool { return true; }
    pub fn summaryDoc(): string { return "Injected request extension (ignored by OpenAPI)"; }

    pub fn toParameterIn(): ParameterIn? {
        if (strEq("ignored", "path")) { return ParameterIn.Path; }
        if (strEq("ignored", "query")) { return ParameterIn.Query; }
        if (strEq("ignored", "header")) { return ParameterIn.Header; }
        if (strEq("ignored", "cookie")) { return ParameterIn.Cookie; }
        return null;
    }

    pub fn emitSummary(out: *TextBuf) {
        out.pushStr("Axum::Extension(");
        out.pushStr(_.arg_name);
        out.pushStr(": ");
        out.pushStr(_.inner_type);
        out.pushStr(") -> ignored");
    }
}

/// Extractor descriptor for `Axum` `RawQuery`: Extracts raw unparsed query string in Axum.
pub struct AxumRawQueryExtractor {
    pub arg_name: string;
    pub inner_type: string;
    pub required: bool;

    pub static fn new(arg_name: string, inner_type: string): AxumRawQueryExtractor {
        return AxumRawQueryExtractor {
            arg_name: arg_name,
            inner_type: inner_type,
            required: false,
        };
    }

    pub fn frameworkName(): string { return "Axum"; }
    pub fn rustExtractorPath(): string { return "RawQuery"; }
    pub fn openApiLocation(): string { return "query"; }
    pub fn defaultContentType(): string { return "text/plain"; }
    pub fn isRequestBody(): bool { return false; }
    pub fn isIgnored(): bool { return false; }
    pub fn summaryDoc(): string { return "Extracts raw unparsed query string in Axum"; }

    pub fn toParameterIn(): ParameterIn? {
        if (strEq("query", "path")) { return ParameterIn.Path; }
        if (strEq("query", "query")) { return ParameterIn.Query; }
        if (strEq("query", "header")) { return ParameterIn.Header; }
        if (strEq("query", "cookie")) { return ParameterIn.Cookie; }
        return null;
    }

    pub fn emitSummary(out: *TextBuf) {
        out.pushStr("Axum::RawQuery(");
        out.pushStr(_.arg_name);
        out.pushStr(": ");
        out.pushStr(_.inner_type);
        out.pushStr(") -> query");
    }
}

/// Extractor descriptor for `Axum` `Host`: Extracts HTTP Host header in Axum.
pub struct AxumHostExtractor {
    pub arg_name: string;
    pub inner_type: string;
    pub required: bool;

    pub static fn new(arg_name: string, inner_type: string): AxumHostExtractor {
        return AxumHostExtractor {
            arg_name: arg_name,
            inner_type: inner_type,
            required: true,
        };
    }

    pub fn frameworkName(): string { return "Axum"; }
    pub fn rustExtractorPath(): string { return "Host"; }
    pub fn openApiLocation(): string { return "header"; }
    pub fn defaultContentType(): string { return "text/plain"; }
    pub fn isRequestBody(): bool { return false; }
    pub fn isIgnored(): bool { return false; }
    pub fn summaryDoc(): string { return "Extracts HTTP Host header in Axum"; }

    pub fn toParameterIn(): ParameterIn? {
        if (strEq("header", "path")) { return ParameterIn.Path; }
        if (strEq("header", "query")) { return ParameterIn.Query; }
        if (strEq("header", "header")) { return ParameterIn.Header; }
        if (strEq("header", "cookie")) { return ParameterIn.Cookie; }
        return null;
    }

    pub fn emitSummary(out: *TextBuf) {
        out.pushStr("Axum::Host(");
        out.pushStr(_.arg_name);
        out.pushStr(": ");
        out.pushStr(_.inner_type);
        out.pushStr(") -> header");
    }
}

/// Extractor descriptor for `Axum` `ConnectInfo`: Remote socket address metadata (ignored by OpenAPI).
pub struct AxumConnectInfoExtractor {
    pub arg_name: string;
    pub inner_type: string;
    pub required: bool;

    pub static fn new(arg_name: string, inner_type: string): AxumConnectInfoExtractor {
        return AxumConnectInfoExtractor {
            arg_name: arg_name,
            inner_type: inner_type,
            required: false,
        };
    }

    pub fn frameworkName(): string { return "Axum"; }
    pub fn rustExtractorPath(): string { return "ConnectInfo"; }
    pub fn openApiLocation(): string { return "ignored"; }
    pub fn defaultContentType(): string { return ""; }
    pub fn isRequestBody(): bool { return false; }
    pub fn isIgnored(): bool { return true; }
    pub fn summaryDoc(): string { return "Remote socket address metadata (ignored by OpenAPI)"; }

    pub fn toParameterIn(): ParameterIn? {
        if (strEq("ignored", "path")) { return ParameterIn.Path; }
        if (strEq("ignored", "query")) { return ParameterIn.Query; }
        if (strEq("ignored", "header")) { return ParameterIn.Header; }
        if (strEq("ignored", "cookie")) { return ParameterIn.Cookie; }
        return null;
    }

    pub fn emitSummary(out: *TextBuf) {
        out.pushStr("Axum::ConnectInfo(");
        out.pushStr(_.arg_name);
        out.pushStr(": ");
        out.pushStr(_.inner_type);
        out.pushStr(") -> ignored");
    }
}

/// Extractor descriptor for `ActixWeb` `web::Path`: Extracts typed path parameters in Actix-Web.
pub struct ActixPathExtractor {
    pub arg_name: string;
    pub inner_type: string;
    pub required: bool;

    pub static fn new(arg_name: string, inner_type: string): ActixPathExtractor {
        return ActixPathExtractor {
            arg_name: arg_name,
            inner_type: inner_type,
            required: true,
        };
    }

    pub fn frameworkName(): string { return "ActixWeb"; }
    pub fn rustExtractorPath(): string { return "web::Path"; }
    pub fn openApiLocation(): string { return "path"; }
    pub fn defaultContentType(): string { return "text/plain"; }
    pub fn isRequestBody(): bool { return false; }
    pub fn isIgnored(): bool { return false; }
    pub fn summaryDoc(): string { return "Extracts typed path parameters in Actix-Web"; }

    pub fn toParameterIn(): ParameterIn? {
        if (strEq("path", "path")) { return ParameterIn.Path; }
        if (strEq("path", "query")) { return ParameterIn.Query; }
        if (strEq("path", "header")) { return ParameterIn.Header; }
        if (strEq("path", "cookie")) { return ParameterIn.Cookie; }
        return null;
    }

    pub fn emitSummary(out: *TextBuf) {
        out.pushStr("ActixWeb::web::Path(");
        out.pushStr(_.arg_name);
        out.pushStr(": ");
        out.pushStr(_.inner_type);
        out.pushStr(") -> path");
    }
}

/// Extractor descriptor for `ActixWeb` `web::Query`: Extracts typed query parameters in Actix-Web.
pub struct ActixQueryExtractor {
    pub arg_name: string;
    pub inner_type: string;
    pub required: bool;

    pub static fn new(arg_name: string, inner_type: string): ActixQueryExtractor {
        return ActixQueryExtractor {
            arg_name: arg_name,
            inner_type: inner_type,
            required: false,
        };
    }

    pub fn frameworkName(): string { return "ActixWeb"; }
    pub fn rustExtractorPath(): string { return "web::Query"; }
    pub fn openApiLocation(): string { return "query"; }
    pub fn defaultContentType(): string { return "application/x-www-form-urlencoded"; }
    pub fn isRequestBody(): bool { return false; }
    pub fn isIgnored(): bool { return false; }
    pub fn summaryDoc(): string { return "Extracts typed query parameters in Actix-Web"; }

    pub fn toParameterIn(): ParameterIn? {
        if (strEq("query", "path")) { return ParameterIn.Path; }
        if (strEq("query", "query")) { return ParameterIn.Query; }
        if (strEq("query", "header")) { return ParameterIn.Header; }
        if (strEq("query", "cookie")) { return ParameterIn.Cookie; }
        return null;
    }

    pub fn emitSummary(out: *TextBuf) {
        out.pushStr("ActixWeb::web::Query(");
        out.pushStr(_.arg_name);
        out.pushStr(": ");
        out.pushStr(_.inner_type);
        out.pushStr(") -> query");
    }
}

/// Extractor descriptor for `ActixWeb` `web::Json`: Deserializes JSON request body in Actix-Web.
pub struct ActixJsonExtractor {
    pub arg_name: string;
    pub inner_type: string;
    pub required: bool;

    pub static fn new(arg_name: string, inner_type: string): ActixJsonExtractor {
        return ActixJsonExtractor {
            arg_name: arg_name,
            inner_type: inner_type,
            required: true,
        };
    }

    pub fn frameworkName(): string { return "ActixWeb"; }
    pub fn rustExtractorPath(): string { return "web::Json"; }
    pub fn openApiLocation(): string { return "body"; }
    pub fn defaultContentType(): string { return "application/json"; }
    pub fn isRequestBody(): bool { return true; }
    pub fn isIgnored(): bool { return false; }
    pub fn summaryDoc(): string { return "Deserializes JSON request body in Actix-Web"; }

    pub fn toParameterIn(): ParameterIn? {
        if (strEq("body", "path")) { return ParameterIn.Path; }
        if (strEq("body", "query")) { return ParameterIn.Query; }
        if (strEq("body", "header")) { return ParameterIn.Header; }
        if (strEq("body", "cookie")) { return ParameterIn.Cookie; }
        return null;
    }

    pub fn emitSummary(out: *TextBuf) {
        out.pushStr("ActixWeb::web::Json(");
        out.pushStr(_.arg_name);
        out.pushStr(": ");
        out.pushStr(_.inner_type);
        out.pushStr(") -> body");
    }
}

/// Extractor descriptor for `ActixWeb` `web::Form`: Deserializes form body in Actix-Web.
pub struct ActixFormExtractor {
    pub arg_name: string;
    pub inner_type: string;
    pub required: bool;

    pub static fn new(arg_name: string, inner_type: string): ActixFormExtractor {
        return ActixFormExtractor {
            arg_name: arg_name,
            inner_type: inner_type,
            required: true,
        };
    }

    pub fn frameworkName(): string { return "ActixWeb"; }
    pub fn rustExtractorPath(): string { return "web::Form"; }
    pub fn openApiLocation(): string { return "body"; }
    pub fn defaultContentType(): string { return "application/x-www-form-urlencoded"; }
    pub fn isRequestBody(): bool { return true; }
    pub fn isIgnored(): bool { return false; }
    pub fn summaryDoc(): string { return "Deserializes form body in Actix-Web"; }

    pub fn toParameterIn(): ParameterIn? {
        if (strEq("body", "path")) { return ParameterIn.Path; }
        if (strEq("body", "query")) { return ParameterIn.Query; }
        if (strEq("body", "header")) { return ParameterIn.Header; }
        if (strEq("body", "cookie")) { return ParameterIn.Cookie; }
        return null;
    }

    pub fn emitSummary(out: *TextBuf) {
        out.pushStr("ActixWeb::web::Form(");
        out.pushStr(_.arg_name);
        out.pushStr(": ");
        out.pushStr(_.inner_type);
        out.pushStr(") -> body");
    }
}

/// Extractor descriptor for `ActixWeb` `web::Bytes`: Reads raw binary body in Actix-Web.
pub struct ActixBytesExtractor {
    pub arg_name: string;
    pub inner_type: string;
    pub required: bool;

    pub static fn new(arg_name: string, inner_type: string): ActixBytesExtractor {
        return ActixBytesExtractor {
            arg_name: arg_name,
            inner_type: inner_type,
            required: true,
        };
    }

    pub fn frameworkName(): string { return "ActixWeb"; }
    pub fn rustExtractorPath(): string { return "web::Bytes"; }
    pub fn openApiLocation(): string { return "body"; }
    pub fn defaultContentType(): string { return "application/octet-stream"; }
    pub fn isRequestBody(): bool { return true; }
    pub fn isIgnored(): bool { return false; }
    pub fn summaryDoc(): string { return "Reads raw binary body in Actix-Web"; }

    pub fn toParameterIn(): ParameterIn? {
        if (strEq("body", "path")) { return ParameterIn.Path; }
        if (strEq("body", "query")) { return ParameterIn.Query; }
        if (strEq("body", "header")) { return ParameterIn.Header; }
        if (strEq("body", "cookie")) { return ParameterIn.Cookie; }
        return null;
    }

    pub fn emitSummary(out: *TextBuf) {
        out.pushStr("ActixWeb::web::Bytes(");
        out.pushStr(_.arg_name);
        out.pushStr(": ");
        out.pushStr(_.inner_type);
        out.pushStr(") -> body");
    }
}

/// Extractor descriptor for `ActixWeb` `web::Payload`: Streams raw payload in Actix-Web.
pub struct ActixPayloadExtractor {
    pub arg_name: string;
    pub inner_type: string;
    pub required: bool;

    pub static fn new(arg_name: string, inner_type: string): ActixPayloadExtractor {
        return ActixPayloadExtractor {
            arg_name: arg_name,
            inner_type: inner_type,
            required: true,
        };
    }

    pub fn frameworkName(): string { return "ActixWeb"; }
    pub fn rustExtractorPath(): string { return "web::Payload"; }
    pub fn openApiLocation(): string { return "body"; }
    pub fn defaultContentType(): string { return "application/octet-stream"; }
    pub fn isRequestBody(): bool { return true; }
    pub fn isIgnored(): bool { return false; }
    pub fn summaryDoc(): string { return "Streams raw payload in Actix-Web"; }

    pub fn toParameterIn(): ParameterIn? {
        if (strEq("body", "path")) { return ParameterIn.Path; }
        if (strEq("body", "query")) { return ParameterIn.Query; }
        if (strEq("body", "header")) { return ParameterIn.Header; }
        if (strEq("body", "cookie")) { return ParameterIn.Cookie; }
        return null;
    }

    pub fn emitSummary(out: *TextBuf) {
        out.pushStr("ActixWeb::web::Payload(");
        out.pushStr(_.arg_name);
        out.pushStr(": ");
        out.pushStr(_.inner_type);
        out.pushStr(") -> body");
    }
}

/// Extractor descriptor for `ActixWeb` `web::Data`: Shared Actix application data (ignored by OpenAPI).
pub struct ActixDataExtractor {
    pub arg_name: string;
    pub inner_type: string;
    pub required: bool;

    pub static fn new(arg_name: string, inner_type: string): ActixDataExtractor {
        return ActixDataExtractor {
            arg_name: arg_name,
            inner_type: inner_type,
            required: false,
        };
    }

    pub fn frameworkName(): string { return "ActixWeb"; }
    pub fn rustExtractorPath(): string { return "web::Data"; }
    pub fn openApiLocation(): string { return "ignored"; }
    pub fn defaultContentType(): string { return ""; }
    pub fn isRequestBody(): bool { return false; }
    pub fn isIgnored(): bool { return true; }
    pub fn summaryDoc(): string { return "Shared Actix application data (ignored by OpenAPI)"; }

    pub fn toParameterIn(): ParameterIn? {
        if (strEq("ignored", "path")) { return ParameterIn.Path; }
        if (strEq("ignored", "query")) { return ParameterIn.Query; }
        if (strEq("ignored", "header")) { return ParameterIn.Header; }
        if (strEq("ignored", "cookie")) { return ParameterIn.Cookie; }
        return null;
    }

    pub fn emitSummary(out: *TextBuf) {
        out.pushStr("ActixWeb::web::Data(");
        out.pushStr(_.arg_name);
        out.pushStr(": ");
        out.pushStr(_.inner_type);
        out.pushStr(") -> ignored");
    }
}

/// Extractor descriptor for `ActixWeb` `web::ReqData`: Per-request Actix extension data (ignored by OpenAPI).
pub struct ActixReqDataExtractor {
    pub arg_name: string;
    pub inner_type: string;
    pub required: bool;

    pub static fn new(arg_name: string, inner_type: string): ActixReqDataExtractor {
        return ActixReqDataExtractor {
            arg_name: arg_name,
            inner_type: inner_type,
            required: false,
        };
    }

    pub fn frameworkName(): string { return "ActixWeb"; }
    pub fn rustExtractorPath(): string { return "web::ReqData"; }
    pub fn openApiLocation(): string { return "ignored"; }
    pub fn defaultContentType(): string { return ""; }
    pub fn isRequestBody(): bool { return false; }
    pub fn isIgnored(): bool { return true; }
    pub fn summaryDoc(): string { return "Per-request Actix extension data (ignored by OpenAPI)"; }

    pub fn toParameterIn(): ParameterIn? {
        if (strEq("ignored", "path")) { return ParameterIn.Path; }
        if (strEq("ignored", "query")) { return ParameterIn.Query; }
        if (strEq("ignored", "header")) { return ParameterIn.Header; }
        if (strEq("ignored", "cookie")) { return ParameterIn.Cookie; }
        return null;
    }

    pub fn emitSummary(out: *TextBuf) {
        out.pushStr("ActixWeb::web::ReqData(");
        out.pushStr(_.arg_name);
        out.pushStr(": ");
        out.pushStr(_.inner_type);
        out.pushStr(") -> ignored");
    }
}

/// Extractor descriptor for `ActixWeb` `web::Header`: Extracts typed HTTP header in Actix-Web.
pub struct ActixHeaderExtractor {
    pub arg_name: string;
    pub inner_type: string;
    pub required: bool;

    pub static fn new(arg_name: string, inner_type: string): ActixHeaderExtractor {
        return ActixHeaderExtractor {
            arg_name: arg_name,
            inner_type: inner_type,
            required: true,
        };
    }

    pub fn frameworkName(): string { return "ActixWeb"; }
    pub fn rustExtractorPath(): string { return "web::Header"; }
    pub fn openApiLocation(): string { return "header"; }
    pub fn defaultContentType(): string { return "text/plain"; }
    pub fn isRequestBody(): bool { return false; }
    pub fn isIgnored(): bool { return false; }
    pub fn summaryDoc(): string { return "Extracts typed HTTP header in Actix-Web"; }

    pub fn toParameterIn(): ParameterIn? {
        if (strEq("header", "path")) { return ParameterIn.Path; }
        if (strEq("header", "query")) { return ParameterIn.Query; }
        if (strEq("header", "header")) { return ParameterIn.Header; }
        if (strEq("header", "cookie")) { return ParameterIn.Cookie; }
        return null;
    }

    pub fn emitSummary(out: *TextBuf) {
        out.pushStr("ActixWeb::web::Header(");
        out.pushStr(_.arg_name);
        out.pushStr(": ");
        out.pushStr(_.inner_type);
        out.pushStr(") -> header");
    }
}

/// Extractor descriptor for `ActixWeb` `HttpRequest`: Raw Actix HttpRequest handle (ignored by OpenAPI).
pub struct ActixHttpRequestExtractor {
    pub arg_name: string;
    pub inner_type: string;
    pub required: bool;

    pub static fn new(arg_name: string, inner_type: string): ActixHttpRequestExtractor {
        return ActixHttpRequestExtractor {
            arg_name: arg_name,
            inner_type: inner_type,
            required: false,
        };
    }

    pub fn frameworkName(): string { return "ActixWeb"; }
    pub fn rustExtractorPath(): string { return "HttpRequest"; }
    pub fn openApiLocation(): string { return "ignored"; }
    pub fn defaultContentType(): string { return ""; }
    pub fn isRequestBody(): bool { return false; }
    pub fn isIgnored(): bool { return true; }
    pub fn summaryDoc(): string { return "Raw Actix HttpRequest handle (ignored by OpenAPI)"; }

    pub fn toParameterIn(): ParameterIn? {
        if (strEq("ignored", "path")) { return ParameterIn.Path; }
        if (strEq("ignored", "query")) { return ParameterIn.Query; }
        if (strEq("ignored", "header")) { return ParameterIn.Header; }
        if (strEq("ignored", "cookie")) { return ParameterIn.Cookie; }
        return null;
    }

    pub fn emitSummary(out: *TextBuf) {
        out.pushStr("ActixWeb::HttpRequest(");
        out.pushStr(_.arg_name);
        out.pushStr(": ");
        out.pushStr(_.inner_type);
        out.pushStr(") -> ignored");
    }
}

/// Extractor descriptor for `Rocket` `Json`: Deserializes JSON data guard in Rocket.
pub struct RocketJsonExtractor {
    pub arg_name: string;
    pub inner_type: string;
    pub required: bool;

    pub static fn new(arg_name: string, inner_type: string): RocketJsonExtractor {
        return RocketJsonExtractor {
            arg_name: arg_name,
            inner_type: inner_type,
            required: true,
        };
    }

    pub fn frameworkName(): string { return "Rocket"; }
    pub fn rustExtractorPath(): string { return "Json"; }
    pub fn openApiLocation(): string { return "body"; }
    pub fn defaultContentType(): string { return "application/json"; }
    pub fn isRequestBody(): bool { return true; }
    pub fn isIgnored(): bool { return false; }
    pub fn summaryDoc(): string { return "Deserializes JSON data guard in Rocket"; }

    pub fn toParameterIn(): ParameterIn? {
        if (strEq("body", "path")) { return ParameterIn.Path; }
        if (strEq("body", "query")) { return ParameterIn.Query; }
        if (strEq("body", "header")) { return ParameterIn.Header; }
        if (strEq("body", "cookie")) { return ParameterIn.Cookie; }
        return null;
    }

    pub fn emitSummary(out: *TextBuf) {
        out.pushStr("Rocket::Json(");
        out.pushStr(_.arg_name);
        out.pushStr(": ");
        out.pushStr(_.inner_type);
        out.pushStr(") -> body");
    }
}

/// Extractor descriptor for `Rocket` `Form`: Deserializes form data guard in Rocket.
pub struct RocketFormExtractor {
    pub arg_name: string;
    pub inner_type: string;
    pub required: bool;

    pub static fn new(arg_name: string, inner_type: string): RocketFormExtractor {
        return RocketFormExtractor {
            arg_name: arg_name,
            inner_type: inner_type,
            required: true,
        };
    }

    pub fn frameworkName(): string { return "Rocket"; }
    pub fn rustExtractorPath(): string { return "Form"; }
    pub fn openApiLocation(): string { return "body"; }
    pub fn defaultContentType(): string { return "application/x-www-form-urlencoded"; }
    pub fn isRequestBody(): bool { return true; }
    pub fn isIgnored(): bool { return false; }
    pub fn summaryDoc(): string { return "Deserializes form data guard in Rocket"; }

    pub fn toParameterIn(): ParameterIn? {
        if (strEq("body", "path")) { return ParameterIn.Path; }
        if (strEq("body", "query")) { return ParameterIn.Query; }
        if (strEq("body", "header")) { return ParameterIn.Header; }
        if (strEq("body", "cookie")) { return ParameterIn.Cookie; }
        return null;
    }

    pub fn emitSummary(out: *TextBuf) {
        out.pushStr("Rocket::Form(");
        out.pushStr(_.arg_name);
        out.pushStr(": ");
        out.pushStr(_.inner_type);
        out.pushStr(") -> body");
    }
}

/// Extractor descriptor for `Rocket` `Data`: Streams raw data guard in Rocket.
pub struct RocketDataExtractor {
    pub arg_name: string;
    pub inner_type: string;
    pub required: bool;

    pub static fn new(arg_name: string, inner_type: string): RocketDataExtractor {
        return RocketDataExtractor {
            arg_name: arg_name,
            inner_type: inner_type,
            required: true,
        };
    }

    pub fn frameworkName(): string { return "Rocket"; }
    pub fn rustExtractorPath(): string { return "Data"; }
    pub fn openApiLocation(): string { return "body"; }
    pub fn defaultContentType(): string { return "application/octet-stream"; }
    pub fn isRequestBody(): bool { return true; }
    pub fn isIgnored(): bool { return false; }
    pub fn summaryDoc(): string { return "Streams raw data guard in Rocket"; }

    pub fn toParameterIn(): ParameterIn? {
        if (strEq("body", "path")) { return ParameterIn.Path; }
        if (strEq("body", "query")) { return ParameterIn.Query; }
        if (strEq("body", "header")) { return ParameterIn.Header; }
        if (strEq("body", "cookie")) { return ParameterIn.Cookie; }
        return null;
    }

    pub fn emitSummary(out: *TextBuf) {
        out.pushStr("Rocket::Data(");
        out.pushStr(_.arg_name);
        out.pushStr(": ");
        out.pushStr(_.inner_type);
        out.pushStr(") -> body");
    }
}

/// Extractor descriptor for `Rocket` `CookieJar`: Extracts Rocket cookie jar.
pub struct RocketCookieJarExtractor {
    pub arg_name: string;
    pub inner_type: string;
    pub required: bool;

    pub static fn new(arg_name: string, inner_type: string): RocketCookieJarExtractor {
        return RocketCookieJarExtractor {
            arg_name: arg_name,
            inner_type: inner_type,
            required: false,
        };
    }

    pub fn frameworkName(): string { return "Rocket"; }
    pub fn rustExtractorPath(): string { return "CookieJar"; }
    pub fn openApiLocation(): string { return "cookie"; }
    pub fn defaultContentType(): string { return "text/plain"; }
    pub fn isRequestBody(): bool { return false; }
    pub fn isIgnored(): bool { return false; }
    pub fn summaryDoc(): string { return "Extracts Rocket cookie jar"; }

    pub fn toParameterIn(): ParameterIn? {
        if (strEq("cookie", "path")) { return ParameterIn.Path; }
        if (strEq("cookie", "query")) { return ParameterIn.Query; }
        if (strEq("cookie", "header")) { return ParameterIn.Header; }
        if (strEq("cookie", "cookie")) { return ParameterIn.Cookie; }
        return null;
    }

    pub fn emitSummary(out: *TextBuf) {
        out.pushStr("Rocket::CookieJar(");
        out.pushStr(_.arg_name);
        out.pushStr(": ");
        out.pushStr(_.inner_type);
        out.pushStr(") -> cookie");
    }
}

/// Extractor descriptor for `Rocket` `State`: Managed Rocket state (ignored by OpenAPI).
pub struct RocketStateExtractor {
    pub arg_name: string;
    pub inner_type: string;
    pub required: bool;

    pub static fn new(arg_name: string, inner_type: string): RocketStateExtractor {
        return RocketStateExtractor {
            arg_name: arg_name,
            inner_type: inner_type,
            required: false,
        };
    }

    pub fn frameworkName(): string { return "Rocket"; }
    pub fn rustExtractorPath(): string { return "State"; }
    pub fn openApiLocation(): string { return "ignored"; }
    pub fn defaultContentType(): string { return ""; }
    pub fn isRequestBody(): bool { return false; }
    pub fn isIgnored(): bool { return true; }
    pub fn summaryDoc(): string { return "Managed Rocket state (ignored by OpenAPI)"; }

    pub fn toParameterIn(): ParameterIn? {
        if (strEq("ignored", "path")) { return ParameterIn.Path; }
        if (strEq("ignored", "query")) { return ParameterIn.Query; }
        if (strEq("ignored", "header")) { return ParameterIn.Header; }
        if (strEq("ignored", "cookie")) { return ParameterIn.Cookie; }
        return null;
    }

    pub fn emitSummary(out: *TextBuf) {
        out.pushStr("Rocket::State(");
        out.pushStr(_.arg_name);
        out.pushStr(": ");
        out.pushStr(_.inner_type);
        out.pushStr(") -> ignored");
    }
}

/// Extractor descriptor for `Rocket` `ContentType`: Extracts Content-Type header in Rocket.
pub struct RocketContentTypeExtractor {
    pub arg_name: string;
    pub inner_type: string;
    pub required: bool;

    pub static fn new(arg_name: string, inner_type: string): RocketContentTypeExtractor {
        return RocketContentTypeExtractor {
            arg_name: arg_name,
            inner_type: inner_type,
            required: false,
        };
    }

    pub fn frameworkName(): string { return "Rocket"; }
    pub fn rustExtractorPath(): string { return "ContentType"; }
    pub fn openApiLocation(): string { return "header"; }
    pub fn defaultContentType(): string { return "text/plain"; }
    pub fn isRequestBody(): bool { return false; }
    pub fn isIgnored(): bool { return false; }
    pub fn summaryDoc(): string { return "Extracts Content-Type header in Rocket"; }

    pub fn toParameterIn(): ParameterIn? {
        if (strEq("header", "path")) { return ParameterIn.Path; }
        if (strEq("header", "query")) { return ParameterIn.Query; }
        if (strEq("header", "header")) { return ParameterIn.Header; }
        if (strEq("header", "cookie")) { return ParameterIn.Cookie; }
        return null;
    }

    pub fn emitSummary(out: *TextBuf) {
        out.pushStr("Rocket::ContentType(");
        out.pushStr(_.arg_name);
        out.pushStr(": ");
        out.pushStr(_.inner_type);
        out.pushStr(") -> header");
    }
}

/// Route entry registered in a `FrameworkRouteTable`.
pub struct RegisteredRoute {
    pub framework: FrameworkKind;
    pub method: HttpMethod;
    pub raw_path: string;
    pub openapi_path: string;
    pub handler_name: string;
}

/// Multi-framework route table normalizing Axum/Actix/Rocket routes into OpenAPI templates
/// and detecting duplicate `(method, path)` registrations.
pub struct FrameworkRouteTable {
    pub routes: Vec<RegisteredRoute>;

    pub static fn new(): FrameworkRouteTable {
        return FrameworkRouteTable { routes: Vec<RegisteredRoute>.new() };
    }

    pub fn deinit(*_) {
        _.routes.deinit();
    }

    pub fn register(*_, fw: FrameworkKind, method: HttpMethod, raw_path: string, handler_name: string): bool {
        let norm_buf = TextBuf.new();
        defer norm_buf.deinit();
        let qparams = Vec<string>.new();
        defer qparams.deinit();

        if (fw == FrameworkKind.Axum) {
            normalizeAxumPath(raw_path, *norm_buf);
        } else if (fw == FrameworkKind.Rocket) {
            normalizeRocketPath(raw_path, *norm_buf, *qparams);
        } else {
            norm_buf.pushStr(raw_path);
        }
        let norm = norm_buf.asSlice();
        let i: usize = 0;
        while (i < _.routes.len) {
            if (_.routes.data[i].method == method && strEq(_.routes.data[i].openapi_path, norm)) {
                return false;
            }
            i += 1;
        }
        _.routes.push(RegisteredRoute {
            framework: fw,
            method: method,
            raw_path: raw_path,
            openapi_path: raw_path,
            handler_name: handler_name,
        });
        return true;
    }

    pub fn len(): usize { return _.routes.len; }
}
