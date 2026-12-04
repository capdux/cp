// Source: crates.io/object (https://github.com/gimli-rs/object)
// Safe binary decode/encode codecs for XCOFF format structures (part 2).

import { Endianness } from "./common.cp";
import { U16, U32, U64, I16, I32, I64, U16Bytes, U32Bytes, U64Bytes, I16Bytes, I32Bytes, I64Bytes } from "./endian.cp";
import { ReadObjError } from "./read/mod.cp";
import { SliceWriter, WriteObjError } from "./write/mod.cp";
import { XcoffFileHeader32, XcoffFileHeader64, XcoffAuxHeader32, XcoffAuxHeader64, XcoffSectionHeader32, XcoffSectionHeader64, XcoffSymbolBytes, XcoffSymbol32, XcoffSymbol64, XcoffFileAux32, XcoffFileAux64, XcoffCsectAux32, XcoffCsectAux64, XcoffFunAux32, XcoffFunAux64, XcoffExpAux, XcoffBlockAux32, XcoffBlockAux64, XcoffStatAux, XcoffDwarfAux32, XcoffDwarfAux64, XcoffRel32, XcoffRel64 } from "./xcoff.cp";

const FEATURE_OBJECT_CODEC: bool = true;

/// Decode a `XcoffRel32` (`10` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeXcoffRel32(data: []const u8, off: usize, endian: Endianness): ReadObjError!XcoffRel32 {
    if (off + 10 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_r_vaddr_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_r_vaddr: U32 = U32 { bytes: f_r_vaddr_b };
    pos += 4;
    const f_r_symndx_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_r_symndx: U32 = U32 { bytes: f_r_symndx_b };
    pos += 4;
    const f_r_rsize: u8 = data[pos];
    pos += 1;
    const f_r_rtype: u8 = data[pos];
    pos += 1;
    return XcoffRel32 {
        r_vaddr: f_r_vaddr,
        r_symndx: f_r_symndx,
        r_rsize: f_r_rsize,
        r_rtype: f_r_rtype,
    };
}

/// Encode a `XcoffRel32` (`10` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeXcoffRel32(out: *SliceWriter, v: XcoffRel32, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.r_vaddr.bytes[0..4])?;
    out.writeBytes(v.r_symndx.bytes[0..4])?;
    out.writeU8(v.r_rsize)?;
    out.writeU8(v.r_rtype)?;
}

/// Decode a `XcoffRel64` (`14` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeXcoffRel64(data: []const u8, off: usize, endian: Endianness): ReadObjError!XcoffRel64 {
    if (off + 14 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_r_vaddr_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_r_vaddr: U64 = U64 { bytes: f_r_vaddr_b };
    pos += 8;
    const f_r_symndx_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_r_symndx: U32 = U32 { bytes: f_r_symndx_b };
    pos += 4;
    const f_r_rsize: u8 = data[pos];
    pos += 1;
    const f_r_rtype: u8 = data[pos];
    pos += 1;
    return XcoffRel64 {
        r_vaddr: f_r_vaddr,
        r_symndx: f_r_symndx,
        r_rsize: f_r_rsize,
        r_rtype: f_r_rtype,
    };
}

/// Encode a `XcoffRel64` (`14` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeXcoffRel64(out: *SliceWriter, v: XcoffRel64, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.r_vaddr.bytes[0..8])?;
    out.writeBytes(v.r_symndx.bytes[0..4])?;
    out.writeU8(v.r_rsize)?;
    out.writeU8(v.r_rtype)?;
}
