// goblin/src/elf/gnu_hash.cp — GNU hash table (`SHT_GNU_HASH` / `DT_GNU_HASH`) symbol lookup

import { GoblinError } from "../error.cp";
import { Ctx, preadU32, preadU64, checkedAdd, checkedMul, bytesEqual } from "../container.cp";
import { Sym, Symtab } from "./sym.cp";
import { Strtab } from "../strtab.cp";

/// GNU hash function (djb2 variant): `h = h * 33 + c`.
pub fn gnuHash(symbol: []const u8): u32 {
    let h: u32 = 5381;
    let i: usize = 0;
    while (i < symbol.len) {
        h = (h *% 33) +% @as(u32, symbol[i]);
        i += 1;
    }
    return h;
}

/// Parsed GNU Hash table header and slices.
pub struct GnuHashTable {
    pub nbuckets: u32;
    pub symindex: u32;
    pub bloom_size: u32;
    pub bloom_shift: u32;
    pub bytes: []const u8;
    pub bloom_offset: usize;
    pub buckets_offset: usize;
    pub chains_offset: usize;
    pub ctx: Ctx;

    pub static fn parse(bytes: []const u8, offset: usize, ctx: Ctx): !GnuHashTable {
        if (offset + 16 > bytes.len) return GoblinError.BufferTooShort;
        const nbuckets = try preadU32(bytes, offset, ctx.le);
        const symindex = try preadU32(bytes, offset + 4, ctx.le);
        const bloom_size = try preadU32(bytes, offset + 8, ctx.le);
        const bloom_shift = try preadU32(bytes, offset + 12, ctx.le);

        if (bloom_size == 0) return GoblinError.Malformed;
        const word_size: usize = if (ctx.isBig()) 8 else 4;
        const bloom_bytes = try checkedMul(@as(usize, bloom_size), word_size);
        const bloom_offset = offset + 16;
        const buckets_offset = try checkedAdd(bloom_offset, bloom_bytes);
        const buckets_bytes = try checkedMul(@as(usize, nbuckets), 4);
        const chains_offset = try checkedAdd(buckets_offset, buckets_bytes);
        if (chains_offset > bytes.len) return GoblinError.BufferTooShort;

        return GnuHashTable{
            nbuckets: nbuckets,
            symindex: symindex,
            bloom_size: bloom_size,
            bloom_shift: bloom_shift,
            bytes: bytes,
            bloom_offset: bloom_offset,
            buckets_offset: buckets_offset,
            chains_offset: chains_offset,
            ctx: ctx,
        };
    }

    /// Checks whether `hash_val` might be present according to the bloom filter.
    pub fn checkBloom(hash_val: u32): bool {
        if (_.bloom_size == 0) return false;
        const bits: u32 = if (_.ctx.isBig()) 64 else 32;
        const word_idx: usize = @as(usize, (hash_val / bits) % _.bloom_size);
        const bit1: u6 = @intCast(hash_val % bits);
        const bit2: u6 = @intCast((hash_val >> @intCast(_.bloom_shift & 31)) % bits);

        if (_.ctx.isBig()) {
            const off = _.bloom_offset + word_idx * 8;
            const word = preadU64(_.bytes, off, _.ctx.le) catch return false;
            const mask = (@as(u64, 1) << bit1) | (@as(u64, 1) << bit2);
            return (word & mask) == mask;
        }
        const off = _.bloom_offset + word_idx * 4;
        const word = preadU32(_.bytes, off, _.ctx.le) catch return false;
        const mask = (@as(u32, 1) << @intCast(bit1 & 31)) | (@as(u32, 1) << @intCast(bit2 & 31));
        return (word & mask) == mask;
    }

    /// Looks up a symbol by name in the dynamic symbol table using the GNU hash table.
    pub fn find(symbol: []const u8, dynsyms: Symtab, dynstrtab: Strtab): Sym? {
        if (_.nbuckets == 0) return null;
        const h = gnuHash(symbol);
        if (!_.checkBloom(h)) return null;

        const bucket_idx: usize = @as(usize, h % _.nbuckets);
        const bucket_off = _.buckets_offset + bucket_idx * 4;
        let sym_idx: u32 = preadU32(_.bytes, bucket_off, _.ctx.le) catch return null;
        if (sym_idx < _.symindex) return null;

        while (true) {
            const chain_idx: usize = @as(usize, sym_idx - _.symindex);
            const chain_off = _.chains_offset + chain_idx * 4;
            const chain_hash = preadU32(_.bytes, chain_off, _.ctx.le) catch return null;
            if ((chain_hash | 1) == (h | 1)) {
                if (sym := dynsyms.get(@as(usize, sym_idx))) {
                    if (name := dynstrtab.getAt(sym.st_name)) {
                        if (bytesEqual(name, symbol)) {
                            return sym;
                        }
                    }
                }
            }
            if ((chain_hash & 1) != 0) break;
            sym_idx += 1;
        }
        return null;
    }
}
