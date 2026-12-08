// Source: crates.io/attohttpc@0.32.0 (https://github.com/sbstp/attohttpc, MPL-2.0) | Upstream LOC: 4702 -> CP LOC: 3787 (80.5%)
//
// Lightweight synchronous HTTP/1.1 client library (`attohttpc` v0.32.0).
// Includes RequestBuilder, Session, PreparedRequest, Response, ChunkedDecoder,
// MultipartBuilder, ProxySettings (with NO_PROXY & CONNECT), Charset decoding, and Happy Eyeballs.

const std = @import("std");
import { Method } from "./headers.cp";
import { RequestBuilder } from "./request.cp";

export {
    InvalidResponseKind,
    ErrorKind,
    AttoErrorSet,
    AttoError,
} from "./error.cp";

export {
    Charset,
    charsetName,
    parseCharsetLabel,
    extractCharsetFromContentType,
    BomDetection,
    detectBom,
    decodeToUtf8Alloc,
} from "./charsets.cp";

export {
    Method,
    StatusCode,
    HEADER_ACCEPT,
    HEADER_ACCEPT_ENCODING,
    HEADER_AUTHORIZATION,
    HEADER_CACHE_CONTROL,
    HEADER_CONNECTION,
    HEADER_CONTENT_ENCODING,
    HEADER_CONTENT_LENGTH,
    HEADER_CONTENT_TYPE,
    HEADER_COOKIE,
    HEADER_HOST,
    HEADER_LOCATION,
    HEADER_PROXY_AUTHORIZATION,
    HEADER_REFERER,
    HEADER_SET_COOKIE,
    HEADER_TRANSFER_ENCODING,
    HEADER_USER_AGENT,
    HeaderEntry,
    HeaderMap,
    containsIgnoreCase,
} from "./headers.cp";

export {
    ParsedUrl,
    formUrlEncodeAlloc,
    FormPair,
    encodeFormPairsAlloc,
} from "./url_util.cp";

export {
    Ipv4Addr,
    matchesNoProxyRule,
    ProxySettings,
    ProxySettingsBuilder,
    buildConnectRequestAlloc,
    parseConnectResponse,
} from "./proxy.cp";

export {
    MultipartFile,
    isValidMimeType,
    MultipartPartKind,
    MultipartPart,
    Multipart,
    MultipartBuilder,
} from "./multipart.cp";

export {
    ChunkedDecoder,
    encodeChunkedAlloc,
    ResponseReader,
    TextReader,
    Response,
} from "./parsing.cp";

export {
    DEFAULT_USER_AGENT,
    DEFAULT_MAX_REDIRECTIONS,
    BaseSettings,
    BodyKind,
    RequestBody,
    RequestInspector,
    PreparedRequest,
    OwnedParam,
    RequestBuilder,
    Session,
} from "./request.cp";

export {
    IpFamily,
    SocketCandidate,
    happyEyeballsInterleaveAlloc,
    TlsBackend,
    TlsConfig,
    ExchangeFn,
    executePrepared,
} from "./streams.cp";

export {
    DEFAULT_BUF_SIZE,
    MAX_HEADER_BYTES,
    ReadBuffer,
    BodyMode,
    ChunkPhase,
    BodyReader,
} from "./buffers.cp";

export {
    ContentEncoding,
    parseContentEncoding,
    contentEncodingName,
    crc32,
    adler32,
    GzipHeader,
    parseGzipHeader,
    inflateStoredAlloc,
    encodeGzipStoredAlloc,
    decodeGzipStoredAlloc,
    CompressedReader,
} from "./compression.cp";

export {
    FieldEmitPhase,
    PreparedField,
    LazyMultipartReader,
} from "./lazy_multipart.cp";

export {
    Cookie,
    CookieJar,
    CacheControl,
} from "./cookie_jar.cp";

/// Create a new `RequestBuilder` with HTTP `GET`.
pub fn get(allocator: std.mem.Allocator, base_url: []const u8): !RequestBuilder {
    return RequestBuilder.init(allocator, Method.GET, base_url);
}

/// Create a new `RequestBuilder` with HTTP `POST`.
pub fn post(allocator: std.mem.Allocator, base_url: []const u8): !RequestBuilder {
    return RequestBuilder.init(allocator, Method.POST, base_url);
}

/// Create a new `RequestBuilder` with HTTP `PUT`.
pub fn put(allocator: std.mem.Allocator, base_url: []const u8): !RequestBuilder {
    return RequestBuilder.init(allocator, Method.PUT, base_url);
}

/// Create a new `RequestBuilder` with HTTP `DELETE`.
pub fn delete(allocator: std.mem.Allocator, base_url: []const u8): !RequestBuilder {
    return RequestBuilder.init(allocator, Method.DELETE, base_url);
}

/// Create a new `RequestBuilder` with HTTP `PATCH`.
pub fn patch(allocator: std.mem.Allocator, base_url: []const u8): !RequestBuilder {
    return RequestBuilder.init(allocator, Method.PATCH, base_url);
}

/// Create a new `RequestBuilder` with HTTP `HEAD`.
pub fn head(allocator: std.mem.Allocator, base_url: []const u8): !RequestBuilder {
    return RequestBuilder.init(allocator, Method.HEAD, base_url);
}

/// Create a new `RequestBuilder` with HTTP `OPTIONS`.
pub fn options(allocator: std.mem.Allocator, base_url: []const u8): !RequestBuilder {
    return RequestBuilder.init(allocator, Method.OPTIONS, base_url);
}

/// Create a new `RequestBuilder` with HTTP `CONNECT`.
pub fn connect(allocator: std.mem.Allocator, base_url: []const u8): !RequestBuilder {
    return RequestBuilder.init(allocator, Method.CONNECT, base_url);
}

/// Create a new `RequestBuilder` with HTTP `TRACE`.
pub fn trace(allocator: std.mem.Allocator, base_url: []const u8): !RequestBuilder {
    return RequestBuilder.init(allocator, Method.TRACE, base_url);
}
