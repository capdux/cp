// Ethereum EIP-2718 transaction envelope primitives (Legacy, EIP-2930, EIP-1559, EIP-4844, EIP-7702)
// Built directly on alloy-primitives Address, B256, U256, Bytes, Signature, TxKind, and RlpEncoder/RlpDecoder
const std = @import("std");
import { AlloyErr } from "./errors.cp";
import { B256, ChainId, keccak256 } from "./fixed_bytes.cp";
import { Bytes } from "./bytes.cp";
import { Address } from "./address.cp";
import { U256 } from "./uint256.cp";
import { Signature } from "./signature.cp";
import { TxKind } from "./common.cp";
import { RlpEncoder, RlpDecoder } from "./rlp_codec.cp";
import { AccessListItem } from "./wide_ints.cp";

pub enum TxType {
    Legacy,
    Eip2930,
    Eip1559,
    Eip4844,
    Eip7702,

    pub fn asByte(): u8 {
        return switch (_) {
            .Legacy => 0x00,
            .Eip2930 => 0x01,
            .Eip1559 => 0x02,
            .Eip4844 => 0x03,
            .Eip7702 => 0x04,
        };
    }

    pub static fn fromByte(b: u8): !TxType {
        return switch (b) {
            0x00 => .Legacy,
            0x01 => .Eip2930,
            0x02 => .Eip1559,
            0x03 => .Eip4844,
            0x04 => .Eip7702,
            else => AlloyErr.InvalidTxKind,
        };
    }

    pub fn isTyped(): bool {
        return _ != .Legacy;
    }

    pub fn isLegacy(): bool {
        return _ == .Legacy;
    }
}

pub struct TxLegacy {
    pub chain_id: ChainId? = null;
    pub nonce: u64 = 0;
    pub gas_price: u128 = 0;
    pub gas_limit: u64 = 21000;
    pub to: TxKind = TxKind.CREATE;
    pub value: U256 = U256.ZERO;
    pub input: Bytes = Bytes.empty();

    pub fn deinit(*_) {
        _.input.deinit();
    }

    // Encode unsigned payload for signing (EIP-155 if chain_id is set)
    pub fn encodeForSigning(alloc: std.mem.Allocator): ![]u8 {
        let body = RlpEncoder.init(alloc);
        defer body.deinit();
        body.encodeU64(_.nonce)?;
        body.encodeU128(_.gas_price)?;
        body.encodeU64(_.gas_limit)?;
        body.encodeTxKind(_.to)?;
        body.encodeU256(_.value)?;
        body.encodeAlloyBytes(_.input)?;
        if (cid := _.chain_id) {
            body.encodeU64(cid)?;
            body.encodeU64(0)?;
            body.encodeU64(0)?;
        }
        let outer = RlpEncoder.init(alloc);
        errdefer outer.deinit();
        outer.encodeRawListPayload(body.asSlice())?;
        return outer.toOwnedSlice();
    }

    pub fn signatureHash(alloc: std.mem.Allocator): !B256 {
        const raw = _.encodeForSigning(alloc)?;
        defer { unsafe { alloc.free(raw); } }
        return keccak256(raw);
    }

    pub fn encodeSigned(alloc: std.mem.Allocator, sig: Signature): ![]u8 {
        let body = RlpEncoder.init(alloc);
        defer body.deinit();
        body.encodeU64(_.nonce)?;
        body.encodeU128(_.gas_price)?;
        body.encodeU64(_.gas_limit)?;
        body.encodeTxKind(_.to)?;
        body.encodeU256(_.value)?;
        body.encodeAlloyBytes(_.input)?;
        if (cid := _.chain_id) {
            body.encodeU64(sig.eip155V(cid)?)?;
        } else {
            body.encodeU64(sig.legacyV())?;
        }
        body.encodeU256(sig.r)?;
        body.encodeU256(sig.s)?;
        let outer = RlpEncoder.init(alloc);
        errdefer outer.deinit();
        outer.encodeRawListPayload(body.asSlice())?;
        return outer.toOwnedSlice();
    }

    pub fn txHash(alloc: std.mem.Allocator, sig: Signature): !B256 {
        const raw = _.encodeSigned(alloc, sig)?;
        defer { unsafe { alloc.free(raw); } }
        return keccak256(raw);
    }

    pub fn maxCost(): U256 {
        const fee = U256.fromU128(_.gas_price).wrappingMul(U256.fromU64(_.gas_limit));
        return _.value.wrappingAdd(fee);
    }
}

pub struct TxEip1559 {
    pub chain_id: ChainId = 1;
    pub nonce: u64 = 0;
    pub max_priority_fee_per_gas: u128 = 0;
    pub max_fee_per_gas: u128 = 0;
    pub gas_limit: u64 = 21000;
    pub to: TxKind = TxKind.CREATE;
    pub value: U256 = U256.ZERO;
    pub input: Bytes = Bytes.empty();
    pub access_list: []const AccessListItem = &.{},

    pub fn deinit(*_) {
        _.input.deinit();
    }

    pub fn effectiveGasPrice(base_fee: u128): u128 {
        if (_.max_fee_per_gas <= base_fee) {
            return _.max_fee_per_gas;
        }
        const tip = _.max_fee_per_gas - base_fee;
        const actual_tip = if (tip < _.max_priority_fee_per_gas) tip else _.max_priority_fee_per_gas;
        return base_fee + actual_tip;
    }

