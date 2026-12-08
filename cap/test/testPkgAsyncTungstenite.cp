// Test suite for pure-CP package `async-tungstenite` (crates.io/async-tungstenite@0.35.0)
const std = @import("std");
import {
    Opcode,
    CloseCode,
    IoErrorKind,
    IoError,
    WsErrorKind,
    WsError,
    Role,
    Mode,
    CloseFrame,
    Frame,
    WsMessage,
    WebSocketConfig,
    ClientRequest,
    parseWsUri,
    domain,
    port,
    uriMode,
    PollStatus,
    ContextWaker,
    WakerProxy,
    TaskContext,
    MemoryTransport,
    AllowStd,
    cvt,
    TlsBackend,
    StreamSwitcher,
    MaybeTlsStream,
    WebSocketStreamState,
    WebSocketStream,
    splitStream,
    reuniteStream,
    Bytes,
    Utf8Bytes,
    ReadBuf,
    ByteWriter,
    ByteReader,
    HeaderCallback,
    clientAsync,
    clientAsyncRequestWithConfig,
    acceptAsync,
    acceptHdrAsync,
    withoutHandshake,
    RootCertSource,
    ServerName,
    TlsConfig,
    TlsConnector,
    clientAsyncTlsWithConnectorAndConfig,
    TokioAdapter,
    tokioResolveEndpoint,
    tokioClientAsync,
    tokioAcceptAsync,
    tokioClientAsyncTls,
    asyncStdResolveEndpoint,
    asyncStdClientAsyncTls,
    smolResolveEndpoint,
    smolClientAsyncTls,
    GioErrorKind,
    GioError,
    toStdIoError,
    IOStreamAsyncReadWrite,
    gioPlanConnect,
    gioConnectAsync,
    gioAcceptAsync,
} from "../../packages/async-tungstenite/src/index.cp";

fn assertTrue(cond: bool): ! {
    if (!cond) return error.TestFailed;
}

fn assertEqStr(a: []const u8, b: []const u8): ! {
    if (!std.mem.eql(u8, a, b)) return error.TestFailed;
}

fn testUriAndDomainParsing(): ! {
    // Upstream lib.rs unit test: domain_strips_ipv6_brackets
    const req_v6 = ClientRequest.fromUri("ws://[::1]:80")?;
    assertEqStr(domain(req_v6)?, "::1")?;
    assertTrue((port(req_v6)?) == 80)?;
    assertTrue((uriMode(req_v6.uri)?) == .Plain)?;

    const req_wss = ClientRequest.fromUri("wss://api.example.com/ws?token=1")?;
    assertEqStr(domain(req_wss)?, "api.example.com")?;
    assertTrue((port(req_wss)?) == 443)?;
    assertTrue((uriMode(req_wss.uri)?) == .Tls)?;
    assertEqStr(req_wss.parts.path_and_query, "/ws?token=1")?;

    // Upstream lib.rs unit test: requests_cannot_contain_invalid_uris
    let bad1 = false;
    * = ClientRequest.fromUri("ws://[") catch { bad1 = true; };
    assertTrue(bad1)?;

    let bad2 = false;
    * = ClientRequest.fromUri("ws://[blabla/bla") catch { bad2 = true; };
    assertTrue(bad2)?;

    let bad3 = false;
    * = ClientRequest.fromUri("ws://[::1/bla") catch { bad3 = true; };
    assertTrue(bad3)?;
}

fn testCompatAndAllowStd(alloc: std.mem.Allocator): ! {
    let tr = MemoryTransport.init(alloc);
    tr.setPendingReads(1);
    tr.setPendingWrites(1);
    tr.pushIncoming("hello")?;

    let allow = AllowStd.new(tr, 42);
    defer allow.deinit();

    // First read hits simulated Pending -> WouldBlock
    let rbuf: [16]u8 = undefined;
    const r1 = allow.read(rbuf[0..]);
    assertTrue(r1.isWouldBlock())?;
    const r2 = allow.read(rbuf[0..]);
    assertTrue(r2.ok && r2.value == 5)?;
    assertEqStr(rbuf[0..5], "hello")?;

    // First write hits simulated Pending -> WouldBlock
    const w1 = allow.write("world");
    assertTrue(w1.isWouldBlock())?;
    const w2 = allow.write("world");
    assertTrue(w2.ok && w2.value == 5)?;

    // Dual-slot waker registration & wakeup
    allow.setWaker(.Write, 99);
    allow.wakeReadProxy();
    allow.wakeWriteProxy();
    assertTrue(allow.read_waker_proxy.totalWakes() >= 2)?;
    assertTrue(allow.write_waker_proxy.totalWakes() >= 2)?;

    // cvt translates WouldBlock -> Pending, null -> ReadyOk
    assertTrue(cvt(WsError.wouldBlock()).isPending())?;
    assertTrue(cvt(null).isOk())?;
    assertTrue(cvt(WsError.connectionClosed()).isReady())?;
}

