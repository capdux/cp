// Fixed-size byte arrays `FixedBytes<N>` and Ethereum aliases (B8..B2048, Selector, BlockHash, TxHash, StorageKey, Function)
// Ported from alloy-primitives/src/bits/{fixed,macros,flatten,function,rlp,borsh,serde}.rs & aliases.rs
const std = @import("std");
import {
    AlloyErr, Ordering, cmpBytes, eqlBytes, ctEqlBytes, isZeroBytes,
    rlpEncodeBytes, rlpDecodeBytes,
} from "./errors.cp";
import {
    hexEncode, hexEncodeUpper, hexEncodePrefixed, hexEncodePrefixedUpper,
    hexDecodeToSlice, hexDecodeLeftPadded, hexEncodeToSlice, hexEncodePrefixedToSlice,
} from "./hex_codec.cp";
import { keccak256Raw, fnv1a64 } from "./keccak.cp";
import { Bytes } from "./bytes.cp";

pub fn FixedBytes(comptime N: usize): type {
    return struct {
        pub const LEN: usize = N;
        pub const BITS: usize = N * 8;
        pub const ZERO: @This() = @This(){ bytes: [0; N] };

        pub bytes: [N]u8 = [0; N];

        pub static fn zero(): @This() {
            return @This(){ bytes: [0; N] };
        }

        pub static fn repeatByte(b: u8): @This() {
            return @This(){ bytes: [b; N] };
        }

        pub static fn fromArray(arr: [N]u8): @This() {
            return @This(){ bytes: arr };
        }

        pub static fn fromSlice(slice: []const u8): !@This() {
            if (slice.len != N) {
                return AlloyErr.InvalidFixedBytesLength;
            }
            let out = @This(){};
            @memcpy(&out.bytes, slice);
            return out;
        }

        pub static fn leftPaddingFrom(slice: []const u8): !@This() {
            if (slice.len > N) {
                return AlloyErr.InvalidFixedBytesLength;
            }
            let out = @This(){};
            const offset = N - slice.len;
            @memcpy(out.bytes[offset..N], slice);
            return out;
        }

        pub static fn rightPaddingFrom(slice: []const u8): !@This() {
            if (slice.len > N) {
                return AlloyErr.InvalidFixedBytesLength;
            }
            let out = @This(){};
            @memcpy(out.bytes[0..slice.len], slice);
            return out;
        }

        pub static fn fromHex(hex_str: string): !@This() {
            let out = @This(){};
            * = hexDecodeToSlice(hex_str, &out.bytes)?;
            return out;
        }

        pub static fn fromHexLeftPadded(hex_str: string): !@This() {
            let out = @This(){};
            hexDecodeLeftPadded(hex_str, &out.bytes)?;
            return out;
        }

        pub static fn withLastByte(b: u8): @This() {
            let out = @This(){};
            if (N > 0) {
                out.bytes[N - 1] = b;
            }
            return out;
        }

        pub static fn random(): @This() {
            let out = @This(){};
            std.crypto.random.bytes(&out.bytes);
            return out;
        }

        pub fn len(): usize {
            return N;
        }

        pub fn isZero(): bool {
            return isZeroBytes(&_.bytes);
        }

        pub fn asSlice(*_): []const u8 {
            return &_.bytes;
        }

        pub fn asMutSlice(*_): []u8 {
            return &_.bytes;
        }

        pub fn asArray(): [N]u8 {
            return _.bytes;
        }

        pub fn eql(other: @This()): bool {
            return eqlBytes(&_.bytes, &other.bytes);
        }

        pub fn ctEql(other: @This()): bool {
            return ctEqlBytes(&_.bytes, &other.bytes);
        }

        pub fn cmp(other: @This()): Ordering {
            return cmpBytes(&_.bytes, &other.bytes);
        }

        pub fn hash64(): u64 {
            return fnv1a64(&_.bytes);
        }

        pub fn keccak256(): [32]u8 {
            return keccak256Raw(&_.bytes);
        }

        pub fn bitAnd(other: @This()): @This() {
            let out = @This(){};
            let i: usize = 0;
            while (i < N) {
                out.bytes[i] = _.bytes[i] & other.bytes[i];
                i += 1;
            }
            return out;
        }

        pub fn bitOr(other: @This()): @This() {
            let out = @This(){};
            let i: usize = 0;
            while (i < N) {
                out.bytes[i] = _.bytes[i] | other.bytes[i];
                i += 1;
            }
            return out;
        }

        pub fn bitXor(other: @This()): @This() {
            let out = @This(){};
            let i: usize = 0;
            while (i < N) {
                out.bytes[i] = _.bytes[i] ^ other.bytes[i];
                i += 1;
            }
            return out;
        }

        pub fn bitNot(): @This() {
            let out = @This(){};
            let i: usize = 0;
            while (i < N) {
                out.bytes[i] = ~_.bytes[i];
                i += 1;
            }
            return out;
        }

        pub fn bitAndAssign(*_, other: @This()) {
            let i: usize = 0;
            while (i < N) {
                _.bytes[i] &= other.bytes[i];
                i += 1;
            }
        }

        pub fn bitOrAssign(*_, other: @This()) {
            let i: usize = 0;
            while (i < N) {
                _.bytes[i] |= other.bytes[i];
                i += 1;
            }
        }

        pub fn bitXorAssign(*_, other: @This()) {
            let i: usize = 0;
            while (i < N) {
                _.bytes[i] ^= other.bytes[i];
                i += 1;
            }
        }

        // Shift left by `bits` (big-endian bit order)
        pub fn shl(bits: usize): @This() {
            if (bits == 0) {
                return _;
            }
            if (bits >= N * 8) {
                return @This().zero();
            }
            let out = @This(){};
            const byte_shift = bits / 8;
            const bit_shift: u3 = (bits % 8) as u3;
            let i: usize = 0;
            while (i + byte_shift < N) {
                let v = _.bytes[i + byte_shift] << bit_shift;
                if (bit_shift != 0 && i + byte_shift + 1 < N) {
                    const inv: u3 = (8 - (bit_shift as usize)) as u3;
                    v |= _.bytes[i + byte_shift + 1] >> inv;
                }
                out.bytes[i] = v;
                i += 1;
            }
            return out;
        }

        // Shift right by `bits` (big-endian bit order)
        pub fn shr(bits: usize): @This() {
            if (bits == 0) {
                return _;
            }
            if (bits >= N * 8) {
                return @This().zero();
            }
            let out = @This(){};
            const byte_shift = bits / 8;
            const bit_shift: u3 = (bits % 8) as u3;
            let i: usize = byte_shift;
            while (i < N) {
                let v = _.bytes[i - byte_shift] >> bit_shift;
                if (bit_shift != 0 && i > byte_shift) {
                    const inv: u3 = (8 - (bit_shift as usize)) as u3;
                    v |= _.bytes[i - byte_shift - 1] << inv;
                }
                out.bytes[i] = v;
                i += 1;
            }
            return out;
        }

        pub fn countOnes(): usize {
            let total: usize = 0;
            let i: usize = 0;
            while (i < N) {
                total += @popCount(_.bytes[i]) as usize;
                i += 1;
            }
            return total;
        }

        pub fn leadingZeros(): usize {
            let total: usize = 0;
            let i: usize = 0;
            while (i < N) {
                if (_.bytes[i] == 0) {
                    total += 8;
                } else {
                    total += @clz(_.bytes[i]) as usize;
                    break;
                }
                i += 1;
            }
            return total;
        }

        pub fn trailingZeros(): usize {
            let total: usize = 0;
            let i: usize = N;
            while (i > 0) {
                i -= 1;
                if (_.bytes[i] == 0) {
                    total += 8;
                } else {
                    total += @ctz(_.bytes[i]) as usize;
                    break;
                }
            }
            return total;
        }

        pub fn toHex(alloc: std.mem.Allocator): ![]u8 {
            return hexEncodePrefixed(alloc, &_.bytes);
        }

        pub fn toHexNoPrefix(alloc: std.mem.Allocator): ![]u8 {
            return hexEncode(alloc, &_.bytes);
        }

        pub fn toHexUpper(alloc: std.mem.Allocator): ![]u8 {
            return hexEncodePrefixedUpper(alloc, &_.bytes);
        }

        pub fn toHexBuffer(): [N * 2]u8 {
            let out: [N * 2]u8 = [0; N * 2];
            * = hexEncodeToSlice(&_.bytes, &out, false) catch unreachable;
            return out;
        }

        pub fn toHexPrefixedBuffer(): [N * 2 + 2]u8 {
            let out: [N * 2 + 2]u8 = [0; N * 2 + 2];
            * = hexEncodePrefixedToSlice(&_.bytes, &out, false) catch unreachable;
            return out;
        }

        pub fn toBytes(alloc: std.mem.Allocator): !Bytes {
            return Bytes.fromSlice(alloc, &_.bytes);
        }

        pub fn rlpEncode(alloc: std.mem.Allocator): ![]u8 {
            let out: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty;
            errdefer out.deinit(alloc);
            rlpEncodeBytes(&_.bytes, &out, alloc)?;
            return out.toOwnedSlice(alloc);
        }

        pub static fn rlpDecode(input: []const u8): !@This() {
            const decoded = rlpDecodeBytes(input)?;
            return @This().fromSlice(decoded.payload);
        }

        pub fn borshEncode(): [N]u8 {
            return _.bytes;
        }

        pub static fn borshDecode(input: []const u8): !@This() {
            if (input.len < N) {
                return AlloyErr.BorshUnexpectedEof;
            }
            return @This().fromSlice(input[0..N]);
        }

        pub fn toJsonString(alloc: std.mem.Allocator): ![]u8 {
            let out = unsafe { alloc.alloc(u8, N * 2 + 4) }?;
            out[0] = '"';
            const hex_buf = _.toHexPrefixedBuffer();
            @memcpy(out[1..(1 + hex_buf.len)], &hex_buf);
            out[1 + hex_buf.len] = '"';
            return out;
        }

        pub static fn fromJsonString(json_str: string): !@This() {
            if (json_str.len < 2 || json_str[0] != '"' || json_str[json_str.len - 1] != '"') {
                return AlloyErr.InvalidHexCharacter;
            }
            return @This().fromHex(json_str[1..(json_str.len - 1)]);
        }

        pub fn reversed(): @This() {
            let out = @This(){};
            let i: usize = 0;
            while (i < N) {
                out.bytes[i] = _.bytes[N - 1 - i];
                i += 1;
            }
            return out;
        }

        pub fn prefixSlice(comptime M: usize): FixedBytes(M) {
            let out: FixedBytes(M) = .{};
            const copy_len = if (M < N) M else N;
            @memcpy(out.bytes[0..copy_len], _.bytes[0..copy_len]);
            return out;
        }

        pub fn suffixSlice(comptime M: usize): FixedBytes(M) {
            let out: FixedBytes(M) = .{};
            const copy_len = if (M < N) M else N;
            const src_start = N - copy_len;
            const dst_start = M - copy_len;
            @memcpy(out.bytes[dst_start..M], _.bytes[src_start..N]);
            return out;
        }
    };
}

