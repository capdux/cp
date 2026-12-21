// Git long-running filter process protocol v2 (pkt-line framing, handshake, client & server).
// Mirrors crates.io/gix-filter/src/driver/process/{mod,client,server}.rs.

const std = @import("std");

import { ManagedVec } from "cap:col";

/// Maximum payload bytes in a single Git pkt-line frame (`65520 - 4`).
pub const MAX_PKT_DATA_LEN: usize = 65516;

/// Pkt-line frame kind.
pub enum PacketKind: u8 {
    data,
    flush,
    delimiter,
    response_end,
}

/// Decoded pkt-line frame.
pub struct PacketFrame {
    kind: PacketKind,
    data: []const u8,
}

/// Write a `0000` flush packet into `out`.
pub fn writeFlushPkt(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
    try out.appendSlice(alloc, "0000");
}

/// Write a single pkt-line data frame (4-digit lowercase hex total length + payload) into `out`.
pub fn writeDataPkt(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), payload: []const u8): !void {
    let ofs: usize = 0;
    if (payload.len == 0) {
        try out.appendSlice(alloc, "0004");
        return;
    }
    while (ofs < payload.len) {
        const chunk_len = @min(payload.len - ofs, MAX_PKT_DATA_LEN);
        const total_len: usize = chunk_len + 4;
        let hdr: [4]u8 = undefined;
        * = std.fmt.bufPrint(&hdr, "{x:0>4}", .{total_len}) catch return error.PktEncodeError;
        try out.appendSlice(alloc, &hdr);
        try out.appendSlice(alloc, payload[ofs .. ofs + chunk_len]);
        ofs += chunk_len;
    }
}

/// Write a text line (`line` + `\n`) as a pkt-line frame.
pub fn writeTextPkt(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), line: []const u8): !void {
    const total_len: usize = line.len + 5;
    if (line.len + 1 > MAX_PKT_DATA_LEN) return error.PktTooLong;
    let hdr: [4]u8 = undefined;
    * = std.fmt.bufPrint(&hdr, "{x:0>4}", .{total_len}) catch return error.PktEncodeError;
    try out.appendSlice(alloc, &hdr);
    try out.appendSlice(alloc, line);
    try out.append(alloc, '\n');
}

/// Write a `key=value\n` header line as a pkt-line frame.
pub fn writeKeyValuePkt(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    key: []const u8,
    value: []const u8,
): !void {
    const line = try std.fmt.allocPrint(alloc, "{s}={s}", .{ key, value });
    defer { unsafe { alloc.free(line); } }
    try writeTextPkt(alloc, out, line);
}

fn hexDigitVal(c: u8): u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return null;
}

/// Streaming pkt-line reader over a byte slice.
pub struct PacketReader {
    buf: []const u8,
    pos: usize,

    pub static fn init(data: []const u8): PacketReader {
        return PacketReader { buf: data, pos: 0 };
    }

    pub fn remaining(): usize {
        return _.buf.len - _.pos;
    }

    /// Read the next pkt-line frame, or `null` at EOF.
    pub fn next(*_): !PacketFrame? {
        if (_.pos >= _.buf.len) return null;
        if (_.pos + 4 > _.buf.len) return error.TruncatedPacketHeader;

        const d0 = hexDigitVal(_.buf[_.pos]) orelse return error.InvalidPacketLength;
        const d1 = hexDigitVal(_.buf[_.pos + 1]) orelse return error.InvalidPacketLength;
        const d2 = hexDigitVal(_.buf[_.pos + 2]) orelse return error.InvalidPacketLength;
        const d3 = hexDigitVal(_.buf[_.pos + 3]) orelse return error.InvalidPacketLength;
        const pkt_len: usize = (@as(usize, d0) << 12) | (@as(usize, d1) << 8) | (@as(usize, d2) << 4) | @as(usize, d3);
        _.pos += 4;

        if (pkt_len == 0) return PacketFrame { kind: PacketKind.flush, data: "" };
        if (pkt_len == 1) return PacketFrame { kind: PacketKind.delimiter, data: "" };
        if (pkt_len == 2) return PacketFrame { kind: PacketKind.response_end, data: "" };
        if (pkt_len < 4) return error.InvalidPacketLength;

        const data_len = pkt_len - 4;
        if (_.pos + data_len > _.buf.len) return error.TruncatedPacketPayload;
        const slice = _.buf[_.pos .. _.pos + data_len];
        _.pos += data_len;
        return PacketFrame { kind: PacketKind.data, data: slice };
    }

