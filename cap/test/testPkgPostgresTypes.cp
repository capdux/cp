// Tests for postgres-types (crates.io/postgres-types@0.2.15)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Type,
    Kind,
    ByteBuf,
    ByteCursor,
    Format,
    IsNull,
    SqlValue,
    SystemTime,
    PgLsn,
    SpecialDate,
    SpecialTimestamp,
    NaiveDate,
    NaiveTime,
    NaiveDateTime,
    DateTimeUtc,
    Uuid,
    JsonValue,
    IpAddr,
    IpInet,
    IpCidr,
    GeoPoint,
    GeoRect,
    GeoLineString,
    MacAddress,
    BitVec,
    SmolStr,
    int4ArrayToSql,
    int4ArrayFromSql,
    textArrayToSql,
    textArrayFromSql,
    optInt4ArrayToSql,
    optInt4ArrayFromSql,
    Int4Range,
    Int8Range,
    int4MultirangeToSql,
    int4MultirangeFromSql,
    CompositeValue,
    writeCompositeRecord,
    readCompositeField,
    readBeI32,
} from "postgres-types";

test("postgres-types: Type catalog OIDs, names, kinds, and custom types", () => {
    expect(Type.BOOL.oid() == 16).toBe(true);
    expect(std.mem.eql(u8, Type.BOOL.name(), "bool")).toBe(true);
    expect(Type.INT4.oid() == 23).toBe(true);
    expect(Type.TEXT.oid() == 25).toBe(true);
    expect(Type.UUID.oid() == 2950).toBe(true);
    expect(Type.JSONB.oid() == 3802).toBe(true);
    expect(Type.PG_LSN.oid() == 3220).toBe(true);

    const looked_up = Type.fromOid(23).?;
    expect(looked_up.eql(Type.INT4)).toBe(true);
    expect(std.mem.eql(u8, looked_up.schema(), "pg_catalog")).toBe(true);
    expect(Type.INT4_ARRAY.kind().isArray()).toBe(true);
    expect(Type.INT4_RANGE.kind().isRange()).toBe(true);

    const custom = Type.new("mood", 99999, .Simple, "public");
    expect(custom.oid() == 99999).toBe(true);
    expect(std.mem.eql(u8, custom.schema(), "public")).toBe(true);
    expect(Format.Binary.code() == 1).toBe(true);
});

test("postgres-types: PgLsn, SpecialDate/SpecialTimestamp, and temporal codecs", () => {
    const alloc = std.testing.allocator;
    let buf = ByteBuf.new(alloc);
    defer buf.deinit();

    // PgLsn
    const lsn = try PgLsn.fromStr("16/B374D848");
    const lsn_str = try lsn.formatAlloc(alloc);
    defer alloc.free(lsn_str);
    expect(std.mem.eql(u8, lsn_str, "16/B374D848")).toBe(true);
    * = try lsn.toSql(Type.PG_LSN, &buf);
    const lsn_dec = try PgLsn.fromSql(Type.PG_LSN, buf.asSlice());
    expect(lsn_dec.eql(lsn)).toBe(true);
    buf.clear();

    // SpecialDate +/- infinity
    const sd_pos: SpecialDate = .PosInfinity;
    * = try sd_pos.toSql(Type.DATE, &buf);
    const sd = try SpecialDate.fromSql(Type.DATE, buf.asSlice());
    expect(sd.eql(SpecialDate.PosInfinity)).toBe(true);
    buf.clear();

    // SpecialTimestamp -infinity
    const st_neg: SpecialTimestamp = .NegInfinity;
    * = try st_neg.toSql(Type.TIMESTAMPTZ, &buf);
    const st = try SpecialTimestamp.fromSql(Type.TIMESTAMPTZ, buf.asSlice());
    expect(st.eql(SpecialTimestamp.NegInfinity)).toBe(true);
    buf.clear();

    // NaiveDate: 2026-12-07 roundtrip
    const d = try NaiveDate.fromYmd(2026, 12, 7);
    * = try d.toSql(Type.DATE, &buf);
    const d_dec = try NaiveDate.fromSql(Type.DATE, buf.asSlice());
    expect(d_dec.eql(d)).toBe(true);
    buf.clear();

    // NaiveTime: 13:41:59.123456 roundtrip
    const tm = try NaiveTime.fromHmsMicro(13, 41, 59, 123456);
    * = try tm.toSql(Type.TIME, &buf);
    const tm_dec = try NaiveTime.fromSql(Type.TIME, buf.asSlice());
    expect(tm_dec.eql(tm)).toBe(true);
    buf.clear();

    // NaiveDateTime & DateTimeUtc & SystemTime
    const ndt = NaiveDateTime.new(d, tm);
    * = try ndt.toSql(Type.TIMESTAMP, &buf);
    const ndt_dec = try NaiveDateTime.fromSql(Type.TIMESTAMP, buf.asSlice());
    expect(ndt_dec.eql(ndt)).toBe(true);
    buf.clear();

    const utc = try DateTimeUtc.fromUnix(1700000000, 654321);
    * = try utc.toSql(Type.TIMESTAMPTZ, &buf);
    const utc_dec = try DateTimeUtc.fromSql(Type.TIMESTAMPTZ, buf.asSlice());
    expect(utc_dec.eql(utc)).toBe(true);
    buf.clear();

    const sys = SystemTime.fromUnix(1700000000, 123000);
    * = try sys.toSql(Type.TIMESTAMPTZ, &buf);
    const sys_dec = try SystemTime.fromSql(Type.TIMESTAMPTZ, buf.asSlice());
    expect(sys_dec.eql(sys)).toBe(true);
});

