// Tests for string-interner (crates.io/string-interner@0.20.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    SymbolU16,
    SymbolU32,
    SymbolUsize,
    DefaultSymbol,
    DefaultStringInterner,
    BufferStringInterner,
    BucketStringInterner,
    BucketStringInternerU16,
    encodeVarUsize,
    decodeVarUsize,
    serializeJson,
    deserializeJson,
    serializeBinary,
    deserializeBinary,
    formatDebug,
} from "string-interner";

test("string-interner: symbols non-zero roundtrip and overflow", () => {
    const s16 = SymbolU16.tryFromUsize(0).?;
    expect(s16.toUsize() == 0);
    expect(SymbolU16.tryFromUsize(65534).?.toUsize() == 65534);
    expect(SymbolU16.tryFromUsize(65535) == null);

    const s32 = SymbolU32.tryFromUsize(12345).?;
    expect(s32.toUsize() == 12345);
    expect(SymbolU32.new(std.math.maxInt(u32)) == null);

    const su = SymbolUsize.tryFromUsize(999).?;
    expect(su.toUsize() == 999);
    expect(SymbolUsize.new(std.math.maxInt(usize)) == null);
    expect(@sizeOf(DefaultSymbol) == @sizeOf(u32));
});

test("string-interner: DefaultStringInterner (StringBackend) intern, resolve, iter, clone, eql", () => {
    const alloc = std.testing.allocator;
    let interner = DefaultStringInterner.init();
    defer interner.deinit(alloc);

    expect(interner.isEmpty());
    const sym0 = try interner.getOrIntern(alloc, "Elephant");
    const sym1 = try interner.getOrIntern(alloc, "Tiger");
    const sym2 = try interner.getOrIntern(alloc, "Horse");
    const sym3 = try interner.getOrIntern(alloc, "Tiger");

    expect(!sym0.eql(sym1));
    expect(!sym0.eql(sym2));
    expect(!sym1.eql(sym2));
    expect(sym1.eql(sym3));
    expect(interner.len() == 3);
    expect(interner.contains("Horse"));
    expect(!interner.contains("Zebra"));
    expect(interner.get("Elephant").?.eql(sym0));
    expect(interner.get("Zebra") == null);

    expect(std.mem.eql(u8, interner.resolve(sym0).?, "Elephant"));
    expect(std.mem.eql(u8, interner.resolve(sym1).?, "Tiger"));
    expect(std.mem.eql(u8, interner.resolveUnchecked(sym2), "Horse"));
    expect(interner.resolve(SymbolU32.tryFromUsize(99).?) == null);

    // Clone & equality
    let cloned = try interner.clone(alloc);
    defer cloned.deinit(alloc);
    expect(interner.eql(&cloned));

    // Iteration order
    let it = interner.iter();
    const e0 = it.next().?;
    expect(e0.symbol.eql(sym0) and std.mem.eql(u8, e0.str, "Elephant"));
    const e1 = it.next().?;
    expect(e1.symbol.eql(sym1) and std.mem.eql(u8, e1.str, "Tiger"));
    const e2 = it.next().?;
    expect(e2.symbol.eql(sym2) and std.mem.eql(u8, e2.str, "Horse"));
    expect(it.next() == null);

    interner.shrinkToFit(alloc);
    expect(std.mem.eql(u8, interner.resolve(sym1).?, "Tiger"));
});

test("string-interner: BufferBackend var7 encoding, intern, resolve, iter", () => {
    const alloc = std.testing.allocator;

    // Var7 roundtrip for 1-byte, 2-byte, and large values
    let buf = std.ArrayList(u8).empty;
    defer buf.deinit(alloc);
    const n1 = try encodeVarUsize(alloc, &buf, 42);
    expect(n1 == 1);
    const d1 = decodeVarUsize(buf.items).?;
    expect(d1.value == 42 and d1.bytes_read == 1);

    buf.clearRetainingCapacity();
    const n2 = try encodeVarUsize(alloc, &buf, 16385);
    expect(n2 == 3);
    const d2 = decodeVarUsize(buf.items).?;
    expect(d2.value == 16385 and d2.bytes_read == 3);

    let interner = BufferStringInterner.init();
    defer interner.deinit(alloc);
    const a = try interner.getOrIntern(alloc, "Earth");
    const b = try interner.getOrIntern(alloc, "Water");
    const c = try interner.getOrIntern(alloc, "Fire");
    const b2 = try interner.getOrIntern(alloc, "Water");
    expect(b.eql(b2));
    expect(interner.len() == 3);
    expect(std.mem.eql(u8, interner.resolve(a).?, "Earth"));
    expect(std.mem.eql(u8, interner.resolve(b).?, "Water"));
    expect(std.mem.eql(u8, interner.resolve(c).?, "Fire"));

    let it = interner.iter();
    expect(it.len() == 3);
    expect(std.mem.eql(u8, it.next().?.str, "Earth"));
    expect(std.mem.eql(u8, it.next().?.str, "Water"));
    expect(std.mem.eql(u8, it.next().?.str, "Fire"));
    expect(it.len() == 0);
    expect(it.next() == null);
});

test("string-interner: BucketBackend static & dynamic strings, U16, serde JSON & binary", () => {
    const alloc = std.testing.allocator;
    let interner = BucketStringInternerU16.init();
    defer interner.deinit(alloc);

    const s0 = try interner.getOrInternStatic(alloc, "static_one");
    const s1 = try interner.getOrIntern(alloc, "dynamic_two");
    const s2 = try interner.getOrIntern(alloc, "line\nwith \"quotes\"");
    const s0b = try interner.getOrIntern(alloc, "static_one");
    expect(s0.eql(s0b));
    expect(interner.len() == 3);
    expect(std.mem.eql(u8, interner.resolve(s0).?, "static_one"));
    expect(std.mem.eql(u8, interner.resolve(s1).?, "dynamic_two"));
    expect(std.mem.eql(u8, interner.resolve(s2).?, "line\nwith \"quotes\""));

    // JSON serde roundtrip
    const json = try serializeJson(BucketStringInternerU16, alloc, &interner);
    defer alloc.free(json);
    let restored_json = try deserializeJson(BucketStringInternerU16, alloc, json);
    defer restored_json.deinit(alloc);
    expect(interner.eql(&restored_json));

    // Binary serde roundtrip
    const bin = try serializeBinary(BucketStringInternerU16, alloc, &interner);
    defer alloc.free(bin);
    let restored_bin = try deserializeBinary(BucketStringInternerU16, alloc, bin);
    defer restored_bin.deinit(alloc);
    expect(interner.eql(&restored_bin));

    // Debug format
    const dbg = try formatDebug(BucketStringInternerU16, alloc, &interner);
    defer alloc.free(dbg);
    expect(std.mem.startsWith(u8, dbg, "StringInterner { len: 3,"));

    // BucketStringInterner with many entries triggering rehash & bucket growth
    let big = BucketStringInterner.init();
    defer big.deinit(alloc);
    let tmp_buf: [32]u8 = undefined;
    for (i of 0..64) {
        const key = std.fmt.bufPrint(&tmp_buf, "item_{d}", .{i}) catch unreachable;
        const sym = try big.getOrIntern(alloc, key);
        expect(std.mem.eql(u8, big.resolve(sym).?, key));
    }
    expect(big.len() == 64);
});
