// Tests for strip-bom-string (npm/strip-bom-string@1.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { UTF8_BOM, stripBomString, stripBomOptional, hasBomString } from "strip-bom-string";

test("strip-bom-string: strips leading UTF-8 BOM", () => {
    expect(UTF8_BOM.len).toBe(3);
    expect(hasBomString("\xEF\xBB\xBFhello")).toBe(true);
    expect(hasBomString("hello")).toBe(false);
    expect(hasBomString("")).toBe(false);

    expect(std.mem.eql(u8, stripBomString("\xEF\xBB\xBFunicorn"), "unicorn")).toBe(true);
    expect(std.mem.eql(u8, stripBomString("unicorn"), "unicorn")).toBe(true);
    expect(std.mem.eql(u8, stripBomString("\xEF\xBB\xBF"), "")).toBe(true);
    expect(std.mem.eql(u8, stripBomString(""), "")).toBe(true);
});

test("strip-bom-string: only strips first BOM and handles optional", () => {
    const dbl = "\xEF\xBB\xBF\xEF\xBB\xBFfoo";
    const once = stripBomString(dbl);
    expect(hasBomString(once)).toBe(true);
    expect(std.mem.eql(u8, stripBomString(once), "foo")).toBe(true);

    const mid = "a\xEF\xBB\xBFb";
    expect(std.mem.eql(u8, stripBomString(mid), mid)).toBe(true);

    const opt_some = stripBomOptional("\xEF\xBB\xBFbar");
    expect(opt_some != null).toBe(true);
    expect(std.mem.eql(u8, opt_some.?, "bar")).toBe(true);

    const opt_none = stripBomOptional(null);
    expect(opt_none == null).toBe(true);
});
