// cap/test/testPkgGixConfigValue.cp — Tests for packages/gix-config-value (crates.io/gix-config-value@0.21.2)

const std = @import("std");
import { test, expect, expectEq } from "cap:test";
import { strEq } from "cap:ascii";
import {
    ErrorKind,
    Suffix,
    Integer,
    Boolean,
    ColorNameKind,
    ColorName,
    Attribute,
    Color,
    ATTR_BOLD,
    ATTR_DIM,
    ATTR_ITALIC,
    ATTR_UL,
    ATTR_RESET,
    ATTR_NO_BOLD,
    ATTR_NO_UL,
    InterpolateContext,
    homeForUser,
    Path,
} from "gix-config-value";

fn mockHomeForUser(username: []const u8, alloc: std.mem.Allocator): ([]u8)? {
    if (strEq(username, "alice")) {
        return alloc.dupe(u8, "/home/alice") catch return null;
    }
    if (strEq(username, "bob")) {
        return alloc.dupe(u8, "/Users/bob") catch return null;
    }
    return null;
}

test("gix-config-value: Boolean parsing (keywords, empty, numbers, invalid)", () => {
    const t1 = Boolean.tryFromStr("true");
    expect(t1.isOk());
    expect(t1.value.isTrue());
    expect(strEq(t1.value.asStr(), "true"));

    expect(Boolean.tryFromStr("TRUE").value.isTrue());
    expect(Boolean.tryFromStr("yes").value.isTrue());
    expect(Boolean.tryFromStr("YeS").value.isTrue());
    expect(Boolean.tryFromStr("on").value.isTrue());
    expect(Boolean.tryFromStr("ON").value.isTrue());

    const f1 = Boolean.tryFromStr("false");
    expect(f1.isOk());
    expect(!f1.value.isTrue());
    expect(strEq(f1.value.asStr(), "false"));

    expect(!Boolean.tryFromStr("FALSE").value.isTrue());
    expect(!Boolean.tryFromStr("no").value.isTrue());
    expect(!Boolean.tryFromStr("No").value.isTrue());
    expect(!Boolean.tryFromStr("off").value.isTrue());
    expect(!Boolean.tryFromStr("").value.isTrue());

    // Numeric booleans
    expect(!Boolean.tryFromStr("0").value.isTrue());
    expect(!Boolean.tryFromStr("0k").value.isTrue());
    expect(!Boolean.tryFromStr("-0").value.isTrue());
    expect(Boolean.tryFromStr("1").value.isTrue());
    expect(Boolean.tryFromStr("-42").value.isTrue());
    expect(Boolean.tryFromStr("10m").value.isTrue());
    expect(Boolean.tryFromStr("0x10").value.isTrue());
    expect(!Boolean.tryFromStr("0b0").value.isTrue());

    // Invalid booleans
    const bad = Boolean.tryFromStr("maybe");
    expect(!bad.isOk());
    expect(bad.err.isValidation());
    expect(bad.err.input != null);
    expect(strEq(bad.err.input.?, "maybe"));
});