test("postgres-types: Uuid, Json/Jsonb, IpInet/IpCidr, Geo, MacAddress, BitVec, SmolStr", () => {
    const alloc = std.testing.allocator;
    let buf = ByteBuf.new(alloc);
    defer buf.deinit();

    // Uuid
    const u = try Uuid.parse("550e8400-e29b-41d4-a716-446655440000");
    * = try u.toSql(Type.UUID, &buf);
    const u_dec = try Uuid.fromSql(Type.UUID, buf.asSlice());
    expect(u_dec.eql(u)).toBe(true);
    const u_str = try u_dec.formatHyphenated(alloc);
    defer alloc.free(u_str);
    expect(std.mem.eql(u8, u_str, "550e8400-e29b-41d4-a716-446655440000")).toBe(true);
    buf.clear();

    // JSONB (has leading 0x01 version byte)
    const jv = JsonValue.new("{\"ok\":true}");
    * = try jv.toSql(Type.JSONB, &buf);
    expect(buf.asSlice()[0] == 1).toBe(true);
    const jv_dec = try JsonValue.fromSql(Type.JSONB, buf.asSlice());
    expect(std.mem.eql(u8, jv_dec.asStr(), "{\"ok\":true}")).toBe(true);
    buf.clear();

    // IpInet & IpCidr
    const v4: [4]u8 = [10, 0, 0, 0];
    const cidr = try IpCidr.new(IpAddr { V4: v4 }, 8);
    * = try cidr.toSql(Type.CIDR, &buf);
    const cidr_dec = try IpCidr.fromSql(Type.CIDR, buf.asSlice());
    expect(cidr_dec.prefix_len == 8).toBe(true);
    buf.clear();

    // GeoPoint & GeoRect
    const gp = GeoPoint.new(12.5, -3.25);
    * = try gp.toSql(Type.POINT, &buf);
    const gp_dec = try GeoPoint.fromSql(Type.POINT, buf.asSlice());
    expect(gp_dec.x == 12.5 and gp_dec.y == -3.25).toBe(true);
    buf.clear();

    const gr = GeoRect.new(GeoPoint.new(1.0, 2.0), GeoPoint.new(5.0, 6.0));
    * = try gr.toSql(Type.BOX, &buf);
    const gr_dec = try GeoRect.fromSql(Type.BOX, buf.asSlice());
    expect(gr_dec.min.x == 1.0 and gr_dec.max.y == 6.0).toBe(true);
    buf.clear();

    // MacAddress
    const mac_bytes: [6]u8 = [0x08, 0x00, 0x2b, 0x01, 0x02, 0x03];
    const mac = MacAddress.new(mac_bytes);
    * = try mac.toSql(Type.MACADDR, &buf);
    const mac_dec = try MacAddress.fromSql(Type.MACADDR, buf.asSlice());
    expect(mac_dec.eql(mac)).toBe(true);
    const mac_s = try mac_dec.formatColon(alloc);
    defer alloc.free(mac_s);
    expect(std.mem.eql(u8, mac_s, "08:00:2b:01:02:03")).toBe(true);
    buf.clear();

    // BitVec
    const bv_raw: [2]u8 = [0b10110000, 0b10000000];
    let bv = try BitVec.fromBytes(alloc, 9, &bv_raw);
    defer bv.deinit();
    * = try bv.toSql(Type.VARBIT, &buf);
    let bv_dec = try BitVec.fromSql(alloc, Type.VARBIT, buf.asSlice());
    defer bv_dec.deinit();
    expect(bv_dec.len() == 9 and bv_dec.get(0).? == true and bv_dec.get(1).? == false and bv_dec.get(8).? == true).toBe(true);
    buf.clear();

    // SmolStr (inline <= 24 bytes)
    let sm = try SmolStr.new(alloc, "hello smol");
    defer sm.deinit(alloc);
    expect(sm.isInline()).toBe(true);
    * = try sm.toSql(Type.TEXT, &buf);
    let sm_dec = try SmolStr.fromSql(alloc, Type.TEXT, buf.asSlice());
    defer sm_dec.deinit(alloc);
    expect(std.mem.eql(u8, sm_dec.asStr(), "hello smol")).toBe(true);
});

