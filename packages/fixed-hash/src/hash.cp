// packages/fixed-hash/src/hash.cp — Generic FixedHash<N> and concrete H32..H512 aliases
// Mirrors crates.io/fixed-hash src/hash.rs.

const std = @import("std");
import { fillRandom } from "cap:crypto";
import { encodeHex, encodeHexUpper } from "hex";
import {
    FixedHashError,
    Ordering,
    ByteOrder,
    HashRng,
    Unstructured,
    parseHexInto,
    readU64WithOrder,
    writeU64WithOrder,
    compareBytes,
    fnv1a64,
    popCountBytes,
    leadingZeroBits,
    trailingZeroBits,
    commonPrefixBits,
} from "./ops.cp";

/// A fixed-size `N`-byte hash value with big-endian byte semantics.
pub struct FixedHash<const N: usize> {
    pub bytes: [N]u8;

    /// Returns a new fixed hash where all bytes are set to `byte`.
    pub static fn repeatByte(byte: u8): FixedHash<N> {
        return FixedHash<N> { bytes: [byte; N] };
    }

    /// Returns a new zero-initialized fixed hash.
    pub static fn zero(): FixedHash<N> {
        return FixedHash<N>.repeatByte(0);
    }

    /// Alias for `zero()`, mirroring Rust's `Default`.
    pub static fn default(): FixedHash<N> {
        return FixedHash<N>.zero();
    }

    /// Returns the size of this hash in bytes.
    pub static fn lenBytes(): usize {
        return N;
    }

    /// Constructs a fixed hash from a fixed-size byte array `[N]u8`.
    pub static fn fromBytes(arr: [N]u8): FixedHash<N> {
        return FixedHash<N> { bytes: arr };
    }

    /// Constructs a fixed hash from `src`, panicking if `src.len != N`.
    pub static fn fromSlice(src: []const u8): FixedHash<N> {
        if (src.len != N) {
            @panic("fixed-hash: slice length does not match FixedHash size");
        }
        let ret = FixedHash<N>.zero();
        @memcpy(&ret.bytes, src);
        return ret;
    }

    /// Non-panicking slice constructor returning `FixedHashError.InvalidSliceLength`.
    pub static fn tryFromSlice(src: []const u8): FixedHash<N> ! FixedHashError {
        if (src.len != N) {
            return FixedHashError.InvalidSliceLength;
        }
        let ret = FixedHash<N>.zero();
        @memcpy(&ret.bytes, src);
        return ret;
    }

    /// Parses a fixed hash from a hex string (with optional `0x`/`0X` prefix).
    pub static fn fromStr(input: string): FixedHash<N> ! FixedHashError {
        let ret = FixedHash<N>.zero();
        parseHexInto(input, &ret.bytes)?;
        return ret;
    }

    /// Creates a fixed hash from `u64` interpreted in the given `ByteOrder`.
    /// For `N < 8`, high bytes beyond `N` are ignored.
    pub static fn fromLowU64(val: u64, order: ByteOrder): FixedHash<N> {
        const buf = writeU64WithOrder(val, order);
        const capped: usize = if (N < 8) N else 8;
        let ret = FixedHash<N>.zero();
        if (order == ByteOrder.BigEndian or (order == ByteOrder.NativeEndian and !@import("builtin").cpu.arch.endian().eql(.little))) {
            @memcpy(ret.bytes[N - capped .. N], buf[8 - capped .. 8]);
        } else {
            @memcpy(ret.bytes[N - capped .. N], buf[0..capped]);
        }
        return ret;
    }

    /// Creates a fixed hash from `u64` interpreted as big-endian.
    pub static fn fromLowU64Be(val: u64): FixedHash<N> {
        const buf = writeU64WithOrder(val, ByteOrder.BigEndian);
        const capped: usize = if (N < 8) N else 8;
        let ret = FixedHash<N>.zero();
        @memcpy(ret.bytes[N - capped .. N], buf[8 - capped .. 8]);
        return ret;
    }

    /// Creates a fixed hash from `u64` interpreted as little-endian.
    pub static fn fromLowU64Le(val: u64): FixedHash<N> {
        const buf = writeU64WithOrder(val, ByteOrder.LittleEndian);
        const capped: usize = if (N < 8) N else 8;
        let ret = FixedHash<N>.zero();
        @memcpy(ret.bytes[N - capped .. N], buf[0..capped]);
        return ret;
    }

    /// Creates a fixed hash from `u64` interpreted as native-endian.
    pub static fn fromLowU64Ne(val: u64): FixedHash<N> {
        return FixedHash<N>.fromLowU64(val, ByteOrder.NativeEndian);
    }

