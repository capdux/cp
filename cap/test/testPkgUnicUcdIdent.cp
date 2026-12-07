// Tests for unic-ucd-ident (crates.io/unic-ucd-ident@0.9.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    PKG_VERSION,
    PKG_NAME,
    UNICODE_VERSION,
    XidStart,
    XidContinue,
    IdStart,
    IdContinue,
    PatternSyntax,
    PatternWhitespace,
    isXidStart,
    isXidContinue,
    isIdStart,
    isIdContinue,
    isPatternSyntax,
    isPatternWhitespace,
} from "unic-ucd-ident";

test("unic-ucd-ident: metadata and unicode version", () => {
    expect(std.mem.eql(u8, PKG_NAME, "unic-ucd-ident"));
    expect(std.mem.eql(u8, PKG_VERSION, "0.9.0"));
    expect(UNICODE_VERSION.major >= 12);
});

test("unic-ucd-ident: XID_Start and XID_Continue", () => {
    expect(isXidStart('a'));
    expect(isXidStart('Z'));
    expect(isXidStart(0x03B1)); // Greek alpha
    expect(isXidStart(0x4E2D)); // CJK '中'
    expect(!isXidStart('0'));
    expect(!isXidStart('_'));
    expect(!isXidStart(' '));

    expect(isXidContinue('a'));
    expect(isXidContinue('0'));
    expect(isXidContinue('_'));
    expect(isXidContinue(0x0300)); // Combining grave accent
    expect(!isXidContinue(' '));
    expect(!isXidContinue('+'));

    expect(XidStart.of('a').asBool());
    expect(std.mem.eql(u8, XidStart.propAbbrName(), "XIDS"));
    expect(std.mem.eql(u8, XidContinue.propLongName(), "XID_Continue"));
});

test("unic-ucd-ident: ID_Start and ID_Continue", () => {
    expect(isIdStart('a'));
    expect(isIdStart('Z'));
    expect(isIdStart(0x03B1));
    expect(!isIdStart('5'));
    expect(!isIdStart('_'));
    expect(!isIdStart(0x110000)); // out of Unicode range

    expect(isIdContinue('a'));
    expect(isIdContinue('5'));
    expect(isIdContinue('_'));
    expect(!isIdContinue('-'));
    expect(!isIdContinue(0x110000));

    expect(IdStart.of('A').asBool());
    expect(std.mem.eql(u8, IdStart.propAbbrName(), "IDS"));
    expect(std.mem.eql(u8, IdContinue.propLongName(), "ID_Continue"));
});

test("unic-ucd-ident: Pattern_Syntax and Pattern_White_Space", () => {
    expect(isPatternSyntax('!'));
    expect(isPatternSyntax('+'));
    expect(isPatternSyntax('{'));
    expect(isPatternSyntax(0x2190)); // left arrow
    expect(isPatternSyntax(0xFE46));
    expect(!isPatternSyntax('a'));
    expect(!isPatternSyntax('0'));
    expect(!isPatternSyntax('_'));
    expect(!isPatternSyntax(' '));

    expect(isPatternWhitespace('\t'));
    expect(isPatternWhitespace('\n'));
    expect(isPatternWhitespace('\r'));
    expect(isPatternWhitespace(' '));
    expect(isPatternWhitespace(0x0085));
    expect(isPatternWhitespace(0x200E));
    expect(isPatternWhitespace(0x2028));
    expect(!isPatternWhitespace('a'));
    expect(!isPatternWhitespace(0x00A0));

    expect(std.mem.eql(u8, PatternSyntax.propAbbrName(), "Pat_Syn"));
    expect(std.mem.eql(u8, PatternWhitespace.propLongName(), "Pattern_White_Space"));
    const parsed = try PatternSyntax.fromStr("yes");
    expect(parsed.asBool());
});
