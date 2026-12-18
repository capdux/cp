// Simple IEEE CRC-32 wrappers backed by pure CP table-driven CRC-32.
// Ported 1:1 from crates.io/gzip-header@1.1.0 (`src/crc_reader.rs`).

const std = @import("std");

/// Builds the standard IEEE 802.3 CRC-32 lookup table (polynomial 0xEDB88320).
fn makeCrc32Table(): [256]u32 {
    @setEvalBranchQuota(10000);
    let table: [256]u32 = [0; 256];
    let i: u32 = 0;
    while (i < 256) {
        let c = i;
        let k: u32 = 0;
        while (k < 8) {
            if ((c & 1) != 0) {
                c = 0xEDB88320 ^ (c >> 1);
            } else {
                c >>= 1;
            }
            k += 1;
        }
        table[@as(usize, i)] = c;
        i += 1;
    }
    return table;
}

const CRC32_TABLE: [256]u32 = makeCrc32Table();

/// Computes IEEE CRC-32 continuing from `initial` over `data`.
pub fn crc32Update(initial: u32, data: []const u8): u32 {
    let c = ~initial;
    for (b of data) {
        const idx = @as(usize, (c ^ @as(u32, b)) & 0xFF);
        c = CRC32_TABLE[idx] ^ (c >> 8);
    }
    return ~c;
}

/// Errors returned by `SliceReader` and `CrcReader`.
pub err ReaderError {
    UnexpectedEof,
}

/// A wrapper struct containing a CRC checksum in the format used by gzip and the
/// amount of bytes input to it mod 2^32.
pub struct Crc {
    checksum: u32;
    amt: u32;

    pub static fn new(): Crc { return Crc { checksum: 0, amt: 0 }; }
    pub static fn withInitial(checksum: u32, amt: u32): Crc { return Crc { checksum: checksum, amt: amt }; }
    pub fn sum(): u32 { return _.checksum; }
    pub fn amtAsU32(): u32 { return _.amt; }
    pub fn update(*_, data: []const u8) {
        _.amt = _.amt +% @as(u32, @truncate(data.len));
        _.checksum = crc32Update(_.checksum, data);
    }
    pub fn reset(*_) { _.checksum = 0; _.amt = 0; }
    pub fn eql(other: Crc): bool { return _.checksum == other.checksum && _.amt == other.amt; }
    pub fn toDisplayString(alloc: std.mem.Allocator): []u8! {
        return try std.fmt.allocPrint(alloc, "(0x{x},{d})", .{ _.checksum, _.amt });
    }
}

/// Simple in-memory byte slice reader supporting `read`, `readExact`, `fillBuf`, and `consume`.
pub struct SliceReader {
    data: []const u8;
    pos: usize;

    /// Creates a new `SliceReader` over `data`.
    pub static fn new(data: []const u8): SliceReader {
        return SliceReader {
            data: data,
            pos: 0,
        };
    }

    /// Reads up to `into.len` bytes into `into`, returning the number of bytes read.
    pub fn read(*_, into: []u8): usize! {
        if (_.pos >= _.data.len) {
            return 0;
        }
        const avail = _.data.len - _.pos;
        const n = if (into.len < avail) into.len else avail;
        @memcpy(into[0..n], _.data[_.pos .. _.pos + n]);
        _.pos += n;
        return n;
    }

    /// Reads exactly `into.len` bytes or returns `ReaderError.UnexpectedEof`.
    pub fn readExact(*_, into: []u8)! {
        if (_.data.len - _.pos < into.len) {
            return ReaderError.UnexpectedEof;
        }
        @memcpy(into, _.data[_.pos .. _.pos + into.len]);
        _.pos += into.len;
    }

    /// Returns the remaining unread buffer (`BufRead::fill_buf`).
    pub fn fillBuf(*_): ([]const u8)! {
        return _.data[_.pos..];
    }

    /// Advances the cursor by `amt` bytes (`BufRead::consume`).
    pub fn consume(*_, amt: usize) {
        const avail = _.data.len - _.pos;
        _.pos += if (amt < avail) amt else avail;
    }

    /// Returns the number of remaining unread bytes.
    pub fn remaining(): usize {
        return _.data.len - _.pos;
    }
}

/// A reader that updates the checksum and counter of a `Crc` struct when reading
/// from the wrapped reader.
pub struct CrcReader<R> {
    inner_reader: R;
    crc_state: Crc;

    pub static fn new(r: R): CrcReader<R> { return CrcReader<R> { inner_reader: r, crc_state: Crc.new() }; }
    pub fn crc(): Crc { return _.crc_state; }
    pub fn intoInner(): R { return _.inner_reader; }
    pub fn inner(*_): *R { return *_.inner_reader; }
    pub fn reset(*_) { _.crc_state.reset(); }
    pub fn read(*_, into: []u8): usize! {
        const amt = try _.inner_reader.read(into);
        _.crc_state.update(into[0..amt]);
        return amt;
    }
    pub fn readExact(*_, into: []u8)! {
        let total: usize = 0;
        while (total < into.len) {
            const n = try _.read(into[total..]);
            if (n == 0) { return ReaderError.UnexpectedEof; }
            total += n;
        }
    }
    pub fn readByte(*_): u8! {
        let b: [1]u8 = [0];
        try _.readExact(b[0..1]);
        return b[0];
    }
    pub fn fillBuf(*_): ([]const u8)! { return try _.inner_reader.fillBuf(); }
    pub fn consume(*_, amt: usize) {
        const data = _.inner_reader.fillBuf() catch return;
        const n = if (amt < data.len) amt else data.len;
        _.crc_state.update(data[0..n]);
        _.inner_reader.consume(n);
    }
}