    /// Read all data frames until a flush (`0000`) packet, concatenating payloads into `out`.
    pub fn readUntilFlush(*_, alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        while (frame := try _.next()) {
            if (frame.kind == PacketKind.flush) return;
            if (frame.kind == PacketKind.data) {
                try out.appendSlice(alloc, frame.data);
            }
        }
        return error.UnexpectedEofBeforeFlush;
    }
}

/// Strip a single trailing `\n` from a pkt-line text frame.
pub fn trimTrailingNewline(line: []const u8): []const u8 {
    if (line.len > 0 && line[line.len - 1] == '\n') return line[0 .. line.len - 1];
    return line;
}

/// Status returned by a Git filter process v2 server.
pub enum ProcessStatus: u8 {
    success,
    abort,
    error_status,
    delayed,
    unknown,

    pub static fn parse(value: []const u8): ProcessStatus {
        if (std.mem.eql(u8, value, "success")) return ProcessStatus.success;
        if (std.mem.eql(u8, value, "abort")) return ProcessStatus.abort;
        if (std.mem.eql(u8, value, "error")) return ProcessStatus.error_status;
        if (std.mem.eql(u8, value, "delayed")) return ProcessStatus.delayed;
        return ProcessStatus.unknown;
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .success => "success",
            .abort => "abort",
            .error_status => "error",
            .delayed => "delayed",
            .unknown => "unknown",
        };
    }

    pub fn isSuccess(): bool {
        return _ == ProcessStatus.success;
    }

    pub fn isDelayed(): bool {
        return _ == ProcessStatus.delayed;
    }
}

/// Negotiated capabilities of a long-running filter process.
pub struct Capabilities {
    clean: bool,
    smudge: bool,
    delay: bool,

    pub static fn none(): Capabilities {
        return Capabilities { clean: false, smudge: false, delay: false };
    }

    pub static fn all(): Capabilities {
        return Capabilities { clean: true, smudge: true, delay: true };
    }

    pub fn supports(cap_name: []const u8): bool {
        if (std.mem.eql(u8, cap_name, "clean")) return _.clean;
        if (std.mem.eql(u8, cap_name, "smudge")) return _.smudge;
        if (std.mem.eql(u8, cap_name, "delay")) return _.delay;
        return false;
    }

    pub fn setFromName(*_, cap_name: []const u8) {
        if (std.mem.eql(u8, cap_name, "clean")) _.clean = true;
        if (std.mem.eql(u8, cap_name, "smudge")) _.smudge = true;
        if (std.mem.eql(u8, cap_name, "delay")) _.delay = true;
    }

    pub fn intersect(other: Capabilities): Capabilities {
        return Capabilities {
            clean: _.clean && other.clean,
            smudge: _.smudge && other.smudge,
            delay: _.delay && other.delay,
        };
    }
}

/// Key-value metadata pair sent in a filter process request/response header block.
pub struct HeaderPair {
    key: []u8,
    value: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.key); }
        unsafe { alloc.free(_.value); }
    }
}

/// Parsed filter process request sent from client to server.
pub struct ProcessRequest {
    command: []u8,
    pathname: ([]u8)?,
    can_delay: bool,
    ref_name: ([]u8)?,
    treeish: ([]u8)?,
    blob: ([]u8)?,
    payload: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.command); }
        if (v := _.pathname) unsafe { alloc.free(v); }
        if (v := _.ref_name) unsafe { alloc.free(v); }
        if (v := _.treeish) unsafe { alloc.free(v); }
        if (v := _.blob) unsafe { alloc.free(v); }
        unsafe { alloc.free(_.payload); }
    }
}

/// Parsed filter process response returned from server to client.
pub struct ProcessResponse {
    status: ProcessStatus,
    final_status: ProcessStatus,
    payload: []u8,
    available_pathnames: std.ArrayListUnmanaged([]u8),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.payload); }
        for (p of _.available_pathnames.items) unsafe { alloc.free(p); }
        _.available_pathnames.deinit(alloc);
    }

    pub fn effectiveStatus(): ProcessStatus {
        return if (_.final_status != ProcessStatus.unknown) _.final_status else _.status;
    }
}

