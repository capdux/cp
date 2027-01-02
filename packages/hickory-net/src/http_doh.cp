// DNS over HTTPS (RFC 8484 DoH over HTTP/2 and HTTP/3) request/response codec and streams (src/http.rs, h2.rs, h3/*).

const std = @import("std");
import { strEq, eqIgnoreCase } from "cap:ascii";
import { ManagedVec } from "cap:col";
import { DnsNetErr } from "./error.cp";
import { SocketAddr } from "./runtime.cp";
import { DnsMessage } from "./wire_dns.cp";

pub const DEFAULT_DNS_QUERY_PATH: []const u8 = "/dns-query";
pub const MIME_APPLICATION_DNS: []const u8 = "application/dns-message";
pub const ALPN_H2: []const u8 = "h2";
pub const ALPN_H3: []const u8 = "h3";

/// HTTP version used by DoH transport (src/http.rs `Version`).
pub enum HttpVersion: u8 {
    Http2,
    Http3,

    pub fn alpn(): []const u8 {
        return switch (_) { .Http2 => ALPN_H2, .Http3 => ALPN_H3 };
    }

    pub fn asStr(): []const u8 {
        return switch (_) { .Http2 => "HTTP/2", .Http3 => "HTTP/3" };
    }
}

/// HTTP header key-value entry for DoH requests & responses.
pub struct DohHeader {
    name: []u8 = [],
    value: []u8 = [],

    pub static fn init(alloc: std.mem.Allocator, name: []const u8, val: []const u8): DohHeader! {
        const n = unsafe { alloc.dupe(u8, name) }?;
        errdefer { unsafe { alloc.free(n); } }
        return DohHeader{ name: n, value: unsafe { alloc.dupe(u8, val) }? };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) unsafe { alloc.free(_.name); }
        if (_.value.len > 0) unsafe { alloc.free(_.value); }
    }
}

/// Outgoing RFC 8484 DoH HTTP request (POST with binary DNS body or GET with `?dns=<base64url>`).
pub struct DohRequest {
    version: HttpVersion = .Http2,
    method: []u8 = [],
    authority: []u8 = [],
    path_and_query: []u8 = [],
    headers: ManagedVec<DohHeader> = ManagedVec<DohHeader>.init(std.heap.page_allocator),
    body: []u8 = [],

    pub static fn buildPost(alloc: std.mem.Allocator, version: HttpVersion, authority: []const u8, path: []const u8, msg: *const DnsMessage): DohRequest! {
        // RFC 8484 Section 4.1: DoH requests MUST set DNS message ID to 0 for HTTP caching
        let normalized = msg.clone(alloc)?;
        defer normalized.deinit(alloc);
        normalized.header.id = 0;
        const wire = normalized.toBytes(alloc)?;
        errdefer { unsafe { alloc.free(wire); } }

        let req = DohRequest{
            version: version,
            method: unsafe { alloc.dupe(u8, "POST") }?,
            authority: unsafe { alloc.dupe(u8, authority) }?,
            path_and_query: unsafe { alloc.dupe(u8, if (path.len > 0) path else DEFAULT_DNS_QUERY_PATH) }?,
            headers: ManagedVec<DohHeader>.init(alloc),
            body: wire,
        };
        errdefer req.deinit(alloc);
        req.headers.push(DohHeader.init(alloc, "accept", MIME_APPLICATION_DNS)?)?;
        req.headers.push(DohHeader.init(alloc, "content-type", MIME_APPLICATION_DNS)?)?;
        const cl = std.fmt.allocPrint(alloc, "{d}", .{req.body.len})?;
        defer { unsafe { alloc.free(cl); } }
        req.headers.push(DohHeader.init(alloc, "content-length", cl)?)?;
        return req;
    }

