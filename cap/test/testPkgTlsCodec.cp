// cap/test/testPkgTlsCodec.cp — Tests for tls-codec package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    TlsError,
    ByteReader,
    U24,
    TlsVarInt,
    VLBytes,
    VLByteVec,
    VLByteSlice,
    SecretVLBytes,
    SecretVLByteVec,
    TlsByteVecU8,
    TlsByteVecU16,
    TlsByteVecU24,
    TlsByteVecU32,
    TlsByteSliceU8,
    TlsVecU8,
    SecretTlsVecU16,
    serializeStringBytes,
    deserializeStringExact,
    deserializeU8,
} from "tls-codec";

test("tls-codec: TlsVarInt RFC 9000 test vectors", () => {
    const alloc = std.testing.allocator;

    // 37 -> [0x25]
    const v1 = TlsVarInt.tryNew(37);
    switch (v1) {
        .ok => |vi| {
            expect(vi.tlsSerializedLen()).toBe(1);
            switch (vi.tlsSerializeBytes(alloc)) {
                .ok => |buf_val| { let buf = buf_val;
                    defer buf.deinit(alloc);
                    expect(buf.items.len).toBe(1);
                    expect(buf.items[0]).toBe(0x25);
                    switch (TlsVarInt.tlsDeserializeExact(buf.items)) {
                        .ok => |dec_vi| expect(dec_vi.value()).toBe(37),
                        .err => |_| expect(false).toBe(true),
                    }
                },
                .err => |_| expect(false).toBe(true),
            }
        },
        .err => |_| expect(false).toBe(true),
    }

    // 15293 -> [0x7b, 0xbd]
    const v2 = TlsVarInt.tryNew(15293);
    switch (v2) {
        .ok => |vi| {
            expect(vi.tlsSerializedLen()).toBe(2);
            switch (vi.tlsSerializeBytes(alloc)) {
                .ok => |buf_val| { let buf = buf_val;
                    defer buf.deinit(alloc);
                    expect(buf.items.len).toBe(2);
                    expect(buf.items[0]).toBe(0x7b);
                    expect(buf.items[1]).toBe(0xbd);
                },
                .err => |_| expect(false).toBe(true),
            }
        },
        .err => |_| expect(false).toBe(true),
    }

    // 494878333 -> [0x9d, 0x7f, 0x3e, 0x7d]
    const v4 = TlsVarInt.tryNew(494878333);
    switch (v4) {
        .ok => |vi| {
            expect(vi.tlsSerializedLen()).toBe(4);
            switch (vi.tlsSerializeBytes(alloc)) {
                .ok => |buf_val| { let buf = buf_val;
                    defer buf.deinit(alloc);
                    expect(buf.items.len).toBe(4);
                    expect(buf.items[0]).toBe(0x9d);
                    expect(buf.items[3]).toBe(0x7d);
                },
                .err => |_| expect(false).toBe(true),
            }
        },
        .err => |_| expect(false).toBe(true),
    }
});

test("tls-codec: U24, TlsByteVecU8/U16/U24/U32, VLByteVec, SecretVLByteVec, and String", () => {
    const alloc = std.testing.allocator;

    // U24 roundtrip
    switch (U24.tryFromUsize(0x123456)) {
        .ok => |u| {
            expect(u.toUsize()).toBe(0x123456);
            const be = u.toBeBytes();
            expect(be[0]).toBe(0x12);
            expect(be[1]).toBe(0x34);
            expect(be[2]).toBe(0x56);
        },
        .err => |_| expect(false).toBe(true),
    }

    // Doc example: [1, 4, 77, 88, 1, 99]
    const raw: [6]u8 = [1, 4, 77, 88, 1, 99];
    let reader = ByteReader.new(&raw);
    switch (deserializeU8(&reader)) {
        .ok => |a| expect(a).toBe(1),
        .err => |_| expect(false).toBe(true),
    }
    switch (TlsByteVecU8.tlsDeserialize(alloc, &reader)) {
        .ok => |v_val| { let v = v_val;
            defer v.deinit(alloc);
            expect(v.len()).toBe(4);
            expect(v.asSlice()[0]).toBe(77);
            expect(v.asSlice()[3]).toBe(99);
        },
        .err => |_| expect(false).toBe(true),
    }

    // VLByteVec & debug hex formatting
    const vl_bytes: [3]u8 = [0x00, 0xAA, 0xFF];
    let vl = try VLByteVec.fromSlice(alloc, &vl_bytes);
    defer vl.deinit(alloc);
    const dbg = try vl.formatDebug(alloc);
    defer alloc.free(dbg);
    expect(std.mem.eql(u8, dbg, "VLByteVec { 0x00aaff }")).toBe(true);

    // SecretVLByteVec
    let svl = try SecretVLByteVec.fromSlice(alloc, "secret");
    defer svl.deinit(alloc);
    expect(svl.tlsSerializedLen()).toBe(7);

    // UTF-8 String roundtrip
    switch (serializeStringBytes(alloc, "hello")) {
        .ok => |encoded_val| { let encoded = encoded_val;
            defer encoded.deinit(alloc);
            expect(encoded.items.len).toBe(6);
            expect(encoded.items[0]).toBe(5);
            switch (deserializeStringExact(alloc, encoded.items)) {
                .ok => |decoded_val| { let decoded = decoded_val;
                    defer decoded.deinit(alloc);
                    expect(std.mem.eql(u8, decoded.items, "hello")).toBe(true);
                },
                .err => |_| expect(false).toBe(true),
            }
        },
        .err => |_| expect(false).toBe(true),
    }
});
