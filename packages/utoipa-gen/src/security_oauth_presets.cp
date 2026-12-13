// packages/utoipa-gen/src/security_oauth_presets.cp — Standard HTTP Header catalog & OpenAPI SecurityScheme presets
// Supports #[utoipa::path(responses(..., headers(...)), security(...))] and Components securitySchemes

import { TextBuf, strEq } from "./text_buf.cp";
import { HeaderSpec } from "./path_response.cp";
import { SecuritySchemeSpec, SecuritySchemeKind } from "./openapi_info_server.cp";

/// Metadata for a standard RFC 9110 / OpenAPI HTTP header.
pub struct StandardHeaderMeta {
    pub name: string;
    pub value_type: string;
    pub description: string;
    pub is_request_header: bool;
    pub is_response_header: bool;

    pub fn toHeaderSpec(): HeaderSpec {
        return HeaderSpec.new(_.name, _.value_type, _.description);
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        out.pushJsonKvStr("name", _.name, false);
        out.pushJsonKvStr("description", _.description, true);
        out.pushJsonKvBool("request", _.is_request_header, true);
        out.pushJsonKvBool("response", _.is_response_header, true);
        out.pushStr("}");
    }
}

/// Looks up standard HTTP header metadata by canonical name.
pub fn lookupStandardHeader(name: string): StandardHeaderMeta? {
    if (strEq(name, "Authorization")) {
        return StandardHeaderMeta {
            name: "Authorization",
            value_type: "string",
            description: "Credentials to authenticate a user agent with a server",
            is_request_header: true,
            is_response_header: false,
        };
    }
    if (strEq(name, "WWW-Authenticate")) {
        return StandardHeaderMeta {
            name: "WWW-Authenticate",
            value_type: "string",
            description: "Authentication method that should be used to gain access",
            is_request_header: false,
            is_response_header: true,
        };
    }
    if (strEq(name, "Content-Type")) {
        return StandardHeaderMeta {
            name: "Content-Type",
            value_type: "string",
            description: "Original media type of the resource",
            is_request_header: true,
            is_response_header: true,
        };
    }
    if (strEq(name, "Content-Length")) {
        return StandardHeaderMeta {
            name: "Content-Length",
            value_type: "u64",
            description: "Size of the message body in octets",
            is_request_header: true,
            is_response_header: true,
        };
    }
    if (strEq(name, "Content-Encoding")) {
        return StandardHeaderMeta {
            name: "Content-Encoding",
            value_type: "string",
            description: "Compression algorithms applied to the payload",
            is_request_header: true,
            is_response_header: true,
        };
    }
    if (strEq(name, "Content-Disposition")) {
        return StandardHeaderMeta {
            name: "Content-Disposition",
            value_type: "string",
            description: "Indicates if content is inline or an attachment",
            is_request_header: false,
            is_response_header: true,
        };
    }
    if (strEq(name, "Accept")) {
        return StandardHeaderMeta {
            name: "Accept",
            value_type: "string",
            description: "Media types that the client is able to understand",
            is_request_header: true,
            is_response_header: false,
        };
    }
    if (strEq(name, "Accept-Encoding")) {
        return StandardHeaderMeta {
            name: "Accept-Encoding",
            value_type: "string",
            description: "Content encodings that the client supports",
            is_request_header: true,
            is_response_header: false,
        };
    }
    if (strEq(name, "Accept-Language")) {
        return StandardHeaderMeta {
            name: "Accept-Language",
            value_type: "string",
            description: "Natural languages preferred by the client",
            is_request_header: true,
            is_response_header: false,
        };
    }
    if (strEq(name, "Cache-Control")) {
        return StandardHeaderMeta {
            name: "Cache-Control",
            value_type: "string",
            description: "Directives for caching mechanisms in requests and responses",
            is_request_header: true,
            is_response_header: true,
        };
    }
    if (strEq(name, "ETag")) {
        return StandardHeaderMeta {
            name: "ETag",
            value_type: "string",
            description: "Identifier for a specific version of a resource",
            is_request_header: false,
            is_response_header: true,
        };
    }
    if (strEq(name, "If-None-Match")) {
        return StandardHeaderMeta {
            name: "If-None-Match",
            value_type: "string",
            description: "Makes the request conditional on ETag non-match",
            is_request_header: true,
            is_response_header: false,
        };
    }
    if (strEq(name, "If-Match")) {
        return StandardHeaderMeta {
            name: "If-Match",
            value_type: "string",
            description: "Makes the request conditional on ETag match",
            is_request_header: true,
            is_response_header: false,
        };
    }
    if (strEq(name, "Last-Modified")) {
        return StandardHeaderMeta {
            name: "Last-Modified",
            value_type: "string",
            description: "Date and time at which the origin believes the resource was last modified",
            is_request_header: false,
            is_response_header: true,
        };
    }
    if (strEq(name, "If-Modified-Since")) {
        return StandardHeaderMeta {
            name: "If-Modified-Since",
            value_type: "string",
            description: "Makes the request conditional on modification timestamp",
            is_request_header: true,
            is_response_header: false,
        };
    }
    if (strEq(name, "Location")) {
        return StandardHeaderMeta {
            name: "Location",
            value_type: "string",
            description: "URL to redirect a page to or newly created resource URI",
            is_request_header: false,
            is_response_header: true,
        };
    }
    if (strEq(name, "Retry-After")) {
        return StandardHeaderMeta {
            name: "Retry-After",
            value_type: "u64",
            description: "How long the user agent should wait before making a follow-up request",
            is_request_header: false,
            is_response_header: true,
        };
    }
    if (strEq(name, "Vary")) {
        return StandardHeaderMeta {
            name: "Vary",
            value_type: "string",
            description: "Determines how to match future request headers for cached responses",
            is_request_header: false,
            is_response_header: true,
        };
    }
    if (strEq(name, "Set-Cookie")) {
        return StandardHeaderMeta {
            name: "Set-Cookie",
            value_type: "string",
            description: "Sends a cookie from the server to the user agent",
            is_request_header: false,
            is_response_header: true,
        };
    }
    if (strEq(name, "Cookie")) {
        return StandardHeaderMeta {
            name: "Cookie",
            value_type: "string",
            description: "Contains stored HTTP cookies previously sent by the server",
            is_request_header: true,
            is_response_header: false,
        };
    }
    if (strEq(name, "Origin")) {
        return StandardHeaderMeta {
            name: "Origin",
            value_type: "string",
            description: "Indicates where a fetch originates from",
            is_request_header: true,
            is_response_header: false,
        };
    }
    if (strEq(name, "Access-Control-Allow-Origin")) {
        return StandardHeaderMeta {
            name: "Access-Control-Allow-Origin",
            value_type: "string",
            description: "Indicates whether the response can be shared with requesting origin",
            is_request_header: false,
            is_response_header: true,
        };
    }
    if (strEq(name, "Access-Control-Allow-Methods")) {
        return StandardHeaderMeta {
            name: "Access-Control-Allow-Methods",
            value_type: "string",
            description: "Specifies allowed HTTP methods for CORS preflight",
            is_request_header: false,
            is_response_header: true,
        };
    }
    if (strEq(name, "Access-Control-Allow-Headers")) {
        return StandardHeaderMeta {
            name: "Access-Control-Allow-Headers",
            value_type: "string",
            description: "Specifies allowed HTTP headers for CORS preflight",
            is_request_header: false,
            is_response_header: true,
        };
    }
    if (strEq(name, "Access-Control-Expose-Headers")) {
        return StandardHeaderMeta {
            name: "Access-Control-Expose-Headers",
            value_type: "string",
            description: "Lists headers exposed to browser scripts",
            is_request_header: false,
            is_response_header: true,
        };
    }
    if (strEq(name, "Access-Control-Max-Age")) {
        return StandardHeaderMeta {
            name: "Access-Control-Max-Age",
            value_type: "u64",
            description: "Duration in seconds that preflight results can be cached",
            is_request_header: false,
            is_response_header: true,
        };
    }
    if (strEq(name, "X-Request-Id")) {
        return StandardHeaderMeta {
            name: "X-Request-Id",
            value_type: "string",
            description: "Correlation identifier for distributed request tracing",
            is_request_header: true,
            is_response_header: true,
        };
    }
    if (strEq(name, "X-Correlation-Id")) {
        return StandardHeaderMeta {
            name: "X-Correlation-Id",
            value_type: "string",
            description: "Cross-service correlation identifier",
            is_request_header: true,
            is_response_header: true,
        };
    }
    if (strEq(name, "Traceparent")) {
        return StandardHeaderMeta {
            name: "Traceparent",
            value_type: "string",
            description: "W3C Trace Context traceparent header",
            is_request_header: true,
            is_response_header: true,
        };
    }
    if (strEq(name, "Tracestate")) {
        return StandardHeaderMeta {
            name: "Tracestate",
            value_type: "string",
            description: "W3C Trace Context tracestate header",
            is_request_header: true,
            is_response_header: true,
        };
    }
    if (strEq(name, "X-RateLimit-Limit")) {
        return StandardHeaderMeta {
            name: "X-RateLimit-Limit",
            value_type: "u64",
            description: "Maximum number of requests allowed in the current window",
            is_request_header: false,
            is_response_header: true,
        };
    }
    if (strEq(name, "X-RateLimit-Remaining")) {
        return StandardHeaderMeta {
            name: "X-RateLimit-Remaining",
            value_type: "u64",
            description: "Number of requests remaining in the current window",
            is_request_header: false,
            is_response_header: true,
        };
    }
    if (strEq(name, "X-RateLimit-Reset")) {
        return StandardHeaderMeta {
            name: "X-RateLimit-Reset",
            value_type: "u64",
            description: "UTC epoch seconds when the rate limit window resets",
            is_request_header: false,
            is_response_header: true,
        };
    }
    if (strEq(name, "Idempotency-Key")) {
        return StandardHeaderMeta {
            name: "Idempotency-Key",
            value_type: "string",
            description: "Client-generated key ensuring idempotent POST/PATCH execution",
            is_request_header: true,
            is_response_header: false,
        };
    }
    if (strEq(name, "X-API-Key")) {
        return StandardHeaderMeta {
            name: "X-API-Key",
            value_type: "string",
            description: "API key credential passed via HTTP header",
            is_request_header: true,
            is_response_header: false,
        };
    }
    if (strEq(name, "User-Agent")) {
        return StandardHeaderMeta {
            name: "User-Agent",
            value_type: "string",
            description: "Characteristic string identifying client application and OS",
            is_request_header: true,
            is_response_header: false,
        };
    }
    if (strEq(name, "Link")) {
        return StandardHeaderMeta {
            name: "Link",
            value_type: "string",
            description: "RFC 8288 typed web links (pagination next/prev/last)",
            is_request_header: false,
            is_response_header: true,
        };
    }
    if (strEq(name, "X-Total-Count")) {
        return StandardHeaderMeta {
            name: "X-Total-Count",
            value_type: "u64",
            description: "Total number of items available in a paginated collection",
            is_request_header: false,
            is_response_header: true,
        };
    }
    if (strEq(name, "Strict-Transport-Security")) {
        return StandardHeaderMeta {
            name: "Strict-Transport-Security",
            value_type: "string",
            description: "Enforces HTTPS connections (HSTS)",
            is_request_header: false,
            is_response_header: true,
        };
    }
    if (strEq(name, "Content-Security-Policy")) {
        return StandardHeaderMeta {
            name: "Content-Security-Policy",
            value_type: "string",
            description: "Controls resources the user agent is allowed to load",
            is_request_header: false,
            is_response_header: true,
        };
    }
    return null;
}

