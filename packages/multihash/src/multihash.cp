// Core `Multihash` data structure, varint framing, and SCALE codec.
// 1:1 port of `multihash/src/multihash.rs`.

const std = @import("std");
import { CpVec } from "cap:col";
import { encodeUleb128, decodeUleb128, uleb128Size } from "unsigned-varint";
import { MultihashError, ErrorKind, VarintErrorKind } from "./error.cp";
import { SliceReader, SliceWriter, VecWriter, IoError } from "./noStdIo.cp";

pub const MAX_DIGEST_SIZE: usize = 255;
pub const DEFAULT_CAPACITY: usize = 64;

/// Result of decoding or constructing a `Multihash`.
pub struct MultihashResult {
    pub ok: bool = false;
    pub value: Multihash = Multihash {};
    pub err: MultihashError = MultihashError.ok();
}

/// Result of writing a `Multihash` to a stream.
pub struct WriteResult {
    pub ok: bool = false;
    pub written: usize = 0;
    pub err: MultihashError = MultihashError.ok();
}

/// Result of decoding a varint u64 from a `SliceReader`.
pub struct VarintReadResult {
    pub ok: bool = false;
    pub value: u64 = 0;
    pub err: MultihashError = MultihashError.ok();
}

/// Decomposed `(code, digest_buf, size)` tuple returned by `intoInner`.
pub struct MultihashInner {
    pub code: u64 = 0;
    pub digest: [255]u8 = [0; 255];
    pub size: u8 = 0;
}

/// Reads a strictly minimal ULEB128 u64 from `reader` using `unsigned-varint`.
pub fn readVarintU64(reader: *SliceReader): VarintReadResult {
    let buf: [10]u8 = [0; 10];
    let i: usize = 0;
    while (i < 10) {
        if (b := reader.readByte()) {
            buf[i] = b;
            if ((b & 0x80) == 0) {
                const len = i + 1;
                if (len > 1 && b == 0) {
                    return VarintReadResult { ok: false, value: 0, err: MultihashError.varintNotMinimal() };
                }
                const decoded = decodeUleb128(buf[0..len]);
                if (!decoded.ok) {
                    return VarintReadResult { ok: false, value: 0, err: MultihashError.varintOverflow() };
                }
                return VarintReadResult { ok: true, value: decoded.value, err: MultihashError.ok() };
            }
            i += 1;
        } else {
            return VarintReadResult { ok: false, value: 0, err: MultihashError.insufficientVarintBytes() };
        }
    }
    return VarintReadResult { ok: false, value: 0, err: MultihashError.varintOverflow() };
}

/// Self-describing hash digest (`multihash::Multihash<S>`).
/// Supports any capacity `cap` in `0..=255` (default 64).
pub struct Multihash {
    pub code_val: u64 = 0;
    pub size_val: u8 = 0;
    pub cap_val: usize = DEFAULT_CAPACITY;
    pub digest_buf: [255]u8 = [0; 255];

    /// Default empty multihash (`code = 0`, `size = 0`, `cap = 64`).
    pub static fn defaultWithCap(cap: usize): Multihash {
        const clamped = if (cap > MAX_DIGEST_SIZE) MAX_DIGEST_SIZE else cap;
        return Multihash { code_val: 0, size_val: 0, cap_val: clamped, digest_buf: [0; 255] };
    }

    /// Wraps `input_digest` with `code`, enforcing maximum capacity `cap`.
    pub static fn wrapWithCap(cap: usize, hash_code: u64, input_digest: []const u8): MultihashResult {
        const clamped = if (cap > MAX_DIGEST_SIZE) MAX_DIGEST_SIZE else cap;
        if (input_digest.len > clamped) {
            return MultihashResult { ok: false, value: Multihash {}, err: MultihashError.invalidSize(input_digest.len as u64) };
        }
        let mh = Multihash {
            code_val: hash_code,
            size_val: input_digest.len as u8,
            cap_val: clamped,
            digest_buf: [0; 255],
        };
        for (i of 0..input_digest.len) {
            mh.digest_buf[i] = input_digest[i];
        }
        return MultihashResult { ok: true, value: mh, err: MultihashError.ok() };
    }

    /// Wraps `input_digest` with `hash_code` using default 64-byte capacity (`Multihash<64>::wrap`).
    pub static fn wrap(hash_code: u64, input_digest: []const u8): MultihashResult {
        return Multihash.wrapWithCap(DEFAULT_CAPACITY, hash_code, input_digest);
    }

