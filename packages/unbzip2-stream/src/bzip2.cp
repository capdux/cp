// Core BZip2 block decompressor: Huffman tables, MTF, BWT inverse, RLE-1, CRC-32
// Ported from lib/bzip2.js (based on micro-bunzip by Rob Landley)
const std = @import("std");
import { BitIterator, BitError } from "./bit_iterator.cp";

pub const Bzip2Error = error{
    InvalidMagic,
    InvalidBlockSize,
    InvalidBlockHeader,
    UnsupportedObsoleteVersion,
    InvalidOrigPtr,
    InvalidGroupCount,
    InvalidSelectorCount,
    InvalidSelector,
    InvalidCodeLength,
    InvalidHuffmanCode,
    BufferOverflow,
    CrcMismatch,
    PrematureEndOfStream,
    UnexpectedEof,
    OutOfMemory,
};

const MAX_HUFCODE_BITS: usize = 20;
const MAX_SYMBOLS: usize = 258;
const SYMBOL_RUNA: u32 = 0;
const SYMBOL_RUNB: u32 = 1;
const GROUP_SIZE: usize = 50;

pub const CRC_TABLE: [256]u32 = [
    0x00000000, 0x04c11db7, 0x09823b6e, 0x0d4326d9, 0x130476dc, 0x17c56b6b, 0x1a864db2, 0x1e475005,
    0x2608edb8, 0x22c9f00f, 0x2f8ad6d6, 0x2b4bcb61, 0x350c9b64, 0x31cd86d3, 0x3c8ea00a, 0x384fbdbd,
    0x4c11db70, 0x48d0c6c7, 0x4593e01e, 0x4152fda9, 0x5f15adac, 0x5bd4b01b, 0x569796c2, 0x52568b75,
    0x6a1936c8, 0x6ed82b7f, 0x639b0da6, 0x675a1011, 0x791d4014, 0x7ddc5da3, 0x709f7b7a, 0x745e66cd,
    0x9823b6e0, 0x9ce2ab57, 0x91a18d8e, 0x95609039, 0x8b27c03c, 0x8fe6dd8b, 0x82a5fb52, 0x8664e6e5,
    0xbe2b5b58, 0xbaea46ef, 0xb7a96036, 0xb3687d81, 0xad2f2d84, 0xa9ee3033, 0xa4ad16ea, 0xa06c0b5d,
    0xd4326d90, 0xd0f37027, 0xddb056fe, 0xd9714b49, 0xc7361b4c, 0xc3f706fb, 0xceb42022, 0xca753d95,
    0xf23a8028, 0xf6fb9d9f, 0xfbb8bb46, 0xff79a6f1, 0xe13ef6f4, 0xe5ffeb43, 0xe8bccd9a, 0xec7dd02d,
    0x34867077, 0x30476dc0, 0x3d044b19, 0x39c556ae, 0x278206ab, 0x23431b1c, 0x2e003dc5, 0x2ac12072,
    0x128e9dcf, 0x164f8078, 0x1b0ca6a1, 0x1fcdbb16, 0x018aeb13, 0x054bf6a4, 0x0808d07d, 0x0cc9cdca,
    0x7897ab07, 0x7c56b6b0, 0x71159069, 0x75d48dde, 0x6b93dddb, 0x6f52c06c, 0x6211e6b5, 0x66d0fb02,
    0x5e9f46bf, 0x5a5e5b08, 0x571d7dd1, 0x53dc6066, 0x4d9b3063, 0x495a2dd4, 0x44190b0d, 0x40d816ba,
    0xaca5c697, 0xa864db20, 0xa527fdf9, 0xa1e6e04e, 0xbfa1b04b, 0xbb60adfc, 0xb6238b25, 0xb2e29692,
    0x8aad2b2f, 0x8e6c3698, 0x832f1041, 0x87ee0df6, 0x99a95df3, 0x9d684044, 0x902b669d, 0x94ea7b2a,
    0xe0b41de7, 0xe4750050, 0xe9362689, 0xedf73b3e, 0xf3b06b3b, 0xf771768c, 0xfa325055, 0xfef34de2,
    0xc6bcf05f, 0xc27dede8, 0xcf3ecb31, 0xcbffd686, 0xd5b88683, 0xd1799b34, 0xdc3abded, 0xd8fba05a,
    0x690ce0ee, 0x6dcdfd59, 0x608edb80, 0x644fc637, 0x7a089632, 0x7ec98b85, 0x738aad5c, 0x774bb0eb,
    0x4f040d56, 0x4bc510e1, 0x46863638, 0x42472b8f, 0x5c007b8a, 0x58c1663d, 0x558240e4, 0x51435d53,
    0x251d3b9e, 0x21dc2629, 0x2c9f00f0, 0x285e1d47, 0x36194d42, 0x32d850f5, 0x3f9b762c, 0x3b5a6b9b,
    0x0315d626, 0x07d4cb91, 0x0a97ed48, 0x0e56f0ff, 0x1011a0fa, 0x14d0bd4d, 0x19939b94, 0x1d528623,
    0xf12f560e, 0xf5ee4bb9, 0xf8ad6d60, 0xfc6c70d7, 0xe22b20d2, 0xe6ea3d65, 0xeba91bbc, 0xef68060b,
    0xd727bbb6, 0xd3e6a601, 0xdea580d8, 0xda649d6f, 0xc423cd6a, 0xc0e2d0dd, 0xcda1f604, 0xc960ebb3,
    0xbd3e8d7e, 0xb9ff90c9, 0xb4bcb610, 0xb07daba7, 0xae3afba2, 0xaafbe615, 0xa7b8c0cc, 0xa379dd7b,
    0x9b3660c6, 0x9ff77d71, 0x92b45ba8, 0x9675461f, 0x8832161a, 0x8cf30bad, 0x81b02d74, 0x857130c3,
    0x5d8a9099, 0x594b8d2e, 0x5408abf7, 0x50c9b640, 0x4e8ee645, 0x4a4ffbf2, 0x470cdd2b, 0x43cdc09c,
    0x7b827d21, 0x7f436096, 0x7200464f, 0x76c15bf8, 0x68860bfd, 0x6c47164a, 0x61043093, 0x65c52d24,
    0x119b4be9, 0x155a565e, 0x18197087, 0x1cd86d30, 0x029f3d35, 0x065e2082, 0x0b1d065b, 0x0fdc1bec,
    0x3793a651, 0x3352bbe6, 0x3e119d3f, 0x3ad08088, 0x2497d08d, 0x2056cd3a, 0x2d15ebe3, 0x29d4f654,
    0xc5a92679, 0xc1683bce, 0xcc2b1d17, 0xc8ea00a0, 0xd6ad50a5, 0xd26c4d12, 0xdf2f6bcb, 0xdbee767c,
    0xe3a1cbc1, 0xe760d676, 0xea23f0af, 0xeee2ed18, 0xf0a5bd1d, 0xf464a0aa, 0xf9278673, 0xfde69bc4,
    0x89b8fd09, 0x8d79e0be, 0x803ac667, 0x84fbdbd0, 0x9abc8bd5, 0x9e7d9662, 0x933eb0bb, 0x97ffad0c,
    0xafb010b1, 0xab710d06, 0xa6322bdf, 0xa2f33668, 0xbcb4666d, 0xb8757bda, 0xb5365d03, 0xb1f740b4,
];

