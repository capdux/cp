// Tests for postgres-protocol (crates.io/postgres-protocol@0.6.13)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    ByteBuf,
    escapeLiteral,
    escapeIdentifier,
    md5Hash,
    passwordMd5,
    passwordScramSha256Salt,
    ChannelBinding,
    ScramSha256,
    StartupParam,
    BindParam,
    startupMessage,
    query,
    parse,
    bind,
    execute,
    sync,
    terminate,
    parseMessage,
    boolToSql,
    boolFromSql,
    int4ToSql,
    int4FromSql,
    int8ToSql,
    int8FromSql,
    float8ToSql,
    float8FromSql,
    textToSql,
    textFromSql,
    uuidToSql,
    uuidFromSql,
    HstoreEntry,
    hstoreToSql,
    hstoreFromSql,
    varbitToSql,
    varbitFromSql,
    ArrayDimension,
    arrayToSql,
    arrayFromSql,
    RangeBound,
    rangeToSql,
    rangeFromSql,
    Point,
    pointToSql,
    pointFromSql,
    boxToSql,
    boxFromSql,
    pathToSql,
    pathFromSql,
    IpAddr,
    inetToSql,
    inetFromSql,
    ltreeToSql,
    ltreeFromSql,
} from "postgres-protocol";

test("postgres-protocol: SQL escapeLiteral and escapeIdentifier", () => {
    const alloc = std.testing.allocator;

    const l1 = try escapeLiteral(alloc, "hello");
    defer alloc.free(l1);
    expect(std.mem.eql(u8, l1, "'hello'")).toBe(true);

    const l2 = try escapeLiteral(alloc, "it's");
    defer alloc.free(l2);
    expect(std.mem.eql(u8, l2, "'it''s'")).toBe(true);

    const l3 = try escapeLiteral(alloc, "a\\b'c");
    defer alloc.free(l3);
    expect(std.mem.eql(u8, l3, " E'a\\\\b''c'")).toBe(true);

    const id1 = try escapeIdentifier(alloc, "my\"col");
    defer alloc.free(id1);
    expect(std.mem.eql(u8, id1, "\"my\"\"col\"")).toBe(true);
});

test("postgres-protocol: MD5 auth, password encryption, and RFC 7677 SCRAM-SHA-256 handshake", () => {
    const alloc = std.testing.allocator;

    const salt4: [4]u8 = [0x01, 0x02, 0x03, 0x04];
    const h = try md5Hash(alloc, "password", "postgres", salt4);
    defer alloc.free(h);
    expect(h.len == 35 and std.mem.startsWith(u8, h, "md5")).toBe(true);

    const pm = try passwordMd5(alloc, "secret", "alice");
    defer alloc.free(pm);
    expect(pm.len == 35 and std.mem.startsWith(u8, pm, "md5")).toBe(true);

    const salt16: [16]u8 = [1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16];
    const scram_pwd = try passwordScramSha256Salt(alloc, "pencil", salt16);
    defer alloc.free(scram_pwd);
    expect(std.mem.startsWith(u8, scram_pwd, "SCRAM-SHA-256$4096:")).toBe(true);

    // RFC 7677 Section 3 official test vector
    let scram = try ScramSha256.newWithNonce(
        alloc,
        "pencil",
        ChannelBinding.unsupported(),
        "rOprNGfwEbeRWgbNEkqO",
    );
    defer scram.deinit();
    expect(std.mem.eql(u8, scram.message(), "n,,n=,r=rOprNGfwEbeRWgbNEkqO")).toBe(true);

    const server_first = "r=rOprNGfwEbeRWgbNEkqO%hvYDpWUa2RaTCAfuxFIlj)hNlF$k0,s=W22ZaJ0SNY7soEsUEjb6gQ==,i=4096";
    try scram.update(server_first);
    expect(std.mem.startsWith(u8, scram.message(), "c=biws,r=rOprNGfwEbeRWgbNEkqO%hvYDpWUa2RaTCAfuxFIlj)hNlF$k0,p=")).toBe(true);
    // PostgreSQL SCRAM-SHA-256 (empty username n=) verified against RFC 7677 Section 3 salt/nonce/password
    expect(std.mem.eql(
        u8,
        scram.message(),
        "c=biws,r=rOprNGfwEbeRWgbNEkqO%hvYDpWUa2RaTCAfuxFIlj)hNlF$k0,p=qvT2SWdEH5Q06albL+hjSYuUhCG7VndFyzIb7CK4n9k=",
    )).toBe(true);

    try scram.finish("v=3HO6Qt1M4MKJrmlKaoOqLAI0/0TV0HZe7J9H3MBtSOg=");
});

