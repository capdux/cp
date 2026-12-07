// Tests for ssf (npm/ssf@0.11.2)
const std = @import("std");
import { test, expect } from "cap:test";
import { FormatTable, Options, Value, format, formatId, isDate, parseDateCode, frac } from "ssf";

test("ssf: numeric, currency, percentage, scientific, and fraction formats", () => {
    const alloc = std.testing.allocator;
    const opts = Options{};

    const s1 = try format(alloc, "#,##0.00", Value{ number: 12345.678 }, opts);
    defer alloc.free(s1);
    expect(s1).toBe("12,345.68");

    const s2 = try format(alloc, "0.00%", Value{ number: 0.1234 }, opts);
    defer alloc.free(s2);
    expect(s2).toBe("12.34%");

    const s3 = try format(alloc, "0.00E+00", Value{ number: 1234.5 }, opts);
    defer alloc.free(s3);
    expect(s3).toBe("1.23E+03");

    const s4 = try format(alloc, "\"$\"#,##0.00;(\"$\"#,##0.00)", Value{ number: -42.5 }, opts);
    defer alloc.free(s4);
    expect(s4).toBe("($42.50)");

    const s5 = try format(alloc, "# ?/?", Value{ number: 1.5 }, opts);
    defer alloc.free(s5);
    expect(s5).toBe("1 1/2");

    const fr = frac(0.75, 10, false);
    expect(fr.num).toBe(3);
    expect(fr.den).toBe(4);
});

test("ssf: date/time formats, parseDateCode, isDate, and FormatTable", () => {
    const alloc = std.testing.allocator;
    const opts = Options{};

    expect(isDate("yyyy-mm-dd")).toBe(true);
    expect(isDate("#,##0.00")).toBe(false);

    // 44927 = 2023-01-01 in Excel 1900 date system
    const dc = parseDateCode(44927.5, opts, false).?;
    expect(dc.y).toBe(2023);
    expect(dc.m).toBe(1);
    expect(dc.d).toBe(1);
    expect(dc.H).toBe(12);
    expect(dc.M).toBe(0);

    const d1 = try format(alloc, "yyyy-mm-dd", Value{ number: 44927.0 }, opts);
    defer alloc.free(d1);
    expect(d1).toBe("2023-01-01");

    const t1 = try format(alloc, "h:mm AM/PM", Value{ number: 44927.75 }, opts);
    defer alloc.free(t1);
    expect(t1).toBe("6:00 PM");

    let tbl = FormatTable.init();
    const idRes = try formatId(alloc, &tbl, 4, Value{ number: 1000.5 }, opts);
    defer alloc.free(idRes);
    expect(idRes).toBe("1,000.50");

    const customIdx = tbl.load("0.000", null);
    const customRes = try formatId(alloc, &tbl, customIdx, Value{ number: 3.14159 }, opts);
    defer alloc.free(customRes);
    expect(customRes).toBe("3.142");
});