// Standard FixedBytes bit-width aliases matching alloy-primitives/src/aliases.rs
pub type B8 = FixedBytes(1);
pub type B16 = FixedBytes(2);
pub type B32 = FixedBytes(4);
pub type B64 = FixedBytes(8);
pub type B96 = FixedBytes(12);
pub type B128 = FixedBytes(16);
pub type B160 = FixedBytes(20);
pub type B256 = FixedBytes(32);
pub type B512 = FixedBytes(64);
pub type B1024 = FixedBytes(128);
pub type B2048 = FixedBytes(256);

// Semantic Ethereum aliases
pub type Selector = FixedBytes(4);
pub type BlockHash = B256;
pub type TxHash = B256;
pub type StorageKey = B256;
pub type StorageValue = B256;
pub type ChainId = u64;
pub type BlockNumber = u64;
pub type BlockTimestamp = u64;
pub type TxIndex = u64;
pub type TxNonce = u64;
pub type TxNumber = u64;

pub const KECCAK256_EMPTY: B256 = B256{
    bytes: [
        0xc5, 0xd2, 0x46, 0x01, 0x86, 0xf7, 0x23, 0x3c,
        0x92, 0x7e, 0x7d, 0xb2, 0xdc, 0xc7, 0x03, 0xc0,
        0xe5, 0x00, 0xb6, 0x53, 0xca, 0x82, 0x27, 0x3b,
        0x7b, 0xfa, 0xd8, 0x04, 0x5d, 0x85, 0xa4, 0x70,
    ],
};