test("gix-config-value: Integer parsing (bases, suffixes, conversions, overflow)", () => {
    const alloc = std.testing.allocator;

    const p1 = Integer.tryFromStr("42");
    expect(p1.isOk());
    expectEq(p1.value.value, @as(i64, 42));
    expect(p1.value.suffix == null);
    expectEq(p1.value.toDecimal().?, @as(i64, 42));

    const p2 = Integer.tryFromStr("10m");
    expect(p2.isOk());
    expectEq(p2.value.value, @as(i64, 10));
    expect(p2.value.suffix.? == Suffix.Mebi);
    expectEq(p2.value.toDecimal().?, @as(i64, 10 * 1024 * 1024));

    const p2_str = p2.value.toString(alloc).?;
    defer alloc.free(p2_str);
    expect(strEq(p2_str, "10m"));

    // Bases: hex, binary, octal, signed
    expectEq(Integer.fromBytesI64("0x10").value, @as(i64, 16));
    expectEq(Integer.fromBytesI64("-0Xff").value, @as(i64, -255));
    expectEq(Integer.fromBytesI64("0b1010").value, @as(i64, 10));
    expectEq(Integer.fromBytesI64("077").value, @as(i64, 63));
    expectEq(Integer.fromBytesI64("+0").value, @as(i64, 0));
    expectEq(Integer.fromBytesI64("-2K").value, @as(i64, -2048));
    expectEq(Integer.fromBytesI64("3G").value, @as(i64, 3 * 1024 * 1024 * 1024));

    // Target conversions
    const u_ok = Integer.fromBytesUsize("10m");
    expect(u_ok.isOk());
    expectEq(u_ok.value, @as(usize, 10 * 1024 * 1024));

    const u_neg = Integer.fromBytesU64("-1");
    expect(!u_neg.isOk());
    expect(u_neg.err.isOutOfRange());

    const i32_oor = Integer.fromBytesI32("3g");
    expect(!i32_oor.isOk());
    expect(i32_oor.err.isOutOfRange());

    // Overflow on suffix multiplication
    const ovf = Integer.fromBytesI64("9223372036854775807k");
    expect(!ovf.isOk());
    expect(ovf.err.isOverflow());

    // Reject double signs & invalid digits
    expect(!Integer.tryFromStr("0x+1").isOk());
    expect(!Integer.tryFromStr("0x-1").isOk());
    expect(!Integer.tryFromStr("09").isOk());
    expect(!Integer.tryFromStr("k").isOk());
    expect(!Integer.tryFromStr("").isOk());
});

test("gix-config-value: ColorName, Attribute, and Color parsing + formatting", () => {
    const alloc = std.testing.allocator;

    // ColorName variants
    expect(ColorName.fromStr("red").value.kind == ColorNameKind.Red);
    expect(ColorName.fromStr("BrightRed").value.kind == ColorNameKind.BrightRed);
    expect(ColorName.fromStr("normal").value.kind == ColorNameKind.Normal);
    expect(ColorName.fromStr("-1").value.kind == ColorNameKind.Normal);
    expect(ColorName.fromStr("DEFAULT").value.kind == ColorNameKind.Default);

    const ansi = ColorName.fromStr("214");
    expect(ansi.isOk());
    expect(ansi.value.kind == ColorNameKind.Ansi);
    expectEq(ansi.value.ansi, @as(u8, 214));
    expect(!ColorName.fromStr("256").isOk());
    expect(!ColorName.fromStr("brightnormal").isOk());
    expect(!ColorName.fromStr("brightdefault").isOk());

    // 12-bit and 24-bit hex RGB
    const rgb12 = ColorName.fromStr("#f1b");
    expect(rgb12.isOk());
    expectEq(rgb12.value.rgb.r, @as(u8, 0xff));
    expectEq(rgb12.value.rgb.g, @as(u8, 0x11));
    expectEq(rgb12.value.rgb.b, @as(u8, 0xbb));

    const rgb24 = ColorName.fromStr("#12aB34");
    expect(rgb24.isOk());
    expectEq(rgb24.value.rgb.r, @as(u8, 0x12));
    expectEq(rgb24.value.rgb.g, @as(u8, 0xab));
    expectEq(rgb24.value.rgb.b, @as(u8, 0x34));
    expect(!ColorName.fromStr("#1234").isOk());

    // Attributes
    expectEq(Attribute.fromStr("bold").value.bits, ATTR_BOLD);
    expectEq(Attribute.fromStr("no-bold").value.bits, ATTR_NO_BOLD);
    expectEq(Attribute.fromStr("nobold").value.bits, ATTR_NO_BOLD);
    expectEq(Attribute.fromStr("noul").value.bits, ATTR_NO_UL);
    expectEq(Attribute.fromStr("RESET").value.bits, ATTR_RESET);
    expect(!Attribute.fromStr("noreset").isOk());
    expect(!Attribute.fromStr("no-reset").isOk());

    // Full Color parsing & round-trip formatting
    const c_res = Color.tryFromStr("brightred #0f0 bold no-ul italic");
    expect(c_res.isOk());
    expect(c_res.value.foreground.?.kind == ColorNameKind.BrightRed);
    expect(c_res.value.background.?.kind == ColorNameKind.Rgb);
    expectEq(c_res.value.background.?.rgb.g, @as(u8, 0xff));
    expect(c_res.value.attributes.contains(Attribute { bits: ATTR_BOLD | ATTR_ITALIC | ATTR_NO_UL }));

    const rendered = c_res.value.toString(alloc).?;
    defer alloc.free(rendered);
    expect(strEq(rendered, "brightred #00ff00 bold italic noul"));

    // Reject >2 color names or unknown tokens
    expect(!Color.tryFromStr("red green blue").isOk());
    expect(!Color.tryFromStr("red unknownattr").isOk());

    // Empty color is valid (default empty)
    const empty_c = Color.tryFromStr("   ");
    expect(empty_c.isOk());
    expect(empty_c.value.foreground == null);
    expect(empty_c.value.background == null);
    expect(empty_c.value.attributes.isEmpty());
});

