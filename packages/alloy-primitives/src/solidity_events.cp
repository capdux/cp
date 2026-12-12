// Standard Solidity ABI error/panic decoding (Error(string) 0x08c379a0, Panic(uint256) 0x4e487b71),
// ERC-20 / ERC-721 / ERC-1155 / Permit2 selectors & event topic0 helpers, and calldata inspection
const std = @import("std");
import { AlloyErr } from "./errors.cp";
import { B256, Selector, keccak256, selectorFromSignature } from "./fixed_bytes.cp";
import { Address } from "./address.cp";
import { U256 } from "./uint256.cp";
import { Log } from "./log.cp";
import { AbiEncoder, AbiDecoder } from "./abi_codec.cp";

// Standard Solidity revert selectors
pub const ERROR_STRING_SELECTOR: Selector = Selector{ bytes: [0x08, 0xc3, 0x79, 0xa0] }; // Error(string)
pub const PANIC_UINT256_SELECTOR: Selector = Selector{ bytes: [0x4e, 0x48, 0x7b, 0x71] }; // Panic(uint256)

// Standard ERC-20 function selectors
pub const ERC20_TRANSFER_SELECTOR: Selector = Selector{ bytes: [0xa9, 0x05, 0x9c, 0xbb] };      // transfer(address,uint256)
pub const ERC20_APPROVE_SELECTOR: Selector = Selector{ bytes: [0x09, 0x5e, 0xa7, 0xb3] };       // approve(address,uint256)
pub const ERC20_TRANSFER_FROM_SELECTOR: Selector = Selector{ bytes: [0x23, 0xb8, 0x72, 0xdd] }; // transferFrom(address,address,uint256)
pub const ERC20_BALANCE_OF_SELECTOR: Selector = Selector{ bytes: [0x70, 0xa0, 0x82, 0x31] };    // balanceOf(address)
pub const ERC20_ALLOWANCE_SELECTOR: Selector = Selector{ bytes: [0xdd, 0x62, 0xed, 0x3e] };     // allowance(address,address)
pub const ERC20_TOTAL_SUPPLY_SELECTOR: Selector = Selector{ bytes: [0x18, 0x16, 0x0d, 0xdd] };  // totalSupply()

// Standard ERC-165 & ERC-721 selectors
pub const ERC165_SUPPORTS_INTERFACE: Selector = Selector{ bytes: [0x01, 0xff, 0xc9, 0xa7] };
pub const ERC721_OWNER_OF_SELECTOR: Selector = Selector{ bytes: [0x63, 0x52, 0x21, 0x1e] };
pub const ERC721_SAFE_TRANSFER_FROM: Selector = Selector{ bytes: [0x42, 0x84, 0x2e, 0x0e] };

// Solidity Panic(uint256) error codes (Solidity 0.8+)
pub enum SolidityPanicCode {
    Generic,
    AssertFailed,
    ArithmeticOverflow,
    DivisionByZero,
    InvalidEnumValue,
    InvalidStorageByteArray,
    EmptyArrayPop,
    ArrayOutOfBounds,
    MemoryAllocationOverflow,
    ZeroInitializedFunctionPointer,
    Unknown,

    pub static fn fromU64(code: u64): SolidityPanicCode {
        return switch (code) {
            0x00 => .Generic,
            0x01 => .AssertFailed,
            0x11 => .ArithmeticOverflow,
            0x12 => .DivisionByZero,
            0x21 => .InvalidEnumValue,
            0x22 => .InvalidStorageByteArray,
            0x31 => .EmptyArrayPop,
            0x32 => .ArrayOutOfBounds,
            0x41 => .MemoryAllocationOverflow,
            0x51 => .ZeroInitializedFunctionPointer,
            else => .Unknown,
        };
    }

    pub fn description(): string {
        return switch (_) {
            .Generic => "generic compiler panic",
            .AssertFailed => "assertion failed",
            .ArithmeticOverflow => "arithmetic underflow or overflow",
            .DivisionByZero => "division or modulo by zero",
            .InvalidEnumValue => "invalid enum conversion",
            .InvalidStorageByteArray => "incorrectly encoded storage byte array",
            .EmptyArrayPop => "pop on empty array",
            .ArrayOutOfBounds => "array index out of bounds",
            .MemoryAllocationOverflow => "too much memory allocated",
            .ZeroInitializedFunctionPointer => "call to zero-initialized internal function",
            .Unknown => "unknown panic code",
        };
    }
}

