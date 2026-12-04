// Source: crates.io/h2 (https://github.com/hyperium/h2)
// HTTP/2 HEADERS, PUSH_PROMISE, and CONTINUATION frames (`h2::frame::headers`).
// Includes migrated `check_size!`, `set_pseudo!`, and `pseudo_size!` macros.

import {
    HEADER_LEN,
    FrameError,
    Head,
    Kind,
    StreamId,
    putBeU32,
    stripPadding,
    unpackOctets4,
} from "./frame_core.cp";
import { StreamDependency } from "./frame_control.cp";
import { Protocol } from "./error.cp";
import {
    HPACK_ENTRY_OVERHEAD,
    Header,
    HeaderKind,
    HeaderMap,
    hpackEqBytes,
} from "./hpack_header.cp";
import {
    Decoder,
    DecoderError,
    decoderDecodeBlock,
} from "./hpack_decoder.cp";
import {
    Encoder,
    encoderEncodeBlock,
} from "./hpack_encoder.cp";

/// Compile-time feature gate mirroring Cargo `unstable` feature.
const FEATURE_UNSTABLE: bool = true;

/// HEADERS flag `END_STREAM` (`0x1`).
pub const HEADERS_FLAG_END_STREAM: u8 = 0x1;
/// HEADERS / PUSH_PROMISE / CONTINUATION flag `END_HEADERS` (`0x4`).
pub const HEADERS_FLAG_END_HEADERS: u8 = 0x4;
/// HEADERS / PUSH_PROMISE flag `PADDED` (`0x8`).
pub const HEADERS_FLAG_PADDED: u8 = 0x8;
/// HEADERS flag `PRIORITY` (`0x20`).
pub const HEADERS_FLAG_PRIORITY: u8 = 0x20;
/// Mask of all defined HEADERS flags.
pub const HEADERS_FLAG_ALL: u8 = HEADERS_FLAG_END_STREAM | HEADERS_FLAG_END_HEADERS | HEADERS_FLAG_PADDED | HEADERS_FLAG_PRIORITY;
/// Mask of all defined PUSH_PROMISE flags.
pub const PUSH_PROMISE_FLAG_ALL: u8 = HEADERS_FLAG_END_HEADERS | HEADERS_FLAG_PADDED;
/// Mask of all defined CONTINUATION flags.
pub const CONTINUATION_FLAG_ALL: u8 = HEADERS_FLAG_END_HEADERS;

/// Default maximum decoded header list size (`16 MiB` soft cap if unconfigured).
pub const DEFAULT_MAX_HEADER_LIST_SIZE: usize = 16384;

/// Parses an ASCII decimal `u64` (e.g., `content-length` header value).
/// Mirrors `h2::frame::headers::parse_u64`.
pub fn parseU64(src: []const u8): u64? {
    if (src.len == 0) {
        return null;
    }
    let val: u64 = 0;
    let i: usize = 0;
    while (i < src.len) {
        const b = src[i];
        if (b < 48 || b > 57) {
            return null;
        }
        const digit = (b - 48) as u64;
        const max_div10: u64 = 1844674407370955161;
        if (val > max_div10) {
            return null;
        }
        val = val * 10;
        if (val > (0xFFFF_FFFF_FFFF_FFFF as u64) - digit) {
            return null;
        }
        val += digit;
        i += 1;
    }
    return val;
}

/// Validates a 3-digit HTTP status code string (`100..=999`) and returns its `u16` value.
pub fn parseStatusCode(src: []const u8): u16? {
    if (src.len != 3) {
        return null;
    }
    if (src[0] < 49 || src[0] > 57) {
        return null;
    }
    if (src[1] < 48 || src[1] > 57 || src[2] < 48 || src[2] > 57) {
        return null;
    }
    const d0 = (src[0] - 48) as u16;
    const d1 = (src[1] - 48) as u16;
    const d2 = (src[2] - 48) as u16;
    return d0 * 100 + d1 * 10 + d2;
}

