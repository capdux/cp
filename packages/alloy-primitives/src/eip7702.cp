// EIP-7702 Delegation Designator & Authorization, EIP-2930 & EIP-4844 transaction primitives
// Built on alloy-primitives Address, B256, U256, Bytes, Signature, TxKind, and RlpEncoder/RlpDecoder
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
import { TxType } from "./tx_primitives.cp";

// EIP-7702 delegation designator prefix: 0xef0100 followed by 20-byte target address (23 bytes total)
pub const EIP7702_MAGIC: u8 = 0x05;
pub const EIP7702_DELEGATION_PREFIX: [3]u8 = [0xef, 0x01, 0x00];
pub const EIP7702_DELEGATION_LEN: usize = 23;

pub fn isEip7702DelegationCode(code: []const u8): bool {
    if (code.len != EIP7702_DELEGATION_LEN) {
        return false;
    }
    return code[0] == 0xef && code[1] == 0x01 && code[2] == 0x00;
}

pub fn parseEip7702Delegation(code: []const u8): Address? {
    if (!isEip7702DelegationCode(code)) {
        return null;
    }
    return Address.fromSlice(code[3..23]) catch return null;
}

pub fn encodeEip7702Delegation(target: Address): [23]u8 {
    let out: [23]u8 = [0; 23];
    out[0] = 0xef;
    out[1] = 0x01;
    out[2] = 0x00;
    @memcpy(out[3..23], &target.bytes);
    return out;
}

// EIP-7702 Authorization tuple: [chain_id, address, nonce]
pub struct Authorization {
    pub chain_id: U256 = U256.ZERO;
    pub address: Address = Address.ZERO;
    pub nonce: u64 = 0;

    pub static fn init(chain_id: U256, address: Address, nonce: u64): Authorization {
        return Authorization{
            chain_id: chain_id,
            address: address,
            nonce: nonce,
        };
    }

    pub fn isCrossChain(): bool {
        return _.chain_id.isZero();
    }

    // Signing payload: 0x05 || rlp([chain_id, address, nonce])
    pub fn encodeForSigning(alloc: std.mem.Allocator): ![]u8 {
        let body = RlpEncoder.init(alloc);
        defer body.deinit();
        body.encodeU256(_.chain_id)?;
        body.encodeAddress(_.address)?;
        body.encodeU64(_.nonce)?;

        let wrapped = RlpEncoder.init(alloc);
        defer wrapped.deinit();
        wrapped.encodeRawListPayload(body.asSlice())?;

        let out = unsafe { alloc.alloc(u8, 1 + wrapped.len()) }?;
        out[0] = EIP7702_MAGIC;
        @memcpy(out[1..], wrapped.asSlice());
        return out;
    }

    pub fn signatureHash(alloc: std.mem.Allocator): !B256 {
        const raw = _.encodeForSigning(alloc)?;
        defer { unsafe { alloc.free(raw); } }
        return keccak256(raw);
    }

    pub fn eql(other: Authorization): bool {
        return _.chain_id.eql(other.chain_id) &&
               _.address.eql(other.address) &&
               _.nonce == other.nonce;
    }
}

pub struct SignedAuthorization {
    pub inner: Authorization;
    pub y_parity: u8;
    pub r: U256;
    pub s: U256;

    pub static fn init(auth: Authorization, sig: Signature): SignedAuthorization {
        return SignedAuthorization{
            inner: auth,
            y_parity: sig.parityByte(),
            r: sig.r,
            s: sig.s,
        };
    }

    pub fn rlpEncode(alloc: std.mem.Allocator): ![]u8 {
        let body = RlpEncoder.init(alloc);
        defer body.deinit();
        body.encodeU256(_.inner.chain_id)?;
        body.encodeAddress(_.inner.address)?;
        body.encodeU64(_.inner.nonce)?;
        body.encodeU8(_.y_parity)?;
        body.encodeU256(_.r)?;
        body.encodeU256(_.s)?;

        let outer = RlpEncoder.init(alloc);
        errdefer outer.deinit();
        outer.encodeRawListPayload(body.asSlice())?;
        return outer.toOwnedSlice();
    }

    pub static fn rlpDecode(input: []const u8): !SignedAuthorization {
        let dec_root = RlpDecoder.init(input);
        let list = dec_root.enterList()?;
        const cid = list.decodeU256()?;
        const addr = list.decodeAddress()?;
        const nonce = list.decodeU64()?;
        const yp = list.decodeU8()?;
        const r = list.decodeU256()?;
        const s = list.decodeU256()?;
        return SignedAuthorization{
            inner: Authorization{ chain_id: cid, address: addr, nonce: nonce },
            y_parity: yp,
            r: r,
            s: s,
        };
    }

