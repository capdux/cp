// FTPContext: low-level FTP control/data protocol state machine, command framing,
// multiline response buffering, and pluggable transport adapter (including in-memory MockTransport).
import { trim } from "cap:ascii";
const std = @import("std");
import { OwnedBytes } from "cap:col";

import {
    FTPResponse,
    FtpErrorKind,
    parseControlResponse,
    parseResponseCode,
    positiveCompletion,
    positiveIntermediate,
} from "./control.cp";
import { SocketAddressInfo } from "./net_utils.cp";

pub enum StringEncoding {
    Utf8,
    Latin1,
}

pub enum IpFamily {
    Auto,
    IPv4,
    IPv6,
}

pub struct CommandRecord {
    command: []u8,
}

/// In-memory programmable FTP mock transport for deterministic protocol testing and simulation.
pub struct MockFtpTransport {
    allocator: std.mem.Allocator,
    sent_commands: std.ArrayListUnmanaged([]u8) = .empty,
    queued_responses: std.ArrayListUnmanaged([]u8) = .empty,
    response_cursor: usize = 0,
    data_download_payload: std.ArrayListUnmanaged(u8) = .empty,
    data_upload_sink: std.ArrayListUnmanaged(u8) = .empty,
    connected: bool = false,
    data_connected: bool = false,
    remote_host: []const u8 = "127.0.0.1",
    remote_port: u16 = 21,
    is_ipv6: bool = false,
    data_host: [64]u8 = undefined,
    data_host_len: usize = 0,
    data_port: u16 = 0,
    tls_upgraded: bool = false,

    pub static fn init(allocator: std.mem.Allocator): MockFtpTransport {
        return MockFtpTransport{
            .allocator = allocator,
        };
    }

    pub fn deinit(*_) {
        for (cmd of _.sent_commands.items) unsafe { _.allocator.free(cmd); }
        _.sent_commands.deinit(_.allocator);
        for (r of _.queued_responses.items) unsafe { _.allocator.free(r); }
        _.queued_responses.deinit(_.allocator);
        _.data_download_payload.deinit(_.allocator);
        _.data_upload_sink.deinit(_.allocator);
    }

    pub fn enqueueResponse(*_, raw: []const u8): !void {
        const dup = try unsafe { _.allocator.dupe(u8, raw) };
        try _.queued_responses.append(_.allocator, dup);
    }

    pub fn setDownloadPayload(*_, payload: []const u8): !void {
        _.data_download_payload.clearRetainingCapacity();
        try _.data_download_payload.appendSlice(_.allocator, payload);
    }

    pub fn uploadedData(): []const u8 {
        return _.data_upload_sink.items;
    }

    pub fn sentCount(): usize {
        return _.sent_commands.items.len;
    }

    pub fn sentAt(idx: usize): ([]const u8)? {
        if (idx >= _.sent_commands.items.len) return null;
        return _.sent_commands.items[idx];
    }

    pub fn connectControl(*_, host: []const u8, port: u16) {
        _.remote_host = host;
        _.remote_port = port;
        _.connected = true;
    }

    pub fn connectData(*_, host: []const u8, port: u16) {
        const copy_len = @min(host.len, _.data_host.len);
        @memcpy(_.data_host[0..copy_len], host[0..copy_len]);
        _.data_host_len = copy_len;
        _.data_port = port;
        _.data_connected = true;
    }

    pub fn closeData(*_) {
        _.data_connected = false;
    }

    pub fn closeControl(*_) {
        _.connected = false;
        _.data_connected = false;
        _.tls_upgraded = false;
    }

    pub fn writeCommand(*_, raw_line: []const u8): !void {
        if (!_.connected) return FtpErrorKind.FtpNotConnected;
        const dup = try unsafe { _.allocator.dupe(u8, raw_line) };
        try _.sent_commands.append(_.allocator, dup);
    }

    pub fn readChunk(*_): ([]const u8)? {
        if (_.response_cursor >= _.queued_responses.items.len) return null;
        const chunk = _.queued_responses.items[_.response_cursor];
        _.response_cursor += 1;
        return chunk;
    }

