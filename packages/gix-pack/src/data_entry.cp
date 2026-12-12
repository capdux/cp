// Pack file header, pack entry header/LEB64 codec, Git delta codec, and streaming zlib prefix inflate (crates.io/gix-pack@0.78.0)
const std = @import("std");
import { adler32, compressZlib, decompressZlib, crc32 } from "cap:deflate";
import { Kind as HashKind, ObjectId } from "gix-hash";
import { ObjectKind } from "gix-object";
import {
    Offset,
    PackVersion,
    PackList,
    PackError,
    PackErrorKind,
    readBeU32,
    writeBeU32,
    dupBytes,
    freeBytes,
} from "./types.cp";

/// Size of a pack file header in bytes (`"PACK"` + 4-byte version + 4-byte num_objects).
pub const PACK_HEADER_SIZE: usize = 12;

/// Pack entry internal type IDs (3-bit type field in first byte of entry header).
pub const TYPE_COMMIT: u8 = 1;
pub const TYPE_TREE: u8 = 2;
pub const TYPE_BLOB: u8 = 3;
pub const TYPE_TAG: u8 = 4;
pub const TYPE_OFS_DELTA: u8 = 6;
pub const TYPE_REF_DELTA: u8 = 7;

/// Maximum number of bytes used to encode a 64-bit OFS_DELTA distance in Git's variable-length encoding.
pub const MAX_LEB64_BYTES: usize = 10;

/// Result of decoding a 12-byte pack file header (`data::header::decode`).
pub struct DecodedPackHeader {
    pub ok: bool,
    pub version: PackVersion,
    pub num_objects: u32,
    pub err: PackError,

    pub static fn success(version: PackVersion, num_objects: u32): DecodedPackHeader {
        return DecodedPackHeader{
            ok: true,
            version: version,
            num_objects: num_objects,
            err: PackError.ok(),
        };
    }

    pub static fn failure(err: PackError): DecodedPackHeader {
        return DecodedPackHeader{
            ok: false,
            version: PackVersion.V2,
            num_objects: 0,
            err: err,
        };
    }
}

/// Parse the first 12 bytes of a pack file, returning the pack version and object count.
pub fn decodePackHeader(data: []const u8): DecodedPackHeader {
    if (data.len < PACK_HEADER_SIZE) {
        return DecodedPackHeader.failure(
            PackError.fail(PackErrorKind.CorruptHeader, "Pack data is shorter than 12-byte header"),
        );
    }
    if (data[0] != 'P' || data[1] != 'A' || data[2] != 'C' || data[3] != 'K') {
        return DecodedPackHeader.failure(
            PackError.fail(PackErrorKind.CorruptHeader, "Pack data signature is not 'PACK'"),
        );
    }
    const ver_raw = readBeU32(data, 4);
    const ver = PackVersion.fromU32(ver_raw) ?? return DecodedPackHeader.failure(
        PackError.mismatch(PackErrorKind.UnsupportedVersion, "Unsupported pack version", 2, @as(u64, ver_raw)),
    );
    const num_objects = readBeU32(data, 8);
    return DecodedPackHeader.success(ver, num_objects);
}

/// Encode a 12-byte pack file header for `version` and `num_objects`.
pub fn encodePackHeader(version: PackVersion, num_objects: u32): [12]u8 {
    let buf: [12]u8 = @splat(0);
    buf[0] = 'P';
    buf[1] = 'A';
    buf[2] = 'C';
    buf[3] = 'K';
    writeBeU32(buf[0..12], 4, version.asU32());
    writeBeU32(buf[0..12], 8, num_objects);
    return buf;
}

/// Encode a 64-bit OFS_DELTA negative distance into `buf` using Git's big-endian offset encoding.
/// Returns the slice of `buf` containing the encoded bytes.
pub fn leb64Encode(n_in: u64, buf: *[10]u8): []const u8 {
    let n = n_in;
    let bytes_written: usize = 1;
    buf[9] = @as(u8, @truncate(n & 0x7f));
    let idx: usize = 9;
    while (idx > 0) {
        n >>= 7;
        if (n == 0) break;
        n -= 1;
        idx -= 1;
        buf[idx] = 0x80 | @as(u8, @truncate(n & 0x7f));
        bytes_written += 1;
    }
    return buf[10 - bytes_written..10];
}

/// Result of decoding a Git OFS_DELTA distance varint.
pub struct Leb64DecodeResult {
    pub ok: bool,
    pub value: u64,
    pub consumed: usize,
    pub err: PackError,
}

/// Decode a Git OFS_DELTA distance varint starting at `data[0]`.
pub fn leb64Decode(data: []const u8): Leb64DecodeResult {
    if (data.len == 0) {
        return Leb64DecodeResult{
            ok: false,
            value: 0,
            consumed: 0,
            err: PackError.fail(PackErrorKind.CorruptEntry, "OFS_DELTA distance varint is empty"),
        };
    }
    let i: usize = 0;
    let c = data[0];
    let val: u64 = @as(u64, c & 0x7f);
    i += 1;
    while ((c & 0x80) != 0) {
        if (i >= data.len) {
            return Leb64DecodeResult{
                ok: false,
                value: 0,
                consumed: i,
                err: PackError.fail(PackErrorKind.CorruptEntry, "OFS_DELTA distance varint is truncated"),
            };
        }
        if (val >= (std.math.maxInt(u64) >> 7)) {
            return Leb64DecodeResult{
                ok: false,
                value: 0,
                consumed: i,
                err: PackError.fail(PackErrorKind.CorruptEntry, "OFS_DELTA distance varint overflows u64"),
            };
        }
        val += 1;
        c = data[i];
        val = (val << 7) | @as(u64, c & 0x7f);
        i += 1;
    }
    return Leb64DecodeResult{
        ok: true,
        value: val,
        consumed: i,
        err: PackError.ok(),
    };
}

/// Discriminant for `EntryHeader`.
pub enum EntryHeaderKind {
    Commit,
    Tree,
    Blob,
    Tag,
    RefDelta,
    OfsDelta,
}

