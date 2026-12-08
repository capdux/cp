// HTTP Status Codes (RFC 7231 / IANA HTTP Status Code Registry).
// Ported 1:1 from crates.io/http-types@2.12.0 src/status_code.rs.

import { eqIgnoreCase } from "cap:ascii";

/// HTTP response status codes as defined in RFC 7231 and IANA registry.
pub enum StatusCode: u16 {
    // 1xx Informational
    Continue = 100,
    SwitchingProtocols = 101,
    Processing = 102,
    EarlyHints = 103,

    // 2xx Success
    Ok = 200,
    Created = 201,
    Accepted = 202,
    NonAuthoritativeInformation = 203,
    NoContent = 204,
    ResetContent = 205,
    PartialContent = 206,
    MultiStatus = 207,
    AlreadyReported = 208,
    ImUsed = 226,

    // 3xx Redirection
    MultipleChoice = 300,
    MovedPermanently = 301,
    Found = 302,
    SeeOther = 303,
    NotModified = 304,
    UseProxy = 305,
    TemporaryRedirect = 307,
    PermanentRedirect = 308,

    // 4xx Client Error
    BadRequest = 400,
    Unauthorized = 401,
    PaymentRequired = 402,
    Forbidden = 403,
    NotFound = 404,
    MethodNotAllowed = 405,
    NotAcceptable = 406,
    ProxyAuthenticationRequired = 407,
    RequestTimeout = 408,
    Conflict = 409,
    Gone = 410,
    LengthRequired = 411,
    PreconditionFailed = 412,
    PayloadTooLarge = 413,
    UriTooLong = 414,
    UnsupportedMediaType = 415,
    RequestedRangeNotSatisfiable = 416,
    ExpectationFailed = 417,
    ImATeapot = 418,
    MisdirectedRequest = 421,
    UnprocessableEntity = 422,
    Locked = 423,
    FailedDependency = 424,
    TooEarly = 425,
    UpgradeRequired = 426,
    PreconditionRequired = 428,
    TooManyRequests = 429,
    RequestHeaderFieldsTooLarge = 431,
    UnavailableForLegalReasons = 451,

    // 5xx Server Error
    InternalServerError = 500,
    NotImplemented = 501,
    BadGateway = 502,
    ServiceUnavailable = 503,
    GatewayTimeout = 504,
    HttpVersionNotSupported = 505,
    VariantAlsoNegotiates = 506,
    InsufficientStorage = 507,
    LoopDetected = 508,
    NotExtended = 510,
    NetworkAuthenticationRequired = 511,

