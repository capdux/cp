// Source: Unit tests for cap:url/pattern (WHATWG URLPattern) and cap:url (DataUrl + PSL Site boundaries).

import { test, expect_eq } from "cap:test";
import {
    URLPattern,
    URLPatternInit,
    URLPatternOptions,
    URLPatternResult,
} from "cap:url/pattern";
import {
    DataUrl,
    DataUrlParam,
    parseDataUrl,
    isPublicSuffix,
    publicSuffix,
    registrableDomain,
    siteKey,
    sameSiteHosts,
    schemefulSite,
    sameSite,
    isSameSite,
    isSameSiteSchemeless,
    isCrossSite,
} from "cap:url";

fn eqStr(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (a[i] != b[i]) return false;
    }
    return true;
}

fn eqOptStr(a: ([]const u8)?, b: []const u8): bool {
    if (a == null) return false;
    return eqStr(a.?, b);
}

fn main() {
    test("1. URLPattern — String pattern with named groups, host wildcard, search & hash", () => {
        const pat = URLPattern.fromString("https://*.example.com/books/:category/:id\\?page=:page#sec", null).?;
        expect_eq(pat.hasRegExpGroups(), false);

        expect_eq(pat.testUrl("https://api.example.com/books/sci-fi/42?page=3#sec", null), true);
        expect_eq(pat.testUrl("http://api.example.com/books/sci-fi/42?page=3#sec", null), false);
        expect_eq(pat.testUrl("https://api.example.com/books/sci-fi/42?page=3#other", null), false);

        const res = pat.exec("https://docs.v2.example.com/books/rust/99?page=7#sec", null).?;
        expect_eq(eqStr(res.protocol.input, "https"), true);
        expect_eq(eqOptStr(res.hostname.get("0"), "docs.v2"), true);
        expect_eq(eqOptStr(res.pathname.get("category"), "rust"), true);
        expect_eq(eqOptStr(res.pathname.get("id"), "99"), true);
        expect_eq(eqOptStr(res.search.get("page"), "7"), true);
        expect_eq(eqStr(res.hash.input, "sec"), true);
    });

    test("2. URLPattern — Optional ?, repeat + / *, and explicit {group}?", () => {
        const opt_pat = URLPattern.fromInit(URLPatternInit{ pathname: "/users/:id?" }).?;
        expect_eq(opt_pat.testUrl("https://example.com/users", null), true);
        expect_eq(opt_pat.testUrl("https://example.com/users/42", null), true);
        expect_eq(opt_pat.testUrl("https://example.com/users/42/extra", null), false);

        const r_none = opt_pat.exec("https://example.com/users", null).?;
        expect_eq(r_none.pathname.has("id"), true);
        expect_eq(r_none.pathname.get("id") == null, true);

        const r_some = opt_pat.exec("https://example.com/users/42", null).?;
        expect_eq(eqOptStr(r_some.pathname.get("id"), "42"), true);

        // One-or-more (+)
        const plus_pat = URLPattern.fromInit(URLPatternInit{ pathname: "/files/:path+" }).?;
        expect_eq(plus_pat.testUrl("https://example.com/files", null), false);
        const r_plus = plus_pat.exec("https://example.com/files/a/b/c.txt", null).?;
        expect_eq(eqOptStr(r_plus.pathname.get("path"), "a/b/c.txt"), true);

        // Zero-or-more (*)
        const star_pat = URLPattern.fromInit(URLPatternInit{ pathname: "/assets/:rest*" }).?;
        const r_z0 = star_pat.exec("https://example.com/assets", null).?;
        expect_eq(r_z0.pathname.get("rest") == null, true);
        const r_z2 = star_pat.exec("https://example.com/assets/img/logo.png", null).?;
        expect_eq(eqOptStr(r_z2.pathname.get("rest"), "img/logo.png"), true);

        // Explicit optional group in hostname
        const host_pat = URLPattern.fromInit(URLPatternInit{ hostname: "{:sub.}?example.com" }).?;
        const h1 = host_pat.exec("https://example.com/", null).?;
        expect_eq(h1.hostname.get("sub") == null, true);
        const h2 = host_pat.exec("https://blog.example.com/", null).?;
        expect_eq(eqOptStr(h2.hostname.get("sub"), "blog"), true);
    });

    test("3. URLPattern — Regexp groups (:id(\\d+), unnamed (\\d+), alternation) & ignoreCase", () => {
        const pat = URLPattern.fromString("https://cdn.example.com/img/:id(\\d+).([a-z]+)", null).?;
        expect_eq(pat.hasRegExpGroups(), true);

        expect_eq(pat.testUrl("https://cdn.example.com/img/abc.png", null), false);
        const r = pat.exec("https://cdn.example.com/img/1024.webp", null).?;
        expect_eq(eqOptStr(r.pathname.get("id"), "1024"), true);
        expect_eq(eqOptStr(r.pathname.get("0"), "webp"), true);

        const alt_pat = URLPattern.fromInit(URLPatternInit{ pathname: "/media/:kind(photo|video)/(\\d{4})" }).?;
        expect_eq(alt_pat.testUrl("https://x.test/media/audio/2026", null), false);
        expect_eq(alt_pat.testUrl("https://x.test/media/video/26", null), false);
        const ra = alt_pat.exec("https://x.test/media/video/2026", null).?;
        expect_eq(eqOptStr(ra.pathname.get("kind"), "video"), true);
        expect_eq(eqOptStr(ra.pathname.get("0"), "2026"), true);

        // ignoreCase option
        const ic_pat = URLPattern.fromInitOpts(
            URLPatternInit{ pathname: "/Users/:name" },
            URLPatternOptions{ ignoreCase: true },
        ).?;
        const ric = ic_pat.exec("https://example.com/users/Alice", null).?;
        expect_eq(eqOptStr(ric.pathname.get("name"), "Alice"), true);
    });

    test("4. URLPattern — baseURL inheritance, relative exec, default port & URLPatternInit matching", () => {
        const pat = URLPattern.fromString("/api/v1/:resource", "https://api.example.com:443").?;
        expect_eq(pat.testUrl("/api/v1/orders", "https://api.example.com"), true);
        expect_eq(pat.testUrl("https://api.example.com:443/api/v1/orders", null), true);
        expect_eq(pat.testUrl("https://other.example.com/api/v1/orders", null), false);

        const r = pat.exec("/api/v1/items", "https://api.example.com").?;
        expect_eq(eqOptStr(r.pathname.get("resource"), "items"), true);

        // URLPatternInit with baseURL inherits protocol & hostname, wildcards search & hash
        const init_pat = URLPattern.fromInit(URLPatternInit{
            pathname: "/docs/:slug",
            baseURL: "https://cp.dev/home",
        }).?;
        expect_eq(init_pat.testUrl("https://cp.dev/docs/intro?lang=zh#top", null), true);
        expect_eq(init_pat.testInit(URLPatternInit{
            protocol: "https",
            hostname: "cp.dev",
            pathname: "/docs/guide",
            search: "v=2",
        }), true);
        expect_eq(init_pat.testInit(URLPatternInit{
            protocol: "http",
            hostname: "cp.dev",
            pathname: "/docs/guide",
        }), false);

        // Wildcard * in pathname
        const wild_pat = URLPattern.fromString("https://example.com/static/*", null).?;
        const rw = wild_pat.exec("https://example.com/static/js/app.min.js", null).?;
        expect_eq(eqOptStr(rw.pathname.get("0"), "js/app.min.js"), true);
    });

    test("5. DataUrl — Default MIME, Base64, Percent-decoding & Parameter extraction", () => {
        // Default MIME `text/plain;charset=US-ASCII` + percent-decoding
        const d1 = parseDataUrl("data:,Hello%2C%20World!").?;
        expect_eq(d1.is_base64, false);
        expect_eq(eqStr(d1.effectiveMimeType(), "text/plain;charset=US-ASCII"), true);
        expect_eq(eqStr(d1.essence(), "text/plain"), true);
        expect_eq(eqOptStr(d1.charset(), "US-ASCII"), true);
        let out: [256]u8 = [0; 256];
        const dec1 = d1.decodePayload(out[0..]).?;
        expect_eq(eqStr(dec1, "Hello, World!"), true);

        // Base64 + parameters + spaces around `; base64` + quoted charset
        const d2 = DataUrl.parse("DATA:text/html; charset=\"utf-8\"; version=5; base64,PGI+aGk8L2I+").?;
        expect_eq(d2.is_base64, true);
        expect_eq(eqStr(d2.essence(), "text/html"), true);
        expect_eq(eqOptStr(d2.charset(), "utf-8"), true);
        expect_eq(eqOptStr(d2.getParam("VERSION"), "5"), true);
        expect_eq(d2.getParam("missing") == null, true);

        let params: [8]DataUrlParam = [DataUrlParam{ name: "", value: "" }; 8];
        const pcount = d2.params(params[0..]);
        expect_eq(pcount, 2);
        expect_eq(eqStr(params[0].name, "charset"), true);
        expect_eq(eqStr(params[0].value, "utf-8"), true);
        expect_eq(eqStr(params[1].name, "version"), true);
        expect_eq(eqStr(params[1].value, "5"), true);

        const dec2 = d2.decodePayload(out[0..]).?;
        expect_eq(eqStr(dec2, "<b>hi</b>"), true);

        // Omitted essence with charset param: `data:;charset=utf-8,hello%20cp`
        const d3 = parseDataUrl("data:;charset=utf-8,hello%20cp").?;
        expect_eq(eqStr(d3.essence(), "text/plain"), true);
        expect_eq(eqOptStr(d3.charset(), "utf-8"), true);
        const dec3 = d3.decodePayload(out[0..]).?;
        expect_eq(eqStr(dec3, "hello cp"), true);

        // Percent-encoded base64 payload
        const d4 = parseDataUrl("data:text/plain;base64,SGVsbG8%3D").?;
        const dec4 = d4.decodePayload(out[0..]).?;
        expect_eq(eqStr(dec4, "Hello"), true);

        // Invalid inputs
        expect_eq(parseDataUrl("https://example.com") == null, true);
        expect_eq(parseDataUrl("data:no-comma") == null, true);
    });

    test("6. PSL — Multi-level public suffixes, wildcards, exceptions & registrableDomain", () => {
        // Multi-level suffixes (.co.uk, .com.cn, .org.au, .github.io, .nsw.edu.au)
        expect_eq(isPublicSuffix("co.uk"), true);
        expect_eq(isPublicSuffix("com.cn"), true);
        expect_eq(isPublicSuffix("org.au"), true);
        expect_eq(isPublicSuffix("github.io"), true);
        expect_eq(isPublicSuffix("nsw.edu.au"), true);
        expect_eq(isPublicSuffix("bbc.co.uk"), false);
        expect_eq(isPublicSuffix("127.0.0.1"), false);

        expect_eq(eqOptStr(publicSuffix("www.bbc.co.uk"), "co.uk"), true);
        expect_eq(eqOptStr(registrableDomain("www.bbc.co.uk"), "bbc.co.uk"), true);
        expect_eq(eqOptStr(registrableDomain("a.b.example.com.cn"), "example.com.cn"), true);
        expect_eq(eqOptStr(registrableDomain("news.abc.org.au"), "abc.org.au"), true);
        expect_eq(eqOptStr(registrableDomain("docs.user.github.io"), "user.github.io"), true);
        expect_eq(eqOptStr(registrableDomain("portal.school.nsw.edu.au"), "school.nsw.edu.au"), true);

        // Bare public suffixes, localhost, and IP literals have no registrableDomain
        expect_eq(registrableDomain("co.uk") == null, true);
        expect_eq(registrableDomain("github.io") == null, true);
        expect_eq(registrableDomain("localhost") == null, true);
        expect_eq(registrableDomain("127.0.0.1") == null, true);
        expect_eq(eqStr(siteKey("127.0.0.1"), "127.0.0.1"), true);
        expect_eq(eqStr(siteKey("localhost"), "localhost"), true);

        // Wildcard (`*.ck`, `*.kobe.jp`) and Exception (`!www.ck`, `!city.kobe.jp`) rules
        expect_eq(isPublicSuffix("foo.ck"), true);
        expect_eq(eqOptStr(publicSuffix("bar.foo.ck"), "foo.ck"), true);
        expect_eq(eqOptStr(registrableDomain("bar.foo.ck"), "bar.foo.ck"), true);
        expect_eq(isPublicSuffix("www.ck"), false);
        expect_eq(eqOptStr(publicSuffix("www.ck"), "ck"), true);
        expect_eq(eqOptStr(registrableDomain("www.ck"), "www.ck"), true);
        expect_eq(eqOptStr(registrableDomain("sub.www.ck"), "www.ck"), true);
        expect_eq(eqOptStr(registrableDomain("a.b.kobe.jp"), "a.b.kobe.jp"), true);
        expect_eq(eqOptStr(registrableDomain("sub.city.kobe.jp"), "city.kobe.jp"), true);
    });

    test("7. Site Boundaries — sameSiteHosts, schemefulSite, isSameSite & isCrossSite", () => {
        expect_eq(sameSiteHosts("a.bbc.co.uk", "B.BBC.CO.UK"), true);
        expect_eq(sameSiteHosts("a.user1.github.io", "b.user2.github.io"), false);

        // Schemeful SameSite (modern browser default)
        expect_eq(isSameSite("https://a.example.co.uk/p1", "https://b.example.co.uk:8443/p2"), true);
        expect_eq(isCrossSite("https://a.user1.github.io/", "https://b.user2.github.io/"), true);
        expect_eq(isSameSite("http://a.example.com/", "https://a.example.com/"), false);
        expect_eq(isCrossSite("http://a.example.com/", "https://a.example.com/"), true);

        // Schemeless SameSite
        expect_eq(isSameSiteSchemeless("http://a.example.com/", "https://b.example.com/"), true);
        expect_eq(sameSite("http://a.example.com/", "https://b.example.com/", false), true);
        expect_eq(sameSite("http://a.example.com/", "https://b.example.com/", true), false);

        // WebSocket & blob: normalization
        expect_eq(isSameSite("https://example.com/app", "wss://ws.example.com/socket"), true);
        expect_eq(isSameSite("blob:https://app.example.com/uuid-1", "https://cdn.example.com/a.js"), true);

        // Opaque origins are always cross-site
        expect_eq(isSameSite("data:text/plain,hi", "data:text/plain,hi"), false);
        expect_eq(isCrossSite("data:text/plain,hi", "https://example.com"), true);

        // schemefulSite serialization
        let sbuf: [128]u8 = [0; 128];
        const ss1 = schemefulSite("https://Sub.BBC.CO.UK:443/news?a=1", sbuf[0..]).?;
        expect_eq(eqStr(ss1, "https://bbc.co.uk"), true);
        const ss2 = schemefulSite("wss://api.example.com.cn:8443/ws", sbuf[0..]).?;
        expect_eq(eqStr(ss2, "https://example.com.cn"), true);
        expect_eq(schemefulSite("data:text/plain,hello", sbuf[0..]) == null, true);
    });

    test("8. URLPattern WPT — absent search/hash wildcard, relative without baseURL, baseURL escaping, relative pathname, port/IDNA/regexp validation", () => {
        // 1. Absent search/hash defaults to "*" instead of ""
        const p_q = URLPattern.fromString("?bar", "https://example.com/foo#baz").?;
        expect_eq(eqStr(p_q.pathname, "/foo"), true);
        expect_eq(eqStr(p_q.search, "bar"), true);
        expect_eq(eqStr(p_q.hash, "*"), true);

        const p_p = URLPattern.fromString("/foo", "https://example.com/bar?x=1#y").?;
        expect_eq(eqStr(p_p.pathname, "/foo"), true);
        expect_eq(eqStr(p_p.search, "*"), true);
        expect_eq(eqStr(p_p.hash, "*"), true);

        // 2. Relative constructor strings without baseURL must fail (return null)
        expect_eq(URLPattern.fromString("/foo", null) == null, true);
        expect_eq(URLPattern.fromString("?foo", null) == null, true);
        expect_eq(URLPattern.fromString("#foo", null) == null, true);
        expect_eq(URLPattern.fromString("//example.com/foo", null) == null, true);

        // 3. Inherited baseURL components escape pattern metacharacters
        const p_esc = URLPattern.fromString("#foo", "https://example.com/?q=*&v=?&hmm={}&umm=()").?;
        expect_eq(eqStr(p_esc.hash, "foo"), true);
        expect_eq(eqStr(p_esc.search, "q=\\*&v=\\?&hmm=\\{\\}&umm=\\(\\)"), true);

        // 4a. Relative init.pathname resolved against baseURL
        const p_rel = URLPattern.fromInit(URLPatternInit{
            pathname: "bar",
            baseURL: "https://example.com/foo/baz",
        }).?;
        expect_eq(eqStr(p_rel.pathname, "/foo/bar"), true);
        expect_eq(p_rel.testUrl("https://example.com/foo/bar", null), true);

        // 4b. Port > 65535 and non-digit port rejected
        expect_eq(URLPattern.fromInit(URLPatternInit{ port: "65536" }) == null, true);
        expect_eq(URLPattern.fromInit(URLPatternInit{ port: "abc" }) == null, true);
        const p_port = URLPattern.fromInit(URLPatternInit{ protocol: "https", port: "443" }).?;
        expect_eq(eqStr(p_port.port, ""), true);

        // 4c. IDNA/punycode hostname canonicalization
        const p_idna = URLPattern.fromString("https://bücher.example/books", null).?;
        expect_eq(eqStr(p_idna.hostname, "xn--bcher-kva.example"), true);

        // 4d. Invalid group regexp and duplicate group names rejected
        expect_eq(URLPattern.fromString("https://example.com/(:a(b))", null) == null, true);
        expect_eq(URLPattern.fromString("https://example.com/([a-z)", null) == null, true);
        expect_eq(URLPattern.fromString("https://example.com/(*foo)", null) == null, true);
        expect_eq(URLPattern.fromString("https://example.com/:id/:id", null) == null, true);
        // Non-capturing nested group `((?:...))` is valid
        const p_nc = URLPattern.fromString("https://example.com/:kind((?:foo|bar))", null).?;
        expect_eq(p_nc.hasRegExpGroups(), true);
    });

    test("9. URLPattern WPT — FullWildcard implicit prefix & modifiers (*?, *+, **)", () => {
        // Optional full wildcard `/*?` steals implicit `/` prefix and parses `?` modifier
        const p_opt = URLPattern.fromInit(URLPatternInit{ pathname: "/foo/*?" }).?;
        expect_eq(p_opt.testUrl("https://example.com/foo/bar", null), true);
        expect_eq(p_opt.testUrl("https://example.com/foo/bar/baz", null), true);
        expect_eq(p_opt.testUrl("https://example.com/foo/", null), true);
        expect_eq(p_opt.testUrl("https://example.com/foo", null), true);
        expect_eq(p_opt.testUrl("https://example.com/foobar", null), false);

        const r_bar = p_opt.exec("https://example.com/foo/bar/baz", null).?;
        expect_eq(eqOptStr(r_bar.pathname.get("0"), "bar/baz"), true);
        const r_empty = p_opt.exec("https://example.com/foo/", null).?;
        expect_eq(eqOptStr(r_empty.pathname.get("0"), ""), true);
        const r_omit = p_opt.exec("https://example.com/foo", null).?;
        expect_eq(r_omit.pathname.has("0"), true);
        expect_eq(r_omit.pathname.get("0") == null, true);

        // One-or-more full wildcard `/*+` requires the `/` prefix
        const p_plus = URLPattern.fromInit(URLPatternInit{ pathname: "/foo/*+" }).?;
        expect_eq(p_plus.testUrl("https://example.com/foo/bar", null), true);
        expect_eq(p_plus.testUrl("https://example.com/foo/", null), true);
        expect_eq(p_plus.testUrl("https://example.com/foo", null), false);

        // Zero-or-more full wildcard `/**`
        const p_star = URLPattern.fromInit(URLPatternInit{ pathname: "/foo/**" }).?;
        expect_eq(p_star.testUrl("https://example.com/foo", null), true);
        expect_eq(p_star.testUrl("https://example.com/foo/a/b", null), true);
        expect_eq(p_star.testUrl("https://example.com/foobar", null), false);
    });
}
