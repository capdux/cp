// Source: crates.io/url (https://github.com/servo/rust-url)
// Getters and setters for URL components implemented per <https://url.spec.whatwg.org/#api>.
// 1:1 parity with `url-2.5.8/src/quirks.rs`.

import { bytesEq } from "cap:bin";
import { domain_to_unicode } from "../../idna/src/index.cp";
import { Host } from "./host.cp";
import {
    ParseError,
    SchemeType,
    schemeTypeFrom,
    schemeTypeIsSpecial,
    schemeTypeIsFile,
    default_port,
    Context,
    Input,
    FEATURE_EXPOSE_INTERNALS,
} from "./parser_types.cp";
import { Url, UrlBuf, Parser } from "./parser.cp";
import { Position, url_slice_range, url_slice_from } from "./slicing.cp";
import {
    url_parse,
    url_as_str,
    url_get_origin,
    url_scheme,
    url_username,
    url_password,
    url_host_str,
    url_host,
    url_has_host,
    url_path,
    url_set_scheme,
    url_set_username,
    url_set_password,
    url_set_host_internal,
    url_set_port_internal,
    url_set_path,
    url_set_query,
    url_set_fragment,
} from "./url.cp";

/// Internal components / offsets of a URL (`url::quirks::InternalComponents` parity).
///
/// ```text
/// https://user@pass:example.com:1234/foo/bar?baz#quux
///      |      |    |          | ^^^^|       |   |
///      |      |    |          | |   |       |   `----- fragment_start
///      |      |    |          | |   |       `--------- query_start
///      |      |    |          | |   `----------------- path_start
///      |      |    |          | `--------------------- port
///      |      |    |          `----------------------- host_end
///      |      |    `---------------------------------- host_start
///      |      `--------------------------------------- username_end
///      `---------------------------------------------- scheme_end
/// ```
@cfg(FEATURE_EXPOSE_INTERNALS)
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct InternalComponents {
    pub scheme_end: u32,
    pub username_end: u32,
    pub host_start: u32,
    pub host_end: u32,
    pub port: u16?,
    pub path_start: u32,
    pub query_start: u32?,
    pub fragment_start: u32?,
}

/// Returns the internal parsed byte offsets of `url` (`url::quirks::internal_components` parity).
///
/// This can be useful for implementing efficient serialization for the URL.
@cfg(FEATURE_EXPOSE_INTERNALS)
pub fn internal_components(url: *const Url): InternalComponents {
    return InternalComponents {
        scheme_end: url.*.scheme_end,
        username_end: url.*.username_end,
        host_start: url.*.host_start,
        host_end: url.*.host_end,
        port: url.*.port,
        path_start: url.*.path_start,
        query_start: url.*.query_start,
        fragment_start: url.*.fragment_start,
    };
}

/// <https://url.spec.whatwg.org/#dom-url-domaintoascii>
///
/// Writes the ASCII domain into `out` and returns bytes written (`0` on failure).
pub fn quirks_domain_to_ascii(domain: []const u8, out: []u8): usize {
    const parsed = Host.parse(domain);
    if (parsed.ok && parsed.host.isDomain()) {
        const d = parsed.host.domainStr();
        const n = if (d.len <= out.len) { d.len } else { out.len };
        if (n > 0) {
            @memcpy(out[0..n], d[0..n]);
        }
        return n;
    }
    return 0;
}

/// <https://url.spec.whatwg.org/#dom-url-domaintounicode>
///
/// Writes the Unicode domain into `out` and returns bytes written (`0` on failure).
pub fn quirks_domain_to_unicode(domain: []const u8, out: []u8): usize {
    const parsed = Host.parse(domain);
    if (parsed.ok && parsed.host.isDomain()) {
        let written: usize = 0;
        * = domain_to_unicode(parsed.host.domainStr(), out, &written);
        return written;
    }
    return 0;
}

/// Getter for <https://url.spec.whatwg.org/#dom-url-href>
pub fn quirks_href(url: *const Url): []const u8 {
    return url_as_str(url);
}

/// Setter for <https://url.spec.whatwg.org/#dom-url-href>
///
/// Returns `null` on success or a `ParseError` on failure.
pub fn quirks_set_href(url: *Url, value: []const u8): ParseError? {
    const res = url_parse(value);
    if (!res.ok) {
        return res.err;
    }
    url.* = res.url;
    return null;
}