pub enum RevertReasonKind {
    Empty,
    ErrorString,
    PanicCode,
    CustomError,
}

pub struct RevertReason {
    pub kind: RevertReasonKind = .Empty;
    pub message: []const u8 = &.{},
    pub panic_code: u64 = 0;
    pub custom_selector: Selector = Selector.ZERO;

    pub static fn decode(revert_data: []const u8): RevertReason {
        if (revert_data.len < 4) {
            return RevertReason{ kind: .Empty };
        }
        const sel = Selector.fromSlice(revert_data[0..4]) catch return RevertReason{ kind: .Empty };
        if (sel.eql(ERROR_STRING_SELECTOR)) {
            let dec_abi = AbiDecoder.init(revert_data[4..]);
            const msg = dec_abi.decodeDynamicBytesAt(0) catch return RevertReason{
                kind: .CustomError,
                custom_selector: sel,
            };
            return RevertReason{ kind: .ErrorString, message: msg };
        }
        if (sel.eql(PANIC_UINT256_SELECTOR)) {
            let dec_abi = AbiDecoder.init(revert_data[4..]);
            const code = dec_abi.decodeU64() catch return RevertReason{
                kind: .CustomError,
                custom_selector: sel,
            };
            return RevertReason{ kind: .PanicCode, panic_code: code };
        }
        return RevertReason{ kind: .CustomError, custom_selector: sel };
    }

    pub fn panicKind(): SolidityPanicCode {
        return SolidityPanicCode.fromU64(_.panic_code);
    }
}

// Encode Solidity Error(string) revert payload
pub fn encodeErrorString(alloc: std.mem.Allocator, msg: string): ![]u8 {
    let enc = AbiEncoder.withSelector(alloc, ERROR_STRING_SELECTOR)?;
    errdefer enc.deinit();
    enc.encodeSingleDynamicBytes(msg)?;
    return enc.toOwnedSlice();
}

// Encode Solidity Panic(uint256) revert payload
pub fn encodePanicCode(alloc: std.mem.Allocator, code: u64): ![]u8 {
    let enc = AbiEncoder.withSelector(alloc, PANIC_UINT256_SELECTOR)?;
    errdefer enc.deinit();
    enc.encodeU64(code)?;
    return enc.toOwnedSlice();
}

// Encode ERC-20 transfer(address to, uint256 amount) calldata
pub fn encodeErc20Transfer(alloc: std.mem.Allocator, to: Address, amount: U256): ![]u8 {
    let enc = AbiEncoder.withSelector(alloc, ERC20_TRANSFER_SELECTOR)?;
    errdefer enc.deinit();
    enc.encodeAddress(to)?;
    enc.encodeU256(amount)?;
    return enc.toOwnedSlice();
}

// Encode ERC-20 approve(address spender, uint256 amount) calldata
pub fn encodeErc20Approve(alloc: std.mem.Allocator, spender: Address, amount: U256): ![]u8 {
    let enc = AbiEncoder.withSelector(alloc, ERC20_APPROVE_SELECTOR)?;
    errdefer enc.deinit();
    enc.encodeAddress(spender)?;
    enc.encodeU256(amount)?;
    return enc.toOwnedSlice();
}

// Encode ERC-20 transferFrom(address from, address to, uint256 amount) calldata
pub fn encodeErc20TransferFrom(alloc: std.mem.Allocator, sender: Address, to: Address, amount: U256): ![]u8 {
    let enc = AbiEncoder.withSelector(alloc, ERC20_TRANSFER_FROM_SELECTOR)?;
    errdefer enc.deinit();
    enc.encodeAddress(sender)?;
    enc.encodeAddress(to)?;
    enc.encodeU256(amount)?;
    return enc.toOwnedSlice();
}

