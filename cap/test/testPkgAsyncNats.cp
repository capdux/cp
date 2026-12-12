// Comprehensive test suite for packages/async-nats (async-nats@0.53.0 pure-CP port)
const std = @import("std");
import {
    NatsErr,
    StatusCode,
    isValidPublishSubject,
    isValidSubscribeSubject,
    subjectMatches,
    Nuid,
    HeaderMap,
    HDR_NATS_MSG_ID,
    HDR_NATS_EXPECTED_LAST_SEQ,
    ConnectInfo,
    encodePub,
    encodeHPub,
    encodeSub,
    encodeUnsub,
    parseServerOp,
    ServerAddr,
    Client,
    StreamConfig,
    JetStreamStream,
    ConsumerConfig,
    PullConsumer,
    AckKind,
    KvStore,
    ObjectStore,
    MicroService,
    JetStreamContext,
    ConnectOptions,
    calcReconnectDelayMs,
    NatsDateTime,
    JetStreamMessageInfo,
    crc16Nkey,
    parseNatsCredentials,
    applySubjectTransform,
    lookupJetStreamErrorName,
    isJetStreamErrorRetryable,
    ERR_CODE_STREAM_NOT_FOUND,
    encodeWsBinaryFrame,
    decodeWsFramePayload,
    isValidKvKey,
    isValidKvBucketName,
    formatObjectDigest,
    computeSubjectPartition,
    PullRequestPayload,
    StreamInfoDto,
} from "async-nats";