    /// Creates a new hash filled with cryptographically secure random bytes.
    pub static fn random(): FixedHash<N> {
        let ret = FixedHash<N>.zero();
        ret.randomize();
        return ret;
    }

    /// Creates a new hash filled using the provided deterministic `HashRng`.
    pub static fn randomUsing(rng: *HashRng): FixedHash<N> {
        let ret = FixedHash<N>.zero();
        ret.randomizeUsing(rng);
        return ret;
    }

    /// Creates a new hash by consuming `N` bytes from an `Unstructured` buffer.
    pub static fn fromUnstructured(u: *Unstructured): FixedHash<N> ! FixedHashError {
        let ret = FixedHash<N>.zero();
        u.fillBuffer(&ret.bytes)?;
        return ret;
    }

    /// Extracts a const byte slice containing the entire fixed hash.
    pub fn asBytes(*_): []const u8 {
        return &_.bytes;
    }

    /// Extracts a mutable byte slice containing the entire fixed hash.
    pub fn asBytesMut(*_): []u8 {
        return &_.bytes;
    }

    /// Extracts a const pointer to the underlying `[N]u8` array.
    pub fn asFixedBytes(*_): *const [N]u8 {
        return &_.bytes;
    }

    /// Extracts a mutable pointer to the underlying `[N]u8` array.
    pub fn asFixedBytesMut(*_): *[N]u8 {
        return &_.bytes;
    }

    /// Returns a copy of the inner `[N]u8` byte array.
    pub fn toFixedBytes(): [N]u8 {
        return _.bytes;
    }

    /// Returns a copy of this hash.
    pub fn clone(): FixedHash<N> {
        return FixedHash<N> { bytes: _.bytes };
    }

    /// Returns the byte at `idx`.
    pub fn get(idx: usize): u8 {
        return _.bytes[idx];
    }

    /// Sets the byte at `idx` to `val`.
    pub fn set(*_, idx: usize, val: u8) {
        _.bytes[idx] = val;
    }

    /// Copies bytes from `src` into this hash, panicking if `src.len != N`.
    pub fn assignFromSlice(*_, src: []const u8) {
        if (src.len != N) {
            @panic("fixed-hash: assignFromSlice length mismatch");
        }
        @memcpy(&_.bytes, src);
    }

    /// Non-panicking slice assignment.
    pub fn tryAssignFromSlice(*_, src: []const u8): FixedHashError!void {
        if (src.len != N) {
            return FixedHashError.InvalidSliceLength;
        }
        @memcpy(&_.bytes, src);
    }

    /// Returns the least significant `n` bytes as a slice.
    pub fn leastSignificantBytes(*_, n: usize): []const u8 {
        if (n > N) {
            @panic("fixed-hash: leastSignificantBytes n > N");
        }
        return _.bytes[N - n .. N];
    }

    /// Returns the lowest 8 bytes interpreted according to `order`.
    pub fn toLowU64(order: ByteOrder): u64 {
        let buf: [8]u8 = [0; 8];
        const capped: usize = if (N < 8) N else 8;
        @memcpy(buf[8 - capped .. 8], _.bytes[N - capped .. N]);
        return readU64WithOrder(buf, order);
    }

    /// Returns the lowest 8 bytes interpreted as big-endian.
    pub fn toLowU64Be(): u64 {
        return _.toLowU64(ByteOrder.BigEndian);
    }

    /// Returns the lowest 8 bytes interpreted as little-endian.
    pub fn toLowU64Le(): u64 {
        return _.toLowU64(ByteOrder.LittleEndian);
    }

    /// Returns the lowest 8 bytes interpreted as native-endian.
    pub fn toLowU64Ne(): u64 {
        return _.toLowU64(ByteOrder.NativeEndian);
    }

    /// Assigns cryptographically secure random bytes to this hash.
    pub fn randomize(*_) {
        fillRandom(&_.bytes);
    }

    /// Assigns random bytes to this hash using `rng`.
    pub fn randomizeUsing(*_, rng: *HashRng) {
        rng.fillBytes(&_.bytes);
    }

    /// Returns `true` if all bytes are zero.
    pub fn isZero(): bool {
        for (i of 0..N) {
            if (_.bytes[i] != 0) return false;
        }
        return true;
    }

    /// Returns `true` if all bits set in `other` are also set in this hash.
    pub fn covers(other: FixedHash<N>): bool {
        for (i of 0..N) {
            if ((other.bytes[i] & _.bytes[i]) != other.bytes[i]) return false;
        }
        return true;
    }

