// Tests for mac-address (crates.io/mac_address@1.2.2)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    MacAddress,
    MacAddressError,
    MacAddressIterator,
    MacFormat,
    MacParseError,
    getMacAddress,
    macAddressByName,
    nameByMacAddress,
    parseSysfsAddressContent,
} from "mac-address";

test("mac-address: parse colon, hyphen, raw, and flexible dot formats", () => {
    const m1 = try MacAddress.parse("00:11:22:33:44:55");
    expect(m1.bytes[0] == 0x00);
    expect(m1.bytes[1] == 0x11);
    expect(m1.bytes[5] == 0x55);

    const m2 = try MacAddress.parse("aa-bb-cc-dd-ee-ff");
    expect(m2.bytes[0] == 0xAA);
    expect(m2.bytes[5] == 0xFF);

    const m3 = try MacAddress.parse("001122334455");
    expect(m1.eql(m3));

    const m4 = try MacAddress.parseFlexible("0011.2233.4455");
    expect(m1.eql(m4));

    const bad_len = MacAddress.parse("00:11:22");
    expect(std.meta.isError(bad_len));

    const bad_hex = MacAddress.parse("00:11:22:33:44:GG");
    expect(std.meta.isError(bad_hex));
});

test("mac-address: formatting in all styles", () => {
    const alloc = std.testing.allocator;
    const mac = MacAddress.init([ 0x0A, 0x1B, 0x2C, 0x3D, 0x4E, 0x5F ]);

    let buf: [17]u8 = undefined;
    expect(std.mem.eql(u8, mac.formatBuf(&buf), "0A:1B:2C:3D:4E:5F"));
    expect(std.mem.eql(u8, mac.formatWithBuf(.colon_lower, &buf), "0a:1b:2c:3d:4e:5f"));
    expect(std.mem.eql(u8, mac.formatWithBuf(.hyphen_upper, &buf), "0A-1B-2C-3D-4E-5F"));
    expect(std.mem.eql(u8, mac.formatWithBuf(.dot_lower, &buf), "0a1b.2c3d.4e5f"));
    expect(std.mem.eql(u8, mac.formatWithBuf(.raw_upper, &buf), "0A1B2C3D4E5F"));

    const s = try mac.toString(alloc);
    defer alloc.free(s);
    expect(std.mem.eql(u8, s, "0A:1B:2C:3D:4E:5F"));
});

test("mac-address: IEEE 802.3 predicates, u64, EUI-64, and IPv6 link-local", () => {
    const zero = MacAddress.nil();
    expect(zero.isNil());
    expect(!zero.isBroadcast());
    expect(zero.isUnicast());

    const bcast = MacAddress.broadcast();
    expect(bcast.isBroadcast());
    expect(bcast.isMulticast());
    expect(bcast.isLocallyAdministered());

    const u = MacAddress.init([ 0x00, 0x1A, 0x2B, 0x3C, 0x4D, 0x5E ]);
    expect(u.isUnicast());
    expect(u.isUniversallyAdministered());
    const num = u.toU64();
    expect(MacAddress.fromU64(num).eql(u));

    const oui = u.oui();
    expect(oui[0] == 0x00 && oui[1] == 0x1A && oui[2] == 0x2B);
    const eui64 = u.toEui64();
    expect(eui64[3] == 0xFF && eui64[4] == 0xFE);

    const ipv6 = u.toIpv6LinkLocal();
    expect(ipv6[0] == 0xFE && ipv6[1] == 0x80 && ipv6[8] == 0x02);
});

test("mac-address: sysfs parsing and OS discovery", () => {
    const alloc = std.testing.allocator;
    const parsed = parseSysfsAddressContent("52:54:00:12:34:56\n");
    expect(parsed != null);
    expect(parsed.?.bytes[0] == 0x52);

    // Query OS interfaces (should succeed without error on Linux)
    const first_opt = getMacAddress(alloc) catch null;
    if (first := first_opt) {
        expect(!first.isNil());
        const ifname_opt = nameByMacAddress(alloc, first) catch null;
        if (ifname := ifname_opt) {
            defer alloc.free(ifname);
            expect(ifname.len > 0);
            const roundtrip = macAddressByName(alloc, ifname) catch null;
            expect(roundtrip != null);
            expect(roundtrip.?.eql(first));
        }
    }

    if (iter_val := MacAddressIterator.init(alloc) catch null) {
        let iter = iter_val;
        defer iter.deinit();
        let count: usize = 0;
        while (_ := iter.next()) {
            count += 1;
        }
        expect(count == iter.len());
    }
});
