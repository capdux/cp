// Source: crates.io/h2 (https://github.com/hyperium/h2)
// End-to-end HTTP/2 protocol conformance & self-test suite mirroring `h2/tests/`.
// Verifies handshake, GET/POST streaming, flow control, HPACK, PING/PONG, GOAWAY,
// RST_STREAM, rapid-reset guard, Extended CONNECT, and RFC 9218 prioritization.

import {
    Kind,
    Reason,
    REASON_CANCEL,
    REASON_NO_ERROR,
    StreamId,
} from "./frame_core.cp";
import {
    Data,
    GoAway,
    Ping,
    Reset,
    StreamDependency,
    WindowUpdate,
} from "./frame_control.cp";
import {
    DEFAULT_MAX_FRAME_SIZE,
    Settings,
} from "./frame_settings.cp";
import {
    Header,
    HeaderMap,
    decodePrefixedInt,
    encodeIndexedHeader,
    encodePrefixedInt,
    hpackEqBytes,
    staticTableFind,
    staticTableGet,
} from "./hpack_header.cp";
import {
    huffmanDecode,
    huffmanEncode,
} from "./hpack_huffman.cp";
import {
    FastHuffmanDecoder,
    verifyRfc7541RequestVectors,
    verifyRfc7541ResponseVectors,
} from "./hpack_fast_table.cp";
import {
    fuzzRoundTrip,
} from "./hpack_fixtures.cp";
import {
    Protocol,
} from "./error.cp";
import {
    RapidResetGuard,
    validateFrameForState,
    FrameDirection,
    StateValidationResult,
} from "./proto_streams_reset.cp";
import { InnerState } from "./proto_streams_core.cp";
import {
    ExtensiblePriority,
    ExtensibleScheduler,
    PriorityTree,
} from "./proto_priority_tree.cp";
import {
    FrameBatchBuilder,
    FrameTranscript,
    InspectionSeverity,
    inspectWireFrame,
} from "./frame_inspector.cp";
import {
    UserPing,
} from "./share.cp";
import {
    ClientBuilder,
    HttpRequestHead,
    clientHandshake,
} from "./client.cp";
import {
    AdaptiveWindow,
    ClientHandshake,
    normalizeHttp2Path,
} from "./client_push.cp";
import {
    ServerBuilder,
    serverHandshake,
} from "./server.cp";
import {
    ExtendedConnectKind,
    LoopbackDriver,
    ServerHandshake,
    SettingsOrder,
    classifyExtendedConnect,
} from "./server_handshake.cp";

/// Compile-time feature gate mirroring Cargo `unstable` feature.
const FEATURE_UNSTABLE: bool = true;

/// Summary of running the full HTTP/2 conformance verification suite.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ConformanceSummary {
    /// Total checks executed.
    pub total: usize = 0;
    /// Total checks passed.
    pub passed: usize = 0;
    /// True if every check passed.
    pub all_ok: bool = false;
}

/// Verifies RFC 7541 HPACK static table, prefixed integers, Huffman fast/slow codecs, and Appendix C vectors.
pub fn checkHpackConformance(): bool {
    // 1. Static table lookups
    const e2 = staticTableGet(2);
    if (!e2.valid || !hpackEqBytes(e2.name, ":method") || !hpackEqBytes(e2.value, "GET")) {
        return false;
    }
    if (staticTableFind(":status", "200") != 8) {
        return false;
    }

    // 2. Prefixed integer round-trip (5-bit prefix, value 1337 from RFC 7541 C.1.2)
    let ibuf: [16]u8 = [0; 16];
    const iw = encodePrefixedInt(1337, 5 as u8, 0x00 as u8, ibuf[0..16]);
    if (iw != 3) {
        return false;
    }
    const id = decodePrefixedInt(ibuf[0..iw], 5 as u8);
    if (!id.valid || id.value != 1337 || id.consumed != 3) {
        return false;
    }

    // 3. Indexed header encoding
    const idx_w = encodeIndexedHeader(2, ibuf[0..16]);
    if (idx_w != 1 || ibuf[0] != 0x82) {
        return false;
    }

    // 4. Huffman encode + slow decode + 12-bit fast decode round-trip
    const sample = "www.example.com/api/v2/streams?active=true";
    let enc_buf: [128]u8 = [0; 128];
    const eres = huffmanEncode(sample, enc_buf[0..128]);
    if (!eres.ok || eres.written == 0) {
        return false;
    }
    let dec_buf: [128]u8 = [0; 128];
    const dres = huffmanDecode(enc_buf[0..eres.written], dec_buf[0..128]);
    if (!dres.ok || !hpackEqBytes(dec_buf[0..dres.written], sample)) {
        return false;
    }
    const fast = FastHuffmanDecoder.build();
    let fast_buf: [128]u8 = [0; 128];
    const fres = fast.decode(enc_buf[0..eres.written], fast_buf[0..128]);
    if (!fres.ok || !hpackEqBytes(fast_buf[0..fres.written], sample)) {
        return false;
    }

    // 5. RFC 7541 Appendix C.3/C.4/C.5/C.6 vectors
    if (verifyRfc7541RequestVectors() != 6) {
        return false;
    }
    if (verifyRfc7541ResponseVectors() != 2) {
        return false;
    }

    // 6. Full HeaderMap round-trip
    let hm = HeaderMap.new();
    * = hm.append(":method", "POST");
    * = hm.append(":scheme", "https");
    * = hm.append(":authority", "api.example.com");
    * = hm.append(":path", "/v1/messages");
    * = hm.append("content-type", "application/json");
    * = hm.append("x-custom-token", "abc123");
    if (!fuzzRoundTrip(hm, 4096)) {
        return false;
    }

    return true;
}

