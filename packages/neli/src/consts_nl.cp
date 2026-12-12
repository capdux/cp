// Netlink core, socket, Generic Netlink, Netfilter, and Connector constants
// (mirrors neli/src/consts/nl.rs, socket.rs, genl.rs, netfilter.rs, connector.rs).
const std = @import("std");

/// Netlink socket protocol families (`NETLINK_*` from <linux/netlink.h>).
pub const NlFamily = enum(i32) {
    route = 0,
    unused = 1,
    usersock = 2,
    firewall = 3,
    sock_diag = 4,
    nflog = 5,
    xfrm = 6,
    selinux = 7,
    iscsi = 8,
    audit = 9,
    fib_lookup = 10,
    connector = 11,
    netfilter = 12,
    ip6_fw = 13,
    dnrtmsg = 14,
    kobject_uevent = 15,
    generic = 16,
    scsitransport = 18,
    ecryptfs = 19,
    rdma = 20,
    crypto = 21,
    smc = 22,

    pub fn raw(): i32 {
        return @intFromEnum(_);
    }

    pub static fn fromRaw(val: i32): NlFamily? {
        return switch (val) {
            0 => .route,
            1 => .unused,
            2 => .usersock,
            3 => .firewall,
            4 => .sock_diag,
            5 => .nflog,
            6 => .xfrm,
            7 => .selinux,
            8 => .iscsi,
            9 => .audit,
            10 => .fib_lookup,
            11 => .connector,
            12 => .netfilter,
            13 => .ip6_fw,
            14 => .dnrtmsg,
            15 => .kobject_uevent,
            16 => .generic,
            18 => .scsitransport,
            19 => .ecryptfs,
            20 => .rdma,
            21 => .crypto,
            22 => .smc,
            else => null,
        };
    }
};

/// Standard Netlink control message types (`NLMSG_*`).
pub const Nlmsg = struct {
    pub const NOOP: u16 = 0x1;
    pub const ERROR: u16 = 0x2;
    pub const DONE: u16 = 0x3;
    pub const OVERRUN: u16 = 0x4;
    pub const MIN_TYPE: u16 = 0x10;
};

/// Netlink message header flags (`NLM_F_*`).
pub const NlmF = struct {
    pub const REQUEST: u16 = 0x0001;
    pub const MULTI: u16 = 0x0002;
    pub const ACK: u16 = 0x0004;
    pub const ECHO: u16 = 0x0008;
    pub const DUMP_INTR: u16 = 0x0010;
    pub const DUMP_FILTERED: u16 = 0x0020;

    // GET request modifiers
    pub const ROOT: u16 = 0x0100;
    pub const MATCH: u16 = 0x0200;
    pub const ATOMIC: u16 = 0x0400;
    pub const DUMP: u16 = ROOT | MATCH;

    // NEW request modifiers
    pub const REPLACE: u16 = 0x0100;
    pub const EXCL: u16 = 0x0200;
    pub const CREATE: u16 = 0x0400;
    pub const APPEND: u16 = 0x0800;

    // DELETE request modifiers
    pub const NONREC: u16 = 0x0100;

    // ACK message modifiers
    pub const CAPPED: u16 = 0x0100;
    pub const ACK_TLVS: u16 = 0x0200;
};

/// Extended ACK attribute types (`NLMSGERR_ATTR_*`).
pub const NlmsgerrAttr = struct {
    pub const UNUSED: u16 = 0;
    pub const MSG: u16 = 1;
    pub const OFFS: u16 = 2;
    pub const COOKIE: u16 = 3;
    pub const POLICY: u16 = 4;
    pub const MISS_TYPE: u16 = 5;
    pub const MISS_NEST: u16 = 6;
};

/// Netlink attribute header flags (`NLA_F_*` and `NLA_TYPE_MASK`).
pub const NlaFlags = struct {
    pub const F_NESTED: u16 = 1 << 15;
    pub const F_NET_BYTEORDER: u16 = 1 << 14;
    pub const TYPE_MASK: u16 = ~(F_NESTED | F_NET_BYTEORDER);
};

/// Netlink socket option constants (`SOL_NETLINK` / `NETLINK_*` sockopts).
pub const NlSockOpt = struct {
    pub const SOL_NETLINK: i32 = 270;
    pub const ADD_MEMBERSHIP: i32 = 1;
    pub const DROP_MEMBERSHIP: i32 = 2;
    pub const PKTINFO: i32 = 3;
    pub const BROADCAST_ERROR: i32 = 4;
    pub const NO_ENOBUFS: i32 = 5;
    pub const LISTEN_ALL_NSID: i32 = 8;
    pub const LIST_MEMBERSHIPS: i32 = 9;
    pub const CAP_ACK: i32 = 10;
    pub const EXT_ACK: i32 = 11;
    pub const GET_STRICT_CHK: i32 = 12;
};

/// Generic Netlink family IDs (`GENL_ID_*`).
pub const GenlId = struct {
    pub const CTRL: u16 = 0x10;
    pub const VFS_DQUOT: u16 = 0x11;
    pub const PMCRAID: u16 = 0x12;
};

