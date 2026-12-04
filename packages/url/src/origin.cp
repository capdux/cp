// Source: crates.io/url (https://github.com/servo/rust-url)
// URL Origin computation and ASCII / Unicode serialization.
// 1:1 parity with `url-2.5.8/src/origin.rs`.

import { bytesEq } from "cap:bin";
import { domain_to_unicode } from "../../idna/src/index.cp";
import { Host, HostInternal, HostKind } from "./host.cp";
import { default_port, fast_u16_to_str } from "./parser_types.cp";
import { Url, Parser } from "./parser.cp";

/// Global monotonic counter for generating unique `OpaqueOrigin` identifiers.
let opaque_origin_counter: usize = 0;

/// Opaque identifier for URLs that have `file:` or other non-tuple schemes.
///
/// Two `OpaqueOrigin` values are only equal if they originated from the exact
/// same `Origin.new_opaque()` call.
///
/// Mirrors `url::OpaqueOrigin` (`url-2.5.8/src/origin.rs:113-115`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct OpaqueOrigin {
    pub id: usize,

    /// Allocates a new globally unique `OpaqueOrigin`.
    pub static fn next(): OpaqueOrigin {
        const id = opaque_origin_counter;
        opaque_origin_counter = opaque_origin_counter + 1;
        return OpaqueOrigin { id: id };
    }
}

/// Discriminant for `Origin` (`Opaque` vs `Tuple`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum OriginKind {
    /// A globally unique opaque origin.
    Opaque,
    /// A `(scheme, host, port)` tuple origin.
    Tuple,
}

/// The origin of a URL (`url::Origin` parity).
///
/// Two URLs with the same origin are considered to originate from the same
/// entity and can therefore trust each other.
///
/// The origin is determined based on the scheme as follows:
/// - If the scheme is `"blob"`, the origin is the origin of the URL contained
///   in the path component. If parsing fails, it is an opaque origin.
/// - If the scheme is `"ftp"`, `"http"`, `"https"`, `"ws"`, or `"wss"`, then
///   the origin is a tuple of `(scheme, host, port)`.
/// - If the scheme is anything else, the origin is opaque.
///
/// For more information see <https://url.spec.whatwg.org/#origin>.
@[Copy, Clone, Debug]
pub struct Origin {
    pub kind: OriginKind,
    pub opaque_id: OpaqueOrigin,
    pub scheme_buf: [32]u8,
    pub scheme_len: usize,
    pub host: Host,
    pub port: u16,

    /// Creates a new opaque origin that is only equal to itself.
    pub static fn new_opaque(): Origin {
        return Origin {
            kind: OriginKind.Opaque,
            opaque_id: OpaqueOrigin.next(),
            scheme_buf: undefined,
            scheme_len: 0,
            host: Host.domain(""),
            port: 0,
        };
    }

    /// Creates a tuple origin `(scheme, host, port)`.
    pub static fn tuple(scheme: []const u8, host: Host, port: u16): Origin {
        let o = Origin {
            kind: OriginKind.Tuple,
            opaque_id: OpaqueOrigin { id: 0 },
            scheme_buf: undefined,
            scheme_len: 0,
            host: host,
            port: port,
        };
        const n = if (scheme.len <= 32) { scheme.len } else { 32 };
        if (n > 0) {
            @memcpy(o.scheme_buf[0..n], scheme[0..n]);
        }
        o.scheme_len = n;
        return o;
    }

    /// Returns whether this origin is a `(scheme, host, port)` tuple
    /// (as opposed to an opaque origin).
    pub fn is_tuple(): bool {
        return match (_.kind) {
            OriginKind.Tuple => true,
            OriginKind.Opaque => false,
        };
    }

    /// Returns the scheme slice for a tuple origin (or empty slice for opaque).
    pub fn schemeStr(): []const u8 {
        return _.scheme_buf[0.._.scheme_len];
    }

    /// Compares two `Origin` values for same-origin equality (`PartialEq` parity).
    pub fn equals(other: Origin): bool {
        if (_.is_tuple() != other.is_tuple()) {
            return false;
        }
        if (!_.is_tuple()) {
            return _.opaque_id.id == other.opaque_id.id;
        }
        return bytesEq(_.schemeStr(), other.schemeStr())
            && _.host.equals(other.host)
            && _.port == other.port;
    }