fn testHandshakeAndStreaming(alloc: std.mem.Allocator): ! {
    let cli_tr = MemoryTransport.init(alloc);
    cli_tr.setPendingWrites(1);
    let srv_tr = MemoryTransport.init(alloc);

    let cli_hs = clientAsync(alloc, "ws://localhost:8080/chat", cli_tr)?;
    defer cli_hs.deinit();
    let srv_hs = acceptAsync(alloc, srv_tr);
    defer srv_hs.deinit();

    let cx = TaskContext.defaultContext();
    // Poll 1: client hits WouldBlock on write
    const c_res1 = cli_hs.poll(*cx);
    assertTrue(c_res1.isPending())?;
    // Poll 2: client writes HTTP Upgrade request, then pends waiting for server 101
    const c_res2 = cli_hs.poll(*cx);
    assertTrue(c_res2.isPending())?;

    // Pipe client Upgrade request to server
    if (*ch := cli_hs.inner) {
        if (*sh := srv_hs.inner) {
            const piped = MemoryTransport.pipeOutgoingTo(ch.stream.getMut(), sh.stream.getMut())?;
            assertTrue(piped > 0)?;
        }
    }

    // Server parses Upgrade request and writes 101 Switching Protocols
    const s_res = srv_hs.poll(*cx);
    assertTrue(s_res.isReady() && s_res.stream != null)?;
    let srv_ws = s_res.stream.?;
    defer srv_ws.deinit();

    // Pipe server 101 response back to client
    if (*ch := cli_hs.inner) {
        const piped2 = MemoryTransport.pipeOutgoingTo(srv_ws.getMut(), ch.stream.getMut())?;
        assertTrue(piped2 > 0)?;
    }

    // Client completes handshake and validates Sec-WebSocket-Accept
    const c_res3 = cli_hs.poll(*cx);
    assertTrue(c_res3.isReady() && c_res3.output != null)?;
    let out = c_res3.output.?;
    let cli_ws = out.stream;
    defer cli_ws.deinit();
    let resp = out.response;
    defer resp.deinit(alloc);
    assertTrue(resp.status == 101)?;
    assertTrue(resp.headers.contains("Sec-WebSocket-Accept"))?;

    // Send a Text message from client to server
    let m_txt = WsMessage.text(alloc, "hello async-tungstenite")?;
    defer m_txt.deinit(alloc);
    assertTrue(cli_ws.send(cx, m_txt).isOk())?;
    * = MemoryTransport.pipeOutgoingTo(cli_ws.getMut(), srv_ws.getMut())?;

    const srv_poll = srv_ws.pollNext(*cx);
    assertTrue(srv_poll.isReady() && srv_poll.message != null)?;
    let got_txt = srv_poll.message.?;
    defer got_txt.deinit(alloc);
    assertTrue(got_txt.isText())?;
    assertEqStr(got_txt.asBytes(), "hello async-tungstenite")?;

    // Send Ping from client -> server receives Ping and auto-queues Pong
    let m_ping = WsMessage.ping(alloc, "keepalive")?;
    defer m_ping.deinit(alloc);
    assertTrue(cli_ws.send(cx, m_ping).isOk())?;
    * = MemoryTransport.pipeOutgoingTo(cli_ws.getMut(), srv_ws.getMut())?;

    const srv_ping = srv_ws.pollNext(*cx);
    assertTrue(srv_ping.isReady() && srv_ping.message != null)?;
    let got_ping = srv_ping.message.?;
    defer got_ping.deinit(alloc);
    assertTrue(got_ping.isPing())?;
    assertEqStr(got_ping.asBytes(), "keepalive")?;

    // Pipe server's auto-Pong back to client
    * = MemoryTransport.pipeOutgoingTo(srv_ws.getMut(), cli_ws.getMut())?;
    const cli_pong = cli_ws.pollNext(*cx);
    assertTrue(cli_pong.isReady() && cli_pong.message != null)?;
    let got_pong = cli_pong.message.?;
    defer got_pong.deinit(alloc);
    assertTrue(got_pong.isPong())?;
    assertEqStr(got_pong.asBytes(), "keepalive")?;

    // Split & reunite WebSocketStream
    let pair = splitStream(alloc, srv_ws)?;
    assertTrue(pair.sender.isPairOf(pair.receiver))?;
    assertTrue(pair.receiver.isPairOf(pair.sender))?;
    let m_bin = WsMessage.binary(alloc, "split-ok")?;
    defer m_bin.deinit(alloc);
    assertTrue(pair.sender.send(cx, m_bin).isOk())?;
    srv_ws = reuniteStream(alloc, pair.sender, pair.receiver).?;

    * = MemoryTransport.pipeOutgoingTo(srv_ws.getMut(), cli_ws.getMut())?;
    const cli_bin = cli_ws.pollNext(*cx);
    assertTrue(cli_bin.isReady() && cli_bin.message != null)?;
    let got_bin = cli_bin.message.?;
    defer got_bin.deinit(alloc);
    assertTrue(got_bin.isBinary())?;
    assertEqStr(got_bin.asBytes(), "split-ok")?;

    // Close handshake
    assertTrue(cli_ws.close(*cx, CloseFrame.normal("bye")).isOk())?;
    * = MemoryTransport.pipeOutgoingTo(cli_ws.getMut(), srv_ws.getMut())?;
    const srv_close = srv_ws.pollNext(*cx);
    assertTrue(srv_close.isReady() && srv_close.message != null)?;
    let got_close = srv_close.message.?;
    defer got_close.deinit(alloc);
    assertTrue(got_close.isClose())?;
    assertTrue(srv_ws.state() == .Closed)?;
}

