const std = @import("std");
import { encodeStandardSlice, decodeStandardSlice } from "cap:base64";

pub const MAX_SYNC_QUEUE: usize = 64;
pub const MAX_SYNC_PAYLOAD: usize = 512;
pub const MAX_SYNC_ENCODED: usize = 768;

pub enum SyncDriverKind: u8 {
    BroadcastChannel,
    Redis,
    PgSQL,
    Cluster,
}

pub struct SyncMessage {
    topic: string = "",
    data: [MAX_SYNC_PAYLOAD]u8 = [0; MAX_SYNC_PAYLOAD],
    len: usize = 0,
    isBinary: bool = false,
    compress: bool = false,
}

pub struct SyncEnvelope {
    senderId: string = "",
    topic: string = "",
    data: [MAX_SYNC_PAYLOAD]u8 = [0; MAX_SYNC_PAYLOAD],
    len: usize = 0,
    isBinary: bool = false,
    compress: bool = false,
}

pub fn createSyncMessage(topic: string, data: []const u8, isBinary: bool, compress: bool): SyncMessage {
    let m = SyncMessage { topic: topic, isBinary: isBinary, compress: compress };
    const n = if (data.len > MAX_SYNC_PAYLOAD) MAX_SYNC_PAYLOAD else data.len;
    let i: usize = 0;
    while (i < n) : (i += 1) { m.data[i] = data[i]; }
    m.len = n;
    return m;
}

pub fn syncMessageBytes(m: *const SyncMessage): []const u8 {
    return m.data[0..m.len];
}

pub fn toBase64Payload(input: []const u8, outBuf: *[MAX_SYNC_ENCODED]u8): usize {
    return encodeStandardSlice(input, outBuf[0..]) catch 0;
}

pub fn fromBase64Payload(input: []const u8, outBuf: *[MAX_SYNC_PAYLOAD]u8): usize {
    return decodeStandardSlice(input, outBuf[0..]) catch 0;
}

// Wire format: "CW1|<senderId>|<topic>|<B|T>|<1|0>|<payload_or_b64>"
pub fn encodeEnvelope(senderId: string, msg: *const SyncMessage, outBuf: *[MAX_SYNC_ENCODED]u8): usize {
    let pos: usize = 0;
    pos = appendSlice(outBuf, pos, "CW1|");
    pos = appendSlice(outBuf, pos, senderId);
    pos = appendSlice(outBuf, pos, "|");
    pos = appendSlice(outBuf, pos, msg.topic);
    pos = appendSlice(outBuf, pos, if (msg.isBinary) "|B|" else "|T|");
    pos = appendSlice(outBuf, pos, if (msg.compress) "1|" else "0|");
    if (msg.isBinary) {
        let b64: [MAX_SYNC_ENCODED]u8 = [0; MAX_SYNC_ENCODED];
        const b64Len = toBase64Payload(msg.data[0..msg.len], &b64);
        pos = appendSlice(outBuf, pos, b64[0..b64Len]);
    } else {
        pos = appendSlice(outBuf, pos, msg.data[0..msg.len]);
    }
    return pos;
}

fn appendSlice(buf: *[MAX_SYNC_ENCODED]u8, start: usize, src: []const u8): usize {
    let pos = start;
    let i: usize = 0;
    while (i < src.len && pos < MAX_SYNC_ENCODED) : (i += 1) {
        buf[pos] = src[i];
        pos += 1;
    }
    return pos;
}

pub fn isClusterEnvelope(raw: string): bool {
    return std.mem.startsWith(u8, raw, "CW1|");
}