    /// Writes the ASCII serialization of this origin into `out`, returning bytes written.
    ///
    /// <https://html.spec.whatwg.org/multipage/#ascii-serialisation-of-an-origin>
    pub fn ascii_serialization(out: []u8): usize {
        if (!_.is_tuple()) {
            const null_str = "null";
            const n = if (4 <= out.len) { 4 } else { out.len };
            if (n > 0) {
                @memcpy(out[0..n], null_str[0..n]);
            }
            return n;
        }
        let pos: usize = 0;
        const sch = _.schemeStr();
        if (pos + sch.len <= out.len) {
            @memcpy(out[pos..(pos + sch.len)], sch);
            pos = pos + sch.len;
        }
        if (pos + 3 <= out.len) {
            out[pos] = 0x3A;
            out[pos + 1] = 0x2F;
            out[pos + 2] = 0x2F;
            pos = pos + 3;
        }
        const hlen = _.host.formatInto(out[pos..out.len]);
        pos = pos + hlen;

        const def_p = default_port(sch);
        let is_default = false;
        if (dp := def_p) {
            if (dp == _.port) {
                is_default = true;
            }
        }
        if (!is_default && pos < out.len) {
            out[pos] = 0x3A;
            pos = pos + 1;
            let pbuf: [5]u8 = undefined;
            const pidx = fast_u16_to_str(&pbuf, _.port);
            const plen = 5 - pidx;
            if (pos + plen <= out.len) {
                @memcpy(out[pos..(pos + plen)], pbuf[pidx..5]);
                pos = pos + plen;
            }
        }
        return pos;
    }

    /// Writes the Unicode serialization of this origin into `out`, returning bytes written.
    ///
    /// <https://html.spec.whatwg.org/multipage/#unicode-serialisation-of-an-origin>
    pub fn unicode_serialization(out: []u8): usize {
        if (!_.is_tuple()) {
            const null_str = "null";
            const n = if (4 <= out.len) { 4 } else { out.len };
            if (n > 0) {
                @memcpy(out[0..n], null_str[0..n]);
            }
            return n;
        }
        let display_host = _.host;
        if (_.host.isDomain()) {
            let uni_buf: [256]u8 = undefined;
            let written: usize = 0;
            * = domain_to_unicode(_.host.domainStr(), uni_buf[0..256], &written);
            if (written > 0) {
                display_host = Host.domain(uni_buf[0..written]);
            }
        }
        const tmp_origin = Origin.tuple(_.schemeStr(), display_host, _.port);
        return tmp_origin.ascii_serialization(out);
    }
}

/// Computes the `Origin` of `url` per the WHATWG URL Standard.
///
/// Mirrors `url::origin::url_origin` (`url-2.5.8/src/origin.rs:17-36`).
pub fn url_origin(url: *const Url): Origin {
    const scheme = url.*.schemeStr();
    if (bytesEq(scheme, "blob")) {
        const path_end = if (q := url.*.query_start) {
            q as usize
        } else if (f := url.*.fragment_start) {
            f as usize
        } else {
            url.*.serialization.len
        };
        const inner_str = url.*.serialization.sliceRange(url.*.path_start as usize, path_end);
        let p = Parser.new(null, null);
        const res = p.parse_url(inner_str);
        if (res.ok) {
            const inner_url = res.url;
            return url_origin(&inner_url);
        }
        return Origin.new_opaque();
    }

    if (bytesEq(scheme, "ftp") || bytesEq(scheme, "http") || bytesEq(scheme, "https")
        || bytesEq(scheme, "ws") || bytesEq(scheme, "wss")) {
        const h = match (url.*.host) {
            HostInternal.None => Host.domain(""),
            HostInternal.Domain => Host.domain(url.*.sliceU32(url.*.host_start, url.*.host_end)),
            HostInternal.Ipv4(addr) => Host.fromIpv4(addr),
            HostInternal.Ipv6(addr) => Host.fromIpv6(addr),
        };
        let port_val: u16 = default_port(scheme) ?? 0;
        if (ep := url.*.port) {
            port_val = ep;
        }
        return Origin.tuple(scheme, h, port_val);
    }

    return Origin.new_opaque();
}
