// attohttpc/src/error.cp
// Structured HTTP client errors matching crates.io/attohttpc@0.32.0 (src/error.rs).

const std = @import("std");

/// Errors that can occur while parsing an HTTP response from the server.
pub enum InvalidResponseKind: u8 {
    LocationHeader = 0,
    RedirectionUrl = 1,
    StatusLine = 2,
    StatusCode = 3,
    Header = 4,
    ChunkSize = 5,
    Chunk = 6,
    ContentLength = 7,

    pub fn description(): []const u8 {
        return switch (_) {
            InvalidResponseKind.LocationHeader => "missing or invalid location header",
            InvalidResponseKind.RedirectionUrl => "invalid redirection url",
            InvalidResponseKind.StatusLine => "invalid status line",
            InvalidResponseKind.StatusCode => "invalid status code",
            InvalidResponseKind.Header => "invalid header",
            InvalidResponseKind.ChunkSize => "invalid chunk size",
            InvalidResponseKind.Chunk => "invalid chunk",
            InvalidResponseKind.ContentLength => "invalid content length",
        };
    }
}

/// Common error categories during HTTP requests (`attohttpc::ErrorKind`).
pub enum ErrorKind: u8 {
    Ok = 0,
    ConnectNotSupported = 1,
    ConnectError = 2,
    Http = 3,
    Io = 4,
    InvalidBaseUrl = 5,
    InvalidUrlHost = 6,
    InvalidUrlPort = 7,
    InvalidResponse = 8,
    TooManyRedirections = 9,
    StatusCode = 10,
    Json = 11,
    UrlEncoded = 12,
    Tls = 13,
    InvalidDnsName = 14,
    InvalidMimeType = 15,
    TlsDisabled = 16,
    EmptyCertStore = 17,
}

/// Zig error set for `attohttpc` operations.
pub const AttoErrorSet = error {
    ConnectNotSupported,
    ConnectError,
    Http,
    Io,
    InvalidBaseUrl,
    InvalidUrlHost,
    InvalidUrlPort,
    InvalidResponse,
    TooManyRedirections,
    StatusCode,
    Json,
    UrlEncoded,
    Tls,
    InvalidDnsName,
    InvalidMimeType,
    TlsDisabled,
    EmptyCertStore,
    OutOfMemory,
};

/// Rich HTTP client error record carrying status code, invalid-response subkind, and detail text.
pub struct AttoError {
    pub kind: ErrorKind,
    pub invalid_response: InvalidResponseKind,
    pub status_code: u16,
    pub detail: []const u8,

    pub static fn ok(): AttoError {
        return AttoError {
            kind: ErrorKind.Ok,
            invalid_response: InvalidResponseKind.StatusLine,
            status_code: 0,
            detail: "",
        };
    }

    pub static fn connectNotSupported(): AttoError {
        return AttoError {
            kind: ErrorKind.ConnectNotSupported,
            invalid_response: InvalidResponseKind.StatusLine,
            status_code: 0,
            detail: "CONNECT is not supported for this proxy scheme",
        };
    }

    pub static fn connectError(code: u16, msg: []const u8): AttoError {
        return AttoError {
            kind: ErrorKind.ConnectError,
            invalid_response: InvalidResponseKind.StatusLine,
            status_code: code,
            detail: msg,
        };
    }

    pub static fn httpErr(msg: []const u8): AttoError {
        return AttoError {
            kind: ErrorKind.Http,
            invalid_response: InvalidResponseKind.StatusLine,
            status_code: 0,
            detail: msg,
        };
    }

    pub static fn ioErr(msg: []const u8): AttoError {
        return AttoError {
            kind: ErrorKind.Io,
            invalid_response: InvalidResponseKind.StatusLine,
            status_code: 0,
            detail: msg,
        };
    }

    pub static fn invalidBaseUrl(msg: []const u8): AttoError {
        return AttoError {
            kind: ErrorKind.InvalidBaseUrl,
            invalid_response: InvalidResponseKind.StatusLine,
            status_code: 0,
            detail: msg,
        };
    }

    pub static fn invalidUrlHost(): AttoError {
        return AttoError {
            kind: ErrorKind.InvalidUrlHost,
            invalid_response: InvalidResponseKind.StatusLine,
            status_code: 0,
            detail: "URL has missing or invalid host",
        };
    }

    pub static fn invalidUrlPort(): AttoError {
        return AttoError {
            kind: ErrorKind.InvalidUrlPort,
            invalid_response: InvalidResponseKind.StatusLine,
            status_code: 0,
            detail: "URL scheme is unknown and port is missing",
        };
    }

    pub static fn invalidResponse(sub: InvalidResponseKind): AttoError {
        return AttoError {
            kind: ErrorKind.InvalidResponse,
            invalid_response: sub,
            status_code: 0,
            detail: sub.description(),
        };
    }

    pub static fn tooManyRedirections(): AttoError {
        return AttoError {
            kind: ErrorKind.TooManyRedirections,
            invalid_response: InvalidResponseKind.LocationHeader,
            status_code: 0,
            detail: "too many redirections",
        };
    }