test("postgres-types: Arrays, Ranges, Multiranges, Composite records, and SqlValue", () => {
    const alloc = std.testing.allocator;
    let buf = ByteBuf.new(alloc);
    defer buf.deinit();

    // INT4[]
    const ints: [3]i32 = [10, -20, 30];
    * = try int4ArrayToSql(alloc, &ints, Type.INT4_ARRAY, &buf);
    const ints_dec = try int4ArrayFromSql(alloc, Type.INT4_ARRAY, buf.asSlice());
    defer alloc.free(ints_dec);
    expect(ints_dec.len == 3 and ints_dec[0] == 10 and ints_dec[1] == -20 and ints_dec[2] == 30).toBe(true);
    buf.clear();

    // Nullable INT4[]
    const opt_ints: [3]i32? = [1, null, 3];
    * = try optInt4ArrayToSql(alloc, &opt_ints, Type.INT4_ARRAY, &buf);
    const opt_dec = try optInt4ArrayFromSql(alloc, Type.INT4_ARRAY, buf.asSlice());
    defer alloc.free(opt_dec);
    expect(opt_dec[0].? == 1 and opt_dec[1] == null and opt_dec[2].? == 3).toBe(true);
    buf.clear();

    // TEXT[]
    const strs: [2][]const u8 = ["alpha", "beta"];
    * = try textArrayToSql(alloc, &strs, Type.TEXT_ARRAY, &buf);
    const strs_dec = try textArrayFromSql(alloc, Type.TEXT_ARRAY, buf.asSlice());
    defer alloc.free(strs_dec);
    expect(strs_dec.len == 2 and std.mem.eql(u8, strs_dec[1], "beta")).toBe(true);
    buf.clear();

    // INT4MULTIRANGE
    const mr: [2]Int4Range = [Int4Range.closedOpen(1, 5), Int4Range.closedOpen(10, 20)];
    * = try int4MultirangeToSql(alloc, &mr, Type.INT4MULTI_RANGE, &buf);
    const mr_dec = try int4MultirangeFromSql(alloc, Type.INT4MULTI_RANGE, buf.asSlice());
    defer alloc.free(mr_dec);
    expect(mr_dec.len == 2).toBe(true);
    buf.clear();

    // Composite record
    const cfields: [2]CompositeValue = [
        CompositeValue { type_oid: Type.TEXT.oid(), raw: "alice" },
        CompositeValue { type_oid: Type.INT4.oid(), raw: null },
    ];
    try writeCompositeRecord(&cfields, &buf);
    let cur = ByteCursor.new(buf.asSlice());
    expect((try readBeI32(&cur)) == 2).toBe(true);
    const cf0 = try readCompositeField(&cur);
    expect(cf0.type_oid == Type.TEXT.oid() and std.mem.eql(u8, cf0.raw.?, "alice")).toBe(true);
    const cf1 = try readCompositeField(&cur);
    expect(cf1.type_oid == Type.INT4.oid() and cf1.raw == null).toBe(true);
    buf.clear();

    // SqlValue dispatch
    * = try (SqlValue { Int8: 123456789 }).toSql(Type.INT8, &buf);
    const sv = try SqlValue.fromSql(Type.INT8, buf.asSlice());
    switch (sv) {
        .Int8 => |v| expect(v == 123456789).toBe(true),
        else => expect(false).toBe(true),
    }
});
