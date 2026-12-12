// Ethereum Solidity ABI 32-byte word encoder/decoder, packed encoder, and EIP-712 domain hashing
const std = @import("std");
import { AlloyErr } from "./errors.cp";
import { B256, Selector, keccak256, selectorFromSignature } from "./fixed_bytes.cp";
import { Bytes } from "./bytes.cp";
import { Address } from "./address.cp";
import { U256, U160 } from "./uint256.cp";
import { I256 } from "./signed.cp";
import { Keccak256, eip712HashStructRaw } from "./keccak.cp";

pub const ABI_WORD_SIZE: usize = 32;

// Round length up to next 32-byte ABI word boundary
pub fn abiPadLen(len: usize): usize {
    if (len == 0) { return 0; }
    return ((len + 31) / 32) * 32;
}

// ABI 32-byte word encoder
pub struct AbiEncoder {
    pub buf: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty,
    pub alloc: std.mem.Allocator;

    pub static fn init(alloc: std.mem.Allocator): AbiEncoder {
        return AbiEncoder{ buf: std.ArrayListUnmanaged(u8).empty, alloc: alloc };
    }

    pub static fn withSelector(alloc: std.mem.Allocator, sel: Selector): !AbiEncoder {
        let enc = AbiEncoder.init(alloc);
        errdefer enc.deinit();
        enc.buf.appendSlice(alloc, &sel.bytes)?;
        return enc;
    }

    pub static fn withSignature(alloc: std.mem.Allocator, sig: string): !AbiEncoder {
        return AbiEncoder.withSelector(alloc, selectorFromSignature(sig));
    }

    pub fn deinit(*_) {
        _.buf.deinit(_.alloc);
    }

    pub fn len(): usize { return _.buf.items.len; }
    pub fn asSlice(): []const u8 { return _.buf.items; }

    pub fn toOwnedSlice(*_): ![]u8 {
        return _.buf.toOwnedSlice(_.alloc);
    }

    pub fn toBytes(*_): !Bytes {
        const owned = _.buf.toOwnedSlice(_.alloc)?;
        return Bytes.fromOwned(_.alloc, owned);
    }

    pub fn encodeWord(*_, word: [32]u8): !void {
        _.buf.appendSlice(_.alloc, &word)?;
    }

    pub fn encodeB256(*_, v: B256): !void {
        _.buf.appendSlice(_.alloc, &v.bytes)?;
    }

    pub fn encodeU256(*_, v: U256): !void {
        const be = v.toBeBytes();
        _.buf.appendSlice(_.alloc, &be)?;
    }

    pub fn encodeI256(*_, v: I256): !void {
        const be = v.toBeBytes();
        _.buf.appendSlice(_.alloc, &be)?;
    }

    pub fn encodeU64(*_, v: u64): !void {
        _.encodeU256(U256.fromU64(v))?;
    }

    pub fn encodeU128(*_, v: u128): !void {
        _.encodeU256(U256.fromU128(v))?;
    }

    pub fn encodeI64(*_, v: i64): !void {
        _.encodeI256(I256.fromI64(v))?;
    }

    pub fn encodeBool(*_, v: bool): !void {
        let word: [32]u8 = [0; 32];
        word[31] = if (v) 1 else 0;
        _.buf.appendSlice(_.alloc, &word)?;
    }

    pub fn encodeAddress(*_, addr: Address): !void {
        const word = addr.intoWord();
        _.buf.appendSlice(_.alloc, &word.bytes)?;
    }

    // Encode fixed-size bytesN (right-padded to 32 bytes)
    pub fn encodeFixedBytes(*_, raw: []const u8): !void {
        if (raw.len > 32) {
            return AlloyErr.InvalidFixedBytesLength;
        }
        let word: [32]u8 = [0; 32];
        @memcpy(word[0..raw.len], raw);
        _.buf.appendSlice(_.alloc, &word)?;
    }

    // Encode dynamic bytes/string tail: 32-byte length + right-padded data
    pub fn encodeDynamicTail(*_, data: []const u8): !void {
        _.encodeU64(data.len as u64)?;
        if (data.len > 0) {
            _.buf.appendSlice(_.alloc, data)?;
            const rem = data.len % 32;
            if (rem != 0) {
                _.buf.appendNTimes(_.alloc, 0, 32 - rem)?;
            }
        }
    }