/// Verifies client-server HTTP/2 handshake, request/response exchange, and streaming DATA body.
pub fn checkClientServerExchange(): bool {
    let chs = clientHandshake();
    let client = chs.connection;
    let send_req = chs.send_request;
    let server = serverHandshake();
    let driver = LoopbackDriver.new();

    // Complete initial preface + SETTINGS exchange.
    * = driver.pumpUntilIdle(&client, &server, 8);
    if (!server.preface.complete || !client.inner.remote_settings_received) {
        return false;
    }

    // Client sends POST request with body.
    let req = HttpRequestHead.new("POST", "https", "example.com", "/echo");
    * = req.headers.append("content-type", "text/plain");
    const sres = send_req.sendRequest(&client, req, false);
    if (!sres.ok) {
        return false;
    }
    let client_body = sres.send_stream;
    if (_ := client_body.sendData(&client.inner, "hello http2", true)) {
        return false;
    }

    * = driver.pumpUntilIdle(&client, &server, 8);

    // Server accepts request and reads body.
    if (accepted := server.accept()) {
        if (!hpackEqBytes(accepted.request.method, "POST")) {
            return false;
        }
        let srv_body = accepted.body;
        const chunk = srv_body.pollData(&server.inner);
        if (!chunk.has_data || !hpackEqBytes(chunk.data, "hello http2") || !chunk.is_end_stream) {
            return false;
        }

        // Server sends 200 OK response with body.
        let resp_hdrs = HeaderMap.new();
        * = resp_hdrs.append("content-type", "text/plain");
        let responder = accepted.respond;
        const rres = responder.sendResponse(&server, 200, resp_hdrs, false);
        if (!rres.ok) {
            return false;
        }
        let srv_send = rres.send_stream;
        if (_ := srv_send.sendData(&server.inner, "world http2", true)) {
            return false;
        }
    } else {
        return false;
    }

    * = driver.pumpUntilIdle(&client, &server, 8);

    // Client receives response headers and body.
    if (resp := sres.response.pollResponse(&client)) {
        if (resp.status != 200) {
            return false;
        }
        let cli_recv = resp.body;
        const rchunk = cli_recv.pollData(&client.inner);
        if (!rchunk.has_data || !hpackEqBytes(rchunk.data, "world http2") || !rchunk.is_end_stream) {
            return false;
        }
    } else {
        return false;
    }

    return true;
}

/// Verifies HTTP/2 PING/PONG, graceful GOAWAY shutdown, and rapid-reset protection.
pub fn checkControlFramesAndSecurity(): bool {
    let chs = clientHandshake();
    let client = chs.connection;
    let server = serverHandshake();
    let driver = LoopbackDriver.new();

    * = driver.pumpUntilIdle(&client, &server, 8);

    // User PING -> PONG round-trip
    let pp = client.pingPong();
    if (_ := pp.sendPing(&client.inner, UserPing.opaquePing())) {
        return false;
    }
    * = driver.pumpUntilIdle(&client, &server, 8);
    if (_ := pp.pollPong(&client.inner)) {
        // received pong
    } else {
        return false;
    }

    // Rapid-reset flood protection
    let guard = RapidResetGuard.new(3, 2, 10000);
    if (_ := guard.recordReset(100, false)) { return false; }
    if (_ := guard.recordReset(200, false)) { return false; }
    if (_ := guard.recordReset(300, false)) { return false; }
    if (_ := guard.recordReset(400, false)) {
        // Expected ENHANCE_YOUR_CALM on 4th reset
    } else {
        return false;
    }

    // Graceful shutdown
    server.gracefulShutdown();
    * = driver.pumpUntilIdle(&client, &server, 8);
    if (!server.inner.go_away.isGoingAway()) {
        return false;
    }

    return true;
}

