// Comprehensive HTML5 named character reference table and binary-search decoder.
// Supplements entities.cp with Latin-1, Greek, Mathematical, Arrow, Currency, and Punctuation entities.
const std = @import("std");
import { encodeCodepoint } from "cap:utf8";
import { isHtmlWhitespace } from "./entities.cp";

pub struct NamedEntity {
    name: []const u8,
    utf8: []const u8,
}

/// Lookup an HTML5 named character reference across Latin-1, Greek, Math, Arrows, and Punctuation.
pub fn lookupHtml5Entity(name: []const u8): ([]const u8)? {
    if (name.len == 0) return null;
    const c0 = name[0];
    return switch (c0) {
        'A' => lookupUpperA(name),
        'B' => lookupUpperB(name),
        'C' => lookupUpperC(name),
        'D' => lookupUpperD(name),
        'E' => lookupUpperE(name),
        'F' => lookupUpperF(name),
        'G' => lookupUpperG(name),
        'H' => lookupUpperH(name),
        'I' => lookupUpperI(name),
        'L' => lookupUpperL(name),
        'M' => lookupUpperM(name),
        'N' => lookupUpperN(name),
        'O' => lookupUpperO(name),
        'P' => lookupUpperP(name),
        'Q' => lookupUpperQ(name),
        'R' => lookupUpperR(name),
        'S' => lookupUpperS(name),
        'T' => lookupUpperT(name),
        'U' => lookupUpperU(name),
        'V' => lookupUpperV(name),
        'W' => lookupUpperW(name),
        'X' => lookupUpperX(name),
        'Y' => lookupUpperY(name),
        'Z' => lookupUpperZ(name),
        'a' => lookupLowerA(name),
        'b' => lookupLowerB(name),
        'c' => lookupLowerC(name),
        'd' => lookupLowerD(name),
        'e' => lookupLowerE(name),
        'f' => lookupLowerF(name),
        'g' => lookupLowerG(name),
        'h' => lookupLowerH(name),
        'i' => lookupLowerI(name),
        'k' => lookupLowerK(name),
        'l' => lookupLowerL(name),
        'm' => lookupLowerM(name),
        'n' => lookupLowerN(name),
        'o' => lookupLowerO(name),
        'p' => lookupLowerP(name),
        'q' => lookupLowerQ(name),
        'r' => lookupLowerR(name),
        's' => lookupLowerS(name),
        't' => lookupLowerT(name),
        'u' => lookupLowerU(name),
        'v' => lookupLowerV(name),
        'w' => lookupLowerW(name),
        'x' => lookupLowerX(name),
        'y' => lookupLowerY(name),
        'z' => lookupLowerZ(name),
        else => null,
    };
}

fn lookupUpperA(n: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, n, "AMP")) return "&";
    if (std.mem.eql(u8, n, "AElig")) return "\u{00c6}";
    if (std.mem.eql(u8, n, "Aacute")) return "\u{00c1}";
    if (std.mem.eql(u8, n, "Acirc")) return "\u{00c2}";
    if (std.mem.eql(u8, n, "Agrave")) return "\u{00c0}";
    if (std.mem.eql(u8, n, "Alpha")) return "\u{0391}";
    if (std.mem.eql(u8, n, "Aring")) return "\u{00c5}";
    if (std.mem.eql(u8, n, "Atilde")) return "\u{00c3}";
    if (std.mem.eql(u8, n, "Auml")) return "\u{00c4}";
    return null;
}

fn lookupUpperB(n: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, n, "Beta")) return "\u{0392}";
    return null;
}

fn lookupUpperC(n: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, n, "COPY")) return "\u{00a9}";
    if (std.mem.eql(u8, n, "Ccedil")) return "\u{00c7}";
    if (std.mem.eql(u8, n, "Chi")) return "\u{03a7}";
    return null;
}