/// Getter for <https://url.spec.whatwg.org/#dom-url-origin>
///
/// Writes the ASCII origin serialization into `out` and returns bytes written.
pub fn quirks_origin(url: *const Url, out: []u8): usize {
    const orig = url_get_origin(url);
    return orig.ascii_serialization(out);
}

/// Getter for <https://url.spec.whatwg.org/#dom-url-protocol> (scheme + `":"`).
pub fn quirks_protocol(url: *const Url): []const u8 {
    return url.*.serialization.sliceRange(0, (url.*.scheme_end as usize) + 1);
}

/// Setter for <https://url.spec.whatwg.org/#dom-url-protocol>
///
/// The scheme state in the spec ignores everything after the first `:`.
pub fn quirks_set_protocol(url: *Url, new_protocol: []const u8): bool {
    let end = new_protocol.len;
    let i: usize = 0;
    while (i < new_protocol.len) {
        if (new_protocol[i] == 0x3A) {
            end = i;
            break;
        }
        i = i + 1;
    }
    return url_set_scheme(url, new_protocol[0..end]);
}

/// Getter for <https://url.spec.whatwg.org/#dom-url-username>
pub fn quirks_username(url: *const Url): []const u8 {
    return url_username(url);
}

/// Setter for <https://url.spec.whatwg.org/#dom-url-username>
pub fn quirks_set_username(url: *Url, new_username: []const u8): bool {
    return url_set_username(url, new_username);
}

/// Getter for <https://url.spec.whatwg.org/#dom-url-password>
pub fn quirks_password(url: *const Url): []const u8 {
    if (pw := url_password(url)) {
        return pw;
    }
    return "";
}

/// Setter for <https://url.spec.whatwg.org/#dom-url-password>
pub fn quirks_set_password(url: *Url, new_password: []const u8): bool {
    if (new_password.len == 0) {
        return url_set_password(url, null);
    }
    return url_set_password(url, new_password);
}

/// Getter for <https://url.spec.whatwg.org/#dom-url-host> (`host[:port]`).
pub fn quirks_host(url: *const Url): []const u8 {
    return url_slice_range(url, Position.BeforeHost, Position.AfterPort);
}

/// Setter for <https://url.spec.whatwg.org/#dom-url-host>
pub fn quirks_set_host(url: *Url, new_host: []const u8): bool {
    if (url.*.cannotBeABaseFlag()) {
        return false;
    }
    const input = Input.new_no_trim(new_host);
    const scheme = url_scheme(url);
    const scheme_type = schemeTypeFrom(scheme);
    const def_port = default_port(scheme);
    if (schemeTypeIsFile(scheme_type) && new_host.len == 0) {
        url_set_host_internal(url, Host.domain(""), false, null);
        return true;
    }

    const parsed = Parser.parse_host(input, scheme_type);
    if (!parsed.ok) {
        return false;
    }

    let update_port = false;
    let new_port: u16? = null;
    if (after_colon := parsed.remaining.splitPrefixByte(0x3A)) {
        if (!after_colon.is_empty()) {
            const pr = Parser.parse_port(after_colon, def_port, Context.Setter);
            if (pr.ok) {
                update_port = true;
                new_port = pr.port;
            }
        }
    }

    if (parsed.host.isDomain() && parsed.host.domainStr().len == 0) {
        if (quirks_username(url).len > 0 || new_port != null || url.*.port != null) {
            return false;
        }
    }
    url_set_host_internal(url, parsed.host, update_port, new_port);
    return true;
}

/// Getter for <https://url.spec.whatwg.org/#dom-url-hostname>
pub fn quirks_hostname(url: *const Url): []const u8 {
    if (h := url_host_str(url)) {
        return h;
    }
    return "";
}