/// The header portion of a pack data entry, identifying the kind of stored object (`gix_pack::data::entry::Header`).
pub struct EntryHeader {
    pub kind: EntryHeaderKind,
    /// For `RefDelta`: the base object's hash digest.
    pub base_id: ObjectId,
    /// For `OfsDelta`: the backward distance from this entry's pack offset to its base entry's pack offset.
    pub base_distance: u64,

    pub static fn commit(): EntryHeader {
        return EntryHeader{ kind: EntryHeaderKind.Commit, base_id: ObjectId.nullSha1(), base_distance: 0 };
    }

    pub static fn tree(): EntryHeader {
        return EntryHeader{ kind: EntryHeaderKind.Tree, base_id: ObjectId.nullSha1(), base_distance: 0 };
    }

    pub static fn blob(): EntryHeader {
        return EntryHeader{ kind: EntryHeaderKind.Blob, base_id: ObjectId.nullSha1(), base_distance: 0 };
    }

    pub static fn tag(): EntryHeader {
        return EntryHeader{ kind: EntryHeaderKind.Tag, base_id: ObjectId.nullSha1(), base_distance: 0 };
    }

    pub static fn fromObjectKind(obj_kind: ObjectKind): EntryHeader {
        if (obj_kind == ObjectKind.Commit) return EntryHeader.commit();
        if (obj_kind == ObjectKind.Tree) return EntryHeader.tree();
        if (obj_kind == ObjectKind.Tag) return EntryHeader.tag();
        return EntryHeader.blob();
    }

    pub static fn refDelta(base_id: ObjectId): EntryHeader {
        return EntryHeader{ kind: EntryHeaderKind.RefDelta, base_id: base_id, base_distance: 0 };
    }

    pub static fn ofsDelta(base_distance: u64): EntryHeader {
        return EntryHeader{ kind: EntryHeaderKind.OfsDelta, base_id: ObjectId.nullSha1(), base_distance: base_distance };
    }

    /// Subtract `distance` from `pack_offset` safely, returning only offsets beyond the 12-byte pack header.
    pub static fn verifiedBasePackOffset(pack_offset: Offset, distance: u64): Offset? {
        if (distance == 0) return null;
        const po: u64 = @as(u64, pack_offset);
        if (po < distance) return null;
        const base: u64 = po - distance;
        if (base < @as(u64, PACK_HEADER_SIZE)) return null;
        return @as(Offset, base);
    }

    /// Convert the header's object kind into `ObjectKind` if this is a non-delta base object.
    pub fn asKind(): ObjectKind? {
        if (_.kind == EntryHeaderKind.Commit) return ObjectKind.Commit;
        if (_.kind == EntryHeaderKind.Tree) return ObjectKind.Tree;
        if (_.kind == EntryHeaderKind.Blob) return ObjectKind.Blob;
        if (_.kind == EntryHeaderKind.Tag) return ObjectKind.Tag;
        return null;
    }

    /// Convert this header's kind into the pack's 3-bit internal type ID.
    pub fn asTypeId(): u8 {
        if (_.kind == EntryHeaderKind.Commit) return TYPE_COMMIT;
        if (_.kind == EntryHeaderKind.Tree) return TYPE_TREE;
        if (_.kind == EntryHeaderKind.Blob) return TYPE_BLOB;
        if (_.kind == EntryHeaderKind.Tag) return TYPE_TAG;
        if (_.kind == EntryHeaderKind.OfsDelta) return TYPE_OFS_DELTA;
        return TYPE_REF_DELTA;
    }

    /// Returns `true` if this is a delta entry (`OfsDelta` or `RefDelta`).
    pub fn isDelta(): bool {
        return _.kind == EntryHeaderKind.OfsDelta || _.kind == EntryHeaderKind.RefDelta;
    }

    /// Returns `true` if this is a full base object (not a delta).
    pub fn isBase(): bool {
        return !_.isDelta();
    }

    /// Encode this entry header and `decompressed_size` into `out`, returning the number of bytes written.
    pub fn writeTo(decompressed_size: u64, out: *PackList<u8>): usize {
        let size = decompressed_size;
        let written: usize = 1;
        let c: u8 = (_.asTypeId() << 4) | @as(u8, @truncate(size & 0x0f));
        size >>= 4;
        while (size != 0) {
            out.push(c | 0x80);
            written += 1;
            c = @as(u8, @truncate(size & 0x7f));
            size >>= 7;
        }
        out.push(c);

        if (_.kind == EntryHeaderKind.RefDelta) {
            const slice = _.base_id.asSlice();
            out.pushSlice(slice);
            written += slice.len;
        } else if (_.kind == EntryHeaderKind.OfsDelta) {
            let leb_buf: [10]u8 = @splat(0);
            const encoded = leb64Encode(_.base_distance, &leb_buf);
            out.pushSlice(encoded);
            written += encoded.len;
        }
        return written;
    }

    /// Compute the canonical encoded header size in bytes without allocating.
    pub fn canonicalSize(decompressed_size: u64): usize {
        let size = decompressed_size;
        let written: usize = 1;
        size >>= 4;
        while (size != 0) {
            written += 1;
            size >>= 7;
        }
        if (_.kind == EntryHeaderKind.RefDelta) {
            written += _.base_id.kind().lenInBytes();
        } else if (_.kind == EntryHeaderKind.OfsDelta) {
            let leb_buf: [10]u8 = @splat(0);
            const encoded = leb64Encode(_.base_distance, &leb_buf);
            written += encoded.len;
        }
        return written;
    }

    pub fn eql(other: EntryHeader): bool {
        if (_.kind != other.kind) return false;
        if (_.kind == EntryHeaderKind.RefDelta) return _.base_id.eql(other.base_id);
        if (_.kind == EntryHeaderKind.OfsDelta) return _.base_distance == other.base_distance;
        return true;
    }
}

/// An entry representing a full or delta object within a pack data file (`gix_pack::data::Entry`).
pub struct PackEntry {
    /// The entry's header.
    pub header: EntryHeader,
    /// The decompressed size of the entry in bytes.
    pub decompressed_size: u64,
    /// Absolute offset to compressed object data in the pack, immediately after the entry header.
    pub data_offset: Offset,
    /// Actual byte length consumed by the encoded header in the pack (0 = unknown, fall back to canonical).
    pub encoded_header_size: u16,

