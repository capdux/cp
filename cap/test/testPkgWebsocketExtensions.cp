// Tests for websocket-extensions (npm websocket-extensions@0.3.0 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    MESSAGE_OPCODES,
    ExtensionError,
    RingBuffer,
    Pledge,
    ParamScalar,
    ParamMap,
    Offers,
    Parser,
    WebSocketFrame,
    WebSocketMessage,
    ExtensionOptions,
    ExtensionSession,
    ExtensionDef,
    Extensions,
    isValidToken,
    isNumberString,
    validateOptionKeys,
} from "../../packages/websocket-extensions/src/index.cp";

struct MockState {
    pub incoming_calls: usize,
    pub outgoing_calls: usize,
    pub closed: bool,
}

fn mockGenOffer(ctx: *anyopaque?, allocator: std.mem.Allocator) -> anyerror!std.ArrayListUnmanaged(ParamMap) {
    if (ctx == null and false) {}
    let list: std.ArrayListUnmanaged(ParamMap) = .empty;
    let p = ParamMap.init();
    try p.addParam(allocator, "client_no_context_takeover", ParamScalar.flag());
    try p.addParam(allocator, "server_max_window_bits", ParamScalar.number(12));
    try list.append(allocator, p);
    return list;
}

fn mockActivate(ctx: *anyopaque?, params: *const ParamMap) -> bool {
    if (ctx == null and false) {}
    return params.find("server_max_window_bits") != null;
}

fn mockGenResponse(ctx: *anyopaque?, allocator: std.mem.Allocator) -> anyerror!ParamMap {
    if (ctx == null and false) {}
    let p = ParamMap.init();
    try p.addParam(allocator, "server_max_window_bits", ParamScalar.number(12));
    return p;
}

fn mockProcessIncoming(ctx: *anyopaque?, msg: *WebSocketMessage) -> ([]const u8)? {
    if (ctx != null) {
        const st: *MockState = unsafe { @ptrCast(@alignCast(ctx.?)) };
        st.incoming_calls += 1;
    }
    msg.rsv1 = false;
    return null;
}

fn mockProcessOutgoing(ctx: *anyopaque?, msg: *WebSocketMessage) -> ([]const u8)? {
    if (ctx != null) {
        const st: *MockState = unsafe { @ptrCast(@alignCast(ctx.?)) };
        st.outgoing_calls += 1;
    }
    msg.rsv1 = true;
    return null;
}

fn mockClose(ctx: *anyopaque?) {
    if (ctx != null) {
        const st: *MockState = unsafe { @ptrCast(@alignCast(ctx.?)) };
        st.closed = true;
    }
}

fn mockCreateClient(ctx: *anyopaque?, opts: ExtensionOptions) -> ExtensionSession? {
    if (opts.maxLength != null and false) {}
    return ExtensionSession{
        .ctx = ctx,
        .generateOfferFn = mockGenOffer,
        .activateFn = mockActivate,
        .generateResponseFn = mockGenResponse,
        .processIncomingFn = mockProcessIncoming,
        .processOutgoingFn = mockProcessOutgoing,
        .closeFn = mockClose,
    };
}

fn mockCreateServer(ctx: *anyopaque?, offers: []const *const ParamMap, opts: ExtensionOptions) -> ExtensionSession? {
    if (offers.len == 0 or (opts.maxLength != null and false)) {
        return null;
    }
    return ExtensionSession{
        .ctx = ctx,
        .generateOfferFn = mockGenOffer,
        .activateFn = mockActivate,
        .generateResponseFn = mockGenResponse,
        .processIncomingFn = mockProcessIncoming,
        .processOutgoingFn = mockProcessOutgoing,
        .closeFn = mockClose,
    };
}

struct MsgDone {
    pub called: bool,
    pub had_err: bool,
    pub rsv1: bool,
}

fn onMsgDone(ctx: *anyopaque?, err_msg: ([]const u8)?, msg: (*WebSocketMessage)?) {
    if (ctx == null) {
        return;
    }
    const d: *MsgDone = unsafe { @ptrCast(@alignCast(ctx.?)) };
    d.called = true;
    d.had_err = (err_msg != null);
    if (msg != null) {
        d.rsv1 = msg.?.rsv1;
    }
}

fn onCloseDone(ctx: *anyopaque?) {
    if (ctx == null) {
        return;
    }
    const flag: *bool = unsafe { @ptrCast(@alignCast(ctx.?)) };
    flag.* = true;
}

test("RingBuffer pushes, expands, peeks, and shifts in FIFO order", () => {
    const allocator = std.testing.allocator;
    let rb = RingBuffer<i32>.init(allocator, 2) catch unreachable;
    defer rb.deinit();

    rb.push(10) catch unreachable;
    rb.push(20) catch unreachable;
    rb.push(30) catch unreachable;
    rb.push(40) catch unreachable;

    expect(rb.length).toBe(4);
    expect(rb.peek().?).toBe(10);
    expect(rb.shift().?).toBe(10);
    expect(rb.shift().?).toBe(20);
    expect(rb.shift().?).toBe(30);
    expect(rb.shift().?).toBe(40);
    expect(rb.length).toBe(0);
    expect(rb.shift() == null).toBe(true);
});

