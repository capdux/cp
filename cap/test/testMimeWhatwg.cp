// Comprehensive WHATWG MIME Sniffing Standard §4.4 / §4.5 / §4.6, Fetch Extraction & Sniffing Test Suite
// Targets WPT mimesniff/mime-types/parsing.any.html edge cases + moli-content-type + moli-web-mime regressions.

const std = @import("std");
import { OwnedBytes } from "cap:col";
import { test, expect_eq } from "cap:test";
import {
    WhatwgMimeType,
    parseWhatwgMime,
    serializeWhatwgMime,
    essence,
    whatwgMimeParam,
    whatwgMimeCharset,
    normalizeWebApiMimeType,
    isHttpWhitespace,
    isHttpTokenString,
    isHttpQuotedStringTokenString,
    isHtml,
    isXml,
    isDomParserXml,
    isJavascript,
    isJson,
    isFont,
    isImage,
    isAudioOrVideo,
    isCss,
    isZipBased,
    isArchive,
    isWebAssembly,
    isTextMime,
    extractFromHeaderValues,
    extractFromCombinedHeader,
    parseResponseContentType,
    RESOURCE_HEADER_BYTE_LIMIT,
    MimeSniffingContext,
    resourceHeader,
    sniffFontMime,
    sniffTextOrBinary,
    sniffWhatwgImageMime,
    sniffWhatwgAudioVideoMime,
    sniffArchiveMime,
    sniffUnknownMimeType,
    computedMimeType,
} from "cap:mime";

fn assertSerialized(alloc: std.mem.Allocator, input: []const u8, expected: ([]const u8)?): ! {
    let actual_opt = serializeWhatwgMime(alloc, input);
    defer {
        if (*a := actual_opt) { a.deinit(); }
    }
    if (exp := expected) {
        if (act := actual_opt) {
            expect_eq(act.asSlice(), exp);
        } else {
            expect_eq("<null>", exp);
        }
    } else {
        expect_eq(actual_opt == null, true);
    }
}