/// Typed OpenAPI header helper for `Authorization`: Credentials to authenticate a user agent with a server.
pub struct AuthorizationHeader {
    pub required: bool;
    pub deprecated: bool;
    pub custom_desc: string;

    pub static fn new(): AuthorizationHeader {
        return AuthorizationHeader { required: false, deprecated: false, custom_desc: "Credentials to authenticate a user agent with a server" };
    }

    pub fn setRequired(*_, r: bool) { _.required = r; }
    pub fn setDeprecated(*_, d: bool) { _.deprecated = d; }
    pub fn setDescription(*_, desc: string) { _.custom_desc = desc; }

    pub fn headerName(): string { return "Authorization"; }
    pub fn valueType(): string { return "string"; }

    pub fn toHeaderSpec(): HeaderSpec {
        let h = HeaderSpec.new("Authorization", "string", _.custom_desc);
        h.required = _.required;
        h.deprecated = _.deprecated;
        return h;
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        out.pushJsonKvStr("description", _.custom_desc, false);
        if (_.required) { out.pushJsonKvBool("required", true, true); }
        if (_.deprecated) { out.pushJsonKvBool("deprecated", true, true); }
        out.pushStr("}");
    }
}

/// Typed OpenAPI header helper for `WWW-Authenticate`: Authentication method that should be used to gain access.
pub struct WwwAuthenticateHeader {
    pub required: bool;
    pub deprecated: bool;
    pub custom_desc: string;