test("Parser.parseHeader and serializeParams handle RFC 6455 headers", () => {
    const allocator = std.testing.allocator;
    expect(isValidToken("permessage-deflate")).toBe(true);
    expect(isValidToken("bad token")).toBe(false);
    expect(isNumberString("15")).toBe(true);
    expect(isNumberString("-3.14")).toBe(true);
    expect(isNumberString("01")).toBe(false);

    let offers = Parser.parseHeader(allocator, "permessage-deflate; client_no_context_takeover; server_max_window_bits=\"12\", x-custom; foo=bar") catch unreachable;
    defer offers.deinit();

    expect(offers.toArray().len).toBe(2);
    const first = &offers.toArray()[0];
    expect(std.mem.eql(u8, first.name, "permessage-deflate")).toBe(true);
    const bits = first.params.find("server_max_window_bits").?;
    expect(bits.values.items[0].num_val).toBe(12.0);

    const serialized = Parser.serializeParams(allocator, first.name, &first.params) catch unreachable;
    defer allocator.free(serialized);
    expect(std.mem.eql(u8, serialized, "permessage-deflate; client_no_context_takeover; server_max_window_bits=12")).toBe(true);
});

test("Extensions client/server negotiation, validFrameRsv, pipeline, and close", () => {
    const allocator = std.testing.allocator;
    expect(MESSAGE_OPCODES[0]).toBe(1);
    expect(MESSAGE_OPCODES[1]).toBe(2);

    const valid_keys: [1][]const u8 = .{"maxLength"};
    const ok_keys: [1][]const u8 = .{"maxLength"};
    validateOptionKeys(&ok_keys, &valid_keys) catch unreachable;

    let client_st = MockState{ .incoming_calls = 0, .outgoing_calls = 0, .closed = false };
    let server_st = MockState{ .incoming_calls = 0, .outgoing_calls = 0, .closed = false };

    let client_ext = Extensions.init(allocator, null);
    defer client_ext.deinit();
    client_ext.add(ExtensionDef{
        .name = "permessage-deflate",
        .ext_type = "permessage",
        .rsv1 = true,
        .rsv2 = false,
        .rsv3 = false,
        .ctx = &client_st,
        .createClientSessionFn = mockCreateClient,
        .createServerSessionFn = null,
    }) catch unreachable;

    const offer_hdr = (client_ext.generateOffer() catch unreachable).?;
    defer allocator.free(offer_hdr);

    let server_ext = Extensions.init(allocator, null);
    defer server_ext.deinit();
    server_ext.add(ExtensionDef{
        .name = "permessage-deflate",
        .ext_type = "permessage",
        .rsv1 = true,
        .rsv2 = false,
        .rsv3 = false,
        .ctx = &server_st,
        .createClientSessionFn = null,
        .createServerSessionFn = mockCreateServer,
    }) catch unreachable;

    const resp_hdr = (server_ext.generateResponse(offer_hdr) catch unreachable).?;
    defer allocator.free(resp_hdr);

    client_ext.activate(resp_hdr) catch unreachable;

    expect(client_ext.validFrameRsv(WebSocketFrame{ .opcode = 1, .rsv1 = true, .rsv2 = false, .rsv3 = false })).toBe(true);
    expect(client_ext.validFrameRsv(WebSocketFrame{ .opcode = 1, .rsv1 = false, .rsv2 = true, .rsv3 = false })).toBe(false);
    expect(client_ext.validFrameRsv(WebSocketFrame{ .opcode = 8, .rsv1 = true, .rsv2 = false, .rsv3 = false })).toBe(false);

    let msg = WebSocketMessage{ .rsv1 = false, .rsv2 = false, .rsv3 = false, .opcode = 1, .data = "hello" };
    let done_out = MsgDone{ .called = false, .had_err = false, .rsv1 = false };
    client_ext.processOutgoingMessage(&msg, onMsgDone, &done_out) catch unreachable;
    expect(done_out.called).toBe(true);
    expect(done_out.had_err).toBe(false);
    expect(done_out.rsv1).toBe(true);
    expect(client_st.outgoing_calls).toBe(1);

    let done_in = MsgDone{ .called = false, .had_err = false, .rsv1 = true };
    server_ext.processIncomingMessage(&msg, onMsgDone, &done_in) catch unreachable;
    expect(done_in.called).toBe(true);
    expect(done_in.rsv1).toBe(false);
    expect(server_st.incoming_calls).toBe(1);

    let close_flag = false;
    client_ext.close(onCloseDone, &close_flag) catch unreachable;
    expect(close_flag).toBe(true);
    expect(client_st.closed).toBe(true);
});
