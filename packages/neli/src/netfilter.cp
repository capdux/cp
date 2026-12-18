// Netfilter (nfnetlink) message header, batch framing, Conntrack tuple codec, and nftables helpers.
const std = @import("std");
import { NlmF, NfnlMsg, NfnlSubsys } from "./consts_nl.cp";
import { AttrList, Nlattr } from "./attr.cp";
import { NlPayload, Nlmsghdr } from "./nl.cp";
import { Buffer, ByteReader, NeliErr, NlmFFlags } from "./types.cp";

pub const NFNETLINK_V0: u8 = 0;
pub const NFGENMSG_HDRLEN: usize = 4;

/// Netfilter generic message header (`struct nfgenmsg`, 4 bytes: family, version, big-endian res_id).
pub struct Nfgenmsg {
    nfgen_family: u8 = 0;
    version: u8 = NFNETLINK_V0;
    res_id: u16 = 0;
    attrs: AttrList;

    pub static fn init(allocator: std.mem.Allocator, family: u8, res_id: u16): Nfgenmsg {
        return .{
            .nfgen_family = family,
            .version = NFNETLINK_V0,
            .res_id = res_id,
            .attrs = AttrList.init(allocator),
        };
    }

    pub fn deinit(*_) {
        _.attrs.deinit();
    }

    pub fn serialize(dst: *Buffer): void! {
        try dst.appendByte(_.nfgen_family);
        try dst.appendByte(_.version);
        try dst.appendU16Be(_.res_id);
        try _.attrs.serializeAll(dst);
    }

    pub fn toBytes(allocator: std.mem.Allocator): Buffer! {
        let buf = Buffer.init(allocator);
        errdefer buf.deinit();
        try _.serialize(&buf);
        return buf;
    }

    pub static fn deserialize(allocator: std.mem.Allocator, payload: []const u8): Nfgenmsg! {
        let r = ByteReader.init(payload);
        if (r.remaining() < NFGENMSG_HDRLEN) return NeliErr.UnexpectedEof;
        const family = try r.readU8();
        const ver = try r.readU8();
        const res_id = try r.readU16Be();
        const attrs = try AttrList.parseAll(allocator, r.remainingSlice());
        return .{
            .nfgen_family = family,
            .version = ver,
            .res_id = res_id,
            .attrs = attrs,
        };
    }
}

/// Encode a Netfilter `nl_type` from `(subsys_id, msg_type)`: `(subsys_id << 8) | msg_type`.
pub fn makeNfnlType(subsys: u8, msg_type: u8): u16 {
    return (@as(u16, subsys) << 8) | @as(u16, msg_type);
}

/// Extract `(subsys_id, msg_type)` from a Netfilter `nl_type`.
pub fn splitNfnlType(nl_type: u16): struct { subsys: u8, msg_type: u8 } {
    return .{
        .subsys = @intCast((nl_type >> 8) & 0xFF),
        .msg_type = @intCast(nl_type & 0xFF),
    };
}

/// Netfilter nftables command numbers (`NFT_MSG_*`).
pub const NftMsg = struct {
    pub const NEWTABLE: u8 = 0;
    pub const GETTABLE: u8 = 1;
    pub const DELTABLE: u8 = 2;
    pub const NEWCHAIN: u8 = 3;
    pub const GETCHAIN: u8 = 4;
    pub const DELCHAIN: u8 = 5;
    pub const NEWRULE: u8 = 6;
    pub const GETRULE: u8 = 7;
    pub const DELRULE: u8 = 8;
    pub const NEWSET: u8 = 9;
    pub const GETSET: u8 = 10;
    pub const DELSET: u8 = 11;
};

/// nftables table attribute IDs (`NFTA_TABLE_*`).
pub const NftaTable = struct {
    pub const UNSPEC: u16 = 0;
    pub const NAME: u16 = 1;
    pub const FLAGS: u16 = 2;
    pub const USE: u16 = 3;
    pub const HANDLE: u16 = 4;
};

/// nftables chain attribute IDs (`NFTA_CHAIN_*`).
pub const NftaChain = struct {
    pub const UNSPEC: u16 = 0;
    pub const TABLE: u16 = 1;
    pub const HANDLE: u16 = 2;
    pub const NAME: u16 = 3;
    pub const HOOK: u16 = 4;
    pub const POLICY: u16 = 5;
    pub const USE: u16 = 6;
    pub const TYPE: u16 = 7;
    pub const COUNTERS: u16 = 8;
};

