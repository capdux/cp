// Source: npm/hash-base@3.1.2 (https://github.com/crypto-browserify/hash-base, MIT) | Upstream LOC: 129 -> CP LOC: 290 (225%)
const std = @import("std");

/// Encoding formats supported by `HashBase.update` and `HashBase.digest` / `toBuffer`.
pub enum Encoding {
    Raw,
    Utf8,
    Hex,
    Base64,
    Latin1,
}

/// Errors returned by `HashBase` and `toBuffer`.
pub error HashBaseError {
    DigestAlreadyCalled,
    UpdateNotImplemented,
    DigestNotImplemented,
    InvalidEncoding,
    InvalidHexLength,
    InvalidHexCharacter,
    InvalidBase64,
    OutOfMemory,
}

/// Callback type for block compression (`_update` in upstream `HashBase`).
pub type BlockUpdateFn = *const fn (*anyopaque, []const u8) void;

/// Callback type for digest finalization (`_digest` in upstream `HashBase`).
/// Writes digest bytes into allocator-owned buffer.
pub type DigestFinalizeFn = *const fn (*anyopaque, std.mem.Allocator, []const u8, usize, [4]u32) HashBaseError![]u8;

/// Converts input bytes or encoded string into a freshly allocated byte buffer.
/// Mirrors `hash-base/to-buffer.js` with support for utf8, hex, base64, and latin1.
pub fn toBuffer(alloc: std.mem.Allocator, data: []const u8, encoding: Encoding): HashBaseError![]u8 {
    if (encoding == Encoding.Raw || encoding == Encoding.Utf8 || encoding == Encoding.Latin1) {
        const out = alloc.alloc(u8, data.len) catch return HashBaseError.OutOfMemory;
        @memcpy(out, data);
        return out;
    }
    if (encoding == Encoding.Hex) {
        if (data.len % 2 != 0) {
            return HashBaseError.InvalidHexLength;
        }
        const out_len = data.len / 2;
        let out = alloc.alloc(u8, out_len) catch return HashBaseError.OutOfMemory;
        let i: usize = 0;
        while (i < out_len) {
            const hi = decodeHexNibble(data[i * 2]) orelse {
                alloc.free(out);
                return HashBaseError.InvalidHexCharacter;
            };
            const lo = decodeHexNibble(data[i * 2 + 1]) orelse {
                alloc.free(out);
                return HashBaseError.InvalidHexCharacter;
            };
            out[i] = (hi << 4) | lo;
            i += 1;
        }
        return out;
    }
    if (encoding == Encoding.Base64) {
        const decoder = std.base64.standard.Decoder;
        const decoded_len = decoder.calcSizeForSlice(data) catch return HashBaseError.InvalidBase64;
        const out = alloc.alloc(u8, decoded_len) catch return HashBaseError.OutOfMemory;
        decoder.decode(out, data) catch {
            alloc.free(out);
            return HashBaseError.InvalidBase64;
        };
        return out;
    }
    return HashBaseError.InvalidEncoding;
}

/// Encodes raw digest bytes into the requested string encoding (`hex`, `base64`, `utf8`/`latin1`/`raw`).
pub fn encodeDigest(alloc: std.mem.Allocator, raw: []const u8, encoding: Encoding): HashBaseError![]u8 {
    if (encoding == Encoding.Raw || encoding == Encoding.Utf8 || encoding == Encoding.Latin1) {
        const out = alloc.alloc(u8, raw.len) catch return HashBaseError.OutOfMemory;
        @memcpy(out, raw);
        return out;
    }
    if (encoding == Encoding.Hex) {
        const hex_chars = "0123456789abcdef";
        let out = alloc.alloc(u8, raw.len * 2) catch return HashBaseError.OutOfMemory;
        let i: usize = 0;
        while (i < raw.len) {
            const b = raw[i];
            out[i * 2] = hex_chars[@as(usize, @intCast(b >> 4))];
            out[i * 2 + 1] = hex_chars[@as(usize, @intCast(b & 0x0f))];
            i += 1;
        }
        return out;
    }
    if (encoding == Encoding.Base64) {
        const encoder = std.base64.standard.Encoder;
        const encoded_len = encoder.calcSize(raw.len);
        const out = alloc.alloc(u8, encoded_len) catch return HashBaseError.OutOfMemory;
        * = encoder.encode(out, raw);
        return out;
    }
    return HashBaseError.InvalidEncoding;
}

fn decodeHexNibble(c: u8): u8? {
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return null;
}

/// Abstract base class for block-oriented streaming hash implementations.
/// Ported 1:1 from `crypto-browserify/hash-base@3.1.2`.
pub struct HashBase {
    pub alloc: std.mem.Allocator,
    /// Internal block buffer of size `_block_size`.
    pub _block: []u8,
    /// Configured block size in bytes (e.g., 64 for SHA-256/MD5, 128 for SHA-512).
    pub _block_size: usize,
    /// Current write cursor inside `_block`.
    pub _block_offset: usize,
    /// 128-bit total bit length stored as four 32-bit little-endian limbs (`_length[0..4]`).
    pub _length: [4]u32,
    /// Whether `digest()` has already been called.
    pub _finalized: bool,
    /// Optional subclass context pointer passed to `_update_fn` and `_digest_fn`.
    pub _ctx: (*anyopaque)?,
    /// Subclass block compression hook (`_update`).
    pub _update_fn: BlockUpdateFn?,
    /// Subclass digest finalization hook (`_digest`).
    pub _digest_fn: DigestFinalizeFn?,

