const std = @import("std");
import * as lex from "../../packages/lexical/src/index.cp";

pub fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. Integer parsing & partial parsing
    const int1 = lex.parseI64("-12345");
    if (!int1.ok or int1.value != -12345 or int1.count != 6) return error.BadParseI64;

    const p1 = lex.parseI64Partial("3a5");
    if (!p1.ok or p1.value != 3 or p1.count != 1) return error.BadPartialI64;

    const hex_res = lex.parseU64WithFormat("ff", lex.FORMAT_HEX);
    if (!hex_res.ok or hex_res.value != 255) return error.BadHexU64;

    const rust_int = lex.parseI64WithFormat("1_000_000", lex.FORMAT_RUST);
    if (!rust_int.ok or rust_int.value != 1000000) return error.BadRustSep;

    // 2. Float parsing (standard, JSON, custom decimal/exponent)
    const f1 = lex.parseF64("3.5");
    if (!f1.ok or @abs(f1.value - 3.5) > 1e-12) return error.BadParseF64;

    const fp1 = lex.parseF64Partial("1.25xyz");
    if (!fp1.ok or @abs(fp1.value - 1.25) > 1e-12 or fp1.count != 4) return error.BadPartialF64;

    const json_bad = lex.parseF64WithOptions("+1.0", lex.FORMAT_JSON, lex.ParseFloatOptions.json());
    if (json_bad.ok) return error.JsonShouldRejectPlus;

    const json_nan = lex.parseF64WithOptions("NaN", lex.FORMAT_JSON, lex.ParseFloatOptions.json());
    if (json_nan.ok) return error.JsonShouldRejectNan;

    const custom_opts = lex.ParseFloatOptions.standard().withDecimalPoint(',').withExponent('^');
    const custom_f = lex.parseF64WithOptions("1,2345^4", lex.FORMAT_STANDARD, custom_opts);
    if (!custom_f.ok or @abs(custom_f.value - 12345.0) > 1e-6) return error.BadCustomFloat;

    // 3. Number-to-string formatting
    const s_int = try lex.i64ToString(allocator, -42);
    defer allocator.free(s_int);
    if (!std.mem.eql(u8, s_int, "-42")) return error.BadI64ToString;

    const s_hex = try lex.u64ToStringWithOptions(allocator, 255, lex.FORMAT_HEX, lex.WriteIntegerOptions.standard().withUppercase(true));
    defer allocator.free(s_hex);
    if (!std.mem.eql(u8, s_hex, "FF")) return error.BadHexToString;

    const s_f0 = try lex.f64ToString(allocator, 0.0);
    defer allocator.free(s_f0);
    if (!std.mem.eql(u8, s_f0, "0.0")) return error.BadF64Zero;

    const s_trim = try lex.f64ToStringWithOptions(allocator, 0.0, lex.WriteFloatOptions.standard().withTrimFloats(true));
    defer allocator.free(s_trim);
    if (!std.mem.eql(u8, s_trim, "0")) return error.BadF64Trim;

    // 4. Buffer writer helpers
    let buf: [64]u8 = undefined;
    const fixed = lex.writeF64FixedToSlice(3.14159, 2, &buf);
    if (!std.mem.eql(u8, fixed, "3.14")) return error.BadFixedSlice;

    // 5. NumberFormatBuilder validation
    const built = try lex.NumberFormatBuilder.init().radix(10).digitSeparator('_').noSpecial(true).buildStrict();
    if (!built.isValid() or !built.hasDigitSeparator()) return error.BadBuilder;
}
