// Full Ethereum RLP (Recursive Length Prefix) streaming encoder & decoder for all alloy-primitives types
// Strictly enforces Yellow Paper Appendix B canonical encoding rules
const std = @import("std");
import {
    AlloyErr, RlpHeader, rlpEncodeLength, rlpEncodeBytes, rlpEncodeU64,
    rlpDecodeHeader, rlpDecodeBytes,
} from "./errors.cp";
import { B64, B128, B256, B512, Selector } from "./fixed_bytes.cp";
import { Bytes } from "./bytes.cp";
import { Address } from "./address.cp";
import { Bloom } from "./bloom.cp";
import { U256, U160 } from "./uint256.cp";
import { I256 } from "./signed.cp";
import { Log, LogData } from "./log.cp";
import { Signature } from "./signature.cp";
import { TxKind } from "./common.cp";

// Compute exact RLP encoded length of a byte slice without allocating
pub fn rlpBytesEncodedLen(data: []const u8): usize {
    if (data.len == 1 && data[0] < 0x80) {
        return 1;
    }
    if (data.len < 56) {
        return 1 + data.len;
    }
    return 1 + byteLenUsize(data.len) + data.len;
}

// Compute exact RLP encoded length of a list given its payload byte length
pub fn rlpListEncodedLen(payload_len: usize): usize {
    if (payload_len < 56) {
        return 1 + payload_len;
    }
    return 1 + byteLenUsize(payload_len) + payload_len;
}

pub fn rlpU64EncodedLen(val: u64): usize {
    if (val == 0) { return 1; }
    if (val < 0x80) { return 1; }
    return 1 + byteLenU64(val);
}

pub fn rlpU128EncodedLen(val: u128): usize {
    if (val == 0) { return 1; }
    if (val < 0x80) { return 1; }
    let tmp = val;
    let count: usize = 0;
    while (tmp > 0) {
        tmp >>= 8;
        count += 1;
    }
    return 1 + count;
}

pub fn rlpU256EncodedLen(val: U256): usize {
    if (val.isZero()) { return 1; }
    const bl = val.byteLen();
    if (bl == 1 && val.limbs[0] < 0x80) {
        return 1;
    }
    return 1 + bl;
}

fn byteLenUsize(v: usize): usize {
    let tmp = v;
    let c: usize = 0;
    while (tmp > 0) {
        tmp >>= 8;
        c += 1;
    }
    return c;
}

fn byteLenU64(v: u64): usize {
    let tmp = v;
    let c: usize = 0;
    while (tmp > 0) {
        tmp >>= 8;
        c += 1;
    }
    return c;
}

// Streaming RLP encoder supporting nested lists and all alloy-primitives types
pub struct RlpEncoder {
    pub buf: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty,
    pub alloc: std.mem.Allocator;

    pub static fn init(alloc: std.mem.Allocator): RlpEncoder {
        return RlpEncoder{ buf: std.ArrayListUnmanaged(u8).empty, alloc: alloc };
    }

    pub static fn withCapacity(alloc: std.mem.Allocator, cap: usize): !RlpEncoder {
        let b: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty;
        b.ensureTotalCapacity(alloc, cap)?;
        return RlpEncoder{ buf: b, alloc: alloc };
    }

    pub fn deinit(*_) {
        _.buf.deinit(_.alloc);
    }

    pub fn clear(*_) {
        _.buf.clearRetainingCapacity();
    }

    pub fn len(): usize {
        return _.buf.items.len;
    }

    pub fn asSlice(): []const u8 {
        return _.buf.items;
    }

    pub fn toOwnedSlice(*_): ![]u8 {
        return _.buf.toOwnedSlice(_.alloc);
    }

    pub fn toBytes(*_): !Bytes {
        const owned = _.buf.toOwnedSlice(_.alloc)?;
        return Bytes.fromOwned(_.alloc, owned);
    }

    pub fn encodeBool(*_, val: bool): !void {
        _.buf.append(_.alloc, if (val) 0x01 else 0x80)?;
    }

    pub fn encodeU8(*_, val: u8): !void {
        if (val == 0) {
            _.buf.append(_.alloc, 0x80)?;
        } else if (val < 0x80) {
            _.buf.append(_.alloc, val)?;
        } else {
            _.buf.append(_.alloc, 0x81)?;
            _.buf.append(_.alloc, val)?;
        }
    }

    pub fn encodeU16(*_, val: u16): !void {
        rlpEncodeU64(val as u64, &_.buf, _.alloc)?;
    }

    pub fn encodeU32(*_, val: u32): !void {
        rlpEncodeU64(val as u64, &_.buf, _.alloc)?;
    }

    pub fn encodeU64(*_, val: u64): !void {
        rlpEncodeU64(val, &_.buf, _.alloc)?;
    }

    pub fn encodeU128(*_, val: u128): !void {
        if (val == 0) {
            _.buf.append(_.alloc, 0x80)?;
            return;
        }
        if (val < 0x80) {
            _.buf.append(_.alloc, val as u8)?;
            return;
        }
        let tmp_buf: [16]u8 = [0; 16];
        std.mem.writeInt(u128, &tmp_buf, val, .big);
        let start: usize = 0;
        while (start < 16 && tmp_buf[start] == 0) {
            start += 1;
        }
        rlpEncodeBytes(tmp_buf[start..16], &_.buf, _.alloc)?;
    }