/// HTTP/2 pseudo-header fields extracted from a `HEADERS` or `PUSH_PROMISE` block (`h2::frame::Pseudo`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct Pseudo {
    /// `:method` pseudo-header (requests).
    pub method: string? = null;
    /// `:scheme` pseudo-header (requests).
    pub scheme: string? = null;
    /// `:authority` pseudo-header (requests).
    pub authority: string? = null;
    /// `:path` pseudo-header (requests).
    pub path: string? = null;
    /// `:protocol` pseudo-header (RFC 8441 Extended CONNECT).
    pub protocol: Protocol? = null;
    /// `:status` pseudo-header (responses, 3-digit status code).
    pub status: u16? = null;

    /// Returns an empty `Pseudo` with all fields unset.
    pub static fn empty(): Pseudo {
        return Pseudo{
            method: null,
            scheme: null,
            authority: null,
            path: null,
            protocol: null,
            status: null,
        };
    }

    /// Constructs request pseudo-headers (`method`, `scheme`, `authority`, `path`, optional `protocol`).
    pub static fn request(method: string, scheme: string?, authority: string?, path: string?, protocol: Protocol?): Pseudo {
        return Pseudo{
            method: method,
            scheme: scheme,
            authority: authority,
            path: path,
            protocol: protocol,
            status: null,
        };
    }

    /// Constructs response pseudo-headers with HTTP status code `code`.
    pub static fn response(code: u16): Pseudo {
        return Pseudo{
            method: null,
            scheme: null,
            authority: null,
            path: null,
            protocol: null,
            status: code,
        };
    }

    /// Returns true if this is an informational (`1xx`) response.
    pub fn isInformational(): bool {
        if (s := _.status) {
            return s >= 100 && s < 200;
        }
        return false;
    }

    /// Returns true if `:method` is `HEAD`.
    pub fn isHeadMethod(): bool {
        if (m := _.method) {
            return hpackEqBytes(m, "HEAD");
        }
        return false;
    }

    /// Returns true if `:method` is `CONNECT`.
    pub fn isConnectMethod(): bool {
        if (m := _.method) {
            return hpackEqBytes(m, "CONNECT");
        }
        return false;
    }

    /// Returns true if no pseudo-headers are set (e.g., trailers).
    pub fn isEmpty(): bool {
        if (_ := _.method) { return false; }
        if (_ := _.scheme) { return false; }
        if (_ := _.authority) { return false; }
        if (_ := _.path) { return false; }
        if (_ := _.protocol) { return false; }
        if (_ := _.status) { return false; }
        return true;
    }

    /// Migrated from Rust `macro_rules! pseudo_size!` (`src/frame/headers.rs:1013`).
    ///
    /// Computes the RFC 7541 header list byte size contributed by all present pseudo-headers.
    pub fn headerListSize(): usize {
        let total: usize = 0;
        if (m := _.method) {
            total += pseudoFieldSize(":method", m);
        }
        if (s := _.scheme) {
            total += pseudoFieldSize(":scheme", s);
        }
        if (a := _.authority) {
            total += pseudoFieldSize(":authority", a);
        }
        if (p := _.path) {
            total += pseudoFieldSize(":path", p);
        }
        if (pr := _.protocol) {
            total += pseudoFieldSize(":protocol", pr.asStr());
        }
        if (_ := _.status) {
            total += pseudoFieldSize(":status", "200");
        }
        return total;
    }
}

/// Migrated from Rust `macro_rules! pseudo_size!` (`src/frame/headers.rs:1013`).
///
/// Returns the RFC 7541 Section 4.1 size contribution of a single pseudo-header (`name.len + val.len + 32`).
pub fn pseudoFieldSize(name: string, val: string): usize {
    return name.len + val.len + HPACK_ENTRY_OVERHEAD;
}

/// Result of checking header list size limits (migrated from `macro_rules! check_size!`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum HeaderListSizeCheck {
    /// Within configured `max_header_list_size`.
    Ok,
    /// Exceeded `max_header_list_size` but within hard cap (triggers soft `431` / `HeaderListTooLarge`).
    TooLarge,
    /// Exceeded hard cap (`max_header_list_size * 2`, triggers immediate `HeaderListWayTooLarge` connection error).
    WayTooLarge,
}