// Encode ERC-20 balanceOf(address owner) calldata
pub fn encodeErc20BalanceOf(alloc: std.mem.Allocator, owner: Address): ![]u8 {
    let enc = AbiEncoder.withSelector(alloc, ERC20_BALANCE_OF_SELECTOR)?;
    errdefer enc.deinit();
    enc.encodeAddress(owner)?;
    return enc.toOwnedSlice();
}

// Decoded ERC-20 Transfer(address indexed from, address indexed to, uint256 value) event
pub struct Erc20TransferEvent {
    pub token: Address;
    pub sender: Address;
    pub to: Address;
    pub value: U256;

    pub static fn topic0(): B256 {
        return keccak256("Transfer(address,address,uint256)");
    }

    pub static fn decodeFromLog(log_item: Log): !Erc20TransferEvent {
        if (log_item.data.topic_count < 3) {
            return AlloyErr.OutOfBounds;
        }
        const t0 = log_item.data.topic0() orelse return AlloyErr.OutOfBounds;
        if (!t0.eql(Erc20TransferEvent.topic0())) {
            return AlloyErr.InvalidFixedBytesLength;
        }
        const t1 = log_item.data.topic1() orelse return AlloyErr.OutOfBounds;
        const t2 = log_item.data.topic2() orelse return AlloyErr.OutOfBounds;
        let dec_abi = AbiDecoder.init(log_item.data.data.asSlice());
        const val = dec_abi.decodeU256()?;
        return Erc20TransferEvent{
            token: log_item.address,
            sender: Address.fromWord(t1),
            to: Address.fromWord(t2),
            value: val,
        };
    }
}

// Decoded ERC-20 Approval(address indexed owner, address indexed spender, uint256 value) event
pub struct Erc20ApprovalEvent {
    pub token: Address;
    pub owner: Address;
    pub spender: Address;
    pub value: U256;

    pub static fn topic0(): B256 {
        return keccak256("Approval(address,address,uint256)");
    }

    pub static fn decodeFromLog(log_item: Log): !Erc20ApprovalEvent {
        if (log_item.data.topic_count < 3) {
            return AlloyErr.OutOfBounds;
        }
        const t0 = log_item.data.topic0() orelse return AlloyErr.OutOfBounds;
        if (!t0.eql(Erc20ApprovalEvent.topic0())) {
            return AlloyErr.InvalidFixedBytesLength;
        }
        const t1 = log_item.data.topic1() orelse return AlloyErr.OutOfBounds;
        const t2 = log_item.data.topic2() orelse return AlloyErr.OutOfBounds;
        let dec_abi = AbiDecoder.init(log_item.data.data.asSlice());
        const val = dec_abi.decodeU256()?;
        return Erc20ApprovalEvent{
            token: log_item.address,
            owner: Address.fromWord(t1),
            spender: Address.fromWord(t2),
            value: val,
        };
    }
}

// Extract 4-byte function selector from calldata if calldata.len >= 4
pub fn extractCalldataSelector(calldata: []const u8): Selector? {
    if (calldata.len < 4) {
        return null;
    }
    return Selector.fromSlice(calldata[0..4]) catch return null;
}

// Verify ERC-165 interface ID XOR computation across a slice of function selectors
pub fn computeErc165InterfaceId(selectors: []const Selector): Selector {
    let acc = Selector.ZERO;
    let i: usize = 0;
    while (i < selectors.len) {
        acc = acc.bitXor(selectors[i]);
        i += 1;
    }
    return acc;
}

// Standard ERC-721 Transfer(address indexed from, address indexed to, uint256 indexed tokenId)
pub struct Erc721TransferEvent {
    pub contract_addr: Address;
    pub sender: Address;
    pub to: Address;
    pub token_id: U256;

    pub static fn topic0(): B256 {
        return keccak256("Transfer(address,address,uint256)");
    }

    pub static fn decodeFromLog(log_item: Log): !Erc721TransferEvent {
        if (log_item.data.topic_count < 4) {
            return AlloyErr.OutOfBounds;
        }
        const t0 = log_item.data.topic0() orelse return AlloyErr.OutOfBounds;
        if (!t0.eql(Erc721TransferEvent.topic0())) {
            return AlloyErr.InvalidFixedBytesLength;
        }
        const t1 = log_item.data.topic1() orelse return AlloyErr.OutOfBounds;
        const t2 = log_item.data.topic2() orelse return AlloyErr.OutOfBounds;
        const t3 = log_item.data.topic3() orelse return AlloyErr.OutOfBounds;
        return Erc721TransferEvent{
            contract_addr: log_item.address,
            sender: Address.fromWord(t1),
            to: Address.fromWord(t2),
            token_id: U256.fromB256(t3),
        };
    }