    pub static fn new(): WwwAuthenticateHeader {
        return WwwAuthenticateHeader { required: false, deprecated: false, custom_desc: "Authentication method that should be used to gain access" };
    }

    pub fn setRequired(*_, r: bool) { _.required = r; }
    pub fn setDeprecated(*_, d: bool) { _.deprecated = d; }
    pub fn setDescription(*_, desc: string) { _.custom_desc = desc; }

    pub fn headerName(): string { return "WWW-Authenticate"; }
    pub fn valueType(): string { return "string"; }

    pub fn toHeaderSpec(): HeaderSpec {
        let h = HeaderSpec.new("WWW-Authenticate", "string", _.custom_desc);
        h.required = _.required;
        h.deprecated = _.deprecated;
        return h;
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        out.pushJsonKvStr("description", _.custom_desc, false);
        if (_.required) { out.pushJsonKvBool("required", true, true); }
        if (_.deprecated) { out.pushJsonKvBool("deprecated", true, true); }
        out.pushStr("}");
    }
}

/// Typed OpenAPI header helper for `Content-Type`: Original media type of the resource.
pub struct ContentTypeHeader {
    pub required: bool;
    pub deprecated: bool;
    pub custom_desc: string;

    pub static fn new(): ContentTypeHeader {
        return ContentTypeHeader { required: false, deprecated: false, custom_desc: "Original media type of the resource" };
    }

    pub fn setRequired(*_, r: bool) { _.required = r; }
    pub fn setDeprecated(*_, d: bool) { _.deprecated = d; }
    pub fn setDescription(*_, desc: string) { _.custom_desc = desc; }

    pub fn headerName(): string { return "Content-Type"; }
    pub fn valueType(): string { return "string"; }

    pub fn toHeaderSpec(): HeaderSpec {
        let h = HeaderSpec.new("Content-Type", "string", _.custom_desc);
        h.required = _.required;
        h.deprecated = _.deprecated;
        return h;
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        out.pushJsonKvStr("description", _.custom_desc, false);
        if (_.required) { out.pushJsonKvBool("required", true, true); }
        if (_.deprecated) { out.pushJsonKvBool("deprecated", true, true); }
        out.pushStr("}");
    }
}

/// Typed OpenAPI header helper for `Content-Length`: Size of the message body in octets.
pub struct ContentLengthHeader {
    pub required: bool;
    pub deprecated: bool;
    pub custom_desc: string;

    pub static fn new(): ContentLengthHeader {
        return ContentLengthHeader { required: false, deprecated: false, custom_desc: "Size of the message body in octets" };
    }

    pub fn setRequired(*_, r: bool) { _.required = r; }
    pub fn setDeprecated(*_, d: bool) { _.deprecated = d; }
    pub fn setDescription(*_, desc: string) { _.custom_desc = desc; }

    pub fn headerName(): string { return "Content-Length"; }
    pub fn valueType(): string { return "u64"; }

    pub fn toHeaderSpec(): HeaderSpec {
        let h = HeaderSpec.new("Content-Length", "u64", _.custom_desc);
        h.required = _.required;
        h.deprecated = _.deprecated;
        return h;
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        out.pushJsonKvStr("description", _.custom_desc, false);
        if (_.required) { out.pushJsonKvBool("required", true, true); }
        if (_.deprecated) { out.pushJsonKvBool("deprecated", true, true); }
        out.pushStr("}");
    }
}

/// Typed OpenAPI header helper for `Content-Encoding`: Compression algorithms applied to the payload.
pub struct ContentEncodingHeader {
    pub required: bool;
    pub deprecated: bool;
    pub custom_desc: string;

    pub static fn new(): ContentEncodingHeader {
        return ContentEncodingHeader { required: false, deprecated: false, custom_desc: "Compression algorithms applied to the payload" };
    }

    pub fn setRequired(*_, r: bool) { _.required = r; }
    pub fn setDeprecated(*_, d: bool) { _.deprecated = d; }
    pub fn setDescription(*_, desc: string) { _.custom_desc = desc; }

    pub fn headerName(): string { return "Content-Encoding"; }
    pub fn valueType(): string { return "string"; }

    pub fn toHeaderSpec(): HeaderSpec {
        let h = HeaderSpec.new("Content-Encoding", "string", _.custom_desc);
        h.required = _.required;
        h.deprecated = _.deprecated;
        return h;
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        out.pushJsonKvStr("description", _.custom_desc, false);
        if (_.required) { out.pushJsonKvBool("required", true, true); }
        if (_.deprecated) { out.pushJsonKvBool("deprecated", true, true); }
        out.pushStr("}");
    }
}

/// Typed OpenAPI header helper for `Content-Disposition`: Indicates if content is inline or an attachment.
pub struct ContentDispositionHeader {
    pub required: bool;
    pub deprecated: bool;
    pub custom_desc: string;

    pub static fn new(): ContentDispositionHeader {
        return ContentDispositionHeader { required: false, deprecated: false, custom_desc: "Indicates if content is inline or an attachment" };
    }

    pub fn setRequired(*_, r: bool) { _.required = r; }
    pub fn setDeprecated(*_, d: bool) { _.deprecated = d; }
    pub fn setDescription(*_, desc: string) { _.custom_desc = desc; }

    pub fn headerName(): string { return "Content-Disposition"; }
    pub fn valueType(): string { return "string"; }

    pub fn toHeaderSpec(): HeaderSpec {
        let h = HeaderSpec.new("Content-Disposition", "string", _.custom_desc);
        h.required = _.required;
        h.deprecated = _.deprecated;
        return h;
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        out.pushJsonKvStr("description", _.custom_desc, false);
        if (_.required) { out.pushJsonKvBool("required", true, true); }
        if (_.deprecated) { out.pushJsonKvBool("deprecated", true, true); }
        out.pushStr("}");
    }
}

/// Typed OpenAPI header helper for `Accept`: Media types that the client is able to understand.
pub struct AcceptHeader {
    pub required: bool;
    pub deprecated: bool;
    pub custom_desc: string;

    pub static fn new(): AcceptHeader {
        return AcceptHeader { required: false, deprecated: false, custom_desc: "Media types that the client is able to understand" };
    }

    pub fn setRequired(*_, r: bool) { _.required = r; }
    pub fn setDeprecated(*_, d: bool) { _.deprecated = d; }
    pub fn setDescription(*_, desc: string) { _.custom_desc = desc; }

    pub fn headerName(): string { return "Accept"; }
    pub fn valueType(): string { return "string"; }