/// Migrated from Rust `macro_rules! check_size!` (`src/frame/headers.rs:875`).
///
/// Updates running `header_list_size` by `added` and evaluates against `max_size`.
pub fn checkHeaderListSize(current_size: *usize, added: usize, max_size: usize): HeaderListSizeCheck {
    current_size.* += added;
    if (current_size.* > max_size) {
        const hard_limit = max_size + (max_size / 2) + 16384;
        if (current_size.* > hard_limit) {
            return HeaderListSizeCheck.WayTooLarge;
        }
        return HeaderListSizeCheck.TooLarge;
    }
    return HeaderListSizeCheck.Ok;
}

/// Migrated from Rust `macro_rules! set_pseudo!` (`src/frame/headers.rs:891`).
///
/// Sets a pseudo-header slot on `pseudo`, rejecting duplicate pseudo-headers or pseudo-headers
/// appearing after regular headers (`is_regular_seen == true`).
pub fn setPseudoField(pseudo: *Pseudo, kind: HeaderKind, val: string, is_regular_seen: bool): bool {
    if (is_regular_seen) {
        return false;
    }
    match (kind) {
        HeaderKind.Method => {
            if (_ := pseudo.method) { return false; }
            pseudo.method = val;
            return true;
        }
        HeaderKind.Scheme => {
            if (_ := pseudo.scheme) { return false; }
            pseudo.scheme = val;
            return true;
        }
        HeaderKind.Authority => {
            if (_ := pseudo.authority) { return false; }
            pseudo.authority = val;
            return true;
        }
        HeaderKind.Path => {
            if (_ := pseudo.path) { return false; }
            pseudo.path = val;
            return true;
        }
        HeaderKind.Protocol => {
            if (_ := pseudo.protocol) { return false; }
            pseudo.protocol = Protocol.fromStr(val);
            return true;
        }
        HeaderKind.Status => {
            if (_ := pseudo.status) { return false; }
            if (code := parseStatusCode(val)) {
                pseudo.status = code;
                return true;
            }
            return false;
        }
        HeaderKind.Field => return false;
    }
}

/// Flags bitfield for HTTP/2 `HEADERS` frames.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct HeadersFlag {
    /// Masked flags byte.
    pub bits: u8 = 0;

    /// Returns default flags (`END_HEADERS` set).
    pub static fn default(): HeadersFlag {
        return HeadersFlag{ bits: HEADERS_FLAG_END_HEADERS };
    }

    /// Returns empty flags (`0`).
    pub static fn empty(): HeadersFlag {
        return HeadersFlag{ bits: 0 };
    }

    /// Loads `HeadersFlag` from a raw wire byte.
    pub static fn load(raw: u8): HeadersFlag {
        return HeadersFlag{ bits: raw & HEADERS_FLAG_ALL };
    }

    /// Returns true if `END_STREAM` is set.
    pub fn isEndStream(): bool {
        return (_.bits & HEADERS_FLAG_END_STREAM) != 0;
    }

    /// Sets `END_STREAM`.
    pub fn setEndStream(*_) {
        _.bits = _.bits | HEADERS_FLAG_END_STREAM;
    }

    /// Clears `END_STREAM`.
    pub fn unsetEndStream(*_) {
        _.bits = _.bits & (0xFF ^ HEADERS_FLAG_END_STREAM);
    }

    /// Returns true if `END_HEADERS` is set.
    pub fn isEndHeaders(): bool {
        return (_.bits & HEADERS_FLAG_END_HEADERS) != 0;
    }

    /// Sets `END_HEADERS`.
    pub fn setEndHeaders(*_) {
        _.bits = _.bits | HEADERS_FLAG_END_HEADERS;
    }

    /// Clears `END_HEADERS`.
    pub fn unsetEndHeaders(*_) {
        _.bits = _.bits & (0xFF ^ HEADERS_FLAG_END_HEADERS);
    }

    /// Returns true if `PADDED` is set.
    pub fn isPadded(): bool {
        return (_.bits & HEADERS_FLAG_PADDED) != 0;
    }

    /// Returns true if `PRIORITY` is set.
    pub fn isPriority(): bool {
        return (_.bits & HEADERS_FLAG_PRIORITY) != 0;
    }

    /// Sets `PRIORITY`.
    pub fn setPriority(*_) {
        _.bits = _.bits | HEADERS_FLAG_PRIORITY;
    }

    /// Returns raw flags byte.
    pub fn asU8(): u8 {
        return _.bits;
    }
}

