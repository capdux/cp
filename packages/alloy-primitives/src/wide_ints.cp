// Wide fixed-point DeFi math (WAD/RAY/Q64.96), EIP-1559 & EIP-4844 fee primitives,
// BlockHashOrNumber, AccessList primitives, and LogFilter bloom/topic matching engine
const std = @import("std");
import { AlloyErr, Ordering } from "./errors.cp";
import { B256, B64, Selector, BlockNumber, BlockHash } from "./fixed_bytes.cp";
import { Address } from "./address.cp";
import { Bloom } from "./bloom.cp";
import { Log } from "./log.cp";
import { U256, U512 } from "./uint256.cp";
import { u256MulDiv, u256MulDivCeil } from "./uint_ext.cp";

// Standard Ethereum DeFi fixed-point scaling constants
// WAD = 10^18, RAY = 10^27, Q96 = 2^96
pub const WAD_U64: u64 = 1000000000000000000;
pub const BPS_DENOM: u64 = 10000;

pub fn wadUnit(): U256 {
    return U256.fromU64(WAD_U64);
}

pub fn rayUnit(): U256 {
    return U256.pow10(27) catch unreachable;
}

pub fn q96Unit(): U256 {
    return U256.ONE.shl(96);
}

// WAD fixed-point multiplication: floor((a * b) / 10^18)
pub fn wadMulDown(a: U256, b: U256): !U256 {
    return u256MulDiv(a, b, wadUnit());
}

// WAD fixed-point multiplication rounded up: ceil((a * b) / 10^18)
pub fn wadMulUp(a: U256, b: U256): !U256 {
    return u256MulDivCeil(a, b, wadUnit());
}

// WAD fixed-point division: floor((a * 10^18) / b)
pub fn wadDivDown(a: U256, b: U256): !U256 {
    return u256MulDiv(a, wadUnit(), b);
}

// WAD fixed-point division rounded up: ceil((a * 10^18) / b)
pub fn wadDivUp(a: U256, b: U256): !U256 {
    return u256MulDivCeil(a, wadUnit(), b);
}

// RAY fixed-point multiplication/division (10^27 precision, Aave/MakerDAO)
pub fn rayMulDown(a: U256, b: U256): !U256 {
    return u256MulDiv(a, b, rayUnit());
}

pub fn rayDivDown(a: U256, b: U256): !U256 {
    return u256MulDiv(a, rayUnit(), b);
}

// Basis points calculation: floor(amount * bps / 10000)
pub fn applyBps(amount: U256, bps: u64): !U256 {
    return u256MulDiv(amount, U256.fromU64(bps), U256.fromU64(BPS_DENOM));
}

// EIP-1559 Base Fee Per Gas calculation (London fork)
pub const EIP1559_BASE_FEE_MAX_CHANGE_DENOMINATOR: u64 = 8;
pub const EIP1559_ELASTICITY_MULTIPLIER: u64 = 2;
pub const EIP1559_INITIAL_BASE_FEE: u64 = 1000000000; // 1 Gwei

pub fn calcNextBlockBaseFee(
    parent_gas_used: u64,
    parent_gas_limit: u64,
    parent_base_fee: u64,
): u64 {
    const gas_target = parent_gas_limit / EIP1559_ELASTICITY_MULTIPLIER;
    if (gas_target == 0 || parent_gas_used == gas_target) {
        return parent_base_fee;
    }
    if (parent_gas_used > gas_target) {
        const gas_used_delta = parent_gas_used - gas_target;
        const num = (parent_base_fee as u128) * (gas_used_delta as u128);
        const den = (gas_target as u128) * (EIP1559_BASE_FEE_MAX_CHANGE_DENOMINATOR as u128);
        let delta = (num / den) as u64;
        if (delta < 1) {
            delta = 1;
        }
        return parent_base_fee + delta;
    }
    const gas_used_delta = gas_target - parent_gas_used;
    const num = (parent_base_fee as u128) * (gas_used_delta as u128);
    const den = (gas_target as u128) * (EIP1559_BASE_FEE_MAX_CHANGE_DENOMINATOR as u128);
    const delta = (num / den) as u64;
    if (delta >= parent_base_fee) {
        return 0;
    }
    return parent_base_fee - delta;
}

// EIP-4844 fake_exponential(factor, numerator, denominator) for blob gas price
pub const EIP4844_MIN_BLOB_GASPRICE: u64 = 1;
pub const EIP4844_BLOB_GASPRICE_UPDATE_FRACTION: u64 = 3338477;
pub const EIP4844_TARGET_BLOB_GAS_PER_BLOCK: u64 = 393216;
pub const EIP4844_MAX_BLOB_GAS_PER_BLOCK: u64 = 786432;