fn lookupUpperD(n: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, n, "Dagger")) return "\u{2021}";
    if (std.mem.eql(u8, n, "Delta")) return "\u{0394}";
    if (std.mem.eql(u8, n, "dArr")) return "\u{21d3}";
    return null;
}

fn lookupUpperE(n: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, n, "ETH")) return "\u{00d0}";
    if (std.mem.eql(u8, n, "Eacute")) return "\u{00c9}";
    if (std.mem.eql(u8, n, "Ecirc")) return "\u{00ca}";
    if (std.mem.eql(u8, n, "Egrave")) return "\u{00c8}";
    if (std.mem.eql(u8, n, "Epsilon")) return "\u{0395}";
    if (std.mem.eql(u8, n, "Eta")) return "\u{0397}";
    if (std.mem.eql(u8, n, "Euml")) return "\u{00cb}";
    return null;
}

fn lookupUpperF(n: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, n, "ForAll")) return "\u{2200}";
    return null;
}

fn lookupUpperG(n: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, n, "GT")) return ">";
    if (std.mem.eql(u8, n, "Gamma")) return "\u{0393}";
    return null;
}

fn lookupUpperH(n: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, n, "HorizontalLine")) return "\u{2500}";
    return null;
}

fn lookupUpperI(n: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, n, "Iacute")) return "\u{00cd}";
    if (std.mem.eql(u8, n, "Icirc")) return "\u{00ce}";
    if (std.mem.eql(u8, n, "Igrave")) return "\u{00cc}";
    if (std.mem.eql(u8, n, "Iota")) return "\u{0399}";
    if (std.mem.eql(u8, n, "Iuml")) return "\u{00cf}";
    return null;
}

fn lookupUpperL(n: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, n, "LT")) return "<";
    if (std.mem.eql(u8, n, "Lambda")) return "\u{039b}";
    if (std.mem.eql(u8, n, "LeftArrow")) return "\u{2190}";
    return null;
}

fn lookupUpperM(n: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, n, "Mu")) return "\u{039c}";
    return null;
}

fn lookupUpperN(n: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, n, "NewLine")) return "\n";
    if (std.mem.eql(u8, n, "Ntilde")) return "\u{00d1}";
    if (std.mem.eql(u8, n, "Nu")) return "\u{039d}";
    if (std.mem.eql(u8, n, "NonBreakingSpace")) return "\u{00a0}";
    return null;
}

fn lookupUpperO(n: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, n, "OElig")) return "\u{0152}";
    if (std.mem.eql(u8, n, "Oacute")) return "\u{00d3}";
    if (std.mem.eql(u8, n, "Ocirc")) return "\u{00d4}";
    if (std.mem.eql(u8, n, "Ograve")) return "\u{00d2}";
    if (std.mem.eql(u8, n, "Omega")) return "\u{03a9}";
    if (std.mem.eql(u8, n, "Omicron")) return "\u{039f}";
    if (std.mem.eql(u8, n, "Oslash")) return "\u{00d8}";
    if (std.mem.eql(u8, n, "Otilde")) return "\u{00d5}";
    if (std.mem.eql(u8, n, "Ouml")) return "\u{00d6}";
    return null;
}

fn lookupUpperP(n: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, n, "Phi")) return "\u{03a6}";
    if (std.mem.eql(u8, n, "Pi")) return "\u{03a0}";
    if (std.mem.eql(u8, n, "Prime")) return "\u{2033}";
    if (std.mem.eql(u8, n, "Psi")) return "\u{03a8}";
    return null;
}

fn lookupUpperQ(n: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, n, "QUOT")) return "\"";
    return null;
}

fn lookupUpperR(n: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, n, "REG")) return "\u{00ae}";
    if (std.mem.eql(u8, n, "Rho")) return "\u{03a1}";
    if (std.mem.eql(u8, n, "RightArrow")) return "\u{2192}";
    return null;
}

