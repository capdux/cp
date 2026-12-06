// CRC-32 (IEEE 802.3 slice-by-8) and Adler-32 (RFC 1950) checksums
// 1:1 port of `zune-inflate/src/crc.rs` + `calc_adler_hash`.

import { CRC32_SLICE1_TABLE, CRC32_SLICE8_TABLE } from "./crc_tables.cp";

/// Calculate CRC-32 for `data` with an initial `crc` value using libdeflate's
/// slice-by-8 lookup tables (identical to upstream `zune_inflate::crc::crc32`).
///
/// For standard gzip CRC-32, pass `initial = 0xFFFFFFFF` and bitwise-invert (`~`)
/// the returned value.
pub fn crc32(data: []const u8, initial: u32): u32 {
    let crc: u32 = initial;
    let pos: usize = 0;

    // Main slice-by-8 loop
    while (pos + 8 <= data.len) {
        const v1: u32 = (data[pos] as u32)
            | ((data[pos + 1] as u32) << 8)
            | ((data[pos + 2] as u32) << 16)
            | ((data[pos + 3] as u32) << 24);
        const v2: u32 = (data[pos + 4] as u32)
            | ((data[pos + 5] as u32) << 8)
            | ((data[pos + 6] as u32) << 16)
            | ((data[pos + 7] as u32) << 24);

        const x: u32 = crc ^ v1;
        crc = CRC32_SLICE8_TABLE[0x700 + ((x & 0xFF) as usize)]
            ^ CRC32_SLICE8_TABLE[0x600 + (((x >> 8) & 0xFF) as usize)]
            ^ CRC32_SLICE8_TABLE[0x500 + (((x >> 16) & 0xFF) as usize)]
            ^ CRC32_SLICE8_TABLE[0x400 + (((x >> 24) & 0xFF) as usize)]
            ^ CRC32_SLICE8_TABLE[0x300 + ((v2 & 0xFF) as usize)]
            ^ CRC32_SLICE8_TABLE[0x200 + (((v2 >> 8) & 0xFF) as usize)]
            ^ CRC32_SLICE8_TABLE[0x100 + (((v2 >> 16) & 0xFF) as usize)]
            ^ CRC32_SLICE8_TABLE[0x000 + (((v2 >> 24) & 0xFF) as usize)];

        pos += 8;
    }

    // Handle remaining tail bytes (< 8)
    while (pos < data.len) {
        const idx = ((crc & 0xFF) ^ (data[pos] as u32)) as usize;
        crc = (crc >> 8) ^ CRC32_SLICE1_TABLE[idx];
        pos += 1;
    }

    return crc;
}

/// Computes the standard IEEE 802.3 / Gzip CRC-32 of `data`.
pub fn gzipCrc32(data: []const u8): u32 {
    return ~crc32(data, 0xFFFFFFFF);
}

/// Modulo prime for Adler-32 checksum (65521 = largest prime < 2^16).
pub const ADLER32_MOD: u32 = 65521;

/// Maximum bytes processed before modulo reduction to avoid u32 overflow
/// (NMAX = 5552 from RFC 1950 / zlib).
const ADLER32_NMAX: usize = 5552;

/// Computes the RFC 1950 Adler-32 checksum of `data`.
/// Matches upstream `zune_inflate::utils::calc_adler_hash`.
pub fn calcAdlerHash(data: []const u8): u32 {
    let s1: u32 = 1;
    let s2: u32 = 0;
    let pos: usize = 0;

    while (pos < data.len) {
        const rem = data.len - pos;
        const block = if (rem < ADLER32_NMAX) rem else ADLER32_NMAX;
        let end = pos + block;
        while (pos < end) {
            s1 += data[pos] as u32;
            s2 += s1;
            pos += 1;
        }
        s1 = s1 % ADLER32_MOD;
        s2 = s2 % ADLER32_MOD;
    }

    return (s2 << 16) | s1;
}