/// Encode client-side protocol v2 handshake (`git-filter-client`, `version=2`, flush, capabilities, flush).
pub fn encodeClientHandshake(
    alloc: std.mem.Allocator,
    desired: Capabilities,
    out: *std.ArrayListUnmanaged(u8),
): !void {
    try writeTextPkt(alloc, out, "git-filter-client");
    try writeTextPkt(alloc, out, "version=2");
    try writeFlushPkt(alloc, out);
    if (desired.clean) try writeTextPkt(alloc, out, "capability=clean");
    if (desired.smudge) try writeTextPkt(alloc, out, "capability=smudge");
    if (desired.delay) try writeTextPkt(alloc, out, "capability=delay");
    try writeFlushPkt(alloc, out);
}

/// Encode server-side protocol v2 handshake response (`git-filter-server`, `version=2`, flush, capabilities, flush).
pub fn encodeServerHandshake(
    alloc: std.mem.Allocator,
    supported: Capabilities,
    out: *std.ArrayListUnmanaged(u8),
): !void {
    try writeTextPkt(alloc, out, "git-filter-server");
    try writeTextPkt(alloc, out, "version=2");
    try writeFlushPkt(alloc, out);
    if (supported.clean) try writeTextPkt(alloc, out, "capability=clean");
    if (supported.smudge) try writeTextPkt(alloc, out, "capability=smudge");
    if (supported.delay) try writeTextPkt(alloc, out, "capability=delay");
    try writeFlushPkt(alloc, out);
}

/// Parse and validate a handshake block (`expected_welcome` = `"git-filter-client"` or `"git-filter-server"`).
pub fn decodeHandshake(reader: *PacketReader, expected_welcome: []const u8): !Capabilities {
    let saw_welcome = false;
    let saw_version2 = false;
    while (frame := try reader.next()) {
        if (frame.kind == PacketKind.flush) break;
        if (frame.kind != PacketKind.data) continue;
        const line = trimTrailingNewline(frame.data);
        if (std.mem.eql(u8, line, expected_welcome)) {
            saw_welcome = true;
        } else if (std.mem.eql(u8, line, "version=2")) {
            saw_version2 = true;
        }
    }
    if (!saw_welcome || !saw_version2) return error.HandshakeFailed;

    let caps = Capabilities.none();
    while (frame := try reader.next()) {
        if (frame.kind == PacketKind.flush) break;
        if (frame.kind != PacketKind.data) continue;
        const line = trimTrailingNewline(frame.data);
        if (std.mem.startsWith(u8, line, "capability=")) {
            caps.setFromName(line[11..]);
        }
    }
    return caps;
}

/// Encode a client filter command request into pkt-line wire format.
pub fn encodeProcessRequest(
    alloc: std.mem.Allocator,
    command: []const u8,
    pathname: ([]const u8)?,
    can_delay: bool,
    ref_name: ([]const u8)?,
    treeish: ([]const u8)?,
    blob: ([]const u8)?,
    payload: []const u8,
    out: *std.ArrayListUnmanaged(u8),
): !void {
    try writeKeyValuePkt(alloc, out, "command", command);
    if (p := pathname) try writeKeyValuePkt(alloc, out, "pathname", p);
    if (can_delay) try writeKeyValuePkt(alloc, out, "can-delay", "1");
    if (r := ref_name) try writeKeyValuePkt(alloc, out, "ref", r);
    if (t := treeish) try writeKeyValuePkt(alloc, out, "treeish", t);
    if (b := blob) try writeKeyValuePkt(alloc, out, "blob", b);
    try writeFlushPkt(alloc, out);

    if (!std.mem.eql(u8, command, "list_available_blobs")) {
        if (payload.len > 0) {
            try writeDataPkt(alloc, out, payload);
        }
        try writeFlushPkt(alloc, out);
    }
}

