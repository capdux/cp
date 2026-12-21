// Ethereum 20-byte `Address` with EIP-55 / EIP-1191 checksum, CREATE / CREATE2, RLP / Borsh / JSON
// Ported from alloy-primitives/src/bits/address.rs
const std = @import("std");
import {
    AlloyErr, AddressError, Ordering, cmpBytes, eqlBytes, ctEqlBytes,
    isZeroBytes, rlpEncodeLength, rlpEncodeBytes, rlpEncodeU64, rlpDecodeBytes,
} from "./errors.cp";
import {
    HEX_DIGITS_LOWER, hexVal, stripHexPrefix, hasHexPrefix,
    hexEncode, hexEncodePrefixed, hexDecodeToSlice, hexEncodeToSlice,
} from "./hex_codec.cp";
import { keccak256Raw, Keccak256, fnv1a64 } from "./keccak.cp";
import { B160, B256, FixedBytes } from "./fixed_bytes.cp";

// Stack-allocated buffer holding a "0x" + 40-char EIP-55 checksummed address (42 bytes)
pub struct AddressChecksumBuffer {
    pub buf: [42]u8 = [0; 42];

    pub fn asStr(*_): string {
        return &_.buf;
    }

    pub fn asHexNoPrefix(*_): string {
        return _.buf[2..42];
    }

    pub fn eql(other: AddressChecksumBuffer): bool {
        const ok = std.mem.eql(u8, &_.buf, &other.buf);
        return ok;
    }
}

pub struct Address {
    pub bytes: [20]u8 = [0; 20];

    pub const ZERO: Address = Address{ bytes: [0; 20] };
    pub const LEN: usize = 20;

    pub static fn zero(): Address {
        return Address{ bytes: [0; 20] };
    }

    pub static fn repeatByte(b: u8): Address {
        return Address{ bytes: [b; 20] };
    }

    pub static fn withLastByte(b: u8): Address {
        let a = Address.zero();
        a.bytes[19] = b;
        return a;
    }

    pub static fn fromArray(arr: [20]u8): Address {
        return Address{ bytes: arr };
    }

    pub static fn fromSlice(slice: []const u8): !Address {
        if (slice.len != 20) {
            return AlloyErr.InvalidAddressLength;
        }
        let a = Address{};
        @memcpy(&a.bytes, slice);
        return a;
    }

    pub static fn fromB160(b: B160): Address {
        return Address{ bytes: b.bytes };
    }

    // Extract lower 20 bytes from a 32-byte ABI word (B256)
    pub static fn fromWord(word: B256): Address {
        let a = Address{};
        @memcpy(&a.bytes, word.bytes[12..32]);
        return a;
    }

    // Left-pad 20-byte address into a 32-byte ABI word (B256)
    pub fn intoWord(): B256 {
        let w = B256.zero();
        @memcpy(w.bytes[12..32], &_.bytes);
        return w;
    }

    pub fn toB160(): B160 {
        return B160.fromArray(_.bytes);
    }

    pub static fn fromHex(hex_str: string): !Address {
        let a = Address{};
        * = hexDecodeToSlice(hex_str, &a.bytes)?;
        return a;
    }

    pub static fn random(): Address {
        let a = Address{};
        std.crypto.random.bytes(&a.bytes);
        return a;
    }

    // Format EIP-55 (or EIP-1191 when chain_id != null) checksummed address into stack buffer
    pub fn toChecksumBuffer(chain_id: u64?): AddressChecksumBuffer {
        let res = AddressChecksumBuffer{};
        res.buf[0] = '0';
        res.buf[1] = 'x';
        let lower_hex: [40]u8 = [0; 40];
        * = hexEncodeToSlice(&_.bytes, &lower_hex, false) catch unreachable;

        let hash_bytes: [32]u8 = [0; 32];
        if (cid := chain_id) {
            let h = Keccak256.init();
            let cid_buf: [24]u8 = [0; 24];
            let pos: usize = 24;
            let tmp = cid;
            if (tmp == 0) {
                pos = 23;
                cid_buf[23] = '0';
            } else {
                while (tmp > 0) {
                    pos -= 1;
                    cid_buf[pos] = ('0' as u8) + ((tmp % 10) as u8);
                    tmp /= 10;
                }
            }
            h.update(cid_buf[pos..24]);
            h.update("0x");
            h.update(&lower_hex);
            hash_bytes = h.finalize();
        } else {
            hash_bytes = keccak256Raw(&lower_hex);
        }

        let i: usize = 0;
        while (i < 40) {
            let c = lower_hex[i];
            if (c >= 'a' && c <= 'f') {
                const hash_byte = hash_bytes[i / 2];
                const nibble = if ((i & 1) == 0) (hash_byte >> 4) else (hash_byte & 0x0f);
                if (nibble >= 8) {
                    c = c - ('a' - 'A');
                }
            }
            res.buf[2 + i] = c;
            i += 1;
        }
        return res;
    }