pub fn keccak256(data: []const u8): B256 {
    return B256.fromArray(keccak256Raw(data));
}

pub fn keccak256Concat(a: []const u8, b: []const u8): B256 {
    let out = keccak256Raw(&.{});
    * = out;
    let h = std.crypto.hash.sha3.Keccak256.init(.{});
    h.update(a);
    h.update(b);
    let digest: [32]u8 = [0; 32];
    h.final(&digest);
    return B256.fromArray(digest);
}

pub fn eip191HashMessage(message: []const u8): B256 {
    let h = std.crypto.hash.sha3.Keccak256.init(.{});
    h.update("\x19Ethereum Signed Message:\n");
    let len_buf: [24]u8 = [0; 24];
    let tmp = message.len;
    let pos: usize = 24;
    if (tmp == 0) {
        pos = 23;
        len_buf[23] = '0';
    } else {
        while (tmp > 0) {
            pos -= 1;
            len_buf[pos] = ('0' as u8) + ((tmp % 10) as u8);
            tmp /= 10;
        }
    }
    h.update(len_buf[pos..24]);
    h.update(message);
    let digest: [32]u8 = [0; 32];
    h.final(&digest);
    return B256.fromArray(digest);
}

pub fn selectorFromSignature(sig: string): Selector {
    const h = keccak256(sig);
    const arr: [4]u8 = [h.bytes[0], h.bytes[1], h.bytes[2], h.bytes[3]];
    return Selector.fromArray(arr);
}