    // Encode a single dynamic bytes value (head offset 0x20 + tail)
    pub fn encodeSingleDynamicBytes(*_, data: []const u8): !void {
        _.encodeU64(32)?;
        _.encodeDynamicTail(data)?;
    }

    // Encode a dynamic U256[] array tail: length + elements
    pub fn encodeU256ArrayTail(*_, items: []const U256): !void {
        _.encodeU64(items.len as u64)?;
        let i: usize = 0;
        while (i < items.len) {
            _.encodeU256(items[i])?;
            i += 1;
        }
    }

    // Encode a dynamic Address[] array tail: length + elements
    pub fn encodeAddressArrayTail(*_, items: []const Address): !void {
        _.encodeU64(items.len as u64)?;
        let i: usize = 0;
        while (i < items.len) {
            _.encodeAddress(items[i])?;
            i += 1;
        }
    }
}

// Solidity `abi.encodePacked` tight encoder (no 32-byte padding)
pub struct AbiPackedEncoder {
    pub buf: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty,
    pub alloc: std.mem.Allocator;

    pub static fn init(alloc: std.mem.Allocator): AbiPackedEncoder {
        return AbiPackedEncoder{ buf: std.ArrayListUnmanaged(u8).empty, alloc: alloc };
    }

    pub fn deinit(*_) {
        _.buf.deinit(_.alloc);
    }

    pub fn asSlice(): []const u8 { return _.buf.items; }

    pub fn toOwnedSlice(*_): ![]u8 {
        return _.buf.toOwnedSlice(_.alloc);
    }

    pub fn packU8(*_, v: u8): !void { _.buf.append(_.alloc, v)?; }
    pub fn packBool(*_, v: bool): !void { _.buf.append(_.alloc, if (v) 1 else 0)?; }

    pub fn packU16(*_, v: u16): !void {
        let b: [2]u8 = [0; 2];
        std.mem.writeInt(u16, &b, v, .big);
        _.buf.appendSlice(_.alloc, &b)?;
    }

    pub fn packU32(*_, v: u32): !void {
        let b: [4]u8 = [0; 4];
        std.mem.writeInt(u32, &b, v, .big);
        _.buf.appendSlice(_.alloc, &b)?;
    }

    pub fn packU64(*_, v: u64): !void {
        let b: [8]u8 = [0; 8];
        std.mem.writeInt(u64, &b, v, .big);
        _.buf.appendSlice(_.alloc, &b)?;
    }

    pub fn packU256(*_, v: U256): !void {
        const be = v.toBeBytes();
        _.buf.appendSlice(_.alloc, &be)?;
    }

    pub fn packAddress(*_, addr: Address): !void {
        _.buf.appendSlice(_.alloc, &addr.bytes)?;
    }

    pub fn packB256(*_, v: B256): !void {
        _.buf.appendSlice(_.alloc, &v.bytes)?;
    }

    pub fn packBytes(*_, data: []const u8): !void {
        _.buf.appendSlice(_.alloc, data)?;
    }

    pub fn keccak256Hash(): B256 {
        return keccak256(_.buf.items);
    }
}

// ABI 32-byte word decoder
pub struct AbiDecoder {
    pub data: []const u8;
    pub pos: usize = 0;

    pub static fn init(data: []const u8): AbiDecoder {
        return AbiDecoder{ data: data, pos: 0 };
    }

    pub fn remaining(): usize {
        return _.data.len - _.pos;
    }

    pub fn readSelector(*_): !Selector {
        if (_.pos + 4 > _.data.len) {
            return AlloyErr.OutOfBounds;
        }
        const s = Selector.fromSlice(_.data[_.pos..(_.pos + 4)])?;
        _.pos += 4;
        return s;
    }

    pub fn readWord(*_): ![32]u8 {
        if (_.pos + 32 > _.data.len) {
            return AlloyErr.OutOfBounds;
        }
        let w: [32]u8 = [0; 32];
        @memcpy(&w, _.data[_.pos..(_.pos + 32)]);
        _.pos += 32;
        return w;
    }

    pub fn decodeB256(*_): !B256 {
        return B256.fromArray(_.readWord()?);
    }

