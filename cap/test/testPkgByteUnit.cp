// Tests for byte-unit (crates.io/byte-unit@5.2.6)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Unit,
    UnitType,
    Byte,
    AdjustedByte,
    Bit,
    AdjustedBit,
    Byte64,
    Bit64,
    Decimal,
    FormatOptions,
    DisplaySpec,
    Alignment,
    formatByte,
    formatAdjustedByte,
    byteJsonSchema,
    encodeByteBinary,
    decodeByteBinary,
    byteToBit,
    bitToByteExact,
    convertUnitValue,
    sumBytesChecked,
    formatByteRateBuf,
} from "byte-unit";

test("byte-unit: Unit parsing, formatting, and categorization", () => {
    expect(std.mem.eql(u8, Unit.KB.asStr(), "KB")).toBe(true);
    expect(std.mem.eql(u8, Unit.MiB.asStr(), "MiB")).toBe(true);
    expect(std.mem.eql(u8, Unit.Gbit.asStr(), "Gb")).toBe(true);
    expect(std.mem.eql(u8, Unit.Tibit.asStr(), "Tib")).toBe(true);

    expect(Unit.parseStr("K", true, true).ok == Unit.KB).toBe(true);
    expect(Unit.parseStr("K", true, false).ok == Unit.Kbit).toBe(true);
    expect(Unit.parseStr("KB", true, true).ok == Unit.KB).toBe(true);
    expect(Unit.parseStr("Kb", true, true).ok == Unit.KB).toBe(true);
    expect(Unit.parseStr("Kbit", true, true).ok == Unit.Kbit).toBe(true);
    expect(Unit.parseStr("KB", false, true).ok == Unit.KB).toBe(true);
    expect(Unit.parseStr("Kb", false, true).ok == Unit.Kbit).toBe(true);
    expect(Unit.parseStr("Kib", true, true).ok == Unit.KiB).toBe(true);
    expect(Unit.parseStr("Kib", false, true).ok == Unit.Kibit).toBe(true);
    expect(Unit.parseStr("YiB", false, true).ok == Unit.YiB).toBe(true);
    expect(Unit.parseStr("XYZ", true, true).isOk()).toBe(false);

    expect(Unit.KB.isBit()).toBe(false);
    expect(Unit.Kbit.isBit()).toBe(true);
    expect(Unit.MiB.isBinaryMultiples()).toBe(true);
    expect(Unit.MB.isBinaryMultiples()).toBe(false);
});

test("byte-unit: Byte constructors, parsing, arithmetic, and unit discovery", () => {
    expect(Byte.fromU64(15000).asU64()).toBe(15000);
    expect(Byte.fromU64WithUnit(15, Unit.KB).?.asU64()).toBe(15000);
    expect(Byte.parseStr("50.84 MB", true).ok.asU64()).toBe(50840000);
    expect(Byte.parseStr("123KiB", true).ok.asU64()).toBe(123 * 1024);
    expect(Byte.parseStr("123Kib", false).ok.asU64()).toBe((123 * 1024) / 8);

    const a = Byte.fromU64(15500);
    const b = Byte.fromU64(500);
    expect(a.add(b).?.asU64()).toBe(16000);
    expect(a.subtract(b).?.asU64()).toBe(15000);
    expect(a.multiply(2).?.asU64()).toBe(31000);
    expect(a.divide(5).?.asU64()).toBe(3100);
    expect(b.subtract(a) == null).toBe(true);
    expect(a.divide(0) == null).toBe(true);

    // Exact & recoverable unit discovery
    const ex1 = Byte.fromU64(3145728).getExactUnit(true);
    expect(ex1.value).toBe(3);
    expect(ex1.unit == Unit.MiB).toBe(true);

    const ex2 = Byte.fromU64(375000).getExactUnit(true);
    expect(ex2.value).toBe(3);
    expect(ex2.unit == Unit.Mbit).toBe(true);

    const ex3 = Byte.fromU64(375000).getExactUnit(false);
    expect(ex3.value).toBe(375);
    expect(ex3.unit == Unit.KB).toBe(true);

    const rec = Byte.fromU64(50840000).getRecoverableUnit(false, 2);
    expect(rec.unit == Unit.MB).toBe(true);
    expect(rec.value.eql(Decimal.parseStr("50.84").?)).toBe(true);

    let buf: [64]u8 = undefined;
    expect(std.mem.eql(u8, a.formatBuf(&buf), "15500")).toBe(true);
    expect(std.mem.eql(u8, a.formatWithOptions(&buf, FormatOptions.alternateDefault()), "15.5 KB")).toBe(true);
    expect(std.mem.eql(u8, a.formatWithOptions(&buf, FormatOptions.alternateWithPrecision(0)), "15500 B")).toBe(true);
});

