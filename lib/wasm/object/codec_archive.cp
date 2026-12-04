// Source: crates.io/object (https://github.com/gimli-rs/object)
// Safe binary decode/encode codecs for ARCHIVE format structures (part 1).

import { Endianness } from "./common.cp";
import { U16, U32, U64, I16, I32, I64, U16Bytes, U32Bytes, U64Bytes, I16Bytes, I32Bytes, I64Bytes } from "./endian.cp";
import { ReadObjError } from "./read/mod.cp";
import { SliceWriter, WriteObjError } from "./write/mod.cp";
import { ArchiveHeader, ArchiveAixHeader, ArchiveAixFileHeader, ArchiveAixMemberOffset } from "./archive.cp";

const FEATURE_OBJECT_CODEC: bool = true;

/// Decode a `ArchiveHeader` (`60` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeArchiveHeader(data: []const u8, off: usize, endian: Endianness): ReadObjError!ArchiveHeader {
    if (off + 60 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    let f_name: [16]u8 = [0; 16];
    let f_name_i: usize = 0;
    while (f_name_i < 16) {
        f_name[f_name_i] = data[pos + f_name_i];
        f_name_i += 1;
    }
    pos += 16;
    let f_date: [12]u8 = [0; 12];
    let f_date_i: usize = 0;
    while (f_date_i < 12) {
        f_date[f_date_i] = data[pos + f_date_i];
        f_date_i += 1;
    }
    pos += 12;
    let f_uid: [6]u8 = [0; 6];
    let f_uid_i: usize = 0;
    while (f_uid_i < 6) {
        f_uid[f_uid_i] = data[pos + f_uid_i];
        f_uid_i += 1;
    }
    pos += 6;
    let f_gid: [6]u8 = [0; 6];
    let f_gid_i: usize = 0;
    while (f_gid_i < 6) {
        f_gid[f_gid_i] = data[pos + f_gid_i];
        f_gid_i += 1;
    }
    pos += 6;
    let f_mode: [8]u8 = [0; 8];
    let f_mode_i: usize = 0;
    while (f_mode_i < 8) {
        f_mode[f_mode_i] = data[pos + f_mode_i];
        f_mode_i += 1;
    }
    pos += 8;
    let f_size: [10]u8 = [0; 10];
    let f_size_i: usize = 0;
    while (f_size_i < 10) {
        f_size[f_size_i] = data[pos + f_size_i];
        f_size_i += 1;
    }
    pos += 10;
    let f_terminator: [2]u8 = [0; 2];
    let f_terminator_i: usize = 0;
    while (f_terminator_i < 2) {
        f_terminator[f_terminator_i] = data[pos + f_terminator_i];
        f_terminator_i += 1;
    }
    pos += 2;
    return ArchiveHeader {
        name: f_name,
        date: f_date,
        uid: f_uid,
        gid: f_gid,
        mode: f_mode,
        size: f_size,
        terminator: f_terminator,
    };
}

/// Encode a `ArchiveHeader` (`60` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeArchiveHeader(out: *SliceWriter, v: ArchiveHeader, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.name[0..16])?;
    out.writeBytes(v.date[0..12])?;
    out.writeBytes(v.uid[0..6])?;
    out.writeBytes(v.gid[0..6])?;
    out.writeBytes(v.mode[0..8])?;
    out.writeBytes(v.size[0..10])?;
    out.writeBytes(v.terminator[0..2])?;
}

/// Decode a `ArchiveAixHeader` (`112` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeArchiveAixHeader(data: []const u8, off: usize, endian: Endianness): ReadObjError!ArchiveAixHeader {
    if (off + 112 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    let f_size: [20]u8 = [0; 20];
    let f_size_i: usize = 0;
    while (f_size_i < 20) {
        f_size[f_size_i] = data[pos + f_size_i];
        f_size_i += 1;
    }
    pos += 20;
    let f_nxtmem: [20]u8 = [0; 20];
    let f_nxtmem_i: usize = 0;
    while (f_nxtmem_i < 20) {
        f_nxtmem[f_nxtmem_i] = data[pos + f_nxtmem_i];
        f_nxtmem_i += 1;
    }
    pos += 20;
    let f_prvmem: [20]u8 = [0; 20];
    let f_prvmem_i: usize = 0;
    while (f_prvmem_i < 20) {
        f_prvmem[f_prvmem_i] = data[pos + f_prvmem_i];
        f_prvmem_i += 1;
    }
    pos += 20;
    let f_date: [12]u8 = [0; 12];
    let f_date_i: usize = 0;
    while (f_date_i < 12) {
        f_date[f_date_i] = data[pos + f_date_i];
        f_date_i += 1;
    }
    pos += 12;
    let f_uid: [12]u8 = [0; 12];
    let f_uid_i: usize = 0;
    while (f_uid_i < 12) {
        f_uid[f_uid_i] = data[pos + f_uid_i];
        f_uid_i += 1;
    }
    pos += 12;
    let f_gid: [12]u8 = [0; 12];
    let f_gid_i: usize = 0;
    while (f_gid_i < 12) {
        f_gid[f_gid_i] = data[pos + f_gid_i];
        f_gid_i += 1;
    }
    pos += 12;
    let f_mode: [12]u8 = [0; 12];
    let f_mode_i: usize = 0;
    while (f_mode_i < 12) {
        f_mode[f_mode_i] = data[pos + f_mode_i];
        f_mode_i += 1;
    }
    pos += 12;
    let f_namlen: [4]u8 = [0; 4];
    let f_namlen_i: usize = 0;
    while (f_namlen_i < 4) {
        f_namlen[f_namlen_i] = data[pos + f_namlen_i];
        f_namlen_i += 1;
    }
    pos += 4;
    return ArchiveAixHeader {
        size: f_size,
        nxtmem: f_nxtmem,
        prvmem: f_prvmem,
        date: f_date,
        uid: f_uid,
        gid: f_gid,
        mode: f_mode,
        namlen: f_namlen,
    };
}