fn main() {
    test("1. WHATWG §4.4 — strict HTTP whitespace trimming (only HT/LF/CR/SP)", () => {
        const alloc = std.heap.page_allocator;
        expect_eq(isHttpWhitespace('\t'), true);
        expect_eq(isHttpWhitespace('\n'), true);
        expect_eq(isHttpWhitespace('\r'), true);
        expect_eq(isHttpWhitespace(' '), true);
        expect_eq(isHttpWhitespace(0x0B), false); // \v is NOT HTTP whitespace
        expect_eq(isHttpWhitespace(0x0C), false); // \f is NOT HTTP whitespace
        expect_eq(isHttpWhitespace(0x00), false);

        assertSerialized(alloc, " \t\r\nText/HTML\r\n\t ", "text/html")?;
        assertSerialized(alloc, "\x0btext/html", null)?;
        assertSerialized(alloc, "\x0ctext/html", null)?;
        assertSerialized(alloc, "text/html\x0b", null)?;
        assertSerialized(alloc, "text/html\x0c", null)?;
        assertSerialized(alloc, "\xC2\xA0text/html", null)?; // NBSP
        assertSerialized(alloc, "\xEF\xBB\xBFtext/html", null)?; // UTF-8 BOM
    });

    test("2. WHATWG §4.4 — strict HTTP token validation for type and subtype", () => {
        const alloc = std.heap.page_allocator;
        // Valid token symbols & wildcards
        assertSerialized(alloc, "text/html", "text/html")?;
        assertSerialized(alloc, "TEXT/PLAIN", "text/plain")?;
        assertSerialized(alloc, "*/*", "*/*")?;
        assertSerialized(alloc, "*/html", "*/html")?;
        assertSerialized(alloc, "1/2", "1/2")?;
        assertSerialized(alloc, "!#$%&'*+-.^_`|~09AZaz/!#$%&'*+-.^_`|~09AZaz", "!#$%&'*+-.^_`|~09azaz/!#$%&'*+-.^_`|~09azaz")?;

        // Subtype trailing HTTP whitespace is trimmed, leading is NOT
        assertSerialized(alloc, "text/html \t\r\n ;a=b", "text/html;a=b")?;
        assertSerialized(alloc, "text/ html", null)?;
        assertSerialized(alloc, "text /html", null)?;

        // Structural failures
        assertSerialized(alloc, "", null)?;
        assertSerialized(alloc, "   \t\r\n  ", null)?;
        assertSerialized(alloc, "text", null)?;
        assertSerialized(alloc, "/", null)?;
        assertSerialized(alloc, "text/", null)?;
        assertSerialized(alloc, "/html", null)?;
        assertSerialized(alloc, "text/html/", null)?;
        assertSerialized(alloc, "text/html/extra", null)?;
        assertSerialized(alloc, "text/ht ml", null)?;
        assertSerialized(alloc, "text/html(comment)", null)?;
        assertSerialized(alloc, "text/html=1", null)?;
        assertSerialized(alloc, "text/\"html\"", null)?;
        assertSerialized(alloc, "t\xC3\xA9xt/html", null)?;
        assertSerialized(alloc, "text/htm\x7f", null)?;
    });

    test("3. WHATWG §4.4 — HTTP quoted-string token validation (ASCII + Latin-1 U+0080..=U+00FF)", () => {
        const alloc = std.heap.page_allocator;
        expect_eq(isHttpTokenString("utf-8"), true);
        expect_eq(isHttpTokenString(""), false);
        expect_eq(isHttpTokenString("a b"), false);

        expect_eq(isHttpQuotedStringTokenString(""), true);
        expect_eq(isHttpQuotedStringTokenString("hello \t world!~"), true);
        expect_eq(isHttpQuotedStringTokenString("\xC2\x80\xC3\xA9\xC3\xBF"), true); // U+0080, U+00E9, U+00FF
        expect_eq(isHttpQuotedStringTokenString("\xC4\x80"), false); // U+0100
        expect_eq(isHttpQuotedStringTokenString("你好"), false);
        expect_eq(isHttpQuotedStringTokenString("a\nb"), false);
        expect_eq(isHttpQuotedStringTokenString("a\rb"), false);
        expect_eq(isHttpQuotedStringTokenString("a\x0bb"), false);
        expect_eq(isHttpQuotedStringTokenString("a\x0cb"), false);
        expect_eq(isHttpQuotedStringTokenString("a\x7fb"), false);
        expect_eq(isHttpQuotedStringTokenString("a\x00b"), false);

        // Tab is valid in quoted-string token, serialized with quotes
        assertSerialized(alloc, "text/html; a=\"x\ty\"", "text/html;a=\"x\ty\"")?;
        // U+0080..U+00FF is valid in parameter value, serialized with quotes
        assertSerialized(alloc, "text/html; a=\"\xC3\xA9\"; b=\xC3\xBF", "text/html;a=\"\xC3\xA9\";b=\"\xC3\xBF\"")?;
        // U+0100 and CJK and control chars cause that parameter to be ignored while keeping subsequent valid ones
        assertSerialized(alloc, "text/html; bad=\"\xC4\x80\"; ok=1", "text/html;ok=1")?;
        assertSerialized(alloc, "text/html; bad=\"你好\"; ok=2", "text/html;ok=2")?;
        assertSerialized(alloc, "text/html; bad=\"a\nb\"; ok=3", "text/html;ok=3")?;
        assertSerialized(alloc, "text/html; bad=\"a\x7fb\"; ok=4", "text/html;ok=4")?;
        assertSerialized(alloc, "text/html; bad=a\x0cb; ok=5", "text/html;ok=5")?;
    });

    test("4. WHATWG §4.4 — quoted parameter escapes, unterminated quotes, and recovery", () => {
        const alloc = std.heap.page_allocator;
        assertSerialized(alloc, "text/plain; title=\"alpha; \\\"beta\\\"\"", "text/plain;title=\"alpha; \\\"beta\\\"\"")?;
        assertSerialized(alloc, "text/plain; charset=\"utf-8", "text/plain;charset=utf-8")?;
        assertSerialized(alloc, "text/plain; charset=\"utf-8\\", "text/plain;charset=\"utf-8\\\\\"")?;
        assertSerialized(alloc, "text/plain; x=\"\\\\\\\"\\", "text/plain;x=\"\\\\\\\"\\\\\"")?;
        // Escaped non-special character unescapes cleanly
        assertSerialized(alloc, "text/plain; charset=\"\\u\\t\\f\\-\\8\"", "text/plain;charset=utf-8")?;
        // Trailing junk after closing quote is discarded up to ';'
        assertSerialized(alloc, "text/html; a=\"b\"junk; c=d", "text/html;a=b;c=d")?;
        // Invalid parameter name with quoted value containing ';' must still consume the quoted string
        assertSerialized(alloc, "text/html; x y=\"a;b=c\"; d=e", "text/html;d=e")?;
        assertSerialized(alloc, "text/html; =\"a;b=c\"; d=e", "text/html;d=e")?;
        // Empty quoted value is kept, empty unquoted value is skipped
        assertSerialized(alloc, "text/plain; charset=; charset=gbk", "text/plain;charset=gbk")?;
        assertSerialized(alloc, "text/plain; charset=   ; charset=gbk", "text/plain;charset=gbk")?;
        assertSerialized(alloc, "text/plain; charset=\"\"; charset=gbk", "text/plain;charset=\"\"")?;
        // Unquoted value preserves leading HTTP whitespace, trims trailing HTTP whitespace
        assertSerialized(alloc, "text/plain; charset= utf-8 \t", "text/plain;charset=\" utf-8\"")?;
        // Unquoted value containing quotes or backslashes is valid and serialized quoted+escaped
        assertSerialized(alloc, "text/plain; a=b\"c; d=e\\f", "text/plain;a=\"b\\\"c\";d=\"e\\\\f\"")?;
    });

    test("5. WHATWG §4.4 — duplicate parameter names, invalid params, semicolons, many params", () => {
        const alloc = std.heap.page_allocator;
        // First valid parameter wins (case-insensitive)
        assertSerialized(alloc, "text/plain; Charset=UTF-8; charset=latin1", "text/plain;charset=UTF-8")?;
        // First invalid parameter does NOT block later valid parameter of same name
        assertSerialized(alloc, "text/plain; charset=\"bad\nval\"; charset=utf-8", "text/plain;charset=utf-8")?;
        // Parameter name with trailing space is invalid, skipped
        assertSerialized(alloc, "text/html; charset =utf-8; x=1", "text/html;x=1")?;
        // Bare semicolons and parameter without '=' are skipped
        assertSerialized(alloc, "text/html;", "text/html")?;
        assertSerialized(alloc, "text/html;;;", "text/html")?;
        assertSerialized(alloc, "text/html; foo; bar=1; baz=", "text/html;bar=1")?;
        // > 8 parameters (verifies unbounded ManagedVec storage)
        assertSerialized(
            alloc,
            "text/plain; p1=1; p2=2; p3=3; p4=4; p5=5; p6=6; p7=7; p8=8; p9=9; p10=10",
            "text/plain;p1=1;p2=2;p3=3;p4=4;p5=5;p6=6;p7=7;p8=8;p9=9;p10=10",
        )?;
    });

    test("6. WhatwgMimeType mutation, param access, and serializeToBuf", () => {
        const alloc = std.heap.page_allocator;
        let mt = parseWhatwgMime(
            alloc,
            "Text/Plain; title=\"alpha; \\\"beta\\\"\"; Charset=ASCII; charset=gbk; keep=Value",
        ) ?? unreachable;
        defer mt.deinit();

        expect_eq(mt.typeName(), "text");
        expect_eq(mt.subtypeName(), "plain");
        expect_eq(mt.essence(), "text/plain");
        expect_eq(mt.paramCount(), 3 as usize);
        expect_eq(mt.getParam("CHARSET") ?? "", "ASCII");
        expect_eq(mt.charset() ?? "", "ASCII");
        expect_eq(mt.hasParam("missing"), false);

        expect_eq(mt.setParam("CHARSET", "UTF-8"), true);
        expect_eq(mt.setParam("BOUNDARY", "A\";B"), true);
        expect_eq(mt.setParam("CHARSET", "GBK"), true);

        let ser = mt.serialize(alloc) catch unreachable;
        defer ser.deinit();
        expect_eq(
            ser.asSlice(),
            "text/plain;title=\"alpha; \\\"beta\\\"\";charset=GBK;keep=Value;boundary=\"A\\\";B\"",
        );

        let stack_buf: [256]u8 = undefined;
        const written = mt.serializeToBuf(stack_buf[0..256]);
        expect_eq(stack_buf[0..written], ser.asSlice());

        expect_eq(mt.deleteParam("KEEP"), true);
        expect_eq(mt.deleteParam("KEEP"), false);
        let ser2 = mt.serialize(alloc) catch unreachable;
        defer ser2.deinit();
        expect_eq(
            ser2.asSlice(),
            "text/plain;title=\"alpha; \\\"beta\\\"\";charset=GBK;boundary=\"A\\\";B\"",
        );

        // Top-level convenience helpers
        let ess = essence(alloc, " TEXT/HTML ; charset=utf-8 ") ?? unreachable;
        defer ess.deinit();
        expect_eq(ess.asSlice(), "text/html");

        let cs = whatwgMimeCharset(alloc, "text/plain; charset=\"UTF-8\"") ?? unreachable;
        defer cs.deinit();
        expect_eq(cs.asSlice(), "UTF-8");

        let p = whatwgMimeParam(alloc, "text/plain; title=\"alpha;beta\"", "TITLE") ?? unreachable;
        defer p.deinit();
        expect_eq(p.asSlice(), "alpha;beta");

        let norm_ok = normalizeWebApiMimeType(alloc, "Text/Plain") catch unreachable;
        defer norm_ok.deinit();
        expect_eq(norm_ok.asSlice(), "text/plain");

        let norm_nl = normalizeWebApiMimeType(alloc, "text/\nplain") catch unreachable;
        defer norm_nl.deinit();
        expect_eq(norm_nl.asSlice(), "");

        let norm_utf8 = normalizeWebApiMimeType(alloc, "text/你好") catch unreachable;
        defer norm_utf8.deinit();
        expect_eq(norm_utf8.asSlice(), "");
    });

    test("7. WHATWG §4.6 — MIME group classification helpers", () => {
        expect_eq(isHtml("TEXT/HTML; charset=utf-8"), true);
        expect_eq(isHtml("text/plain"), false);

        expect_eq(isXml("text/xml"), true);
        expect_eq(isXml("application/xml"), true);
        expect_eq(isXml("image/svg+xml"), true);
        expect_eq(isXml("application/atom+xml"), true);
        expect_eq(isXml("text/html"), false);

        expect_eq(isDomParserXml("application/xhtml+xml"), true);
        expect_eq(isDomParserXml("image/svg+xml"), true);
        expect_eq(isDomParserXml("application/atom+xml"), false);

        // All 16 WHATWG JavaScript MIME types
        expect_eq(isJavascript("application/ecmascript"), true);
        expect_eq(isJavascript("application/javascript"), true);
        expect_eq(isJavascript("application/x-ecmascript"), true);
        expect_eq(isJavascript("application/x-javascript"), true);
        expect_eq(isJavascript("text/ecmascript"), true);
        expect_eq(isJavascript("text/javascript"), true);
        expect_eq(isJavascript("text/javascript1.0"), true);
        expect_eq(isJavascript("text/javascript1.1"), true);
        expect_eq(isJavascript("text/javascript1.2"), true);
        expect_eq(isJavascript("text/javascript1.3"), true);
        expect_eq(isJavascript("text/javascript1.4"), true);
        expect_eq(isJavascript("text/javascript1.5"), true);
        expect_eq(isJavascript("text/jscript"), true);
        expect_eq(isJavascript("text/livescript"), true);
        expect_eq(isJavascript("text/x-ecmascript"), true);
        expect_eq(isJavascript("text/x-javascript"), true);
        expect_eq(isJavascript("text/javascript1.6"), false);

        expect_eq(isJson("application/json"), true);
        expect_eq(isJson("text/json"), true);
        expect_eq(isJson("application/ld+json"), true);
        expect_eq(isJson("text/plain"), false);

        expect_eq(isFont("font/woff2"), true);
        expect_eq(isFont("application/font-woff"), true);
        expect_eq(isFont("application/font-off"), true);
        expect_eq(isFont("application/font-otf"), true);
        expect_eq(isFont("application/vnd.ms-fontobject"), true);
        expect_eq(isFont("text/plain"), false);

        expect_eq(isImage("image/png"), true);
        expect_eq(isImage("image/svg+xml"), true);
        expect_eq(isImage("video/mp4"), false);

        expect_eq(isAudioOrVideo("audio/mpeg"), true);
        expect_eq(isAudioOrVideo("video/mp4"), true);
        expect_eq(isAudioOrVideo("application/ogg"), true);
        expect_eq(isAudioOrVideo("image/png"), false);

        expect_eq(isCss("text/css; charset=utf-8"), true);
        expect_eq(isZipBased("application/zip"), true);
        expect_eq(isZipBased("application/epub+zip"), true);
        expect_eq(isArchive("application/x-gzip"), true);
        expect_eq(isWebAssembly("application/wasm"), true);
        expect_eq(isTextMime("text/plain"), true);
    });

    test("8. Fetch extractFromHeaderValues & extractFromCombinedHeader", () => {
        const alloc = std.heap.page_allocator;
        // Same essence inherits earlier charset when omitted
        const hdrs1: [2][]const u8 = ["text/html; charset=utf-8", "text/html"];
        let ext1 = extractFromHeaderValues(alloc, hdrs1[0..2]) ?? unreachable;
        defer ext1.deinit();
        let s1 = ext1.serialize(alloc) catch unreachable;
        defer s1.deinit();
        expect_eq(s1.asSlice(), "text/html;charset=utf-8");

        // Different essence resets charset
        const hdrs2: [2][]const u8 = ["text/html; charset=utf-8", "text/plain"];
        let ext2 = extractFromHeaderValues(alloc, hdrs2[0..2]) ?? unreachable;
        defer ext2.deinit();
        let s2 = ext2.serialize(alloc) catch unreachable;
        defer s2.deinit();
        expect_eq(s2.asSlice(), "text/plain");

        // Ignores invalid values and */*
        const hdrs3: [3][]const u8 = ["text/html; charset=gbk", "not-valid", "*/*"];
        let ext3 = extractFromHeaderValues(alloc, hdrs3[0..3]) ?? unreachable;
        defer ext3.deinit();
        let s3 = ext3.serialize(alloc) catch unreachable;
        defer s3.deinit();
        expect_eq(s3.asSlice(), "text/html;charset=gbk");

        // Quoted comma does not split
        let ext4 = extractFromCombinedHeader(alloc, "text/plain; a=\"x, y\", text/plain") ?? unreachable;
        defer ext4.deinit();
        expect_eq(ext4.essence(), "text/plain");

        // Only */* yields null
        expect_eq(extractFromCombinedHeader(alloc, "*/*") == null, true);
    });

    test("9. Chromium parseResponseContentType regression matrix", () => {
        const alloc = std.heap.page_allocator;
        expect_eq(parseResponseContentType(alloc, "garbage; charset=utf-8") == null, true);
        expect_eq(parseResponseContentType(alloc, "*/*") == null, true);

        let r1 = parseResponseContentType(alloc, "text/") ?? unreachable;
        defer r1.deinit();
        expect_eq(r1.mimeType(), "text/");
        expect_eq(r1.charset() == null, true);

        let r2 = parseResponseContentType(alloc, "*/*; charset=UTF-8") ?? unreachable;
        defer r2.deinit();
        expect_eq(r2.mimeType(), "*/*");
        expect_eq(r2.charset() ?? "", "utf-8");

        let r3 = parseResponseContentType(
            alloc,
            "text/html; boundary=\"WebKit-123  \"; charset=UTF-8; boundary=ignored",
        ) ?? unreachable;
        defer r3.deinit();
        expect_eq(r3.charset() ?? "", "utf-8");
        expect_eq(r3.boundary() ?? "", "WebKit-123");

        let r4 = parseResponseContentType(alloc, "text/html; charset=\"\\\\\\\"\\") ?? unreachable;
        defer r4.deinit();
        expect_eq(r4.charset() ?? "", "\\\"\\");
    });

    test("10. WHATWG context-aware sniffing (moli-web-mime/sniffing.rs)", () => {
        const alloc = std.heap.page_allocator;
        let big: [1500]u8 = ['a'; 1500];
        expect_eq(resourceHeader(big[0..1500]).len, RESOURCE_HEADER_BYTE_LIMIT);

        expect_eq(sniffFontMime("wOF2rest") ?? "", "font/woff2");
        expect_eq(sniffFontMime("wOFFrest") ?? "", "font/woff");
        expect_eq(sniffFontMime("OTTOrest") ?? "", "font/otf");
        expect_eq(sniffFontMime("\x00\x01\x00\x00rest") ?? "", "font/ttf");
        expect_eq(sniffWhatwgImageMime("\x89PNG\r\n\x1A\nrest") ?? "", "image/png");
        expect_eq(sniffWhatwgAudioVideoMime("\x00\x00\x00\x14ftypisom\x00\x00\x00\x00mp42") ?? "", "video/mp4");
        expect_eq(sniffWhatwgAudioVideoMime("\x1A\x45\xDF\xA3\x42\x82\x84webm\x00") ?? "", "video/webm");
        expect_eq(sniffArchiveMime("PK\x03\x04rest") ?? "", "application/zip");
        expect_eq(sniffTextOrBinary("plain text"), "text/plain");
        expect_eq(sniffTextOrBinary("\x00binary"), "application/octet-stream");

        expect_eq(sniffUnknownMimeType(" \n<HTML>", true), "text/html");
        expect_eq(sniffUnknownMimeType(" \n<HTML>", false), "text/plain");
        expect_eq(sniffUnknownMimeType("%PDF-1.7", true), "application/pdf");

        let c1 = computedMimeType(alloc, "application/unknown", false, .browsing, " \n<HTML>") catch unreachable;
        defer c1.deinit();
        expect_eq(c1.asSlice(), "text/html");

        let c2 = computedMimeType(alloc, "application/unknown", true, .browsing, " \n<HTML>") catch unreachable;
        defer c2.deinit();
        expect_eq(c2.asSlice(), "text/plain");

        let c3 = computedMimeType(alloc, "text/plain", false, .browsing, "\x00binary") catch unreachable;
        defer c3.deinit();
        expect_eq(c3.asSlice(), "application/octet-stream");

        let c4 = computedMimeType(alloc, "image/png", false, .image, "GIF89arest") catch unreachable;
        defer c4.deinit();
        expect_eq(c4.asSlice(), "image/gif");

        let c5 = computedMimeType(alloc, null, true, .style, "body{}") catch unreachable;
        defer c5.deinit();
        expect_eq(c5.asSlice(), "application/octet-stream");

        let c6 = computedMimeType(alloc, null, false, .style, "body{}") catch unreachable;
        defer c6.deinit();
        expect_eq(c6.asSlice(), "text/css");

        let c7 = computedMimeType(alloc, "not a mime", false, .script, "") catch unreachable;
        defer c7.deinit();
        expect_eq(c7.asSlice(), "text/javascript");

        let c8 = computedMimeType(alloc, null, false, .text_track, "") catch unreachable;
        defer c8.deinit();
        expect_eq(c8.asSlice(), "text/vtt");
    });
}
