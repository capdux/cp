// Tests for engine.io-parser (npm engine.io-parser@5.2.3 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    protocol,
    SEPARATOR,
    PacketType,
    BinaryType,
    Packet,
    ERROR_PACKET,
    EncodedInput,
    encodePacket,
    encodePacketToBinary,
    decodePacket,
    decodeTextPacket,
    encodePayload,
    decodePayload,
    freePackets,
    createPacketEncoderStream,
    createPacketDecoderStream,
} from "../../packages/engine.io-parser/src/index.cp";

test("1. engine.io-parser — protocol constants and PacketType mapping", () => {
    expect(protocol).toBe(4);
    expect(SEPARATOR).toBe(30);
    expect(PacketType.open.toCode() ?? 0).toBe('0');
    expect(PacketType.close.toCode() ?? 0).toBe('1');
    expect(PacketType.ping.toCode() ?? 0).toBe('2');
    expect(PacketType.pong.toCode() ?? 0).toBe('3');
    expect(PacketType.message.toCode() ?? 0).toBe('4');
    expect(PacketType.upgrade.toCode() ?? 0).toBe('5');
    expect(PacketType.noop.toCode() ?? 0).toBe('6');
    expect(PacketType.fromCode('4') ?? .open).toBe(PacketType.message);
    expect(PacketType.fromCode('9') == null).toBe(true);
    expect(std.mem.eql(u8, PacketType.message.toName(), "message")).toBe(true);
    expect(ERROR_PACKET.isError()).toBe(true);
});

test("2. engine.io-parser — encodePacket & decodePacket text roundtrip", () => {
    const allocator = std.testing.allocator;

    const pkt = Packet.initText(.message, "hello world");
    let enc = try encodePacket(allocator, pkt, true);
    defer enc.deinit(allocator);

    const encText = switch (enc) {
        .text => |t| t,
        .binary => "",
    };
    expect(std.mem.eql(u8, encText, "4hello world")).toBe(true);

    let decodedPkt = try decodePacket(allocator, EncodedInput{ .text = encText }, .nodebuffer);
    defer decodedPkt.deinit(allocator);
    expect(decodedPkt.packetType).toBe(PacketType.message);
    expect(std.mem.eql(u8, decodedPkt.textData() ?? "", "hello world")).toBe(true);

    let pingDec = try decodeTextPacket(allocator, "2", .nodebuffer);
    defer pingDec.deinit(allocator);
    expect(pingDec.packetType).toBe(PacketType.ping);
    expect(pingDec.textData() == null).toBe(true);

    const badDec = try decodeTextPacket(allocator, "9invalid", .nodebuffer);
    expect(badDec.isError()).toBe(true);
});

test("3. engine.io-parser — encodePacket & decodePacket binary and base64 fallback", () => {
    const allocator = std.testing.allocator;
    const raw: [5]u8 = [0x01, 0x02, 0x03, 0xfe, 0xff];
    const pkt = Packet.initBinary(.message, &raw);

    // supportsBinary = true -> raw binary
    let encBin = try encodePacket(allocator, pkt, true);
    defer encBin.deinit(allocator);
    const binBytes = switch (encBin) {
        .binary => |b| b,
        .text => "",
    };
    expect(std.mem.eql(u8, binBytes, &raw)).toBe(true);

    // supportsBinary = false -> 'b' + base64
    let encB64 = try encodePacket(allocator, pkt, false);
    defer encB64.deinit(allocator);
    const b64Text = switch (encB64) {
        .text => |t| t,
        .binary => "",
    };
    expect(b64Text[0]).toBe('b');

    let decodedBin = try decodeTextPacket(allocator, b64Text, .nodebuffer);
    defer decodedBin.deinit(allocator);
    expect(decodedBin.packetType).toBe(PacketType.message);
    expect(std.mem.eql(u8, decodedBin.binaryData() ?? "", &raw)).toBe(true);
});

test("4. engine.io-parser — encodePayload & decodePayload multi-packet", () => {
    const allocator = std.testing.allocator;
    const binData: [4]u8 = [0xde, 0xad, 0xbe, 0xef];
    const pkts: [3]Packet = [
        Packet.initText(.message, "test"),
        Packet.initEmpty(.ping),
        Packet.initBinary(.message, &binData),
    ];

    const payload = try encodePayload(allocator, &pkts);
    defer allocator.free(payload);

    const decoded = try decodePayload(allocator, payload, .nodebuffer);
    defer freePackets(allocator, decoded);

    expect(decoded.len).toBe(3);
    expect(decoded[0].packetType).toBe(PacketType.message);
    expect(std.mem.eql(u8, decoded[0].textData() ?? "", "test")).toBe(true);
    expect(decoded[1].packetType).toBe(PacketType.ping);
    expect(decoded[2].packetType).toBe(PacketType.message);
    expect(std.mem.eql(u8, decoded[2].binaryData() ?? "", &binData)).toBe(true);
});

test("5. engine.io-parser — PacketEncoderStream & PacketDecoderStream framing & chunking", () => {
    const allocator = std.testing.allocator;
    const encStream = createPacketEncoderStream();
    let decStream = createPacketDecoderStream(allocator, 1024 * 1024, .nodebuffer);
    defer decStream.deinit();

    const textPkt = Packet.initText(.message, "streamed-hello");
    const frame1 = try encStream.transform(allocator, textPkt);
    defer allocator.free(frame1);

    const rawBytes: [4]u8 = [10, 20, 30, 40];
    const binPkt = Packet.initBinary(.message, &rawBytes);
    const frame2 = try encStream.transform(allocator, binPkt);
    defer allocator.free(frame2);

    // Feed frame1 byte-by-byte to verify incremental chunk buffering
    let decodedCount: usize = 0;
    let i: usize = 0;
    while (i < frame1.len) {
        const res = try decStream.push(frame1[i .. i + 1]);
        defer freePackets(allocator, res);
        decodedCount += res.len;
        if (res.len == 1) {
            expect(res[0].packetType).toBe(PacketType.message);
            expect(std.mem.eql(u8, res[0].textData() ?? "", "streamed-hello")).toBe(true);
        }
        i += 1;
    }
    expect(decodedCount).toBe(1);

    // Feed frame2 in one shot
    const res2 = try decStream.push(frame2);
    defer freePackets(allocator, res2);
    expect(res2.len).toBe(1);
    expect(res2[0].packetType).toBe(PacketType.message);
    expect(std.mem.eql(u8, res2[0].binaryData() ?? "", &rawBytes)).toBe(true);
});

test("6. engine.io-parser — encodePacketToBinary & maxPayload error enforcement", () => {
    const allocator = std.testing.allocator;
    const binText = try encodePacketToBinary(allocator, Packet.initText(.ping, "probe"));
    defer allocator.free(binText);
    expect(std.mem.eql(u8, binText, "2probe")).toBe(true);

    let decStream = createPacketDecoderStream(allocator, 4, .nodebuffer);
    defer decStream.deinit();
    const encStream = createPacketEncoderStream();
    const bigFrame = try encStream.transform(allocator, Packet.initText(.message, "too-long-payload"));
    defer allocator.free(bigFrame);

    const res = try decStream.push(bigFrame);
    defer freePackets(allocator, res);
    expect(res.len).toBe(1);
    expect(res[0].isError()).toBe(true);
});