    /// Returns `true` if all bytes are `0xFF`.
    pub fn isAllOnes(): bool {
        for (i of 0..N) {
            if (_.bytes[i] != 0xFF) return false;
        }
        return true;
    }

    /// Constant-time equality comparison to avoid timing side channels on digests.
    pub fn constantTimeEql(other: FixedHash<N>): bool {
        let diff: u8 = 0;
        for (i of 0..N) {
            diff |= _.bytes[i] ^ other.bytes[i];
        }
        return diff == 0;
    }

    /// Returns a copy with bytes reversed (useful for big-endian <-> little-endian display).
    pub fn reverseBytes(): FixedHash<N> {
        let out = FixedHash<N>.zero();
        for (i of 0..N) {
            out.bytes[i] = _.bytes[N - 1 - i];
        }
        return out;
    }

    /// Returns the lowest 4 bytes interpreted as big-endian `u32`.
    pub fn toLowU32Be(): u32 {
        return @truncate(_.toLowU64Be());
    }

    /// Returns the lowest 4 bytes interpreted as little-endian `u32`.
    pub fn toLowU32Le(): u32 {
        return @truncate(_.toLowU64Le());
    }

    /// Creates a fixed hash from a `u32` interpreted as big-endian.
    pub static fn fromLowU32Be(val: u32): FixedHash<N> {
        return FixedHash<N>.fromLowU64Be(val);
    }

    /// Creates a fixed hash from a `u32` interpreted as little-endian.
    pub static fn fromLowU32Le(val: u32): FixedHash<N> {
        return FixedHash<N>.fromLowU64Le(val);
    }

    /// Byte-wise equality comparison.
    pub fn eql(other: FixedHash<N>): bool {
        const res = std.mem.eql(u8, &_.bytes, &other.bytes);
        return res;
    }

    /// Lexicographical comparison in big-endian byte order.
    pub fn cmp(other: FixedHash<N>): Ordering {
        const res = compareBytes(&_.bytes, &other.bytes);
        return res;
    }

    pub fn lt(other: FixedHash<N>): bool { return _.cmp(other) == Ordering.Less; }
    pub fn le(other: FixedHash<N>): bool { return _.cmp(other) != Ordering.Greater; }
    pub fn gt(other: FixedHash<N>): bool { return _.cmp(other) == Ordering.Greater; }
    pub fn ge(other: FixedHash<N>): bool { return _.cmp(other) != Ordering.Less; }

    /// Computes a 64-bit hash code over the bytes of this fixed hash.
    pub fn hashCode(): u64 {
        const res = fnv1a64(&_.bytes);
        return res;
    }

    /// Bitwise OR returning a new fixed hash.
    pub fn bitOr(rhs: FixedHash<N>): FixedHash<N> {
        let out = FixedHash<N>.zero();
        for (i of 0..N) {
            out.bytes[i] = _.bytes[i] | rhs.bytes[i];
        }
        return out;
    }

    /// In-place bitwise OR.
    pub fn bitOrAssign(*_, rhs: FixedHash<N>) {
        for (i of 0..N) {
            _.bytes[i] |= rhs.bytes[i];
        }
    }

    /// Bitwise AND returning a new fixed hash.
    pub fn bitAnd(rhs: FixedHash<N>): FixedHash<N> {
        let out = FixedHash<N>.zero();
        for (i of 0..N) {
            out.bytes[i] = _.bytes[i] & rhs.bytes[i];
        }
        return out;
    }

    /// In-place bitwise AND.
    pub fn bitAndAssign(*_, rhs: FixedHash<N>) {
        for (i of 0..N) {
            _.bytes[i] &= rhs.bytes[i];
        }
    }

    /// Bitwise XOR returning a new fixed hash.
    pub fn bitXor(rhs: FixedHash<N>): FixedHash<N> {
        let out = FixedHash<N>.zero();
        for (i of 0..N) {
            out.bytes[i] = _.bytes[i] ^ rhs.bytes[i];
        }
        return out;
    }

    /// In-place bitwise XOR.
    pub fn bitXorAssign(*_, rhs: FixedHash<N>) {
        for (i of 0..N) {
            _.bytes[i] ^= rhs.bytes[i];
        }
    }

    /// Bitwise NOT returning a new fixed hash.
    pub fn bitNot(): FixedHash<N> {
        let out = FixedHash<N>.zero();
        for (i of 0..N) {
            out.bytes[i] = ~_.bytes[i];
        }
        return out;
    }