/// Encode a `ArchiveAixHeader` (`112` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeArchiveAixHeader(out: *SliceWriter, v: ArchiveAixHeader, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.size[0..20])?;
    out.writeBytes(v.nxtmem[0..20])?;
    out.writeBytes(v.prvmem[0..20])?;
    out.writeBytes(v.date[0..12])?;
    out.writeBytes(v.uid[0..12])?;
    out.writeBytes(v.gid[0..12])?;
    out.writeBytes(v.mode[0..12])?;
    out.writeBytes(v.namlen[0..4])?;
}

/// Decode a `ArchiveAixFileHeader` (`128` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeArchiveAixFileHeader(data: []const u8, off: usize, endian: Endianness): ReadObjError!ArchiveAixFileHeader {
    if (off + 128 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    let f_magic: [8]u8 = [0; 8];
    let f_magic_i: usize = 0;
    while (f_magic_i < 8) {
        f_magic[f_magic_i] = data[pos + f_magic_i];
        f_magic_i += 1;
    }
    pos += 8;
    let f_memoff: [20]u8 = [0; 20];
    let f_memoff_i: usize = 0;
    while (f_memoff_i < 20) {
        f_memoff[f_memoff_i] = data[pos + f_memoff_i];
        f_memoff_i += 1;
    }
    pos += 20;
    let f_gstoff: [20]u8 = [0; 20];
    let f_gstoff_i: usize = 0;
    while (f_gstoff_i < 20) {
        f_gstoff[f_gstoff_i] = data[pos + f_gstoff_i];
        f_gstoff_i += 1;
    }
    pos += 20;
    let f_gst64off: [20]u8 = [0; 20];
    let f_gst64off_i: usize = 0;
    while (f_gst64off_i < 20) {
        f_gst64off[f_gst64off_i] = data[pos + f_gst64off_i];
        f_gst64off_i += 1;
    }
    pos += 20;
    let f_fstmoff: [20]u8 = [0; 20];
    let f_fstmoff_i: usize = 0;
    while (f_fstmoff_i < 20) {
        f_fstmoff[f_fstmoff_i] = data[pos + f_fstmoff_i];
        f_fstmoff_i += 1;
    }
    pos += 20;
    let f_lstmoff: [20]u8 = [0; 20];
    let f_lstmoff_i: usize = 0;
    while (f_lstmoff_i < 20) {
        f_lstmoff[f_lstmoff_i] = data[pos + f_lstmoff_i];
        f_lstmoff_i += 1;
    }
    pos += 20;
    let f_freeoff: [20]u8 = [0; 20];
    let f_freeoff_i: usize = 0;
    while (f_freeoff_i < 20) {
        f_freeoff[f_freeoff_i] = data[pos + f_freeoff_i];
        f_freeoff_i += 1;
    }
    pos += 20;
    return ArchiveAixFileHeader {
        magic: f_magic,
        memoff: f_memoff,
        gstoff: f_gstoff,
        gst64off: f_gst64off,
        fstmoff: f_fstmoff,
        lstmoff: f_lstmoff,
        freeoff: f_freeoff,
    };
}

/// Encode a `ArchiveAixFileHeader` (`128` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeArchiveAixFileHeader(out: *SliceWriter, v: ArchiveAixFileHeader, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.magic[0..8])?;
    out.writeBytes(v.memoff[0..20])?;
    out.writeBytes(v.gstoff[0..20])?;
    out.writeBytes(v.gst64off[0..20])?;
    out.writeBytes(v.fstmoff[0..20])?;
    out.writeBytes(v.lstmoff[0..20])?;
    out.writeBytes(v.freeoff[0..20])?;
}

/// Decode a `ArchiveAixMemberOffset` (`20` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeArchiveAixMemberOffset(data: []const u8, off: usize, endian: Endianness): ReadObjError!ArchiveAixMemberOffset {
    if (off + 20 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    let f_value: [20]u8 = [0; 20];
    let f_value_i: usize = 0;
    while (f_value_i < 20) {
        f_value[f_value_i] = data[pos + f_value_i];
        f_value_i += 1;
    }
    pos += 20;
    return ArchiveAixMemberOffset {
        value: f_value,
    };
}

/// Encode a `ArchiveAixMemberOffset` (`20` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeArchiveAixMemberOffset(out: *SliceWriter, v: ArchiveAixMemberOffset, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.value[0..20])?;
}