/// Verifies RFC 7540 dependency tree, RFC 9218 Extensible Priority, BDP adaptive window, and wire inspector.
pub fn checkPriorityAndInspector(): bool {
    // 1. RFC 9218 Priority parsing & scheduling
    const p1 = ExtensiblePriority.parseHeaderValue("u=1, i");
    if (p1.urgency != 1 || !p1.incremental) {
        return false;
    }
    const p2 = ExtensiblePriority.parseHeaderValue("u=5, i=?0");
    if (p2.urgency != 5 || p2.incremental) {
        return false;
    }
    let sched = ExtensibleScheduler.new();
    * = sched.upsert(StreamId.fromU32(1), p2);
    * = sched.upsert(StreamId.fromU32(3), p1);
    if (first := sched.nextStream()) {
        if (!first.eqU32(3)) {
            return false;
        }
    } else {
        return false;
    }

    // 2. RFC 7540 PriorityTree cycle prevention
    let tree = PriorityTree.new();
    * = tree.setDependency(StreamId.fromU32(1), StreamDependency.new(StreamId.zero(), 15, false));
    * = tree.setDependency(StreamId.fromU32(3), StreamDependency.new(StreamId.fromU32(1), 31, false));
    * = tree.setDependency(StreamId.fromU32(1), StreamDependency.new(StreamId.fromU32(3), 15, false));
    if (tree.isDescendantOf(StreamId.fromU32(3), StreamId.fromU32(1))) {
        return false;
    }

    // 3. Adaptive BDP window scaling
    let aw = AdaptiveWindow.new(65535, 1048576);
    const should_ping = aw.recordDataReceived(65535, 1000);
    if (!should_ping) {
        return false;
    }
    if (next_w := aw.onPongReceived(1020)) {
        if (next_w <= 65535) {
            return false;
        }
    } else {
        return false;
    }

    // 4. Wire frame batch builder + inspector
    let batch = FrameBatchBuilder.new();
    * = batch.writeSettings(Settings.ack());
    * = batch.writePing(Ping.shutdown());
    * = batch.writeWindowUpdate(WindowUpdate.new(StreamId.zero(), 65535));
    * = batch.writeReset(Reset.new(StreamId.fromU32(1), REASON_CANCEL));
    * = batch.writeGoAway(GoAway.new(StreamId.fromU32(1), REASON_NO_ERROR));

    let transcript = FrameTranscript.new();
    const scanned = transcript.scanStream(batch.asBytes(), DEFAULT_MAX_FRAME_SIZE);
    if (scanned != batch.len || transcript.count != 5 || transcript.error_count != 0) {
        return false;
    }

    // 5. Extended CONNECT classification & state matrix check
    let ws_req = HttpRequestHead.new("CONNECT", "https", "example.com", "/ws");
    ws_req.protocol = Protocol.fromStatic("websocket");
    match (classifyExtendedConnect(ws_req)) {
        ExtendedConnectKind.WebSocket => {}
        else => return false;
    }
    const sv = validateFrameForState(InnerState.Idle, Kind.Data, FrameDirection.Recv);
    match (sv) {
        StateValidationResult.ProtocolError => {}
        else => return false;
    }

    return true;
}

/// Runs the entire HTTP/2 protocol conformance suite and returns a [`ConformanceSummary`].
pub fn runConformanceSuite(): ConformanceSummary {
    let passed: usize = 0;
    const total: usize = 4;
    if (checkHpackConformance()) { passed += 1; }
    if (checkClientServerExchange()) { passed += 1; }
    if (checkControlFramesAndSecurity()) { passed += 1; }
    if (checkPriorityAndInspector()) { passed += 1; }
    return ConformanceSummary{
        total: total,
        passed: passed,
        all_ok: passed == total,
    };
}