    pub fn encodeU256(*_, val: U256): !void {
        if (val.isZero()) {
            _.buf.append(_.alloc, 0x80)?;
            return;
        }
        const be = val.toBeBytes();
        let start: usize = 0;
        while (start < 32 && be[start] == 0) {
            start += 1;
        }
        rlpEncodeBytes(be[start..32], &_.buf, _.alloc)?;
    }

    pub fn encodeU160(*_, val: U160): !void {
        _.encodeU256(val.toU256())?;
    }

    pub fn encodeBytes(*_, data: []const u8): !void {
        rlpEncodeBytes(data, &_.buf, _.alloc)?;
    }

    pub fn encodeAlloyBytes(*_, b: Bytes): !void {
        rlpEncodeBytes(b.asSlice(), &_.buf, _.alloc)?;
    }

    pub fn encodeString(*_, s: string): !void {
        rlpEncodeBytes(s, &_.buf, _.alloc)?;
    }

    pub fn encodeAddress(*_, addr: Address): !void {
        rlpEncodeBytes(&addr.bytes, &_.buf, _.alloc)?;
    }

    pub fn encodeB64(*_, v: B64): !void {
        rlpEncodeBytes(&v.bytes, &_.buf, _.alloc)?;
    }

    pub fn encodeB128(*_, v: B128): !void {
        rlpEncodeBytes(&v.bytes, &_.buf, _.alloc)?;
    }

    pub fn encodeB256(*_, v: B256): !void {
        rlpEncodeBytes(&v.bytes, &_.buf, _.alloc)?;
    }

    pub fn encodeB512(*_, v: B512): !void {
        rlpEncodeBytes(&v.bytes, &_.buf, _.alloc)?;
    }

    pub fn encodeSelector(*_, s: Selector): !void {
        rlpEncodeBytes(&s.bytes, &_.buf, _.alloc)?;
    }

    pub fn encodeBloom(*_, b: Bloom): !void {
        rlpEncodeBytes(&b.bytes, &_.buf, _.alloc)?;
    }

    pub fn encodeTxKind(*_, kind: TxKind): !void {
        switch (kind.tag) {
            .Create => _.buf.append(_.alloc, 0x80)?,
            .Call => rlpEncodeBytes(&kind.target.bytes, &_.buf, _.alloc)?,
        }
    }

    pub fn encodeListHeader(*_, payload_len: usize): !void {
        rlpEncodeLength(payload_len, 0xc0, &_.buf, _.alloc)?;
    }

    pub fn encodeRawListPayload(*_, payload: []const u8): !void {
        rlpEncodeLength(payload.len, 0xc0, &_.buf, _.alloc)?;
        _.buf.appendSlice(_.alloc, payload)?;
    }

    pub fn encodeEmptyList(*_): !void {
        _.buf.append(_.alloc, 0xc0)?;
    }

    pub fn encodeLog(*_, log_item: Log): !void {
        let encoded = log_item.rlpEncode(_.alloc)?;
        defer { unsafe { _.alloc.free(encoded); } }
        _.buf.appendSlice(_.alloc, encoded)?;
    }

    pub fn encodeSignature(*_, sig: Signature, chain_id: u64?): !void {
        let body = RlpEncoder.init(_.alloc);
        defer body.deinit();
        if (cid := chain_id) {
            const v_val = sig.eip155V(cid)?;
            body.encodeU64(v_val)?;
        } else {
            body.encodeU64(sig.legacyV())?;
        }
        body.encodeU256(sig.r)?;
        body.encodeU256(sig.s)?;
        _.encodeRawListPayload(body.asSlice())?;
    }
}

// Streaming RLP decoder with strict canonical validation
pub struct RlpDecoder {
    pub data: []const u8;
    pub pos: usize = 0;

    pub static fn init(data: []const u8): RlpDecoder {
        return RlpDecoder{ data: data, pos: 0 };
    }

    pub fn remaining(): usize {
        return _.data.len - _.pos;
    }

    pub fn isEmpty(): bool {
        return _.pos >= _.data.len;
    }

    pub fn peekHeader(): !RlpHeader {
        return rlpDecodeHeader(_.data[_.pos..]);
    }

    pub fn decodeHeader(*_): !RlpHeader {
        const hdr = rlpDecodeHeader(_.data[_.pos..])?;
        _.pos += hdr.header_length;
        return hdr;
    }

    pub fn decodeBytesSlice(*_): ![]const u8 {
        const dec_res = rlpDecodeBytes(_.data[_.pos..])?;
        _.pos += dec_res.consumed;
        return dec_res.payload;
    }

    pub fn decodeBytes(*_, alloc: std.mem.Allocator): !Bytes {
        const s = _.decodeBytesSlice()?;
        return Bytes.fromSlice(alloc, s);
    }