    /// Wraps `input_digest` with `hash_code` using 32-byte capacity (`Multihash<32>::wrap`).
    pub static fn wrap32(hash_code: u64, input_digest: []const u8): MultihashResult {
        return Multihash.wrapWithCap(32, hash_code, input_digest);
    }

    /// Returns the multihash codec identifier.
    pub fn code(): u64 {
        return _.code_val;
    }

    /// Returns the actual digest length in bytes.
    pub fn size(): u8 {
        return _.size_val;
    }

    /// Returns the configured digest capacity (`S`).
    pub fn capacity(): usize {
        return _.cap_val;
    }

    /// Returns the active digest byte slice.
    pub fn digest(): []const u8 {
        return _.digest_buf[0..(_.size_val as usize)];
    }

    /// Reads a multihash from a `SliceReader` with capacity `cap`.
    pub static fn read(reader: *SliceReader, cap: usize): MultihashResult {
        const clamped = if (cap > MAX_DIGEST_SIZE) MAX_DIGEST_SIZE else cap;
        const code_res = readVarintU64(reader);
        if (!code_res.ok) {
            return MultihashResult { ok: false, value: Multihash {}, err: code_res.err };
        }
        const size_res = readVarintU64(reader);
        if (!size_res.ok) {
            return MultihashResult { ok: false, value: Multihash {}, err: size_res.err };
        }
        if (size_res.value > (clamped as u64) || size_res.value > (MAX_DIGEST_SIZE as u64)) {
            return MultihashResult { ok: false, value: Multihash {}, err: MultihashError.invalidSize(size_res.value) };
        }
        const sz = size_res.value as usize;
        let mh = Multihash {
            code_val: code_res.value,
            size_val: sz as u8,
            cap_val: clamped,
            digest_buf: [0; 255],
        };
        const io_err = reader.readExact(mh.digest_buf[0..sz]);
        if (!io_err.isOk()) {
            return MultihashResult { ok: false, value: Multihash {}, err: MultihashError.fromIo(io_err) };
        }
        return MultihashResult { ok: true, value: mh, err: MultihashError.ok() };
    }

    /// Parses a multihash from an exact byte slice (rejecting trailing bytes).
    pub static fn fromBytesWithCap(cap: usize, bytes: []const u8): MultihashResult {
        let reader = SliceReader.new(bytes);
        const res = Multihash.read(&reader, cap);
        if (!res.ok) return res;
        if (!reader.isEmpty()) {
            return MultihashResult {
                ok: false,
                value: Multihash {},
                err: MultihashError.invalidSize(reader.remainingLen() as u64),
            };
        }
        return res;
    }

    /// Parses a multihash from bytes with default 64-byte capacity.
    pub static fn fromBytes(bytes: []const u8): MultihashResult {
        return Multihash.fromBytesWithCap(DEFAULT_CAPACITY, bytes);
    }

    /// Parses a multihash from bytes with 32-byte capacity.
    pub static fn fromBytes32(bytes: []const u8): MultihashResult {
        return Multihash.fromBytesWithCap(32, bytes);
    }

    /// Returns the number of bytes required to encode this multihash.
    pub fn encodedLen(): usize {
        return uleb128Size(_.code_val) + uleb128Size(_.size_val as u64) + (_.size_val as usize);
    }

    /// Writes the multihash into a `SliceWriter`, returning total bytes written.
    pub fn writeToSlice(writer: *SliceWriter): WriteResult {
        let code_buf: [10]u8 = [0; 10];
        const code_len = encodeUleb128(_.code_val, &code_buf).?;
        let size_buf: [2]u8 = [0; 2];
        const size_len = encodeUleb128(_.size_val as u64, &size_buf).?;
        const dig = _.digest();

        const e1 = writer.writeAll(code_buf[0..code_len]);
        if (!e1.isOk()) return WriteResult { ok: false, written: 0, err: MultihashError.fromIo(e1) };
        const e2 = writer.writeAll(size_buf[0..size_len]);
        if (!e2.isOk()) return WriteResult { ok: false, written: 0, err: MultihashError.fromIo(e2) };
        const e3 = writer.writeAll(dig);
        if (!e3.isOk()) return WriteResult { ok: false, written: 0, err: MultihashError.fromIo(e3) };

        return WriteResult { ok: true, written: code_len + size_len + dig.len, err: MultihashError.ok() };
    }