    pub fn toChecksum(alloc: std.mem.Allocator, chain_id: u64?): ![]u8 {
        const cb = _.toChecksumBuffer(chain_id);
        let out = unsafe { alloc.alloc(u8, 42) }?;
        @memcpy(out, &cb.buf);
        return out;
    }

    // Parse and strictly verify EIP-55 (or EIP-1191 if chain_id is provided) checksum
    pub static fn parseChecksummed(s: string, chain_id: u64?): !Address {
        const raw = stripHexPrefix(s);
        if (raw.len != 40) {
            return AlloyErr.InvalidAddressLength;
        }
        const addr = Address.fromHex(s)?;
        let expected = addr.toChecksumBuffer(chain_id);
        if (!std.mem.eql(u8, raw, expected.asHexNoPrefix())) {
            return AlloyErr.InvalidChecksum;
        }
        return addr;
    }

    // Check if an address string has valid EIP-55 checksum (or is all-lowercase/all-uppercase)
    pub static fn isValidChecksummed(s: string, chain_id: u64?): bool {
        const res = Address.parseChecksummed(s, chain_id) catch return false;
        * = res;
        return true;
    }

    // Compute contract address created via EVM CREATE opcode:
    // keccak256(rlp([sender, nonce]))[12..32]
    pub fn create(nonce: u64): Address {
        let buf: [32]u8 = [0; 32];
        // RLP encode address (20 bytes => 0x94 || 20 bytes = 21 bytes)
        // RLP encode nonce:
        //   nonce == 0 => 0x80 (1 byte)
        //   0 < nonce < 0x80 => single byte (1 byte)
        //   nonce >= 0x80 => (0x80 + k) || k bytes
        let nonce_buf: [9]u8 = [0; 9];
        let nonce_len: usize = 0;
        if (nonce == 0) {
            nonce_buf[0] = 0x80;
            nonce_len = 1;
        } else if (nonce < 0x80) {
            nonce_buf[0] = nonce as u8;
            nonce_len = 1;
        } else {
            let tmp_bytes: [8]u8 = [0; 8];
            let tmp = nonce;
            let k: usize = 0;
            while (tmp > 0) {
                tmp_bytes[7 - k] = (tmp & 0xff) as u8;
                tmp >>= 8;
                k += 1;
            }
            nonce_buf[0] = 0x80 + (k as u8);
            @memcpy(nonce_buf[1..(1 + k)], tmp_bytes[(8 - k)..8]);
            nonce_len = 1 + k;
        }
        const payload_len: usize = 21 + nonce_len;
        buf[0] = 0xc0 + (payload_len as u8);
        buf[1] = 0x94;
        @memcpy(buf[2..22], &_.bytes);
        @memcpy(buf[22..(22 + nonce_len)], nonce_buf[0..nonce_len]);
        const digest = keccak256Raw(buf[0..(1 + payload_len)]);
        let out = Address{};
        @memcpy(&out.bytes, digest[12..32]);
        return out;
    }

    // Compute contract address created via EVM CREATE2 opcode (EIP-1014):
    // keccak256(0xff || sender || salt || init_code_hash)[12..32]
    pub fn create2(salt: B256, init_code_hash: B256): Address {
        let buf: [85]u8 = [0; 85];
        buf[0] = 0xff;
        @memcpy(buf[1..21], &_.bytes);
        @memcpy(buf[21..53], &salt.bytes);
        @memcpy(buf[53..85], &init_code_hash.bytes);
        const digest = keccak256Raw(&buf);
        let out = Address{};
        @memcpy(&out.bytes, digest[12..32]);
        return out;
    }