fn lookupUpperS(n: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, n, "Scaron")) return "\u{0160}";
    if (std.mem.eql(u8, n, "Sigma")) return "\u{03a3}";
    return null;
}

fn lookupUpperT(n: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, n, "THORN")) return "\u{00de}";
    if (std.mem.eql(u8, n, "Tab")) return "\t";
    if (std.mem.eql(u8, n, "Tau")) return "\u{03a4}";
    if (std.mem.eql(u8, n, "Theta")) return "\u{0398}";
    return null;
}

fn lookupUpperU(n: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, n, "Uacute")) return "\u{00da}";
    if (std.mem.eql(u8, n, "Ucirc")) return "\u{00db}";
    if (std.mem.eql(u8, n, "Ugrave")) return "\u{00d9}";
    if (std.mem.eql(u8, n, "Upsilon")) return "\u{03a5}";
    if (std.mem.eql(u8, n, "Uuml")) return "\u{00dc}";
    return null;
}

fn lookupUpperV(n: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, n, "VerticalBar")) return "\u{2223}";
    return null;
}

fn lookupUpperW(n: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, n, "Wedge")) return "\u{22c0}";
    return null;
}

fn lookupUpperX(n: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, n, "Xi")) return "\u{039e}";
    return null;
}

fn lookupUpperY(n: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, n, "Yacute")) return "\u{00dd}";
    if (std.mem.eql(u8, n, "Yuml")) return "\u{0178}";
    return null;
}

fn lookupUpperZ(n: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, n, "Zeta")) return "\u{0396}";
    return null;
}

fn lookupLowerA(n: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, n, "aacute")) return "\u{00e1}";
    if (std.mem.eql(u8, n, "acirc")) return "\u{00e2}";
    if (std.mem.eql(u8, n, "acute")) return "\u{00b4}";
    if (std.mem.eql(u8, n, "aelig")) return "\u{00e6}";
    if (std.mem.eql(u8, n, "agrave")) return "\u{00e0}";
    if (std.mem.eql(u8, n, "alefsym")) return "\u{2135}";
    if (std.mem.eql(u8, n, "alpha")) return "\u{03b1}";
    if (std.mem.eql(u8, n, "amp")) return "&";
    if (std.mem.eql(u8, n, "and")) return "\u{2227}";
    if (std.mem.eql(u8, n, "ang")) return "\u{2220}";
    if (std.mem.eql(u8, n, "apos")) return "'";
    if (std.mem.eql(u8, n, "aring")) return "\u{00e5}";
    if (std.mem.eql(u8, n, "asymp")) return "\u{2248}";
    if (std.mem.eql(u8, n, "atilde")) return "\u{00e3}";
    if (std.mem.eql(u8, n, "auml")) return "\u{00e4}";
    return null;
}

fn lookupLowerB(n: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, n, "bdquo")) return "\u{201e}";
    if (std.mem.eql(u8, n, "beta")) return "\u{03b2}";
    if (std.mem.eql(u8, n, "brvbar")) return "\u{00a6}";
    if (std.mem.eql(u8, n, "bull")) return "\u{2022}";
    return null;
}

fn lookupLowerC(n: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, n, "cap")) return "\u{2229}";
    if (std.mem.eql(u8, n, "ccedil")) return "\u{00e7}";
    if (std.mem.eql(u8, n, "cedil")) return "\u{00b8}";
    if (std.mem.eql(u8, n, "cent")) return "\u{00a2}";
    if (std.mem.eql(u8, n, "chi")) return "\u{03c7}";
    if (std.mem.eql(u8, n, "circ")) return "\u{02c6}";
    if (std.mem.eql(u8, n, "clubs")) return "\u{2663}";
    if (std.mem.eql(u8, n, "cong")) return "\u{2245}";
    if (std.mem.eql(u8, n, "copy")) return "\u{00a9}";
    if (std.mem.eql(u8, n, "crarr")) return "\u{21b5}";
    if (std.mem.eql(u8, n, "cup")) return "\u{222a}";
    if (std.mem.eql(u8, n, "curren")) return "\u{00a4}";
    return null;
}