pub fn fakeExponential(factor: U256, numerator: U256, denominator: U256): !U256 {
    if (denominator.isZero()) {
        return AlloyErr.DivisionByZero;
    }
    let i: u64 = 1;
    let output = U256.ZERO;
    let accum = factor.checkedMul(denominator) orelse return AlloyErr.Overflow;
    while (!accum.isZero()) {
        output = output.checkedAdd(accum) orelse return AlloyErr.Overflow;
        const num_prod = accum.checkedMul(numerator) orelse return AlloyErr.Overflow;
        const denom_prod = denominator.checkedMul(U256.fromU64(i)) orelse return AlloyErr.Overflow;
        accum = (num_prod.divRem(denom_prod)?).quotient;
        i += 1;
    }
    return (output.divRem(denominator)?).quotient;
}

pub fn calcBlobGasPrice(excess_blob_gas: u64): !U256 {
    return fakeExponential(
        U256.fromU64(EIP4844_MIN_BLOB_GASPRICE),
        U256.fromU64(excess_blob_gas),
        U256.fromU64(EIP4844_BLOB_GASPRICE_UPDATE_FRACTION),
    );
}

// Block identifier: either a block hash (B256) or block number (u64)
pub enum BlockIdTag {
    Hash,
    Number,
}

pub struct BlockHashOrNumber {
    pub tag: BlockIdTag;
    pub hash_val: BlockHash = B256.ZERO;
    pub num_val: BlockNumber = 0;

    pub static fn fromHash(h: BlockHash): BlockHashOrNumber {
        return BlockHashOrNumber{ tag: .Hash, hash_val: h };
    }

    pub static fn fromNumber(n: BlockNumber): BlockHashOrNumber {
        return BlockHashOrNumber{ tag: .Number, num_val: n };
    }

    pub fn isHash(): bool { return _.tag == .Hash; }
    pub fn isNumber(): bool { return _.tag == .Number; }

    pub fn asHash(): BlockHash? {
        if (_.tag == .Hash) { return _.hash_val; }
        return null;
    }

    pub fn asNumber(): BlockNumber? {
        if (_.tag == .Number) { return _.num_val; }
        return null;
    }

    pub fn eql(other: BlockHashOrNumber): bool {
        if (_.tag != other.tag) { return false; }
        return switch (_.tag) {
            .Hash => _.hash_val.eql(other.hash_val),
            .Number => _.num_val == other.num_val,
        };
    }
}

// EIP-2930 AccessList item
pub struct AccessListItem {
    pub address: Address;
    pub storage_keys: []const B256;

    pub static fn init(address: Address, storage_keys: []const B256): AccessListItem {
        return AccessListItem{ address: address, storage_keys: storage_keys };
    }

    pub fn keyCount(): usize {
        return _.storage_keys.len;
    }
}

// Ethereum log filter supporting address list and up to 4 topic filters + fast Bloom pre-check
pub struct LogFilter {
    pub addresses: []const Address = &.{},
    pub topic0: B256? = null;
    pub topic1: B256? = null;
    pub topic2: B256? = null;
    pub topic3: B256? = null;

    pub static fn empty(): LogFilter {
        return LogFilter{};
    }

    pub fn matchesBloom(bloom: Bloom): bool {
        if (_.addresses.len > 0) {
            let any_addr = false;
            let i: usize = 0;
            while (i < _.addresses.len) {
                if (bloom.containsRaw(&_.addresses[i].bytes)) {
                    any_addr = true;
                    break;
                }
                i += 1;
            }
            if (!any_addr) { return false; }
        }
        if (t0 := _.topic0) {
            if (!bloom.containsRaw(&t0.bytes)) { return false; }
        }
        if (t1 := _.topic1) {
            if (!bloom.containsRaw(&t1.bytes)) { return false; }
        }
        if (t2 := _.topic2) {
            if (!bloom.containsRaw(&t2.bytes)) { return false; }
        }
        if (t3 := _.topic3) {
            if (!bloom.containsRaw(&t3.bytes)) { return false; }
        }
        return true;
    }

    pub fn matchesLog(log_item: Log): bool {
        if (_.addresses.len > 0) {
            let found = false;
            let i: usize = 0;
            while (i < _.addresses.len) {
                if (_.addresses[i].eql(log_item.address)) {
                    found = true;
                    break;
                }
                i += 1;
            }
            if (!found) { return false; }
        }
        if (t0 := _.topic0) {
            const lt0 = log_item.data.topic0() orelse return false;
            if (!lt0.eql(t0)) { return false; }
        }
        if (t1 := _.topic1) {
            const lt1 = log_item.data.topic1() orelse return false;
            if (!lt1.eql(t1)) { return false; }
        }
        if (t2 := _.topic2) {
            const lt2 = log_item.data.topic2() orelse return false;
            if (!lt2.eql(t2)) { return false; }
        }
        if (t3 := _.topic3) {
            const lt3 = log_item.data.topic3() orelse return false;
            if (!lt3.eql(t3)) { return false; }
        }
        return true;
    }
}
