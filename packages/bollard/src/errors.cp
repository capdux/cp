// Errors for bollard Docker Engine API & BuildKit client.
// Mirrors `crates.io/bollard@0.22.0/src/errors.rs`.

const std = @import("std");

/// Categorized error kinds for all Docker Engine API and client operations.
pub enum BollardErrorKind: u8 {
    None,
    /// Error emitted during client instantiation when `DOCKER_CERT_PATH` / home directory cannot be found.
    NoHomePathError,
    /// Generic error when reading a certificate from the filesystem.
    CertPathError,
    /// Error emitted when multiple keys are found in a certificate file.
    CertMultipleKeys,
    /// Parse error for certificate or private-key input.
    CertParseError,
    /// Error emitted when the client is unable to parse a native PKI cert for SSL.
    NoNativeCertsError,
    /// Generic error emitted by the Docker server with HTTP status code and message.
    DockerResponseServerError,
    /// Error facilitating debugging failed JSON parsing.
    JsonDataError,
    /// Error emitted when failing to parse a Docker API version string.
    APIVersionParseError,
    /// Error emitted when a request times out.
    RequestTimeoutError,
    /// Error emitted mid-stream as part of a successful Docker operation.
    DockerStreamError,
    /// Error emitted as part of a container wait response.
    DockerContainerWaitError,
    /// Error emitted when a session is not provided to the BuildKit engine.
    MissingSessionBuildkitError,
    /// Error emitted when a builder version is not set for BuildKit.
    MissingVersionBuildkitError,
    /// Error emitted when the BuildKit session serving a build fails.
    SessionBuildkitError,
    /// Error emitted when JSON fails to serialize or deserialize.
    JsonSerdeError,
    /// Error emitted when UTF-8 string parsing fails.
    StrParseError,
    /// Error emitted from an I/O error.
    IOError,
    /// Error emitted from a formatting error.
    StrFmtError,
    /// Error emitted from an HTTP client error.
    HttpClientError,
    /// Error emitted from an HTTP response transport error.
    HyperResponseError,
    /// Error emitted when URL-encoding query parameters fails.
    URLEncodedError,
    /// Error encountered when parsing a URL.
    URLParseError,
    /// Error emitted when encoding or parsing a URI.
    InvalidURIError,
    /// Error emitted when a request path contains a `.` or `..` segment.
    InvalidRequestPathError,
    /// Error emitted when encoding URI parts fails.
    InvalidURIPartsError,
    /// Error in the underlying HTTP/SSH/Pipe transport client.
    HyperLegacyError,
    /// Error emitted when connecting to a URI with an unsupported scheme.
    UnsupportedURISchemeError,
    /// Error emitted when the Docker socket file is not found at the expected location.
    SocketNotFoundError,
    /// Error emitted when a Docker context cannot be found on disk.
    DockerContextNotFoundError,
    /// Error emitted when a WebSocket connection fails.
    WebSocketError,
    /// Error emitted when an expected header is not found in the HTTP response.
    HttpHeaderNotFoundError,
    /// Error encountered when converting an HTTP header value to UTF-8 string.
    HttpHeaderToStrError,
    /// Error emitted when failing to decode a base64 string.
    Base64DecodeError,
}

/// Structured error type for bollard operations.
pub struct BollardError {
    pub kind: BollardErrorKind,
    pub message: []const u8,
    pub status_code: u16,
    pub exit_code: i64,
    pub column: usize,
    pub count: usize,
    pub path: []const u8,
    pub owned_message: bool,
    pub owned_path: bool,

    pub static fn ok(): BollardError {
        return BollardError {
            kind: BollardErrorKind.None,
            message: "",
            status_code: 0,
            exit_code: 0,
            column: 0,
            count: 0,
            path: "",
            owned_message: false,
            owned_path: false,
        };
    }

    pub static fn simple(kind: BollardErrorKind, msg: []const u8): BollardError {
        return BollardError {
            kind: kind,
            message: msg,
            status_code: 0,
            exit_code: 0,
            column: 0,
            count: 0,
            path: "",
            owned_message: false,
            owned_path: false,
        };
    }