    /// Return the header size in bytes, preserving non-canonical overlong size encodings when known.
    pub fn headerSize(): usize {
        if (_.encoded_header_size != 0) {
            return @as(usize, _.encoded_header_size);
        }
        return _.header.canonicalSize(_.decompressed_size);
    }

    /// Return the byte offset in the pack where this entry's header begins.
    pub fn packOffset(): Offset {
        const hs = @as(Offset, _.headerSize());
        if (_.data_offset < hs) return 0;
        return _.data_offset - hs;
    }

    /// For `OfsDelta` entries, return the verified base entry's pack offset, or `null` if invalid/not OFS_DELTA.
    pub fn basePackOffset(): Offset? {
        if (_.header.kind != EntryHeaderKind.OfsDelta) return null;
        return EntryHeader.verifiedBasePackOffset(_.packOffset(), _.header.base_distance);
    }
}

/// Result of decoding a `PackEntry` header from raw pack bytes.
pub struct DecodePackEntryResult {
    pub ok: bool,
    pub entry: PackEntry,
    pub err: PackError,

    pub static fn success(entry: PackEntry): DecodePackEntryResult {
        return DecodePackEntryResult{ ok: true, entry: entry, err: PackError.ok() };
    }

    pub static fn failure(err: PackError): DecodePackEntryResult {
        return DecodePackEntryResult{
            ok: false,
            entry: PackEntry{
                header: EntryHeader.blob(),
                decompressed_size: 0,
                data_offset: 0,
                encoded_header_size: 0,
            },
            err: err,
        };
    }
}

/// Decode a `PackEntry` header from `slice` (which starts at `pack_offset` in the pack file).
/// Preserves non-canonical overlong size encodings in `encoded_header_size`.
pub fn decodePackEntryFromBytes(
    slice: []const u8,
    pack_offset: Offset,
    hash_kind: HashKind,
): DecodePackEntryResult {
    if (slice.len == 0) {
        return DecodePackEntryResult.failure(
            PackError.atOffset(PackErrorKind.CorruptEntry, "Pack entry header is empty", pack_offset),
        );
    }

    let i: usize = 0;
    let c = slice[0];
    i += 1;
    const type_id: u8 = (c >> 4) & 0x07;
    let size: u64 = @as(u64, c & 0x0f);
    let shift: u6 = 4;

    while ((c & 0x80) != 0) {
        if (i >= slice.len) {
            return DecodePackEntryResult.failure(
                PackError.atOffset(PackErrorKind.CorruptEntry, "Pack entry size varint is truncated", pack_offset),
            );
        }
        c = slice[i];
        i += 1;
        const low: u64 = @as(u64, c & 0x7f);
        if (shift >= 64) {
            if (low != 0) {
                return DecodePackEntryResult.failure(
                    PackError.atOffset(PackErrorKind.CorruptEntry, "Pack entry size varint overflows u64", pack_offset),
                );
            }
        } else {
            if (shift > 57) {
                const max_bits: u6 = @as(u6, @intCast(64 - @as(usize, shift)));
                if ((low >> max_bits) != 0) {
                    return DecodePackEntryResult.failure(
                        PackError.atOffset(PackErrorKind.CorruptEntry, "Pack entry size varint overflows u64", pack_offset),
                    );
                }
            }
            size |= low << shift;
            if (shift + 7 < 64) {
                shift += 7;
            } else {
                shift = 63;
            }
        }
        if (i > 64) {
            return DecodePackEntryResult.failure(
                PackError.atOffset(PackErrorKind.CorruptEntry, "Pack entry size varint is excessively long", pack_offset),
            );
        }
    }

    let hdr = EntryHeader.blob();
    if (type_id == TYPE_COMMIT) {
        hdr = EntryHeader.commit();
    } else if (type_id == TYPE_TREE) {
        hdr = EntryHeader.tree();
    } else if (type_id == TYPE_BLOB) {
        hdr = EntryHeader.blob();
    } else if (type_id == TYPE_TAG) {
        hdr = EntryHeader.tag();
    } else if (type_id == TYPE_OFS_DELTA) {
        const leb = leb64Decode(slice[i..slice.len]);
        if (!leb.ok) {
            return DecodePackEntryResult.failure(
                PackError.atOffset(leb.err.kind, leb.err.message, pack_offset),
            );
        }
        i += leb.consumed;
        hdr = EntryHeader.ofsDelta(leb.value);
    } else if (type_id == TYPE_REF_DELTA) {
        const hash_len = hash_kind.lenInBytes();
        if (i + hash_len > slice.len) {
            return DecodePackEntryResult.failure(
                PackError.atOffset(PackErrorKind.CorruptEntry, "REF_DELTA base OID is truncated", pack_offset),
            );
        }
        const oid = ObjectId.tryFromBytes(slice[i..i + hash_len]) ?? return DecodePackEntryResult.failure(
            PackError.atOffset(PackErrorKind.CorruptEntry, "Invalid REF_DELTA base OID", pack_offset),
        );
        i += hash_len;
        hdr = EntryHeader.refDelta(oid);
    } else {
        return DecodePackEntryResult.failure(
            PackError.atOffset(PackErrorKind.CorruptEntry, "Invalid pack entry type ID (0 or 5)", pack_offset),
        );
    }

    if (i > std.math.maxInt(u16)) {
        return DecodePackEntryResult.failure(
            PackError.atOffset(PackErrorKind.CorruptEntry, "Pack entry header exceeds u16 length", pack_offset),
        );
    }

    return DecodePackEntryResult.success(PackEntry{
        header: hdr,
        decompressed_size: size,
        data_offset: pack_offset + @as(Offset, i),
        encoded_header_size: @as(u16, @intCast(i)),
    });
}

// =============================================================================
// Git Delta Codec (`gix_pack::data::delta`)
// =============================================================================

/// Result of decoding a delta header varint size (base size or result size).
pub struct DeltaHeaderSizeResult {
    pub ok: bool,
    pub size: u64,
    pub consumed: usize,
    pub err: PackError,
}