    pub fn toHeaderSpec(): HeaderSpec {
        let h = HeaderSpec.new("Accept", "string", _.custom_desc);
        h.required = _.required;
        h.deprecated = _.deprecated;
        return h;
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        out.pushJsonKvStr("description", _.custom_desc, false);
        if (_.required) { out.pushJsonKvBool("required", true, true); }
        if (_.deprecated) { out.pushJsonKvBool("deprecated", true, true); }
        out.pushStr("}");
    }
}

/// Typed OpenAPI header helper for `Accept-Encoding`: Content encodings that the client supports.
pub struct AcceptEncodingHeader {
    pub required: bool;
    pub deprecated: bool;
    pub custom_desc: string;

    pub static fn new(): AcceptEncodingHeader {
        return AcceptEncodingHeader { required: false, deprecated: false, custom_desc: "Content encodings that the client supports" };
    }

    pub fn setRequired(*_, r: bool) { _.required = r; }
    pub fn setDeprecated(*_, d: bool) { _.deprecated = d; }
    pub fn setDescription(*_, desc: string) { _.custom_desc = desc; }

    pub fn headerName(): string { return "Accept-Encoding"; }
    pub fn valueType(): string { return "string"; }

    pub fn toHeaderSpec(): HeaderSpec {
        let h = HeaderSpec.new("Accept-Encoding", "string", _.custom_desc);
        h.required = _.required;
        h.deprecated = _.deprecated;
        return h;
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        out.pushJsonKvStr("description", _.custom_desc, false);
        if (_.required) { out.pushJsonKvBool("required", true, true); }
        if (_.deprecated) { out.pushJsonKvBool("deprecated", true, true); }
        out.pushStr("}");
    }
}

/// Typed OpenAPI header helper for `Accept-Language`: Natural languages preferred by the client.
pub struct AcceptLanguageHeader {
    pub required: bool;
    pub deprecated: bool;
    pub custom_desc: string;

    pub static fn new(): AcceptLanguageHeader {
        return AcceptLanguageHeader { required: false, deprecated: false, custom_desc: "Natural languages preferred by the client" };
    }

    pub fn setRequired(*_, r: bool) { _.required = r; }
    pub fn setDeprecated(*_, d: bool) { _.deprecated = d; }
    pub fn setDescription(*_, desc: string) { _.custom_desc = desc; }

    pub fn headerName(): string { return "Accept-Language"; }
    pub fn valueType(): string { return "string"; }

    pub fn toHeaderSpec(): HeaderSpec {
        let h = HeaderSpec.new("Accept-Language", "string", _.custom_desc);
        h.required = _.required;
        h.deprecated = _.deprecated;
        return h;
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        out.pushJsonKvStr("description", _.custom_desc, false);
        if (_.required) { out.pushJsonKvBool("required", true, true); }
        if (_.deprecated) { out.pushJsonKvBool("deprecated", true, true); }
        out.pushStr("}");
    }
}

/// Typed OpenAPI header helper for `Cache-Control`: Directives for caching mechanisms in requests and responses.
pub struct CacheControlHeader {
    pub required: bool;
    pub deprecated: bool;
    pub custom_desc: string;

    pub static fn new(): CacheControlHeader {
        return CacheControlHeader { required: false, deprecated: false, custom_desc: "Directives for caching mechanisms in requests and responses" };
    }

    pub fn setRequired(*_, r: bool) { _.required = r; }
    pub fn setDeprecated(*_, d: bool) { _.deprecated = d; }
    pub fn setDescription(*_, desc: string) { _.custom_desc = desc; }

    pub fn headerName(): string { return "Cache-Control"; }
    pub fn valueType(): string { return "string"; }

    pub fn toHeaderSpec(): HeaderSpec {
        let h = HeaderSpec.new("Cache-Control", "string", _.custom_desc);
        h.required = _.required;
        h.deprecated = _.deprecated;
        return h;
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        out.pushJsonKvStr("description", _.custom_desc, false);
        if (_.required) { out.pushJsonKvBool("required", true, true); }
        if (_.deprecated) { out.pushJsonKvBool("deprecated", true, true); }
        out.pushStr("}");
    }
}

/// Typed OpenAPI header helper for `ETag`: Identifier for a specific version of a resource.
pub struct EtagHeader {
    pub required: bool;
    pub deprecated: bool;
    pub custom_desc: string;

    pub static fn new(): EtagHeader {
        return EtagHeader { required: false, deprecated: false, custom_desc: "Identifier for a specific version of a resource" };
    }

    pub fn setRequired(*_, r: bool) { _.required = r; }
    pub fn setDeprecated(*_, d: bool) { _.deprecated = d; }
    pub fn setDescription(*_, desc: string) { _.custom_desc = desc; }

    pub fn headerName(): string { return "ETag"; }
    pub fn valueType(): string { return "string"; }

    pub fn toHeaderSpec(): HeaderSpec {
        let h = HeaderSpec.new("ETag", "string", _.custom_desc);
        h.required = _.required;
        h.deprecated = _.deprecated;
        return h;
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        out.pushJsonKvStr("description", _.custom_desc, false);
        if (_.required) { out.pushJsonKvBool("required", true, true); }
        if (_.deprecated) { out.pushJsonKvBool("deprecated", true, true); }
        out.pushStr("}");
    }
}

/// Typed OpenAPI header helper for `If-None-Match`: Makes the request conditional on ETag non-match.
pub struct IfNoneMatchHeader {
    pub required: bool;
    pub deprecated: bool;
    pub custom_desc: string;

    pub static fn new(): IfNoneMatchHeader {
        return IfNoneMatchHeader { required: false, deprecated: false, custom_desc: "Makes the request conditional on ETag non-match" };
    }

    pub fn setRequired(*_, r: bool) { _.required = r; }
    pub fn setDeprecated(*_, d: bool) { _.deprecated = d; }
    pub fn setDescription(*_, desc: string) { _.custom_desc = desc; }

    pub fn headerName(): string { return "If-None-Match"; }
    pub fn valueType(): string { return "string"; }

    pub fn toHeaderSpec(): HeaderSpec {
        let h = HeaderSpec.new("If-None-Match", "string", _.custom_desc);
        h.required = _.required;
        h.deprecated = _.deprecated;
        return h;
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        out.pushJsonKvStr("description", _.custom_desc, false);
        if (_.required) { out.pushJsonKvBool("required", true, true); }
        if (_.deprecated) { out.pushJsonKvBool("deprecated", true, true); }
        out.pushStr("}");
    }
}

/// Typed OpenAPI header helper for `If-Match`: Makes the request conditional on ETag match.
pub struct IfMatchHeader {
    pub required: bool;
    pub deprecated: bool;
    pub custom_desc: string;

