// Tests for pnet-base (crates.io/pnet_base@0.35.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { ETHER_ADDR_LEN, MacAddr, ParseMacAddrErr, parseMacAddrErrDescription } from "pnet-base";

test("pnet-base: MacAddr constructors and classification predicates", () => {
    expect(ETHER_ADDR_LEN).toBe(6);

    const z = MacAddr.zero();
    expect(z.isZero()).toBe(true);
    expect(z.isBroadcast()).toBe(false);
    expect(z.isUnicast()).toBe(true);
    expect(z.isMulticast()).toBe(false);
    expect(z.isUniversal()).toBe(true);
    expect(z.isLocal()).toBe(false);

    const b = MacAddr.broadcast();
    expect(b.isBroadcast()).toBe(true);
    expect(b.isMulticast()).toBe(true);
    expect(b.isLocal()).toBe(true);
    expect(b.isZero()).toBe(false);

    const laa = MacAddr.new(0x02, 0x11, 0x22, 0x33, 0x44, 0x55);
    expect(laa.isLocal()).toBe(true);
    expect(laa.isUniversal()).toBe(false);
    expect(laa.isUnicast()).toBe(true);

    const mcast = MacAddr.new(0x01, 0x00, 0x5e, 0x00, 0x00, 0x01);
    expect(mcast.isMulticast()).toBe(true);
    expect(mcast.isUnicast()).toBe(false);
    expect(mcast.isUniversal()).toBe(true);

    const oct = mcast.octets();
    expect(oct[0]).toBe(0x01);
    expect(oct[2]).toBe(0x5e);
    expect(oct[5]).toBe(0x01);
    expect(mcast.eqlOctets(oct)).toBe(true);
});

test("pnet-base: MacAddr fromStr, formatting, and error cases", () => {
    const parsed = try MacAddr.fromStr("12:34:56:78:90:AB");
    expect(parsed.eql(MacAddr.new(0x12, 0x34, 0x56, 0x78, 0x90, 0xab))).toBe(true);

    let buf: [17]u8 = undefined;
    const formatted = parsed.formatBuf(&buf);
    expect(std.mem.eql(u8, formatted, "12:34:56:78:90:ab")).toBe(true);

    const alloc = std.testing.allocator;
    const s = try parsed.toString(alloc);
    defer alloc.free(s);
    expect(std.mem.eql(u8, s, "12:34:56:78:90:ab")).toBe(true);

    expect(MacAddr.fromStr("00:00:00:00:00:00") catch unreachable).toEqual(MacAddr.zero());
    expect(MacAddr.fromStr("ff:ff:ff:ff:ff:ff") catch unreachable).toEqual(MacAddr.broadcast());

    const too_few = MacAddr.fromStr("12:34:56:78");
    expect(too_few == ParseMacAddrErr.TooFewComponents).toBe(true);

    const too_many = MacAddr.fromStr("00:11:22:33:44:55:66");
    expect(too_many == ParseMacAddrErr.TooManyComponents).toBe(true);

    const invalid = MacAddr.fromStr("00:GG:22:33:44:55");
    expect(invalid == ParseMacAddrErr.InvalidComponent).toBe(true);

    const empty_seg = MacAddr.fromStr("12:34:56:78:");
    expect(empty_seg == ParseMacAddrErr.InvalidComponent).toBe(true);

    expect(parseMacAddrErrDescription(ParseMacAddrErr.InvalidComponent).len > 0).toBe(true);
});