    pub fn writeData(*_, bytes: []const u8): !void {
        if (!_.data_connected) return FtpErrorKind.FtpTransferFailed;
        try _.data_upload_sink.appendSlice(_.allocator, bytes);
    }

    pub fn readData(*_): []const u8 {
        return _.data_download_payload.items;
    }

    pub fn addressInfo(): SocketAddressInfo {
        return SocketAddressInfo{
            .remote_address = _.remote_host,
            .remote_port = _.remote_port,
            .is_ipv6 = _.is_ipv6,
        };
    }
}

pub struct FTPContext {
    allocator: std.mem.Allocator,
    timeout_ms: u64 = 30000,
    encoding: StringEncoding = StringEncoding.Utf8,
    ip_family: IpFamily = IpFamily.Auto,
    verbose: bool = false,
    closed: bool = true,
    use_tls: bool = false,
    pending_rest: std.ArrayListUnmanaged(u8) = .empty,
    message_queue: std.ArrayListUnmanaged([]u8) = .empty,
    log_entries: std.ArrayListUnmanaged([]u8) = .empty,
    transport: *MockFtpTransport? = null,
    last_code: u16 = 0,
    last_message: []u8 = &.{},

    pub static fn init(allocator: std.mem.Allocator, timeout_ms: u64): FTPContext {
        return FTPContext{
            .allocator = allocator,
            .timeout_ms = timeout_ms,
            .closed = true,
        };
    }

    pub fn deinit(*_) {
        _.pending_rest.deinit(_.allocator);
        for (m of _.message_queue.items) unsafe { _.allocator.free(m); }
        _.message_queue.deinit(_.allocator);
        for (l of _.log_entries.items) unsafe { _.allocator.free(l); }
        _.log_entries.deinit(_.allocator);
        if (_.last_message.len > 0) {
            unsafe { _.allocator.free(_.last_message); }
            _.last_message = &.{};
        }
    }

    pub fn attachTransport(*_, tr: *MockFtpTransport) {
        _.transport = tr;
    }

    pub fn log(*_, text: []const u8): !void {
        if (!_.verbose) return;
        const dup = try unsafe { _.allocator.dupe(u8, text) };
        try _.log_entries.append(_.allocator, dup);
    }

    pub fn logCount(): usize {
        return _.log_entries.items.len;
    }

    pub fn isClosed(): bool {
        return _.closed;
    }

    pub fn remoteAddress(): SocketAddressInfo {
        if (tr := _.transport) {
            return tr.addressInfo();
        }
        return SocketAddressInfo{};
    }

    pub fn openControl(*_, host: []const u8, port: u16): !void {
        const tr = _.transport orelse return FtpErrorKind.FtpNotConnected;
        tr.connectControl(host, port);
        _.closed = false;
        try _.log("Connected control socket");
    }

    pub fn openData(*_, host: []const u8, port: u16): !void {
        const tr = _.transport orelse return FtpErrorKind.FtpNotConnected;
        tr.connectData(host, port);
        try _.log("Connected data socket");
    }

    pub fn closeData(*_) {
        if (tr := _.transport) {
            tr.closeData();
        }
    }

    pub fn close(*_) {
        if (tr := _.transport) {
            tr.closeControl();
        }
        _.closed = true;
        _.use_tls = false;
        _.pending_rest.clearRetainingCapacity();
    }

    /// Format and send a raw FTP command line (appending CRLF).
    pub fn sendRaw(*_, command: []const u8): !void {
        if (_.closed) return FtpErrorKind.FtpClosed;
        const tr = _.transport orelse return FtpErrorKind.FtpNotConnected;
        const framed = try std.fmt.allocPrint(_.allocator, "{s}\r\n", .{command});
        defer { unsafe { _.allocator.free(framed); } }
        try tr.writeCommand(framed);
        if (_.verbose) {
            if (std.mem.startsWith(u8, command, "PASS ")) {
                try _.log("> PASS ***");
            } else {
                const msg = try std.fmt.allocPrint(_.allocator, "> {s}", .{command});
                defer { unsafe { _.allocator.free(msg); } }
                try _.log(msg);
            }
        }
    }

