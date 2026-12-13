// cap/test/testPkgHtmlescape.cp — End-to-end test suite for packages/htmlescape (crates.io/htmlescape@0.3.1)

const std = @import("std");
import {
    encodeMinimal,
    encodeAttribute,
    decodeHtml,
    DecodeErrKind,
    NAMED_ENTITIES_LEN,
    lookupNamedEntity,
    lookupMinimalEntity,
    encodeCharUtf8,
} from "../../packages/htmlescape/src/index.cp";

fn assertTrue(cond: bool, msg: []const u8) {
    if (!cond) {
        std.debug.print("ASSERT FAILED: {s}\n", .{msg});
        std.process.exit(1);
    }
}

fn main() !void {
    const alloc = std.heap.page_allocator;

    // 1. Minimal encoding
    const m1 = try encodeMinimal(alloc, "<em>Hej!</em>");
    assertTrue(std.mem.eql(u8, m1, "&lt;em&gt;Hej!&lt;/em&gt;"), "encodeMinimal tags");
    const m2 = try encodeMinimal(alloc, "\"'&<>");
    assertTrue(std.mem.eql(u8, m2, "&quot;&#x27;&amp;&lt;&gt;"), "encodeMinimal all 5");

    // 2. Attribute encoding (OWASP)
    const a1 = try encodeAttribute(alloc, "\"No\", he said.");
    assertTrue(std.mem.eql(u8, a1, "&quot;No&quot;&#x2C;&#x20;he&#x20;said&#x2E;"), "encodeAttribute OWASP");

    // 3. Named, decimal, and hex decoding
    assertTrue(NAMED_ENTITIES_LEN == 252, "252 named entities");
    const d1 = decodeHtml(alloc, "&lt;em&gt;Hej!&lt;/em&gt;");
    assertTrue(d1.ok and std.mem.eql(u8, d1.value, "<em>Hej!</em>"), "decodeHtml minimal");

    const d2 = decodeHtml(alloc, "&quot;No&quot;&#x2C;&#x20;he&#x20;said&#x2E;");
    assertTrue(d2.ok and std.mem.eql(u8, d2.value, "\"No\", he said."), "decodeHtml attribute");

    const d3 = decodeHtml(alloc, "&AElig;&euro;&copy;&nbsp;&zeta;&zwj;&#65;&#x2e;&#x2E;");
    assertTrue(d3.ok and std.mem.eql(u8, d3.value, "Æ€©\u{00A0}ζ\u{200D}A.."), "decodeHtml named+dec+hex");

    // 4. Error detection and exact error kind + position
    const e_unknown = decodeHtml(alloc, "hi &nosuchentity;");
    assertTrue(!e_unknown.ok and e_unknown.err_info.kind == DecodeErrKind.UnknownEntity and e_unknown.err_info.position == 3, "UnknownEntity");

    const e_case = decodeHtml(alloc, "&Amp;");
    assertTrue(!e_case.ok and e_case.err_info.kind == DecodeErrKind.UnknownEntity, "case-sensitive named entity");

    const e_malformed = decodeHtml(alloc, "&#32a;");
    assertTrue(!e_malformed.ok and e_malformed.err_info.kind == DecodeErrKind.MalformedNumEscape, "MalformedNumEscape");

    const e_invalid = decodeHtml(alloc, "&#xffffff;");
    assertTrue(!e_invalid.ok and e_invalid.err_info.kind == DecodeErrKind.InvalidCharacter, "InvalidCharacter");

    const e_premature = decodeHtml(alloc, "abc &amp");
    assertTrue(!e_premature.ok and e_premature.err_info.kind == DecodeErrKind.PrematureEnd and e_premature.err_info.position == 4, "PrematureEnd");

    // 5. Entity lookups & UTF-8 helper
    assertTrue(lookupNamedEntity("euro") == 0x20AC, "lookupNamedEntity euro");
    assertTrue(lookupNamedEntity("nope") == null, "lookupNamedEntity missing");
    assertTrue(lookupMinimalEntity('&') != null, "lookupMinimalEntity &");
    let ubuf: [4]u8 = [0, 0, 0, 0];
    assertTrue(encodeCharUtf8(0x10348, &ubuf) == 4 and ubuf[0] == 0xF0 and ubuf[3] == 0x88, "encodeCharUtf8 4-byte");

    std.debug.print("PASS testPkgHtmlescape (all assertions passed)\n", .{});
}
