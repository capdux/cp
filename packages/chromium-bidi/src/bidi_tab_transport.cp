// packages/chromium-bidi/src/bidi_tab_transport.cp
// Pure-CP port of `src/bidiTab/Transport.js`, `bidiTab.js`, `MapperOptions.js`, and JSON-RPC envelope parser.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { trim } from "cap:ascii";
import { BidiCommand } from "./protocol_errors.cp";
import { BidiViewport } from "./browsing_context.cp";

/// Mapper startup configuration (`src/bidiMapper/MapperOptions.js`).
pub struct MapperOptions {
    pub acceptInsecureCerts: bool = false;
    pub defaultViewport: BidiViewport? = null;
    pub networkDomainEnabled: bool = true;
    pub debugLogEnabled: bool = false;
}

/// Extract a top-level unsigned integer field (e.g. `"id": 42`) from a raw JSON-RPC string.
pub fn parseJsonRpcId(rawJson: string): u64? {
    const keyPos = std.mem.indexOf(u8, rawJson, "\"id\"") orelse return null;
    let i = keyPos + 4;
    while (i < rawJson.len && rawJson[i] != ':') i += 1;
    if (i >= rawJson.len) return null;
    i += 1;
    while (i < rawJson.len && (rawJson[i] == ' ' || rawJson[i] == '\t' || rawJson[i] == '\n' || rawJson[i] == '\r')) i += 1;
    const start = i;
    while (i < rawJson.len && rawJson[i] >= '0' && rawJson[i] <= '9') i += 1;
    if (i == start) return null;
    return std.fmt.parseInt(u64, rawJson[start..i], 10) catch null;
}

/// Extract a top-level string field (e.g. `"method": "session.status"`) from a raw JSON-RPC string.
pub fn parseJsonRpcStringField(rawJson: string, fieldName: string): string? {
    let pos: usize = 0;
    while (pos < rawJson.len) {
        const q1 = std.mem.indexOfScalarPos(u8, rawJson, pos, '"') orelse return null;
        const q2 = std.mem.indexOfScalarPos(u8, rawJson, q1 + 1, '"') orelse return null;
        const key = rawJson[q1 + 1 .. q2];
        pos = q2 + 1;
        if (!std.mem.eql(u8, key, fieldName)) continue;

        let i = pos;
        while (i < rawJson.len && (rawJson[i] == ' ' || rawJson[i] == '\t' || rawJson[i] == '\n' || rawJson[i] == '\r')) i += 1;
        if (i >= rawJson.len || rawJson[i] != ':') continue;
        i += 1;
        while (i < rawJson.len && (rawJson[i] == ' ' || rawJson[i] == '\t' || rawJson[i] == '\n' || rawJson[i] == '\r')) i += 1;
        if (i >= rawJson.len || rawJson[i] != '"') return null;
        i += 1;
        const valStart = i;
        while (i < rawJson.len) {
            if (rawJson[i] == '\\' && i + 1 < rawJson.len) {
                i += 2;
                continue;
            }
            if (rawJson[i] == '"') return rawJson[valStart..i];
            i += 1;
        }
        return null;
    }
    return null;
}

/// Parse a raw WebDriver BiDi JSON-RPC command string into a `BidiCommand`.
pub fn parseBidiCommandJson(rawJson: string): BidiCommand? {
    const id = parseJsonRpcId(rawJson) orelse return null;
    const method = parseJsonRpcStringField(rawJson, "method") orelse return null;
    const channel = parseJsonRpcStringField(rawJson, "channel") ?? "";
    return BidiCommand{
        id: id,
        method: method,
        paramsJson: rawJson,
        channel: channel,
    };
}

/// Transport direction statistics (`bidiTab/Transport.js`).
pub struct TransportCounters {
    pub messagesSent: u64 = 0;
    pub messagesReceived: u64 = 0;
    pub bytesSent: u64 = 0;
    pub bytesReceived: u64 = 0;
    pub parseErrors: u64 = 0;
}

/// Bidirectional in-memory BiDi/CDP transport pipe (`WindowBidiTransport` / `WindowCdpTransport`).
pub struct MemoryBidiTransport {
    pub inbound: ManagedVec<[]u8>;
    pub outbound: ManagedVec<[]u8>;
    pub counters: TransportCounters;
    pub closed: bool;

    pub static fn init(): MemoryBidiTransport {
        return MemoryBidiTransport{
            inbound: ManagedVec<[]u8>.init(std.heap.page_allocator),
            outbound: ManagedVec<[]u8>.init(std.heap.page_allocator),
            counters: TransportCounters{},
            closed: false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.inbound.items.len) {
            unsafe { alloc.free(_.inbound.items[i]); }
            i += 1;
        }
        _.inbound.deinit();
        i = 0;
        while (i < _.outbound.items.len) {
            unsafe { alloc.free(_.outbound.items[i]); }
            i += 1;
        }
        _.outbound.deinit();
    }

    pub fn sendMessage(*_, alloc: std.mem.Allocator, payload: string): bool! {
        if (_.closed) return false;
        const copy = try unsafe { alloc.dupe(u8, payload) };
        if (_.outbound.capacity() == 0) _.outbound.alloc = alloc;
        try _.outbound.push(copy);
        _.counters.messagesSent += 1;
        _.counters.bytesSent += u64(payload.len);
        return true;
    }

    pub fn receiveMessage(*_, alloc: std.mem.Allocator, payload: string): bool! {
        if (_.closed) return false;
        const copy = try unsafe { alloc.dupe(u8, payload) };
        if (_.inbound.capacity() == 0) _.inbound.alloc = alloc;
        try _.inbound.push(copy);
        _.counters.messagesReceived += 1;
        _.counters.bytesReceived += u64(payload.len);
        return true;
    }

    pub fn popInbound(*_): ([]u8)? {
        if (_.inbound.items.len == 0) return null;
        return _.inbound.orderedRemove(0);
    }

    pub fn popOutbound(*_): ([]u8)? {
        if (_.outbound.items.len == 0) return null;
        return _.outbound.orderedRemove(0);
    }

    pub fn close(*_) {
        _.closed = true;
    }
}
