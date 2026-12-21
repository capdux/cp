// EVM 256-bit word semantics (SIGNEXTEND, BYTE, SAR, SDIV, SMOD, SLT, SGT, ADDMOD, MULMOD, EXP, CLZ)
// and Ethereum consensus primitives (EIP-4895 Withdrawal, Receipt status, Block Header hashing)
const std = @import("std");
import { AlloyErr } from "./errors.cp";
import { B256, B64, keccak256 } from "./fixed_bytes.cp";
import { Address } from "./address.cp";
import { Bloom } from "./bloom.cp";
import { U256 } from "./uint256.cp";
import { I256 } from "./signed.cp";
import { RlpEncoder, RlpDecoder } from "./rlp_codec.cp";

// EVM opcode 0x0b SIGNEXTEND(b, x): sign-extend x from (b + 1) bytes to 32 bytes
pub fn evmSignExtend(b: U256, x: U256): U256 {
    if (b.ge(U256.fromU64(31))) {
        return x;
    }
    const byte_idx = b.lowU64() as usize;
    const sign_bit_pos = byte_idx * 8 + 7;
    const is_neg = x.bit(sign_bit_pos);
    const low_mask = U256.ONE.shl(sign_bit_pos + 1).wrappingSub(U256.ONE);
    if (is_neg) {
        return x.bitOr(low_mask.bitNot());
    }
    return x.bitAnd(low_mask);
}

// EVM opcode 0x1a BYTE(i, x): extract i-th big-endian byte (0 = MSB, 31 = LSB); returns 0 if i >= 32
pub fn evmByte(i: U256, x: U256): U256 {
    if (i.ge(U256.fromU64(32))) {
        return U256.ZERO;
    }
    const idx = i.lowU64() as usize;
    const be = x.toBeBytes();
    return U256.fromU64(be[idx] as u64);
}

// EVM opcode 0x1d SAR(shift, value): arithmetic right shift of 256-bit two's-complement word
pub fn evmSar(shift: U256, value: U256): U256 {
    const signed_v = I256.fromRaw(value);
    if (shift.ge(U256.fromU64(256))) {
        return if (signed_v.isNegative()) U256.MAX else U256.ZERO;
    }
    return signed_v.asr(shift.lowU64() as usize).intoRaw();
}

// EVM opcode 0x1b SHL(shift, value)
pub fn evmShl(shift: U256, value: U256): U256 {
    if (shift.ge(U256.fromU64(256))) {
        return U256.ZERO;
    }
    return value.shl(shift.lowU64() as usize);
}

// EVM opcode 0x1c SHR(shift, value)
pub fn evmShr(shift: U256, value: U256): U256 {
    if (shift.ge(U256.fromU64(256))) {
        return U256.ZERO;
    }
    return value.shr(shift.lowU64() as usize);
}

// EVM opcode 0x05 SDIV(a, b): returns 0 if b == 0; returns MIN if a == MIN && b == -1
pub fn evmSdiv(a: U256, b: U256): U256 {
    if (b.isZero()) {
        return U256.ZERO;
    }
    const sa = I256.fromRaw(a);
    const sb = I256.fromRaw(b);
    if (sa.eql(I256.MIN) && sb.eql(I256.MINUS_ONE)) {
        return I256.MIN.intoRaw();
    }
    if (q := sa.checkedDiv(sb)) {
        return q.intoRaw();
    }
    return U256.ZERO;
}

// EVM opcode 0x07 SMOD(a, b): returns 0 if b == 0
pub fn evmSmod(a: U256, b: U256): U256 {
    if (b.isZero()) {
        return U256.ZERO;
    }
    const sa = I256.fromRaw(a);
    const sb = I256.fromRaw(b);
    if (r := sa.checkedRem(sb)) {
        return r.intoRaw();
    }
    return U256.ZERO;
}

// EVM opcode 0x08 ADDMOD(a, b, N): returns 0 if N == 0
pub fn evmAddMod(a: U256, b: U256, n: U256): U256 {
    if (n.isZero()) { return U256.ZERO; }
    return a.addMod(b, n) catch return U256.ZERO;
}

// EVM opcode 0x09 MULMOD(a, b, N): returns 0 if N == 0
pub fn evmMulMod(a: U256, b: U256, n: U256): U256 {
    if (n.isZero()) { return U256.ZERO; }
    return a.mulMod(b, n) catch return U256.ZERO;
}

// EVM opcode 0x0a EXP(base, exponent): wrapping 256-bit exponentiation
pub fn evmExp(base: U256, exp: U256): U256 {
    return base.wrappingPow(exp);
}

// EVM opcode 0x12 SLT(a, b) & 0x13 SGT(a, b)
pub fn evmSlt(a: U256, b: U256): bool {
    return I256.fromRaw(a).lt(I256.fromRaw(b));
}

pub fn evmSgt(a: U256, b: U256): bool {
    return I256.fromRaw(a).gt(I256.fromRaw(b));
}

