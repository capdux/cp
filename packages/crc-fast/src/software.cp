// 16-lane slicing-by-16 CRC-16, CRC-32, and CRC-64 engine + runtime table generators
// 1:1 port of crates.io/crc-fast@1.10.0 src/arch/software.rs

import { CrcAlgorithm, CrcParams } from "./consts.cp";
import {
    CRC16_ARC_TABLE,
    CRC16_CDMA2000_TABLE,
    CRC16_CMS_TABLE,
    CRC16_DDS_110_TABLE,
    CRC16_DECT_R_TABLE,
} from "./tables/crc16_part1.cp";
import {
    CRC16_DECT_X_TABLE,
    CRC16_DNP_TABLE,
    CRC16_EN_13757_TABLE,
    CRC16_GENIBUS_TABLE,
    CRC16_GSM_TABLE,
} from "./tables/crc16_part2.cp";
import {
    CRC16_IBM_3740_TABLE,
    CRC16_IBM_SDLC_TABLE,
    CRC16_ISO_IEC_14443_3_A_TABLE,
    CRC16_KERMIT_TABLE,
    CRC16_LJ1200_TABLE,
} from "./tables/crc16_part3.cp";
import {
    CRC16_M17_TABLE,
    CRC16_MAXIM_DOW_TABLE,
    CRC16_MCRF4XX_TABLE,
    CRC16_MODBUS_TABLE,
    CRC16_NRSC_5_TABLE,
} from "./tables/crc16_part4.cp";
import {
    CRC16_OPENSAFETY_A_TABLE,
    CRC16_OPENSAFETY_B_TABLE,
    CRC16_PROFIBUS_TABLE,
    CRC16_RIELLO_TABLE,
    CRC16_SPI_FUJITSU_TABLE,
} from "./tables/crc16_part5.cp";
import {
    CRC16_T10_DIF_TABLE,
    CRC16_TELEDISK_TABLE,
    CRC16_TMS37157_TABLE,
    CRC16_UMTS_TABLE,
    CRC16_USB_TABLE,
} from "./tables/crc16_part6.cp";
import { CRC16_XMODEM_TABLE } from "./tables/crc16_part7.cp";

import {
    CRC32_AIXM_TABLE,
    CRC32_AUTOSAR_TABLE,
    CRC32_BASE91_D_TABLE,
} from "./tables/crc32_part1.cp";
import {
    CRC32_BZIP2_TABLE,
    CRC32_CD_ROM_EDC_TABLE,
    CRC32_CKSUM_TABLE,
} from "./tables/crc32_part2.cp";
import {
    CRC32_ISCSI_TABLE,
    CRC32_ISO_HDLC_TABLE,
    CRC32_JAMCRC_TABLE,
} from "./tables/crc32_part3.cp";
import {
    CRC32_MEF_TABLE,
    CRC32_MPEG_2_TABLE,
    CRC32_XFER_TABLE,
} from "./tables/crc32_part4.cp";

import { CRC64_ECMA_182_TABLE_LO } from "./tables/crc64_ecma_182_lo.cp";
import { CRC64_ECMA_182_TABLE_HI } from "./tables/crc64_ecma_182_hi.cp";
import { CRC64_GO_ISO_TABLE_LO } from "./tables/crc64_go_iso_lo.cp";
import { CRC64_GO_ISO_TABLE_HI } from "./tables/crc64_go_iso_hi.cp";
import { CRC64_MS_TABLE_LO } from "./tables/crc64_ms_lo.cp";
import { CRC64_MS_TABLE_HI } from "./tables/crc64_ms_hi.cp";
import { CRC64_NVME_TABLE_LO } from "./tables/crc64_nvme_lo.cp";
import { CRC64_NVME_TABLE_HI } from "./tables/crc64_nvme_hi.cp";
import { CRC64_REDIS_TABLE_LO } from "./tables/crc64_redis_lo.cp";
import { CRC64_REDIS_TABLE_HI } from "./tables/crc64_redis_hi.cp";
import { CRC64_WE_TABLE_LO } from "./tables/crc64_we_lo.cp";
import { CRC64_WE_TABLE_HI } from "./tables/crc64_we_hi.cp";
import { CRC64_XZ_TABLE_LO } from "./tables/crc64_xz_lo.cp";
import { CRC64_XZ_TABLE_HI } from "./tables/crc64_xz_hi.cp";

// ============================================================================
// Runtime 16-lane lookup table generators for custom CRC parameters
// ============================================================================