    pub fn decodeU256(*_): !U256 {
        return U256.fromBeBytes(_.readWord()?);
    }

    pub fn decodeI256(*_): !I256 {
        return I256.fromBeBytes(_.readWord()?);
    }

    pub fn decodeU64(*_): !u64 {
        const u = _.decodeU256()?;
        return u.toU64();
    }

    pub fn decodeU128(*_): !u128 {
        const u = _.decodeU256()?;
        return u.toU128();
    }

    pub fn decodeBool(*_): !bool {
        const w = _.readWord()?;
        let i: usize = 0;
        while (i < 31) {
            if (w[i] != 0) { return AlloyErr.InvalidDigit; }
            i += 1;
        }
        if (w[31] == 0) { return false; }
        if (w[31] == 1) { return true; }
        return AlloyErr.InvalidDigit;
    }

    pub fn decodeAddress(*_): !Address {
        const w = _.readWord()?;
        let i: usize = 0;
        while (i < 12) {
            if (w[i] != 0) { return AlloyErr.InvalidAddressLength; }
            i += 1;
        }
        return Address.fromSlice(w[12..32]);
    }

    // Decode dynamic bytes given base offset of the tuple head
    pub fn decodeDynamicBytesAt(*_, base_offset: usize): ![]const u8 {
        const rel_off = (_.decodeU64()?) as usize;
        const start = base_offset + rel_off;
        if (start + 32 > _.data.len) {
            return AlloyErr.OutOfBounds;
        }
        const len_u256 = U256.fromBeSlice(_.data[start..(start + 32)])?;
        const byte_len = (len_u256.toU64()?) as usize;
        const data_start = start + 32;
        if (data_start + byte_len > _.data.len) {
            return AlloyErr.OutOfBounds;
        }
        return _.data[data_start..(data_start + byte_len)];
    }
}

// EIP-712 Domain Separator builder
pub struct Eip712Domain {
    pub name: string? = null;
    pub version: string? = null;
    pub chain_id: u64? = null;
    pub verifying_contract: Address? = null;
    pub salt: B256? = null;

    pub fn computeTypeHash(alloc: std.mem.Allocator): !B256 {
        let s: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty;
        defer s.deinit(alloc);
        s.appendSlice(alloc, "EIP712Domain(")?;
        let first = true;
        if (_.name != null) {
            if (!first) { s.append(alloc, ',')?; }
            s.appendSlice(alloc, "string name")?;
            first = false;
        }
        if (_.version != null) {
            if (!first) { s.append(alloc, ',')?; }
            s.appendSlice(alloc, "string version")?;
            first = false;
        }
        if (_.chain_id != null) {
            if (!first) { s.append(alloc, ',')?; }
            s.appendSlice(alloc, "uint256 chainId")?;
            first = false;
        }
        if (_.verifying_contract != null) {
            if (!first) { s.append(alloc, ',')?; }
            s.appendSlice(alloc, "address verifyingContract")?;
            first = false;
        }
        if (_.salt != null) {
            if (!first) { s.append(alloc, ',')?; }
            s.appendSlice(alloc, "bytes32 salt")?;
        }
        s.append(alloc, ')')?;
        return keccak256(s.items);
    }

    pub fn separator(alloc: std.mem.Allocator): !B256 {
        const type_hash = _.computeTypeHash(alloc)?;
        let enc = AbiEncoder.init(alloc);
        defer enc.deinit();
        enc.encodeB256(type_hash)?;
        if (n := _.name) {
            enc.encodeB256(keccak256(n))?;
        }
        if (v := _.version) {
            enc.encodeB256(keccak256(v))?;
        }
        if (cid := _.chain_id) {
            enc.encodeU64(cid)?;
        }
        if (vc := _.verifying_contract) {
            enc.encodeAddress(vc)?;
        }
        if (slt := _.salt) {
            enc.encodeB256(slt)?;
        }
        return keccak256(enc.asSlice());
    }

    pub fn signingHash(alloc: std.mem.Allocator, struct_hash: B256): !B256 {
        const dom = _.separator(alloc)?;
        return B256.fromArray(eip712HashStructRaw(dom.bytes, struct_hash.bytes));
    }
}
