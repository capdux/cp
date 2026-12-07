// Tests for maxminddb (crates.io/maxminddb@0.33.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    MaxMindDbError,
    Ipv4Addr,
    Ipv6Addr,
    IpAddr,
    IpNet,
    Value,
    MapEntry,
    PathSegment,
    Reader,
    WithinOptions,
    MmdbBuilder,
    City,
    Asn,
    GeoIpLookup,
    JsonFormatOptions,
    formatValueJson,
    formatMetadataJson,
    collectTreeStats,
} from "maxminddb";

test("maxminddb: IPv4/IPv6 GeoIP2 City round-trip, 24/28/32-bit trees, decodePath, and verify", () => {
    const alloc = std.testing.allocator;

    const record_sizes: [3]u16 = [24, 28, 32];
    for (r_idx of 0..3) {
        const rec_size = record_sizes[r_idx];
        let builder = try MmdbBuilder.init(alloc, 6, rec_size, "GeoIP2-City-Test");
        defer builder.deinit();
        builder.setBuildEpoch(1712345678);

        // Build a nested GeoIP2 City Value for 8.8.8.0/24
        let city_names: [2]MapEntry = [
            MapEntry { key: "en", value: Value { .utf8_string = "Mountain View" } },
            MapEntry { key: "zh-CN", value: Value { .utf8_string = "山景城" } },
        ];
        let city_fields: [2]MapEntry = [
            MapEntry { key: "geoname_id", value: Value { .uint32 = 5375480 } },
            MapEntry { key: "names", value: Value { .map = &city_names } },
        ];
        let country_fields: [3]MapEntry = [
            MapEntry { key: "iso_code", value: Value { .utf8_string = "US" } },
            MapEntry { key: "is_in_european_union", value: Value { .boolean = false } },
            MapEntry { key: "geoname_id", value: Value { .uint32 = 6252001 } },
        ];
        let loc_fields: [3]MapEntry = [
            MapEntry { key: "latitude", value: Value { .double = 37.386 } },
            MapEntry { key: "longitude", value: Value { .double = -122.0838 } },
            MapEntry { key: "time_zone", value: Value { .utf8_string = "America/Los_Angeles" } },
        ];
        let sub0_fields: [1]MapEntry = [
            MapEntry { key: "iso_code", value: Value { .utf8_string = "CA" } },
        ];
        let subs_arr: [1]Value = [
            Value { .map = &sub0_fields },
        ];
        let root_fields: [4]MapEntry = [
            MapEntry { key: "city", value: Value { .map = &city_fields } },
            MapEntry { key: "country", value: Value { .map = &country_fields } },
            MapEntry { key: "location", value: Value { .map = &loc_fields } },
            MapEntry { key: "subdivisions", value: Value { .array = &subs_arr } },
        ];
        const v4_val = Value { .map = &root_fields };
        try builder.insert(try IpNet.parse("8.8.8.0/24"), &v4_val);

        // Also insert an IPv6 ASN-like record for 2001:4860::/32
        let v6_fields: [2]MapEntry = [
            MapEntry { key: "autonomous_system_number", value: Value { .uint32 = 15169 } },
            MapEntry { key: "autonomous_system_organization", value: Value { .utf8_string = "GOOGLE" } },
        ];
        const v6_val = Value { .map = &v6_fields };
        try builder.insert(try IpNet.parse("2001:4860::/32"), &v6_val);

        const mmdb_bytes = try builder.build(alloc);
        defer alloc.free(mmdb_bytes);

        let reader = try Reader.fromBuffer(alloc, mmdb_bytes);
        defer reader.deinit();

        expect(reader.metadata.binary_format_major_version).toBe(2);
        expect(reader.metadata.record_size).toBe(rec_size);
        expect(reader.metadata.ip_version).toBe(6);
        expect(reader.metadata.build_epoch).toBe(1712345678);
        expect(std.mem.eql(u8, reader.metadata.database_type, "GeoIP2-City-Test")).toBe(true);

        // Full database verification must pass
        try reader.verify(alloc);

        // Lookup IPv4 inside 8.8.8.0/24
        const res4 = try reader.lookupStr("8.8.8.8");
        expect(res4.hasData()).toBe(true);
        expect(res4.prefix_len).toBe(24);
        const net4 = try res4.network();
        expect(net4.eql(try IpNet.parse("8.8.8.0/24"))).toBe(true);

        let decoded4 = (try res4.decode(alloc)).?;
        defer decoded4.deinit(alloc);

        let city = try City.fromValue(alloc, &decoded4);
        defer city.deinit(alloc);
        expect(std.mem.eql(u8, city.city.?.names.english.?, "Mountain View")).toBe(true);
        expect(std.mem.eql(u8, city.country.?.iso_code.?, "US")).toBe(true);
        expect(city.country.?.is_in_european_union.?).toBe(false);
        expect(city.subdivisions.len).toBe(1);
        expect(std.mem.eql(u8, city.subdivisions[0].iso_code.?, "CA")).toBe(true);

        // Targeted path decode (without decoding sibling fields)
        const path: [3]PathSegment = [
            PathSegment { .key = "city" },
            PathSegment { .key = "names" },
            PathSegment { .key = "en" },
        ];
        let targeted = (try res4.decodePath(alloc, &path)).?;
        defer targeted.deinit(alloc);
        expect(std.mem.eql(u8, targeted.asStr().?, "Mountain View")).toBe(true);

        // Lookup IPv6 inside 2001:4860::/32
        const res6 = try reader.lookupStr("2001:4860:4860::8888");
        expect(res6.hasData()).toBe(true);
        expect(res6.prefix_len).toBe(32);
        let decoded6 = (try res6.decode(alloc)).?;
        defer decoded6.deinit(alloc);
        const asn = Asn.fromValue(&decoded6);
        expect(asn.autonomous_system_number.?).toBe(15169);
        expect(std.mem.eql(u8, asn.autonomous_system_organization.?, "GOOGLE")).toBe(true);

        // Unmapped IP returns no data
        const miss = try reader.lookupStr("1.1.1.1");
        expect(miss.hasData()).toBe(false);
    }
});