/// Setter for <https://url.spec.whatwg.org/#dom-url-hostname>
pub fn quirks_set_hostname(url: *Url, new_hostname: []const u8): bool {
    if (url.*.cannotBeABaseFlag()) {
        return false;
    }
    const input = Input.new_no_trim(new_hostname);
    const scheme_type = schemeTypeFrom(url_scheme(url));
    if (schemeTypeIsFile(scheme_type) && new_hostname.len == 0) {
        url_set_host_internal(url, Host.domain(""), false, null);
        return true;
    }
    const parsed = Parser.parse_host(input, scheme_type);
    if (!parsed.ok) {
        return false;
    }
    if (parsed.remaining.startsWithByte(0x3A)) {
        return false;
    }
    if (parsed.host.isDomain() && parsed.host.domainStr().len == 0) {
        const is_special_not_file = schemeTypeIsSpecial(scheme_type) && !schemeTypeIsFile(scheme_type);
        if (is_special_not_file || quirks_port(url).len > 0
            || quirks_username(url).len > 0 || quirks_password(url).len > 0) {
            return false;
        }
    }
    url_set_host_internal(url, parsed.host, false, null);
    return true;
}

/// Getter for <https://url.spec.whatwg.org/#dom-url-port>
pub fn quirks_port(url: *const Url): []const u8 {
    return url_slice_range(url, Position.BeforePort, Position.AfterPort);
}

/// Setter for <https://url.spec.whatwg.org/#dom-url-port>
pub fn quirks_set_port(url: *Url, new_port: []const u8): bool {
    const scheme = url_scheme(url);
    if (!url_has_host(url) || bytesEq(scheme, "file")) {
        return false;
    }
    if (h := url_host(url)) {
        if (h.isDomain() && h.domainStr().len == 0) {
            return false;
        }
    }
    const pr = Parser.parse_port(Input.new_no_trim(new_port), default_port(scheme), Context.Setter);
    if (!pr.ok) {
        return false;
    }
    url_set_port_internal(url, pr.port);
    return true;
}

/// Getter for <https://url.spec.whatwg.org/#dom-url-pathname>
pub fn quirks_pathname(url: *const Url): []const u8 {
    return url_path(url);
}

/// Setter for <https://url.spec.whatwg.org/#dom-url-pathname>
pub fn quirks_set_pathname(url: *Url, new_pathname: []const u8) {
    if (url.*.cannotBeABaseFlag()) {
        return;
    }
    const is_special = schemeTypeIsSpecial(schemeTypeFrom(url_scheme(url)));
    if ((new_pathname.len > 0 && new_pathname[0] == 0x2F)
        || (is_special && new_pathname.len > 0 && new_pathname[0] == 0x5C)) {
        url_set_path(url, new_pathname);
    } else if (is_special || new_pathname.len > 0 || !url_has_host(url)) {
        let prefixed = UrlBuf.fromStr("/");
        * = prefixed.pushStr(new_pathname);
        url_set_path(url, prefixed.asStr());
    } else {
        url_set_path(url, new_pathname);
    }
}

/// Trims a lone `?` or `#` delimiter to `""` (`quirks::trim` parity).
fn quirksTrimDelimiter(s: []const u8): []const u8 {
    if (s.len == 1) {
        return "";
    }
    return s;
}

/// Getter for <https://url.spec.whatwg.org/#dom-url-search> (`""` or `"?..."`).
pub fn quirks_search(url: *const Url): []const u8 {
    return quirksTrimDelimiter(url_slice_range(url, Position.AfterPath, Position.AfterQuery));
}

/// Setter for <https://url.spec.whatwg.org/#dom-url-search>
pub fn quirks_set_search(url: *Url, new_search: []const u8) {
    if (new_search.len == 0) {
        url_set_query(url, null);
    } else if (new_search[0] == 0x3F) {
        url_set_query(url, new_search[1..new_search.len]);
    } else {
        url_set_query(url, new_search);
    }
}

/// Getter for <https://url.spec.whatwg.org/#dom-url-hash> (`""` or `"#..."`).
pub fn quirks_hash(url: *const Url): []const u8 {
    return quirksTrimDelimiter(url_slice_from(url, Position.AfterQuery));
}

/// Setter for <https://url.spec.whatwg.org/#dom-url-hash>
pub fn quirks_set_hash(url: *Url, new_hash: []const u8) {
    if (new_hash.len == 0) {
        url_set_fragment(url, null);
    } else if (new_hash[0] == 0x23) {
        url_set_fragment(url, new_hash[1..new_hash.len]);
    } else {
        url_set_fragment(url, new_hash);
    }
}
