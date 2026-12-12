const std = @import("std");
import * as wa from "../../packages/web-atoms/src/index.cp";

fn main(): !void {
    // 1. Total entity count
    if (wa.TOTAL_NAMED_ENTITIES != 2231) return error.WrongEntityCount;

    // 2. Exact entity lookups
    const gt = wa.lookupNamedEntity("gt;").?;
    if (gt.cp1 != 62 or gt.cp2 != 0) return error.WrongGt;
    const amp = wa.lookupNamedEntityAny("&amp;").?;
    if (amp.cp1 != 38 or amp.cp2 != 0) return error.WrongAmp;
    const ace = wa.lookupNamedEntity("acE;").?;
    if (ace.cp1 != 8766 or ace.cp2 != 819 or !ace.hasSecondCodepoint()) return error.WrongAcE;

    // 3. Prefix sentinel semantics (matching upstream PHF table)
    const pref = wa.getNamedEntityOrPrefix("ApplyFunc").?;
    if (!pref.isPrefixSentinel()) return error.ExpectedPrefixSentinel;
    if (wa.getNamedEntityOrPrefix("NotAnEntityXyz") != null) return error.UnexpectedMatch;

    // 4. C1 replacements
    if (wa.c1Replacement(0x80).? != 0x20ac) return error.WrongEuro;
    if (wa.c1Replacement(0x81) != null) return error.ExpectedNullC1;
    if (wa.c1Replacement(0x9f).? != 0x0178) return error.WrongYuml;

    // 5. Namespaces & QualName
    if (!std.mem.eql(u8, wa.namespaceUrl("html").?, "http://www.w3.org/1999/xhtml")) return error.WrongHtmlNs;
    if (!std.mem.eql(u8, wa.namespaceUrl("svg").?, "http://www.w3.org/2000/svg")) return error.WrongSvgNs;
    if (!std.mem.eql(u8, wa.namespacePrefix("http://www.w3.org/1998/Math/MathML").?, "mathml")) return error.WrongMathmlPrefix;

    const q1 = wa.QualName.html("div");
    const q2 = wa.QualName.html("div");
    if (!q1.eql(q2)) return error.WrongQualNameEql;

    std.debug.print("testPkgWebAtoms: PASS\n", .{});
}