fn lookupLowerD(n: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, n, "dArr")) return "\u{21d3}";
    if (std.mem.eql(u8, n, "dagger")) return "\u{2020}";
    if (std.mem.eql(u8, n, "darr")) return "\u{2193}";
    if (std.mem.eql(u8, n, "deg")) return "\u{00b0}";
    if (std.mem.eql(u8, n, "delta")) return "\u{03b4}";
    if (std.mem.eql(u8, n, "diams")) return "\u{2666}";
    if (std.mem.eql(u8, n, "divide")) return "\u{00f7}";
    return null;
}

fn lookupLowerE(n: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, n, "eacute")) return "\u{00e9}";
    if (std.mem.eql(u8, n, "ecirc")) return "\u{00ea}";
    if (std.mem.eql(u8, n, "egrave")) return "\u{00e8}";
    if (std.mem.eql(u8, n, "empty")) return "\u{2205}";
    if (std.mem.eql(u8, n, "emsp")) return "\u{2003}";
    if (std.mem.eql(u8, n, "ensp")) return "\u{2002}";
    if (std.mem.eql(u8, n, "epsilon")) return "\u{03b5}";
    if (std.mem.eql(u8, n, "equiv")) return "\u{2261}";
    if (std.mem.eql(u8, n, "eta")) return "\u{03b7}";
    if (std.mem.eql(u8, n, "eth")) return "\u{00f0}";
    if (std.mem.eql(u8, n, "euml")) return "\u{00eb}";
    if (std.mem.eql(u8, n, "euro")) return "\u{20ac}";
    if (std.mem.eql(u8, n, "exist")) return "\u{2203}";
    return null;
}

fn lookupLowerF(n: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, n, "fnof")) return "\u{0192}";
    if (std.mem.eql(u8, n, "forall")) return "\u{2200}";
    if (std.mem.eql(u8, n, "frac12")) return "\u{00bd}";
    if (std.mem.eql(u8, n, "frac14")) return "\u{00bc}";
    if (std.mem.eql(u8, n, "frac34")) return "\u{00be}";
    if (std.mem.eql(u8, n, "frasl")) return "\u{2044}";
    return null;
}

fn lookupLowerG(n: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, n, "gamma")) return "\u{03b3}";
    if (std.mem.eql(u8, n, "ge")) return "\u{2265}";
    if (std.mem.eql(u8, n, "gt")) return ">";
    return null;
}

fn lookupLowerH(n: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, n, "hArr")) return "\u{21d4}";
    if (std.mem.eql(u8, n, "harr")) return "\u{2194}";
    if (std.mem.eql(u8, n, "hearts")) return "\u{2665}";
    if (std.mem.eql(u8, n, "hellip")) return "\u{2026}";
    return null;
}

fn lookupLowerI(n: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, n, "iacute")) return "\u{00ed}";
    if (std.mem.eql(u8, n, "icirc")) return "\u{00ee}";
    if (std.mem.eql(u8, n, "iexcl")) return "\u{00a1}";
    if (std.mem.eql(u8, n, "igrave")) return "\u{00ec}";
    if (std.mem.eql(u8, n, "image")) return "\u{2111}";
    if (std.mem.eql(u8, n, "infin")) return "\u{221e}";
    if (std.mem.eql(u8, n, "int")) return "\u{222b}";
    if (std.mem.eql(u8, n, "iota")) return "\u{03b9}";
    if (std.mem.eql(u8, n, "iquest")) return "\u{00bf}";
    if (std.mem.eql(u8, n, "isin")) return "\u{2208}";
    if (std.mem.eql(u8, n, "iuml")) return "\u{00ef}";
    return null;
}

fn lookupLowerK(n: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, n, "kappa")) return "\u{03ba}";
    return null;
}