test("postgres-protocol: frontend & backend wire message framing", () => {
    const alloc = std.testing.allocator;
    let buf = ByteBuf.new(alloc);
    defer buf.deinit();

    const params: [2]StartupParam = [
        StartupParam { key: "user", value: "postgres" },
        StartupParam { key: "database", value: "mydb" },
    ];
    try startupMessage(&params, &buf);
    expect(buf.len() > 8).toBe(true);

    buf.clear();
    try query("SELECT 1", &buf);
    expect(buf.asSlice()[0] == 'Q').toBe(true);

    buf.clear();
    const bind_fmts: [1]i16 = [1];
    const bind_vals: [2]BindParam = [BindParam.some("abc"), BindParam.nullVal()];
    try bind("p1", "s1", &bind_fmts, &bind_vals, &bind_fmts, &buf);
    expect(buf.asSlice()[0] == 'B').toBe(true);
    try execute("p1", 0, &buf);
    try sync(&buf);
    try terminate(&buf);

    // Construct backend messages: ReadyForQuery ('Z') + DataRow ('D') + RowDescription ('T')
    let wire = ByteBuf.new(alloc);
    defer wire.deinit();
    // ReadyForQuery('I')
    try wire.putU8('Z');
    try wire.putI32(5);
    try wire.putU8('I');
    // DataRow with 2 columns: "hi" and NULL
    try wire.putU8('D');
    const dr_base = try wire.beginLengthPrefixed();
    try wire.putU16(2);
    try wire.putI32(2);
    try wire.putSlice("hi");
    try wire.putI32(-1);
    try wire.finishMessageLength(dr_base);

    const p1 = (try parseMessage(wire.asSlice())).?;
    switch (p1.message) {
        .ReadyForQuery => |rfq| expect(rfq.status() == 'I').toBe(true),
        else => expect(false).toBe(true),
    }

    const p2 = (try parseMessage(wire.asSlice()[p1.consumed..])).?;
    switch (p2.message) {
        .DataRow => |dr| {
            let ranges = dr.ranges();
            const r0 = (try ranges.next()).?.?;
            expect(std.mem.eql(u8, dr.buffer()[r0.start..r0.end], "hi")).toBe(true);
            const r1 = (try ranges.next()).?;
            expect(r1 == null).toBe(true);
            expect((try ranges.next()) == null).toBe(true);
        },
        else => expect(false).toBe(true),
    }
});