struct HuffmanGroup {
    permute: [MAX_SYMBOLS]u32,
    limit: [MAX_HUFCODE_BITS + 1]i32,
    base: [MAX_HUFCODE_BITS + 1]i32,
    min_len: usize,
    max_len: usize,
}

fn readBitsMapped(bits: *BitIterator, n: u6): Bzip2Error!u32 {
    return bits.readBits(n) catch |e| switch (e) {
        BitError.UnexpectedEof => return err.UnexpectedEof,
        BitError.OutOfMemory => return err.OutOfMemory,
    };
}

pub struct Bzip2Decoder {
    byte_count: [256]u32,
    sym_to_byte: [256]u8,
    mtf_symbol: [256]u8,
    selectors: [0x8000]u8,

    pub static fn init(): Bzip2Decoder {
        return Bzip2Decoder{
            byte_count: [0; 256],
            sym_to_byte: [0; 256],
            mtf_symbol: [0; 256],
            selectors: [0; 0x8000],
        };
    }

    /// Reads the 4-byte BZip2 stream header ("BZh1" .. "BZh9") and returns block size (1..9).
    pub fn readHeader(*_, bits: *BitIterator): Bzip2Error!u8 {
        const magic = readBitsMapped(bits, 24)?;
        if (magic != 0x425a68) return err.InvalidMagic;
        const level_byte = readBitsMapped(bits, 8)?;
        if (level_byte < '1' || level_byte > '9') return err.InvalidBlockSize;
        return (level_byte - '0') as u8;
    }