/// Decode a Git delta header size varint (little-endian 7-bit groups).
pub fn decodeDeltaHeaderSize(d: []const u8): DeltaHeaderSizeResult {
    let shift: usize = 0;
    let size: u64 = 0;
    let i: usize = 0;
    while (i < d.len) {
        if (shift >= 64) {
            return DeltaHeaderSizeResult{
                ok: false,
                size: 0,
                consumed: i,
                err: PackError.fail(PackErrorKind.CorruptDelta, "Corrupt delta data: header size uses more bits than fit into u64"),
            };
        }
        const cmd = d[i];
        i += 1;
        size |= @as(u64, cmd & 0x7f) << @as(u6, @intCast(shift));
        shift += 7;
        if ((cmd & 0x80) == 0) {
            return DeltaHeaderSizeResult{
                ok: true,
                size: size,
                consumed: i,
                err: PackError.ok(),
            };
        }
    }
    return DeltaHeaderSizeResult{
        ok: false,
        size: 0,
        consumed: i,
        err: PackError.fail(PackErrorKind.CorruptDelta, "Corrupt delta data: header size is truncated"),
    };
}

/// Encode a Git delta header size varint (base size or result size) into `out`.
pub fn encodeDeltaHeaderSize(size_in: u64, out: *PackList<u8>) {
    let size = size_in;
    while (true) {
        let byte: u8 = @as(u8, @truncate(size & 0x7f));
        size >>= 7;
        if (size != 0) {
            byte |= 0x80;
            out.push(byte);
        } else {
            out.push(byte);
            break;
        }
    }
}

/// Parsed pair of delta header sizes (base size, target size, and total header byte length).
pub struct DecodedDeltaHeader {
    pub ok: bool,
    pub base_size: u64,
    pub target_size: u64,
    pub header_len: usize,
    pub err: PackError,
}

/// Decode both base_size and target_size from the beginning of a decompressed delta buffer.
pub fn decodeDeltaHeader(delta: []const u8): DecodedDeltaHeader {
    const base_res = decodeDeltaHeaderSize(delta);
    if (!base_res.ok) {
        return DecodedDeltaHeader{
            ok: false,
            base_size: 0,
            target_size: 0,
            header_len: 0,
            err: base_res.err,
        };
    }
    const target_res = decodeDeltaHeaderSize(delta[base_res.consumed..delta.len]);
    if (!target_res.ok) {
        return DecodedDeltaHeader{
            ok: false,
            base_size: base_res.size,
            target_size: 0,
            header_len: base_res.consumed,
            err: target_res.err,
        };
    }
    return DecodedDeltaHeader{
        ok: true,
        base_size: base_res.size,
        target_size: target_res.size,
        header_len: base_res.consumed + target_res.consumed,
        err: PackError.ok(),
    };
}

/// Kind of a single Git delta instruction.
pub enum DeltaInstructionKind {
    Copy,
    Insert,
}

/// A parsed Git delta instruction (either copy from base or insert literal slice from delta).
pub struct DeltaInstruction {
    pub kind: DeltaInstructionKind,
    /// For `Copy`: offset in base buffer. For `Insert`: offset in delta instruction stream.
    pub offset: usize,
    /// Number of bytes copied or inserted.
    pub len: usize,
}

/// Apply raw Git delta instructions (after the base/target size header) onto `base`, writing into `target`.
/// Mirrors `gix_pack::data::delta::apply`.
pub fn applyDeltaInstructions(base: []const u8, target: []u8, instructions: []const u8): PackError {
    let i: usize = 0;
    let out_pos: usize = 0;

    while (i < instructions.len) {
        const cmd = instructions[i];
        i += 1;

        if ((cmd & 0x80) != 0) {
            let ofs: u32 = 0;
            let size: u32 = 0;
            if ((cmd & 0x01) != 0) {
                if (i >= instructions.len) return PackError.fail(PackErrorKind.CorruptDelta, "Corrupt delta data: copy instruction truncated");
                ofs |= @as(u32, instructions[i]);
                i += 1;
            }
            if ((cmd & 0x02) != 0) {
                if (i >= instructions.len) return PackError.fail(PackErrorKind.CorruptDelta, "Corrupt delta data: copy instruction truncated");
                ofs |= @as(u32, instructions[i]) << 8;
                i += 1;
            }
            if ((cmd & 0x04) != 0) {
                if (i >= instructions.len) return PackError.fail(PackErrorKind.CorruptDelta, "Corrupt delta data: copy instruction truncated");
                ofs |= @as(u32, instructions[i]) << 16;
                i += 1;
            }
            if ((cmd & 0x08) != 0) {
                if (i >= instructions.len) return PackError.fail(PackErrorKind.CorruptDelta, "Corrupt delta data: copy instruction truncated");
                ofs |= @as(u32, instructions[i]) << 24;
                i += 1;
            }
            if ((cmd & 0x10) != 0) {
                if (i >= instructions.len) return PackError.fail(PackErrorKind.CorruptDelta, "Corrupt delta data: copy instruction truncated");
                size |= @as(u32, instructions[i]);
                i += 1;
            }
            if ((cmd & 0x20) != 0) {
                if (i >= instructions.len) return PackError.fail(PackErrorKind.CorruptDelta, "Corrupt delta data: copy instruction truncated");
                size |= @as(u32, instructions[i]) << 8;
                i += 1;
            }
            if ((cmd & 0x40) != 0) {
                if (i >= instructions.len) return PackError.fail(PackErrorKind.CorruptDelta, "Corrupt delta data: copy instruction truncated");
                size |= @as(u32, instructions[i]) << 16;
                i += 1;
            }
            if (size == 0) {
                size = 0x10000;
            }

            const copy_start: usize = @as(usize, ofs);
            const copy_len: usize = @as(usize, size);
            if (copy_start > base.len || copy_len > base.len - copy_start) {
                return PackError.fail(PackErrorKind.CorruptDelta, "Corrupt delta data: copy range exceeds base object size");
            }
            if (copy_len > target.len - out_pos) {
                return PackError.fail(PackErrorKind.CorruptDelta, "Corrupt delta data: instructions produced more bytes than promised");
            }
            @memcpy(target[out_pos..out_pos + copy_len], base[copy_start..copy_start + copy_len]);
            out_pos += copy_len;
        } else if (cmd == 0) {
            return PackError.fail(PackErrorKind.CorruptDelta, "Corrupt delta data: command 0 is reserved and invalid");
        } else {
            const ins_len: usize = @as(usize, cmd);
            if (ins_len > instructions.len - i) {
                return PackError.fail(PackErrorKind.CorruptDelta, "Corrupt delta data: insert data is truncated");
            }
            if (ins_len > target.len - out_pos) {
                return PackError.fail(PackErrorKind.CorruptDelta, "Corrupt delta data: instructions produced more bytes than promised");
            }
            @memcpy(target[out_pos..out_pos + ins_len], instructions[i..i + ins_len]);
            i += ins_len;
            out_pos += ins_len;
        }
    }

    if (out_pos != target.len) {
        return PackError.fail(PackErrorKind.CorruptDelta, "Corrupt delta data: instructions produced fewer bytes than promised");
    }
    return PackError.ok();
}

