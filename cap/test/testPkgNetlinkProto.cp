// Tests for netlink-proto (crates.io/netlink-proto@0.14.1)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    NLM_F_REQUEST,
    NLM_F_ACK,
    NLM_F_ECHO,
    NLM_F_MULTIPART,
    NLMSG_OVERRUN,
    NetlinkMessage,
    RawInnerMessage,
    ErrorMessage,
    DoneMessage,
} from "netlink-packet-core";
import {
    NETLINK_ROUTE,
    NETLINK_AUDIT,
    SocketAddr,
    MemorySocket,
    IoErrorKind,
    SocketIoError,
    NetlinkProtoError,
    ByteBuffer,
    CodecStats,
    NetlinkCodec,
    ExpectResponse,
    Protocol,
    ReplyExpectation,
    ExpectedMessage,
    newConnection,
} from "netlink-proto";

test("netlink-proto: NetlinkProtoError formatting and source", () => {
    const allocator = std.testing.allocator;

    const closed = NetlinkProtoError.connectionClosed();
    expect(closed.isConnectionClosed());
    const s1 = try closed.formatAlloc(allocator);
    defer allocator.free(s1);
    expect(std.mem.eql(u8, s1, "the netlink connection is closed"));

    const sock_err = NetlinkProtoError.fromSocketIo(SocketIoError.init(.broken_pipe, "test"));
    expect(sock_err.isSocketIo());
    expect(sock_err.sourceSocketIo() != null);
    const s2 = try sock_err.formatAlloc(allocator);
    defer allocator.free(s2);
    expect(std.mem.indexOf(u8, s2, "test") != null);

    let nl_err = NetlinkProtoError.fromErrorMessage(ErrorMessage.initAck(""));
    defer nl_err.deinit(allocator);
    expect(nl_err.isNetlinkError());
    const s3 = try nl_err.formatAlloc(allocator);
    defer allocator.free(s3);
    expect(std.mem.indexOf(u8, s3, "ErrorMessage") != null);
});

test("netlink-proto: NetlinkCodec encode & decode multiple datagrams", () => {
    const allocator = std.testing.allocator;
    const Msg = NetlinkMessage(RawInnerMessage);
    const Codec = NetlinkCodec(RawInnerMessage);

    let buf = ByteBuffer.init(allocator);
    defer buf.deinit();
    let stats: CodecStats = .{};

    let m1 = Msg.fromPayload(.{ .inner = try RawInnerMessage.initOwned(allocator, 18, "abcd") });
    defer m1.deinit(allocator);
    m1.header.sequence_number = 7;

    let m2 = Msg.fromPayload(.{ .done = try DoneMessage.init(allocator, 0, "") });
    defer m2.deinit(allocator);
    m2.header.sequence_number = 7;

    try Codec.encode(&m1, &buf, &stats);
    try Codec.encode(&m2, &buf, &stats);
    expect(stats.encoded_messages == 2);

    const d1_opt = try Codec.decode(allocator, &buf, &stats);
    expect(d1_opt != null);
    let d1 = d1_opt.?;
    defer d1.deinit(allocator);
    expect(d1.header.sequence_number == 7);

    const d2_opt = try Codec.decode(allocator, &buf, &stats);
    expect(d2_opt != null);
    let d2 = d2_opt.?;
    defer d2.deinit(allocator);
    expect(d2.header.sequence_number == 7);

    const d3_opt = try Codec.decode(allocator, &buf, &stats);
    expect(d3_opt == null);
    expect(stats.decoded_messages == 2);
});