fn crc16Single(poly: u16, reflect: bool, value_in: u16): u16 {
    let value = value_in;
    if (reflect) {
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            value = (value >> 1) ^ ((value & 1) * poly);
        }
    } else {
        value <<= 8;
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            value = (value << 1) ^ (((value >> 15) & 1) * poly);
        }
    }
    return value;
}

fn crc32Single(poly: u32, reflect: bool, value_in: u32): u32 {
    let value = value_in;
    if (reflect) {
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            value = (value >> 1) ^ ((value & 1) * poly);
        }
    } else {
        value <<= 24;
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            value = (value << 1) ^ (((value >> 31) & 1) * poly);
        }
    }
    return value;
}

fn crc64Single(poly: u64, reflect: bool, value_in: u64): u64 {
    let value = value_in;
    if (reflect) {
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            value = (value >> 1) ^ ((value & 1) * poly);
        }
    } else {
        value <<= 56;
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            value = (value << 1) ^ (((value >> 63) & 1) * poly);
        }
    }
    return value;
}

/// Generates a 16-lane lookup table for arbitrary CRC-16 parameters.
pub fn generateTableU16(width: u8, poly_in: u16, reflect: bool): [16][256]u16 {
    const shift: u4 = @intCast(16 - width);
    const poly: u16 = if (reflect) (@bitReverse(poly_in) >> shift) else (poly_in << shift);
    let table: [16][256]u16 = undefined;
    let i: usize = 0;
    while (i < 256) : (i += 1) {
        table[0][i] = crc16Single(poly, reflect, @intCast(i));
    }
    i = 0;
    while (i < 256) : (i += 1) {
        let e: usize = 1;
        while (e < 16) : (e += 1) {
            const one_lower = table[e - 1][i];
            if (reflect) {
                table[e][i] = (one_lower >> 8) ^ table[0][@as(usize, one_lower & 0xFF)];
            } else {
                table[e][i] = (one_lower << 8) ^ table[0][@as(usize, (one_lower >> 8) & 0xFF)];
            }
        }
    }
    return table;
}

/// Generates a 16-lane lookup table for arbitrary CRC-32 parameters.
pub fn generateTableU32(width: u8, poly_in: u32, reflect: bool): [16][256]u32 {
    const shift: u5 = @intCast(32 - width);
    const poly: u32 = if (reflect) (@bitReverse(poly_in) >> shift) else (poly_in << shift);
    let table: [16][256]u32 = undefined;
    let i: usize = 0;
    while (i < 256) : (i += 1) {
        table[0][i] = crc32Single(poly, reflect, @intCast(i));
    }
    i = 0;
    while (i < 256) : (i += 1) {
        let e: usize = 1;
        while (e < 16) : (e += 1) {
            const one_lower = table[e - 1][i];
            if (reflect) {
                table[e][i] = (one_lower >> 8) ^ table[0][@as(usize, one_lower & 0xFF)];
            } else {
                table[e][i] = (one_lower << 8) ^ table[0][@as(usize, (one_lower >> 24) & 0xFF)];
            }
        }
    }
    return table;
}

/// Generates a 16-lane lookup table for arbitrary CRC-64 parameters.
pub fn generateTableU64(width: u8, poly_in: u64, reflect: bool): [16][256]u64 {
    const shift: u6 = @intCast(64 - width);
    const poly: u64 = if (reflect) (@bitReverse(poly_in) >> shift) else (poly_in << shift);
    let table: [16][256]u64 = undefined;
    let i: usize = 0;
    while (i < 256) : (i += 1) {
        table[0][i] = crc64Single(poly, reflect, @intCast(i));
    }
    i = 0;
    while (i < 256) : (i += 1) {
        let e: usize = 1;
        while (e < 16) : (e += 1) {
            const one_lower = table[e - 1][i];
            if (reflect) {
                table[e][i] = (one_lower >> 8) ^ table[0][@as(usize, one_lower & 0xFF)];
            } else {
                table[e][i] = (one_lower << 8) ^ table[0][@as(usize, (one_lower >> 56) & 0xFF)];
            }
        }
    }
    return table;
}

// ============================================================================
// 16-lane slicing-by-16 update kernels
// ============================================================================

