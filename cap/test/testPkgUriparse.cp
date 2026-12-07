// Tests for uriparse (crates.io/uriparse@0.6.4)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    URI,
    URIBuilder,
    URIReference,
    RelativeReference,
    Scheme,
    RegisteredScheme,
    registeredSchemeFromName,
    Authority,
    Ipv4Addr,
    Ipv6Addr,
    Path,
    FormQuery,
    TemplateContext,
    expandUriTemplate,
    DataUri,
    Urn,
    posixPathToFileUri,
    fileUriToPosixPath,
    MailtoUri,
    iriToUri,
    uriToIri,
    matchPathPattern,
    diffRelativeUri,
    canonicalizeUriString,
    urisEquivalent,
    LinkHeader,
    ConnectionDsn,
    UriPolicy,
    checkUriStringPolicy,
    SipUri,
    GitRemoteUri,
    DidUri,
} from "uriparse";

test("uriparse: RFC 3986 strict URI parse, normalize, builder, and IPv4/IPv6", () => {
    const alloc = std.testing.allocator;

    let u = try URI.parse(alloc, "HTTP://User@ExAmPlE.CoM:80/a/b/../c/%7euser?k=1#frag");
    defer u.deinit();
    expect(u.scheme().eqlStr("http")).toBe(true);
    expect(u.scheme().isRegistered()).toBe(true);
    expect(registeredSchemeFromName("HTTPS").? == RegisteredScheme.HTTPS).toBe(true);

    try u.normalize();
    u.removeDefaultPort();
    const s = try u.toString(alloc);
    defer alloc.free(s);
    expect(std.mem.eql(u8, s, "http://User@example.com/a/c/~user?k=1#frag")).toBe(true);

    // Strict IPv4 rejects leading zeros
    let v4_err = false;
    * = Ipv4Addr.parse("01.2.3.4") catch { v4_err = true; };
    expect(v4_err).toBe(true);

    // IPv6 canonical compression
    const v6 = try Ipv6Addr.parse("2001:0db8:0000:0000:0000:0000:0000:0001");
    const v6_s = try v6.toString(alloc);
    defer alloc.free(v6_s);
    expect(std.mem.eql(u8, v6_s, "2001:db8::1")).toBe(true);

    // URIBuilder
    let b = URIBuilder.init(alloc);
    defer b.deinit();
    try b.setScheme("https");
    try b.setAuthority("api.example.com:8443");
    try b.setPath("/v1/items");
    try b.setQuery("limit=10");
    let built = try b.build();
    defer built.deinit();
    const bs = try built.toString(alloc);
    defer alloc.free(bs);
    expect(std.mem.eql(u8, bs, "https://api.example.com:8443/v1/items?limit=10")).toBe(true);
});

test("uriparse: RFC 3986 Section 5.4 reference resolution test vectors", () => {
    const alloc = std.testing.allocator;
    let base = try URI.parse(alloc, "http://a/b/c/d;p?q");
    defer base.deinit();

    let r1 = try base.resolveStr(alloc, "g");
    defer r1.deinit();
    const s1 = try r1.toString(alloc);
    defer alloc.free(s1);
    expect(std.mem.eql(u8, s1, "http://a/b/c/g")).toBe(true);

    let r2 = try base.resolveStr(alloc, "../g");
    defer r2.deinit();
    const s2 = try r2.toString(alloc);
    defer alloc.free(s2);
    expect(std.mem.eql(u8, s2, "http://a/b/g")).toBe(true);

    let r3 = try base.resolveStr(alloc, "../../g");
    defer r3.deinit();
    const s3 = try r3.toString(alloc);
    defer alloc.free(s3);
    expect(std.mem.eql(u8, s3, "http://a/g")).toBe(true);

    let r4 = try base.resolveStr(alloc, "?y");
    defer r4.deinit();
    const s4 = try r4.toString(alloc);
    defer alloc.free(s4);
    expect(std.mem.eql(u8, s4, "http://a/b/c/d;p?y")).toBe(true);

    let r5 = try base.resolveStr(alloc, "#s");
    defer r5.deinit();
    const s5 = try r5.toString(alloc);
    defer alloc.free(s5);
    expect(std.mem.eql(u8, s5, "http://a/b/c/d;p?q#s")).toBe(true);
});

test("uriparse: RFC 6570 Templates, FormQuery, data: (cap:base64), URN, file:, Link, DSN, Policy", () => {
    const alloc = std.testing.allocator;

    // RFC 6570 Template
    let ctx = TemplateContext.init(alloc);
    defer ctx.deinit();
    try ctx.setString("id", "42");
    try ctx.setString("q", "hello world");
    const expanded = try expandUriTemplate(alloc, "https://api.example.com/users/{id}{?q}", &ctx);
    defer alloc.free(expanded);
    expect(std.mem.eql(u8, expanded, "https://api.example.com/users/42?q=hello%20world")).toBe(true);

    // data: URI via cap:base64
    let du = try DataUri.parse(alloc, "data:text/plain;charset=utf-8;base64,SGVsbG8gV29ybGQ=");
    defer du.deinit();
    expect(std.mem.eql(u8, du.asBytes(), "Hello World")).toBe(true);

    // RFC 8141 URN
    let urn_a = try Urn.parse(alloc, "urn:EXAMPLE:a123,z456?+r=1#=f");
    defer urn_a.deinit();
    let urn_b = try Urn.parse(alloc, "urn:example:a123,z456");
    defer urn_b.deinit();
    expect(urn_a.urnEquivalent(&urn_b)).toBe(true);

    // Route pattern matching
    const m = matchPathPattern("/users/:id/files/*rest", "/users/99/files/docs/readme.md");
    expect(m.matched).toBe(true);
    expect(std.mem.eql(u8, m.getParam("id").?, "99")).toBe(true);
    expect(std.mem.eql(u8, m.getParam("rest").?, "docs/readme.md")).toBe(true);

    // RFC 8288 Link header
    let lh = try LinkHeader.parse(alloc, "<https://example.com/p2>; rel=\"next\", <https://example.com/p9>; rel=\"last\"");
    defer lh.deinit();
    expect(std.mem.eql(u8, lh.findByRel("next").?, "https://example.com/p2")).toBe(true);

    // Multi-host DSN & policy check
    let dsn = try ConnectionDsn.parse(alloc, "postgres://admin:secret@db1.local:5432,db2.local:5433/app?sslmode=require");
    defer dsn.deinit();
    expect(dsn.endpoints.items.len == 2 && dsn.isTlsEnabled()).toBe(true);

    const pol_ok = try checkUriStringPolicy(alloc, "https://api.example.com/v1", UriPolicy.strictOutbound());
    expect(pol_ok.ok).toBe(true);
    const pol_bad = try checkUriStringPolicy(alloc, "https://127.0.0.1/admin", UriPolicy.strictOutbound());
    expect(!pol_bad.ok).toBe(true);

    // Git SCP + SIP + DID
    let git = try GitRemoteUri.parse(alloc, "git@github.com:cp-lang/cp.git");
    defer git.deinit();
    expect(std.mem.eql(u8, git.repo, "cp")).toBe(true);

    let sip = try SipUri.parse(alloc, "sips:alice@atlanta.com:5061;transport=tls");
    defer sip.deinit();
    expect(sip.is_secure && sip.effectivePort() == 5061).toBe(true);

    let did = try DidUri.parse(alloc, "did:web:example.com#key-1");
    defer did.deinit();
    expect(std.mem.eql(u8, did.method, "web")).toBe(true);
});