    pub static fn new(): IfMatchHeader {
        return IfMatchHeader { required: false, deprecated: false, custom_desc: "Makes the request conditional on ETag match" };
    }

    pub fn setRequired(*_, r: bool) { _.required = r; }
    pub fn setDeprecated(*_, d: bool) { _.deprecated = d; }
    pub fn setDescription(*_, desc: string) { _.custom_desc = desc; }

    pub fn headerName(): string { return "If-Match"; }
    pub fn valueType(): string { return "string"; }

    pub fn toHeaderSpec(): HeaderSpec {
        let h = HeaderSpec.new("If-Match", "string", _.custom_desc);
        h.required = _.required;
        h.deprecated = _.deprecated;
        return h;
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        out.pushJsonKvStr("description", _.custom_desc, false);
        if (_.required) { out.pushJsonKvBool("required", true, true); }
        if (_.deprecated) { out.pushJsonKvBool("deprecated", true, true); }
        out.pushStr("}");
    }
}

/// Typed OpenAPI header helper for `Last-Modified`: Date and time at which the origin believes the resource was last modified.
pub struct LastModifiedHeader {
    pub required: bool;
    pub deprecated: bool;
    pub custom_desc: string;

    pub static fn new(): LastModifiedHeader {
        return LastModifiedHeader { required: false, deprecated: false, custom_desc: "Date and time at which the origin believes the resource was last modified" };
    }

    pub fn setRequired(*_, r: bool) { _.required = r; }
    pub fn setDeprecated(*_, d: bool) { _.deprecated = d; }
    pub fn setDescription(*_, desc: string) { _.custom_desc = desc; }

    pub fn headerName(): string { return "Last-Modified"; }
    pub fn valueType(): string { return "string"; }

    pub fn toHeaderSpec(): HeaderSpec {
        let h = HeaderSpec.new("Last-Modified", "string", _.custom_desc);
        h.required = _.required;
        h.deprecated = _.deprecated;
        return h;
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        out.pushJsonKvStr("description", _.custom_desc, false);
        if (_.required) { out.pushJsonKvBool("required", true, true); }
        if (_.deprecated) { out.pushJsonKvBool("deprecated", true, true); }
        out.pushStr("}");
    }
}

/// Typed OpenAPI header helper for `If-Modified-Since`: Makes the request conditional on modification timestamp.
pub struct IfModifiedSinceHeader {
    pub required: bool;
    pub deprecated: bool;
    pub custom_desc: string;

    pub static fn new(): IfModifiedSinceHeader {
        return IfModifiedSinceHeader { required: false, deprecated: false, custom_desc: "Makes the request conditional on modification timestamp" };
    }

    pub fn setRequired(*_, r: bool) { _.required = r; }
    pub fn setDeprecated(*_, d: bool) { _.deprecated = d; }
    pub fn setDescription(*_, desc: string) { _.custom_desc = desc; }

    pub fn headerName(): string { return "If-Modified-Since"; }
    pub fn valueType(): string { return "string"; }

    pub fn toHeaderSpec(): HeaderSpec {
        let h = HeaderSpec.new("If-Modified-Since", "string", _.custom_desc);
        h.required = _.required;
        h.deprecated = _.deprecated;
        return h;
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        out.pushJsonKvStr("description", _.custom_desc, false);
        if (_.required) { out.pushJsonKvBool("required", true, true); }
        if (_.deprecated) { out.pushJsonKvBool("deprecated", true, true); }
        out.pushStr("}");
    }
}

/// Typed OpenAPI header helper for `Location`: URL to redirect a page to or newly created resource URI.
pub struct LocationHeader {
    pub required: bool;
    pub deprecated: bool;
    pub custom_desc: string;

    pub static fn new(): LocationHeader {
        return LocationHeader { required: false, deprecated: false, custom_desc: "URL to redirect a page to or newly created resource URI" };
    }

    pub fn setRequired(*_, r: bool) { _.required = r; }
    pub fn setDeprecated(*_, d: bool) { _.deprecated = d; }
    pub fn setDescription(*_, desc: string) { _.custom_desc = desc; }

    pub fn headerName(): string { return "Location"; }
    pub fn valueType(): string { return "string"; }

    pub fn toHeaderSpec(): HeaderSpec {
        let h = HeaderSpec.new("Location", "string", _.custom_desc);
        h.required = _.required;
        h.deprecated = _.deprecated;
        return h;
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        out.pushJsonKvStr("description", _.custom_desc, false);
        if (_.required) { out.pushJsonKvBool("required", true, true); }
        if (_.deprecated) { out.pushJsonKvBool("deprecated", true, true); }
        out.pushStr("}");
    }
}

/// Typed OpenAPI header helper for `Retry-After`: How long the user agent should wait before making a follow-up request.
pub struct RetryAfterHeader {
    pub required: bool;
    pub deprecated: bool;
    pub custom_desc: string;

    pub static fn new(): RetryAfterHeader {
        return RetryAfterHeader { required: false, deprecated: false, custom_desc: "How long the user agent should wait before making a follow-up request" };
    }

    pub fn setRequired(*_, r: bool) { _.required = r; }
    pub fn setDeprecated(*_, d: bool) { _.deprecated = d; }
    pub fn setDescription(*_, desc: string) { _.custom_desc = desc; }

    pub fn headerName(): string { return "Retry-After"; }
    pub fn valueType(): string { return "u64"; }

    pub fn toHeaderSpec(): HeaderSpec {
        let h = HeaderSpec.new("Retry-After", "u64", _.custom_desc);
        h.required = _.required;
        h.deprecated = _.deprecated;
        return h;
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        out.pushJsonKvStr("description", _.custom_desc, false);
        if (_.required) { out.pushJsonKvBool("required", true, true); }
        if (_.deprecated) { out.pushJsonKvBool("deprecated", true, true); }
        out.pushStr("}");
    }
}

/// Typed OpenAPI header helper for `Vary`: Determines how to match future request headers for cached responses.
pub struct VaryHeader {
    pub required: bool;
    pub deprecated: bool;
    pub custom_desc: string;

    pub static fn new(): VaryHeader {
        return VaryHeader { required: false, deprecated: false, custom_desc: "Determines how to match future request headers for cached responses" };
    }

    pub fn setRequired(*_, r: bool) { _.required = r; }
    pub fn setDeprecated(*_, d: bool) { _.deprecated = d; }
    pub fn setDescription(*_, desc: string) { _.custom_desc = desc; }

    pub fn headerName(): string { return "Vary"; }
    pub fn valueType(): string { return "string"; }