// Concatenate two FixedBytes into FixedBytes(A + B)
pub fn concatFixed(comptime A: usize, comptime B: usize, a: FixedBytes(A), b: FixedBytes(B)): FixedBytes(A + B) {
    let out: FixedBytes(A + B) = .{};
    @memcpy(out.bytes[0..A], &a.bytes);
    @memcpy(out.bytes[A..(A + B)], &b.bytes);
    return out;
}

// Flatten a slice of FixedBytes(N) into a contiguous byte slice (matching bits/flatten.rs)
pub fn flattenFixedBytes(comptime N: usize, alloc: std.mem.Allocator, items: []const FixedBytes(N)): ![]u8 {
    let out = unsafe { alloc.alloc(u8, items.len * N) }?;
    let i: usize = 0;
    while (i < items.len) {
        @memcpy(out[(i * N)..((i + 1) * N)], &items[i].bytes);
        i += 1;
    }
    return out;
}

// Unflatten a contiguous byte slice into a slice of FixedBytes(N)
pub fn unflattenFixedBytes(comptime N: usize, alloc: std.mem.Allocator, raw: []const u8): ![]FixedBytes(N) {
    if (N == 0 || (raw.len % N) != 0) {
        return AlloyErr.InvalidFixedBytesLength;
    }
    const count = raw.len / N;
    let out = unsafe { alloc.alloc(FixedBytes(N), count) }?;
    let i: usize = 0;
    while (i < count) {
        @memcpy(&out[i].bytes, raw[(i * N)..((i + 1) * N)]);
        i += 1;
    }
    return out;
}

// Solidity ABI `function` type: 20-byte address + 4-byte selector = 24 bytes (bits/function.rs)
pub struct Function {
    pub inner: FixedBytes(24) = .{};

    pub static fn zero(): Function {
        return Function{ inner: FixedBytes(24).zero() };
    }

    pub static fn fromAddressAndSelector(addr: [20]u8, sel: Selector): Function {
        let f = Function{};
        @memcpy(f.inner.bytes[0..20], &addr);
        @memcpy(f.inner.bytes[20..24], &sel.bytes);
        return f;
    }

    pub static fn fromHex(hex_str: string): !Function {
        return Function{ inner: FixedBytes(24).fromHex(hex_str)? };
    }

    pub fn addressBytes(): [20]u8 {
        let a: [20]u8 = [0; 20];
        @memcpy(&a, _.inner.bytes[0..20]);
        return a;
    }

    pub fn selector(): Selector {
        return Selector.fromArray([
            _.inner.bytes[20],
            _.inner.bytes[21],
            _.inner.bytes[22],
            _.inner.bytes[23],
        ]);
    }

    pub fn asSlice(*_): []const u8 {
        return _.inner.asSlice();
    }

    pub fn eql(other: Function): bool {
        return _.inner.eql(other.inner);
    }

    pub fn toHex(alloc: std.mem.Allocator): ![]u8 {
        return _.inner.toHex(alloc);
    }
}

// B256 helpers for common integer conversions
pub fn b256FromU64(v: u64): B256 {
    let out = B256.zero();
    std.mem.writeInt(u64, out.bytes[24..32], v, .big);
    return out;
}

pub fn b256FromU128(v: u128): B256 {
    let out = B256.zero();
    std.mem.writeInt(u128, out.bytes[16..32], v, .big);
    return out;
}

pub fn b256LowU64(b: B256): u64 {
    return std.mem.readInt(u64, b.bytes[24..32], .big);
}

pub fn b256LowU128(b: B256): u128 {
    return std.mem.readInt(u128, b.bytes[16..32], .big);
}