/// Decode a client filter command request from pkt-line wire format.
pub fn decodeProcessRequest(alloc: std.mem.Allocator, reader: *PacketReader): !ProcessRequest? {
    let command: ([]u8)? = null;
    let pathname: ([]u8)? = null;
    let can_delay = false;
    let ref_name: ([]u8)? = null;
    let treeish: ([]u8)? = null;
    let blob: ([]u8)? = null;
    errdefer {
        if (v := command) unsafe { alloc.free(v); }
        if (v := pathname) unsafe { alloc.free(v); }
        if (v := ref_name) unsafe { alloc.free(v); }
        if (v := treeish) unsafe { alloc.free(v); }
        if (v := blob) unsafe { alloc.free(v); }
    }

    let got_any = false;
    while (frame := try reader.next()) {
        if (frame.kind == PacketKind.flush) break;
        if (frame.kind != PacketKind.data) continue;
        got_any = true;
        const line = trimTrailingNewline(frame.data);
        if (eq := std.mem.indexOfScalar(u8, line, '=')) {
            const k = line[0..eq];
            const v = line[eq + 1 ..];
            if (std.mem.eql(u8, k, "command")) {
                if (old := command) unsafe { alloc.free(old); }
                command = try unsafe { alloc.dupe(u8, v) };
            } else if (std.mem.eql(u8, k, "pathname")) {
                if (old := pathname) unsafe { alloc.free(old); }
                pathname = try unsafe { alloc.dupe(u8, v) };
            } else if (std.mem.eql(u8, k, "can-delay")) {
                can_delay = std.mem.eql(u8, v, "1");
            } else if (std.mem.eql(u8, k, "ref")) {
                if (old := ref_name) unsafe { alloc.free(old); }
                ref_name = try unsafe { alloc.dupe(u8, v) };
            } else if (std.mem.eql(u8, k, "treeish")) {
                if (old := treeish) unsafe { alloc.free(old); }
                treeish = try unsafe { alloc.dupe(u8, v) };
            } else if (std.mem.eql(u8, k, "blob")) {
                if (old := blob) unsafe { alloc.free(old); }
                blob = try unsafe { alloc.dupe(u8, v) };
            }
        }
    }
    if (!got_any) return null;
    const cmd = command orelse return error.MissingCommandHeader;

    let payload_buf = std.ArrayListUnmanaged(u8).empty;
    errdefer payload_buf.deinit(alloc);
    if (!std.mem.eql(u8, cmd, "list_available_blobs")) {
        try reader.readUntilFlush(alloc, &payload_buf);
    }

    return ProcessRequest {
        command: cmd,
        pathname: pathname,
        can_delay: can_delay,
        ref_name: ref_name,
        treeish: treeish,
        blob: blob,
        payload: try payload_buf.toOwnedSlice(alloc),
    };
}

/// Encode a server filter response into pkt-line wire format.
pub fn encodeProcessResponse(
    alloc: std.mem.Allocator,
    status: ProcessStatus,
    payload: []const u8,
    final_status: ProcessStatus?,
    available_pathnames: []const []const u8,
    out: *std.ArrayListUnmanaged(u8),
): !void {
    for (p of available_pathnames) {
        try writeKeyValuePkt(alloc, out, "pathname", p);
    }
    try writeKeyValuePkt(alloc, out, "status", status.asStr());
    try writeFlushPkt(alloc, out);

    if (status == ProcessStatus.success && available_pathnames.len == 0) {
        if (payload.len > 0) {
            try writeDataPkt(alloc, out, payload);
        }
        try writeFlushPkt(alloc, out);
        if (fs := final_status) {
            try writeKeyValuePkt(alloc, out, "status", fs.asStr());
        }
        try writeFlushPkt(alloc, out);
    }
}

/// Decode a server filter response from pkt-line wire format.
pub fn decodeProcessResponse(
    alloc: std.mem.Allocator,
    reader: *PacketReader,
    is_list_available: bool,
): !ProcessResponse {
    let status = ProcessStatus.unknown;
    let paths = ManagedVec<[]u8>.init(alloc);
    errdefer {
        for (p of paths.items) unsafe { alloc.free(p); }
        paths.deinit();
    }

    while (frame := try reader.next()) {
        if (frame.kind == PacketKind.flush) break;
        if (frame.kind != PacketKind.data) continue;
        const line = trimTrailingNewline(frame.data);
        if (eq := std.mem.indexOfScalar(u8, line, '=')) {
            const k = line[0..eq];
            const v = line[eq + 1 ..];
            if (std.mem.eql(u8, k, "status")) {
                status = ProcessStatus.parse(v);
            } else if (std.mem.eql(u8, k, "pathname")) {
                try paths.push(try unsafe { alloc.dupe(u8, v) });
            }
        }
    }

    let payload_buf = std.ArrayListUnmanaged(u8).empty;
    errdefer payload_buf.deinit(alloc);
    let final_status = ProcessStatus.unknown;

    if (!is_list_available && status == ProcessStatus.success) {
        try reader.readUntilFlush(alloc, &payload_buf);
        while (frame := try reader.next()) {
            if (frame.kind == PacketKind.flush) break;
            if (frame.kind != PacketKind.data) continue;
            const line = trimTrailingNewline(frame.data);
            if (std.mem.startsWith(u8, line, "status=")) {
                final_status = ProcessStatus.parse(line[7..]);
            }
        }
    }

    return ProcessResponse {
        status: status,
        final_status: final_status,
        payload: try payload_buf.toOwnedSlice(alloc),
        available_pathnames: paths,
    };
}