/// Apply a complete decompressed Git delta (including its base/target size header) onto `base`,
/// writing the reconstructed bytes into `out`.
pub fn applyDelta(base: []const u8, delta: []const u8, out: *PackList<u8>, alloc_limit: usize?): PackError {
    const hdr = decodeDeltaHeader(delta);
    if (!hdr.ok) return hdr.err;
    if (hdr.base_size != @as(u64, base.len)) {
        return PackError.mismatch(
            PackErrorKind.CorruptDelta,
            "Corrupt delta data: base size does not match actual base object length",
            hdr.base_size,
            @as(u64, base.len),
        );
    }
    if (hdr.target_size > std.math.maxInt(usize)) {
        return PackError.fail(PackErrorKind.AllocationLimit, "Delta target size exceeds addressable memory");
    }
    const target_len: usize = @as(usize, @intCast(hdr.target_size));
    if (lim := alloc_limit) {
        if (target_len > lim) {
            return PackError.mismatch(
                PackErrorKind.AllocationLimit,
                "Delta target size exceeds allocation limit",
                @as(u64, lim),
                hdr.target_size,
            );
        }
    }
    out.clear();
    out.resize(target_len, 0);
    return applyDeltaInstructions(base, out.asMutSlice(), delta[hdr.header_len..delta.len]);
}

/// Encode a single Git delta COPY instruction `(offset, len)` into `out`.
/// Splits copies larger than `0x10000` (65536 bytes) into multiple instructions automatically.
pub fn encodeDeltaCopy(offset_in: usize, len_in: usize, out: *PackList<u8>) {
    let offset = offset_in;
    let rem = len_in;
    while (rem > 0) {
        const chunk: u32 = if (rem >= 0x10000) 0x10000 else @as(u32, @intCast(rem));
        const ofs32: u32 = @as(u32, @intCast(offset));
        let cmd: u8 = 0x80;
        let args: [7]u8 = @splat(0);
        let n_args: usize = 0;

        if ((ofs32 & 0x000000ff) != 0) {
            cmd |= 0x01;
            args[n_args] = @as(u8, @truncate(ofs32 & 0xff));
            n_args += 1;
        }
        if ((ofs32 & 0x0000ff00) != 0) {
            cmd |= 0x02;
            args[n_args] = @as(u8, @truncate((ofs32 >> 8) & 0xff));
            n_args += 1;
        }
        if ((ofs32 & 0x00ff0000) != 0) {
            cmd |= 0x04;
            args[n_args] = @as(u8, @truncate((ofs32 >> 16) & 0xff));
            n_args += 1;
        }
        if ((ofs32 & 0xff000000) != 0) {
            cmd |= 0x08;
            args[n_args] = @as(u8, @truncate((ofs32 >> 24) & 0xff));
            n_args += 1;
        }

        const enc_size: u32 = if (chunk == 0x10000) 0 else chunk;
        if ((enc_size & 0x0000ff) != 0) {
            cmd |= 0x10;
            args[n_args] = @as(u8, @truncate(enc_size & 0xff));
            n_args += 1;
        }
        if ((enc_size & 0x00ff00) != 0) {
            cmd |= 0x20;
            args[n_args] = @as(u8, @truncate((enc_size >> 8) & 0xff));
            n_args += 1;
        }
        if ((enc_size & 0xff0000) != 0) {
            cmd |= 0x40;
            args[n_args] = @as(u8, @truncate((enc_size >> 16) & 0xff));
            n_args += 1;
        }

        out.push(cmd);
        out.pushSlice(args[0..n_args]);
        offset += @as(usize, chunk);
        rem -= @as(usize, chunk);
    }
}

/// Encode literal bytes as one or more Git delta INSERT instructions (max 127 bytes each).
pub fn encodeDeltaInsert(literal: []const u8, out: *PackList<u8>) {
    let pos: usize = 0;
    while (pos < literal.len) {
        const rem = literal.len - pos;
        const chunk: usize = if (rem > 127) 127 else rem;
        out.push(@as(u8, @intCast(chunk)));
        out.pushSlice(literal[pos..pos + chunk]);
        pos += chunk;
    }
}