    pub static fn buildGet(alloc: std.mem.Allocator, version: HttpVersion, authority: []const u8, path: []const u8, msg: *const DnsMessage): DohRequest! {
        let normalized = msg.clone(alloc)?;
        defer normalized.deinit(alloc);
        normalized.header.id = 0;
        const wire = normalized.toBytes(alloc)?;
        defer { unsafe { alloc.free(wire); } }

        const b64 = encodeBase64UrlNoPad(alloc, wire)?;
        defer { unsafe { alloc.free(b64); } }
        const pq = std.fmt.allocPrint(alloc, "{s}?dns={s}", .{
            if (path.len > 0) path else DEFAULT_DNS_QUERY_PATH, b64,
        })?;
        errdefer { unsafe { alloc.free(pq); } }

        let req = DohRequest{
            version: version,
            method: unsafe { alloc.dupe(u8, "GET") }?,
            authority: unsafe { alloc.dupe(u8, authority) }?,
            path_and_query: pq,
            headers: ManagedVec<DohHeader>.init(alloc),
        };
        errdefer req.deinit(alloc);
        req.headers.push(DohHeader.init(alloc, "accept", MIME_APPLICATION_DNS)?)?;
        return req;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.method.len > 0) unsafe { alloc.free(_.method); }
        if (_.authority.len > 0) unsafe { alloc.free(_.authority); }
        if (_.path_and_query.len > 0) unsafe { alloc.free(_.path_and_query); }
        for (*h of _.headers.items) h.deinit(alloc);
        _.headers.deinit();
        if (_.body.len > 0) unsafe { alloc.free(_.body); }
    }

    pub fn getHeader(name: []const u8): ([]const u8)? {
        for (h of _.headers.items) {
            if (eqIgnoreCase(h.name, name)) return h.value;
        }
        return null;
    }

    /// Server-side RFC 8484 verification (mirrors `http::verify` in src/http.rs).
    pub fn verifyForServer(expected_host: []const u8, expected_path: []const u8): !void {
        if (expected_host.len > 0 && !eqIgnoreCase(_.authority, expected_host)) {
            return DnsNetErr.InvalidHttpHeader;
        }
        if (expected_path.len > 0) {
            const q_idx = std.mem.indexOfScalar(u8, _.path_and_query, '?') orelse _.path_and_query.len;
            if (!strEq(_.path_and_query[0..q_idx], expected_path)) {
                return DnsNetErr.InvalidHttpHeader;
            }
        }
        const accept = _.getHeader("accept") orelse return DnsNetErr.InvalidHttpHeader;
        if (std.mem.indexOf(u8, accept, MIME_APPLICATION_DNS) == null) {
            return DnsNetErr.InvalidContentType;
        }
        if (strEq(_.method, "POST")) {
            const ct = _.getHeader("content-type") orelse return DnsNetErr.InvalidContentType;
            if (!eqIgnoreCase(ct, MIME_APPLICATION_DNS)) return DnsNetErr.InvalidContentType;
        }
    }

    /// Extract the DNS wire bytes from either a POST body or a GET `?dns=` query parameter.
    pub fn extractDnsWire(alloc: std.mem.Allocator): ([]u8)! {
        if (strEq(_.method, "POST")) {
            return unsafe { alloc.dupe(u8, _.body) };
        }
        if (strEq(_.method, "GET")) {
            const q_idx = std.mem.indexOfScalar(u8, _.path_and_query, '?') orelse return DnsNetErr.InvalidHttpHeader;
            const query_str = _.path_and_query[q_idx + 1 ..];
            if (d_idx := std.mem.indexOf(u8, query_str, "dns=")) {
                const start = d_idx + 4;
                let end = start;
                while (end < query_str.len && query_str[end] != '&') : (end += 1) {}
                return decodeBase64UrlNoPad(alloc, query_str[start..end]);
            }
        }
        return DnsNetErr.InvalidHttpHeader;
    }
}

/// Incoming or server-constructed RFC 8484 DoH HTTP response (mirrors `http::response`).
pub struct DohResponse {
    status_code: u16 = 200,
    content_type: []u8 = [],
    cache_control: []u8 = [],
    body: []u8 = [],

    pub static fn fromDnsMessage(alloc: std.mem.Allocator, msg: *const DnsMessage, min_ttl: u32): DohResponse! {
        const wire = msg.toBytes(alloc)?;
        errdefer { unsafe { alloc.free(wire); } }
        const ct = unsafe { alloc.dupe(u8, MIME_APPLICATION_DNS) }?;
        errdefer { unsafe { alloc.free(ct); } }
        return DohResponse{
            status_code: 200,
            content_type: ct,
            cache_control: std.fmt.allocPrint(alloc, "max-age={d}", .{min_ttl})?,
            body: wire,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.content_type.len > 0) unsafe { alloc.free(_.content_type); }
        if (_.cache_control.len > 0) unsafe { alloc.free(_.cache_control); }
        if (_.body.len > 0) unsafe { alloc.free(_.body); }
    }