    pub static fn noHomePath(): BollardError {
        return BollardError.simple(BollardErrorKind.NoHomePathError, "Could not find home directory");
    }

    pub static fn certPath(path: []const u8): BollardError {
        return BollardError {
            kind: BollardErrorKind.CertPathError,
            message: "Cannot open/read certificate with path",
            status_code: 0,
            exit_code: 0,
            column: 0,
            count: 0,
            path: path,
            owned_message: false,
            owned_path: false,
        };
    }

    pub static fn certMultipleKeys(count: usize, path: []const u8): BollardError {
        return BollardError {
            kind: BollardErrorKind.CertMultipleKeys,
            message: "Found multiple keys, expected one",
            status_code: 0,
            exit_code: 0,
            column: 0,
            count: count,
            path: path,
            owned_message: false,
            owned_path: false,
        };
    }

    pub static fn certParse(path: []const u8): BollardError {
        return BollardError {
            kind: BollardErrorKind.CertParseError,
            message: "Could not parse certificate or key",
            status_code: 0,
            exit_code: 0,
            column: 0,
            count: 0,
            path: path,
            owned_message: false,
            owned_path: false,
        };
    }

    pub static fn dockerResponseServer(status_code: u16, message: []const u8): BollardError {
        return BollardError {
            kind: BollardErrorKind.DockerResponseServerError,
            message: message,
            status_code: status_code,
            exit_code: 0,
            column: 0,
            count: 0,
            path: "",
            owned_message: false,
            owned_path: false,
        };
    }

    pub static fn jsonData(message: []const u8, column: usize): BollardError {
        return BollardError {
            kind: BollardErrorKind.JsonDataError,
            message: message,
            status_code: 0,
            exit_code: 0,
            column: column,
            count: 0,
            path: "",
            owned_message: false,
            owned_path: false,
        };
    }

    pub static fn apiVersionParse(): BollardError {
        return BollardError.simple(BollardErrorKind.APIVersionParseError, "Failed to parse API version");
    }

    pub static fn requestTimeout(): BollardError {
        return BollardError.simple(BollardErrorKind.RequestTimeoutError, "Timeout error");
    }

    pub static fn dockerStream(error_msg: []const u8): BollardError {
        return BollardError.simple(BollardErrorKind.DockerStreamError, error_msg);
    }

    pub static fn dockerContainerWait(error_msg: []const u8, code: i64): BollardError {
        return BollardError {
            kind: BollardErrorKind.DockerContainerWaitError,
            message: error_msg,
            status_code: 0,
            exit_code: code,
            column: 0,
            count: 0,
            path: "",
            owned_message: false,
            owned_path: false,
        };
    }

    pub static fn missingSessionBuildkit(): BollardError {
        return BollardError.simple(BollardErrorKind.MissingSessionBuildkitError, "Buildkit requires a unique session");
    }

    pub static fn missingVersionBuildkit(): BollardError {
        return BollardError.simple(BollardErrorKind.MissingVersionBuildkitError, "Buildkit requires a builder version set");
    }

    pub static fn sessionBuildkit(msg: []const u8): BollardError {
        return BollardError.simple(BollardErrorKind.SessionBuildkitError, msg);
    }

    pub static fn invalidRequestPath(path: []const u8): BollardError {
        return BollardError {
            kind: BollardErrorKind.InvalidRequestPathError,
            message: "Request path must not contain `.` or `..` segments",
            status_code: 0,
            exit_code: 0,
            column: 0,
            count: 0,
            path: path,
            owned_message: false,
            owned_path: false,
        };
    }

    pub static fn unsupportedUriScheme(uri: []const u8): BollardError {
        return BollardError {
            kind: BollardErrorKind.UnsupportedURISchemeError,
            message: "URI scheme is not supported",
            status_code: 0,
            exit_code: 0,
            column: 0,
            count: 0,
            path: uri,
            owned_message: false,
            owned_path: false,
        };
    }