    pub fn isMint(): bool {
        return _.sender.isZero();
    }

    pub fn isBurn(): bool {
        return _.to.isZero();
    }
}

// Standard ERC-1155 TransferSingle(address indexed operator, address indexed from, address indexed to, uint256 id, uint256 value)
pub struct Erc1155TransferSingleEvent {
    pub contract_addr: Address;
    pub operator: Address;
    pub sender: Address;
    pub to: Address;
    pub id: U256;
    pub value: U256;

    pub static fn topic0(): B256 {
        return keccak256("TransferSingle(address,address,address,uint256,uint256)");
    }

    pub static fn decodeFromLog(log_item: Log): !Erc1155TransferSingleEvent {
        if (log_item.data.topic_count < 4) {
            return AlloyErr.OutOfBounds;
        }
        const t0 = log_item.data.topic0() orelse return AlloyErr.OutOfBounds;
        if (!t0.eql(Erc1155TransferSingleEvent.topic0())) {
            return AlloyErr.InvalidFixedBytesLength;
        }
        const t1 = log_item.data.topic1() orelse return AlloyErr.OutOfBounds;
        const t2 = log_item.data.topic2() orelse return AlloyErr.OutOfBounds;
        const t3 = log_item.data.topic3() orelse return AlloyErr.OutOfBounds;
        let dec_abi = AbiDecoder.init(log_item.data.data.asSlice());
        const id = dec_abi.decodeU256()?;
        const value = dec_abi.decodeU256()?;
        return Erc1155TransferSingleEvent{
            contract_addr: log_item.address,
            operator: Address.fromWord(t1),
            sender: Address.fromWord(t2),
            to: Address.fromWord(t3),
            id: id,
            value: value,
        };
    }
}

// Standard WETH9 Deposit(address indexed dst, uint256 wad) & Withdrawal(address indexed src, uint256 wad)
pub struct WethDepositEvent {
    pub weth: Address;
    pub dst: Address;
    pub wad: U256;

    pub static fn topic0(): B256 {
        return keccak256("Deposit(address,uint256)");
    }

    pub static fn decodeFromLog(log_item: Log): !WethDepositEvent {
        if (log_item.data.topic_count < 2) {
            return AlloyErr.OutOfBounds;
        }
        const t0 = log_item.data.topic0() orelse return AlloyErr.OutOfBounds;
        if (!t0.eql(WethDepositEvent.topic0())) {
            return AlloyErr.InvalidFixedBytesLength;
        }
        const t1 = log_item.data.topic1() orelse return AlloyErr.OutOfBounds;
        let dec_abi = AbiDecoder.init(log_item.data.data.asSlice());
        const wad = dec_abi.decodeU256()?;
        return WethDepositEvent{
            weth: log_item.address,
            dst: Address.fromWord(t1),
            wad: wad,
        };
    }
}

pub struct WethWithdrawalEvent {
    pub weth: Address;
    pub src: Address;
    pub wad: U256;

    pub static fn topic0(): B256 {
        return keccak256("Withdrawal(address,uint256)");
    }

    pub static fn decodeFromLog(log_item: Log): !WethWithdrawalEvent {
        if (log_item.data.topic_count < 2) {
            return AlloyErr.OutOfBounds;
        }
        const t0 = log_item.data.topic0() orelse return AlloyErr.OutOfBounds;
        if (!t0.eql(WethWithdrawalEvent.topic0())) {
            return AlloyErr.InvalidFixedBytesLength;
        }
        const t1 = log_item.data.topic1() orelse return AlloyErr.OutOfBounds;
        let dec_abi = AbiDecoder.init(log_item.data.data.asSlice());
        const wad = dec_abi.decodeU256()?;
        return WethWithdrawalEvent{
            weth: log_item.address,
            src: Address.fromWord(t1),
            wad: wad,
        };
    }
}