fn testHeaderCallbackNegotiation(alloc: std.mem.Allocator): ! {
    let req = ClientRequest.fromUri("ws://example.org/rpc")?;
    defer req.deinit(alloc);
    req.headers.insert(alloc, "Sec-WebSocket-Protocol", "graphql-ws")?;

    let cli_hs = clientAsyncRequestWithConfig(alloc, req, MemoryTransport.init(alloc), WebSocketConfig.defaultConfig())?;
    defer cli_hs.deinit();
    let srv_hs = acceptHdrAsync(alloc, MemoryTransport.init(alloc), HeaderCallback.withSubprotocol("graphql-ws"));
    defer srv_hs.deinit();

    let cx = TaskContext.defaultContext();
    * = cli_hs.poll(*cx);
    if (*ch := cli_hs.inner) {
        if (*sh := srv_hs.inner) {
            * = MemoryTransport.pipeOutgoingTo(ch.stream.getMut(), sh.stream.getMut())?;
        }
    }
    const s_res = srv_hs.poll(*cx);
    assertTrue(s_res.isReady() && s_res.stream != null)?;
    let srv_ws = s_res.stream.?;
    defer srv_ws.deinit();

    if (*ch := cli_hs.inner) {
        * = MemoryTransport.pipeOutgoingTo(srv_ws.getMut(), ch.stream.getMut())?;
    }
    const c_res = cli_hs.poll(*cx);
    assertTrue(c_res.isReady() && c_res.output != null)?;
    let out = c_res.output.?;
    defer out.stream.deinit();
    defer out.response.deinit(alloc);
    assertEqStr(out.response.headers.get("Sec-WebSocket-Protocol") ?? "", "graphql-ws")?;
}

fn testBytesAndByteAdapters(alloc: std.mem.Allocator): ! {
    let b = Bytes.copyFromSlice(alloc, "abcdefgh")?;
    defer b.deinit(alloc);
    let head = b.splitTo(alloc, 3)?;
    defer head.deinit(alloc);
    assertEqStr(head.asSlice(), "abc")?;
    assertEqStr(b.asSlice(), "defgh")?;
    let tail = b.splitOff(alloc, 2)?;
    defer tail.deinit(alloc);
    assertEqStr(b.asSlice(), "de")?;
    assertEqStr(tail.asSlice(), "fgh")?;

    let utf = Utf8Bytes.fromSlice(alloc, "valid-utf8")?;
    defer utf.deinit(alloc);
    assertEqStr(utf.asStr(), "valid-utf8")?;

    // ByteWriter -> ByteReader over raw WebSocketStreams
    let cli_ws = withoutHandshake(alloc, MemoryTransport.init(alloc), .Client, null);
    defer cli_ws.deinit();
    let srv_ws = withoutHandshake(alloc, MemoryTransport.init(alloc), .Server, null);
    defer srv_ws.deinit();

    let cx = TaskContext.defaultContext();
    let bw = ByteWriter.new(alloc, *cli_ws);
    defer bw.deinit();
    const w = bw.pollWrite(*cx, "streamed-bytes-payload");
    assertTrue(w.isOk() && w.value == 22)?;
    assertTrue(bw.pollFlush(*cx).isOk())?;

    * = MemoryTransport.pipeOutgoingTo(cli_ws.getMut(), srv_ws.getMut())?;

    let br = ByteReader.new(alloc, *srv_ws);
    defer br.deinit();
    let part1: [8]u8 = undefined;
    const r1 = br.pollRead(*cx, part1[0..]);
    assertTrue(r1.isOk() && r1.value == 8)?;
    assertEqStr(part1[0..8], "streamed")?;
    assertTrue(br.hasBuffered())?;

    let storage: [32]u8 = undefined;
    let rbuf = ReadBuf.new(storage[0..]);
    assertTrue(br.pollReadBuf(*cx, *rbuf).isOk())?;
    assertEqStr(rbuf.filledSlice(), "-bytes-payload")?;
    assertTrue(!br.hasBuffered())?;
}