test("maxminddb: within() CIDR iterator and all scalar data types", () => {
    const alloc = std.testing.allocator;

    let builder = try MmdbBuilder.init(alloc, 4, 24, "Scalar-Test");
    defer builder.deinit();

    let scalar_fields: [7]MapEntry = [
        MapEntry { key: "u16", value: Value { .uint16 = 65000 } },
        MapEntry { key: "i32", value: Value { .int32 = -42 } },
        MapEntry { key: "u64", value: Value { .uint64 = 9876543210123 } },
        MapEntry { key: "u128", value: Value { .uint128 = 1234567890123456789012345 } },
        MapEntry { key: "f32", value: Value { .float = 3.5 } },
        MapEntry { key: "bytes", value: Value { .bytes = "\xde\xad\xbe\xef" } },
        MapEntry { key: "flag", value: Value { .boolean = true } },
    ];
    const v1 = Value { .map = &scalar_fields };
    try builder.insert(try IpNet.parse("10.0.0.0/24"), &v1);
    try builder.insert(try IpNet.parse("10.0.1.0/24"), &v1);

    const buf = try builder.build(alloc);
    defer alloc.free(buf);

    let reader = try Reader.fromBuffer(alloc, buf);
    defer reader.deinit();
    try reader.verify(alloc);

    // IPv6 lookup on IPv4-only DB returns InvalidInput
    const bad_v6 = reader.lookupStr("2001:db8::1");
    expect(bad_v6 == MaxMindDbError.InvalidInput).toBe(true);

    // Walk 10.0.0.0/23 -> should yield 10.0.0.0/24 and 10.0.1.0/24 in order
    let it = try reader.within(alloc, try IpNet.parse("10.0.0.0/23"), WithinOptions.default());
    defer it.deinit();

    const item1 = (try it.next()).?;
    expect(item1.network.eql(try IpNet.parse("10.0.0.0/24"))).toBe(true);
    let val1 = (try item1.decode(alloc)).?;
    defer val1.deinit(alloc);
    expect(val1.getKey("u16").?.asU16().?).toBe(65000);
    expect(val1.getKey("i32").?.asI32().?).toBe(-42);
    expect(val1.getKey("u64").?.asU64().?).toBe(9876543210123);
    expect(val1.getKey("u128").?.asU128().?).toBe(1234567890123456789012345);
    expect(val1.getKey("flag").?.asBool().?).toBe(true);
    expect(std.mem.eql(u8, val1.getKey("bytes").?.asBytes().?, "\xde\xad\xbe\xef")).toBe(true);

    const item2 = (try it.next()).?;
    expect(item2.network.eql(try IpNet.parse("10.0.1.0/24"))).toBe(true);
    expect((try it.next()) == null).toBe(true);

    // JSON formatting & TreeStats inspection
    const json_str = try formatValueJson(alloc, &val1, JsonFormatOptions.compact());
    defer alloc.free(json_str);
    expect(std.mem.indexOf(u8, json_str, "\"u16\":65000") != null).toBe(true);
    expect(std.mem.indexOf(u8, json_str, "\"bytes\":\"deadbeef\"") != null).toBe(true);

    const meta_json = try formatMetadataJson(alloc, &reader.metadata);
    defer alloc.free(meta_json);
    expect(std.mem.indexOf(u8, meta_json, "\"database_type\":\"Scalar-Test\"") != null).toBe(true);

    const stats = try collectTreeStats(alloc, &reader);
    expect(stats.data_leaf_count).toBe(2);
    expect(stats.unique_data_offsets).toBe(2);
    expect(stats.ip_version).toBe(4);
});