    /// Convert a numeric `u16` HTTP status code into a `StatusCode`, or `null` if unknown.
    pub static fn fromU16(code: u16): StatusCode? {
        switch (code) {
            100 => return StatusCode.Continue,
            101 => return StatusCode.SwitchingProtocols,
            102 => return StatusCode.Processing,
            103 => return StatusCode.EarlyHints,
            200 => return StatusCode.Ok,
            201 => return StatusCode.Created,
            202 => return StatusCode.Accepted,
            203 => return StatusCode.NonAuthoritativeInformation,
            204 => return StatusCode.NoContent,
            205 => return StatusCode.ResetContent,
            206 => return StatusCode.PartialContent,
            207 => return StatusCode.MultiStatus,
            208 => return StatusCode.AlreadyReported,
            226 => return StatusCode.ImUsed,
            300 => return StatusCode.MultipleChoice,
            301 => return StatusCode.MovedPermanently,
            302 => return StatusCode.Found,
            303 => return StatusCode.SeeOther,
            304 => return StatusCode.NotModified,
            305 => return StatusCode.UseProxy,
            307 => return StatusCode.TemporaryRedirect,
            308 => return StatusCode.PermanentRedirect,
            400 => return StatusCode.BadRequest,
            401 => return StatusCode.Unauthorized,
            402 => return StatusCode.PaymentRequired,
            403 => return StatusCode.Forbidden,
            404 => return StatusCode.NotFound,
            405 => return StatusCode.MethodNotAllowed,
            406 => return StatusCode.NotAcceptable,
            407 => return StatusCode.ProxyAuthenticationRequired,
            408 => return StatusCode.RequestTimeout,
            409 => return StatusCode.Conflict,
            410 => return StatusCode.Gone,
            411 => return StatusCode.LengthRequired,
            412 => return StatusCode.PreconditionFailed,
            413 => return StatusCode.PayloadTooLarge,
            414 => return StatusCode.UriTooLong,
            415 => return StatusCode.UnsupportedMediaType,
            416 => return StatusCode.RequestedRangeNotSatisfiable,
            417 => return StatusCode.ExpectationFailed,
            418 => return StatusCode.ImATeapot,
            421 => return StatusCode.MisdirectedRequest,
            422 => return StatusCode.UnprocessableEntity,
            423 => return StatusCode.Locked,
            424 => return StatusCode.FailedDependency,
            425 => return StatusCode.TooEarly,
            426 => return StatusCode.UpgradeRequired,
            428 => return StatusCode.PreconditionRequired,
            429 => return StatusCode.TooManyRequests,
            431 => return StatusCode.RequestHeaderFieldsTooLarge,
            451 => return StatusCode.UnavailableForLegalReasons,
            500 => return StatusCode.InternalServerError,
            501 => return StatusCode.NotImplemented,
            502 => return StatusCode.BadGateway,
            503 => return StatusCode.ServiceUnavailable,
            504 => return StatusCode.GatewayTimeout,
            505 => return StatusCode.HttpVersionNotSupported,
            506 => return StatusCode.VariantAlsoNegotiates,
            507 => return StatusCode.InsufficientStorage,
            508 => return StatusCode.LoopDetected,
            510 => return StatusCode.NotExtended,
            511 => return StatusCode.NetworkAuthenticationRequired,
            else => return null,
        }
    }

    /// Parse a 3-digit ASCII status code string (e.g. `"200"`, `"404"`) into a `StatusCode`.
    pub static fn fromStr(s: []const u8): StatusCode? {
        if (s.len != 3) return null;
        if (s[0] < '0' || s[0] > '9') return null;
        if (s[1] < '0' || s[1] > '9') return null;
        if (s[2] < '0' || s[2] > '9') return null;
        const n: u16 = @as(u16, s[0] - '0') * 100
            + @as(u16, s[1] - '0') * 10
            + @as(u16, s[2] - '0');
        return StatusCode.fromU16(n);
    }

    /// Parse a canonical reason phrase (case-insensitive) into a `StatusCode`.
    pub static fn fromReason(reason: []const u8): StatusCode? {
        if (eqIgnoreCase(reason, "OK")) return StatusCode.Ok;
        if (eqIgnoreCase(reason, "Created")) return StatusCode.Created;
        if (eqIgnoreCase(reason, "Accepted")) return StatusCode.Accepted;
        if (eqIgnoreCase(reason, "No Content")) return StatusCode.NoContent;
        if (eqIgnoreCase(reason, "Not Modified")) return StatusCode.NotModified;
        if (eqIgnoreCase(reason, "Moved Permanently")) return StatusCode.MovedPermanently;
        if (eqIgnoreCase(reason, "Found")) return StatusCode.Found;
        if (eqIgnoreCase(reason, "See Other")) return StatusCode.SeeOther;
        if (eqIgnoreCase(reason, "Temporary Redirect")) return StatusCode.TemporaryRedirect;
        if (eqIgnoreCase(reason, "Permanent Redirect")) return StatusCode.PermanentRedirect;
        if (eqIgnoreCase(reason, "Bad Request")) return StatusCode.BadRequest;
        if (eqIgnoreCase(reason, "Unauthorized")) return StatusCode.Unauthorized;
        if (eqIgnoreCase(reason, "Forbidden")) return StatusCode.Forbidden;
        if (eqIgnoreCase(reason, "Not Found")) return StatusCode.NotFound;
        if (eqIgnoreCase(reason, "Method Not Allowed")) return StatusCode.MethodNotAllowed;
        if (eqIgnoreCase(reason, "Conflict")) return StatusCode.Conflict;
        if (eqIgnoreCase(reason, "Gone")) return StatusCode.Gone;
        if (eqIgnoreCase(reason, "Precondition Failed")) return StatusCode.PreconditionFailed;
        if (eqIgnoreCase(reason, "Payload Too Large")) return StatusCode.PayloadTooLarge;
        if (eqIgnoreCase(reason, "Unsupported Media Type")) return StatusCode.UnsupportedMediaType;
        if (eqIgnoreCase(reason, "Too Many Requests")) return StatusCode.TooManyRequests;
        if (eqIgnoreCase(reason, "Internal Server Error")) return StatusCode.InternalServerError;
        if (eqIgnoreCase(reason, "Not Implemented")) return StatusCode.NotImplemented;
        if (eqIgnoreCase(reason, "Bad Gateway")) return StatusCode.BadGateway;
        if (eqIgnoreCase(reason, "Service Unavailable")) return StatusCode.ServiceUnavailable;
        if (eqIgnoreCase(reason, "Gateway Timeout")) return StatusCode.GatewayTimeout;
        return null;
    }