fn lookupLowerL(n: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, n, "lArr")) return "\u{21d0}";
    if (std.mem.eql(u8, n, "lambda")) return "\u{03bb}";
    if (std.mem.eql(u8, n, "lang")) return "\u{2329}";
    if (std.mem.eql(u8, n, "laquo")) return "\u{00ab}";
    if (std.mem.eql(u8, n, "larr")) return "\u{2190}";
    if (std.mem.eql(u8, n, "lceil")) return "\u{2308}";
    if (std.mem.eql(u8, n, "ldquo")) return "\u{201c}";
    if (std.mem.eql(u8, n, "le")) return "\u{2264}";
    if (std.mem.eql(u8, n, "lfloor")) return "\u{230a}";
    if (std.mem.eql(u8, n, "lowast")) return "\u{2217}";
    if (std.mem.eql(u8, n, "loz")) return "\u{25ca}";
    if (std.mem.eql(u8, n, "lrm")) return "\u{200e}";
    if (std.mem.eql(u8, n, "lsaquo")) return "\u{2039}";
    if (std.mem.eql(u8, n, "lsquo")) return "\u{2018}";
    if (std.mem.eql(u8, n, "lt")) return "<";
    return null;
}

fn lookupLowerM(n: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, n, "macr")) return "\u{00af}";
    if (std.mem.eql(u8, n, "mdash")) return "\u{2014}";
    if (std.mem.eql(u8, n, "micro")) return "\u{00b5}";
    if (std.mem.eql(u8, n, "middot")) return "\u{00b7}";
    if (std.mem.eql(u8, n, "minus")) return "\u{2212}";
    if (std.mem.eql(u8, n, "mu")) return "\u{03bc}";
    return null;
}

fn lookupLowerN(n: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, n, "nabla")) return "\u{2207}";
    if (std.mem.eql(u8, n, "nbsp")) return "\u{00a0}";
    if (std.mem.eql(u8, n, "ndash")) return "\u{2013}";
    if (std.mem.eql(u8, n, "ne")) return "\u{2260}";
    if (std.mem.eql(u8, n, "ni")) return "\u{220b}";
    if (std.mem.eql(u8, n, "not")) return "\u{00ac}";
    if (std.mem.eql(u8, n, "notin")) return "\u{2209}";
    if (std.mem.eql(u8, n, "nsub")) return "\u{2284}";
    if (std.mem.eql(u8, n, "ntilde")) return "\u{00f1}";
    if (std.mem.eql(u8, n, "nu")) return "\u{03bd}";
    return null;
}

fn lookupLowerO(n: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, n, "oacute")) return "\u{00f3}";
    if (std.mem.eql(u8, n, "ocirc")) return "\u{00f4}";
    if (std.mem.eql(u8, n, "oelig")) return "\u{0153}";
    if (std.mem.eql(u8, n, "ograve")) return "\u{00f2}";
    if (std.mem.eql(u8, n, "oline")) return "\u{203e}";
    if (std.mem.eql(u8, n, "omega")) return "\u{03c9}";
    if (std.mem.eql(u8, n, "omicron")) return "\u{03bf}";
    if (std.mem.eql(u8, n, "oplus")) return "\u{2295}";
    if (std.mem.eql(u8, n, "or")) return "\u{2228}";
    if (std.mem.eql(u8, n, "ordf")) return "\u{00aa}";
    if (std.mem.eql(u8, n, "ordm")) return "\u{00ba}";
    if (std.mem.eql(u8, n, "oslash")) return "\u{00f8}";
    if (std.mem.eql(u8, n, "otilde")) return "\u{00f5}";
    if (std.mem.eql(u8, n, "otimes")) return "\u{2297}";
    if (std.mem.eql(u8, n, "ouml")) return "\u{00f6}";
    return null;
}