/// Flags bitfield for HTTP/2 `PUSH_PROMISE` frames.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct PushPromiseFlag {
    /// Masked flags byte.
    pub bits: u8 = 0;

    /// Returns default flags (`END_HEADERS` set).
    pub static fn default(): PushPromiseFlag {
        return PushPromiseFlag{ bits: HEADERS_FLAG_END_HEADERS };
    }

    /// Loads `PushPromiseFlag` from a raw wire byte.
    pub static fn load(raw: u8): PushPromiseFlag {
        return PushPromiseFlag{ bits: raw & PUSH_PROMISE_FLAG_ALL };
    }

    /// Returns true if `END_HEADERS` is set.
    pub fn isEndHeaders(): bool {
        return (_.bits & HEADERS_FLAG_END_HEADERS) != 0;
    }

    /// Sets `END_HEADERS`.
    pub fn setEndHeaders(*_) {
        _.bits = _.bits | HEADERS_FLAG_END_HEADERS;
    }

    /// Returns true if `PADDED` is set.
    pub fn isPadded(): bool {
        return (_.bits & HEADERS_FLAG_PADDED) != 0;
    }

    /// Returns raw flags byte.
    pub fn asU8(): u8 {
        return _.bits;
    }
}

/// Flags bitfield for HTTP/2 `CONTINUATION` frames.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ContinuationFlag {
    /// Masked flags byte.
    pub bits: u8 = 0;

    /// Loads `ContinuationFlag` from raw wire byte.
    pub static fn load(raw: u8): ContinuationFlag {
        return ContinuationFlag{ bits: raw & CONTINUATION_FLAG_ALL };
    }

    /// Returns true if `END_HEADERS` is set.
    pub fn isEndHeaders(): bool {
        return (_.bits & HEADERS_FLAG_END_HEADERS) != 0;
    }

    /// Sets `END_HEADERS`.
    pub fn setEndHeaders(*_) {
        _.bits = _.bits | HEADERS_FLAG_END_HEADERS;
    }

    /// Returns raw flags byte.
    pub fn asU8(): u8 {
        return _.bits;
    }
}

/// Decoded HTTP/2 header block containing pseudo-headers and regular fields (`HeaderBlock`).
@[Copy, Clone, Debug]
pub struct HeaderBlock {
    /// Extracted HTTP/2 pseudo-headers.
    pub pseudo: Pseudo = Pseudo{
        method: null,
        scheme: null,
        authority: null,
        path: null,
        protocol: null,
        status: null,
    };
    /// Regular HTTP headers.
    pub fields: HeaderMap;
    /// True if decoded header list exceeded soft `max_header_list_size`.
    pub is_over_size: bool = false;
    /// Computed total RFC 7541 header list byte size.
    pub header_list_size: usize = 0;

    /// Creates an empty `HeaderBlock`.
    pub static fn empty(): HeaderBlock {
        return HeaderBlock{
            pseudo: Pseudo.empty(),
            fields: HeaderMap.new(),
            is_over_size: false,
            header_list_size: 0,
        };
    }

    /// Decodes an HPACK-encoded byte block into a [`HeaderBlock`], enforcing `max_header_list_size`.
    pub static fn load(src: []const u8, max_header_list_size: usize, decoder: *Decoder): HeaderBlockLoadResult {
        let raw_headers = HeaderMap.new();
        const dres = decoderDecodeBlock(decoder, src, &raw_headers);
        if (!dres.ok) {
            return HeaderBlockLoadResult{
                block: HeaderBlock.empty(),
                ok: false,
                err: FrameError.HpackError,
            };
        }

        let block = HeaderBlock.empty();
        let regular_seen = false;
        let running_size: usize = 0;

        let i: usize = 0;
        while (i < raw_headers.count) {
            const h = raw_headers.entries[i];
            const sz_check = checkHeaderListSize(&running_size, h.len(), max_header_list_size);
            match (sz_check) {
                HeaderListSizeCheck.WayTooLarge => {
                    return HeaderBlockLoadResult{
                        block: HeaderBlock.empty(),
                        ok: false,
                        err: FrameError.HeaderListWayTooLarge,
                    };
                }
                HeaderListSizeCheck.TooLarge => {
                    block.is_over_size = true;
                }
                HeaderListSizeCheck.Ok => {}
            }

            if (h.isPseudo()) {
                if (!setPseudoField(&block.pseudo, h.header_kind, h.field_value, regular_seen)) {
                    return HeaderBlockLoadResult{
                        block: HeaderBlock.empty(),
                        ok: false,
                        err: FrameError.MalformedMessage,
                    };
                }
            } else {
                regular_seen = true;
                * = block.fields.appendHeader(h);
            }
            i += 1;
        }

        block.header_list_size = running_size;
        return HeaderBlockLoadResult{
            block: block,
            ok: true,
            err: FrameError.MalformedMessage,
        };
    }