    pub fn toHeaderSpec(): HeaderSpec {
        let h = HeaderSpec.new("Vary", "string", _.custom_desc);
        h.required = _.required;
        h.deprecated = _.deprecated;
        return h;
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        out.pushJsonKvStr("description", _.custom_desc, false);
        if (_.required) { out.pushJsonKvBool("required", true, true); }
        if (_.deprecated) { out.pushJsonKvBool("deprecated", true, true); }
        out.pushStr("}");
    }
}

/// Typed OpenAPI header helper for `Set-Cookie`: Sends a cookie from the server to the user agent.
pub struct SetCookieHeader {
    pub required: bool;
    pub deprecated: bool;
    pub custom_desc: string;

    pub static fn new(): SetCookieHeader {
        return SetCookieHeader { required: false, deprecated: false, custom_desc: "Sends a cookie from the server to the user agent" };
    }

    pub fn setRequired(*_, r: bool) { _.required = r; }
    pub fn setDeprecated(*_, d: bool) { _.deprecated = d; }
    pub fn setDescription(*_, desc: string) { _.custom_desc = desc; }

    pub fn headerName(): string { return "Set-Cookie"; }
    pub fn valueType(): string { return "string"; }

    pub fn toHeaderSpec(): HeaderSpec {
        let h = HeaderSpec.new("Set-Cookie", "string", _.custom_desc);
        h.required = _.required;
        h.deprecated = _.deprecated;
        return h;
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        out.pushJsonKvStr("description", _.custom_desc, false);
        if (_.required) { out.pushJsonKvBool("required", true, true); }
        if (_.deprecated) { out.pushJsonKvBool("deprecated", true, true); }
        out.pushStr("}");
    }
}

/// Typed OpenAPI header helper for `Cookie`: Contains stored HTTP cookies previously sent by the server.
pub struct CookieHeader {
    pub required: bool;
    pub deprecated: bool;
    pub custom_desc: string;

    pub static fn new(): CookieHeader {
        return CookieHeader { required: false, deprecated: false, custom_desc: "Contains stored HTTP cookies previously sent by the server" };
    }

    pub fn setRequired(*_, r: bool) { _.required = r; }
    pub fn setDeprecated(*_, d: bool) { _.deprecated = d; }
    pub fn setDescription(*_, desc: string) { _.custom_desc = desc; }

    pub fn headerName(): string { return "Cookie"; }
    pub fn valueType(): string { return "string"; }

    pub fn toHeaderSpec(): HeaderSpec {
        let h = HeaderSpec.new("Cookie", "string", _.custom_desc);
        h.required = _.required;
        h.deprecated = _.deprecated;
        return h;
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        out.pushJsonKvStr("description", _.custom_desc, false);
        if (_.required) { out.pushJsonKvBool("required", true, true); }
        if (_.deprecated) { out.pushJsonKvBool("deprecated", true, true); }
        out.pushStr("}");
    }
}

/// Typed OpenAPI header helper for `Origin`: Indicates where a fetch originates from.
pub struct OriginHeader {
    pub required: bool;
    pub deprecated: bool;
    pub custom_desc: string;

    pub static fn new(): OriginHeader {
        return OriginHeader { required: false, deprecated: false, custom_desc: "Indicates where a fetch originates from" };
    }

    pub fn setRequired(*_, r: bool) { _.required = r; }
    pub fn setDeprecated(*_, d: bool) { _.deprecated = d; }
    pub fn setDescription(*_, desc: string) { _.custom_desc = desc; }

    pub fn headerName(): string { return "Origin"; }
    pub fn valueType(): string { return "string"; }

    pub fn toHeaderSpec(): HeaderSpec {
        let h = HeaderSpec.new("Origin", "string", _.custom_desc);
        h.required = _.required;
        h.deprecated = _.deprecated;
        return h;
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        out.pushJsonKvStr("description", _.custom_desc, false);
        if (_.required) { out.pushJsonKvBool("required", true, true); }
        if (_.deprecated) { out.pushJsonKvBool("deprecated", true, true); }
        out.pushStr("}");
    }
}

/// Typed OpenAPI header helper for `Access-Control-Allow-Origin`: Indicates whether the response can be shared with requesting origin.
pub struct AccessControlAllowOriginHeader {
    pub required: bool;
    pub deprecated: bool;
    pub custom_desc: string;

    pub static fn new(): AccessControlAllowOriginHeader {
        return AccessControlAllowOriginHeader { required: false, deprecated: false, custom_desc: "Indicates whether the response can be shared with requesting origin" };
    }

    pub fn setRequired(*_, r: bool) { _.required = r; }
    pub fn setDeprecated(*_, d: bool) { _.deprecated = d; }
    pub fn setDescription(*_, desc: string) { _.custom_desc = desc; }

    pub fn headerName(): string { return "Access-Control-Allow-Origin"; }
    pub fn valueType(): string { return "string"; }

    pub fn toHeaderSpec(): HeaderSpec {
        let h = HeaderSpec.new("Access-Control-Allow-Origin", "string", _.custom_desc);
        h.required = _.required;
        h.deprecated = _.deprecated;
        return h;
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        out.pushJsonKvStr("description", _.custom_desc, false);
        if (_.required) { out.pushJsonKvBool("required", true, true); }
        if (_.deprecated) { out.pushJsonKvBool("deprecated", true, true); }
        out.pushStr("}");
    }
}

/// Typed OpenAPI header helper for `Access-Control-Allow-Methods`: Specifies allowed HTTP methods for CORS preflight.
pub struct AccessControlAllowMethodsHeader {
    pub required: bool;
    pub deprecated: bool;
    pub custom_desc: string;

    pub static fn new(): AccessControlAllowMethodsHeader {
        return AccessControlAllowMethodsHeader { required: false, deprecated: false, custom_desc: "Specifies allowed HTTP methods for CORS preflight" };
    }

    pub fn setRequired(*_, r: bool) { _.required = r; }
    pub fn setDeprecated(*_, d: bool) { _.deprecated = d; }
    pub fn setDescription(*_, desc: string) { _.custom_desc = desc; }

    pub fn headerName(): string { return "Access-Control-Allow-Methods"; }
    pub fn valueType(): string { return "string"; }

    pub fn toHeaderSpec(): HeaderSpec {
        let h = HeaderSpec.new("Access-Control-Allow-Methods", "string", _.custom_desc);
        h.required = _.required;
        h.deprecated = _.deprecated;
        return h;
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        out.pushJsonKvStr("description", _.custom_desc, false);
        if (_.required) { out.pushJsonKvBool("required", true, true); }
        if (_.deprecated) { out.pushJsonKvBool("deprecated", true, true); }
        out.pushStr("}");
    }
}