fn testTlsAndRuntimeAdapters(alloc: std.mem.Allocator): ! {
    // ServerName & TlsConnector backends
    const sni = ServerName.tryFrom("ws.example.com")?;
    assertEqStr(sni.asStr(), "ws.example.com")?;
    const sni_v6 = ServerName.tryFrom("::1")?;
    assertTrue(sni_v6.is_ip)?;

    // Dummy connector rejects wss://
    let dummy_rejected = false;
    * = TlsConnector.dummy().wrapStream(MemoryTransport.init(alloc), "example.com", .Tls) catch {
        dummy_rejected = true;
    };
    assertTrue(dummy_rejected)?;

    // Rustls connector wraps wss:// into MaybeTlsStream
    let wrapped = TlsConnector.rustlsWithRoots(.WebpkiRoots).wrapStream(MemoryTransport.init(alloc), "example.com", .Tls)?;
    defer wrapped.deinit();
    assertTrue(wrapped.isTls() && wrapped.backend() == .Rustls)?;
    assertEqStr(wrapped.serverName(), "example.com")?;

    // Tokio, async-std, smol, gio endpoint resolution & adapters
    const tk_ep = tokioResolveEndpoint("wss://api.example.com:8443/v1", TlsConnector.rustls())?;
    assertEqStr(tk_ep.host, "api.example.com")?;
    assertTrue(tk_ep.port == 8443 && tk_ep.is_tls && tk_ep.tls_backend == .Rustls)?;

    const as_ep = asyncStdResolveEndpoint("wss://native.example.com/ws", null)?;
    assertTrue(as_ep.port == 443 && as_ep.tls_backend == .NativeTls)?;

    const sm_ep = smolResolveEndpoint("ws://127.0.0.1:9001/", null)?;
    assertTrue(sm_ep.port == 9001 && !sm_ep.is_tls && sm_ep.tls_backend == .None)?;

    const gio_plan = gioPlanConnect("wss://gtk.example.org/events")?;
    assertTrue(gio_plan.client.isTls() && gio_plan.address.port == 443)?;
    assertTrue(toStdIoError(GioError.new(.TimedOut, "timeout")).kind == .TimedOut)?;

    // TokioAdapter ReadBuf read/write
    let adapter = TokioAdapter.new(MemoryTransport.init(alloc));
    defer adapter.deinit();
    adapter.getMut().pushIncoming("tokio-io")?;
    let cx = TaskContext.defaultContext();
    let tbuf: [16]u8 = undefined;
    let rb = ReadBuf.new(tbuf[0..]);
    assertTrue(adapter.pollReadBuf(*cx, *rb).isOk())?;
    assertEqStr(rb.filledSlice(), "tokio-io")?;
    assertTrue(adapter.pollShutdown(*cx).isOk() && adapter.shutdown_called)?;

    // GIO IOStreamAsyncReadWrite pollable validation
    let gio_bad = false;
    * = IOStreamAsyncReadWrite.new(MemoryTransport.init(alloc), false, true) catch {
        gio_bad = true;
    };
    assertTrue(gio_bad)?;

    // clientAsyncTlsWithConnectorAndConfig
    let tls_hs = clientAsyncTlsWithConnectorAndConfig(alloc, "wss://secure.example.com/ws", MemoryTransport.init(alloc), TlsConnector.openSsl(), null)?;
    defer tls_hs.deinit();
    assertTrue(tls_hs.isTls() && tls_hs.tls_backend == .OpenSsl)?;
}

fn main(): !void {
    const alloc = std.heap.page_allocator;
    testUriAndDomainParsing()?;
    testCompatAndAllowStd(alloc)?;
    testHandshakeAndStreaming(alloc)?;
    testHeaderCallbackNegotiation(alloc)?;
    testBytesAndByteAdapters(alloc)?;
    testTlsAndRuntimeAdapters(alloc)?;
    std.debug.print("PASS: testPkgAsyncTungstenite\n", .{});
}