    pub fn decodeDnsMessage(alloc: std.mem.Allocator): DnsMessage! {
        if (_.status_code != 200) return DnsNetErr.InvalidResponse;
        if (!eqIgnoreCase(_.content_type, MIME_APPLICATION_DNS)) return DnsNetErr.InvalidContentType;
        return DnsMessage.fromBytes(alloc, _.body);
    }
}

/// Builder for HTTP/2 (`HttpsClientStreamBuilder`) and HTTP/3 (`H3ClientStreamBuilder`) DoH clients.
pub struct DohClientStreamBuilder {
    version: HttpVersion = .Http2,
    name_server: SocketAddr,
    dns_name: []u8 = [],
    http_endpoint: []u8 = [],
    bind_addr: SocketAddr? = null,
    use_get: bool = false,

    pub static fn http2(alloc: std.mem.Allocator, ns: SocketAddr, dns_name: []const u8): DohClientStreamBuilder! {
        const dn = unsafe { alloc.dupe(u8, dns_name) }?;
        errdefer { unsafe { alloc.free(dn); } }
        return DohClientStreamBuilder{
            version: .Http2,
            name_server: ns,
            dns_name: dn,
            http_endpoint: unsafe { alloc.dupe(u8, DEFAULT_DNS_QUERY_PATH) }?,
        };
    }

    pub static fn http3(alloc: std.mem.Allocator, ns: SocketAddr, dns_name: []const u8): DohClientStreamBuilder! {
        let b = DohClientStreamBuilder.http2(alloc, ns, dns_name)?;
        b.version = .Http3;
        return b;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.dns_name.len > 0) unsafe { alloc.free(_.dns_name); }
        if (_.http_endpoint.len > 0) unsafe { alloc.free(_.http_endpoint); }
    }

    pub fn withBindAddr(*_, addr: SocketAddr): *DohClientStreamBuilder { _.bind_addr = addr; return _; }
    pub fn withUseGet(*_, use_get: bool): *DohClientStreamBuilder { _.use_get = use_get; return _; }

    pub fn setEndpoint(*_, alloc: std.mem.Allocator, path: []const u8): !void {
        if (_.http_endpoint.len > 0) unsafe { alloc.free(_.http_endpoint); }
        _.http_endpoint = unsafe { alloc.dupe(u8, path) }?;
    }

    pub fn buildRequest(alloc: std.mem.Allocator, msg: *const DnsMessage): DohRequest! {
        if (_.use_get) {
            return DohRequest.buildGet(alloc, _.version, _.dns_name, _.http_endpoint, msg);
        }
        return DohRequest.buildPost(alloc, _.version, _.dns_name, _.http_endpoint, msg);
    }
}

/// RFC 4648 base64url encoder without padding (required by RFC 8484 Section 6).
pub fn encodeBase64UrlNoPad(alloc: std.mem.Allocator, data: []const u8): ([]u8)! {
    const enc_len = std.base64.url_safe_no_pad.Encoder.calcSize(data.len);
    const out = unsafe { alloc.alloc(u8, enc_len) }?;
    * = std.base64.url_safe_no_pad.Encoder.encode(out, data);
    return out;
}

/// RFC 4648 base64url decoder without padding.
pub fn decodeBase64UrlNoPad(alloc: std.mem.Allocator, encoded: []const u8): ([]u8)! {
    const dec_len = std.base64.url_safe_no_pad.Decoder.calcSizeForSlice(encoded) catch return DnsNetErr.InvalidBase64Url;
    const out = unsafe { alloc.alloc(u8, dec_len) }?;
    errdefer { unsafe { alloc.free(out); } }
    std.base64.url_safe_no_pad.Decoder.decode(out, encoded) catch return DnsNetErr.InvalidBase64Url;
    return out;
}
