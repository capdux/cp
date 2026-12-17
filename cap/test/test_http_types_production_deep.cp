// Source: cp/cap/test/test_http_types_production_deep.cp
import std from "std";
import { test, expect_eq } from "cap:test";
import cap from "cap";
import {
    HttpEncoding as Encoding,
    HttpFetchCacheMode as FetchCacheMode,
    HttpFetchRedirect as FetchRedirect,
    HttpFetchRequestMode as FetchRequestMode,
    HttpTypesMethod as Method,
    parseETag,
    computeETag,
    ifNoneMatch,
    HttpURLPath as URLPath,
} from "cap:http";

test("http_types: Method lookup & semantics (hasBody, hasRequestBody, isIdempotent)", () => {
    const get_m = Method.find("GET").?;
    const post_m = Method.find("post").?;
    const head_m = Method.find("HEAD").?;
    const msearch = Method.find("M-SEARCH").?;

    expect_eq(get_m == .GET, true);
    expect_eq(post_m == .POST, true);
    expect_eq(msearch == .@"M-SEARCH", true);

    expect_eq(get_m.hasBody(), true);
    expect_eq(get_m.hasRequestBody(), false);
    expect_eq(get_m.isIdempotent(), true);

    expect_eq(post_m.hasRequestBody(), true);
    expect_eq(post_m.isIdempotent(), false);

    expect_eq(head_m.hasBody(), false);
    expect_eq(Method.find("INVALID") == null, true);
});

test("http_types: ETag parse, computeETag, && ifNoneMatch weak/wildcard", () => {
    let buf: [40]u8 = undefined;
    const tag = computeETag("hello bun", &buf);
    expect_eq(tag[0] == '"' && tag[tag.len - 1] == '"', true);

    const parsed_tag = parseETag("W/\"12345\"");
    expect_eq(parsed_tag.is_weak, true);
    expect_eq(std.mem.eql(u8, parsed_tag.tag, "12345"), true);

    expect_eq(ifNoneMatch("\"abc\"", "*"), true);
    expect_eq(ifNoneMatch("\"abc\"", "W/\"xyz\", W/\"abc\""), true);
    expect_eq(ifNoneMatch("\"abc\"", "\"xyz\""), false);
});

test("http_types: Encoding & Fetch enums", () => {
    expect_eq(Encoding.gzip.canUseLibDeflate(), true);
    expect_eq(Encoding.brotli.canUseLibDeflate(), false);
    expect_eq(Encoding.zstd.isCompressed(), true);
    expect_eq(Encoding.identity.isCompressed(), false);
    expect_eq(Encoding.fromHeader("br").? == .brotli, true);

    expect_eq(FetchCacheMode.parse("no-store").? == .@"no-store", true);
    expect_eq(FetchRedirect.parse("manual").? == .manual, true);
    expect_eq(FetchRequestMode.parse("cors").? == .cors, true);
});

test("http_types: URLPath zero-alloc parsing & source map extraction", () => {
    const p1 = URLPath.parse("/static/app.js?t=123");
    expect_eq(std.mem.eql(u8, p1.extname, "js"), true);
    expect_eq(std.mem.eql(u8, p1.first_segment, "static"), true);
    expect_eq(std.mem.eql(u8, p1.query_string, "?t=123"), true);
    expect_eq(p1.is_source_map, false);

    const p2 = URLPath.parse("/dist/bundle.css.map");
    expect_eq(p2.is_source_map, true);
    expect_eq(std.mem.eql(u8, p2.extname, "css"), true);
    expect_eq(std.mem.eql(u8, p2.path, "dist/bundle.css"), true);

    const root = URLPath.parse("/");
    expect_eq(root.isRoot(""), true);
});

test("http_types: cap.http dynamic mount", () => {
    const m = cap.http.HttpTypesMethod.find("DELETE").?;
    expect_eq(m.isIdempotent(), true);
    expect_eq(cap.http.ifNoneMatch("\"v1\"", "\"v1\""), true);
});
