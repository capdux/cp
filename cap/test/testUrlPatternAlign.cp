// Source: Comprehensive WHATWG URLPattern / moli alignment test suite covering WPT urlpattern.any.html edge cases.

import { test, expect_eq } from "cap:test";
import {
    URLPattern,
    URLPatternInit,
    URLPatternOptions,
} from "cap:url/pattern";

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
    test("1. Brace groups {..} & canonical pattern string serialization (WPT /foo{/bar} etc.)", () => {
        // /foo{/bar} -> canonical pathname "/foo/bar"
        const p1 = URLPattern.fromInit(URLPatternInit{ pathname: "/foo{/bar}" }).?;
        expect_eq(eqStr(p1.pathname, "/foo/bar"), true);
        expect_eq(p1.testInit(URLPatternInit{ pathname: "/foo/bar" }), true);
        expect_eq(p1.testInit(URLPatternInit{ pathname: "/foo" }), false);
        expect_eq(p1.testInit(URLPatternInit{ pathname: "/foo/" }), false);
        expect_eq(p1.testInit(URLPatternInit{ pathname: "/foo/bar/baz" }), false);

        // /foo{/bar}? / + / *
        const p_opt = URLPattern.fromInit(URLPatternInit{ pathname: "/foo{/bar}?" }).?;
        expect_eq(eqStr(p_opt.pathname, "/foo{/bar}?"), true);
        expect_eq(p_opt.testInit(URLPatternInit{ pathname: "/foo" }), true);
        expect_eq(p_opt.testInit(URLPatternInit{ pathname: "/foo/bar" }), true);
        expect_eq(p_opt.testInit(URLPatternInit{ pathname: "/foo/" }), false);

        const p_plus = URLPattern.fromInit(URLPatternInit{ pathname: "/foo{/bar}+" }).?;
        expect_eq(p_plus.testInit(URLPatternInit{ pathname: "/foo/bar" }), true);
        expect_eq(p_plus.testInit(URLPatternInit{ pathname: "/foo/bar/bar" }), true);
        expect_eq(p_plus.testInit(URLPatternInit{ pathname: "/foo" }), false);

        const p_star = URLPattern.fromInit(URLPatternInit{ pathname: "/foo{/bar}*" }).?;
        expect_eq(p_star.testInit(URLPatternInit{ pathname: "/foo" }), true);
        expect_eq(p_star.testInit(URLPatternInit{ pathname: "/foo/bar/bar" }), true);

        // Canonical pattern string generation edge cases (WPT §4.4)
        expect_eq(eqStr(URLPattern.fromInit(URLPatternInit{ pathname: "(foo)(.*)" }).?.pathname, "(foo)(.*)"), true);
        expect_eq(eqStr(URLPattern.fromInit(URLPatternInit{ pathname: "{:foo}{(.*)}" }).?.pathname, "{:foo}(.*)"), true);
        expect_eq(eqStr(URLPattern.fromInit(URLPatternInit{ pathname: "{:foo}{(.*)bar}" }).?.pathname, ":foo{*bar}"), true);
        expect_eq(eqStr(URLPattern.fromInit(URLPatternInit{ pathname: "{:foo}{bar(.*)}" }).?.pathname, ":foo{bar*}"), true);
        expect_eq(eqStr(URLPattern.fromInit(URLPatternInit{ pathname: "{:foo}:bar(.*)" }).?.pathname, ":foo:bar(.*)"), true);
        expect_eq(eqStr(URLPattern.fromInit(URLPatternInit{ pathname: "{:foo}?(.*)" }).?.pathname, ":foo?*"), true);
        expect_eq(eqStr(URLPattern.fromInit(URLPatternInit{ pathname: "{:foo\\.bar}" }).?.pathname, "{:foo.bar}"), true);
        expect_eq(eqStr(URLPattern.fromInit(URLPatternInit{ pathname: ":foo\\bar" }).?.pathname, "{:foo}bar"), true);
        expect_eq(eqStr(URLPattern.fromInit(URLPatternInit{ pathname: ":foo{}(.*)" }).?.pathname, "{:foo}(.*)"), true);
        expect_eq(eqStr(URLPattern.fromInit(URLPatternInit{ pathname: ":foo{}bar" }).?.pathname, "{:foo}bar"), true);
        expect_eq(eqStr(URLPattern.fromInit(URLPatternInit{ pathname: ":foo{}?bar" }).?.pathname, "{:foo}bar"), true);
        expect_eq(eqStr(URLPattern.fromInit(URLPatternInit{ pathname: "*{}**?" }).?.pathname, "*(.*)?"), true);
        expect_eq(eqStr(URLPattern.fromInit(URLPatternInit{ pathname: ":foo(baz)(.*)" }).?.pathname, ":foo(baz)(.*)"), true);
        expect_eq(eqStr(URLPattern.fromInit(URLPatternInit{ pathname: "*\\/*" }).?.pathname, "*/{*}"), true);
        expect_eq(eqStr(URLPattern.fromInit(URLPatternInit{ pathname: "/:foo\\bar" }).?.pathname, "{/:foo}bar"), true);

        // Nested / unclosed braces must fail
        expect_eq(URLPattern.fromString("https://{sub{.}}example.com/foo", null) == null, true);
        expect_eq(URLPattern.fromString("https://foo{{@}}example.com", null) == null, true);
        expect_eq(URLPattern.fromString("https://foo{@example.com", null) == null, true);
    });

    test("2. Lazy SegmentWildcard matching & group backtracking ({:foo}(.*), {:foo}bar, {:foo}(barbaz))", () => {
        const p1 = URLPattern.fromInit(URLPatternInit{ pathname: "{:foo}(.*)" }).?;
        const r1 = p1.execInit(URLPatternInit{ pathname: "foobarbaz" }).?;
        expect_eq(eqOptStr(r1.pathname.get("foo"), "f"), true);
        expect_eq(eqOptStr(r1.pathname.get("0"), "oobarbaz"), true);

        const p2 = URLPattern.fromInit(URLPatternInit{ pathname: "{:foo}(barbaz)" }).?;
        const r2 = p2.execInit(URLPatternInit{ pathname: "foobarbaz" }).?;
        expect_eq(eqOptStr(r2.pathname.get("foo"), "foo"), true);
        expect_eq(eqOptStr(r2.pathname.get("0"), "barbaz"), true);

        const p3 = URLPattern.fromInit(URLPatternInit{ pathname: "{:foo}bar" }).?;
        const r3 = p3.execInit(URLPatternInit{ pathname: "foobar" }).?;
        expect_eq(eqOptStr(r3.pathname.get("foo"), "foo"), true);
    });

    test("3. Unicode group names & ECMAScript v-mode RegExp validation/matching", () => {
        // Non-ASCII regexp rejected
        expect_eq(URLPattern.fromInit(URLPatternInit{ protocol: "(café)" }) == null, true);
        expect_eq(URLPattern.fromInit(URLPatternInit{ pathname: "(café)" }) == null, true);
        expect_eq(URLPattern.fromString("(café)://foo", null) == null, true);

        // Unicode ID_Start / ID_Continue group names
        const p_cafe = URLPattern.fromInit(URLPatternInit{ pathname: "/:café" }).?;
        expect_eq(eqOptStr(p_cafe.execInit(URLPatternInit{ pathname: "/foo" }).?.pathname.get("café"), "foo"), true);

        const p_wp = URLPattern.fromInit(URLPatternInit{ pathname: "/:℘" }).?;
        expect_eq(eqOptStr(p_wp.execInit(URLPatternInit{ pathname: "/foo" }).?.pathname.get("℘"), "foo"), true);

        const p_cjk = URLPattern.fromInit(URLPatternInit{ pathname: "/:㐀" }).?;
        expect_eq(eqOptStr(p_cjk.execInit(URLPatternInit{ pathname: "/foo" }).?.pathname.get("㐀"), "foo"), true);

        const p_smp = URLPattern.fromInit(URLPatternInit{ pathname: "test/:a𐑐b" }).?;
        expect_eq(eqOptStr(p_smp.execInit(URLPatternInit{ pathname: "test/foo" }).?.pathname.get("a𐑐b"), "foo"), true);

        const p_extb = URLPattern.fromInit(URLPatternInit{ pathname: "/:𠀀" }).?;
        expect_eq(eqOptStr(p_extb.execInit(URLPatternInit{ pathname: "/foo" }).?.pathname.get("𠀀"), "foo"), true);

        const p_vs = URLPattern.fromInit(URLPatternInit{ pathname: ":a󠄀b" }).?;
        expect_eq(p_vs.testInit(URLPatternInit{ pathname: "hi" }), true);

        // Emoji is NOT ID_Start
        expect_eq(URLPattern.fromInit(URLPatternInit{ pathname: ":🚲" }) == null, true);

        // Invalid escapes & PCRE syntax rejected
        expect_eq(URLPattern.fromInit(URLPatternInit{ pathname: "/(\\m)" }) == null, true);
        expect_eq(URLPattern.fromString("(\\H):", null) == null, true);
        expect_eq(URLPattern.fromString("((?R)):", null) == null, true);

        // ECMAScript v-mode set subtraction `--` and intersection `&&`
        const p_sub = URLPattern.fromInit(URLPatternInit{ pathname: "/([[a-z]--a])" }).?;
        expect_eq(p_sub.testInit(URLPatternInit{ pathname: "/a" }), false);
        expect_eq(p_sub.testInit(URLPatternInit{ pathname: "/z" }), true);

        const p_and = URLPattern.fromInit(URLPatternInit{ pathname: "/([\\d&&[0-1]])" }).?;
        expect_eq(p_and.testInit(URLPatternInit{ pathname: "/0" }), true);
        expect_eq(p_and.testInit(URLPatternInit{ pathname: "/3" }), false);

        // Nested named regexp groups `(?<x>...)`
        const p_ng1 = URLPattern.fromInit(URLPatternInit{ pathname: "/:foo((?<x>a))" }).?;
        const r_ng1 = p_ng1.execInit(URLPatternInit{ pathname: "/a" }).?;
        expect_eq(eqOptStr(r_ng1.pathname.get("foo"), "a"), true);

        const p_ng2 = URLPattern.fromInit(URLPatternInit{ pathname: "/foo/(bar(?<x>baz))" }).?;
        const r_ng2 = p_ng2.execInit(URLPatternInit{ pathname: "/foo/barbaz" }).?;
        expect_eq(eqOptStr(r_ng2.pathname.get("0"), "barbaz"), true);
    });

    test("4. Canonicalization: protocol, userinfo, hostname, IPv6, port, pathname, search, hash", () => {
        // Protocol input validation
        const p_any_proto = URLPattern.fromInit(URLPatternInit{ protocol: "(.*)" }).?;
        expect_eq(p_any_proto.testInit(URLPatternInit{ protocol: "cafe" }), true);
        expect_eq(p_any_proto.testInit(URLPatternInit{ protocol: "café" }), false);

        // Username & password percent-encoding
        const p_user = URLPattern.fromInit(URLPatternInit{ username: "café" }).?;
        expect_eq(eqStr(p_user.username, "caf%C3%A9"), true);
        expect_eq(p_user.testInit(URLPatternInit{ username: "café" }), true);

        const p_pass = URLPattern.fromInit(URLPatternInit{ password: "café" }).?;
        expect_eq(eqStr(p_pass.password, "caf%C3%A9"), true);
        expect_eq(p_pass.testInit(URLPatternInit{ password: "café" }), true);

        // Hostname IDNA, tab/newline strip, truncation at / \ ? #, forbidden chars rejected
        const p_idna1 = URLPattern.fromInit(URLPatternInit{ hostname: "café.com" }).?;
        expect_eq(eqStr(p_idna1.hostname, "xn--caf-dma.com"), true);
        expect_eq(p_idna1.testInit(URLPatternInit{ hostname: "café.com" }), true);

        const p_idna2 = URLPattern.fromString("http://🚲.com/", null).?;
        expect_eq(eqStr(p_idna2.hostname, "xn--h78h.com"), true);

        expect_eq(eqStr(URLPattern.fromInit(URLPatternInit{ hostname: "bad\nhostname" }).?.hostname, "badhostname"), true);
        expect_eq(eqStr(URLPattern.fromInit(URLPatternInit{ hostname: "bad\rhostname" }).?.hostname, "badhostname"), true);
        expect_eq(eqStr(URLPattern.fromInit(URLPatternInit{ hostname: "bad\thostname" }).?.hostname, "badhostname"), true);
        expect_eq(eqStr(URLPattern.fromInit(URLPatternInit{ hostname: "bad#hostname" }).?.hostname, "bad"), true);
        expect_eq(eqStr(URLPattern.fromInit(URLPatternInit{ hostname: "bad/hostname" }).?.hostname, "bad"), true);
        expect_eq(eqStr(URLPattern.fromInit(URLPatternInit{ hostname: "bad\\\\hostname" }).?.hostname, "bad"), true);
        expect_eq(eqStr(URLPattern.fromInit(URLPatternInit{ protocol: "http", hostname: "example.com\\?ignoredsearch" }).?.hostname, "example.com"), true);

        expect_eq(URLPattern.fromInit(URLPatternInit{ hostname: "bad hostname" }) == null, true);
        expect_eq(URLPattern.fromInit(URLPatternInit{ hostname: "bad%hostname" }) == null, true);
        expect_eq(URLPattern.fromInit(URLPatternInit{ hostname: "bad\\:hostname" }) == null, true);
        expect_eq(URLPattern.fromInit(URLPatternInit{ hostname: "bad<hostname" }) == null, true);
        expect_eq(URLPattern.fromInit(URLPatternInit{ hostname: "bad@hostname" }) == null, true);
        expect_eq(URLPattern.fromInit(URLPatternInit{ hostname: "bad[hostname" }) == null, true);
        expect_eq(URLPattern.fromInit(URLPatternInit{ hostname: "bad]hostname" }) == null, true);
        expect_eq(URLPattern.fromInit(URLPatternInit{ hostname: "bad^hostname" }) == null, true);
        expect_eq(URLPattern.fromInit(URLPatternInit{ hostname: "bad|hostname" }) == null, true);

        // IPv6 hostname canonicalization
        const p_v6 = URLPattern.fromString("http://[\\:\\:AB\\::num]/", null).?;
        expect_eq(eqStr(p_v6.hostname, "[\\:\\:ab\\::num]"), true);
        expect_eq(p_v6.testUrl("http://[::ab:1]/", null), true);
        expect_eq(URLPattern.fromInit(URLPatternInit{ hostname: "[\\:\\:xY\\::num]" }) == null, true);
        expect_eq(URLPattern.fromInit(URLPatternInit{ hostname: "{[\\:\\:fé\\::num]}" }) == null, true);
        expect_eq(URLPattern.fromInit(URLPatternInit{ hostname: "*\\:1]" }) == null, true);

        // Port canonicalization
        const p_port_sp = URLPattern.fromInit(URLPatternInit{ protocol: "http", port: "80 " }).?;
        expect_eq(eqStr(p_port_sp.port, "80"), true);
        expect_eq(p_port_sp.testInit(URLPatternInit{ protocol: "http", port: "80" }), false);
        expect_eq(URLPattern.fromInit(URLPatternInit{ protocol: "http", port: "100000" }) == null, true);

        const p_port80 = URLPattern.fromInit(URLPatternInit{ port: "80" }).?;
        expect_eq(p_port80.testInit(URLPatternInit{ port: "8\t0" }), true);
        expect_eq(p_port80.testInit(URLPatternInit{ port: "80x" }), true);
        expect_eq(p_port80.testInit(URLPatternInit{ port: "80?x" }), true);
        expect_eq(p_port80.testInit(URLPatternInit{ port: "80\\x" }), true);

        const p_port_any = URLPattern.fromInit(URLPatternInit{ port: "(.*)" }).?;
        expect_eq(p_port_any.testInit(URLPatternInit{ port: "invalid80" }), false);

        // Pathname dot-segments, percent-encoding, relative baseURL, opaque vs standard
        const p_dot = URLPattern.fromInit(URLPatternInit{ pathname: "/foo/../bar" }).?;
        expect_eq(eqStr(p_dot.pathname, "/bar"), true);

        const p_fb = URLPattern.fromInit(URLPatternInit{ pathname: "/foo/bar" }).?;
        expect_eq(p_fb.testInit(URLPatternInit{ pathname: "/foo/./bar" }), true);
        expect_eq(p_fb.testInit(URLPatternInit{ pathname: "foo/bar", baseURL: "https://example.com" }), true);
        expect_eq(p_fb.testUrl("./foo/bar", "https://example.com"), true);

        expect_eq(eqStr(URLPattern.fromInit(URLPatternInit{ pathname: "./foo/bar", baseURL: "https://example.com" }).?.pathname, "/foo/bar"), true);
        expect_eq(eqStr(URLPattern.fromInit(URLPatternInit{ pathname: "", baseURL: "https://example.com" }).?.pathname, "/"), true);
        expect_eq(eqStr(URLPattern.fromInit(URLPatternInit{ pathname: "{/bar}", baseURL: "https://example.com/foo/" }).?.pathname, "/bar"), true);
        expect_eq(eqStr(URLPattern.fromInit(URLPatternInit{ pathname: "\\/bar", baseURL: "https://example.com/foo/" }).?.pathname, "/bar"), true);
        expect_eq(eqStr(URLPattern.fromInit(URLPatternInit{ pathname: "b", baseURL: "https://example.com/foo/" }).?.pathname, "/foo/b"), true);
        expect_eq(eqStr(URLPattern.fromInit(URLPatternInit{ pathname: ":name.html", baseURL: "https://example.com" }).?.pathname, "/:name.html"), true);

        expect_eq(eqStr(URLPattern.fromInit(URLPatternInit{ pathname: "/café" }).?.pathname, "/caf%C3%A9"), true);
        expect_eq(eqStr(URLPattern.fromInit(URLPatternInit{ pathname: "/foo\\{" }).?.pathname, "/foo%7B"), true);
        expect_eq(eqStr(URLPattern.fromInit(URLPatternInit{ pathname: "var x = 1;" }).?.pathname, "var%20x%20=%201;"), true);
        expect_eq(eqStr(URLPattern.fromInit(URLPatternInit{ protocol: "javascript", pathname: "var x = 1;" }).?.pathname, "var x = 1;"), true);
        expect_eq(eqStr(URLPattern.fromInit(URLPatternInit{ protocol: "(data|javascript)", pathname: "var x = 1;" }).?.pathname, "var x = 1;"), true);
        expect_eq(eqStr(URLPattern.fromInit(URLPatternInit{ protocol: "(https|javascript)", pathname: "var x = 1;" }).?.pathname, "var%20x%20=%201;"), true);

        // Search & Hash percent-encoding
        expect_eq(eqStr(URLPattern.fromInit(URLPatternInit{ search: "q=café" }).?.search, "q=caf%C3%A9"), true);
        expect_eq(eqStr(URLPattern.fromInit(URLPatternInit{ hash: "café" }).?.hash, "caf%C3%A9"), true);
    });

    test("5. Constructor string state machine (§2.2.2) & opaque baseURL rejection", () => {
        const p1 = URLPattern.fromString("http{s}?://{*.}?example.com/:product/:endpoint", null).?;
        const r1 = p1.exec("https://sub.example.com/foo/bar", null).?;
        expect_eq(eqOptStr(r1.hostname.get("0"), "sub"), true);
        expect_eq(eqOptStr(r1.pathname.get("product"), "foo"), true);
        expect_eq(eqOptStr(r1.pathname.get("endpoint"), "bar"), true);

        expect_eq(eqStr(URLPattern.fromString("https://{sub.}?example.com/foo", null).?.hostname, "{sub.}?example.com"), true);
        expect_eq(eqStr(URLPattern.fromString("https://(sub.)?example.com/foo", null).?.hostname, "(sub.)?example.com"), true);
        const p_re_host = URLPattern.fromString("https://(sub.)?example(.com/)foo", null).?;
        expect_eq(eqStr(p_re_host.hostname, "(sub.)?example(.com/)foo"), true);
        expect_eq(eqStr(p_re_host.pathname, "*"), true);

        // Modifier `?` vs escaped search prefix `\?`
        expect_eq(eqStr(URLPattern.fromString("https://example.com/*?foo", null).?.pathname, "/*?foo"), true);
        const p_esc_q1 = URLPattern.fromString("https://example.com/*\\?foo", null).?;
        expect_eq(eqStr(p_esc_q1.pathname, "/*"), true);
        expect_eq(eqStr(p_esc_q1.search, "foo"), true);

        expect_eq(eqStr(URLPattern.fromString("https://example.com/:name?foo", null).?.pathname, "/:name?foo"), true);
        const p_esc_q2 = URLPattern.fromString("https://example.com/:name\\?foo", null).?;
        expect_eq(eqStr(p_esc_q2.pathname, "/:name"), true);
        expect_eq(eqStr(p_esc_q2.search, "foo"), true);

        const p_esc_q3 = URLPattern.fromString("https://example.com/{bar}\\?foo", null).?;
        expect_eq(eqStr(p_esc_q3.pathname, "/bar"), true);
        expect_eq(eqStr(p_esc_q3.search, "foo"), true);

        // Opaque schemes & default empty vs wildcard components
        expect_eq(URLPattern.fromString("data:foobar", null) == null, true);
        const p_data1 = URLPattern.fromString("data\\:foobar", null).?;
        expect_eq(eqStr(p_data1.protocol, "data"), true);
        expect_eq(eqStr(p_data1.hostname, ""), true);
        expect_eq(eqStr(p_data1.pathname, "foobar"), true);

        const p_data2 = URLPattern.fromString("data:", null).?;
        expect_eq(eqStr(p_data2.hostname, ""), true);
        expect_eq(eqStr(p_data2.port, ""), true);
        expect_eq(eqStr(p_data2.pathname, ""), true);

        const p_foo = URLPattern.fromString("foo://bar", null).?;
        expect_eq(eqStr(p_foo.pathname, "*"), true);
        expect_eq(eqStr(p_foo.port, ""), true);

        const p_user_at = URLPattern.fromString("https://foo@example.com", null).?;
        expect_eq(eqStr(p_user_at.username, "foo"), true);
        expect_eq(eqStr(p_user_at.pathname, "*"), true);

        const p_up1 = URLPattern.fromString("https://foo\\:bar@example.com", null).?;
        expect_eq(eqStr(p_up1.username, "foo"), true);
        expect_eq(eqStr(p_up1.password, "bar"), true);

        const p_up2 = URLPattern.fromString("https://\\:bar@example.com", null).?;
        expect_eq(eqStr(p_up2.username, ""), true);
        expect_eq(eqStr(p_up2.password, "bar"), true);

        const p_up3 = URLPattern.fromString("https://:user::pass@example.com", null).?;
        expect_eq(eqStr(p_up3.username, ":user"), true);
        expect_eq(eqStr(p_up3.password, ":pass"), true);

        const p_up4 = URLPattern.fromString("https\\:foo\\:bar@example.com", null).?;
        expect_eq(eqStr(p_up4.protocol, "https"), true);
        expect_eq(eqStr(p_up4.username, "foo"), true);
        expect_eq(eqStr(p_up4.password, "bar"), true);
        expect_eq(eqStr(p_up4.hostname, "example.com"), true);
        expect_eq(p_up4.testUrl("https:foo:bar@example.com", null), true);

        const p_up5 = URLPattern.fromString("https://foo{\\:}bar@example.com", null).?;
        expect_eq(eqStr(p_up5.username, "foo%3Abar"), true);

        const p_rel_colon = URLPattern.fromString("data{\\:}channel.html", "https://example.com").?;
        expect_eq(eqStr(p_rel_colon.pathname, "/data\\:channel.html"), true);

        const p_js = URLPattern.fromString("data\\:text/javascript,let x = 100/:tens?5;", null).?;
        expect_eq(p_js.testUrl("data:text/javascript,let x = 100/5;", null), true);

        // Opaque URL cannot be baseURL for relative match input
        const p_star = URLPattern.fromInit(URLPatternInit{ pathname: "*" }).?;
        expect_eq(p_star.testUrl("foo", "data:data-urls-cannot-be-base-urls"), false);

        // ignoreCase applies ONLY to pathname/search/hash (not username)
        const p_ic = URLPattern.fromInitOpts(
            URLPatternInit{ username: "Alice", pathname: "/Docs" },
            URLPatternOptions{ ignoreCase: true },
        ).?;
        expect_eq(p_ic.testInit(URLPatternInit{ username: "Alice", pathname: "/docs" }), true);
        expect_eq(p_ic.testInit(URLPatternInit{ username: "alice", pathname: "/docs" }), false);

        // hasRegExpGroups
        expect_eq(URLPattern.fromInit(URLPatternInit{ pathname: "/foo/*" }).?.hasRegExpGroups(), false);
        expect_eq(URLPattern.fromInit(URLPatternInit{ pathname: "/foo/(.*)" }).?.hasRegExpGroups(), false);
        expect_eq(URLPattern.fromInit(URLPatternInit{ pathname: "/foo/([^\\/]+?)" }).?.hasRegExpGroups(), false);
        expect_eq(URLPattern.fromInit(URLPatternInit{ pathname: "/foo/(\\d+)" }).?.hasRegExpGroups(), true);
    });

    test("6. WPT last-4: WTF-8 lone surrogates -> U+FFFD & FullWildcard (.*) serialization", () => {
        // 1. Lone UTF-16 surrogates in WTF-8 (`\ud83d \udeb2` = 0xED 0xA0 0xBD 0x20 0xED 0xBA 0xB2)
        // must normalize to U+FFFD (`%EF%BF%BD%20%EF%BF%BD`) across pathname/username/password/search/hash
        const lone_surr_bytes: [7]u8 = [0xED, 0xA0, 0xBD, 0x20, 0xED, 0xBA, 0xB2];
        const lone_surr: string = lone_surr_bytes[0..];
        const p_ls_path = URLPattern.fromInit(URLPatternInit{ pathname: lone_surr }).?;
        expect_eq(eqStr(p_ls_path.pathname, "%EF%BF%BD%20%EF%BF%BD"), true);
        expect_eq(eqStr(URLPattern.fromInit(URLPatternInit{ username: lone_surr }).?.username, "%EF%BF%BD%20%EF%BF%BD"), true);
        expect_eq(eqStr(URLPattern.fromInit(URLPatternInit{ password: lone_surr }).?.password, "%EF%BF%BD%20%EF%BF%BD"), true);
        expect_eq(eqStr(URLPattern.fromInit(URLPatternInit{ search: lone_surr }).?.search, "%EF%BF%BD%20%EF%BF%BD"), true);
        expect_eq(eqStr(URLPattern.fromInit(URLPatternInit{ hash: lone_surr }).?.hash, "%EF%BF%BD%20%EF%BF%BD"), true);
        // Hostname with lone surrogates must fail (U+FFFD is invalid in hostname)
        expect_eq(URLPattern.fromInit(URLPatternInit{ hostname: lone_surr }) == null, true);

        // 2-4. FullWildcard serialization after non-FixedText part must remain `(.*)` (not `*`)
        expect_eq(eqStr(URLPattern.fromInit(URLPatternInit{ pathname: "(foo)(.*)" }).?.pathname, "(foo)(.*)"), true);
        const p_star_opt = URLPattern.fromInit(URLPatternInit{ pathname: "*{}**?" }).?;
        expect_eq(eqStr(p_star_opt.pathname, "*(.*)?"), true);
        // ECMAScript 262 §22.2.2.5.1: Optional zero-width FullWildcard rejects empty match -> group "1" is null (undefined)
        const r_star_opt = p_star_opt.execInit(URLPatternInit{ pathname: "foobar" }).?;
        expect_eq(eqOptStr(r_star_opt.pathname.get("0"), "foobar"), true);
        expect_eq(r_star_opt.pathname.has("1"), true);
        expect_eq(r_star_opt.pathname.get("1") == null, true);
        expect_eq(eqStr(URLPattern.fromInit(URLPatternInit{ pathname: ":foo(baz)(.*)" }).?.pathname, ":foo(baz)(.*)"), true);
    });
}
