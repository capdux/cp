// Netlink socket abstraction (mirrors neli/src/socket/shared.rs, synchronous.rs, asynchronous.rs).
const std = @import("std");
import { NlFamily } from "./consts_nl.cp";
import { Nlmsghdr, parseAllMessages } from "./nl.cp";
import { Buffer, Groups, NeliErr } from "./types.cp";

/// Netlink socket configuration flags (`NETLINK_EXT_ACK`, `NETLINK_CAP_ACK`, `NETLINK_GET_STRICT_CHK`, etc.).
pub struct NlSocketConfig {
    ext_ack: bool = false;
    cap_ack: bool = false;
    strict_chk: bool = false;
    no_enobufs: bool = false;
    pktinfo: bool = false;
    nonblocking: bool = false;
    recv_buf_size: usize = 65536;

    pub static fn defaultConfig(): NlSocketConfig {
        return .{};
    }

    pub static fn strict(): NlSocketConfig {
        return .{
            .ext_ack = true,
            .cap_ack = true,
            .strict_chk = true,
            .no_enobufs = false,
            .pktinfo = false,
            .nonblocking = false,
            .recv_buf_size = 65536,
        };
    }
}

/// Queued raw datagram frame paired with peer port ID and multicast group ID.
pub struct RawNlDatagram {
    bytes: Buffer;
    peer_pid: u32;
    mcast_group: u32;

    pub fn deinit(*_) {
        _.bytes.deinit();
    }
}

/// Netlink socket handle supporting deterministic in-memory loopback I/O, multicast group
/// membership tracking, and full Netlink message framing (mirrors `neli::socket::NlSocket`).
pub struct NlSocket {
    allocator: std.mem.Allocator;
    family: NlFamily;
    pid: u32;
    groups: Groups;
    config: NlSocketConfig;
    rx_queue: std.ArrayListUnmanaged(RawNlDatagram);
    rx_head: usize;
    tx_queue: std.ArrayListUnmanaged(RawNlDatagram);
    tx_head: usize;
    closed: bool;

    pub static fn connect(allocator: std.mem.Allocator, family: NlFamily, pid: u32?, groups: Groups): NlSocket! {
        let g_copy = Groups.empty(allocator);
        errdefer g_copy.deinit();
        let i: usize = 0;
        const gs = groups.asSlice();
        while (i < gs.len) {
            try g_copy.addGroup(gs[i]);
            i += 1;
        }
        return .{
            .allocator = allocator,
            .family = family,
            .pid = pid orelse 1000,
            .groups = g_copy,
            .config = NlSocketConfig.defaultConfig(),
            .rx_queue = .empty,
            .rx_head = 0,
            .tx_queue = .empty,
            .tx_head = 0,
            .closed = false,
        };
    }

    pub fn deinit(*_) {
        _.groups.deinit();
        let i: usize = _.rx_head;
        while (i < _.rx_queue.items.len) {
            _.rx_queue.items[i].deinit();
            i += 1;
        }
        _.rx_queue.deinit(_.allocator);

        let j: usize = _.tx_head;
        while (j < _.tx_queue.items.len) {
            _.tx_queue.items[j].deinit();
            j += 1;
        }
        _.tx_queue.deinit(_.allocator);
    }

    pub fn protocolFamily(): NlFamily {
        return _.family;
    }

    pub fn localPid(): u32 {
        return _.pid;
    }

    pub fn close(*_) {
        _.closed = true;
    }

    pub fn isClosed(): bool {
        return _.closed;
    }

    pub fn enableExtAck(*_, enable: bool) {
        _.config.ext_ack = enable;
    }

    pub fn enableCapAck(*_, enable: bool) {
        _.config.cap_ack = enable;
    }

    pub fn enableStrictChecking(*_, enable: bool) {
        _.config.strict_chk = enable;
    }

    pub fn setNonblocking(*_, enable: bool) {
        _.config.nonblocking = enable;
    }

    pub fn addMcastMembership(*_, group_id: u32): void! {
        try _.groups.addGroup(group_id);
    }

    pub fn dropMcastMembership(*_, group_id: u32): bool {
        return _.groups.removeGroup(group_id);
    }

    pub fn isSubscribed(group_id: u32): bool {
        return _.groups.contains(group_id);
    }

    /// Serialize and send a single `Nlmsghdr` over the socket.
    pub fn sendMsg(*_, msg: *const Nlmsghdr): usize! {
        if (_.closed) return NeliErr.SocketClosed;
        let buf = Buffer.init(_.allocator);
        errdefer buf.deinit();
        try msg.serialize(&buf);
        const len = buf.len();
        try _.tx_queue.append(_.allocator, .{
            .bytes = buf,
            .peer_pid = 0,
            .mcast_group = 0,
        });
        return len;
    }

    /// Inject a simulated incoming `Nlmsghdr` (e.g. from kernel or multicast group).
    pub fn injectIncomingMsg(*_, msg: *const Nlmsghdr, peer_pid: u32, mcast_group: u32): void! {
        if (mcast_group != 0 && !_.groups.contains(mcast_group)) {
            return;
        }
        let buf = Buffer.init(_.allocator);
        errdefer buf.deinit();
        try msg.serialize(&buf);
        try _.rx_queue.append(_.allocator, .{
            .bytes = buf,
            .peer_pid = peer_pid,
            .mcast_group = mcast_group,
        });
    }

    /// Inject raw wire bytes as an incoming datagram (may contain multiple concatenated messages).
    pub fn injectIncomingRaw(*_, bytes: []const u8, peer_pid: u32, mcast_group: u32): void! {
        if (mcast_group != 0 && !_.groups.contains(mcast_group)) {
            return;
        }
        try _.rx_queue.append(_.allocator, .{
            .bytes = try Buffer.fromSlice(_.allocator, bytes),
            .peer_pid = peer_pid,
            .mcast_group = mcast_group,
        });
    }

    /// Pop the next transmitted raw datagram (for inspecting outbound requests).
    pub fn popOutgoingRaw(*_): RawNlDatagram? {
        if (_.tx_head >= _.tx_queue.items.len) {
            return null;
        }
        const item = _.tx_queue.items[_.tx_head];
        _.tx_head += 1;
        if (_.tx_head == _.tx_queue.items.len) {
            _.tx_queue.clearRetainingCapacity();
            _.tx_head = 0;
        }
        return item;
    }

    /// Receive the next incoming datagram and parse all `Nlmsghdr` messages inside it.
    pub fn recvAll(*_, allocator: std.mem.Allocator): std.ArrayListUnmanaged(Nlmsghdr)?! {
        if (_.closed) return NeliErr.SocketClosed;
        if (_.rx_head >= _.rx_queue.items.len) {
            return null;
        }
        let pkt = _.rx_queue.items[_.rx_head];
        _.rx_head += 1;
        if (_.rx_head == _.rx_queue.items.len) {
            _.rx_queue.clearRetainingCapacity();
            _.rx_head = 0;
        }
        defer pkt.deinit();
        return try parseAllMessages(allocator, pkt.bytes.asSlice());
    }

    pub fn pendingRxCount(): usize {
        return _.rx_queue.items.len - _.rx_head;
    }

    pub fn pendingTxCount(): usize {
        return _.tx_queue.items.len - _.tx_head;
    }
}