    pub fn signature(): Signature {
        return Signature.init(_.r, _.s, _.y_parity != 0);
    }
}

// EIP-2930 transaction (type 0x01)
pub struct TxEip2930 {
    pub chain_id: ChainId = 1;
    pub nonce: u64 = 0;
    pub gas_price: u128 = 0;
    pub gas_limit: u64 = 21000;
    pub to: TxKind = TxKind.CREATE;
    pub value: U256 = U256.ZERO;
    pub input: Bytes = Bytes.empty();
    pub access_list: []const AccessListItem = &.{},

    pub fn deinit(*_) {
        _.input.deinit();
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

    pub fn encodeForSigning(alloc: std.mem.Allocator): ![]u8 {
        let body = RlpEncoder.init(alloc);
        defer body.deinit();
        body.encodeU64(_.chain_id)?;
        body.encodeU64(_.nonce)?;
        body.encodeU128(_.gas_price)?;
        body.encodeU64(_.gas_limit)?;
        body.encodeTxKind(_.to)?;
        body.encodeU256(_.value)?;
        body.encodeAlloyBytes(_.input)?;
        const al_raw = TxEip2930.encodeAccessList(alloc, _.access_list)?;
        defer { unsafe { alloc.free(al_raw); } }
        body.buf.appendSlice(alloc, al_raw)?;

        let wrapped = RlpEncoder.init(alloc);
        defer wrapped.deinit();
        wrapped.encodeRawListPayload(body.asSlice())?;

        let out = unsafe { alloc.alloc(u8, 1 + wrapped.len()) }?;
        out[0] = TxType.Eip2930.asByte();
        @memcpy(out[1..], wrapped.asSlice());
        return out;
    }

    pub fn signatureHash(alloc: std.mem.Allocator): !B256 {
        const raw = _.encodeForSigning(alloc)?;
        defer { unsafe { alloc.free(raw); } }
        return keccak256(raw);
    }
}

// EIP-4844 Blob transaction (type 0x03)
pub const GAS_PER_BLOB: u64 = 131072;

pub struct TxEip4844 {
    pub chain_id: ChainId = 1;
    pub nonce: u64 = 0;
    pub max_priority_fee_per_gas: u128 = 0;
    pub max_fee_per_gas: u128 = 0;
    pub gas_limit: u64 = 21000;
    pub to: Address = Address.ZERO;
    pub value: U256 = U256.ZERO;
    pub input: Bytes = Bytes.empty();
    pub max_fee_per_blob_gas: u128 = 0;
    pub blob_versioned_hashes: []const B256 = &.{},

    pub fn deinit(*_) {
        _.input.deinit();
    }

    pub fn blobGasUsed(): u64 {
        return (_.blob_versioned_hashes.len as u64) * GAS_PER_BLOB;
    }

    pub fn maxBlobCost(): U256 {
        return U256.fromU128(_.max_fee_per_blob_gas).wrappingMul(U256.fromU64(_.blobGasUsed()));
    }

    pub fn encodeForSigning(alloc: std.mem.Allocator): ![]u8 {
        let body = RlpEncoder.init(alloc);
        defer body.deinit();
        body.encodeU64(_.chain_id)?;
        body.encodeU64(_.nonce)?;
        body.encodeU128(_.max_priority_fee_per_gas)?;
        body.encodeU128(_.max_fee_per_gas)?;
        body.encodeU64(_.gas_limit)?;
        body.encodeAddress(_.to)?;
        body.encodeU256(_.value)?;
        body.encodeAlloyBytes(_.input)?;
        body.encodeEmptyList()?; // empty access list
        body.encodeU128(_.max_fee_per_blob_gas)?;
        let hashes_body = RlpEncoder.init(alloc);
        defer hashes_body.deinit();
        let i: usize = 0;
        while (i < _.blob_versioned_hashes.len) {
            hashes_body.encodeB256(_.blob_versioned_hashes[i])?;
            i += 1;
        }
        body.encodeRawListPayload(hashes_body.asSlice())?;

        let wrapped = RlpEncoder.init(alloc);
        defer wrapped.deinit();
        wrapped.encodeRawListPayload(body.asSlice())?;

        let out = unsafe { alloc.alloc(u8, 1 + wrapped.len()) }?;
        out[0] = TxType.Eip4844.asByte();
        @memcpy(out[1..], wrapped.asSlice());
        return out;
    }

    pub fn signatureHash(alloc: std.mem.Allocator): !B256 {
        const raw = _.encodeForSigning(alloc)?;
        defer { unsafe { alloc.free(raw); } }
        return keccak256(raw);
    }
}