    pub fn decodeBool(*_): !bool {
        const s = _.decodeBytesSlice()?;
        if (s.len == 0) { return false; }
        if (s.len == 1 && s[0] == 1) { return true; }
        return AlloyErr.InvalidRlpHeader;
    }

    pub fn decodeU8(*_): !u8 {
        const v = _.decodeU64()?;
        if (v > 255) { return AlloyErr.Overflow; }
        return v as u8;
    }

    pub fn decodeU16(*_): !u16 {
        const v = _.decodeU64()?;
        if (v > 65535) { return AlloyErr.Overflow; }
        return v as u16;
    }

    pub fn decodeU32(*_): !u32 {
        const v = _.decodeU64()?;
        if (v > 0xffffffff) { return AlloyErr.Overflow; }
        return v as u32;
    }

    pub fn decodeU64(*_): !u64 {
        const s = _.decodeBytesSlice()?;
        if (s.len == 0) { return 0; }
        if (s.len > 8) { return AlloyErr.Overflow; }
        if (s[0] == 0) { return AlloyErr.InvalidRlpHeader; }
        let acc: u64 = 0;
        let i: usize = 0;
        while (i < s.len) {
            acc = (acc << 8) | (s[i] as u64);
            i += 1;
        }
        return acc;
    }

    pub fn decodeU128(*_): !u128 {
        const s = _.decodeBytesSlice()?;
        if (s.len == 0) { return 0; }
        if (s.len > 16) { return AlloyErr.Overflow; }
        if (s[0] == 0) { return AlloyErr.InvalidRlpHeader; }
        let acc: u128 = 0;
        let i: usize = 0;
        while (i < s.len) {
            acc = (acc << 8) | (s[i] as u128);
            i += 1;
        }
        return acc;
    }

    pub fn decodeU256(*_): !U256 {
        const s = _.decodeBytesSlice()?;
        if (s.len > 0 && s[0] == 0) {
            return AlloyErr.InvalidRlpHeader;
        }
        return U256.fromBeSlice(s);
    }

    pub fn decodeAddress(*_): !Address {
        const s = _.decodeBytesSlice()?;
        return Address.fromSlice(s);
    }

    pub fn decodeB64(*_): !B64 {
        const s = _.decodeBytesSlice()?;
        return B64.fromSlice(s);
    }

    pub fn decodeB128(*_): !B128 {
        const s = _.decodeBytesSlice()?;
        return B128.fromSlice(s);
    }

    pub fn decodeB256(*_): !B256 {
        const s = _.decodeBytesSlice()?;
        return B256.fromSlice(s);
    }

    pub fn decodeB512(*_): !B512 {
        const s = _.decodeBytesSlice()?;
        return B512.fromSlice(s);
    }

    pub fn decodeBloom(*_): !Bloom {
        const s = _.decodeBytesSlice()?;
        return Bloom.fromSlice(s);
    }

    pub fn decodeTxKind(*_): !TxKind {
        const s = _.decodeBytesSlice()?;
        if (s.len == 0) {
            return TxKind.create();
        }
        if (s.len == 20) {
            return TxKind.call(Address.fromSlice(s)?);
        }
        return AlloyErr.InvalidTxKind;
    }

    // Enter a nested RLP list and return a sub-decoder scoped to its payload
    pub fn enterList(*_): !RlpDecoder {
        const hdr = rlpDecodeHeader(_.data[_.pos..])?;
        if (!hdr.is_list) {
            return AlloyErr.RlpListExpected;
        }
        const start = _.pos + hdr.header_length;
        const end = start + hdr.payload_length;
        _.pos = end;
        return RlpDecoder.init(_.data[start..end]);
    }

    pub fn decodeLog(*_, alloc: std.mem.Allocator): !Log {
        let list = _.enterList()?;
        const addr = list.decodeAddress()?;
        let topics_dec = list.enterList()?;
        let topics_arr: [4]B256 = [B256.ZERO, B256.ZERO, B256.ZERO, B256.ZERO];
        let count: usize = 0;
        while (!topics_dec.isEmpty()) {
            if (count >= 4) {
                return AlloyErr.TooManyTopics;
            }
            topics_arr[count] = topics_dec.decodeB256()?;
            count += 1;
        }
        const payload = list.decodeBytes(alloc)?;
        return Log.init(addr, topics_arr[0..count], payload);
    }

    pub fn decodeSignature(*_): !Signature {
        let list = _.enterList()?;
        const v_val = list.decodeU64()?;
        const r = list.decodeU256()?;
        const s = list.decodeU256()?;
        return Signature.fromRsAndV(r, s, v_val);
    }

    // Skip one complete RLP item (string or list)
    pub fn skipItem(*_): !void {
        const hdr = rlpDecodeHeader(_.data[_.pos..])?;
        _.pos += hdr.header_length + hdr.payload_length;
    }

    // Count items inside the remaining bytes of a list decoder without advancing
    pub fn countItems(): !usize {
        let copy = RlpDecoder{ data: _.data, pos: _.pos };
        let count: usize = 0;
        while (!copy.isEmpty()) {
            copy.skipItem()?;
            count += 1;
        }
        return count;
    }
}