/// Typed OpenAPI header helper for `Access-Control-Allow-Headers`: Specifies allowed HTTP headers for CORS preflight.
pub struct AccessControlAllowHeadersHeader {
    pub required: bool;
    pub deprecated: bool;
    pub custom_desc: string;

    pub static fn new(): AccessControlAllowHeadersHeader {
        return AccessControlAllowHeadersHeader { required: false, deprecated: false, custom_desc: "Specifies allowed HTTP headers for CORS preflight" };
    }

    pub fn setRequired(*_, r: bool) { _.required = r; }
    pub fn setDeprecated(*_, d: bool) { _.deprecated = d; }
    pub fn setDescription(*_, desc: string) { _.custom_desc = desc; }

    pub fn headerName(): string { return "Access-Control-Allow-Headers"; }
    pub fn valueType(): string { return "string"; }

    pub fn toHeaderSpec(): HeaderSpec {
        let h = HeaderSpec.new("Access-Control-Allow-Headers", "string", _.custom_desc);
        h.required = _.required;
        h.deprecated = _.deprecated;
        return h;
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        out.pushJsonKvStr("description", _.custom_desc, false);
        if (_.required) { out.pushJsonKvBool("required", true, true); }
        if (_.deprecated) { out.pushJsonKvBool("deprecated", true, true); }
        out.pushStr("}");
    }
}

/// Typed OpenAPI header helper for `Access-Control-Expose-Headers`: Lists headers exposed to browser scripts.
pub struct AccessControlExposeHeadersHeader {
    pub required: bool;
    pub deprecated: bool;
    pub custom_desc: string;

    pub static fn new(): AccessControlExposeHeadersHeader {
        return AccessControlExposeHeadersHeader { required: false, deprecated: false, custom_desc: "Lists headers exposed to browser scripts" };
    }

    pub fn setRequired(*_, r: bool) { _.required = r; }
    pub fn setDeprecated(*_, d: bool) { _.deprecated = d; }
    pub fn setDescription(*_, desc: string) { _.custom_desc = desc; }

    pub fn headerName(): string { return "Access-Control-Expose-Headers"; }
    pub fn valueType(): string { return "string"; }

    pub fn toHeaderSpec(): HeaderSpec {
        let h = HeaderSpec.new("Access-Control-Expose-Headers", "string", _.custom_desc);
        h.required = _.required;
        h.deprecated = _.deprecated;
        return h;
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        out.pushJsonKvStr("description", _.custom_desc, false);
        if (_.required) { out.pushJsonKvBool("required", true, true); }
        if (_.deprecated) { out.pushJsonKvBool("deprecated", true, true); }
        out.pushStr("}");
    }
}

/// Preset OpenAPI 3.1 SecurityScheme builder: `BearerJwtScheme` (Bearer JWT authentication via Authorization header).
pub struct BearerJwtScheme {
    pub key: string;
    pub description: string;
    pub openid_url: string;

    pub static fn new(key: string): BearerJwtScheme {
        return BearerJwtScheme {
            key: key,
            description: "Bearer JWT authentication via Authorization header",
            openid_url: "",
        };
    }

    pub fn setDescription(*_, d: string) { _.description = d; }
    pub fn setOpenIdUrl(*_, u: string) { _.openid_url = u; }
    pub fn schemeType(): string { return "http"; }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        out.pushJsonKvStr("type", "http", false);
        out.pushJsonKvStr("scheme", "bearer", true);
        out.pushJsonKvStr("bearerFormat", "JWT", true);
        if (_.openid_url.len > 0) { out.pushJsonKvStr("openIdConnectUrl", _.openid_url, true); }
        if (_.description.len > 0) { out.pushJsonKvStr("description", _.description, true); }
        out.pushStr("}");
    }
}

/// Preset OpenAPI 3.1 SecurityScheme builder: `BasicAuthScheme` (HTTP Basic authentication (RFC 7617)).
pub struct BasicAuthScheme {
    pub key: string;
    pub description: string;
    pub openid_url: string;

    pub static fn new(key: string): BasicAuthScheme {
        return BasicAuthScheme {
            key: key,
            description: "HTTP Basic authentication (RFC 7617)",
            openid_url: "",
        };
    }

    pub fn setDescription(*_, d: string) { _.description = d; }
    pub fn setOpenIdUrl(*_, u: string) { _.openid_url = u; }
    pub fn schemeType(): string { return "http"; }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        out.pushJsonKvStr("type", "http", false);
        out.pushJsonKvStr("scheme", "basic", true);
        if (_.openid_url.len > 0) { out.pushJsonKvStr("openIdConnectUrl", _.openid_url, true); }
        if (_.description.len > 0) { out.pushJsonKvStr("description", _.description, true); }
        out.pushStr("}");
    }
}

/// Preset OpenAPI 3.1 SecurityScheme builder: `DigestAuthScheme` (HTTP Digest authentication (RFC 7616)).
pub struct DigestAuthScheme {
    pub key: string;
    pub description: string;
    pub openid_url: string;

    pub static fn new(key: string): DigestAuthScheme {
        return DigestAuthScheme {
            key: key,
            description: "HTTP Digest authentication (RFC 7616)",
            openid_url: "",
        };
    }

    pub fn setDescription(*_, d: string) { _.description = d; }
    pub fn setOpenIdUrl(*_, u: string) { _.openid_url = u; }
    pub fn schemeType(): string { return "http"; }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        out.pushJsonKvStr("type", "http", false);
        out.pushJsonKvStr("scheme", "digest", true);
        if (_.openid_url.len > 0) { out.pushJsonKvStr("openIdConnectUrl", _.openid_url, true); }
        if (_.description.len > 0) { out.pushJsonKvStr("description", _.description, true); }
        out.pushStr("}");
    }
}

/// Preset OpenAPI 3.1 SecurityScheme builder: `ApiKeyHeaderScheme` (API Key passed in X-API-Key HTTP header).
pub struct ApiKeyHeaderScheme {
    pub key: string;
    pub description: string;
    pub openid_url: string;

    pub static fn new(key: string): ApiKeyHeaderScheme {
        return ApiKeyHeaderScheme {
            key: key,
            description: "API Key passed in X-API-Key HTTP header",
            openid_url: "",
        };
    }