/// Processes `bytes` using a 16-lane CRC-16 table.
pub fn nativeUpdateU16(crc_in: u16, table: *const [16][256]u16, reflect: bool, bytes: []const u8): u16 {
    let crc = crc_in;
    const len = bytes.len;
    let i: usize = 0;

    while (i + 16 <= len) : (i += 16) {
        if (reflect) {
            const c0: usize = @as(usize, bytes[i] ^ @as(u8, @truncate(crc)));
            const c1: usize = @as(usize, bytes[i + 1] ^ @as(u8, @truncate(crc >> 8)));
            crc = table[0][bytes[i + 15]] ^
                table[1][bytes[i + 14]] ^
                table[2][bytes[i + 13]] ^
                table[3][bytes[i + 12]] ^
                table[4][bytes[i + 11]] ^
                table[5][bytes[i + 10]] ^
                table[6][bytes[i + 9]] ^
                table[7][bytes[i + 8]] ^
                table[8][bytes[i + 7]] ^
                table[9][bytes[i + 6]] ^
                table[10][bytes[i + 5]] ^
                table[11][bytes[i + 4]] ^
                table[12][bytes[i + 3]] ^
                table[13][bytes[i + 2]] ^
                table[14][c1] ^
                table[15][c0];
        } else {
            const c0: usize = @as(usize, bytes[i] ^ @as(u8, @truncate(crc >> 8)));
            const c1: usize = @as(usize, bytes[i + 1] ^ @as(u8, @truncate(crc)));
            crc = table[0][bytes[i + 15]] ^
                table[1][bytes[i + 14]] ^
                table[2][bytes[i + 13]] ^
                table[3][bytes[i + 12]] ^
                table[4][bytes[i + 11]] ^
                table[5][bytes[i + 10]] ^
                table[6][bytes[i + 9]] ^
                table[7][bytes[i + 8]] ^
                table[8][bytes[i + 7]] ^
                table[9][bytes[i + 6]] ^
                table[10][bytes[i + 5]] ^
                table[11][bytes[i + 4]] ^
                table[12][bytes[i + 3]] ^
                table[13][bytes[i + 2]] ^
                table[14][c1] ^
                table[15][c0];
        }
    }

    if (reflect) {
        while (i < len) : (i += 1) {
            const idx: usize = @as(usize, (crc ^ @as(u16, bytes[i])) & 0xFF);
            crc = table[0][idx] ^ (crc >> 8);
        }
    } else {
        while (i < len) : (i += 1) {
            const idx: usize = @as(usize, ((crc >> 8) ^ @as(u16, bytes[i])) & 0xFF);
            crc = table[0][idx] ^ (crc << 8);
        }
    }
    return crc;
}

/// Processes `bytes` using a 16-lane CRC-32 table.
pub fn nativeUpdateU32(crc_in: u32, table: *const [16][256]u32, reflect: bool, bytes: []const u8): u32 {
    let crc = crc_in;
    const len = bytes.len;
    let i: usize = 0;

    while (i + 16 <= len) : (i += 16) {
        if (reflect) {
            const c0: usize = @as(usize, bytes[i] ^ @as(u8, @truncate(crc)));
            const c1: usize = @as(usize, bytes[i + 1] ^ @as(u8, @truncate(crc >> 8)));
            const c2: usize = @as(usize, bytes[i + 2] ^ @as(u8, @truncate(crc >> 16)));
            const c3: usize = @as(usize, bytes[i + 3] ^ @as(u8, @truncate(crc >> 24)));
            crc = table[0][bytes[i + 15]] ^
                table[1][bytes[i + 14]] ^
                table[2][bytes[i + 13]] ^
                table[3][bytes[i + 12]] ^
                table[4][bytes[i + 11]] ^
                table[5][bytes[i + 10]] ^
                table[6][bytes[i + 9]] ^
                table[7][bytes[i + 8]] ^
                table[8][bytes[i + 7]] ^
                table[9][bytes[i + 6]] ^
                table[10][bytes[i + 5]] ^
                table[11][bytes[i + 4]] ^
                table[12][c3] ^
                table[13][c2] ^
                table[14][c1] ^
                table[15][c0];
        } else {
            const c0: usize = @as(usize, bytes[i] ^ @as(u8, @truncate(crc >> 24)));
            const c1: usize = @as(usize, bytes[i + 1] ^ @as(u8, @truncate(crc >> 16)));
            const c2: usize = @as(usize, bytes[i + 2] ^ @as(u8, @truncate(crc >> 8)));
            const c3: usize = @as(usize, bytes[i + 3] ^ @as(u8, @truncate(crc)));
            crc = table[0][bytes[i + 15]] ^
                table[1][bytes[i + 14]] ^
                table[2][bytes[i + 13]] ^
                table[3][bytes[i + 12]] ^
                table[4][bytes[i + 11]] ^
                table[5][bytes[i + 10]] ^
                table[6][bytes[i + 9]] ^
                table[7][bytes[i + 8]] ^
                table[8][bytes[i + 7]] ^
                table[9][bytes[i + 6]] ^
                table[10][bytes[i + 5]] ^
                table[11][bytes[i + 4]] ^
                table[12][c3] ^
                table[13][c2] ^
                table[14][c1] ^
                table[15][c0];
        }
    }

    if (reflect) {
        while (i < len) : (i += 1) {
            const idx: usize = @as(usize, (crc ^ @as(u32, bytes[i])) & 0xFF);
            crc = table[0][idx] ^ (crc >> 8);
        }
    } else {
        while (i < len) : (i += 1) {
            const idx: usize = @as(usize, ((crc >> 24) ^ @as(u32, bytes[i])) & 0xFF);
            crc = table[0][idx] ^ (crc << 8);
        }
    }
    return crc;
}