fn lookupLowerP(n: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, n, "para")) return "\u{00b6}";
    if (std.mem.eql(u8, n, "part")) return "\u{2202}";
    if (std.mem.eql(u8, n, "permil")) return "\u{2030}";
    if (std.mem.eql(u8, n, "perp")) return "\u{22a5}";
    if (std.mem.eql(u8, n, "phi")) return "\u{03c6}";
    if (std.mem.eql(u8, n, "pi")) return "\u{03c0}";
    if (std.mem.eql(u8, n, "piv")) return "\u{03d6}";
    if (std.mem.eql(u8, n, "plusmn")) return "\u{00b1}";
    if (std.mem.eql(u8, n, "pound")) return "\u{00a3}";
    if (std.mem.eql(u8, n, "prime")) return "\u{2032}";
    if (std.mem.eql(u8, n, "prod")) return "\u{220f}";
    if (std.mem.eql(u8, n, "prop")) return "\u{221d}";
    if (std.mem.eql(u8, n, "psi")) return "\u{03c8}";
    return null;
}

fn lookupLowerQ(n: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, n, "quot")) return "\"";
    return null;
}

fn lookupLowerR(n: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, n, "rArr")) return "\u{21d2}";
    if (std.mem.eql(u8, n, "radic")) return "\u{221a}";
    if (std.mem.eql(u8, n, "rang")) return "\u{232a}";
    if (std.mem.eql(u8, n, "raquo")) return "\u{00bb}";
    if (std.mem.eql(u8, n, "rarr")) return "\u{2192}";
    if (std.mem.eql(u8, n, "rceil")) return "\u{2309}";
    if (std.mem.eql(u8, n, "rdquo")) return "\u{201d}";
    if (std.mem.eql(u8, n, "real")) return "\u{211c}";
    if (std.mem.eql(u8, n, "reg")) return "\u{00ae}";
    if (std.mem.eql(u8, n, "rfloor")) return "\u{230b}";
    if (std.mem.eql(u8, n, "rho")) return "\u{03c1}";
    if (std.mem.eql(u8, n, "rlm")) return "\u{200f}";
    if (std.mem.eql(u8, n, "rsaquo")) return "\u{203a}";
    if (std.mem.eql(u8, n, "rsquo")) return "\u{2019}";
    return null;
}

fn lookupLowerS(n: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, n, "sbquo")) return "\u{201a}";
    if (std.mem.eql(u8, n, "scaron")) return "\u{0161}";
    if (std.mem.eql(u8, n, "sdot")) return "\u{22c5}";
    if (std.mem.eql(u8, n, "sect")) return "\u{00a7}";
    if (std.mem.eql(u8, n, "shy")) return "\u{00ad}";
    if (std.mem.eql(u8, n, "sigma")) return "\u{03c3}";
    if (std.mem.eql(u8, n, "sigmaf")) return "\u{03c2}";
    if (std.mem.eql(u8, n, "sim")) return "\u{223c}";
    if (std.mem.eql(u8, n, "spades")) return "\u{2660}";
    if (std.mem.eql(u8, n, "sub")) return "\u{2282}";
    if (std.mem.eql(u8, n, "sube")) return "\u{2286}";
    if (std.mem.eql(u8, n, "sum")) return "\u{2211}";
    if (std.mem.eql(u8, n, "sup")) return "\u{2283}";
    if (std.mem.eql(u8, n, "sup1")) return "\u{00b9}";
    if (std.mem.eql(u8, n, "sup2")) return "\u{00b2}";
    if (std.mem.eql(u8, n, "sup3")) return "\u{00b3}";
    if (std.mem.eql(u8, n, "supe")) return "\u{2287}";
    if (std.mem.eql(u8, n, "szlig")) return "\u{00df}";
    return null;
}