test("postgres-protocol: binary SQL type codecs roundtrip", () => {
    const alloc = std.testing.allocator;
    let buf = ByteBuf.new(alloc);
    defer buf.deinit();

    // Scalars
    try boolToSql(true, &buf);
    expect(try boolFromSql(buf.asSlice())).toBe(true);
    buf.clear();

    try int4ToSql(-42, &buf);
    expect((try int4FromSql(buf.asSlice())) == -42).toBe(true);
    buf.clear();

    try int8ToSql(9000000000, &buf);
    expect((try int8FromSql(buf.asSlice())) == 9000000000).toBe(true);
    buf.clear();

    try float8ToSql(3.14159, &buf);
    expect((try float8FromSql(buf.asSlice())) == 3.14159).toBe(true);
    buf.clear();

    try textToSql("hello pg", &buf);
    expect(std.mem.eql(u8, try textFromSql(buf.asSlice()), "hello pg")).toBe(true);
    buf.clear();

    const u: [16]u8 = [1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16];
    try uuidToSql(u, &buf);
    const u_dec = try uuidFromSql(buf.asSlice());
    expect(std.mem.eql(u8, &u_dec, &u)).toBe(true);
    buf.clear();

    // Hstore
    const hs: [2]HstoreEntry = [
        HstoreEntry { key: "k1", value: "v1" },
        HstoreEntry { key: "k2", value: null },
    ];
    try hstoreToSql(&hs, &buf);
    let hit = try hstoreFromSql(buf.asSlice());
    const h0 = (try hit.next()).?;
    expect(std.mem.eql(u8, h0.key, "k1") and std.mem.eql(u8, h0.value.?, "v1")).toBe(true);
    const h1 = (try hit.next()).?;
    expect(std.mem.eql(u8, h1.key, "k2") and h1.value == null).toBe(true);
    expect((try hit.next()) == null).toBe(true);
    buf.clear();

    // Varbit
    const vb_bytes: [2]u8 = [0b10101010, 0b11000000];
    try varbitToSql(10, &vb_bytes, &buf);
    const vb = try varbitFromSql(buf.asSlice());
    expect(vb.len() == 10 and vb.bytes().len == 2).toBe(true);
    buf.clear();

    // Array
    const dims: [1]ArrayDimension = [ArrayDimension { len: 2, lower_bound: 1 }];
    const elems: [2]([]const u8)? = ["foo", null];
    try arrayToSql(25, &dims, &elems, &buf);
    const arr = try arrayFromSql(buf.asSlice());
    expect(arr.elementType() == 25 and arr.hasNulls()).toBe(true);
    let av = arr.values();
    expect(std.mem.eql(u8, (try av.next()).?.?, "foo")).toBe(true);
    expect((try av.next()).? == null).toBe(true);
    buf.clear();

    // Range
    try rangeToSql(RangeBound { Inclusive: "a" }, RangeBound { Exclusive: "z" }, &buf);
    const rng = try rangeFromSql(buf.asSlice());
    switch (rng) {
        .Nonempty => |ne| {
            switch (ne.lower) {
                .Inclusive => |lb| expect(std.mem.eql(u8, lb, "a")).toBe(true),
                else => expect(false).toBe(true),
            }
        },
        else => expect(false).toBe(true),
    }
    buf.clear();

    // Point, Box, Path, Inet, Ltree
    try pointToSql(1.5, -2.5, &buf);
    const pt = try pointFromSql(buf.asSlice());
    expect(pt.x() == 1.5 and pt.y() == -2.5).toBe(true);
    buf.clear();

    try boxToSql(10.0, 20.0, 1.0, 2.0, &buf);
    const bx = try boxFromSql(buf.asSlice());
    expect(bx.upperRight().x() == 10.0 and bx.lowerLeft().y() == 2.0).toBe(true);
    buf.clear();

    const pts: [2]Point = [Point { x_val: 0.0, y_val: 0.0 }, Point { x_val: 3.0, y_val: 4.0 }];
    try pathToSql(true, &pts, &buf);
    const pth = try pathFromSql(buf.asSlice());
    expect(pth.closed()).toBe(true);
    let pit = pth.points();
    expect((try pit.next()).?.x() == 0.0).toBe(true);
    expect((try pit.next()).?.y() == 4.0).toBe(true);
    buf.clear();

    const ipv4: [4]u8 = [192, 168, 1, 1];
    try inetToSql(IpAddr { V4: ipv4 }, 24, &buf);
    const net = try inetFromSql(buf.asSlice());
    expect(net.netmask() == 24).toBe(true);
    buf.clear();

    try ltreeToSql("Top.Science.Astronomy", &buf);
    expect(std.mem.eql(u8, try ltreeFromSql(buf.asSlice()), "Top.Science.Astronomy")).toBe(true);
});