    /// Writes the multihash into a growable `CpVec<u8>`.
    pub fn writeToVec(out: *CpVec<u8>): usize {
        let code_buf: [10]u8 = [0; 10];
        const code_len = encodeUleb128(_.code_val, &code_buf).?;
        let size_buf: [2]u8 = [0; 2];
        const size_len = encodeUleb128(_.size_val as u64, &size_buf).?;
        const dig = _.digest();

        let vw = VecWriter.new(out);
        * = vw.writeAll(code_buf[0..code_len]);
        * = vw.writeAll(size_buf[0..size_len]);
        * = vw.writeAll(dig);
        return code_len + size_len + dig.len;
    }

    /// Returns a newly allocated `CpVec<u8>` containing the encoded multihash bytes.
    pub fn toBytes(): CpVec<u8> {
        let out: CpVec<u8> = CpVec<u8>.new();
        * = _.writeToVec(&out);
        return out;
    }

    /// Returns a copy of this multihash truncated to at most `new_size` bytes.
    pub fn truncate(new_size: u8): Multihash {
        let mh = Multihash {
            code_val: _.code_val,
            size_val: if (new_size < _.size_val) new_size else _.size_val,
            cap_val: _.cap_val,
            digest_buf: _.digest_buf,
        };
        return mh;
    }

    /// Resizes the backing capacity to `new_cap`, failing if `size() > new_cap`.
    pub fn resize(new_cap: usize): MultihashResult {
        const clamped = if (new_cap > MAX_DIGEST_SIZE) MAX_DIGEST_SIZE else new_cap;
        if ((_.size_val as usize) > clamped) {
            return MultihashResult { ok: false, value: Multihash {}, err: MultihashError.invalidSize(_.size_val as u64) };
        }
        let mh = Multihash {
            code_val: _.code_val,
            size_val: _.size_val,
            cap_val: clamped,
            digest_buf: [0; 255],
        };
        for (i of 0..(_.size_val as usize)) {
            mh.digest_buf[i] = _.digest_buf[i];
        }
        return MultihashResult { ok: true, value: mh, err: MultihashError.ok() };
    }

    /// Decomposes into `(code, digest_buf, size)`.
    pub fn intoInner(): MultihashInner {
        return MultihashInner { code: _.code_val, digest: _.digest_buf, size: _.size_val };
    }

    /// Equality across any capacities: compares `code` and active `digest()` slice.
    pub fn eql(other: Multihash): bool {
        return _.code_val == other.code_val && std.mem.eql(u8, _.digest(), other.digest());
    }

    /// FNV-1a 64-bit hash over `code` and active `digest()` bytes (ignoring unused tail).
    pub fn hash(): u64 {
        let h: u64 = 0xcbf29ce484222325;
        let c = _.code_val;
        for (i of 0..8) {
            h ^= (c & 0xFF);
            h *%= 0x100000001b3;
            c >>= 8;
        }
        const dig = _.digest();
        for (j of 0..dig.len) {
            h ^= dig[j] as u64;
            h *%= 0x100000001b3;
        }
        return h;
    }

    /// SCALE-codec encode: little-endian u64 `code`, 1-byte `size`, raw `digest` bytes.
    pub fn encodeScale(out: *CpVec<u8>) {
        let c = _.code_val;
        for (i of 0..8) {
            out.push((c & 0xFF) as u8);
            c >>= 8;
        }
        out.push(_.size_val);
        const dig = _.digest();
        for (j of 0..dig.len) out.push(dig[j]);
    }

    /// SCALE-codec decode from a `SliceReader`.
    pub static fn decodeScale(reader: *SliceReader, cap: usize): MultihashResult {
        const clamped = if (cap > MAX_DIGEST_SIZE) MAX_DIGEST_SIZE else cap;
        let hdr: [9]u8 = [0; 9];
        const e1 = reader.readExact(&hdr);
        if (!e1.isOk()) return MultihashResult { ok: false, value: Multihash {}, err: MultihashError.fromIo(e1) };
        let hash_code: u64 = 0;
        for (i of 0..8) {
            hash_code |= (hdr[i] as u64) << ((i * 8) as u6);
        }
        const sz = hdr[8] as usize;
        if (sz > clamped) {
            return MultihashResult { ok: false, value: Multihash {}, err: MultihashError.invalidSize(sz as u64) };
        }
        let mh = Multihash { code_val: hash_code, size_val: sz as u8, cap_val: clamped, digest_buf: [0; 255] };
        const e2 = reader.readExact(mh.digest_buf[0..sz]);
        if (!e2.isOk()) return MultihashResult { ok: false, value: Multihash {}, err: MultihashError.fromIo(e2) };
        return MultihashResult { ok: true, value: mh, err: MultihashError.ok() };
    }
}