/// Generate a valid Git delta transforming `base` into `target` using prefix/suffix matching
/// and sliding-window match search. Returns an owned delta byte buffer.
pub fn createDelta(base: []const u8, target: []const u8): []u8 {
    let out = PackList<u8>.initCapacity(32 + target.len / 2);
    encodeDeltaHeaderSize(@as(u64, base.len), &out);
    encodeDeltaHeaderSize(@as(u64, target.len), &out);

    // Find common prefix
    let prefix_len: usize = 0;
    const min_len = if (base.len < target.len) base.len else target.len;
    while (prefix_len < min_len && base[prefix_len] == target[prefix_len]) {
        prefix_len += 1;
    }

    // Find common suffix after prefix
    let suffix_len: usize = 0;
    while (prefix_len + suffix_len < min_len &&
        base[base.len - 1 - suffix_len] == target[target.len - 1 - suffix_len])
    {
        suffix_len += 1;
    }

    if (prefix_len >= 4) {
        encodeDeltaCopy(0, prefix_len, &out);
    } else {
        prefix_len = 0;
    }

    const mid_target_end = target.len - (if (suffix_len >= 4) suffix_len else 0);
    const effective_suffix = if (suffix_len >= 4) suffix_len else 0;

    if (prefix_len < mid_target_end) {
        // Scan middle region for matches of >= 8 bytes in base
        let pos = prefix_len;
        let lit_start = pos;
        while (pos + 8 <= mid_target_end && base.len >= 8) {
            let best_off: usize = 0;
            let best_len: usize = 0;
            let scan: usize = 0;
            const max_scan = if (base.len > 4096) 4096 else base.len;
            while (scan + 8 <= max_scan) {
                if (base[scan] == target[pos] && base[scan + 1] == target[pos + 1] &&
                    base[scan + 2] == target[pos + 2] && base[scan + 3] == target[pos + 3])
                {
                    let m: usize = 4;
                    while (scan + m < base.len && pos + m < mid_target_end && base[scan + m] == target[pos + m]) {
                        m += 1;
                    }
                    if (m > best_len) {
                        best_len = m;
                        best_off = scan;
                        if (best_len >= 64) break;
                    }
                }
                scan += 1;
            }
            if (best_len >= 8) {
                if (pos > lit_start) {
                    encodeDeltaInsert(target[lit_start..pos], &out);
                }
                encodeDeltaCopy(best_off, best_len, &out);
                pos += best_len;
                lit_start = pos;
            } else {
                pos += 1;
            }
        }
        if (lit_start < mid_target_end) {
            encodeDeltaInsert(target[lit_start..mid_target_end], &out);
        }
    }

    if (effective_suffix > 0) {
        encodeDeltaCopy(base.len - effective_suffix, effective_suffix, &out);
    }

    return out.toOwnedSlice();
}

// =============================================================================
// Streaming RFC 1950 ZLIB Prefix Inflater (returns exact bytes consumed!)
// =============================================================================

/// Result of inflating a zlib stream at the start of a byte slice (allowing trailing bytes).
pub struct InflateZlibResult {
    pub ok: bool,
    pub data: []u8,
    pub bytes_consumed: usize,
    pub err: PackError,

    pub static fn failure(err: PackError): InflateZlibResult {
        return InflateZlibResult{
            ok: false,
            data: dupBytes(""),
            bytes_consumed: 0,
            err: err,
        };
    }

    pub fn deinit(*_) {
        freeBytes(_.data);
        _.data = dupBytes("");
    }
}

struct BitReader {
    src: []const u8,
    byte_pos: usize,
    bit_buf: u32,
    bit_cnt: u5,

    static fn init(src: []const u8): BitReader {
        return BitReader{ src: src, byte_pos: 0, bit_buf: 0, bit_cnt: 0 };
    }

    fn ensureBits(*_, n: u5): bool {
        while (_.bit_cnt < n) {
            if (_.byte_pos >= _.src.len) return false;
            _.bit_buf |= @as(u32, _.src[_.byte_pos]) << _.bit_cnt;
            _.byte_pos += 1;
            _.bit_cnt += 8;
        }
        return true;
    }

    fn readBits(*_, n: u5): u32? {
        if (n == 0) return 0;
        if (!_.ensureBits(n)) return null;
        const mask: u32 = (@as(u32, 1) << n) - 1;
        const val = _.bit_buf & mask;
        _.bit_buf >>= n;
        _.bit_cnt -= n;
        return val;
    }

    fn alignToByte(*_) {
        const discard: u5 = _.bit_cnt & 7;
        _.bit_buf >>= discard;
        _.bit_cnt -= discard;
    }

    fn readAlignedByte(*_): u8? {
        if (_.bit_cnt >= 8) {
            const b: u8 = @as(u8, @truncate(_.bit_buf & 0xff));
            _.bit_buf >>= 8;
            _.bit_cnt -= 8;
            return b;
        }
        if (_.byte_pos >= _.src.len) return null;
        const b = _.src[_.byte_pos];
        _.byte_pos += 1;
        return b;
    }

    fn bytesConsumed(): usize {
        return _.byte_pos - @as(usize, _.bit_cnt / 8);
    }
}

struct HuffTable {
    counts: [16]u16,
    symbols: [288]u16,
    max_bits: u5,

    static fn build(lengths: []const u8): HuffTable? {
        let tbl = HuffTable{ counts: @splat(0), symbols: @splat(0), max_bits: 0 };
        let i: usize = 0;
        while (i < lengths.len) {
            const l = lengths[i];
            if (l > 15) return null;
            if (l > 0) {
                tbl.counts[@as(usize, l)] += 1;
                if (@as(u5, @intCast(l)) > tbl.max_bits) {
                    tbl.max_bits = @as(u5, @intCast(l));
                }
            }
            i += 1;
        }
        let offsets: [16]u16 = @splat(0);
        let sum: u16 = 0;
        let b: usize = 1;
        while (b <= 15) {
            offsets[b] = sum;
            sum += tbl.counts[b];
            b += 1;
        }
        i = 0;
        while (i < lengths.len) {
            const l = lengths[i];
            if (l > 0) {
                const idx = offsets[@as(usize, l)];
                offsets[@as(usize, l)] += 1;
                if (@as(usize, idx) < 288) {
                    tbl.symbols[@as(usize, idx)] = @as(u16, @intCast(i));
                }
            }
            i += 1;
        }
        return tbl;
    }

    fn decode(br: *BitReader): u16? {
        let code: u32 = 0;
        let first: u32 = 0;
        let index: u32 = 0;
        let len: usize = 1;
        while (len <= 15) {
            const bit = br.readBits(1) ?? return null;
            code = (code << 1) | bit;
            const count = @as(u32, _.counts[len]);
            if (code >= first && code - first < count) {
                const sym_idx = @as(usize, index + (code - first));
                if (sym_idx >= 288) return null;
                return _.symbols[sym_idx];
            }
            index += count;
            first = (first + count) << 1;
            len += 1;
        }
        return null;
    }
}

const LEN_BASE: [29]u16 = [
    3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
    35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258,
];
const LEN_EXTRA: [29]u5 = [
    0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
    3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0,
];
const DIST_BASE: [30]u16 = [
    1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193,
    257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577,
];
const DIST_EXTRA: [30]u5 = [
    0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6,
    7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13,
];
const CL_ORDER: [19]usize = [
    16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15,
];