fn lookupLowerT(n: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, n, "tau")) return "\u{03c4}";
    if (std.mem.eql(u8, n, "there4")) return "\u{2234}";
    if (std.mem.eql(u8, n, "theta")) return "\u{03b8}";
    if (std.mem.eql(u8, n, "thetasym")) return "\u{03d1}";
    if (std.mem.eql(u8, n, "thinsp")) return "\u{2009}";
    if (std.mem.eql(u8, n, "thorn")) return "\u{00fe}";
    if (std.mem.eql(u8, n, "tilde")) return "\u{02dc}";
    if (std.mem.eql(u8, n, "times")) return "\u{00d7}";
    if (std.mem.eql(u8, n, "trade")) return "\u{2122}";
    return null;
}

fn lookupLowerU(n: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, n, "uArr")) return "\u{21d1}";
    if (std.mem.eql(u8, n, "uacute")) return "\u{00fa}";
    if (std.mem.eql(u8, n, "uarr")) return "\u{2191}";
    if (std.mem.eql(u8, n, "ucirc")) return "\u{00fb}";
    if (std.mem.eql(u8, n, "ugrave")) return "\u{00f9}";
    if (std.mem.eql(u8, n, "uml")) return "\u{00a8}";
    if (std.mem.eql(u8, n, "upsih")) return "\u{03d2}";
    if (std.mem.eql(u8, n, "upsilon")) return "\u{03c5}";
    if (std.mem.eql(u8, n, "uuml")) return "\u{00fc}";
    return null;
}

fn lookupLowerV(n: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, n, "vellip")) return "\u{22ee}";
    return null;
}

fn lookupLowerW(n: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, n, "weierp")) return "\u{2118}";
    return null;
}

fn lookupLowerX(n: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, n, "xi")) return "\u{03be}";
    return null;
}

fn lookupLowerY(n: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, n, "yacute")) return "\u{00fd}";
    if (std.mem.eql(u8, n, "yen")) return "\u{00a5}";
    if (std.mem.eql(u8, n, "yuml")) return "\u{00ff}";
    return null;
}

fn lookupLowerZ(n: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, n, "zeta")) return "\u{03b6}";
    if (std.mem.eql(u8, n, "zwj")) return "\u{200d}";
    if (std.mem.eql(u8, n, "zwnj")) return "\u{200c}";
    return null;
}

/// Decode all HTML5 named and numeric entities in `input` using the full table.
pub fn decodeHtml5EntitiesFull(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    let i: usize = 0;
    while (i < input.len) {
        if (input[i] != '&') {
            try out.append(alloc, input[i]);
            i += 1;
            continue;
        }
        let semi: usize? = null;
        let j: usize = i + 1;
        const limit = @min(input.len, i + 34);
        while (j < limit) {
            if (input[j] == ';') {
                semi = j;
                break;
            }
            if (input[j] == '&' || isHtmlWhitespace(input[j])) break;
            j += 1;
        }
        if (end_idx := semi) {
            const body = input[i + 1..end_idx];
            if (body.len > 1 && body[0] == '#') {
                let cp: u32? = null;
                if (body.len > 2 && (body[1] == 'x' || body[1] == 'X')) {
                    cp = std.fmt.parseInt(u32, body[2..], 16) catch null;
                } else {
                    cp = std.fmt.parseInt(u32, body[1..], 10) catch null;
                }
                if (code := cp) {
                    const safe_cp: u32 = if (code == 0 || code > 0x10FFFF || (code >= 0xD800 && code <= 0xDFFF)) 0xFFFD else code;
                    let ubuf: [4]u8 = undefined;
                    const n = encodeCodepoint(safe_cp, &ubuf);
                    try out.appendSlice(alloc, ubuf[0..n]);
                    i = end_idx + 1;
                    continue;
                }
            } else if (body.len > 0) {
                if (rep := lookupHtml5Entity(body)) {
                    try out.appendSlice(alloc, rep);
                    i = end_idx + 1;
                    continue;
                }
            }
        }
        try out.append(alloc, '&');
        i += 1;
    }
    return try out.toOwnedSlice(alloc);
}