/// Conntrack message types (`IPCTNL_MSG_CT_*`).
pub const CtMsg = struct {
    pub const NEW: u8 = 0;
    pub const GET: u8 = 1;
    pub const DELETE: u8 = 2;
    pub const GET_CTRZERO: u8 = 3;
    pub const GET_STATS_CPU: u8 = 4;
    pub const GET_STATS: u8 = 5;
    pub const GET_DYING: u8 = 6;
    pub const GET_UNCONFIRMED: u8 = 7;
};

/// Conntrack top-level attributes (`CTA_*`).
pub const Cta = struct {
    pub const UNSPEC: u16 = 0;
    pub const TUPLE_ORIG: u16 = 1;
    pub const TUPLE_REPLY: u16 = 2;
    pub const STATUS: u16 = 3;
    pub const PROTOINFO: u16 = 4;
    pub const HELP: u16 = 5;
    pub const NAT_SRC: u16 = 6;
    pub const TIMEOUT: u16 = 7;
    pub const MARK: u16 = 8;
    pub const COUNTERS_ORIG: u16 = 9;
    pub const COUNTERS_REPLY: u16 = 10;
    pub const USE: u16 = 11;
    pub const ID: u16 = 12;
    pub const NAT_DST: u16 = 13;
    pub const TUPLE_MASTER: u16 = 14;
    pub const ZONE: u16 = 18;
};

/// Transactional Netfilter batch builder wrapping messages between `NFNL_MSG_BATCH_BEGIN` and `NFNL_MSG_BATCH_END`.
pub struct NfnlBatch {
    allocator: std.mem.Allocator;
    subsys_id: u8;
    messages: std.ArrayListUnmanaged(Nlmsghdr);
    next_seq: u32;

    pub static fn init(allocator: std.mem.Allocator, subsys_id: u8, start_seq: u32): NfnlBatch {
        return .{
            .allocator = allocator,
            .subsys_id = subsys_id,
            .messages = .empty,
            .next_seq = start_seq,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.messages.items.len) {
            _.messages.items[i].deinit();
            i += 1;
        }
        _.messages.deinit(_.allocator);
    }

    pub fn addMessage(*_, msg_type: u8, flags: NlmFFlags, nf: *const Nfgenmsg): void! {
        const body = try nf.toBytes(_.allocator);
        const nl_type = makeNfnlType(_.subsys_id, msg_type);
        const seq = _.next_seq;
        _.next_seq += 1;
        try _.messages.append(_.allocator, Nlmsghdr.init(nl_type, flags, seq, 0, .{ .payload = body }));
    }

    pub fn len(): usize {
        return _.messages.items.len;
    }

    /// Serialize the entire batch framed with `BATCH_BEGIN` and `BATCH_END` into a single wire buffer.
    pub fn serializeFramed(allocator: std.mem.Allocator): Buffer! {
        let out = Buffer.init(allocator);
        errdefer out.deinit();

        let begin_nf = Nfgenmsg.init(allocator, 0, @as(u16, _.subsys_id));
        defer begin_nf.deinit();
        let begin_msg = Nlmsghdr.init(
            NfnlMsg.BATCH_BEGIN,
            NlmFFlags.fromBits(NlmF.REQUEST),
            0,
            0,
            .{ .payload = try begin_nf.toBytes(allocator) },
        );
        defer begin_msg.deinit();
        try begin_msg.serialize(&out);

        let i: usize = 0;
        while (i < _.messages.items.len) {
            try _.messages.items[i].serialize(&out);
            i += 1;
        }

        let end_nf = Nfgenmsg.init(allocator, 0, @as(u16, _.subsys_id));
        defer end_nf.deinit();
        let end_msg = Nlmsghdr.init(
            NfnlMsg.BATCH_END,
            NlmFFlags.fromBits(NlmF.REQUEST),
            _.next_seq,
            0,
            .{ .payload = try end_nf.toBytes(allocator) },
        );
        defer end_msg.deinit();
        try end_msg.serialize(&out);

        return out;
    }
}
