// Strict TAR stream structural validator: block alignment, checksum audit, format detection,
// and EOF zero-block trailer verification.
const std = @import("std");
import { HEADER_SIZE, isZeroBlock, roundUpToBlock, verifyHeaderChecksum } from "./header_codec.cp";
import { Header, HeaderFormat } from "./header.cp";

/// Detailed structural validation report for a raw TAR byte stream.
pub const TarValidationReport = struct {
    is_valid: bool,
    is_block_aligned: bool,
    raw_header_count: usize,
    ustar_headers: usize,
    gnu_headers: usize,
    old_headers: usize,
    pax_headers: usize,
    gnu_ext_headers: usize,
    checksum_failures: usize,
    trailing_zero_blocks: usize,
    trailing_bytes: usize,
    truncated: bool,

    pub fn hasProperEofTrailer(): bool {
        return _.trailing_zero_blocks >= 2;
    }

    pub fn dominantFormat(): HeaderFormat {
        if (_.ustar_headers >= _.gnu_headers and _.ustar_headers >= _.old_headers) return .Ustar;
        if (_.gnu_headers >= _.old_headers) return .Gnu;
        return .Old;
    }

    pub fn formatSummary(buf: []u8): ![]const u8 {
        return std.fmt.bufPrint(
            buf,
            "valid={} headers={d} (ustar={d}, gnu={d}, old={d}, pax={d}) eof_zeros={d}",
            .{
                _.is_valid,
                _.raw_header_count,
                _.ustar_headers,
                _.gnu_headers,
                _.old_headers,
                _.pax_headers,
                _.trailing_zero_blocks,
            },
        );
    }
};

/// Performs a full structural and checksum audit over a raw TAR byte slice without
/// allocating per-entry buffers.
pub fn validateTarStream(tar_bytes: []const u8): TarValidationReport {
    let report = TarValidationReport {
        is_valid: true,
        is_block_aligned: (tar_bytes.len % HEADER_SIZE) == 0,
        raw_header_count: 0,
        ustar_headers: 0,
        gnu_headers: 0,
        old_headers: 0,
        pax_headers: 0,
        gnu_ext_headers: 0,
        checksum_failures: 0,
        trailing_zero_blocks: 0,
        trailing_bytes: 0,
        truncated: false,
    };

    let pos: usize = 0;
    while (pos < tar_bytes.len) {
        if (pos + HEADER_SIZE > tar_bytes.len) {
            report.truncated = true;
            report.trailing_bytes = tar_bytes.len - pos;
            report.is_valid = false;
            break;
        }

        const block = tar_bytes[pos .. pos + HEADER_SIZE][0..HEADER_SIZE].*;
        if (isZeroBlock(&block)) {
            let z_pos = pos;
            while (z_pos + HEADER_SIZE <= tar_bytes.len) {
                const zb = tar_bytes[z_pos .. z_pos + HEADER_SIZE][0..HEADER_SIZE].*;
                if (!isZeroBlock(&zb)) break;
                report.trailing_zero_blocks += 1;
                z_pos += HEADER_SIZE;
            }
            report.trailing_bytes = tar_bytes.len - z_pos;
            break;
        }

        report.raw_header_count += 1;
        const hdr = Header.fromBytes(block);
        switch (hdr.format()) {
            .Ustar => report.ustar_headers += 1,
            .Gnu => report.gnu_headers += 1,
            .Old => report.old_headers += 1,
        }

        const et = hdr.entryType();
        if (et.isPaxLocalExtensions() or et.isPaxGlobalExtensions() or et.isSolarisXHeader()) {
            report.pax_headers += 1;
        } else if (et.isGnuLongname() or et.isGnuLonglink() or et.isGnuSparse()) {
            report.gnu_ext_headers += 1;
        }

        const ok = verifyHeaderChecksum(&block) catch false;
        if (!ok) {
            report.checksum_failures += 1;
            report.is_valid = false;
        }

        const payload_size = hdr.size() catch {
            report.is_valid = false;
            break;
        };
        const padded: usize = @intCast(roundUpToBlock(payload_size));
        pos += HEADER_SIZE;
        if (pos + @as(usize, @intCast(payload_size)) > tar_bytes.len) {
            report.truncated = true;
            report.is_valid = false;
            break;
        }
        pos = @min(tar_bytes.len, pos + padded);
    }

    return report;
}

/// Counts how many consecutive 512-byte zero blocks appear at the end of `tar_bytes`.
pub fn countTrailingZeroBlocks(tar_bytes: []const u8): usize {
    let count: usize = 0;
    let end = tar_bytes.len - (tar_bytes.len % HEADER_SIZE);
    while (end >= HEADER_SIZE) {
        const block = tar_bytes[end - HEADER_SIZE .. end][0..HEADER_SIZE].*;
        if (!isZeroBlock(&block)) break;
        count += 1;
        end -= HEADER_SIZE;
    }
    return count;
}

/// Quick check whether a byte slice starts with a valid 512-byte TAR header checksum.
pub fn looksLikeTarArchive(bytes: []const u8): bool {
    if (bytes.len < HEADER_SIZE) return false;
    const block = bytes[0..HEADER_SIZE].*;
    if (isZeroBlock(&block)) return bytes.len >= HEADER_SIZE * 2;
    return verifyHeaderChecksum(&block) catch false;
}