fn buildFixedLitTable(): HuffTable {
    let lens: [288]u8 = @splat(0);
    let i: usize = 0;
    while (i <= 143) { lens[i] = 8; i += 1; }
    while (i <= 255) { lens[i] = 9; i += 1; }
    while (i <= 279) { lens[i] = 7; i += 1; }
    while (i <= 287) { lens[i] = 8; i += 1; }
    return HuffTable.build(lens[0..288]) ?? unreachable;
}

fn buildFixedDistTable(): HuffTable {
    let lens: [32]u8 = @splat(5);
    return HuffTable.build(lens[0..32]) ?? unreachable;
}

/// Inflate an RFC 1950 zlib stream starting at `zlib_bytes[0]`, stopping cleanly at the 4-byte
/// Adler-32 trailer even when additional pack entries follow in `zlib_bytes`.
/// Verifies header checksum and Adler-32 trailer, and enforces `max_out_bytes` if provided.
pub fn inflateZlibPrefix(zlib_bytes: []const u8, max_out_bytes: usize?): InflateZlibResult {
    if (zlib_bytes.len < 6) {
        return InflateZlibResult.failure(
            PackError.fail(PackErrorKind.CorruptZlib, "Zlib stream is too short"),
        );
    }
    const cmf: u32 = @as(u32, zlib_bytes[0]);
    const flg: u32 = @as(u32, zlib_bytes[1]);
    if ((cmf & 0x0f) != 8 || (cmf >> 4) > 7 || ((cmf * 256 + flg) % 31) != 0 || (flg & 0x20) != 0) {
        return InflateZlibResult.failure(
            PackError.fail(PackErrorKind.CorruptZlib, "Invalid RFC 1950 zlib header"),
        );
    }

    let br = BitReader.init(zlib_bytes[2..zlib_bytes.len]);
    let out = PackList<u8>.init();
    let keep_out: bool = false;
    defer {
        if (!keep_out) {
            out.deinit();
        }
    }

    let is_final: bool = false;
    while (!is_final) {
        const bfinal = br.readBits(1) ?? return InflateZlibResult.failure(PackError.fail(PackErrorKind.CorruptZlib, "Unexpected EOF in deflate block header"));
        const btype = br.readBits(2) ?? return InflateZlibResult.failure(PackError.fail(PackErrorKind.CorruptZlib, "Unexpected EOF in deflate block type"));
        is_final = bfinal == 1;

        if (btype == 0) {
            br.alignToByte();
            const l0 = br.readAlignedByte() ?? return InflateZlibResult.failure(PackError.fail(PackErrorKind.CorruptZlib, "Truncated stored block len"));
            const l1 = br.readAlignedByte() ?? return InflateZlibResult.failure(PackError.fail(PackErrorKind.CorruptZlib, "Truncated stored block len"));
            const n0 = br.readAlignedByte() ?? return InflateZlibResult.failure(PackError.fail(PackErrorKind.CorruptZlib, "Truncated stored block nlen"));
            const n1 = br.readAlignedByte() ?? return InflateZlibResult.failure(PackError.fail(PackErrorKind.CorruptZlib, "Truncated stored block nlen"));
            const blen: u16 = @as(u16, l0) | (@as(u16, l1) << 8);
            const nlen: u16 = @as(u16, n0) | (@as(u16, n1) << 8);
            if ((blen ^ nlen) != 0xffff) {
                return InflateZlibResult.failure(PackError.fail(PackErrorKind.CorruptZlib, "Stored block length complement mismatch"));
            }
            if (lim := max_out_bytes) {
                if (out.len() + @as(usize, blen) > lim) {
                    return InflateZlibResult.failure(PackError.fail(PackErrorKind.AllocationLimit, "Inflated entry exceeds allocation limit"));
                }
            }
            let k: usize = 0;
            while (k < @as(usize, blen)) {
                const b = br.readAlignedByte() ?? return InflateZlibResult.failure(PackError.fail(PackErrorKind.CorruptZlib, "Truncated stored block payload"));
                out.push(b);
                k += 1;
            }
        } else if (btype == 1 || btype == 2) {
            let lit_tbl = buildFixedLitTable();
            let dist_tbl = buildFixedDistTable();
            if (btype == 2) {
                const hlit_raw = br.readBits(5) ?? return InflateZlibResult.failure(PackError.fail(PackErrorKind.CorruptZlib, "Truncated dynamic HLIT"));
                const hdist_raw = br.readBits(5) ?? return InflateZlibResult.failure(PackError.fail(PackErrorKind.CorruptZlib, "Truncated dynamic HDIST"));
                const hclen_raw = br.readBits(4) ?? return InflateZlibResult.failure(PackError.fail(PackErrorKind.CorruptZlib, "Truncated dynamic HCLEN"));
                const hlit = hlit_raw + 257;
                const hdist = hdist_raw + 1;
                const hclen = hclen_raw + 4;
                if (hlit > 286 || hdist > 30) {
                    return InflateZlibResult.failure(PackError.fail(PackErrorKind.CorruptZlib, "Invalid dynamic Huffman counts"));
                }
                let cl_lens: [19]u8 = @splat(0);
                let ci: usize = 0;
                while (ci < @as(usize, hclen)) {
                    const v = br.readBits(3) ?? return InflateZlibResult.failure(PackError.fail(PackErrorKind.CorruptZlib, "Truncated code-length table"));
                    cl_lens[CL_ORDER[ci]] = @as(u8, @intCast(v));
                    ci += 1;
                }
                const cl_tbl = HuffTable.build(cl_lens[0..19]) ?? return InflateZlibResult.failure(PackError.fail(PackErrorKind.CorruptZlib, "Invalid code-length Huffman table"));
                const total_codes: usize = @as(usize, hlit + hdist);
                let all_lens: [320]u8 = @splat(0);
                let idx: usize = 0;
                while (idx < total_codes) {
                    const sym = cl_tbl.decode(&br) ?? return InflateZlibResult.failure(PackError.fail(PackErrorKind.CorruptZlib, "Invalid code-length symbol"));
                    if (sym < 16) {
                        all_lens[idx] = @as(u8, @intCast(sym));
                        idx += 1;
                    } else if (sym == 16) {
                        if (idx == 0) return InflateZlibResult.failure(PackError.fail(PackErrorKind.CorruptZlib, "Repeat code 16 with no prior length"));
                        const rep_raw = br.readBits(2) ?? return InflateZlibResult.failure(PackError.fail(PackErrorKind.CorruptZlib, "Truncated repeat 16"));
                        const rep = rep_raw + 3;
                        const prev = all_lens[idx - 1];
                        let r: u32 = 0;
                        while (r < rep && idx < total_codes) { all_lens[idx] = prev; idx += 1; r += 1; }
                    } else if (sym == 17) {
                        const rep_raw = br.readBits(3) ?? return InflateZlibResult.failure(PackError.fail(PackErrorKind.CorruptZlib, "Truncated repeat 17"));
                        const rep = rep_raw + 3;
                        let r: u32 = 0;
                        while (r < rep && idx < total_codes) { all_lens[idx] = 0; idx += 1; r += 1; }
                    } else if (sym == 18) {
                        const rep_raw = br.readBits(7) ?? return InflateZlibResult.failure(PackError.fail(PackErrorKind.CorruptZlib, "Truncated repeat 18"));
                        const rep = rep_raw + 11;
                        let r: u32 = 0;
                        while (r < rep && idx < total_codes) { all_lens[idx] = 0; idx += 1; r += 1; }
                    } else {
                        return InflateZlibResult.failure(PackError.fail(PackErrorKind.CorruptZlib, "Unknown code-length symbol"));
                    }
                }
                lit_tbl = HuffTable.build(all_lens[0..@as(usize, hlit)]) ?? return InflateZlibResult.failure(PackError.fail(PackErrorKind.CorruptZlib, "Invalid literal/length Huffman table"));
                dist_tbl = HuffTable.build(all_lens[@as(usize, hlit)..total_codes]) ?? return InflateZlibResult.failure(PackError.fail(PackErrorKind.CorruptZlib, "Invalid distance Huffman table"));
            }

            while (true) {
                const sym = lit_tbl.decode(&br) ?? return InflateZlibResult.failure(PackError.fail(PackErrorKind.CorruptZlib, "Invalid Huffman symbol in deflate stream"));
                if (sym < 256) {
                    if (lim := max_out_bytes) {
                        if (out.len() + 1 > lim) {
                            return InflateZlibResult.failure(PackError.fail(PackErrorKind.AllocationLimit, "Inflated entry exceeds allocation limit"));
                        }
                    }
                    out.push(@as(u8, @intCast(sym)));
                } else if (sym == 256) {
                    break;
                } else if (sym <= 285) {
                    const li: usize = @as(usize, sym - 257);
                    const lextra = LEN_EXTRA[li];
                    const lval = br.readBits(lextra) ?? return InflateZlibResult.failure(PackError.fail(PackErrorKind.CorruptZlib, "Truncated length extra bits"));
                    const match_len: usize = @as(usize, LEN_BASE[li]) + @as(usize, lval);

                    const dsym = dist_tbl.decode(&br) ?? return InflateZlibResult.failure(PackError.fail(PackErrorKind.CorruptZlib, "Invalid distance symbol"));
                    if (dsym >= 30) {
                        return InflateZlibResult.failure(PackError.fail(PackErrorKind.CorruptZlib, "Distance symbol out of range"));
                    }
                    const di: usize = @as(usize, dsym);
                    const dextra = DIST_EXTRA[di];
                    const dval = br.readBits(dextra) ?? return InflateZlibResult.failure(PackError.fail(PackErrorKind.CorruptZlib, "Truncated distance extra bits"));
                    const dist: usize = @as(usize, DIST_BASE[di]) + @as(usize, dval);
                    if (dist == 0 || dist > out.len()) {
                        return InflateZlibResult.failure(PackError.fail(PackErrorKind.CorruptZlib, "Back-reference distance exceeds output buffer"));
                    }
                    if (lim := max_out_bytes) {
                        if (out.len() + match_len > lim) {
                            return InflateZlibResult.failure(PackError.fail(PackErrorKind.AllocationLimit, "Inflated entry exceeds allocation limit"));
                        }
                    }
                    let m: usize = 0;
                    while (m < match_len) {
                        const src_byte = out.items.items[out.len() - dist];
                        out.push(src_byte);
                        m += 1;
                    }
                } else {
                    return InflateZlibResult.failure(PackError.fail(PackErrorKind.CorruptZlib, "Reserved literal/length symbol"));
                }
            }
        } else {
            return InflateZlibResult.failure(PackError.fail(PackErrorKind.CorruptZlib, "Invalid deflate block type 3"));
        }
    }

    br.alignToByte();
    const deflate_consumed = br.bytesConsumed();
    const trailer_pos = 2 + deflate_consumed;
    if (trailer_pos + 4 > zlib_bytes.len) {
        return InflateZlibResult.failure(PackError.fail(PackErrorKind.CorruptZlib, "Truncated zlib Adler-32 trailer"));
    }
    const expected_adler = readBeU32(zlib_bytes, trailer_pos);
    const actual_adler = adler32(out.asSlice());
    if (actual_adler != expected_adler) {
        return InflateZlibResult.failure(
            PackError.mismatch(PackErrorKind.CorruptZlib, "Zlib Adler-32 checksum mismatch", @as(u64, expected_adler), @as(u64, actual_adler)),
        );
    }

    keep_out = true;
    return InflateZlibResult{
        ok: true,
        data: out.toOwnedSlice(),
        bytes_consumed: trailer_pos + 4,
        err: PackError.ok(),
    };
}

/// Compress bytes into RFC 1950 zlib container via `cap:deflate`.
pub fn deflateZlibAlloc(input: []const u8): ([]u8)? {
    const out = compressZlib(std.heap.page_allocator, input) catch return null;
    return out;
}

/// Compute standard IEEE CRC32 via `cap:deflate`.
pub fn computeCrc32(data: []const u8): u32 {
    return crc32(data);
}
