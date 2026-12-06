// Tests for socket.io-parser (npm socket.io-parser@4.2.7 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    protocol,
    PacketType,
    ParserError,
    PayloadValue,
    PayloadEntry,
    Packet,
    Encoder,
    Decoder,
    DecoderOptions,
    DecoderInput,
    isBinary,
    hasBinary,
    isReservedEvent,
    isPacketValid,
    deconstructPacket,
    reconstructPacket,
} from "../../packages/socket.io-parser/src/index.cp";

test("1. socket.io-parser — protocol version, PacketType & non-binary encode/decode roundtrip", () => {
    let alloc = std.testing.allocator;
    expect(protocol).toBe(5);
    expect(isReservedEvent("connect")).toBe(true);
    expect(isReservedEvent("chat")).toBe(false);

    let enc = Encoder.init();
    let ev_args: [2]PayloadValue = .{
        PayloadValue.fromStr("chat"),
        PayloadValue.fromInt(42),
    };
    let pkt = Packet{
        .packet_type = PacketType.EVENT,
        .nsp = "/admin",
        .id = 7,
        .data = PayloadValue{ .array = ev_args[0..] },
    };
    expect(isPacketValid(pkt)).toBe(true);

    let encoded = try enc.encode(alloc, pkt);
    defer encoded.deinit();
    expect(encoded.items.len).toBe(1);
    expect(std.mem.eql(u8, encoded.items[0].str, "2/admin,7[\"chat\",42]")).toBe(true);

    let decoder = Decoder.init(alloc, DecoderOptions{});
    defer decoder.deinit();
    try decoder.addString(encoded.items[0].str);
    expect(decoder.last_decoded != null).toBe(true);
    let out = decoder.last_decoded.?;
    expect(out.packet_type == PacketType.EVENT).toBe(true);
    expect(std.mem.eql(u8, out.nsp, "/admin")).toBe(true);
    expect(out.id ?? 0).toBe(7);
});

test("2. socket.io-parser — binary event deconstruct, encode & multi-frame decode reconstruction", () => {
    let alloc = std.testing.allocator;
    let enc = Encoder.init();

    let raw_bytes: []const u8 = "hello-binary";
    let ev_args: [2]PayloadValue = .{
        PayloadValue.fromStr("upload"),
        PayloadValue.fromBinary(raw_bytes),
    };
    let pkt = Packet{
        .packet_type = PacketType.EVENT,
        .nsp = "/",
        .data = PayloadValue{ .array = ev_args[0..] },
    };
    expect(isBinary(ev_args[1])).toBe(true);
    expect(hasBinary(pkt.data.?)).toBe(true);

    let encoded = try enc.encode(alloc, pkt);
    defer encoded.deinit();
    expect(encoded.items.len).toBe(2);
    expect(std.mem.eql(
        u8,
        encoded.items[0].str,
        "51-[\"upload\",{\"_placeholder\":true,\"num\":0}]",
    )).toBe(true);
    expect(std.mem.eql(u8, encoded.items[1].binary, raw_bytes)).toBe(true);

    let decoder = Decoder.init(alloc, DecoderOptions{});
    defer decoder.deinit();
    try decoder.add(DecoderInput{ .str = encoded.items[0].str });
    expect(decoder.last_decoded == null).toBe(true);
    try decoder.add(DecoderInput{ .binary = encoded.items[1].binary });
    expect(decoder.last_decoded != null).toBe(true);

    let reconstructed = decoder.last_decoded.?;
    expect(reconstructed.packet_type == PacketType.EVENT).toBe(true);
    expect(std.mem.eql(u8, reconstructed.data.?.array[1].binary, raw_bytes)).toBe(true);
});

test("3. socket.io-parser — validation & error guards (reserved events, maxAttachments, illegal packets)", () => {
    let alloc = std.testing.allocator;
    let decoder = Decoder.init(alloc, DecoderOptions{ .maxAttachments = 2 });
    defer decoder.deinit();

    // Reserved event name must be rejected as InvalidPayload
    let res1 = decoder.decodeString("2[\"connect\"]");
    expect(res1 == ParserError.InvalidPayload).toBe(true);

    // Exceeding maxAttachments must be rejected as TooManyAttachments
    let res2 = decoder.decodeString("53-[\"ev\",{\"_placeholder\":true,\"num\":0}]");
    expect(res2 == ParserError.TooManyAttachments).toBe(true);

    // Binary frame when not reconstructing must fail
    let res3 = decoder.addBinary("abc");
    expect(res3 == ParserError.BinaryWithoutReconstruction).toBe(true);

    // Unknown packet type
    let res4 = decoder.decodeString("9[]");
    expect(res4 == ParserError.UnknownPacketType).toBe(true);
});