/// Stateful in-memory Git filter process protocol v2 server.
/// Mirrors `crates.io/gix-filter/src/driver/process/server.rs`.
pub struct ProcessServer {
    alloc: std.mem.Allocator,
    supported: Capabilities,
    negotiated: Capabilities,
    handshake_completed: bool,
    requests_handled: usize,
    delayed_queue: std.ArrayListUnmanaged(HeaderPair),

    pub static fn init(alloc: std.mem.Allocator, supported: Capabilities): ProcessServer {
        return ProcessServer {
            alloc: alloc,
            supported: supported,
            negotiated: Capabilities.none(),
            handshake_completed: false,
            requests_handled: 0,
            delayed_queue: std.ArrayListUnmanaged(HeaderPair).empty,
        };
    }

    pub fn deinit(*_) {
        for (*item of _.delayed_queue.items) item.deinit(_.alloc);
        _.delayed_queue.deinit(_.alloc);
    }

    pub fn negotiatedCapabilities(): Capabilities {
        return _.negotiated;
    }

    pub fn isHandshakeCompleted(): bool {
        return _.handshake_completed;
    }

    pub fn requestsHandled(): usize {
        return _.requests_handled;
    }

    /// Perform server-side protocol v2 handshake given `client_wire` bytes, writing server response to `out`.
    pub fn handshake(*_, client_wire: []const u8, out: *std.ArrayListUnmanaged(u8)): !Capabilities {
        let reader = PacketReader.init(client_wire);
        const client_caps = try decodeHandshake(&reader, "git-filter-client");
        _.negotiated = _.supported.intersect(client_caps);
        _.handshake_completed = true;
        out.clearRetainingCapacity();
        try encodeServerHandshake(_.alloc, _.negotiated, out);
        return _.negotiated;
    }

    /// Enqueue a ready delayed blob (pathname -> payload) so `list_available_blobs` and subsequent fetch can serve it.
    pub fn enqueueDelayedResult(*_, pathname: []const u8, payload: []const u8): !void {
        try _.delayed_queue.append(_.alloc, HeaderPair {
            key: try unsafe { _.alloc.dupe(u8, pathname) },
            value: try unsafe { _.alloc.dupe(u8, payload) },
        });
    }

    /// Handle a single wire-encoded `ProcessRequest` and write the wire-encoded `ProcessResponse` into `out`.
    pub fn handleRequestWire(
        *_,
        request_wire: []const u8,
        out: *std.ArrayListUnmanaged(u8),
        transform_fn: (*const fn (alloc: std.mem.Allocator, command: []const u8, pathname: []const u8, payload: []const u8) anyerror!([]u8)?)?,
    ): !bool {
        if (!_.handshake_completed) return error.HandshakeNotCompleted;
        let reader = PacketReader.init(request_wire);
        const req_opt = try decodeProcessRequest(_.alloc, &reader);
        if (req_opt == null) return false;
        let req = req_opt.?;
        defer req.deinit(_.alloc);

        _.requests_handled += 1;
        out.clearRetainingCapacity();

        if (std.mem.eql(u8, req.command, "list_available_blobs")) {
            let names = std.ArrayListUnmanaged([]const u8).empty;
            defer names.deinit(_.alloc);
            for (item of _.delayed_queue.items) {
                try names.append(_.alloc, item.key);
            }
            try encodeProcessResponse(_.alloc, ProcessStatus.success, "", null, names.items, out);
            return true;
        }

        const path = req.pathname orelse "";
        // Check if this request is fetching an already-queued delayed blob.
        let qi: usize = 0;
        while (qi < _.delayed_queue.items.len) {
            if (std.mem.eql(u8, _.delayed_queue.items[qi].key, path)) {
                let entry = _.delayed_queue.orderedRemove(qi);
                defer entry.deinit(_.alloc);
                try encodeProcessResponse(_.alloc, ProcessStatus.success, entry.value, ProcessStatus.success, &.{}, out);
                return true;
            }
            qi += 1;
        }

        if (tf := transform_fn) {
            const res_opt = tf(_.alloc, req.command, path, req.payload) catch {
                try encodeProcessResponse(_.alloc, ProcessStatus.error_status, "", null, &.{}, out);
                return true;
            };
            if (res_bytes := res_opt) {
                defer { unsafe { _.alloc.free(res_bytes); } }
                try encodeProcessResponse(_.alloc, ProcessStatus.success, res_bytes, ProcessStatus.success, &.{}, out);
            } else if (req.can_delay && _.negotiated.delay) {
                try encodeProcessResponse(_.alloc, ProcessStatus.delayed, "", null, &.{}, out);
            } else {
                try encodeProcessResponse(_.alloc, ProcessStatus.abort, "", null, &.{}, out);
            }
        } else {
            // Echo passthrough when no custom transform is provided.
            try encodeProcessResponse(_.alloc, ProcessStatus.success, req.payload, ProcessStatus.success, &.{}, out);
        }
        return true;
    }
}