    /// Encodes this `HeaderBlock` (pseudo-headers first, then regular fields) using `enc`.
    pub fn encodeInto(enc: *Encoder, dst: []u8): usize {
        let all = HeaderMap.new();
        if (m := _.pseudo.method) { * = all.appendHeader(Header.method(m)); }
        if (s := _.pseudo.scheme) { * = all.appendHeader(Header.scheme(s)); }
        if (a := _.pseudo.authority) { * = all.appendHeader(Header.authority(a)); }
        if (p := _.pseudo.path) { * = all.appendHeader(Header.path(p)); }
        if (pr := _.pseudo.protocol) { * = all.appendHeader(Header.protocol(pr)); }
        if (st := _.pseudo.status) {
            let status_buf: [3]u8 = [
                (48 + (st / 100) % 10) as u8,
                (48 + (st / 10) % 10) as u8,
                (48 + (st % 10)) as u8,
            ];
            * = all.appendHeader(Header.status(status_buf[0..3]));
        }
        let i: usize = 0;
        while (i < _.fields.count) {
            * = all.appendHeader(_.fields.entries[i]);
            i += 1;
        }
        const eres = encoderEncodeBlock(enc, all, dst);
        if (!eres.ok) {
            return 0;
        }
        return eres.written;
    }
}

/// Result of decoding a [`HeaderBlock`].
@[Copy, Clone, Debug]
pub struct HeaderBlockLoadResult {
    /// Decoded header block when `ok` is true.
    pub block: HeaderBlock;
    /// True if decoding succeeded.
    pub ok: bool = false;
    /// Frame error when `ok` is false.
    pub err: FrameError = FrameError.MalformedMessage;
}

/// HTTP/2 `HEADERS` frame (RFC 9113 Section 6.2).
@[Copy, Clone, Debug]
pub struct Headers {
    /// Non-zero stream identifier.
    pub stream_id: StreamId = StreamId{ raw: 0 };
    /// Decoded pseudo-headers and regular header fields.
    pub header_block: HeaderBlock;
    /// Optional stream dependency (`PRIORITY` flag).
    pub stream_dep: StreamDependency? = null;
    /// Frame flags (`END_STREAM`, `END_HEADERS`, `PADDED`, `PRIORITY`).
    pub flags: HeadersFlag = HeadersFlag{ bits: HEADERS_FLAG_END_HEADERS };

    /// Creates a new `HEADERS` frame.
    pub static fn new(sid: StreamId, pseudo: Pseudo, fields: HeaderMap): Headers {
        let blk = HeaderBlock.empty();
        blk.pseudo = pseudo;
        blk.fields = fields;
        return Headers{
            stream_id: sid,
            header_block: blk,
            stream_dep: null,
            flags: HeadersFlag.default(),
        };
    }

    /// Creates a trailers-only `HEADERS` frame (with `END_STREAM` and `END_HEADERS` set).
    pub static fn trailers(sid: StreamId, fields: HeaderMap): Headers {
        let fl = HeadersFlag.default();
        fl.setEndStream();
        let blk = HeaderBlock.empty();
        blk.fields = fields;
        return Headers{
            stream_id: sid,
            header_block: blk,
            stream_dep: null,
            flags: fl,
        };
    }