    // Compute CREATE2 address directly from raw init_code bytecode
    pub fn create2FromCode(salt: B256, init_code: []const u8): Address {
        const code_hash = B256.fromArray(keccak256Raw(init_code));
        return _.create2(salt, code_hash);
    }

    // Derive Ethereum address from uncompressed 64-byte secp256k1 public key
    pub static fn fromRawPublicKey(pubkey64: [64]u8): Address {
        const digest = keccak256Raw(&pubkey64);
        let out = Address{};
        @memcpy(&out.bytes, digest[12..32]);
        return out;
    }

    pub fn isZero(): bool {
        const res = isZeroBytes(&_.bytes);
        return res;
    }

    pub fn asSlice(*_): []const u8 {
        return &_.bytes;
    }

    pub fn asMutSlice(*_): []u8 {
        return &_.bytes;
    }

    pub fn eql(other: Address): bool {
        const res = eqlBytes(&_.bytes, &other.bytes);
        return res;
    }

    pub fn ctEql(other: Address): bool {
        const res = ctEqlBytes(&_.bytes, &other.bytes);
        return res;
    }

    pub fn cmp(other: Address): Ordering {
        const res = cmpBytes(&_.bytes, &other.bytes);
        return res;
    }

    pub fn hash64(): u64 {
        const res = fnv1a64(&_.bytes);
        return res;
    }

    pub fn keccak256(): B256 {
        const digest = keccak256Raw(&_.bytes);
        return B256.fromArray(digest);
    }

    pub fn toHex(alloc: std.mem.Allocator): ![]u8 {
        const res = hexEncodePrefixed(alloc, &_.bytes)?;
        return res;
    }

    pub fn toHexNoPrefix(alloc: std.mem.Allocator): ![]u8 {
        const res = hexEncode(alloc, &_.bytes)?;
        return res;
    }

    pub fn rlpEncode(alloc: std.mem.Allocator): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        rlpEncodeBytes(&_.bytes, &out, alloc)?;
        return out.toOwnedSlice(alloc);
    }

    pub static fn rlpDecode(input: []const u8): !Address {
        const decoded = rlpDecodeBytes(input)?;
        return Address.fromSlice(decoded.payload);
    }

    pub fn borshEncode(): [20]u8 {
        return _.bytes;
    }

    pub static fn borshDecode(input: []const u8): !Address {
        if (input.len < 20) {
            return AlloyErr.BorshUnexpectedEof;
        }
        return Address.fromSlice(input[0..20]);
    }

    pub fn toJsonString(alloc: std.mem.Allocator): ![]u8 {
        const cb = _.toChecksumBuffer(null);
        let out = unsafe { alloc.alloc(u8, 44) }?;
        out[0] = '"';
        @memcpy(out[1..43], &cb.buf);
        out[43] = '"';
        return out;
    }

    pub static fn fromJsonString(json_str: string): !Address {
        if (json_str.len < 2 || json_str[0] != '"' || json_str[json_str.len - 1] != '"') {
            return AlloyErr.InvalidHexCharacter;
        }
        return Address.fromHex(json_str[1..(json_str.len - 1)]);
    }

    pub fn bitAnd(other: Address): Address {
        let out = Address{};
        let i: usize = 0;
        while (i < 20) {
            out.bytes[i] = _.bytes[i] & other.bytes[i];
            i += 1;
        }
        return out;
    }

    pub fn bitOr(other: Address): Address {
        let out = Address{};
        let i: usize = 0;
        while (i < 20) {
            out.bytes[i] = _.bytes[i] | other.bytes[i];
            i += 1;
        }
        return out;
    }

    pub fn bitXor(other: Address): Address {
        let out = Address{};
        let i: usize = 0;
        while (i < 20) {
            out.bytes[i] = _.bytes[i] ^ other.bytes[i];
            i += 1;
        }
        return out;
    }
}