/// Stateful Git filter process protocol v2 client pairing with a `ProcessServer` or wire transport.
/// Mirrors `crates.io/gix-filter/src/driver/process/client.rs`.
pub struct ProcessClient {
    alloc: std.mem.Allocator,
    desired: Capabilities,
    negotiated: Capabilities,
    connected: bool,
    invocations: usize,

    pub static fn init(alloc: std.mem.Allocator, desired: Capabilities): ProcessClient {
        return ProcessClient {
            alloc: alloc,
            desired: desired,
            negotiated: Capabilities.none(),
            connected: false,
            invocations: 0,
        };
    }

    pub fn capabilities(): Capabilities {
        return _.negotiated;
    }

    pub fn isConnected(): bool {
        return _.connected;
    }

    /// Perform protocol v2 handshake directly against a `ProcessServer`.
    pub fn handshakeWithServer(*_, server: *ProcessServer): !Capabilities {
        let client_wire = std.ArrayListUnmanaged(u8).empty;
        defer client_wire.deinit(_.alloc);
        try encodeClientHandshake(_.alloc, _.desired, &client_wire);

        let server_wire = std.ArrayListUnmanaged(u8).empty;
        defer server_wire.deinit(_.alloc);
        * = try server.handshake(client_wire.items, &server_wire);

        let reader = PacketReader.init(server_wire.items);
        _.negotiated = try decodeHandshake(&reader, "git-filter-server");
        _.connected = true;
        return _.negotiated;
    }

    /// Invoke a command (`clean` / `smudge`) against `server` over pkt-line framing.
    pub fn invokeOnServer(
        *_,
        server: *ProcessServer,
        command: []const u8,
        pathname: []const u8,
        can_delay: bool,
        payload: []const u8,
        transform_fn: (*const fn (alloc: std.mem.Allocator, command: []const u8, pathname: []const u8, payload: []const u8) anyerror!([]u8)?)?,
    ): !ProcessResponse {
        if (!_.connected) return error.ClientNotConnected;
        _.invocations += 1;

        let req_wire = std.ArrayListUnmanaged(u8).empty;
        defer req_wire.deinit(_.alloc);
        try encodeProcessRequest(_.alloc, command, pathname, can_delay, null, null, null, payload, &req_wire);

        let resp_wire = std.ArrayListUnmanaged(u8).empty;
        defer resp_wire.deinit(_.alloc);
        * = try server.handleRequestWire(req_wire.items, &resp_wire, transform_fn);

        let reader = PacketReader.init(resp_wire.items);
        return decodeProcessResponse(_.alloc, &reader, false);
    }

    /// Query `list_available_blobs` from `server` over pkt-line framing.
    pub fn listAvailableBlobsOnServer(*_, server: *ProcessServer): !ProcessResponse {
        if (!_.connected) return error.ClientNotConnected;
        let req_wire = std.ArrayListUnmanaged(u8).empty;
        defer req_wire.deinit(_.alloc);
        try encodeProcessRequest(_.alloc, "list_available_blobs", null, false, null, null, null, "", &req_wire);

        let resp_wire = std.ArrayListUnmanaged(u8).empty;
        defer resp_wire.deinit(_.alloc);
        * = try server.handleRequestWire(req_wire.items, &resp_wire, null);

        let reader = PacketReader.init(resp_wire.items);
        return decodeProcessResponse(_.alloc, &reader, true);
    }

    pub fn close(*_) {
        _.connected = false;
    }
}