// EIP-7939 CLZ(x): count leading zero bits (returns 256 for 0)
pub fn evmClz(x: U256): U256 {
    return U256.fromU64(x.leadingZeros() as u64);
}

// EIP-4895 Beacon Chain Withdrawal (Shanghai fork)
pub struct Withdrawal {
    pub index: u64 = 0;
    pub validator_index: u64 = 0;
    pub address: Address = Address.ZERO;
    pub amount_gwei: u64 = 0;

    pub static fn init(index: u64, validator_index: u64, address: Address, amount_gwei: u64): Withdrawal {
        return Withdrawal{
            index: index,
            validator_index: validator_index,
            address: address,
            amount_gwei: amount_gwei,
        };
    }

    pub fn amountWei(): U256 {
        return U256.fromU64(_.amount_gwei).wrappingMul(U256.fromU64(1000000000));
    }

    pub fn rlpEncode(alloc: std.mem.Allocator): ![]u8 {
        let body = RlpEncoder.init(alloc);
        defer body.deinit();
        body.encodeU64(_.index)?;
        body.encodeU64(_.validator_index)?;
        body.encodeAddress(_.address)?;
        body.encodeU64(_.amount_gwei)?;
        let outer = RlpEncoder.init(alloc);
        errdefer outer.deinit();
        outer.encodeRawListPayload(body.asSlice())?;
        return outer.toOwnedSlice();
    }

    pub static fn rlpDecode(input: []const u8): !Withdrawal {
        let dec_root = RlpDecoder.init(input);
        let list = dec_root.enterList()?;
        const idx = list.decodeU64()?;
        const vidx = list.decodeU64()?;
        const addr = list.decodeAddress()?;
        const amt = list.decodeU64()?;
        return Withdrawal{
            index: idx,
            validator_index: vidx,
            address: addr,
            amount_gwei: amt,
        };
    }

    pub fn eql(other: Withdrawal): bool {
        return _.index == other.index &&
               _.validator_index == other.validator_index &&
               _.address.eql(other.address) &&
               _.amount_gwei == other.amount_gwei;
    }
}

// Minimal Ethereum Execution Block Header with RLP hashing (pre/post-London/Shanghai/Cancun)
pub struct BlockHeader {
    pub parent_hash: B256 = B256.ZERO;
    pub ommers_hash: B256 = B256.ZERO;
    pub beneficiary: Address = Address.ZERO;
    pub state_root: B256 = B256.ZERO;
    pub transactions_root: B256 = B256.ZERO;
    pub receipts_root: B256 = B256.ZERO;
    pub logs_bloom: Bloom = Bloom.ZERO;
    pub difficulty: U256 = U256.ZERO;
    pub number: u64 = 0;
    pub gas_limit: u64 = 30000000;
    pub gas_used: u64 = 0;
    pub timestamp: u64 = 0;
    pub extra_data: []const u8 = &.{},
    pub mix_hash: B256 = B256.ZERO;
    pub nonce: B64 = B64.ZERO;
    pub base_fee_per_gas: u64? = null;
    pub withdrawals_root: B256? = null;
    pub blob_gas_used: u64? = null;
    pub excess_blob_gas: u64? = null;
    pub parent_beacon_block_root: B256? = null;

    pub fn rlpEncode(alloc: std.mem.Allocator): ![]u8 {
        let body = RlpEncoder.init(alloc);
        defer body.deinit();
        body.encodeB256(_.parent_hash)?;
        body.encodeB256(_.ommers_hash)?;
        body.encodeAddress(_.beneficiary)?;
        body.encodeB256(_.state_root)?;
        body.encodeB256(_.transactions_root)?;
        body.encodeB256(_.receipts_root)?;
        body.encodeBloom(_.logs_bloom)?;
        body.encodeU256(_.difficulty)?;
        body.encodeU64(_.number)?;
        body.encodeU64(_.gas_limit)?;
        body.encodeU64(_.gas_used)?;
        body.encodeU64(_.timestamp)?;
        body.encodeBytes(_.extra_data)?;
        body.encodeB256(_.mix_hash)?;
        body.encodeB64(_.nonce)?;
        if (bf := _.base_fee_per_gas) {
            body.encodeU64(bf)?;
        }
        if (wr := _.withdrawals_root) {
            body.encodeB256(wr)?;
        }
        if (bgu := _.blob_gas_used) {
            body.encodeU64(bgu)?;
        }
        if (ebg := _.excess_blob_gas) {
            body.encodeU64(ebg)?;
        }
        if (pbr := _.parent_beacon_block_root) {
            body.encodeB256(pbr)?;
        }
        let outer = RlpEncoder.init(alloc);
        errdefer outer.deinit();
        outer.encodeRawListPayload(body.asSlice())?;
        return outer.toOwnedSlice();
    }

    pub fn hashSlow(alloc: std.mem.Allocator): !B256 {
        const raw = _.rlpEncode(alloc)?;
        defer { unsafe { alloc.free(raw); } }
        return keccak256(raw);
    }
}