fn assertEq(cond: bool, msg: string) {
    if (!cond) {
        std.debug.print("ASSERT FAILED: {s}\n", .{msg});
        std.process.exit(1);
    }
}

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Subject validation, wildcard matching, and NUID
    assertEq(isValidPublishSubject("orders.us.created"), "valid publish subject");
    assertEq(!isValidPublishSubject("orders.*.created"), "wildcard invalid for publish");
    assertEq(isValidSubscribeSubject("orders.*.>"), "valid subscribe wildcard");
    assertEq(subjectMatches("orders.*.created", "orders.us.created"), "* matches single token");
    assertEq(subjectMatches("orders.>", "orders.us.west.created"), "> matches tail");
    assertEq(!subjectMatches("orders.*", "orders.us.created"), "* does not match 2 tokens");

    let nuid = Nuid.init();
    const id1 = nuid.next();
    const id2 = nuid.next();
    assertEq(id1.len == 22 && !std.mem.eql(u8, &id1, &id2), "NUID unique 22-char IDs");

    // 2. NATS/1.0 HeaderMap & Wire Protocol codec
    let hdrs = HeaderMap.init(alloc);
    defer hdrs.deinit();
    hdrs.status = StatusCode.NO_RESPONDERS;
    hdrs.insert("X-Trace", "abc-123")?;
    const hdr_wire = hdrs.encode(alloc)?;
    defer alloc.free(hdr_wire);
    let hdrs_rt = HeaderMap.parse(alloc, hdr_wire)?;
    defer hdrs_rt.deinit();
    assertEq((hdrs_rt.status orelse StatusCode.OK).eql(StatusCode.NO_RESPONDERS), "HeaderMap status roundtrip");
    assertEq(std.mem.eql(u8, hdrs_rt.get("x-trace") orelse "", "abc-123"), "HeaderMap case-insensitive lookup");

    const pub_frame = encodePub(alloc, "foo.bar", null, "hello")?;
    defer alloc.free(pub_frame);
    assertEq(std.mem.eql(u8, pub_frame, "PUB foo.bar 5\r\nhello\r\n"), "encodePub");

    const parsed_msg = (parseServerOp("MSG foo.bar 1 reply.1 5\r\nhello\r\n")?) orelse unreachable;
    assertEq(parsed_msg.kind == .Msg && parsed_msg.sid == 1 && std.mem.eql(u8, parsed_msg.payload, "hello"), "parseServerOp MSG");

    let saddr = ServerAddr.parse(alloc, "tls://user:pass@nats.example.com:4222")?;
    defer saddr.deinit(alloc);
    assertEq(saddr.isTls() && saddr.port == 4222 && std.mem.eql(u8, saddr.host, "nats.example.com"), "ServerAddr parse");

    // 3. Core NATS Client: Pub/Sub wildcards + Queue Groups
    let client = Client.connectLocal(alloc);
    defer client.deinit();
    const sid_all = client.subscribe("events.>")?;
    const sid_q1 = client.queueSubscribe("events.*", "workers")?;
    const sid_q2 = client.queueSubscribe("events.*", "workers")?;

    client.publish("events.login", "alice")?;
    client.publish("events.logout", "bob")?;

    assertEq(client.pendingCount(sid_all) == 2, "wildcard sub receives both events");
    assertEq(client.pendingCount(sid_q1) == 1 && client.pendingCount(sid_q2) == 1, "queue group load balances 1/1");
    let m1 = client.nextMessage(sid_all) orelse unreachable;
    defer m1.deinit();
    assertEq(std.mem.eql(u8, m1.payload, "alice"), "FIFO message payload");

    // 4. JetStream Context: Stream, Dedup, CAS, PullConsumer + Ack/Nak
    let js = JetStreamContext.default(alloc)?;
    defer js.deinit();
    const stream = js.createStream(StreamConfig{
        name: "ORDERS",
        subjects: &.{ "orders.>" },
    })?;

    let dedup_hdr = HeaderMap.init(alloc);
    defer dedup_hdr.deinit();
    dedup_hdr.insert(HDR_NATS_MSG_ID, "msg-001")?;
    const ack1 = js.publish("orders.new", &dedup_hdr, "order-1")?;
    const ack1_dup = js.publish("orders.new", &dedup_hdr, "order-1")?;
    assertEq(ack1.sequence == 1 && !ack1.duplicate, "first publish seq=1");
    assertEq(ack1_dup.sequence == 1 && ack1_dup.duplicate, "Nats-Msg-Id dedup returns duplicate=true");

    const ack2 = js.publish("orders.paid", null, "order-2")?;
    assertEq(ack2.sequence == 2, "second publish seq=2");

    let consumer = PullConsumer.init(alloc, stream, ConsumerConfig{
        durable_name: "processor",
        filter_subject: "orders.>",
    })?;
    defer consumer.deinit();
    const batch = consumer.fetch(alloc, 10)?;
    defer alloc.free(batch);
    assertEq(batch.len == 2, "PullConsumer fetched 2 messages");
    consumer.ack(1, .Ack)?;
    consumer.ack(2, .Nak)?;
    const redeliv = consumer.fetch(alloc, 10)?;
    defer alloc.free(redeliv);
    assertEq(redeliv.len == 1 && redeliv[0].sequence == 2, "NAK triggers redelivery of seq 2");
    consumer.ack(2, .Ack)?;
    assertEq(consumer.info().num_ack_pending == 0, "all acks cleared");

    // 5. JetStream Key-Value Store (put, create CAS, update CAS, delete)
    const kv = js.createKeyValue("config")?;
    const rev1 = kv.create("theme", "dark")?;
    assertEq(rev1 == 1, "KV create rev=1");
    const rev2 = kv.update("theme", "light", rev1)?;
    assertEq(rev2 == 2, "KV CAS update rev=2");
    const val = (kv.get("theme")?) orelse unreachable;
    assertEq(std.mem.eql(u8, val, "light"), "KV get latest value");
    * = kv.delete("theme")?;
    assertEq((kv.get("theme")?) == null, "KV deleted key returns null");

    // 6. JetStream Object Store (put + SHA-256 integrity get)
    const obj_store = js.createObjectStore("assets", 16)?;
    const oinfo = obj_store.put("logo.bin", "0123456789abcdef0123456789abcdef")?;
    assertEq(oinfo.chunks == 2 && oinfo.size == 32, "ObjectStore chunked into 2x16B");
    const got_blob = obj_store.get(alloc, "logo.bin")?;
    defer alloc.free(got_blob);
    assertEq(std.mem.eql(u8, got_blob, "0123456789abcdef0123456789abcdef"), "ObjectStore SHA-256 verified get");
    const dig_str = formatObjectDigest(alloc, oinfo.digest_sha256)?;
    defer alloc.free(dig_str);
    assertEq(std.mem.startsWith(u8, dig_str, "SHA-256="), "ObjectStore digest prefix");

    // 7. Micro Services, $JS.ACK parser, Subject Transform, WebSocket framing, Error catalog
    let svc = MicroService.init(alloc, "calc", "1.0.0", "Calculator")?;
    defer svc.deinit();
    svc.addEndpoint("add", "calc.add")?;
    svc.recordCall("add", 500, false);
    const ping_j = svc.pingJson(alloc)?;
    defer alloc.free(ping_j);
    assertEq(std.mem.indexOf(u8, ping_j, "\"calc\"") != null, "MicroService pingJson");

    const ack_info = JetStreamMessageInfo.parseReplySubject("$JS.ACK.ORDERS.processor.1.42.10.1700000000.5")?;
    assertEq(ack_info.stream_sequence == 42 && ack_info.pending == 5, "$JS.ACK reply subject parse");

    const xformed = (applySubjectTransform(alloc, "foo.*.*", "bar.$2.$1", "foo.alpha.beta")?) orelse unreachable;
    defer alloc.free(xformed);
    assertEq(std.mem.eql(u8, xformed, "bar.beta.alpha"), "SubjectTransform $2.$1");

    const ws_frame = encodeWsBinaryFrame(alloc, "PING\r\n", [ 0x12, 0x34, 0x56, 0x78 ])?;
    defer alloc.free(ws_frame);
    const ws_dec = decodeWsFramePayload(alloc, ws_frame)?;
    defer alloc.free(ws_dec);
    assertEq(std.mem.eql(u8, ws_dec, "PING\r\n"), "RFC 6455 WebSocket mask/unmask roundtrip");

    assertEq(std.mem.eql(u8, lookupJetStreamErrorName(ERR_CODE_STREAM_NOT_FOUND) orelse "", "STREAM_NOT_FOUND"), "JetStream error catalog");
    assertEq(isValidKvKey("app.config/v1_prod") && isValidKvBucketName("my_bucket-1"), "KV key/bucket validators");
    assertEq(computeSubjectPartition("user-42", 16) < 16, "Subject deterministic partition");

    std.debug.print("ASYNC_NATS_TEST_PASS\n", .{});
}