    pub static fn statusCodeErr(code: u16): AttoError {
        return AttoError {
            kind: ErrorKind.StatusCode,
            invalid_response: InvalidResponseKind.StatusCode,
            status_code: code,
            detail: "HTTP status code indicates failure",
        };
    }

    pub static fn invalidMimeType(mime: []const u8): AttoError {
        return AttoError {
            kind: ErrorKind.InvalidMimeType,
            invalid_response: InvalidResponseKind.Header,
            status_code: 0,
            detail: mime,
        };
    }

    pub static fn tlsDisabled(): AttoError {
        return AttoError {
            kind: ErrorKind.TlsDisabled,
            invalid_response: InvalidResponseKind.StatusLine,
            status_code: 0,
            detail: "TLS is disabled",
        };
    }

    pub fn isOk(): bool {
        return _.kind == ErrorKind.Ok;
    }

    pub fn toErrorSet(): AttoErrorSet {
        return switch (_.kind) {
            ErrorKind.Ok => AttoErrorSet.Http,
            ErrorKind.ConnectNotSupported => AttoErrorSet.ConnectNotSupported,
            ErrorKind.ConnectError => AttoErrorSet.ConnectError,
            ErrorKind.Http => AttoErrorSet.Http,
            ErrorKind.Io => AttoErrorSet.Io,
            ErrorKind.InvalidBaseUrl => AttoErrorSet.InvalidBaseUrl,
            ErrorKind.InvalidUrlHost => AttoErrorSet.InvalidUrlHost,
            ErrorKind.InvalidUrlPort => AttoErrorSet.InvalidUrlPort,
            ErrorKind.InvalidResponse => AttoErrorSet.InvalidResponse,
            ErrorKind.TooManyRedirections => AttoErrorSet.TooManyRedirections,
            ErrorKind.StatusCode => AttoErrorSet.StatusCode,
            ErrorKind.Json => AttoErrorSet.Json,
            ErrorKind.UrlEncoded => AttoErrorSet.UrlEncoded,
            ErrorKind.Tls => AttoErrorSet.Tls,
            ErrorKind.InvalidDnsName => AttoErrorSet.InvalidDnsName,
            ErrorKind.InvalidMimeType => AttoErrorSet.InvalidMimeType,
            ErrorKind.TlsDisabled => AttoErrorSet.TlsDisabled,
            ErrorKind.EmptyCertStore => AttoErrorSet.EmptyCertStore,
        };
    }

    pub fn formatAlloc(allocator: std.mem.Allocator): ![]u8 {
        return switch (_.kind) {
            ErrorKind.Ok => try unsafe { allocator.dupe(u8, "ok") },
            ErrorKind.ConnectNotSupported => try unsafe { allocator.dupe(u8, "CONNECT is not supported") },
            ErrorKind.ConnectError => try std.fmt.allocPrint(allocator, "proxy CONNECT failed with status {d}: {s}", .{ _.status_code, _.detail }),
            ErrorKind.Http => try std.fmt.allocPrint(allocator, "HTTP error: {s}", .{ _.detail }),
            ErrorKind.Io => try std.fmt.allocPrint(allocator, "IO error: {s}", .{ _.detail }),
            ErrorKind.InvalidBaseUrl => try std.fmt.allocPrint(allocator, "invalid base URL: {s}", .{ _.detail }),
            ErrorKind.InvalidUrlHost => try unsafe { allocator.dupe(u8, "invalid URL host") },
            ErrorKind.InvalidUrlPort => try unsafe { allocator.dupe(u8, "invalid URL port") },
            ErrorKind.InvalidResponse => try std.fmt.allocPrint(allocator, "invalid response: {s}", .{ _.invalid_response.description() }),
            ErrorKind.TooManyRedirections => try unsafe { allocator.dupe(u8, "too many redirections") },
            ErrorKind.StatusCode => try std.fmt.allocPrint(allocator, "HTTP error status code: {d}", .{ _.status_code }),
            ErrorKind.Json => try std.fmt.allocPrint(allocator, "JSON error: {s}", .{ _.detail }),
            ErrorKind.UrlEncoded => try std.fmt.allocPrint(allocator, "URL-encoded form error: {s}", .{ _.detail }),
            ErrorKind.Tls => try std.fmt.allocPrint(allocator, "TLS error: {s}", .{ _.detail }),
            ErrorKind.InvalidDnsName => try std.fmt.allocPrint(allocator, "invalid DNS name: {s}", .{ _.detail }),
            ErrorKind.InvalidMimeType => try std.fmt.allocPrint(allocator, "invalid MIME type: {s}", .{ _.detail }),
            ErrorKind.TlsDisabled => try unsafe { allocator.dupe(u8, "TLS is not enabled") },
            ErrorKind.EmptyCertStore => try unsafe { allocator.dupe(u8, "empty certificate store") },
        };
    }
}

export {
    InvalidResponseKind,
    ErrorKind,
    AttoErrorSet,
    AttoError,
};