    /// Return the integer value of this status code (`u16`).
    pub fn toU16(): u16 {
        return @intFromEnum(_);
    }

    /// Returns `true` if the status code is `1xx` Informational (100..199).
    pub fn isInformational(): bool {
        const n = _.toU16();
        return n >= 100 && n < 200;
    }

    /// Returns `true` if the status code is `2xx` Success (200..299).
    pub fn isSuccess(): bool {
        const n = _.toU16();
        return n >= 200 && n < 300;
    }

    /// Returns `true` if the status code is `3xx` Redirection (300..399).
    pub fn isRedirection(): bool {
        const n = _.toU16();
        return n >= 300 && n < 400;
    }

    /// Returns `true` if the status code is `4xx` Client Error (400..499).
    pub fn isClientError(): bool {
        const n = _.toU16();
        return n >= 400 && n < 500;
    }

    /// Returns `true` if the status code is `5xx` Server Error (500..599).
    pub fn isServerError(): bool {
        const n = _.toU16();
        return n >= 500 && n < 600;
    }

    /// Returns `true` if the status code is `4xx` or `5xx`.
    pub fn isError(): bool {
        return _.isClientError() || _.isServerError();
    }

    /// Returns `true` if responses with this status code MUST NOT include a message body.
    pub fn isBodyless(): bool {
        return _.isInformational()
            || _ == StatusCode.NoContent
            || _ == StatusCode.NotModified;
    }

    /// Returns `true` if this status code is cacheable by default per RFC 7231 Section 6.1.
    pub fn isCacheableByDefault(): bool {
        switch (_) {
            StatusCode.Ok,
            StatusCode.NonAuthoritativeInformation,
            StatusCode.NoContent,
            StatusCode.PartialContent,
            StatusCode.MultipleChoice,
            StatusCode.MovedPermanently,
            StatusCode.NotFound,
            StatusCode.MethodNotAllowed,
            StatusCode.Gone,
            StatusCode.UriTooLong,
            StatusCode.NotImplemented => return true,
            else => return false,
        }
    }

