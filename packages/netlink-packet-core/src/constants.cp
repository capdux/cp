// Netlink header flags (NLM_F_*), message type constants (NLMSG_*), and NLA constants.
// Mirrors crates.io/netlink-packet-core@0.9.0 src/constants.rs & src/payload.rs.

/// Must be set on all request messages (typically from user space to kernel space).
pub const NLM_F_REQUEST: u16 = 1;
/// Indicates the message is part of a multipart message terminated by NLMSG_DONE.
pub const NLM_F_MULTIPART: u16 = 2;
/// Request for an acknowledgment on success.
pub const NLM_F_ACK: u16 = 4;
/// Echo this request.
pub const NLM_F_ECHO: u16 = 8;
/// Dump was inconsistent due to sequence change.
pub const NLM_F_DUMP_INTR: u16 = 16;
/// Dump was filtered as requested.
pub const NLM_F_DUMP_FILTERED: u16 = 32;

/// Return the complete table instead of a single entry.
pub const NLM_F_ROOT: u16 = 256;
/// Return all entries matching criteria passed in message content.
pub const NLM_F_MATCH: u16 = 512;
/// Return an atomic snapshot of the table. Requires CAP_NET_ADMIN or UID 0.
pub const NLM_F_ATOMIC: u16 = 1024;
/// Convenience combination of NLM_F_ROOT | NLM_F_MATCH.
pub const NLM_F_DUMP: u16 = 768;

/// Replace existing matching object.
pub const NLM_F_REPLACE: u16 = 256;
/// Do not replace if the object already exists.
pub const NLM_F_EXCL: u16 = 512;
/// Create object if it does not already exist.
pub const NLM_F_CREATE: u16 = 1024;
/// Add to the end of the object list.
pub const NLM_F_APPEND: u16 = 2048;

/// Do not delete recursively.
pub const NLM_F_NONREC: u16 = 256;
/// Request was capped.
pub const NLM_F_CAPPED: u16 = 256;
/// Extended ACK TLVs were included.
pub const NLM_F_ACK_TLVS: u16 = 512;

/// The message is ignored.
pub const NLMSG_NOOP: u16 = 1;
/// The message signals an error (NACK) or acknowledgement (ACK) and carries nlmsgerr.
pub const NLMSG_ERROR: u16 = 2;
/// The message terminates a multipart message.
pub const NLMSG_DONE: u16 = 3;
/// Data lost / buffer overrun.
pub const NLMSG_OVERRUN: u16 = 4;
/// Minimum reserved message type for protocol-specific messages.
pub const NLMSG_MIN_TYPE: u16 = 16;
/// Alignment boundary for Netlink messages (4 bytes).
pub const NLMSG_ALIGNTO: usize = 4;
/// Fixed byte length of a Netlink packet header (16 bytes).
pub const NETLINK_HEADER_LEN: usize = 16;

/// Identify the bits that represent the "nested" flag of a netlink attribute.
pub const NLA_F_NESTED: u16 = 0x8000;
/// Identify the bits that represent the "network byte order" flag of a netlink attribute.
pub const NLA_F_NET_BYTEORDER: u16 = 0x4000;
/// Mask for extracting the attribute type without NLA_F_* flags.
pub const NLA_TYPE_MASK: u16 = 0x3FFF;
/// NLA alignment size in bytes.
pub const NLA_ALIGNTO: usize = 4;
/// NLA header size in bytes (u16 length + u16 type).
pub const NLA_HEADER_SIZE: usize = 4;

/// Rounds `length` up to the next multiple of `NLMSG_ALIGNTO` (4 bytes).
pub fn nlmsgAlign(length: usize): usize {
    return (length + NLMSG_ALIGNTO - 1) & ~(NLMSG_ALIGNTO - 1);
}

/// Rounds `length` up to the next multiple of `NLA_ALIGNTO` (4 bytes).
pub fn nlaAlign(length: usize): usize {
    return (length + NLA_ALIGNTO - 1) & ~(NLA_ALIGNTO - 1);
}

/// Typed bitflags wrapper around a Netlink header's 16-bit `flags` field.
pub struct NetlinkFlags {
    bits: u16 = 0;

    pub static fn empty(): NetlinkFlags {
        return .{ .bits = 0 };
    }

    pub static fn fromBits(raw_bits: u16): NetlinkFlags {
        return .{ .bits = raw_bits };
    }

    pub fn raw(): u16 {
        return _.bits;
    }

    pub fn contains(mask: u16): bool {
        return (_.bits & mask) == mask;
    }

    pub fn insert(*_, mask: u16) {
        _.bits = _.bits | mask;
    }

    pub fn remove(*_, mask: u16) {
        _.bits = _.bits & (~mask);
    }

    pub fn isRequest(): bool {
        return _.contains(NLM_F_REQUEST);
    }

    pub fn isMultipart(): bool {
        return _.contains(NLM_F_MULTIPART);
    }

    pub fn isAck(): bool {
        return _.contains(NLM_F_ACK);
    }

    pub fn isEcho(): bool {
        return _.contains(NLM_F_ECHO);
    }

    pub fn isDump(): bool {
        return _.contains(NLM_F_DUMP);
    }

    pub fn isDumpIntr(): bool {
        return _.contains(NLM_F_DUMP_INTR);
    }

    pub fn isDumpFiltered(): bool {
        return _.contains(NLM_F_DUMP_FILTERED);
    }

    pub fn isCreate(): bool {
        return _.contains(NLM_F_CREATE);
    }

    pub fn isExcl(): bool {
        return _.contains(NLM_F_EXCL);
    }

    pub fn isReplace(): bool {
        return _.contains(NLM_F_REPLACE);
    }

    pub fn isAppend(): bool {
        return _.contains(NLM_F_APPEND);
    }

    pub fn isCapped(): bool {
        return _.contains(NLM_F_CAPPED);
    }

    pub fn isAckTlvs(): bool {
        return _.contains(NLM_F_ACK_TLVS);
    }
}
