// uds_windows::stdnet::iocp — IOCP completion queue, scatter/gather WSABUF I/O, and AF_UNIX peer diagnostics
const std = @import("std");
import { SocketAddr, UdsError } from "./addr.cp";
import { UnixStream } from "./net.cp";
import { Overlapped, WsaBuf } from "./ext.cp";

/// Win32 IOCP completion packet (`OVERLAPPED_ENTRY`).
pub struct CompletionPacket {
    pub completion_key: usize,
    pub bytes_transferred: usize,
    pub status_code: u32,
    pub operation_id: u64,
    pub is_error: bool,

    pub static fn success(key: usize, op_id: u64, bytes: usize): CompletionPacket {
        return .{
            .completion_key = key,
            .bytes_transferred = bytes,
            .status_code = 0,
            .operation_id = op_id,
            .is_error = false,
        };
    }

    pub static fn failure(key: usize, op_id: u64, code: u32): CompletionPacket {
        return .{
            .completion_key = key,
            .bytes_transferred = 0,
            .status_code = code,
            .operation_id = op_id,
            .is_error = true,
        };
    }

    pub fn succeeded(): bool {
        return !_.is_error and _.status_code == 0;
    }
}

/// Portable Windows I/O Completion Port (IOCP) event queue for overlapped AF_UNIX operations.
pub struct IocpQueue {
    pub packets: std.ArrayList(CompletionPacket),
    pub max_concurrency: u32,
    pub total_posted: u64,
    pub total_dequeued: u64,
    pub closed: bool,

    pub static fn create(max_concurrency: u32): IocpQueue {
        return .{
            .packets = .empty,
            .max_concurrency = max_concurrency,
            .total_posted = 0,
            .total_dequeued = 0,
            .closed = false,
        };
    }

    pub fn post(*_, allocator: std.mem.Allocator, pkt: CompletionPacket): !void {
        if (_.closed) return UdsError.AlreadyClosed;
        try _.packets.append(allocator, pkt);
        _.total_posted += 1;
    }

    pub fn postOverlapped(*_, allocator: std.mem.Allocator, key: usize, op_id: u64, ov: Overlapped): !void {
        const pkt = if (ov.status_code == 0)
            CompletionPacket.success(key, op_id, ov.bytes_transferred)
        else
            CompletionPacket.failure(key, op_id, ov.status_code);
        try _.post(allocator, pkt);
    }

    pub fn poll(*_): CompletionPacket? {
        if (_.packets.items.len == 0) return null;
        _.total_dequeued += 1;
        return _.packets.orderedRemove(0);
    }

    pub fn pollBatch(*_, dst: []CompletionPacket): usize {
        let count: usize = 0;
        while (count < dst.len and _.packets.items.len > 0) {
            dst[count] = _.packets.orderedRemove(0);
            _.total_dequeued += 1;
            count += 1;
        }
        return count;
    }

    pub fn pendingCount(): usize {
        return _.packets.items.len;
    }

    pub fn close(*_, allocator: std.mem.Allocator) {
        _.closed = true;
        _.packets.deinit(allocator);
    }
}

/// Scatter-gather vectored writer mirroring WinSock `WSASend` over `[]const WsaBuf`.
pub struct ScatterGatherWriter {
    pub buffers: std.ArrayList(WsaBuf),
    pub total_bytes_queued: usize,

    pub static fn init(): ScatterGatherWriter {
        return .{
            .buffers = .empty,
            .total_bytes_queued = 0,
        };
    }

    pub fn pushSlice(*_, allocator: std.mem.Allocator, slice: []const u8): !void {
        if (slice.len == 0) return;
        try _.buffers.append(allocator, WsaBuf.fromSlice(slice));
        _.total_bytes_queued += slice.len;
    }

    pub fn sendTo(*_, allocator: std.mem.Allocator, stream: *UnixStream): !usize {
        let written: usize = 0;
        for (wb of _.buffers.items) {
            const n = try stream.write(allocator, wb.data);
            written += n;
        }
        _.buffers.clearRetainingCapacity();
        _.total_bytes_queued = 0;
        return written;
    }

    pub fn bufferCount(): usize {
        return _.buffers.items.len;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.buffers.deinit(allocator);
    }
}

/// Cumulative I/O telemetry snapshot for a `UnixStream` or `UnixListener`.
pub struct SocketMetrics {
    pub bytes_sent: u64 = 0,
    pub bytes_received: u64 = 0,
    pub send_ops: u64 = 0,
    pub recv_ops: u64 = 0,
    pub would_block_events: u64 = 0,
    pub overlapped_pending_events: u64 = 0,

    pub static fn zero(): SocketMetrics {
        return .{};
    }

    pub fn recordSend(*_, bytes: usize) {
        _.bytes_sent += @as(u64, bytes);
        _.send_ops += 1;
    }