    pub fn countOnes(): usize {
        const res = popCountBytes(&_.bytes);
        return res;
    }
    pub fn leadingZeros(): usize {
        const res = leadingZeroBits(&_.bytes);
        return res;
    }
    pub fn trailingZeros(): usize {
        const res = trailingZeroBits(&_.bytes);
        return res;
    }
    pub fn sharedPrefixBits(other: FixedHash<N>): usize {
        const res = commonPrefixBits(&_.bytes, &other.bytes);
        return res;
    }

    /// Format as lowercase hex into `out` (requires `out.len >= 2 * N`).
    pub fn toLowerHex(out: []u8): string ! FixedHashError {
        if (out.len < N * 2) return FixedHashError.BufferTooSmall;
        const res = encodeHex(&_.bytes, out[0 .. N * 2]);
        return res;
    }

    /// Format as `0x`-prefixed lowercase hex into `out` (requires `out.len >= 2 * N + 2`).
    pub fn toLowerHexPrefixed(out: []u8): string ! FixedHashError {
        if (out.len < N * 2 + 2) return FixedHashError.BufferTooSmall;
        out[0] = '0';
        out[1] = 'x';
        * = encodeHex(&_.bytes, out[2 .. N * 2 + 2]);
        return out[0 .. N * 2 + 2];
    }

    /// Format as uppercase hex into `out` (requires `out.len >= 2 * N`).
    pub fn toUpperHex(out: []u8): string ! FixedHashError {
        if (out.len < N * 2) return FixedHashError.BufferTooSmall;
        const res = encodeHexUpper(&_.bytes, out[0 .. N * 2]);
        return res;
    }

    /// Format as `0X`-prefixed uppercase hex into `out` (requires `out.len >= 2 * N + 2`).
    pub fn toUpperHexPrefixed(out: []u8): string ! FixedHashError {
        if (out.len < N * 2 + 2) return FixedHashError.BufferTooSmall;
        out[0] = '0';
        out[1] = 'X';
        * = encodeHexUpper(&_.bytes, out[2 .. N * 2 + 2]);
        return out[0 .. N * 2 + 2];
    }

    /// Format abbreviated Display representation: `0xAABB…CCDD` (mirrors `fmt::Display`).
    /// For hashes shorter than 4 bytes, formats full `0x`-prefixed lowercase hex.
    pub fn formatShort(out: []u8): string ! FixedHashError {
        if (N < 4) {
            return _.toLowerHexPrefixed(out);
        }
        // "0x" (2) + 4 hex chars + "…" (UTF-8 3 bytes: E2 80 A6) + 4 hex chars = 13 bytes
        if (out.len < 13) return FixedHashError.BufferTooSmall;
        out[0] = '0';
        out[1] = 'x';
        * = encodeHex(_.bytes[0..2], out[2..6]);
        out[6] = 0xE2;
        out[7] = 0x80;
        out[8] = 0xA6;
        * = encodeHex(_.bytes[N - 2 .. N], out[9..13]);
        return out[0..13];
    }

    /// Allocate and return `0x`-prefixed lowercase hex string.
    pub fn toHexAlloc(alloc: std.mem.Allocator): ([]u8) ! FixedHashError {
        const buf = unsafe { alloc.alloc(u8, N * 2 + 2) } catch return FixedHashError.OutOfMemory;
        * = _.toLowerHexPrefixed(buf) catch (e) {
            unsafe { alloc.free(buf); }
            return e;
        };
        return buf;
    }

    /// Allocate and return abbreviated `0xAABB…CCDD` display string.
    pub fn formatShortAlloc(alloc: std.mem.Allocator): ([]u8) ! FixedHashError {
        const needed: usize = if (N < 4) N * 2 + 2 else 13;
        const buf = unsafe { alloc.alloc(u8, needed) } catch return FixedHashError.OutOfMemory;
        * = _.formatShort(buf) catch (e) {
            unsafe { alloc.free(buf); }
            return e;
        };
        return buf;
    }
}

/// 32-bit (4-byte) fixed-size hash.
pub type H32 = FixedHash<4>;
/// 64-bit (8-byte) fixed-size hash.
pub type H64 = FixedHash<8>;
/// 128-bit (16-byte) fixed-size hash.
pub type H128 = FixedHash<16>;
/// 160-bit (20-byte) fixed-size hash (e.g. Ethereum address / SHA-1).
pub type H160 = FixedHash<20>;
/// 256-bit (32-byte) fixed-size hash (e.g. SHA-256 / Keccak-256 / BLAKE2b-256).
pub type H256 = FixedHash<32>;
/// 512-bit (64-byte) fixed-size hash (e.g. SHA-512 / Ed25519 signature).
pub type H512 = FixedHash<64>;