pub fn decodeEnvelope(raw: string): SyncEnvelope? {
    if (!isClusterEnvelope(raw)) return null;
    const body = raw[4..];
    const p1 = std.mem.indexOfScalar(u8, body, '|') orelse return null;
    const senderId = body[0..p1];
    const r1 = body[p1 + 1 ..];

    const p2 = std.mem.indexOfScalar(u8, r1, '|') orelse return null;
    const topic = r1[0..p2];
    const r2 = r1[p2 + 1 ..];

    const p3 = std.mem.indexOfScalar(u8, r2, '|') orelse return null;
    const kindFlag = r2[0..p3];
    const r3 = r2[p3 + 1 ..];

    const p4 = std.mem.indexOfScalar(u8, r3, '|') orelse return null;
    const compFlag = r3[0..p4];
    const payload = r3[p4 + 1 ..];

    const isBin = std.mem.eql(u8, kindFlag, "B");
    const comp = std.mem.eql(u8, compFlag, "1");
    let env = SyncEnvelope {
        senderId: senderId,
        topic: topic,
        isBinary: isBin,
        compress: comp,
    };
    if (isBin) {
        env.len = fromBase64Payload(payload, &env.data);
    } else {
        const n = if (payload.len > MAX_SYNC_PAYLOAD) MAX_SYNC_PAYLOAD else payload.len;
        let i: usize = 0;
        while (i < n) : (i += 1) { env.data[i] = payload[i]; }
        env.len = n;
    }
    return env;
}

pub struct SyncDriver {
    kind: SyncDriverKind = .BroadcastChannel,
    instanceId: string = "node-1",
    channel: string = "crossws",
    endpoint: string = "",
    queue: [MAX_SYNC_QUEUE]SyncEnvelope = [SyncEnvelope {}; MAX_SYNC_QUEUE],
    head: usize = 0,
    tail: usize = 0,
    count: usize = 0,
    publishedCount: usize = 0,
    receivedCount: usize = 0,
    closed: bool = false,
}

pub fn broadcastChannel(channel: string, instanceId: string): SyncDriver {
    return SyncDriver {
        kind: .BroadcastChannel,
        instanceId: if (instanceId.len == 0) "bc-1" else instanceId,
        channel: if (channel.len == 0) "crossws" else channel,
    };
}

pub fn redisSync(endpoint: string, channel: string, instanceId: string): SyncDriver {
    return SyncDriver {
        kind: .Redis,
        instanceId: if (instanceId.len == 0) "redis-1" else instanceId,
        channel: if (channel.len == 0) "crossws" else channel,
        endpoint: endpoint,
    };
}

pub fn pgsqlSync(endpoint: string, channel: string, instanceId: string): SyncDriver {
    return SyncDriver {
        kind: .PgSQL,
        instanceId: if (instanceId.len == 0) "pg-1" else instanceId,
        channel: if (channel.len == 0) "crossws" else channel,
        endpoint: endpoint,
    };
}

pub fn clusterSync(channel: string, instanceId: string): SyncDriver {
    return SyncDriver {
        kind: .Cluster,
        instanceId: if (instanceId.len == 0) "worker-1" else instanceId,
        channel: if (channel.len == 0) "crossws:cluster" else channel,
    };
}

pub fn syncPublish(driver: *SyncDriver, msg: *const SyncMessage): bool {
    if (driver.closed || driver.count >= MAX_SYNC_QUEUE) return false;
    let env = SyncEnvelope {
        senderId: driver.instanceId,
        topic: msg.topic,
        data: msg.data,
        len: msg.len,
        isBinary: msg.isBinary,
        compress: msg.compress,
    };
    driver.queue[driver.tail] = env;
    driver.tail = (driver.tail + 1) % MAX_SYNC_QUEUE;
    driver.count += 1;
    driver.publishedCount += 1;
    return true;
}

pub fn syncReceiveRaw(driver: *SyncDriver, raw: string): bool {
    if (driver.closed || driver.count >= MAX_SYNC_QUEUE) return false;
    const env = decodeEnvelope(raw) orelse return false;
    // Ignore messages echoed from our own instanceId
    if (std.mem.eql(u8, env.senderId, driver.instanceId)) return false;
    driver.queue[driver.tail] = env;
    driver.tail = (driver.tail + 1) % MAX_SYNC_QUEUE;
    driver.count += 1;
    driver.receivedCount += 1;
    return true;
}

pub fn syncPoll(driver: *SyncDriver): SyncEnvelope? {
    if (driver.count == 0) return null;
    const env = driver.queue[driver.head];
    driver.head = (driver.head + 1) % MAX_SYNC_QUEUE;
    driver.count -= 1;
    return env;
}

pub fn syncClose(driver: *SyncDriver) {
    driver.closed = true;
    driver.head = 0;
    driver.tail = 0;
    driver.count = 0;
}
