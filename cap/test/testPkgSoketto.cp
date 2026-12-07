// Tests for soketto (crates.io/soketto@0.8.1)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    OpCode,
    Header,
    BaseCodec,
    applyMaskInPlace,
    generateAcceptKey,
    ClientHandshake,
    ServerHandshake,
    Deflate,
    DeflateMode,
    Mode,
    ConnectionBuilder,
    ByteSlice125,
    CloseReason,
    CLOSE_NORMAL,
} from "soketto";

test("soketto: RFC 6455 Section 1.3 accept key via cap:crypto + cap:base64", () => {
    // Official RFC 6455 Section 1.3 test vector
    let client_key: [24]u8 = undefined;
    @memcpy(&client_key, "dGhlIHNhbXBsZSBub25jZQ==");
    const accept = generateAcceptKey(&client_key);
    expect(std.mem.eql(u8, &accept, "s3pPLMBiTxaQ9kYGzzhZRbK+xOo=")).toBe(true);
});

test("soketto: BaseCodec header encode/decode, extended lengths, and masking", () => {
    const codec = BaseCodec.init();

    // Small masked header
    let h1 = Header.new(.Text);
    h1.setLen(12);
    h1.setMask(0x37fa213d);
    let buf: [14]u8 = undefined;
    const n1 = try codec.encodeHeader(h1, &buf);
    expect(n1 == 6).toBe(true);
    const d1 = try codec.decodeHeader(buf[0..n1]);
    expect(d1.bytes_consumed == 6).toBe(true);
    expect(d1.header.eql(h1)).toBe(true);

    // 16-bit extended length (200 bytes)
    let h2 = Header.new(.Binary);
    h2.setLen(200);
    const n2 = try codec.encodeHeader(h2, &buf);
    expect(n2 == 4).toBe(true);
    const d2 = try codec.decodeHeader(buf[0..n2]);
    expect(d2.header.payload_len == 200).toBe(true);

    // 64-bit extended length (70000 bytes)
    let h3 = Header.new(.Binary);
    h3.setLen(70000);
    const n3 = try codec.encodeHeader(h3, &buf);
    expect(n3 == 10).toBe(true);
    const d3 = try codec.decodeHeader(buf[0..n3]);
    expect(d3.header.payload_len == 70000).toBe(true);

    // Masking roundtrip
    let payload: [11]u8 = undefined;
    @memcpy(&payload, "Hello World");
    const key: [4]u8 = [ 0x37, 0xfa, 0x21, 0x3d ];
    applyMaskInPlace(&payload, key);
    expect(!std.mem.eql(u8, &payload, "Hello World")).toBe(true);
    applyMaskInPlace(&payload, key);
    expect(std.mem.eql(u8, &payload, "Hello World")).toBe(true);
});

test("soketto: ClientHandshake <-> ServerHandshake with permessage-deflate", () => {
    const alloc = std.testing.allocator;
    let key: [24]u8 = undefined;
    @memcpy(&key, "dGhlIHNhbXBsZSBub25jZQ==");

    let client = ClientHandshake.withKey("example.com", "/chat", key);
    const protos: [2][]const u8 = [ "chat", "superchat" ];
    client.setProtocols(&protos);
    let c_deflate = Deflate.init(.Client);
    c_deflate.setClientNoContextTakeover(true);
    client.enableDeflate(c_deflate);

    let req_buf: std.ArrayListUnmanaged(u8) = .empty;
    defer req_buf.deinit(alloc);
    try client.buildRequest(&req_buf, alloc);

    let server = ServerHandshake.init();
    server.enableDeflate(Deflate.init(.Server));
    const parsed_req = try server.parseClientRequest(req_buf.items);
    expect(std.mem.eql(u8, parsed_req.path, "/chat")).toBe(true);
    expect(server.deflate.?.isEnabled()).toBe(true);
    expect(server.deflate.?.client_no_context_takeover).toBe(true);

    let resp_buf: std.ArrayListUnmanaged(u8) = .empty;
    defer resp_buf.deinit(alloc);
    try server.buildAcceptResponse(&parsed_req, "chat", &resp_buf, alloc);

    const server_resp = try client.validateResponse(resp_buf.items);
    expect(server_resp.isAccepted()).toBe(true);
    expect(std.mem.eql(u8, server_resp.protocol.?, "chat")).toBe(true);
    expect(client.deflate.?.isEnabled()).toBe(true);
});

test("soketto: Sender -> Receiver text, fragmented binary, ping/pong, and close", () => {
    const alloc = std.testing.allocator;

    const c_builder = ConnectionBuilder.init(.Client);
    let c_pair = c_builder.finish(alloc);
    defer c_pair.sender.deinit();
    defer c_pair.receiver.deinit();

    const s_builder = ConnectionBuilder.init(.Server);
    let s_pair = s_builder.finish(alloc);
    defer s_pair.sender.deinit();
    defer s_pair.receiver.deinit();

    // Client sends text, fragmented binary, ping, and close
    * = try c_pair.sender.sendText("hello soketto!");
    * = try c_pair.sender.sendBinaryFragmented("0123456789abcdef", 5);
    * = try c_pair.sender.sendPing(try ByteSlice125.new("ping!"));
    * = try c_pair.sender.close(try CloseReason.new(CLOSE_NORMAL, "bye"));

    const wire = try c_pair.sender.takePending();
    defer alloc.free(wire);
    let off: usize = 0;

    // 1) Text message
    const ev1 = (try s_pair.receiver.receiveFromSlice(wire, &off)).?;
    expect(ev1.isData()).toBe(true);
    expect(ev1.data.isText()).toBe(true);
    expect(std.mem.eql(u8, ev1.data.asBytes(), "hello soketto!")).toBe(true);

    // 2) Reassembled fragmented binary
    const ev2 = (try s_pair.receiver.receiveFromSlice(wire, &off)).?;
    expect(ev2.isData()).toBe(true);
    expect(ev2.data.isBinary()).toBe(true);
    expect(std.mem.eql(u8, ev2.data.asBytes(), "0123456789abcdef")).toBe(true);

    // 3) Ping auto-buffered + Close event returned
    const ev3 = (try s_pair.receiver.receiveFromSlice(wire, &off)).?;
    expect(ev3.isClosed()).toBe(true);
    expect(std.mem.eql(u8, s_pair.receiver.pending_pongs.items, "ping!")).toBe(true);
    expect(ev3.close_reason.?.code == CLOSE_NORMAL).toBe(true);
    expect(std.mem.eql(u8, ev3.close_reason.?.description, "bye")).toBe(true);
});