/// Generic Netlink controller commands (`CTRL_CMD_*`).
pub const CtrlCmd = enum(u8) {
    unspec = 0,
    newfamily = 1,
    delfamily = 2,
    getfamily = 3,
    newops = 4,
    delops = 5,
    getops = 6,
    newmcast_grp = 7,
    delmcast_grp = 8,
    getmcast_grp = 9,
    getpolicy = 10,

    pub fn raw(): u8 {
        return @intFromEnum(_);
    }

    pub static fn fromRaw(v: u8): CtrlCmd? {
        return switch (v) {
            0 => .unspec,
            1 => .newfamily,
            2 => .delfamily,
            3 => .getfamily,
            4 => .newops,
            5 => .delops,
            6 => .getops,
            7 => .newmcast_grp,
            8 => .delmcast_grp,
            9 => .getmcast_grp,
            10 => .getpolicy,
            else => null,
        };
    }
};

/// Generic Netlink controller attributes (`CTRL_ATTR_*`).
pub const CtrlAttr = struct {
    pub const UNSPEC: u16 = 0;
    pub const FAMILY_ID: u16 = 1;
    pub const FAMILY_NAME: u16 = 2;
    pub const VERSION: u16 = 3;
    pub const HDRSIZE: u16 = 4;
    pub const MAXATTR: u16 = 5;
    pub const OPS: u16 = 6;
    pub const MCAST_GROUPS: u16 = 7;
    pub const POLICY: u16 = 8;
    pub const OP_POLICY: u16 = 9;
    pub const OP: u16 = 10;
};

/// Generic Netlink controller operation attributes (`CTRL_ATTR_OP_*`).
pub const CtrlAttrOp = struct {
    pub const UNSPEC: u16 = 0;
    pub const ID: u16 = 1;
    pub const FLAGS: u16 = 2;
};

/// Generic Netlink controller multicast group attributes (`CTRL_ATTR_MCAST_GRP_*`).
pub const CtrlAttrMcastGrp = struct {
    pub const UNSPEC: u16 = 0;
    pub const NAME: u16 = 1;
    pub const ID: u16 = 2;
};

/// Netfilter subsystem identifiers (`NFNL_SUBSYS_*`).
pub const NfnlSubsys = struct {
    pub const NONE: u8 = 0;
    pub const CTNETLINK: u8 = 1;
    pub const CTNETLINK_EXP: u8 = 2;
    pub const QUEUE: u8 = 3;
    pub const ULOG: u8 = 4;
    pub const OSF: u8 = 5;
    pub const IPSET: u8 = 6;
    pub const ACCT: u8 = 7;
    pub const CTNETLINK_TIMEOUT: u8 = 8;
    pub const CTHELPER: u8 = 9;
    pub const NFTABLES: u8 = 10;
    pub const NFT_COMPAT: u8 = 11;
    pub const HOOK: u8 = 12;
};

/// Netfilter generic message types (`NFNL_MSG_*`).
pub const NfnlMsg = struct {
    pub const BATCH_BEGIN: u16 = 0x10;
    pub const BATCH_END: u16 = 0x11;
};

/// Linux Connector index constants (`CN_IDX_*`).
pub const CnIdx = struct {
    pub const PROC: u32 = 0x1;
    pub const CIFS: u32 = 0x2;
    pub const W1: u32 = 0x3;
    pub const V86D: u32 = 0x4;
    pub const BB: u32 = 0x5;
    pub const DST: u32 = 0x6;
    pub const DM: u32 = 0x7;
    pub const DRBD: u32 = 0x8;
    pub const KVP: u32 = 0x9;
    pub const VSS: u32 = 0xA;
};

/// Linux Connector value constants (`CN_VAL_*`).
pub const CnVal = struct {
    pub const PROC: u32 = 0x1;
    pub const CIFS: u32 = 0x1;
    pub const W1: u32 = 0x1;
    pub const V86D_UVESAFB: u32 = 0x1;
    pub const DM_USERSPACE_LOG: u32 = 0x1;
    pub const DRBD: u32 = 0x1;
    pub const KVP: u32 = 0x1;
    pub const VSS: u32 = 0x1;
};

/// Netlink alignment constant (4 bytes per RFC 3549).
pub const NLMSG_ALIGNTO: usize = 4;
pub const NLA_ALIGNTO: usize = 4;
pub const NLMSG_HDRLEN: usize = 16;
pub const NLA_HDRLEN: usize = 4;
pub const GENL_HDRLEN: usize = 4;

/// Round `len` up to the next 4-byte Netlink boundary.
pub fn nlmsgAlign(len: usize): usize {
    return (len + NLMSG_ALIGNTO - 1) & (~(NLMSG_ALIGNTO - 1));
}

/// Round `len` up to the next 4-byte Netlink attribute boundary.
pub fn nlaAlign(len: usize): usize {
    return (len + NLA_ALIGNTO - 1) & (~(NLA_ALIGNTO - 1));
}

/// Compute padding bytes needed to align `len` to 4 bytes.
pub fn alignPadding(len: usize): usize {
    return nlmsgAlign(len) - len;
}