    /// Return the canonical IANA reason phrase for this status code.
    pub fn canonicalReason(): []const u8 {
        switch (_) {
            StatusCode.Continue => return "Continue",
            StatusCode.SwitchingProtocols => return "Switching Protocols",
            StatusCode.Processing => return "Processing",
            StatusCode.EarlyHints => return "Early Hints",
            StatusCode.Ok => return "OK",
            StatusCode.Created => return "Created",
            StatusCode.Accepted => return "Accepted",
            StatusCode.NonAuthoritativeInformation => return "Non Authoritative Information",
            StatusCode.NoContent => return "No Content",
            StatusCode.ResetContent => return "Reset Content",
            StatusCode.PartialContent => return "Partial Content",
            StatusCode.MultiStatus => return "Multi-Status",
            StatusCode.AlreadyReported => return "Already Reported",
            StatusCode.ImUsed => return "IM Used",
            StatusCode.MultipleChoice => return "Multiple Choices",
            StatusCode.MovedPermanently => return "Moved Permanently",
            StatusCode.Found => return "Found",
            StatusCode.SeeOther => return "See Other",
            StatusCode.NotModified => return "Not Modified",
            StatusCode.UseProxy => return "Use Proxy",
            StatusCode.TemporaryRedirect => return "Temporary Redirect",
            StatusCode.PermanentRedirect => return "Permanent Redirect",
            StatusCode.BadRequest => return "Bad Request",
            StatusCode.Unauthorized => return "Unauthorized",
            StatusCode.PaymentRequired => return "Payment Required",
            StatusCode.Forbidden => return "Forbidden",
            StatusCode.NotFound => return "Not Found",
            StatusCode.MethodNotAllowed => return "Method Not Allowed",
            StatusCode.NotAcceptable => return "Not Acceptable",
            StatusCode.ProxyAuthenticationRequired => return "Proxy Authentication Required",
            StatusCode.RequestTimeout => return "Request Timeout",
            StatusCode.Conflict => return "Conflict",
            StatusCode.Gone => return "Gone",
            StatusCode.LengthRequired => return "Length Required",
            StatusCode.PreconditionFailed => return "Precondition Failed",
            StatusCode.PayloadTooLarge => return "Payload Too Large",
            StatusCode.UriTooLong => return "URI Too Long",
            StatusCode.UnsupportedMediaType => return "Unsupported Media Type",
            StatusCode.RequestedRangeNotSatisfiable => return "Requested Range Not Satisfiable",
            StatusCode.ExpectationFailed => return "Expectation Failed",
            StatusCode.ImATeapot => return "I'm a teapot",
            StatusCode.MisdirectedRequest => return "Misdirected Request",
            StatusCode.UnprocessableEntity => return "Unprocessable Entity",
            StatusCode.Locked => return "Locked",
            StatusCode.FailedDependency => return "Failed Dependency",
            StatusCode.TooEarly => return "Too Early",
            StatusCode.UpgradeRequired => return "Upgrade Required",
            StatusCode.PreconditionRequired => return "Precondition Required",
            StatusCode.TooManyRequests => return "Too Many Requests",
            StatusCode.RequestHeaderFieldsTooLarge => return "Request Header Fields Too Large",
            StatusCode.UnavailableForLegalReasons => return "Unavailable For Legal Reasons",
            StatusCode.InternalServerError => return "Internal Server Error",
            StatusCode.NotImplemented => return "Not Implemented",
            StatusCode.BadGateway => return "Bad Gateway",
            StatusCode.ServiceUnavailable => return "Service Unavailable",
            StatusCode.GatewayTimeout => return "Gateway Timeout",
            StatusCode.HttpVersionNotSupported => return "HTTP Version Not Supported",
            StatusCode.VariantAlsoNegotiates => return "Variant Also Negotiates",
            StatusCode.InsufficientStorage => return "Insufficient Storage",
            StatusCode.LoopDetected => return "Loop Detected",
            StatusCode.NotExtended => return "Not Extended",
            StatusCode.NetworkAuthenticationRequired => return "Network Authentication Required",
        }
    }

    /// Return the 3-character ASCII decimal representation of this status code.
    pub fn asDigits(buf: *[3]u8): []const u8 {
        const n = _.toU16();
        buf[0] = @intCast((n / 100) % 10 + '0');
        buf[1] = @intCast((n / 10) % 10 + '0');
        buf[2] = @intCast((n % 10) + '0');
        return buf[0..3];
    }

    /// Return the status class name (`"Informational"`, `"Success"`, `"Redirection"`,
    /// `"Client Error"`, `"Server Error"`).
    pub fn className(): []const u8 {
        if (_.isInformational()) return "Informational";
        if (_.isSuccess()) return "Success";
        if (_.isRedirection()) return "Redirection";
        if (_.isClientError()) return "Client Error";
        return "Server Error";
    }
}