    /// Decompresses a single BZip2 block into `out`, returning updated `stream_crc` or `null` on EOS.
    pub fn decompressBlock(
        *_,
        allocator: std.mem.Allocator,
        bits: *BitIterator,
        out: *std.ArrayList(u8),
        buf: []u32,
        stream_crc: u32,
    ): Bzip2Error!(u32?) {
        let header_magic: u64 = 0;
        for (i of 0..6) {
            * = i;
            header_magic = (header_magic << 8) | (readBitsMapped(bits, 8)? as u64);
        }

        // End-of-stream magic: 0x177245385090 (sqrt(pi))
        if (header_magic == 0x177245385090) {
            const final_crc = readBitsMapped(bits, 32)?;
            if (final_crc != stream_crc) return err.CrcMismatch;
            bits.alignByte();
            return null;
        }

        // Block header magic: 0x314159265359 (pi)
        if (header_magic != 0x314159265359) return err.InvalidBlockHeader;

        const crc_block = readBitsMapped(bits, 32)?;
        if (readBitsMapped(bits, 1)? != 0) return err.UnsupportedObsoleteVersion;

        const orig_ptr = readBitsMapped(bits, 24)? as usize;
        if (orig_ptr > buf.len) return err.InvalidOrigPtr;

        // Read symbol bitmap
        const t_map = readBitsMapped(bits, 16)?;
        let sym_total: usize = 0;
        for (i of 0..16) {
            const bit_i: u5 = (15 - i) as u5;
            if ((t_map & ((1 as u32) << bit_i)) != 0) {
                const k_map = readBitsMapped(bits, 16)?;
                for (j of 0..16) {
                    const bit_j: u5 = (15 - j) as u5;
                    if ((k_map & ((1 as u32) << bit_j)) != 0) {
                        _.sym_to_byte[sym_total] = ((16 * i) + j) as u8;
                        sym_total += 1;
                    }
                }
            }
        }

        const group_count = readBitsMapped(bits, 3)? as usize;
        if (group_count < 2 || group_count > 6) return err.InvalidGroupCount;
        const n_selectors = readBitsMapped(bits, 15)? as usize;
        if (n_selectors == 0 || n_selectors > 0x8000) return err.InvalidSelectorCount;

        for (i of 0..group_count) {
            _.mtf_symbol[i] = i as u8;
        }
        for (i of 0..n_selectors) {
            let j: usize = 0;
            while (readBitsMapped(bits, 1)? != 0) {
                j += 1;
                if (j >= group_count) return err.InvalidSelector;
            }
            const uc = _.mtf_symbol[j];
            let k = j;
            while (k > 0) {
                _.mtf_symbol[k] = _.mtf_symbol[k - 1];
                k -= 1;
            }
            _.mtf_symbol[0] = uc;
            _.selectors[i] = uc;
        }

        const sym_count = sym_total + 2;
        let groups: [6]HuffmanGroup = undefined;
        let lengths: [MAX_SYMBOLS]usize = [0; MAX_SYMBOLS];
        let temp: [MAX_HUFCODE_BITS + 1]i32 = [0; MAX_HUFCODE_BITS + 1];

        for (g of 0..group_count) {
            let cur_len: i32 = readBitsMapped(bits, 5)? as i32;
            for (i of 0..sym_count) {
                while (true) {
                    if (cur_len < 1 || cur_len > (MAX_HUFCODE_BITS as i32)) {
                        return err.InvalidCodeLength;
                    }
                    if (readBitsMapped(bits, 1)? == 0) break;
                    if (readBitsMapped(bits, 1)? == 0) {
                        cur_len += 1;
                    } else {
                        cur_len -= 1;
                    }
                }
                lengths[i] = cur_len as usize;
            }

            let min_len = lengths[0];
            let max_len = lengths[0];
            for (i of 1..sym_count) {
                if (lengths[i] > max_len) max_len = lengths[i];
                if (lengths[i] < min_len) min_len = lengths[i];
            }

            groups[g].min_len = min_len;
            groups[g].max_len = max_len;
            let pp: usize = 0;
            for (len_v of min_len..(max_len + 1)) {
                for (s of 0..sym_count) {
                    if (lengths[s] == len_v) {
                        groups[g].permute[pp] = s as u32;
                        pp += 1;
                    }
                }
            }
            for (i of min_len..(max_len + 1)) {
                temp[i] = 0;
                groups[g].limit[i] = 0;
                groups[g].base[i] = 0;
            }
            for (i of 0..sym_count) {
                temp[lengths[i]] += 1;
            }
            let pp_i: i32 = 0;
            let t_sum: i32 = 0;
            for (i of min_len..max_len) {
                pp_i += temp[i];
                groups[g].limit[i] = pp_i - 1;
                pp_i <<= 1;
                t_sum += temp[i];
                groups[g].base[i + 1] = pp_i - t_sum;
            }
            groups[g].limit[max_len] = pp_i + temp[max_len] - 1;
            groups[g].base[min_len] = 0;
        }

        // Decode Huffman symbols + RLE-2 (RUNA/RUNB) + MTF inverse
        for (i of 0..256) {
            _.mtf_symbol[i] = i as u8;
            _.byte_count[i] = 0;
        }
        let run_pos: usize = 0;
        let run_total: usize = 0;
        let count: usize = 0;
        let group_rem: usize = 0;
        let selector_idx: usize = 0;
        let active_group: usize = 0;

        while (true) {
            if (group_rem == 0) {
                group_rem = GROUP_SIZE - 1;
                if (selector_idx >= n_selectors) return err.InvalidSelector;
                active_group = _.selectors[selector_idx] as usize;
                selector_idx += 1;
            } else {
                group_rem -= 1;
            }

            const grp = &groups[active_group];
            let bit_len = grp.min_len;
            let code: i32 = readBitsMapped(bits, bit_len as u6)? as i32;
            while (true) {
                if (bit_len > grp.max_len) return err.InvalidHuffmanCode;
                if (code <= grp.limit[bit_len]) break;
                bit_len += 1;
                code = (code << 1) | (readBitsMapped(bits, 1)? as i32);
            }
            const perm_idx = code - grp.base[bit_len];
            if (perm_idx < 0 || (perm_idx as usize) >= MAX_SYMBOLS) return err.InvalidHuffmanCode;
            const next_sym = grp.permute[perm_idx as usize];

            if (next_sym == SYMBOL_RUNA || next_sym == SYMBOL_RUNB) {
                if (run_pos == 0) {
                    run_pos = 1;
                    run_total = 0;
                }
                if (next_sym == SYMBOL_RUNA) {
                    run_total += run_pos;
                } else {
                    run_total += 2 * run_pos;
                }
                run_pos <<= 1;
                continue;
            }
            if (run_pos != 0) {
                run_pos = 0;
                if (count + run_total > buf.len) return err.BufferOverflow;
                const uc = _.sym_to_byte[_.mtf_symbol[0] as usize];
                _.byte_count[uc as usize] += run_total as u32;
                let rem_r = run_total;
                while (rem_r > 0) {
                    buf[count] = uc as u32;
                    count += 1;
                    rem_r -= 1;
                }
            }
            if ((next_sym as usize) > sym_total) break;
            if (count >= buf.len) return err.BufferOverflow;

            const mtf_idx = (next_sym as usize) - 1;
            const mtf_val = _.mtf_symbol[mtf_idx];
            let k = mtf_idx;
            while (k > 0) {
                _.mtf_symbol[k] = _.mtf_symbol[k - 1];
                k -= 1;
            }
            _.mtf_symbol[0] = mtf_val;
            const uc = _.sym_to_byte[mtf_val as usize];
            _.byte_count[uc as usize] += 1;
            buf[count] = uc as u32;
            count += 1;
        }

        if (orig_ptr >= count && count > 0) return err.InvalidOrigPtr;

        // Burrows-Wheeler Transform (BWT) inverse
        let accum: u32 = 0;
        for (i of 0..256) {
            const next_acc = accum + _.byte_count[i];
            _.byte_count[i] = accum;
            accum = next_acc;
        }
        for (i of 0..count) {
            const uc = (buf[i] & 0xFF) as usize;
            const dst = _.byte_count[uc] as usize;
            buf[dst] |= (i as u32) << 8;
            _.byte_count[uc] += 1;
        }

        // RLE-1 decoding + CRC-32 verification
        let crc: u32 = 0xFFFFFFFF;
        let pos: usize = 0;
        let current: i32 = 0;
        let run: i32 = 0;
        if (count > 0) {
            const entry = buf[orig_ptr];
            current = (entry & 0xFF) as i32;
            pos = (entry >> 8) as usize;
            run = -1;
        }

        let rem = count;
        while (rem > 0) {
            rem -= 1;
            const previous = current;
            const entry = buf[pos];
            current = (entry & 0xFF) as i32;
            pos = (entry >> 8) as usize;

            let copies: usize = 1;
            let outbyte: u8 = 0;
            if (run == 3) {
                copies = current as usize;
                outbyte = previous as u8;
                current = -1;
            } else {
                copies = 1;
                outbyte = current as u8;
            }
            run += 1;

            let c_rem = copies;
            while (c_rem > 0) {
                crc = (crc << 8) ^ CRC_TABLE[(((crc >> 24) ^ (outbyte as u32)) & 0xFF) as usize];
                out.append(allocator, outbyte) catch return err.OutOfMemory;
                c_rem -= 1;
            }
            if (current != previous) {
                run = 0;
            }
        }

        crc ^= 0xFFFFFFFF;
        if (crc != crc_block) return err.CrcMismatch;
        const rotated = std.math.rotl(u32, stream_crc, 1);
        return crc ^ rotated;
    }
}