    pub fn setDescription(*_, d: string) { _.description = d; }
    pub fn setOpenIdUrl(*_, u: string) { _.openid_url = u; }
    pub fn schemeType(): string { return "apiKey"; }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        out.pushJsonKvStr("type", "apiKey", false);
        out.pushJsonKvStr("in", "header", true);
        out.pushJsonKvStr("name", "X-API-Key", true);
        if (_.openid_url.len > 0) { out.pushJsonKvStr("openIdConnectUrl", _.openid_url, true); }
        if (_.description.len > 0) { out.pushJsonKvStr("description", _.description, true); }
        out.pushStr("}");
    }
}

/// Preset OpenAPI 3.1 SecurityScheme builder: `ApiKeyQueryScheme` (API Key passed in api_key query parameter).
pub struct ApiKeyQueryScheme {
    pub key: string;
    pub description: string;
    pub openid_url: string;

    pub static fn new(key: string): ApiKeyQueryScheme {
        return ApiKeyQueryScheme {
            key: key,
            description: "API Key passed in api_key query parameter",
            openid_url: "",
        };
    }

    pub fn setDescription(*_, d: string) { _.description = d; }
    pub fn setOpenIdUrl(*_, u: string) { _.openid_url = u; }
    pub fn schemeType(): string { return "apiKey"; }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        out.pushJsonKvStr("type", "apiKey", false);
        out.pushJsonKvStr("in", "query", true);
        out.pushJsonKvStr("name", "api_key", true);
        if (_.openid_url.len > 0) { out.pushJsonKvStr("openIdConnectUrl", _.openid_url, true); }
        if (_.description.len > 0) { out.pushJsonKvStr("description", _.description, true); }
        out.pushStr("}");
    }
}

/// Preset OpenAPI 3.1 SecurityScheme builder: `ApiKeyCookieScheme` (Session token passed in HTTP cookie).
pub struct ApiKeyCookieScheme {
    pub key: string;
    pub description: string;
    pub openid_url: string;

    pub static fn new(key: string): ApiKeyCookieScheme {
        return ApiKeyCookieScheme {
            key: key,
            description: "Session token passed in HTTP cookie",
            openid_url: "",
        };
    }

    pub fn setDescription(*_, d: string) { _.description = d; }
    pub fn setOpenIdUrl(*_, u: string) { _.openid_url = u; }
    pub fn schemeType(): string { return "apiKey"; }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        out.pushJsonKvStr("type", "apiKey", false);
        out.pushJsonKvStr("in", "cookie", true);
        out.pushJsonKvStr("name", "session_id", true);
        if (_.openid_url.len > 0) { out.pushJsonKvStr("openIdConnectUrl", _.openid_url, true); }
        if (_.description.len > 0) { out.pushJsonKvStr("description", _.description, true); }
        out.pushStr("}");
    }
}

/// Preset OpenAPI 3.1 SecurityScheme builder: `MutualTlsScheme` (Mutual TLS (mTLS) client certificate authentication).
pub struct MutualTlsScheme {
    pub key: string;
    pub description: string;
    pub openid_url: string;

    pub static fn new(key: string): MutualTlsScheme {
        return MutualTlsScheme {
            key: key,
            description: "Mutual TLS (mTLS) client certificate authentication",
            openid_url: "",
        };
    }

    pub fn setDescription(*_, d: string) { _.description = d; }
    pub fn setOpenIdUrl(*_, u: string) { _.openid_url = u; }
    pub fn schemeType(): string { return "mutualTLS"; }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        out.pushJsonKvStr("type", "mutualTLS", false);
        if (_.openid_url.len > 0) { out.pushJsonKvStr("openIdConnectUrl", _.openid_url, true); }
        if (_.description.len > 0) { out.pushJsonKvStr("description", _.description, true); }
        out.pushStr("}");
    }
}

/// Preset OpenAPI 3.1 SecurityScheme builder: `OpenIdConnectScheme` (OpenID Connect Discovery authentication).
pub struct OpenIdConnectScheme {
    pub key: string;
    pub description: string;
    pub openid_url: string;

    pub static fn new(key: string): OpenIdConnectScheme {
        return OpenIdConnectScheme {
            key: key,
            description: "OpenID Connect Discovery authentication",
            openid_url: "",
        };
    }

    pub fn setDescription(*_, d: string) { _.description = d; }
    pub fn setOpenIdUrl(*_, u: string) { _.openid_url = u; }
    pub fn schemeType(): string { return "openIdConnect"; }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        out.pushJsonKvStr("type", "openIdConnect", false);
        if (_.openid_url.len > 0) { out.pushJsonKvStr("openIdConnectUrl", _.openid_url, true); }
        if (_.description.len > 0) { out.pushJsonKvStr("description", _.description, true); }
        out.pushStr("}");
    }
}

/// Preset OpenAPI 3.1 SecurityScheme builder: `OAuth2AuthCodeScheme` (OAuth 2.0 Authorization Code flow).
pub struct OAuth2AuthCodeScheme {
    pub key: string;
    pub description: string;
    pub openid_url: string;

    pub static fn new(key: string): OAuth2AuthCodeScheme {
        return OAuth2AuthCodeScheme {
            key: key,
            description: "OAuth 2.0 Authorization Code flow",
            openid_url: "",
        };
    }

    pub fn setDescription(*_, d: string) { _.description = d; }
    pub fn setOpenIdUrl(*_, u: string) { _.openid_url = u; }
    pub fn schemeType(): string { return "oauth2"; }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        out.pushJsonKvStr("type", "oauth2", false);
        if (_.openid_url.len > 0) { out.pushJsonKvStr("openIdConnectUrl", _.openid_url, true); }
        if (_.description.len > 0) { out.pushJsonKvStr("description", _.description, true); }
        out.pushStr("}");
    }
}

/// Preset OpenAPI 3.1 SecurityScheme builder: `OAuth2ClientCredsScheme` (OAuth 2.0 Client Credentials flow).
pub struct OAuth2ClientCredsScheme {
    pub key: string;
    pub description: string;
    pub openid_url: string;

    pub static fn new(key: string): OAuth2ClientCredsScheme {
        return OAuth2ClientCredsScheme {
            key: key,
            description: "OAuth 2.0 Client Credentials flow",
            openid_url: "",
        };
    }

    pub fn setDescription(*_, d: string) { _.description = d; }
    pub fn setOpenIdUrl(*_, u: string) { _.openid_url = u; }
    pub fn schemeType(): string { return "oauth2"; }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        out.pushJsonKvStr("type", "oauth2", false);
        if (_.openid_url.len > 0) { out.pushJsonKvStr("openIdConnectUrl", _.openid_url, true); }
        if (_.description.len > 0) { out.pushJsonKvStr("description", _.description, true); }
        out.pushStr("}");
    }
}