/// Processes `bytes` using a split 16-lane CRC-64 table (`lo` = lanes 0..7, `hi` = lanes 8..15).
pub fn nativeUpdateU64Split(
    crc_in: u64,
    lo: *const [8][256]u64,
    hi: *const [8][256]u64,
    reflect: bool,
    bytes: []const u8,
): u64 {
    let crc = crc_in;
    const len = bytes.len;
    let i: usize = 0;

    while (i + 16 <= len) : (i += 16) {
        if (reflect) {
            const c0: usize = @as(usize, bytes[i] ^ @as(u8, @truncate(crc)));
            const c1: usize = @as(usize, bytes[i + 1] ^ @as(u8, @truncate(crc >> 8)));
            const c2: usize = @as(usize, bytes[i + 2] ^ @as(u8, @truncate(crc >> 16)));
            const c3: usize = @as(usize, bytes[i + 3] ^ @as(u8, @truncate(crc >> 24)));
            const c4: usize = @as(usize, bytes[i + 4] ^ @as(u8, @truncate(crc >> 32)));
            const c5: usize = @as(usize, bytes[i + 5] ^ @as(u8, @truncate(crc >> 40)));
            const c6: usize = @as(usize, bytes[i + 6] ^ @as(u8, @truncate(crc >> 48)));
            const c7: usize = @as(usize, bytes[i + 7] ^ @as(u8, @truncate(crc >> 56)));
            crc = lo[0][bytes[i + 15]] ^
                lo[1][bytes[i + 14]] ^
                lo[2][bytes[i + 13]] ^
                lo[3][bytes[i + 12]] ^
                lo[4][bytes[i + 11]] ^
                lo[5][bytes[i + 10]] ^
                lo[6][bytes[i + 9]] ^
                lo[7][bytes[i + 8]] ^
                hi[0][c7] ^
                hi[1][c6] ^
                hi[2][c5] ^
                hi[3][c4] ^
                hi[4][c3] ^
                hi[5][c2] ^
                hi[6][c1] ^
                hi[7][c0];
        } else {
            const c0: usize = @as(usize, bytes[i] ^ @as(u8, @truncate(crc >> 56)));
            const c1: usize = @as(usize, bytes[i + 1] ^ @as(u8, @truncate(crc >> 48)));
            const c2: usize = @as(usize, bytes[i + 2] ^ @as(u8, @truncate(crc >> 40)));
            const c3: usize = @as(usize, bytes[i + 3] ^ @as(u8, @truncate(crc >> 32)));
            const c4: usize = @as(usize, bytes[i + 4] ^ @as(u8, @truncate(crc >> 24)));
            const c5: usize = @as(usize, bytes[i + 5] ^ @as(u8, @truncate(crc >> 16)));
            const c6: usize = @as(usize, bytes[i + 6] ^ @as(u8, @truncate(crc >> 8)));
            const c7: usize = @as(usize, bytes[i + 7] ^ @as(u8, @truncate(crc)));
            crc = lo[0][bytes[i + 15]] ^
                lo[1][bytes[i + 14]] ^
                lo[2][bytes[i + 13]] ^
                lo[3][bytes[i + 12]] ^
                lo[4][bytes[i + 11]] ^
                lo[5][bytes[i + 10]] ^
                lo[6][bytes[i + 9]] ^
                lo[7][bytes[i + 8]] ^
                hi[0][c7] ^
                hi[1][c6] ^
                hi[2][c5] ^
                hi[3][c4] ^
                hi[4][c3] ^
                hi[5][c2] ^
                hi[6][c1] ^
                hi[7][c0];
        }
    }

    if (reflect) {
        while (i < len) : (i += 1) {
            const idx: usize = @as(usize, (crc ^ @as(u64, bytes[i])) & 0xFF);
            crc = lo[0][idx] ^ (crc >> 8);
        }
    } else {
        while (i < len) : (i += 1) {
            const idx: usize = @as(usize, ((crc >> 56) ^ @as(u64, bytes[i])) & 0xFF);
            crc = lo[0][idx] ^ (crc << 8);
        }
    }
    return crc;
}