    /// Allocates a new `HashBase` with the given `block_size` in bytes.
    pub static fn init(alloc: std.mem.Allocator, block_size: usize): HashBaseError!HashBase {
        const buf = alloc.alloc(u8, block_size) catch return HashBaseError.OutOfMemory;
        @memset(buf, 0);
        return HashBase {
            alloc: alloc,
            _block: buf,
            _block_size: block_size,
            _block_offset: 0,
            _length: [0, 0, 0, 0],
            _finalized: false,
            _ctx: null,
            _update_fn: null,
            _digest_fn: null,
        };
    }

    /// Allocates a new `HashBase` bound to concrete subclass `_update` and `_digest` hooks.
    pub static fn initWithHooks(
        alloc: std.mem.Allocator,
        block_size: usize,
        ctx: *anyopaque,
        update_fn: BlockUpdateFn,
        digest_fn: DigestFinalizeFn,
    ): HashBaseError!HashBase {
        let base = try HashBase.init(alloc, block_size);
        base._ctx = ctx;
        base._update_fn = update_fn;
        base._digest_fn = digest_fn;
        return base;
    }

    /// Releases the internal block buffer.
    pub fn deinit(*_) {
        @memset(_._block, 0);
        _.alloc.free(_._block);
        _._block_offset = 0;
    }

    /// Transform-stream hook: feeds a chunk into `update()`.
    pub fn _transform(*_, chunk: []const u8, encoding: Encoding): HashBaseError!void {
        try _.updateEncoded(chunk, encoding);
    }

    /// Transform-stream flush hook: finalizes and returns the raw digest buffer.
    pub fn _flush(*_): HashBaseError![]u8 {
        return try _.digest(Encoding.Raw);
    }

    /// Updates the hash state with raw bytes (equivalent to `update(buf)`).
    pub fn update(*_, data: []const u8): HashBaseError!void {
        try _.updateEncoded(data, Encoding.Raw);
    }

    /// Updates the hash state with data decoded according to `encoding`.
    /// Consumes full blocks into `_update()` and accumulates bit length into `_length[0..4]`.
    pub fn updateEncoded(*_, data: []const u8, encoding: Encoding): HashBaseError!void {
        if (_._finalized) {
            return HashBaseError.DigestAlreadyCalled;
        }

        const owned_buf = if (encoding == Encoding.Raw || encoding == Encoding.Utf8 || encoding == Encoding.Latin1)
            null
        else
            try toBuffer(_.alloc, data, encoding);
        defer if (b := owned_buf) _.alloc.free(b);

        let data_buf: []const u8 = data;
        if (b := owned_buf) {
            data_buf = b;
        }

        // Consume full blocks
        let offset: usize = 0;
        while (_._block_offset + data_buf.len - offset >= _._block_size) {
            let i: usize = _._block_offset;
            while (i < _._block_size) {
                _._block[i] = data_buf[offset];
                i += 1;
                offset += 1;
            }
            try _._update();
            _._block_offset = 0;
        }
        while (offset < data_buf.len) {
            _._block[_._block_offset] = data_buf[offset];
            _._block_offset += 1;
            offset += 1;
        }

        // Update 128-bit bit length counter (`data_buf.len * 8`) across 4 x 32-bit limbs
        let j: usize = 0;
        let carry: u64 = @as(u64, @intCast(data_buf.len)) * 8;
        while (carry > 0 && j < 4) {
            const sum: u64 = @as(u64, @intCast(_._length[j])) + carry;
            _._length[j] = @as(u32, @intCast(sum & 0xffffffff));
            carry = sum >> 32;
            j += 1;
        }
    }

    /// Invokes the subclass `_update` block compression hook.
    pub fn _update(*_): HashBaseError!void {
        if (func := _._update_fn) {
            if (ctx := _._ctx) {
                func(ctx, _._block);
                return;
            }
        }
        return HashBaseError.UpdateNotImplemented;
    }

    /// Finalizes the hash, encodes the digest, and resets internal block/length state.
    pub fn digest(*_, encoding: Encoding): HashBaseError![]u8 {
        if (_._finalized) {
            return HashBaseError.DigestAlreadyCalled;
        }
        _._finalized = true;

        const raw_digest = try _._digest();
        const result = if (encoding == Encoding.Raw)
            raw_digest
        else blk: {
            defer _.alloc.free(raw_digest);
            break :blk try encodeDigest(_.alloc, raw_digest, encoding);
        };

        // Reset state after finalization
        @memset(_._block, 0);
        _._block_offset = 0;
        let i: usize = 0;
        while (i < 4) {
            _._length[i] = 0;
            i += 1;
        }

        return result;
    }

    /// Invokes the subclass `_digest` finalization hook.
    pub fn _digest(*_): HashBaseError![]u8 {
        if (func := _._digest_fn) {
            if (ctx := _._ctx) {
                return try func(ctx, _.alloc, _._block, _._block_offset, _._length);
            }
        }
        return HashBaseError.DigestNotImplemented;
    }

    /// Returns the total number of bits ingested so far (low 64 bits).
    pub fn totalBitLength(*_): u64 {
        return @as(u64, @intCast(_._length[0])) | (@as(u64, @intCast(_._length[1])) << 32);
    }
}