    /// Loads a `HEADERS` frame from `frame_head`, raw wire `payload`, and `decoder`.
    pub static fn load(frame_head: Head, payload: []const u8, max_header_list_size: usize, decoder: *Decoder): HeadersLoadResult {
        if (frame_head.streamId().isZero()) {
            return HeadersLoadResult{
                frame: Headers.new(StreamId.zero(), Pseudo.empty(), HeaderMap.new()),
                ok: false,
                err: FrameError.InvalidStreamId,
            };
        }
        const fl = HeadersFlag.load(frame_head.flag());
        let start: usize = 0;
        let end: usize = payload.len;

        if (fl.isPadded()) {
            const stripped = stripPadding(payload);
            if (!stripped.ok) {
                return HeadersLoadResult{
                    frame: Headers.new(StreamId.zero(), Pseudo.empty(), HeaderMap.new()),
                    ok: false,
                    err: stripped.err,
                };
            }
            start = stripped.data_start;
            end = stripped.data_end;
        }

        let dep: StreamDependency? = null;
        if (fl.isPriority()) {
            if (end - start < 5) {
                return HeadersLoadResult{
                    frame: Headers.new(StreamId.zero(), Pseudo.empty(), HeaderMap.new()),
                    ok: false,
                    err: FrameError.InvalidPayloadLength,
                };
            }
            const dep_res = StreamDependency.load(payload[start..(start + 5)]);
            if (!dep_res.ok) {
                return HeadersLoadResult{
                    frame: Headers.new(StreamId.zero(), Pseudo.empty(), HeaderMap.new()),
                    ok: false,
                    err: dep_res.err,
                };
            }
            if (dep_res.dep.dependencyId().eq(frame_head.streamId())) {
                return HeadersLoadResult{
                    frame: Headers.new(StreamId.zero(), Pseudo.empty(), HeaderMap.new()),
                    ok: false,
                    err: FrameError.InvalidDependencyId,
                };
            }
            dep = dep_res.dep;
            start += 5;
        }

        const blk_res = HeaderBlock.load(payload[start..end], max_header_list_size, decoder);
        if (!blk_res.ok) {
            return HeadersLoadResult{
                frame: Headers.new(StreamId.zero(), Pseudo.empty(), HeaderMap.new()),
                ok: false,
                err: blk_res.err,
            };
        }

        return HeadersLoadResult{
            frame: Headers{
                stream_id: frame_head.streamId(),
                header_block: blk_res.block,
                stream_dep: dep,
                flags: fl,
            },
            ok: true,
            err: FrameError.MalformedMessage,
        };
    }

    /// Returns the stream identifier.
    pub fn streamId(): StreamId {
        return _.stream_id;
    }

    /// Returns true if `END_STREAM` is set.
    pub fn isEndStream(): bool {
        return _.flags.isEndStream();
    }

    /// Sets `END_STREAM`.
    pub fn setEndStream(*_) {
        _.flags.setEndStream();
    }

    /// Returns true if `END_HEADERS` is set.
    pub fn isEndHeaders(): bool {
        return _.flags.isEndHeaders();
    }

    /// Sets `END_HEADERS`.
    pub fn setEndHeaders(*_) {
        _.flags.setEndHeaders();
    }

    /// Returns true if the decoded header list exceeded the soft `max_header_list_size`.
    pub fn isOverSize(): bool {
        return _.header_block.is_over_size;
    }

    /// Returns true if this is an informational (`1xx`) response header block.
    pub fn isInformational(): bool {
        return _.header_block.pseudo.isInformational();
    }