test("byte-unit: AdjustedByte, Bit, AdjustedBit, Byte64, Bit64", () => {
    let buf: [64]u8 = undefined;
    const byte = Byte.parseStr("123KiB", true).ok;
    const adj = byte.getAdjustedUnit(Unit.KB);
    expect(std.mem.eql(u8, adj.formatBuf(&buf), "125.952 KB")).toBe(true);
    expect(std.mem.eql(u8, adj.formatPrecisionBuf(&buf, 2), "125.95 KB")).toBe(true);

    const app = Byte.fromU64(1500000).getAppropriateUnit(UnitType.Binary);
    expect(std.mem.eql(u8, app.formatPrecisionBuf(&buf, 2), "1.43 MiB")).toBe(true);

    // Bit parsing is case-sensitive
    const bit = Bit.parseStr("123Kib").ok;
    const adj_bit = bit.getAdjustedUnit(Unit.Kbit);
    expect(std.mem.eql(u8, adj_bit.formatBuf(&buf), "125.952 Kb")).toBe(true);
    expect(std.mem.eql(u8, adj_bit.formatPrecisionBuf(&buf, 2), "125.95 Kb")).toBe(true);

    // Byte64 / Bit64
    const b64 = Byte64.parseStr("10 MiB", true).ok;
    expect(b64.asU64()).toBe(10 * 1024 * 1024);
    const bit64 = Bit64.parseStr("8 Kb").ok;
    expect(bit64.asU64()).toBe(8000);
});

test("byte-unit: DisplaySpec, JSON serde, binary codec, schema, and conversions", () => {
    const allocator = std.heap.page_allocator;
    const b = Byte.fromU64(15500);

    // DisplaySpec width & alignment
    let buf: [64]u8 = undefined;
    const spec = DisplaySpec {
        alternate: true,
        precision: null,
        width: 10,
        alignment: Alignment.Right,
        fill: '.',
        space_before_unit: true,
    };
    expect(std.mem.eql(u8, formatByte(&buf, b, spec), "...15.5 KB")).toBe(true);

    // JSON serde roundtrip
    const j_human = try b.serializeJson(allocator, true);
    defer allocator.free(j_human);
    expect(std.mem.eql(u8, j_human, "\"15.5 KB\"")).toBe(true);
    const b_back = try Byte.deserializeJson(allocator, j_human);
    expect(b_back.eql(b)).toBe(true);

    // Binary serde roundtrip
    const bin = encodeByteBinary(b);
    expect(decodeByteBinary(bin).?.eql(b)).toBe(true);

    // Schema descriptor
    const schema_json = try byteJsonSchema().toJson(allocator);
    defer allocator.free(schema_json);
    expect(std.mem.indexOf(u8, schema_json, "\"title\":\"Byte\"") != null).toBe(true);

    // Cross-type conversions & aggregations
    const bits = byteToBit(b).?;
    expect(bits.asU128()).toBe(15500 * 8);
    expect(bitToByteExact(bits).?.eql(b)).toBe(true);
    expect(convertUnitValue(1.0, Unit.KiB, Unit.B)).toBe(1024.0);

    const arr: [2]Byte = [Byte.KILOBYTE, Byte.fromU64(500)];
    expect(sumBytesChecked(&arr).?.asU64()).toBe(1500);
    expect(std.mem.eql(u8, formatByteRateBuf(&buf, Byte.fromU64(12500000), UnitType.Decimal, 1), "12.5 MB/s")).toBe(true);
});