    static fn encodeAccessList(alloc: std.mem.Allocator, items: []const AccessListItem): ![]u8 {
        let list_body = RlpEncoder.init(alloc);
        defer list_body.deinit();
        let i: usize = 0;
        while (i < items.len) {
            let item_body = RlpEncoder.init(alloc);
            defer item_body.deinit();
            item_body.encodeAddress(items[i].address)?;
            let keys_body = RlpEncoder.init(alloc);
            defer keys_body.deinit();
            let j: usize = 0;
            while (j < items[i].storage_keys.len) {
                keys_body.encodeB256(items[i].storage_keys[j])?;
                j += 1;
            }
            item_body.encodeRawListPayload(keys_body.asSlice())?;
            list_body.encodeRawListPayload(item_body.asSlice())?;
            i += 1;
        }
        let outer = RlpEncoder.init(alloc);
        errdefer outer.deinit();
        outer.encodeRawListPayload(list_body.asSlice())?;
        return outer.toOwnedSlice();
    }

    // EIP-1559 signing payload: 0x02 || rlp([chain_id, nonce, max_priority_fee, max_fee, gas_limit, to, value, input, access_list])
    pub fn encodeForSigning(alloc: std.mem.Allocator): ![]u8 {
        let body = RlpEncoder.init(alloc);
        defer body.deinit();
        body.encodeU64(_.chain_id)?;
        body.encodeU64(_.nonce)?;
        body.encodeU128(_.max_priority_fee_per_gas)?;
        body.encodeU128(_.max_fee_per_gas)?;
        body.encodeU64(_.gas_limit)?;
        body.encodeTxKind(_.to)?;
        body.encodeU256(_.value)?;
        body.encodeAlloyBytes(_.input)?;
        const al_raw = TxEip1559.encodeAccessList(alloc, _.access_list)?;
        defer { unsafe { alloc.free(al_raw); } }
        body.buf.appendSlice(alloc, al_raw)?;

        let out: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, TxType.Eip1559.asByte())?;
        let wrapped = RlpEncoder.init(alloc);
        defer wrapped.deinit();
        wrapped.encodeRawListPayload(body.asSlice())?;
        out.appendSlice(alloc, wrapped.asSlice())?;
        return out.toOwnedSlice(alloc);
    }

    pub fn signatureHash(alloc: std.mem.Allocator): !B256 {
        const raw = _.encodeForSigning(alloc)?;
        defer { unsafe { alloc.free(raw); } }
        return keccak256(raw);
    }

    // EIP-2718 signed envelope: 0x02 || rlp([..., y_parity, r, s])
    pub fn encodeSigned2718(alloc: std.mem.Allocator, sig: Signature): ![]u8 {
        let body = RlpEncoder.init(alloc);
        defer body.deinit();
        body.encodeU64(_.chain_id)?;
        body.encodeU64(_.nonce)?;
        body.encodeU128(_.max_priority_fee_per_gas)?;
        body.encodeU128(_.max_fee_per_gas)?;
        body.encodeU64(_.gas_limit)?;
        body.encodeTxKind(_.to)?;
        body.encodeU256(_.value)?;
        body.encodeAlloyBytes(_.input)?;
        const al_raw = TxEip1559.encodeAccessList(alloc, _.access_list)?;
        defer { unsafe { alloc.free(al_raw); } }
        body.buf.appendSlice(alloc, al_raw)?;
        body.encodeU8(sig.parityByte())?;
        body.encodeU256(sig.r)?;
        body.encodeU256(sig.s)?;

        let out: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, TxType.Eip1559.asByte())?;
        let wrapped = RlpEncoder.init(alloc);
        defer wrapped.deinit();
        wrapped.encodeRawListPayload(body.asSlice())?;
        out.appendSlice(alloc, wrapped.asSlice())?;
        return out.toOwnedSlice(alloc);
    }

    pub fn txHash(alloc: std.mem.Allocator, sig: Signature): !B256 {
        const raw = _.encodeSigned2718(alloc, sig)?;
        defer { unsafe { alloc.free(raw); } }
        return keccak256(raw);
    }

    pub fn maxCost(): U256 {
        const fee = U256.fromU128(_.max_fee_per_gas).wrappingMul(U256.fromU64(_.gas_limit));
        return _.value.wrappingAdd(fee);
    }
}

// Compute intrinsic gas cost of a transaction (Yellow Paper + EIP-2028 + EIP-2930 + EIP-3860)
pub fn calcIntrinsicGas(
    is_create: bool,
    input: []const u8,
    access_list_addrs: usize,
    access_list_keys: usize,
): u64 {
    let gas: u64 = if (is_create) 53000 else 21000;
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == 0) {
            gas += 4;
        } else {
            gas += 16;
        }
        i += 1;
    }
    if (is_create && input.len > 0) {
        const words = ((input.len + 31) / 32) as u64;
        gas += words * 2; // EIP-3860 initcode word cost
    }
    gas += (access_list_addrs as u64) * 2400;
    gas += (access_list_keys as u64) * 1900;
    return gas;
}