    /// Encodes this `HEADERS` frame (splitting into `CONTINUATION` frames if > `max_frame_size`) into `dst`.
    pub fn encode(enc: *Encoder, max_frame_size: usize, dst: []u8, offset: usize): usize {
        let hpack_buf: [8192]u8 = [0; 8192];
        const hpack_len = _.header_block.encodeInto(enc, hpack_buf[0..8192]);
        let pos = offset;
        let dep_len: usize = 0;
        if (_ := _.stream_dep) {
            dep_len = 5;
        }
        const first_cap = if (max_frame_size > dep_len) (max_frame_size - dep_len) else 0;
        const first_chunk = if (hpack_len <= first_cap) hpack_len else first_cap;
        const fits_single = first_chunk == hpack_len;

        let fl = _.flags;
        if (fits_single) {
            fl.setEndHeaders();
        } else {
            fl.unsetEndHeaders();
        }
        if (pos + HEADER_LEN + dep_len + first_chunk > dst.len) {
            return 0;
        }
        const h = Head.new(Kind.Headers, fl.asU8(), _.stream_id);
        * = h.encode(dep_len + first_chunk, dst, pos);
        pos += HEADER_LEN;
        if (dep := _.stream_dep) {
            pos += dep.encode(dst, pos);
        }
        let i: usize = 0;
        while (i < first_chunk) {
            dst[pos + i] = hpack_buf[i];
            i += 1;
        }
        pos += first_chunk;

        // Emit CONTINUATION frames for any remaining HPACK octets.
        let sent = first_chunk;
        while (sent < hpack_len) {
            const rem = hpack_len - sent;
            const chunk = if (rem <= max_frame_size) rem else max_frame_size;
            const is_last = (sent + chunk) == hpack_len;
            const cflag: u8 = if (is_last) HEADERS_FLAG_END_HEADERS else 0;
            if (pos + HEADER_LEN + chunk > dst.len) {
                return 0;
            }
            const ch = Head.new(Kind.Continuation, cflag, _.stream_id);
            * = ch.encode(chunk, dst, pos);
            pos += HEADER_LEN;
            let k: usize = 0;
            while (k < chunk) {
                dst[pos + k] = hpack_buf[sent + k];
                k += 1;
            }
            pos += chunk;
            sent += chunk;
        }
        return pos - offset;
    }
}

/// Result of decoding a [`Headers`] frame.
@[Copy, Clone, Debug]
pub struct HeadersLoadResult {
    /// Decoded HEADERS frame when `ok` is true.
    pub frame: Headers;
    /// True if decoding succeeded.
    pub ok: bool = false;
    /// Frame error when `ok` is false.
    pub err: FrameError = FrameError.MalformedMessage;
}

/// Errors validating `PUSH_PROMISE` request headers (`h2::frame::PushPromiseHeaderError`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum PushPromiseHeaderError {
    /// Promised method is not safe and cacheable (RFC 9113 Section 8.4).
    NotSafeAndCacheable,
    /// Promised stream ID is invalid (must be even and non-zero).
    InvalidPromisedId,
}

/// HTTP/2 `PUSH_PROMISE` frame (RFC 9113 Section 6.6).
@[Copy, Clone, Debug]
pub struct PushPromise {
    /// Associated client-initiated stream ID.
    pub stream_id: StreamId = StreamId{ raw: 0 };
    /// Server-initiated promised stream ID (must be even, non-zero).
    pub promised_id: StreamId = StreamId{ raw: 0 };
    /// Promised request header block.
    pub header_block: HeaderBlock;
    /// Frame flags (`END_HEADERS`, `PADDED`).
    pub flags: PushPromiseFlag = PushPromiseFlag{ bits: HEADERS_FLAG_END_HEADERS };

    /// Creates a new `PUSH_PROMISE` frame.
    pub static fn new(sid: StreamId, promised: StreamId, pseudo: Pseudo, fields: HeaderMap): PushPromise {
        let blk = HeaderBlock.empty();
        blk.pseudo = pseudo;
        blk.fields = fields;
        return PushPromise{
            stream_id: sid,
            promised_id: promised,
            header_block: blk,
            flags: PushPromiseFlag.default(),
        };
    }

    /// Validates that a promised request method is safe & cacheable (`GET` or `HEAD`).
    pub static fn validateMethod(method: string): bool {
        return hpackEqBytes(method, "GET") || hpackEqBytes(method, "HEAD");
    }