    pub static fn socketNotFound(path: []const u8): BollardError {
        return BollardError {
            kind: BollardErrorKind.SocketNotFoundError,
            message: "Socket not found",
            status_code: 0,
            exit_code: 0,
            column: 0,
            count: 0,
            path: path,
            owned_message: false,
            owned_path: false,
        };
    }

    pub static fn dockerContextNotFound(name: []const u8): BollardError {
        return BollardError {
            kind: BollardErrorKind.DockerContextNotFoundError,
            message: "Docker context not found",
            status_code: 0,
            exit_code: 0,
            column: 0,
            count: 0,
            path: name,
            owned_message: false,
            owned_path: false,
        };
    }

    pub static fn httpHeaderNotFound(name: []const u8): BollardError {
        return BollardError {
            kind: BollardErrorKind.HttpHeaderNotFoundError,
            message: "HTTP header not found",
            status_code: 0,
            exit_code: 0,
            column: 0,
            count: 0,
            path: name,
            owned_message: false,
            owned_path: false,
        };
    }

    pub static fn ioError(msg: []const u8): BollardError {
        return BollardError.simple(BollardErrorKind.IOError, msg);
    }

    pub static fn urlParse(msg: []const u8): BollardError {
        return BollardError.simple(BollardErrorKind.URLParseError, msg);
    }

    pub static fn invalidUri(msg: []const u8): BollardError {
        return BollardError.simple(BollardErrorKind.InvalidURIError, msg);
    }

    pub static fn base64Decode(msg: []const u8): BollardError {
        return BollardError.simple(BollardErrorKind.Base64DecodeError, msg);
    }

    pub fn isOk(): bool {
        return _.kind == BollardErrorKind.None;
    }

    pub fn isErr(): bool {
        return _.kind != BollardErrorKind.None;
    }

    pub fn isNotFound(): bool {
        return _.kind == BollardErrorKind.DockerResponseServerError && _.status_code == 404;
    }

    pub fn isConflict(): bool {
        return _.kind == BollardErrorKind.DockerResponseServerError && _.status_code == 409;
    }

    pub fn formatAlloc(alloc: std.mem.Allocator): ![]u8 {
        if (_.kind == BollardErrorKind.DockerResponseServerError) {
            return std.fmt.allocPrint(alloc, "Docker responded with status code {d}: {s}", .{ _.status_code, _.message });
        }
        if (_.kind == BollardErrorKind.InvalidRequestPathError) {
            return std.fmt.allocPrint(alloc, "Request path must not contain `.` or `..` segments: {s}", .{ _.path });
        }
        if (_.kind == BollardErrorKind.DockerContextNotFoundError) {
            return std.fmt.allocPrint(alloc, "Docker context not found: {s}", .{ _.path });
        }
        if (_.kind == BollardErrorKind.UnsupportedURISchemeError) {
            return std.fmt.allocPrint(alloc, "URI scheme is not supported: {s}", .{ _.path });
        }
        if (_.kind == BollardErrorKind.SocketNotFoundError) {
            return std.fmt.allocPrint(alloc, "Socket not found: {s}", .{ _.path });
        }
        if (_.kind == BollardErrorKind.DockerContainerWaitError) {
            return std.fmt.allocPrint(alloc, "Docker container wait error (code {d}): {s}", .{ _.exit_code, _.message });
        }
        if (_.kind == BollardErrorKind.CertMultipleKeys) {
            return std.fmt.allocPrint(alloc, "Found multiple keys ({d}), expected one: {s}", .{ _.count, _.path });
        }
        if (_.path.len > 0) {
            return std.fmt.allocPrint(alloc, "{s}: {s}", .{ _.message, _.path });
        }
        return unsafe { alloc.dupe(u8, _.message) };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned_message && _.message.len > 0) {
            unsafe { alloc.free(_.message); }
        }
        if (_.owned_path && _.path.len > 0) {
            unsafe { alloc.free(_.path); }
        }
        _.message = "";
        _.path = "";
        _.owned_message = false;
        _.owned_path = false;
    }
}

/// Alias matching upstream `bollard::errors::Error`.
pub type Error = BollardError;
