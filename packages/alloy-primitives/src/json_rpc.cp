// Ethereum JSON-RPC quantity & block tag primitives (`BlockNumberOrTag`, `QuantityU64`, `QuantityU128`, `QuantityU256`)
const std = @import("std");
import { AlloyErr } from "./errors.cp";
import { HEX_DIGITS_LOWER, hexVal, hasHexPrefix } from "./hex_codec.cp";
import { B256, BlockNumber } from "./fixed_bytes.cp";
import { U256 } from "./uint256.cp";

// Format a u64 as Ethereum JSON-RPC Quantity ("0x0", "0x1", "0x400", no leading zeros)
pub fn formatQuantityU64(alloc: std.mem.Allocator, val: u64): ![]u8 {
    if (val == 0) {
        let z = unsafe { alloc.alloc(u8, 3) }?;
        z[0] = '0';
        z[1] = 'x';
        z[2] = '0';
        return z;
    }
    let buf: [18]u8 = [0; 18];
    let pos: usize = 18;
    let tmp = val;
    while (tmp > 0) {
        pos -= 1;
        buf[pos] = HEX_DIGITS_LOWER[(tmp & 0x0f) as usize];
        tmp >>= 4;
    }
    const digits_len = 18 - pos;
    let out = unsafe { alloc.alloc(u8, 2 + digits_len) }?;
    out[0] = '0';
    out[1] = 'x';
    @memcpy(out[2..], buf[pos..18]);
    return out;
}

// Parse an Ethereum JSON-RPC Quantity into u64
pub fn parseQuantityU64(s: string): !u64 {
    if (!hasHexPrefix(s)) {
        return AlloyErr.InvalidHexCharacter;
    }
    const raw = s[2..];
    if (raw.len == 0 || raw.len > 16) {
        return AlloyErr.InvalidHexLength;
    }
    if (raw.len > 1 && raw[0] == '0') {
        return AlloyErr.InvalidHexCharacter;
    }
    let acc: u64 = 0;
    let i: usize = 0;
    while (i < raw.len) {
        const nib = hexVal(raw[i]) orelse return AlloyErr.InvalidHexCharacter;
        acc = (acc << 4) | (nib as u64);
        i += 1;
    }
    return acc;
}

pub fn formatQuantityU128(alloc: std.mem.Allocator, val: u128): ![]u8 {
    if (val == 0) {
        let z = unsafe { alloc.alloc(u8, 3) }?;
        z[0] = '0';
        z[1] = 'x';
        z[2] = '0';
        return z;
    }
    let buf: [34]u8 = [0; 34];
    let pos: usize = 34;
    let tmp = val;
    while (tmp > 0) {
        pos -= 1;
        buf[pos] = HEX_DIGITS_LOWER[(tmp & 0x0f) as usize];
        tmp >>= 4;
    }
    const digits_len = 34 - pos;
    let out = unsafe { alloc.alloc(u8, 2 + digits_len) }?;
    out[0] = '0';
    out[1] = 'x';
    @memcpy(out[2..], buf[pos..34]);
    return out;
}

pub fn parseQuantityU128(s: string): !u128 {
    if (!hasHexPrefix(s)) {
        return AlloyErr.InvalidHexCharacter;
    }
    const raw = s[2..];
    if (raw.len == 0 || raw.len > 32) {
        return AlloyErr.InvalidHexLength;
    }
    if (raw.len > 1 && raw[0] == '0') {
        return AlloyErr.InvalidHexCharacter;
    }
    let acc: u128 = 0;
    let i: usize = 0;
    while (i < raw.len) {
        const nib = hexVal(raw[i]) orelse return AlloyErr.InvalidHexCharacter;
        acc = (acc << 4) | (nib as u128);
        i += 1;
    }
    return acc;
}

pub fn formatQuantityU256(alloc: std.mem.Allocator, val: U256): ![]u8 {
    return val.toHexString(alloc);
}

pub fn parseQuantityU256(s: string): !U256 {
    if (!hasHexPrefix(s)) {
        return AlloyErr.InvalidHexCharacter;
    }
    const raw = s[2..];
    if (raw.len == 0 || raw.len > 64) {
        return AlloyErr.InvalidHexLength;
    }
    if (raw.len > 1 && raw[0] == '0') {
        return AlloyErr.InvalidHexCharacter;
    }
    return U256.fromStrRadix(raw, 16);
}

// Ethereum JSON-RPC block tag (EIP-1898)
pub enum BlockTagKind {
    Latest,
    Finalized,
    Safe,
    Earliest,
    Pending,
    Number,
}

pub struct BlockNumberOrTag {
    pub kind: BlockTagKind = .Latest;
    pub number: BlockNumber = 0;

    pub const LATEST: BlockNumberOrTag = BlockNumberOrTag{ kind: .Latest };
    pub const FINALIZED: BlockNumberOrTag = BlockNumberOrTag{ kind: .Finalized };
    pub const SAFE: BlockNumberOrTag = BlockNumberOrTag{ kind: .Safe };
    pub const EARLIEST: BlockNumberOrTag = BlockNumberOrTag{ kind: .Earliest };
    pub const PENDING: BlockNumberOrTag = BlockNumberOrTag{ kind: .Pending };

    pub static fn fromNumber(n: BlockNumber): BlockNumberOrTag {
        return BlockNumberOrTag{ kind: .Number, number: n };
    }

    pub static fn parse(s: string): !BlockNumberOrTag {
        if (std.mem.eql(u8, s, "latest")) { return BlockNumberOrTag.LATEST; }
        if (std.mem.eql(u8, s, "finalized")) { return BlockNumberOrTag.FINALIZED; }
        if (std.mem.eql(u8, s, "safe")) { return BlockNumberOrTag.SAFE; }
        if (std.mem.eql(u8, s, "earliest")) { return BlockNumberOrTag.EARLIEST; }
        if (std.mem.eql(u8, s, "pending")) { return BlockNumberOrTag.PENDING; }
        const n = parseQuantityU64(s)?;
        return BlockNumberOrTag.fromNumber(n);
    }

    pub fn format(alloc: std.mem.Allocator): ![]u8 {
        return switch (_.kind) {
            .Latest => unsafe { alloc.dupe(u8, "latest") },
            .Finalized => unsafe { alloc.dupe(u8, "finalized") },
            .Safe => unsafe { alloc.dupe(u8, "safe") },
            .Earliest => unsafe { alloc.dupe(u8, "earliest") },
            .Pending => unsafe { alloc.dupe(u8, "pending") },
            .Number => formatQuantityU64(alloc, _.number),
        };
    }

    pub fn isTag(): bool { return _.kind != .Number; }
    pub fn isNumber(): bool { return _.kind == .Number; }

    pub fn asNumber(): BlockNumber? {
        if (_.kind == .Number) { return _.number; }
        return null;
    }

    pub fn eql(other: BlockNumberOrTag): bool {
        if (_.kind != other.kind) { return false; }
        if (_.kind == .Number) { return _.number == other.number; }
        return true;
    }
}
