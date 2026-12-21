// Netlink socket primitives, protocol constants, SocketAddr, and pluggable transports.
const std = @import("std");

/// Standard Linux Netlink protocol numbers (from <linux/netlink.h>).
pub const NETLINK_ROUTE: i32 = 0;
pub const NETLINK_UNUSED: i32 = 1;
pub const NETLINK_USERSOCK: i32 = 2;
pub const NETLINK_FIREWALL: i32 = 3;
pub const NETLINK_SOCK_DIAG: i32 = 4;
pub const NETLINK_NFLOG: i32 = 5;
pub const NETLINK_XFRM: i32 = 6;
pub const NETLINK_SELINUX: i32 = 7;
pub const NETLINK_ISCSI: i32 = 8;
pub const NETLINK_AUDIT: i32 = 9;
pub const NETLINK_FIB_LOOKUP: i32 = 10;
pub const NETLINK_CONNECTOR: i32 = 11;
pub const NETLINK_NETFILTER: i32 = 12;
pub const NETLINK_IP6_FW: i32 = 13;
pub const NETLINK_DNRTMSG: i32 = 14;
pub const NETLINK_KOBJECT_UEVENT: i32 = 15;
pub const NETLINK_GENERIC: i32 = 16;
pub const NETLINK_SCSITRANSPORT: i32 = 18;
pub const NETLINK_ECRYPTFS: i32 = 19;
pub const NETLINK_RDMA: i32 = 20;
pub const NETLINK_CRYPTO: i32 = 21;
pub const NETLINK_SMC: i32 = 22;

/// Buffer overrun POSIX error code on Linux.
pub const ENOBUFS: i32 = 105;

/// Netlink socket address identifying a port ID (pid) and multicast group mask.
pub struct SocketAddr {
    port_id: u32 = 0;
    groups: u32 = 0;

    pub static fn init(port_id: u32, groups: u32): SocketAddr {
        return .{ .port_id = port_id, .groups = groups };
    }

    pub static fn kernelUnicast(): SocketAddr {
        return .{ .port_id = 0, .groups = 0 };
    }

    pub fn portNumber(): u32 {
        return _.port_id;
    }

    pub fn multicastGroups(): u32 {
        return _.groups;
    }

    pub fn isKernel(): bool {
        return _.port_id == 0;
    }

    pub fn eql(other: SocketAddr): bool {
        return _.port_id == other.port_id && _.groups == other.groups;
    }
}

/// Result of a non-blocking datagram receive operation.
pub const RecvResult = union(enum) {
    ready: SocketAddr,
    pending: void,
    overrun: void,
    closed: void,
    err: i32,
};

/// Result of a non-blocking datagram send operation.
pub const SendResult = union(enum) {
    ready: usize,
    pending: void,
    closed: void,
    err: i32,
};

/// A queued datagram with its source or destination SocketAddr.
pub struct DatagramPacket {
    data: []u8;
    addr: SocketAddr;

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.data); }
    }
}

/// In-memory loopback Netlink socket for deterministic testing and protocol simulation.
pub struct MemorySocket {
    allocator: std.mem.Allocator;
    protocol: i32;
    local_addr: SocketAddr;
    rx_queue: std.ArrayListUnmanaged(DatagramPacket);
    tx_queue: std.ArrayListUnmanaged(DatagramPacket);
    rx_head: usize;
    tx_head: usize;
    inject_overrun: bool;
    closed: bool;
    non_blocking: bool;
    rcvbuf_size: usize;
    sndbuf_size: usize;
    ext_ack: bool;
    strict_chk: bool;
    pktinfo: bool;

    pub static fn init(allocator: std.mem.Allocator, protocol: i32): MemorySocket {
        return .{
            .allocator = allocator,
            .protocol = protocol,
            .local_addr = SocketAddr.init(0, 0),
            .rx_queue = .empty,
            .tx_queue = .empty,
            .rx_head = 0,
            .tx_head = 0,
            .inject_overrun = false,
            .closed = false,
            .non_blocking = true,
            .rcvbuf_size = 64 * 1024,
            .sndbuf_size = 32 * 1024,
            .ext_ack = false,
            .strict_chk = false,
            .pktinfo = false,
        };
    }