/// Processes `bytes` using a contiguous 16-lane CRC-64 table.
pub fn nativeUpdateU64(crc_in: u64, table: *const [16][256]u64, reflect: bool, bytes: []const u8): u64 {
    return nativeUpdateU64Split(crc_in, table[0..8], table[8..16], reflect, bytes);
}

// ============================================================================
// Algorithm dispatch across all 50 pre-generated tables + custom parameters
// ============================================================================

fn updateCrc16(state: u16, data: []const u8, params: CrcParams): u16 {
    switch (params.algorithm) {
        .Crc16Arc => return nativeUpdateU16(state, &CRC16_ARC_TABLE, true, data),
        .Crc16Cdma2000 => return nativeUpdateU16(state, &CRC16_CDMA2000_TABLE, false, data),
        .Crc16Cms => return nativeUpdateU16(state, &CRC16_CMS_TABLE, false, data),
        .Crc16Dds110 => return nativeUpdateU16(state, &CRC16_DDS_110_TABLE, false, data),
        .Crc16DectR => return nativeUpdateU16(state, &CRC16_DECT_R_TABLE, false, data),
        .Crc16DectX => return nativeUpdateU16(state, &CRC16_DECT_X_TABLE, false, data),
        .Crc16Dnp => return nativeUpdateU16(state, &CRC16_DNP_TABLE, true, data),
        .Crc16En13757 => return nativeUpdateU16(state, &CRC16_EN_13757_TABLE, false, data),
        .Crc16Genibus => return nativeUpdateU16(state, &CRC16_GENIBUS_TABLE, false, data),
        .Crc16Gsm => return nativeUpdateU16(state, &CRC16_GSM_TABLE, false, data),
        .Crc16Ibm3740 => return nativeUpdateU16(state, &CRC16_IBM_3740_TABLE, false, data),
        .Crc16IbmSdlc => return nativeUpdateU16(state, &CRC16_IBM_SDLC_TABLE, true, data),
        .Crc16IsoIec144433A => return nativeUpdateU16(state, &CRC16_ISO_IEC_14443_3_A_TABLE, true, data),
        .Crc16Kermit => return nativeUpdateU16(state, &CRC16_KERMIT_TABLE, true, data),
        .Crc16Lj1200 => return nativeUpdateU16(state, &CRC16_LJ1200_TABLE, false, data),
        .Crc16M17 => return nativeUpdateU16(state, &CRC16_M17_TABLE, false, data),
        .Crc16MaximDow => return nativeUpdateU16(state, &CRC16_MAXIM_DOW_TABLE, true, data),
        .Crc16Mcrf4xx => return nativeUpdateU16(state, &CRC16_MCRF4XX_TABLE, true, data),
        .Crc16Modbus => return nativeUpdateU16(state, &CRC16_MODBUS_TABLE, true, data),
        .Crc16Nrsc5 => return nativeUpdateU16(state, &CRC16_NRSC_5_TABLE, true, data),
        .Crc16OpensafetyA => return nativeUpdateU16(state, &CRC16_OPENSAFETY_A_TABLE, false, data),
        .Crc16OpensafetyB => return nativeUpdateU16(state, &CRC16_OPENSAFETY_B_TABLE, false, data),
        .Crc16Profibus => return nativeUpdateU16(state, &CRC16_PROFIBUS_TABLE, false, data),
        .Crc16Riello => return nativeUpdateU16(state, &CRC16_RIELLO_TABLE, true, data),
        .Crc16SpiFujitsu => return nativeUpdateU16(state, &CRC16_SPI_FUJITSU_TABLE, false, data),
        .Crc16T10Dif => return nativeUpdateU16(state, &CRC16_T10_DIF_TABLE, false, data),
        .Crc16Teledisk => return nativeUpdateU16(state, &CRC16_TELEDISK_TABLE, false, data),
        .Crc16Tms37157 => return nativeUpdateU16(state, &CRC16_TMS37157_TABLE, true, data),
        .Crc16Umts => return nativeUpdateU16(state, &CRC16_UMTS_TABLE, false, data),
        .Crc16Usb => return nativeUpdateU16(state, &CRC16_USB_TABLE, true, data),
        .Crc16Xmodem => return nativeUpdateU16(state, &CRC16_XMODEM_TABLE, false, data),
        else => {
            const tbl = generateTableU16(params.width, @truncate(params.poly), params.refin);
            return nativeUpdateU16(state, &tbl, params.refin, data);
        },
    }
}

