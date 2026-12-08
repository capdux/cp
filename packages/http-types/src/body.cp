// HTTP message `Body` and `Trailers` (HTTP/1.1 chunked & HTTP/2 trailer headers).
// Ported 1:1 from crates.io/http-types@2.12.0 src/body.rs & src/trailers.rs.

import { Mime, MIME_BYTE_STREAM, MIME_PLAIN, MIME_JSON, MIME_FORM } from "./mime.cp";
import { Headers } from "./headers.cp";

const std = @import("std");

// ============================================================================
// Body
// ============================================================================

/// Represents the body of an HTTP `Request` or `Response` (`http_types::Body`).
///
/// Supports empty bodies, owned byte buffers, UTF-8 strings, JSON/form payloads,
/// incremental cursor reading (`read`), and MIME type metadata.
pub struct Body {
    pub buf: std.ArrayList(u8),
    pub read_pos: usize,
    pub mime_type: Mime?,
    pub known_len: usize?,
    pub allocator: std.mem.Allocator,

    /// Create a new empty `Body` (`Body::empty`).
    pub static fn empty(allocator: std.mem.Allocator): Body {
        return Body {
            buf: std.ArrayList(u8).empty,
            read_pos: 0,
            mime_type: null,
            known_len: 0,
            allocator: allocator,
        };
    }

    /// Create a `Body` from raw bytes with `application/octet-stream` MIME type (`Body::from_bytes`).
    pub static fn fromBytes(allocator: std.mem.Allocator, bytes: []const u8): !Body {
        let b = Body.empty(allocator);
        errdefer b.deinit();
        try b.buf.appendSlice(allocator, bytes);
        b.known_len = bytes.len;
        b.mime_type = Mime.parse(allocator, MIME_BYTE_STREAM);
        return b;
    }

    /// Create a `Body` from a UTF-8 string with `text/plain;charset=utf-8` MIME type (`Body::from_string`).
    pub static fn fromString(allocator: std.mem.Allocator, text: []const u8): !Body {
        let b = Body.empty(allocator);
        errdefer b.deinit();
        try b.buf.appendSlice(allocator, text);
        b.known_len = text.len;
        b.mime_type = Mime.parse(allocator, MIME_PLAIN);
        return b;
    }

    /// Create a `Body` from a serialized JSON string with `application/json` MIME type (`Body::from_json`).
    pub static fn fromJsonStr(allocator: std.mem.Allocator, json_text: []const u8): !Body {
        let b = Body.empty(allocator);
        errdefer b.deinit();
        try b.buf.appendSlice(allocator, json_text);
        b.known_len = json_text.len;
        b.mime_type = Mime.parse(allocator, MIME_JSON);
        return b;
    }

    /// Create a `Body` from a URL-encoded form string with `application/x-www-form-urlencoded` MIME type.
    pub static fn fromFormStr(allocator: std.mem.Allocator, form_text: []const u8): !Body {
        let b = Body.empty(allocator);
        errdefer b.deinit();
        try b.buf.appendSlice(allocator, form_text);
        b.known_len = form_text.len;
        b.mime_type = Mime.parse(allocator, MIME_FORM);
        return b;
    }

    /// Release all memory owned by this `Body`.
    pub fn deinit(*_) {
        _.buf.deinit(_.allocator);
        if (_.mime_type != null) {
            _.mime_type.?.deinit();
            _.mime_type = null;
        }
    }

    /// Return the known length in bytes (`Body::len`).
    pub fn len(): usize? {
        return _.known_len;
    }

    /// Returns `true` if the body has zero bytes (`Body::is_empty`).
    pub fn isEmpty(): bool {
        return _.buf.items.len == 0;
    }

    /// Return the current MIME type of this body, if set (`Body::mime`).
    pub fn mime(*_): (*const Mime)? {
        if (_.mime_type == null) return null;
        return &_.mime_type.?;
    }

    /// Set the MIME type of this body (`Body::set_mime`).
    pub fn setMime(*_, m: Mime) {
        if (_.mime_type != null) {
            _.mime_type.?.deinit();
        }
        _.mime_type = m;
    }

    /// Parse and set the MIME type of this body from a string slice.
    pub fn setMimeStr(*_, raw: []const u8): bool {
        const m = Mime.parse(_.allocator, raw) orelse return false;
        _.setMime(m);
        return true;
    }

    /// Borrow the full byte contents of this body.
    pub fn asBytes(): []const u8 {
        return _.buf.items;
    }

    /// Borrow the remaining unread byte contents of this body.
    pub fn remainingBytes(): []const u8 {
        if (_.read_pos >= _.buf.items.len) return "";
        return _.buf.items[_.read_pos.._.buf.items.len];
    }

    /// Read up to `dst.len` unread bytes into `dst`, advancing the read cursor.
    /// Returns the number of bytes read (`0` at EOF).
    pub fn read(*_, dst: []u8): usize {
        if (_.read_pos >= _.buf.items.len) return 0;
        const avail = _.buf.items.len - _.read_pos;
        const n = if (avail < dst.len) avail else dst.len;
        for (i of 0..n) {
            dst[i] = _.buf.items[_.read_pos + i];
        }
        _.read_pos += n;
        return n;
    }

    /// Reset the incremental read cursor back to byte 0.
    pub fn rewind(*_) {
        _.read_pos = 0;
    }

    /// Append additional bytes to the body buffer.
    pub fn appendBytes(*_, chunk: []const u8): !void {
        try _.buf.appendSlice(_.allocator, chunk);
        _.known_len = _.buf.items.len;
    }

    /// Consume and take ownership of the underlying bytes as a newly owned slice (`Body::into_bytes`).
    pub fn intoBytes(*_): ![]u8 {
        const owned = try _.buf.toOwnedSlice(_.allocator);
        _.read_pos = 0;
        _.known_len = 0;
        return owned;
    }

    /// Clone this `Body` including its bytes and MIME type.
    pub fn clone(allocator: std.mem.Allocator): !Body {
        let b = Body.empty(allocator);
        errdefer b.deinit();
        try b.buf.appendSlice(allocator, _.buf.items);
        b.read_pos = _.read_pos;
        b.known_len = _.known_len;
        if (_.mime_type != null) {
            b.mime_type = try _.mime_type.?.clone(allocator);
        }
        return b;
    }
}

// ============================================================================
// Trailers (from src/trailers.rs)
// ============================================================================

/// HTTP trailing headers sent after a chunked HTTP/1.1 body or HTTP/2 DATA stream
/// (`http_types::Trailers`).
pub struct Trailers {
    pub headers: Headers,

    pub static fn init(allocator: std.mem.Allocator): Trailers {
        return Trailers { headers: Headers.init(allocator) };
    }

    pub fn deinit(*_) {
        _.headers.deinit();
    }

    /// Insert a trailer header, replacing any existing value.
    pub fn insert(*_, name: []const u8, value: []const u8): !bool {
        return _.headers.insert(name, value);
    }

    /// Append a trailer header value.
    pub fn append(*_, name: []const u8, value: []const u8): !bool {
        return _.headers.append(name, value);
    }

    /// Get the last value of a trailer header.
    pub fn getStr(name: []const u8): ([]const u8)? {
        return _.headers.getStr(name);
    }

    /// Remove a trailer header by name.
    pub fn remove(*_, name: []const u8): bool {
        return _.headers.remove(name);
    }

    /// Number of distinct trailer header names.
    pub fn len(): usize {
        return _.headers.len();
    }

    /// Returns `true` if no trailers have been set.
    pub fn isEmpty(): bool {
        return _.headers.isEmpty();
    }
}
