// packages/utoipa-gen/src/http_status_mime.cp — RFC 9110 HTTP status code & MIME media type registry
// Ported from crates.io/utoipa-gen@6.0.1 (src/path/status.rs & src/path/media_type.rs)

import { Vec } from "cap:collections";
import { TextBuf, trimAscii, strEq, strStartsWith } from "./text_buf.cp";

/// HTTP status code class (1xx..5xx).
pub enum StatusClass {
    Informational,
    Success,
    Redirection,
    ClientError,
    ServerError,
}

/// Complete RFC 9110 HTTP status code metadata entry.
pub struct HttpStatusInfo {
    pub code: u16;
    pub code_str: string;
    pub const_name: string;
    pub reason: string;
    pub class: StatusClass;
    pub allows_body: bool;
}

/// Looks up full RFC 9110 metadata for a numeric HTTP status code (100..599).
pub fn lookupHttpStatus(code: u16): HttpStatusInfo? {
    if (code == 100) { return HttpStatusInfo { code: 100, code_str: "100", const_name: "CONTINUE", reason: "Continue", class: StatusClass.Informational, allows_body: false }; }
    if (code == 101) { return HttpStatusInfo { code: 101, code_str: "101", const_name: "SWITCHING_PROTOCOLS", reason: "Switching Protocols", class: StatusClass.Informational, allows_body: false }; }
    if (code == 102) { return HttpStatusInfo { code: 102, code_str: "102", const_name: "PROCESSING", reason: "Processing", class: StatusClass.Informational, allows_body: false }; }
    if (code == 103) { return HttpStatusInfo { code: 103, code_str: "103", const_name: "EARLY_HINTS", reason: "Early Hints", class: StatusClass.Informational, allows_body: false }; }
    if (code == 200) { return HttpStatusInfo { code: 200, code_str: "200", const_name: "OK", reason: "OK", class: StatusClass.Success, allows_body: true }; }
    if (code == 201) { return HttpStatusInfo { code: 201, code_str: "201", const_name: "CREATED", reason: "Created", class: StatusClass.Success, allows_body: true }; }
    if (code == 202) { return HttpStatusInfo { code: 202, code_str: "202", const_name: "ACCEPTED", reason: "Accepted", class: StatusClass.Success, allows_body: true }; }
    if (code == 203) { return HttpStatusInfo { code: 203, code_str: "203", const_name: "NON_AUTHORITATIVE_INFORMATION", reason: "Non-Authoritative Information", class: StatusClass.Success, allows_body: true }; }
    if (code == 204) { return HttpStatusInfo { code: 204, code_str: "204", const_name: "NO_CONTENT", reason: "No Content", class: StatusClass.Success, allows_body: false }; }
    if (code == 205) { return HttpStatusInfo { code: 205, code_str: "205", const_name: "RESET_CONTENT", reason: "Reset Content", class: StatusClass.Success, allows_body: false }; }
    if (code == 206) { return HttpStatusInfo { code: 206, code_str: "206", const_name: "PARTIAL_CONTENT", reason: "Partial Content", class: StatusClass.Success, allows_body: true }; }
    if (code == 207) { return HttpStatusInfo { code: 207, code_str: "207", const_name: "MULTI_STATUS", reason: "Multi-Status", class: StatusClass.Success, allows_body: true }; }
    if (code == 300) { return HttpStatusInfo { code: 300, code_str: "300", const_name: "MULTIPLE_CHOICES", reason: "Multiple Choices", class: StatusClass.Redirection, allows_body: true }; }
    if (code == 301) { return HttpStatusInfo { code: 301, code_str: "301", const_name: "MOVED_PERMANENTLY", reason: "Moved Permanently", class: StatusClass.Redirection, allows_body: true }; }
    if (code == 302) { return HttpStatusInfo { code: 302, code_str: "302", const_name: "FOUND", reason: "Found", class: StatusClass.Redirection, allows_body: true }; }
    if (code == 303) { return HttpStatusInfo { code: 303, code_str: "303", const_name: "SEE_OTHER", reason: "See Other", class: StatusClass.Redirection, allows_body: true }; }
    if (code == 304) { return HttpStatusInfo { code: 304, code_str: "304", const_name: "NOT_MODIFIED", reason: "Not Modified", class: StatusClass.Redirection, allows_body: false }; }
    if (code == 307) { return HttpStatusInfo { code: 307, code_str: "307", const_name: "TEMPORARY_REDIRECT", reason: "Temporary Redirect", class: StatusClass.Redirection, allows_body: true }; }
    if (code == 308) { return HttpStatusInfo { code: 308, code_str: "308", const_name: "PERMANENT_REDIRECT", reason: "Permanent Redirect", class: StatusClass.Redirection, allows_body: true }; }
    if (code == 400) { return HttpStatusInfo { code: 400, code_str: "400", const_name: "BAD_REQUEST", reason: "Bad Request", class: StatusClass.ClientError, allows_body: true }; }
    if (code == 401) { return HttpStatusInfo { code: 401, code_str: "401", const_name: "UNAUTHORIZED", reason: "Unauthorized", class: StatusClass.ClientError, allows_body: true }; }
    if (code == 402) { return HttpStatusInfo { code: 402, code_str: "402", const_name: "PAYMENT_REQUIRED", reason: "Payment Required", class: StatusClass.ClientError, allows_body: true }; }
    if (code == 403) { return HttpStatusInfo { code: 403, code_str: "403", const_name: "FORBIDDEN", reason: "Forbidden", class: StatusClass.ClientError, allows_body: true }; }
    if (code == 404) { return HttpStatusInfo { code: 404, code_str: "404", const_name: "NOT_FOUND", reason: "Not Found", class: StatusClass.ClientError, allows_body: true }; }
    if (code == 405) { return HttpStatusInfo { code: 405, code_str: "405", const_name: "METHOD_NOT_ALLOWED", reason: "Method Not Allowed", class: StatusClass.ClientError, allows_body: true }; }
    if (code == 406) { return HttpStatusInfo { code: 406, code_str: "406", const_name: "NOT_ACCEPTABLE", reason: "Not Acceptable", class: StatusClass.ClientError, allows_body: true }; }
    if (code == 407) { return HttpStatusInfo { code: 407, code_str: "407", const_name: "PROXY_AUTHENTICATION_REQUIRED", reason: "Proxy Authentication Required", class: StatusClass.ClientError, allows_body: true }; }
    if (code == 408) { return HttpStatusInfo { code: 408, code_str: "408", const_name: "REQUEST_TIMEOUT", reason: "Request Timeout", class: StatusClass.ClientError, allows_body: true }; }
    if (code == 409) { return HttpStatusInfo { code: 409, code_str: "409", const_name: "CONFLICT", reason: "Conflict", class: StatusClass.ClientError, allows_body: true }; }
    if (code == 410) { return HttpStatusInfo { code: 410, code_str: "410", const_name: "GONE", reason: "Gone", class: StatusClass.ClientError, allows_body: true }; }
    if (code == 411) { return HttpStatusInfo { code: 411, code_str: "411", const_name: "LENGTH_REQUIRED", reason: "Length Required", class: StatusClass.ClientError, allows_body: true }; }
    if (code == 412) { return HttpStatusInfo { code: 412, code_str: "412", const_name: "PRECONDITION_FAILED", reason: "Precondition Failed", class: StatusClass.ClientError, allows_body: true }; }
    if (code == 413) { return HttpStatusInfo { code: 413, code_str: "413", const_name: "PAYLOAD_TOO_LARGE", reason: "Payload Too Large", class: StatusClass.ClientError, allows_body: true }; }
    if (code == 414) { return HttpStatusInfo { code: 414, code_str: "414", const_name: "URI_TOO_LONG", reason: "URI Too Long", class: StatusClass.ClientError, allows_body: true }; }
    if (code == 415) { return HttpStatusInfo { code: 415, code_str: "415", const_name: "UNSUPPORTED_MEDIA_TYPE", reason: "Unsupported Media Type", class: StatusClass.ClientError, allows_body: true }; }
    if (code == 416) { return HttpStatusInfo { code: 416, code_str: "416", const_name: "RANGE_NOT_SATISFIABLE", reason: "Range Not Satisfiable", class: StatusClass.ClientError, allows_body: true }; }
    if (code == 417) { return HttpStatusInfo { code: 417, code_str: "417", const_name: "EXPECTATION_FAILED", reason: "Expectation Failed", class: StatusClass.ClientError, allows_body: true }; }
    if (code == 418) { return HttpStatusInfo { code: 418, code_str: "418", const_name: "IM_A_TEAPOT", reason: "I'm a teapot", class: StatusClass.ClientError, allows_body: true }; }
    if (code == 422) { return HttpStatusInfo { code: 422, code_str: "422", const_name: "UNPROCESSABLE_ENTITY", reason: "Unprocessable Entity", class: StatusClass.ClientError, allows_body: true }; }
    if (code == 425) { return HttpStatusInfo { code: 425, code_str: "425", const_name: "TOO_EARLY", reason: "Too Early", class: StatusClass.ClientError, allows_body: true }; }
    if (code == 426) { return HttpStatusInfo { code: 426, code_str: "426", const_name: "UPGRADE_REQUIRED", reason: "Upgrade Required", class: StatusClass.ClientError, allows_body: true }; }
    if (code == 428) { return HttpStatusInfo { code: 428, code_str: "428", const_name: "PRECONDITION_REQUIRED", reason: "Precondition Required", class: StatusClass.ClientError, allows_body: true }; }
    if (code == 429) { return HttpStatusInfo { code: 429, code_str: "429", const_name: "TOO_MANY_REQUESTS", reason: "Too Many Requests", class: StatusClass.ClientError, allows_body: true }; }
    if (code == 431) { return HttpStatusInfo { code: 431, code_str: "431", const_name: "REQUEST_HEADER_FIELDS_TOO_LARGE", reason: "Request Header Fields Too Large", class: StatusClass.ClientError, allows_body: true }; }
    if (code == 451) { return HttpStatusInfo { code: 451, code_str: "451", const_name: "UNAVAILABLE_FOR_LEGAL_REASONS", reason: "Unavailable For Legal Reasons", class: StatusClass.ClientError, allows_body: true }; }
    if (code == 500) { return HttpStatusInfo { code: 500, code_str: "500", const_name: "INTERNAL_SERVER_ERROR", reason: "Internal Server Error", class: StatusClass.ServerError, allows_body: true }; }
    if (code == 501) { return HttpStatusInfo { code: 501, code_str: "501", const_name: "NOT_IMPLEMENTED", reason: "Not Implemented", class: StatusClass.ServerError, allows_body: true }; }
    if (code == 502) { return HttpStatusInfo { code: 502, code_str: "502", const_name: "BAD_GATEWAY", reason: "Bad Gateway", class: StatusClass.ServerError, allows_body: true }; }
    if (code == 503) { return HttpStatusInfo { code: 503, code_str: "503", const_name: "SERVICE_UNAVAILABLE", reason: "Service Unavailable", class: StatusClass.ServerError, allows_body: true }; }
    if (code == 504) { return HttpStatusInfo { code: 504, code_str: "504", const_name: "GATEWAY_TIMEOUT", reason: "Gateway Timeout", class: StatusClass.ServerError, allows_body: true }; }
    if (code == 505) { return HttpStatusInfo { code: 505, code_str: "505", const_name: "HTTP_VERSION_NOT_SUPPORTED", reason: "HTTP Version Not Supported", class: StatusClass.ServerError, allows_body: true }; }
    if (code == 507) { return HttpStatusInfo { code: 507, code_str: "507", const_name: "INSUFFICIENT_STORAGE", reason: "Insufficient Storage", class: StatusClass.ServerError, allows_body: true }; }
    if (code == 508) { return HttpStatusInfo { code: 508, code_str: "508", const_name: "LOOP_DETECTED", reason: "Loop Detected", class: StatusClass.ServerError, allows_body: true }; }
    if (code == 511) { return HttpStatusInfo { code: 511, code_str: "511", const_name: "NETWORK_AUTHENTICATION_REQUIRED", reason: "Network Authentication Required", class: StatusClass.ServerError, allows_body: true }; }
    return null;
}