fn updateCrc32(state: u32, data: []const u8, params: CrcParams): u32 {
    switch (params.algorithm) {
        .Crc32Aixm => return nativeUpdateU32(state, &CRC32_AIXM_TABLE, false, data),
        .Crc32Autosar => return nativeUpdateU32(state, &CRC32_AUTOSAR_TABLE, true, data),
        .Crc32Base91D => return nativeUpdateU32(state, &CRC32_BASE91_D_TABLE, true, data),
        .Crc32Bzip2 => return nativeUpdateU32(state, &CRC32_BZIP2_TABLE, false, data),
        .Crc32CdRomEdc => return nativeUpdateU32(state, &CRC32_CD_ROM_EDC_TABLE, true, data),
        .Crc32Cksum => return nativeUpdateU32(state, &CRC32_CKSUM_TABLE, false, data),
        .Crc32Iscsi => return nativeUpdateU32(state, &CRC32_ISCSI_TABLE, true, data),
        .Crc32IsoHdlc => return nativeUpdateU32(state, &CRC32_ISO_HDLC_TABLE, true, data),
        .Crc32Jamcrc => return nativeUpdateU32(state, &CRC32_JAMCRC_TABLE, true, data),
        .Crc32Mef => return nativeUpdateU32(state, &CRC32_MEF_TABLE, true, data),
        .Crc32Mpeg2 => return nativeUpdateU32(state, &CRC32_MPEG_2_TABLE, false, data),
        .Crc32Xfer => return nativeUpdateU32(state, &CRC32_XFER_TABLE, false, data),
        else => {
            const tbl = generateTableU32(params.width, @truncate(params.poly), params.refin);
            return nativeUpdateU32(state, &tbl, params.refin, data);
        },
    }
}

fn updateCrc64(state: u64, data: []const u8, params: CrcParams): u64 {
    switch (params.algorithm) {
        .Crc64Ecma182 => return nativeUpdateU64Split(state, &CRC64_ECMA_182_TABLE_LO, &CRC64_ECMA_182_TABLE_HI, false, data),
        .Crc64GoIso => return nativeUpdateU64Split(state, &CRC64_GO_ISO_TABLE_LO, &CRC64_GO_ISO_TABLE_HI, true, data),
        .Crc64Ms => return nativeUpdateU64Split(state, &CRC64_MS_TABLE_LO, &CRC64_MS_TABLE_HI, true, data),
        .Crc64Nvme => return nativeUpdateU64Split(state, &CRC64_NVME_TABLE_LO, &CRC64_NVME_TABLE_HI, true, data),
        .Crc64Redis => return nativeUpdateU64Split(state, &CRC64_REDIS_TABLE_LO, &CRC64_REDIS_TABLE_HI, true, data),
        .Crc64We => return nativeUpdateU64Split(state, &CRC64_WE_TABLE_LO, &CRC64_WE_TABLE_HI, false, data),
        .Crc64Xz => return nativeUpdateU64Split(state, &CRC64_XZ_TABLE_LO, &CRC64_XZ_TABLE_HI, true, data),
        else => {
            const tbl = generateTableU64(params.width, params.poly, params.refin);
            return nativeUpdateU64(state, &tbl, params.refin, data);
        },
    }
}

/// Updates a running CRC state with `data` using the 16-lane software engine.
pub fn updateState(state: u64, data: []const u8, params: CrcParams): u64 {
    if (data.len == 0) return state;
    if (params.width == 16) {
        return @as(u64, updateCrc16(@truncate(state), data, params));
    }
    if (params.width == 32) {
        return @as(u64, updateCrc32(@truncate(state), data, params));
    }
    return updateCrc64(state, data, params);
}