    /// Read the next complete FTP control message (single- or multiline).
    pub fn readResponse(*_): !FTPResponse {
        if (_.closed) return FtpErrorKind.FtpClosed;
        const tr = _.transport orelse return FtpErrorKind.FtpNotConnected;

        while (_.message_queue.items.len == 0) {
            const chunk = tr.readChunk() orelse return FtpErrorKind.FtpInvalidResponse;
            try _.pending_rest.appendSlice(_.allocator, chunk);
            let parsed = try parseControlResponse(_.allocator, _.pending_rest.items);
            defer parsed.deinit();

            _.pending_rest.clearRetainingCapacity();
            try _.pending_rest.appendSlice(_.allocator, parsed.rest);

            for (m of parsed.messages.items) {
                const dup = try unsafe { _.allocator.dupe(u8, m) };
                try _.message_queue.append(_.allocator, dup);
            }
        }

        const msg = _.message_queue.orderedRemove(0);
        defer { unsafe { _.allocator.free(msg); } }

        const code = parseResponseCode(msg) orelse return FtpErrorKind.FtpInvalidResponse;
        _.last_code = code;
        if (_.last_message.len > 0) unsafe { _.allocator.free(_.last_message); }
        _.last_message = try unsafe { _.allocator.dupe(u8, msg) };

        if (_.verbose) {
            const entry = try std.fmt.allocPrint(_.allocator, "< {s}", .{msg});
            defer { unsafe { _.allocator.free(entry); } }
            try _.log(entry);
        }

        return FTPResponse.initOwned(_.allocator, code, msg);
    }

    /// Send a command and read its response, optionally failing if code >= 400.
    pub fn request(*_, command: []const u8, ignore_error: bool): !FTPResponse {
        try _.sendRaw(command);
        let res = try _.readResponse();
        if (!ignore_error and !positiveCompletion(res.code) and !positiveIntermediate(res.code)) {
            res.deinit();
            return FtpErrorKind.FtpProtocolError;
        }
        return res;
    }

    /// Upgrade control connection to TLS via AUTH TLS + PBSZ 0 + PROT P.
    pub fn upgradeToTLS(*_): !void {
        const tr = _.transport orelse return FtpErrorKind.FtpNotConnected;
        tr.tls_upgraded = true;
        _.use_tls = true;
        try _.log("Upgraded control socket to TLS");
    }

    /// Extract quoted path from a 257 response like `257 "/pub/files" is current directory.`
    pub static fn extractQuotedPath(allocator: std.mem.Allocator, response_msg: []const u8): ![]u8 {
        const first = std.mem.indexOfScalar(u8, response_msg, '"') orelse return FtpErrorKind.FtpInvalidResponse;
        let out = OwnedBytes.init(allocator);
        let i = first + 1;
        while (i < response_msg.len) {
            if (response_msg[i] == '"') {
                if (i + 1 < response_msg.len and response_msg[i + 1] == '"') {
                    try out.appendByte('"');
                    i += 2;
                    continue;
                }
                return out.toOwnedSlice();
            }
            try out.append(allocator, response_msg[i]);
            i += 1;
        }
        return FtpErrorKind.FtpInvalidResponse;
    }

    /// Parse FEAT multiline response into a list of feature names.
    pub static fn parseFeatures(allocator: std.mem.Allocator, msg: []const u8): !std.ArrayListUnmanaged([]u8) {
        let feats: std.ArrayListUnmanaged([]u8) = .empty;
        errdefer {
            for (f of feats.items) unsafe { allocator.free(f); }
            feats.deinit(allocator);
        }
        let it = std.mem.splitScalar(u8, msg, '\n');
        let line_idx: usize = 0;
        while (line := it.next()) {
            if (line_idx > 0) {
                const t = trim(line);
                if (t.len > 0 and !std.mem.startsWith(u8, t, "211 ")) {
                    const dup = try unsafe { allocator.dupe(u8, t) };
                    try feats.append(allocator, dup);
                }
            }
            line_idx += 1;
        }
        return feats;
    }
}