test("gix-config-value: Path optional prefix and interpolation", () => {
    const alloc = std.testing.allocator;

    const regular = Path.fromStr("/etc/gitconfig");
    expect(!regular.is_optional);
    expect(strEq(regular.asBytes(), "/etc/gitconfig"));

    const opt = Path.fromStr(":(optional)~/.git-blame-ignore-revs");
    expect(opt.is_optional);
    expect(strEq(opt.asBytes(), "~/.git-blame-ignore-revs"));

    const ctx = InterpolateContext {
        git_install_dir: "/usr/share/git-core",
        home_dir: "/home/dev",
        home_for_user: mockHomeForUser,
    };

    // ~/ expansion
    const r_home = opt.interpolate(alloc, ctx);
    expect(r_home.isOk());
    defer alloc.free(r_home.path.?);
    expect(strEq(r_home.path.?, "/home/dev/.git-blame-ignore-revs"));

    // ~ alone
    const r_tilde = Path.fromStr("~").interpolate(alloc, ctx);
    expect(r_tilde.isOk());
    defer alloc.free(r_tilde.path.?);
    expect(strEq(r_tilde.path.?, "/home/dev"));

    // ~user/ expansion
    const r_user = Path.fromStr("~alice/.gitconfig").interpolate(alloc, ctx);
    expect(r_user.isOk());
    defer alloc.free(r_user.path.?);
    expect(strEq(r_user.path.?, "/home/alice/.gitconfig"));

    // Unknown user -> NotFound
    const r_unknown = Path.fromStr("~nobody/.gitconfig").interpolate(alloc, ctx);
    expect(!r_unknown.isOk());
    expect(r_unknown.err.isNotFound());

    // %(prefix)/ expansion
    const r_prefix = Path.fromStr("%(prefix)/etc/gitconfig").interpolate(alloc, ctx);
    expect(r_prefix.isOk());
    defer alloc.free(r_prefix.path.?);
    expect(strEq(r_prefix.path.?, "/usr/share/git-core/etc/gitconfig"));

    // Empty path -> NotFound
    const r_empty = Path.fromStr("").interpolate(alloc, ctx);
    expect(!r_empty.isOk());
    expect(r_empty.err.isNotFound());

    // Missing home_dir -> NotFound
    const empty_ctx = InterpolateContext {};
    const r_no_home = Path.fromStr("~/foo").interpolate(alloc, empty_ctx);
    expect(!r_no_home.isOk());
    expect(r_no_home.err.isNotFound());

    // POSIX homeForUser lookup for root (if /etc/passwd exists)
    if (root_home := homeForUser("root", alloc)) {
        defer alloc.free(root_home);
        expect(root_home.len > 0);
    }
});