    pub fn deinit(*_) {
        let i: usize = _.rx_head;
        while (i < _.rx_queue.items.len) {
            _.rx_queue.items[i].deinit(_.allocator);
            i += 1;
        }
        _.rx_queue.deinit(_.allocator);

        let j: usize = _.tx_head;
        while (j < _.tx_queue.items.len) {
            _.tx_queue.items[j].deinit(_.allocator);
            j += 1;
        }
        _.tx_queue.deinit(_.allocator);
    }

    pub fn bind(*_, addr: SocketAddr) {
        _.local_addr = addr;
    }

    pub fn bindAuto(*_, pid: u32): SocketAddr {
        _.local_addr = SocketAddr.init(pid, _.local_addr.groups);
        return _.local_addr;
    }

    pub fn localAddr(): SocketAddr {
        return _.local_addr;
    }

    pub fn protocolId(): i32 {
        return _.protocol;
    }

    pub fn setNonBlocking(*_, value: bool) {
        _.non_blocking = value;
    }

    pub fn setCapAck(*_, value: bool) {
        _.ext_ack = value;
    }

    pub fn setExtAck(*_, value: bool) {
        _.ext_ack = value;
    }

    pub fn setStrictChk(*_, value: bool) {
        _.strict_chk = value;
    }

    pub fn setPktInfo(*_, value: bool) {
        _.pktinfo = value;
    }

    pub fn setRcvBufSize(*_, bytes: usize) {
        _.rcvbuf_size = bytes;
    }

    pub fn setSndBufSize(*_, bytes: usize) {
        _.sndbuf_size = bytes;
    }

    pub fn close(*_) {
        _.closed = true;
    }

    pub fn isClosed(): bool {
        return _.closed;
    }

    /// Push a simulated incoming datagram from the kernel or remote peer.
    pub fn pushIncoming(*_, payload: []const u8, src_addr: SocketAddr): void! {
        const copy = try unsafe { _.allocator.dupe(u8, payload) };
        try _.rx_queue.append(_.allocator, .{
            .data = copy,
            .addr = src_addr,
        });
    }

    /// Trigger a one-shot ENOBUFS condition on the next receive call.
    pub fn triggerOverrun(*_) {
        _.inject_overrun = true;
    }

    /// Pop the next datagram sent by the local connection.
    pub fn popOutgoing(*_): DatagramPacket? {
        if (_.tx_head >= _.tx_queue.items.len) {
            return null;
        }
        const pkt = _.tx_queue.items[_.tx_head];
        _.tx_head += 1;
        if (_.tx_head == _.tx_queue.items.len) {
            _.tx_queue.clearRetainingCapacity();
            _.tx_head = 0;
        }
        return pkt;
    }

    pub fn outgoingCount(): usize {
        return _.tx_queue.items.len - _.tx_head;
    }

    pub fn incomingCount(): usize {
        return _.rx_queue.items.len - _.rx_head;
    }

    /// Poll for an incoming datagram, appending its bytes to `dst`.
    pub fn pollRecvFrom(*_, dst: *std.ArrayListUnmanaged(u8), dst_alloc: std.mem.Allocator): RecvResult {
        if (_.closed) {
            return .closed;
        }
        if (_.inject_overrun) {
            _.inject_overrun = false;
            return .overrun;
        }
        if (_.rx_head >= _.rx_queue.items.len) {
            return .pending;
        }
        let pkt = _.rx_queue.items[_.rx_head];
        _.rx_head += 1;
        if (_.rx_head == _.rx_queue.items.len) {
            _.rx_queue.clearRetainingCapacity();
            _.rx_head = 0;
        }
        defer pkt.deinit(_.allocator);
        dst.appendSlice(dst_alloc, pkt.data) catch {
            return .{ .err = 12 }; // ENOMEM
        };
        return .{ .ready = pkt.addr };
    }

    /// Poll sending a datagram to `addr`.
    pub fn pollSendTo(*_, data: []const u8, addr: SocketAddr): SendResult {
        if (_.closed) {
            return .closed;
        }
        const copy = unsafe { _.allocator.dupe(u8, data) } catch {
            return .{ .err = 12 }; // ENOMEM
        };
        _.tx_queue.append(_.allocator, .{
            .data = copy,
            .addr = addr,
        }) catch {
            unsafe { _.allocator.free(copy); }
            return .{ .err = 12 };
        };
        return .{ .ready = data.len };
    }
}