    /// Loads a `PUSH_PROMISE` frame from `frame_head`, raw `payload`, and `decoder`.
    pub static fn load(frame_head: Head, payload: []const u8, max_header_list_size: usize, decoder: *Decoder): PushPromiseLoadResult {
        if (frame_head.streamId().isZero()) {
            return PushPromiseLoadResult{
                frame: PushPromise.new(StreamId.zero(), StreamId.zero(), Pseudo.empty(), HeaderMap.new()),
                ok: false,
                err: FrameError.InvalidStreamId,
            };
        }
        const fl = PushPromiseFlag.load(frame_head.flag());
        let start: usize = 0;
        let end: usize = payload.len;
        if (fl.isPadded()) {
            const stripped = stripPadding(payload);
            if (!stripped.ok) {
                return PushPromiseLoadResult{
                    frame: PushPromise.new(StreamId.zero(), StreamId.zero(), Pseudo.empty(), HeaderMap.new()),
                    ok: false,
                    err: stripped.err,
                };
            }
            start = stripped.data_start;
            end = stripped.data_end;
        }
        if (end - start < 4) {
            return PushPromiseLoadResult{
                frame: PushPromise.new(StreamId.zero(), StreamId.zero(), Pseudo.empty(), HeaderMap.new()),
                ok: false,
                err: FrameError.InvalidPayloadLength,
            };
        }
        const parsed_pid = StreamId.parseAt(payload, start);
        if (!parsed_pid.stream_id.isServerInitiated()) {
            return PushPromiseLoadResult{
                frame: PushPromise.new(StreamId.zero(), StreamId.zero(), Pseudo.empty(), HeaderMap.new()),
                ok: false,
                err: FrameError.InvalidStreamId,
            };
        }
        start += 4;
        const blk_res = HeaderBlock.load(payload[start..end], max_header_list_size, decoder);
        if (!blk_res.ok) {
            return PushPromiseLoadResult{
                frame: PushPromise.new(StreamId.zero(), StreamId.zero(), Pseudo.empty(), HeaderMap.new()),
                ok: false,
                err: blk_res.err,
            };
        }
        return PushPromiseLoadResult{
            frame: PushPromise{
                stream_id: frame_head.streamId(),
                promised_id: parsed_pid.stream_id,
                header_block: blk_res.block,
                flags: fl,
            },
            ok: true,
            err: FrameError.MalformedMessage,
        };
    }

    /// Returns the associated stream ID.
    pub fn streamId(): StreamId {
        return _.stream_id;
    }

    /// Returns the promised stream ID.
    pub fn promisedId(): StreamId {
        return _.promised_id;
    }

    /// Encodes the `PUSH_PROMISE` frame into `dst` at `offset`.
    pub fn encode(enc: *Encoder, dst: []u8, offset: usize): usize {
        let hpack_buf: [8192]u8 = [0; 8192];
        const hpack_len = _.header_block.encodeInto(enc, hpack_buf[0..8192]);
        const payload_len = 4 + hpack_len;
        if (offset + HEADER_LEN + payload_len > dst.len) {
            return 0;
        }
        const h = Head.new(Kind.PushPromise, _.flags.asU8(), _.stream_id);
        * = h.encode(payload_len, dst, offset);
        * = putBeU32(dst, offset + HEADER_LEN, _.promised_id.raw);
        let i: usize = 0;
        while (i < hpack_len) {
            dst[offset + HEADER_LEN + 4 + i] = hpack_buf[i];
            i += 1;
        }
        return HEADER_LEN + payload_len;
    }
}

/// Result of decoding a [`PushPromise`] frame.
@[Copy, Clone, Debug]
pub struct PushPromiseLoadResult {
    /// Decoded PUSH_PROMISE frame when `ok` is true.
    pub frame: PushPromise;
    /// True if decoding succeeded.
    pub ok: bool = false;
    /// Frame error when `ok` is false.
    pub err: FrameError = FrameError.MalformedMessage;
}

/// HTTP/2 `CONTINUATION` frame (RFC 9113 Section 6.10).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct Continuation {
    /// Stream identifier matching the preceding `HEADERS` or `PUSH_PROMISE` frame.
    pub stream_id: StreamId = StreamId{ raw: 0 };
    /// Raw HPACK header block fragment payload.
    pub fragment: []const u8 = "";
    /// Frame flags (`END_HEADERS`).
    pub flags: ContinuationFlag = ContinuationFlag{ bits: 0 };

    /// Creates a new `CONTINUATION` frame.
    pub static fn new(sid: StreamId, frag: []const u8, end_headers: bool): Continuation {
        let fl = ContinuationFlag{ bits: 0 };
        if (end_headers) {
            fl.setEndHeaders();
        }
        return Continuation{
            stream_id: sid,
            fragment: frag,
            flags: fl,
        };
    }

    /// Returns true if `END_HEADERS` is set.
    pub fn isEndHeaders(): bool {
        return _.flags.isEndHeaders();
    }

    /// Returns the stream identifier.
    pub fn streamId(): StreamId {
        return _.stream_id;
    }
}