test("netlink-proto: Protocol state machine flags, explicit expectation, and multipart", () => {
    const allocator = std.testing.allocator;
    const Msg = NetlinkMessage(RawInnerMessage);
    const Proto = Protocol(RawInnerMessage, u32);

    let proto = Proto.init(allocator);
    defer proto.deinit();

    // Send 2 messages with explicit expectation [true, false]
    let msgs = try allocator.alloc(Msg, 2);
    msgs[0] = Msg.fromPayload(.{ .inner = try RawInnerMessage.initOwned(allocator, 18, "req1") });
    msgs[0].header.flags = NLM_F_REQUEST;
    msgs[1] = Msg.fromPayload(.{ .inner = try RawInnerMessage.initOwned(allocator, 18, "req2") });
    msgs[1].header.flags = NLM_F_REQUEST;

    let exp = try allocator.alloc(bool, 2);
    exp[0] = true;
    exp[1] = false;

    try proto.request(.{
        .metadata = 42,
        .messages = msgs,
        .destination = SocketAddr.kernelUnicast(),
        .expect_response = .{ .explicit = exp },
    });

    expect(proto.pendingCount() == 1);
    expect(proto.containsPending(1, 0));
    expect(!proto.containsPending(2, 0));

    // Reply for seq=1 closes pending request
    let resp_msg = Msg.fromPayload(.{ .inner = try RawInnerMessage.initOwned(allocator, 16, "ok") });
    resp_msg.header.sequence_number = 1;
    try proto.handleMessage(resp_msg, SocketAddr.kernelUnicast());
    expect(proto.pendingCount() == 0);
    expect(proto.incomingResponseCount() == 1);

    let popped = proto.popIncomingResponse().?;
    defer popped.message.deinit(allocator);
    expect(popped.done);
    expect(popped.metadata == 42);

    // Unsolicited message for seq=99 goes to incoming_requests
    let unsol = Msg.fromPayload(.{ .inner = try RawInnerMessage.initOwned(allocator, 16, "ev") });
    unsol.header.sequence_number = 99;
    try proto.handleMessage(unsol, SocketAddr.kernelUnicast());
    expect(proto.incomingRequestCount() == 1);
});

test("netlink-proto: Connection end-to-end request/response, unsolicited, and ENOBUFS overrun", () => {
    const allocator = std.testing.allocator;
    const Msg = NetlinkMessage(RawInnerMessage);

    let bundle = try newConnection(RawInnerMessage, allocator, NETLINK_ROUTE);
    defer bundle.connection.deinit();

    // Submit request via ConnectionHandle
    let req = Msg.fromPayload(.{ .inner = try RawInnerMessage.initOwned(allocator, 18, "link") });
    req.header.flags = NLM_F_REQUEST | NLM_F_ACK;
    let stream = try bundle.handle.request(req, SocketAddr.kernelUnicast());
    defer stream.deinit(allocator);

    // Poll once to send outgoing packet
    * = bundle.connection.poll();
    expect(bundle.connection.socketRef().outgoingCount() == 1);
    let sent_pkt = bundle.connection.socketMut().popOutgoing().?;
    defer sent_pkt.deinit(allocator);

    // Verify sent packet has seq=1
    let sent_msg = try Msg.deserialize(allocator, sent_pkt.data);
    defer sent_msg.deinit(allocator);
    expect(sent_msg.header.sequence_number == 1);

    // Inject multipart reply + ACK from kernel
    let part1 = Msg.fromPayload(.{ .inner = try RawInnerMessage.initOwned(allocator, 16, "eth0") });
    defer part1.deinit(allocator);
    part1.header.sequence_number = 1;
    part1.header.flags = NLM_F_MULTIPART;
    const part1_bytes = try part1.toBytes(allocator);
    defer allocator.free(part1_bytes);
    try bundle.connection.socketMut().pushIncoming(part1_bytes, SocketAddr.kernelUnicast());

    let ack = Msg.fromPayload(.{ .err = ErrorMessage.initAck("") });
    defer ack.deinit(allocator);
    ack.header.sequence_number = 1;
    const ack_bytes = try ack.toBytes(allocator);
    defer allocator.free(ack_bytes);
    try bundle.connection.socketMut().pushIncoming(ack_bytes, SocketAddr.kernelUnicast());

    // Inject ENOBUFS overrun -> routed to unsolicited stream
    bundle.connection.socketMut().triggerOverrun();

    * = bundle.connection.poll();

    // Stream received eth0 and is now closed after ACK
    const r1_opt = stream.next();
    expect(r1_opt != null);
    let r1 = r1_opt.?;
    defer r1.deinit(allocator);
    expect(r1.header.sequence_number == 1);
    expect(stream.isClosed());

    // Unsolicited channel received NLMSG_OVERRUN
    const u1_opt = bundle.unsolicited.tryRecv();
    expect(u1_opt != null);
    let u1 = u1_opt.?;
    defer u1.message.deinit(allocator);
    expect(u1.message.header.message_type == NLMSG_OVERRUN);

    // Explicitly verify NETLINK_AUDIT constant & ReplyExpectation
    expect(NETLINK_AUDIT == 9);
    const exp_item = ExpectedMessage(RawInnerMessage){
        .message = Msg.fromPayload(.{ .noop = {} }),
        .expectation = .not_expected,
    };
    expect(!exp_item.expectation.isExpected());
});