    pub fn recordRecv(*_, bytes: usize) {
        _.bytes_received += @as(u64, bytes);
        _.recv_ops += 1;
    }

    pub fn recordWouldBlock(*_) {
        _.would_block_events += 1;
    }

    pub fn recordOverlappedPending(*_) {
        _.overlapped_pending_events += 1;
    }

    pub fn totalBytes(): u64 {
        return _.bytes_sent + _.bytes_received;
    }

    pub fn formatSummary(allocator: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(
            allocator,
            "tx={d}B({d} ops) rx={d}B({d} ops) eagain={d} pending={d}",
            .{ _.bytes_sent, _.send_ops, _.bytes_received, _.recv_ops, _.would_block_events, _.overlapped_pending_events },
        );
    }
}

/// Windows `SIO_AF_UNIX_GETPEERPID` peer credential metadata.
pub struct PeerProcessInfo {
    pub pid: u32,
    pub has_pid: bool,
    pub remote_addr: SocketAddr,

    pub static fn unknown(): PeerProcessInfo {
        return .{
            .pid = 0,
            .has_pid = false,
            .remote_addr = SocketAddr.unnamed(),
        };
    }

    pub static fn withPid(pid: u32, remote_addr: SocketAddr): PeerProcessInfo {
        return .{
            .pid = pid,
            .has_pid = true,
            .remote_addr = remote_addr,
        };
    }

    pub fn isKnown(): bool {
        return _.has_pid;
    }
}

/// Helper to validate that a Windows AF_UNIX filesystem socket path does not exceed
/// Win32 `UNIX_PATH_MAX` and contains no forbidden Win32 filename characters (`*`, `?`, `"`, `<`, `>`, `|`).
pub fn validateWindowsUdsPath(path: []const u8): !void {
    if (path.len == 0) return UdsError.InvalidPath;
    if (path.len >= 108) return UdsError.PathTooLong;
    for (ch of path) {
        if (ch == 0 or ch == '*' or ch == '?' or ch == '"' or ch == '<' or ch == '>' or ch == '|') {
            return UdsError.InvalidPath;
        }
    }
}

/// Join a directory prefix and socket filename into a validated `SocketAddr`.
pub fn buildSocketAddrInDir(allocator: std.mem.Allocator, dir: []const u8, file_name: []const u8): !SocketAddr {
    const trimmed = std.mem.trimEnd(u8, dir, "/\\");
    const full = try std.fmt.allocPrint(allocator, "{s}/{s}", .{ trimmed, file_name });
    defer { unsafe { allocator.free(full); } }
    try validateWindowsUdsPath(full);
    return try SocketAddr.fromPath(full);
}

/// Perform a framed length-prefixed (`u32` little-endian) write over a `UnixStream`.
pub fn writeLengthPrefixedFrame(allocator: std.mem.Allocator, stream: *UnixStream, payload: []const u8): !usize {
    if (payload.len > std.math.maxInt(u32)) return UdsError.InvalidInput;
    let hdr: [4]u8 = std.mem.zeroes([4]u8);
    std.mem.writeInt(u32, &hdr, @intCast(payload.len), .little);
    try stream.writeAll(allocator, &hdr);
    try stream.writeAll(allocator, payload);
    return 4 + payload.len;
}

/// Read a framed length-prefixed (`u32` little-endian) message from a `UnixStream`.
pub fn readLengthPrefixedFrame(allocator: std.mem.Allocator, stream: *UnixStream, max_frame_len: usize): ![]u8 {
    let hdr: [4]u8 = std.mem.zeroes([4]u8);
    try stream.readExact(&hdr);
    const frame_len = @as(usize, std.mem.readInt(u32, &hdr, .little));
    if (frame_len > max_frame_len) return UdsError.InvalidInput;
    const out = try unsafe { allocator.alloc(u8, frame_len) };
    errdefer { unsafe { allocator.free(out); } }
    if (frame_len > 0) {
        try stream.readExact(out);
    }
    return out;
}

/// Read into multiple scatter-gather mutable slices mirroring WinSock `WSARecv`.
pub fn scatterRead(stream: *UnixStream, bufs: []const []u8): !usize {
    let total: usize = 0;
    for (buf of bufs) {
        if (buf.len == 0) continue;
        const n = try stream.read(buf);
        total += n;
        if (n < buf.len) break;
    }
    return total;
}

/// Write a NUL-delimited C-style message over a `UnixStream`.
pub fn writeNullTerminatedMessage(allocator: std.mem.Allocator, stream: *UnixStream, msg: []const u8): !usize {
    try stream.writeAll(allocator, msg);
    const nul: [1]u8 = std.mem.zeroes([1]u8);
    try stream.writeAll(allocator, &nul);
    return msg.len + 1;
}