/// Parsed MIME media type (`type/subtype; param=val`).
pub struct ParsedMimeType {
    pub top_type: string;
    pub subtype: string;
    pub suffix: string;
    pub valid: bool;

    pub static fn parse(raw: string): ParsedMimeType {
        let s = trimAscii(raw);
        let semi_pos = s.len;
        let i: usize = 0;
        while (i < s.len) {
            if (s[i] == 59) { semi_pos = i; break; }
            i += 1;
        }
        let essence = trimAscii(s[0..semi_pos]);
        let slash: usize? = null;
        i = 0;
        while (i < essence.len) {
            if (essence[i] == 47) { slash = i; break; }
            i += 1;
        }
        if (sl := slash) {
            if (sl > 0 && sl + 1 < essence.len) {
                let top = essence[0..sl];
                let sub = essence[sl + 1..essence.len];
                let suffix = "";
                let p: usize = 0;
                while (p < sub.len) {
                    if (sub[p] == 43 && p + 1 < sub.len) {
                        suffix = sub[p + 1..sub.len];
                        break;
                    }
                    p += 1;
                }
                return ParsedMimeType {
                    top_type: top,
                    subtype: sub,
                    suffix: suffix,
                    valid: true,
                };
            }
        }
        return ParsedMimeType {
            top_type: "",
            subtype: "",
            suffix: "",
            valid: false,
        };
    }

    pub fn isJson(): bool {
        return (strEq(_.top_type, "application") && strEq(_.subtype, "json")) || strEq(_.suffix, "json");
    }

    pub fn isXml(): bool {
        return (strEq(_.top_type, "application") && strEq(_.subtype, "xml"))
            || (strEq(_.top_type, "text") && strEq(_.subtype, "xml"))
            || strEq(_.suffix, "xml");
    }

    pub fn isMultipart(): bool {
        return strEq(_.top_type, "multipart");
    }
}
