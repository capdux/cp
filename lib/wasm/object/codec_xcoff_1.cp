// Source: crates.io/object (https://github.com/gimli-rs/object)
// Safe binary decode/encode codecs for XCOFF format structures (part 1).

import { Endianness } from "./common.cp";
import { U16, U32, U64, I16, I32, I64, U16Bytes, U32Bytes, U64Bytes, I16Bytes, I32Bytes, I64Bytes } from "./endian.cp";
import { ReadObjError } from "./read/mod.cp";
import { SliceWriter, WriteObjError } from "./write/mod.cp";
import { XcoffFileHeader32, XcoffFileHeader64, XcoffAuxHeader32, XcoffAuxHeader64, XcoffSectionHeader32, XcoffSectionHeader64, XcoffSymbolBytes, XcoffSymbol32, XcoffSymbol64, XcoffFileAux32, XcoffFileAux64, XcoffCsectAux32, XcoffCsectAux64, XcoffFunAux32, XcoffFunAux64, XcoffExpAux, XcoffBlockAux32, XcoffBlockAux64, XcoffStatAux, XcoffDwarfAux32, XcoffDwarfAux64, XcoffRel32, XcoffRel64 } from "./xcoff.cp";

const FEATURE_OBJECT_CODEC: bool = true;

/// Decode a `XcoffFileHeader32` (`20` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeXcoffFileHeader32(data: []const u8, off: usize, endian: Endianness): ReadObjError!XcoffFileHeader32 {
    if (off + 20 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_f_magic_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_f_magic: U16 = U16 { bytes: f_f_magic_b };
    pos += 2;
    const f_f_nscns_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_f_nscns: U16 = U16 { bytes: f_f_nscns_b };
    pos += 2;
    const f_f_timdat_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_f_timdat: U32 = U32 { bytes: f_f_timdat_b };
    pos += 4;
    const f_f_symptr_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_f_symptr: U32 = U32 { bytes: f_f_symptr_b };
    pos += 4;
    const f_f_nsyms_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_f_nsyms: U32 = U32 { bytes: f_f_nsyms_b };
    pos += 4;
    const f_f_opthdr_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_f_opthdr: U16 = U16 { bytes: f_f_opthdr_b };
    pos += 2;
    const f_f_flags_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_f_flags: U16 = U16 { bytes: f_f_flags_b };
    pos += 2;
    return XcoffFileHeader32 {
        f_magic: f_f_magic,
        f_nscns: f_f_nscns,
        f_timdat: f_f_timdat,
        f_symptr: f_f_symptr,
        f_nsyms: f_f_nsyms,
        f_opthdr: f_f_opthdr,
        f_flags: f_f_flags,
    };
}

/// Encode a `XcoffFileHeader32` (`20` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeXcoffFileHeader32(out: *SliceWriter, v: XcoffFileHeader32, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.f_magic.bytes[0..2])?;
    out.writeBytes(v.f_nscns.bytes[0..2])?;
    out.writeBytes(v.f_timdat.bytes[0..4])?;
    out.writeBytes(v.f_symptr.bytes[0..4])?;
    out.writeBytes(v.f_nsyms.bytes[0..4])?;
    out.writeBytes(v.f_opthdr.bytes[0..2])?;
    out.writeBytes(v.f_flags.bytes[0..2])?;
}

/// Decode a `XcoffFileHeader64` (`24` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeXcoffFileHeader64(data: []const u8, off: usize, endian: Endianness): ReadObjError!XcoffFileHeader64 {
    if (off + 24 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_f_magic_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_f_magic: U16 = U16 { bytes: f_f_magic_b };
    pos += 2;
    const f_f_nscns_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_f_nscns: U16 = U16 { bytes: f_f_nscns_b };
    pos += 2;
    const f_f_timdat_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_f_timdat: U32 = U32 { bytes: f_f_timdat_b };
    pos += 4;
    const f_f_symptr_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_f_symptr: U64 = U64 { bytes: f_f_symptr_b };
    pos += 8;
    const f_f_opthdr_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_f_opthdr: U16 = U16 { bytes: f_f_opthdr_b };
    pos += 2;
    const f_f_flags_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_f_flags: U16 = U16 { bytes: f_f_flags_b };
    pos += 2;
    const f_f_nsyms_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_f_nsyms: U32 = U32 { bytes: f_f_nsyms_b };
    pos += 4;
    return XcoffFileHeader64 {
        f_magic: f_f_magic,
        f_nscns: f_f_nscns,
        f_timdat: f_f_timdat,
        f_symptr: f_f_symptr,
        f_opthdr: f_f_opthdr,
        f_flags: f_f_flags,
        f_nsyms: f_f_nsyms,
    };
}

/// Encode a `XcoffFileHeader64` (`24` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeXcoffFileHeader64(out: *SliceWriter, v: XcoffFileHeader64, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.f_magic.bytes[0..2])?;
    out.writeBytes(v.f_nscns.bytes[0..2])?;
    out.writeBytes(v.f_timdat.bytes[0..4])?;
    out.writeBytes(v.f_symptr.bytes[0..8])?;
    out.writeBytes(v.f_opthdr.bytes[0..2])?;
    out.writeBytes(v.f_flags.bytes[0..2])?;
    out.writeBytes(v.f_nsyms.bytes[0..4])?;
}

/// Decode a `XcoffAuxHeader32` (`72` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeXcoffAuxHeader32(data: []const u8, off: usize, endian: Endianness): ReadObjError!XcoffAuxHeader32 {
    if (off + 72 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_o_mflag_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_o_mflag: U16 = U16 { bytes: f_o_mflag_b };
    pos += 2;
    const f_o_vstamp_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_o_vstamp: U16 = U16 { bytes: f_o_vstamp_b };
    pos += 2;
    const f_o_tsize_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_o_tsize: U32 = U32 { bytes: f_o_tsize_b };
    pos += 4;
    const f_o_dsize_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_o_dsize: U32 = U32 { bytes: f_o_dsize_b };
    pos += 4;
    const f_o_bsize_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_o_bsize: U32 = U32 { bytes: f_o_bsize_b };
    pos += 4;
    const f_o_entry_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_o_entry: U32 = U32 { bytes: f_o_entry_b };
    pos += 4;
    const f_o_text_start_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_o_text_start: U32 = U32 { bytes: f_o_text_start_b };
    pos += 4;
    const f_o_data_start_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_o_data_start: U32 = U32 { bytes: f_o_data_start_b };
    pos += 4;
    const f_o_toc_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_o_toc: U32 = U32 { bytes: f_o_toc_b };
    pos += 4;
    const f_o_snentry_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_o_snentry: U16 = U16 { bytes: f_o_snentry_b };
    pos += 2;
    const f_o_sntext_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_o_sntext: U16 = U16 { bytes: f_o_sntext_b };
    pos += 2;
    const f_o_sndata_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_o_sndata: U16 = U16 { bytes: f_o_sndata_b };
    pos += 2;
    const f_o_sntoc_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_o_sntoc: U16 = U16 { bytes: f_o_sntoc_b };
    pos += 2;
    const f_o_snloader_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_o_snloader: U16 = U16 { bytes: f_o_snloader_b };
    pos += 2;
    const f_o_snbss_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_o_snbss: U16 = U16 { bytes: f_o_snbss_b };
    pos += 2;
    const f_o_algntext_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_o_algntext: U16 = U16 { bytes: f_o_algntext_b };
    pos += 2;
    const f_o_algndata_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_o_algndata: U16 = U16 { bytes: f_o_algndata_b };
    pos += 2;
    const f_o_modtype_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_o_modtype: U16 = U16 { bytes: f_o_modtype_b };
    pos += 2;
    const f_o_cpuflag: u8 = data[pos];
    pos += 1;
    const f_o_cputype: u8 = data[pos];
    pos += 1;
    const f_o_maxstack_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_o_maxstack: U32 = U32 { bytes: f_o_maxstack_b };
    pos += 4;
    const f_o_maxdata_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_o_maxdata: U32 = U32 { bytes: f_o_maxdata_b };
    pos += 4;
    const f_o_debugger_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_o_debugger: U32 = U32 { bytes: f_o_debugger_b };
    pos += 4;
    const f_o_textpsize: u8 = data[pos];
    pos += 1;
    const f_o_datapsize: u8 = data[pos];
    pos += 1;
    const f_o_stackpsize: u8 = data[pos];
    pos += 1;
    const f_o_flags: u8 = data[pos];
    pos += 1;
    const f_o_sntdata_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_o_sntdata: U16 = U16 { bytes: f_o_sntdata_b };
    pos += 2;
    const f_o_sntbss_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_o_sntbss: U16 = U16 { bytes: f_o_sntbss_b };
    pos += 2;
    return XcoffAuxHeader32 {
        o_mflag: f_o_mflag,
        o_vstamp: f_o_vstamp,
        o_tsize: f_o_tsize,
        o_dsize: f_o_dsize,
        o_bsize: f_o_bsize,
        o_entry: f_o_entry,
        o_text_start: f_o_text_start,
        o_data_start: f_o_data_start,
        o_toc: f_o_toc,
        o_snentry: f_o_snentry,
        o_sntext: f_o_sntext,
        o_sndata: f_o_sndata,
        o_sntoc: f_o_sntoc,
        o_snloader: f_o_snloader,
        o_snbss: f_o_snbss,
        o_algntext: f_o_algntext,
        o_algndata: f_o_algndata,
        o_modtype: f_o_modtype,
        o_cpuflag: f_o_cpuflag,
        o_cputype: f_o_cputype,
        o_maxstack: f_o_maxstack,
        o_maxdata: f_o_maxdata,
        o_debugger: f_o_debugger,
        o_textpsize: f_o_textpsize,
        o_datapsize: f_o_datapsize,
        o_stackpsize: f_o_stackpsize,
        o_flags: f_o_flags,
        o_sntdata: f_o_sntdata,
        o_sntbss: f_o_sntbss,
    };
}

/// Encode a `XcoffAuxHeader32` (`72` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeXcoffAuxHeader32(out: *SliceWriter, v: XcoffAuxHeader32, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.o_mflag.bytes[0..2])?;
    out.writeBytes(v.o_vstamp.bytes[0..2])?;
    out.writeBytes(v.o_tsize.bytes[0..4])?;
    out.writeBytes(v.o_dsize.bytes[0..4])?;
    out.writeBytes(v.o_bsize.bytes[0..4])?;
    out.writeBytes(v.o_entry.bytes[0..4])?;
    out.writeBytes(v.o_text_start.bytes[0..4])?;
    out.writeBytes(v.o_data_start.bytes[0..4])?;
    out.writeBytes(v.o_toc.bytes[0..4])?;
    out.writeBytes(v.o_snentry.bytes[0..2])?;
    out.writeBytes(v.o_sntext.bytes[0..2])?;
    out.writeBytes(v.o_sndata.bytes[0..2])?;
    out.writeBytes(v.o_sntoc.bytes[0..2])?;
    out.writeBytes(v.o_snloader.bytes[0..2])?;
    out.writeBytes(v.o_snbss.bytes[0..2])?;
    out.writeBytes(v.o_algntext.bytes[0..2])?;
    out.writeBytes(v.o_algndata.bytes[0..2])?;
    out.writeBytes(v.o_modtype.bytes[0..2])?;
    out.writeU8(v.o_cpuflag)?;
    out.writeU8(v.o_cputype)?;
    out.writeBytes(v.o_maxstack.bytes[0..4])?;
    out.writeBytes(v.o_maxdata.bytes[0..4])?;
    out.writeBytes(v.o_debugger.bytes[0..4])?;
    out.writeU8(v.o_textpsize)?;
    out.writeU8(v.o_datapsize)?;
    out.writeU8(v.o_stackpsize)?;
    out.writeU8(v.o_flags)?;
    out.writeBytes(v.o_sntdata.bytes[0..2])?;
    out.writeBytes(v.o_sntbss.bytes[0..2])?;
}

/// Decode a `XcoffAuxHeader64` (`120` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeXcoffAuxHeader64(data: []const u8, off: usize, endian: Endianness): ReadObjError!XcoffAuxHeader64 {
    if (off + 120 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_o_mflag_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_o_mflag: U16 = U16 { bytes: f_o_mflag_b };
    pos += 2;
    const f_o_vstamp_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_o_vstamp: U16 = U16 { bytes: f_o_vstamp_b };
    pos += 2;
    const f_o_debugger_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_o_debugger: U32 = U32 { bytes: f_o_debugger_b };
    pos += 4;
    const f_o_text_start_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_o_text_start: U64 = U64 { bytes: f_o_text_start_b };
    pos += 8;
    const f_o_data_start_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_o_data_start: U64 = U64 { bytes: f_o_data_start_b };
    pos += 8;
    const f_o_toc_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_o_toc: U64 = U64 { bytes: f_o_toc_b };
    pos += 8;
    const f_o_snentry_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_o_snentry: U16 = U16 { bytes: f_o_snentry_b };
    pos += 2;
    const f_o_sntext_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_o_sntext: U16 = U16 { bytes: f_o_sntext_b };
    pos += 2;
    const f_o_sndata_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_o_sndata: U16 = U16 { bytes: f_o_sndata_b };
    pos += 2;
    const f_o_sntoc_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_o_sntoc: U16 = U16 { bytes: f_o_sntoc_b };
    pos += 2;
    const f_o_snloader_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_o_snloader: U16 = U16 { bytes: f_o_snloader_b };
    pos += 2;
    const f_o_snbss_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_o_snbss: U16 = U16 { bytes: f_o_snbss_b };
    pos += 2;
    const f_o_algntext_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_o_algntext: U16 = U16 { bytes: f_o_algntext_b };
    pos += 2;
    const f_o_algndata_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_o_algndata: U16 = U16 { bytes: f_o_algndata_b };
    pos += 2;
    const f_o_modtype_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_o_modtype: U16 = U16 { bytes: f_o_modtype_b };
    pos += 2;
    const f_o_cpuflag: u8 = data[pos];
    pos += 1;
    const f_o_cputype: u8 = data[pos];
    pos += 1;
    const f_o_textpsize: u8 = data[pos];
    pos += 1;
    const f_o_datapsize: u8 = data[pos];
    pos += 1;
    const f_o_stackpsize: u8 = data[pos];
    pos += 1;
    const f_o_flags: u8 = data[pos];
    pos += 1;
    const f_o_tsize_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_o_tsize: U64 = U64 { bytes: f_o_tsize_b };
    pos += 8;
    const f_o_dsize_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_o_dsize: U64 = U64 { bytes: f_o_dsize_b };
    pos += 8;
    const f_o_bsize_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_o_bsize: U64 = U64 { bytes: f_o_bsize_b };
    pos += 8;
    const f_o_entry_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_o_entry: U64 = U64 { bytes: f_o_entry_b };
    pos += 8;
    const f_o_maxstack_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_o_maxstack: U64 = U64 { bytes: f_o_maxstack_b };
    pos += 8;
    const f_o_maxdata_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_o_maxdata: U64 = U64 { bytes: f_o_maxdata_b };
    pos += 8;
    const f_o_sntdata_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_o_sntdata: U16 = U16 { bytes: f_o_sntdata_b };
    pos += 2;
    const f_o_sntbss_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_o_sntbss: U16 = U16 { bytes: f_o_sntbss_b };
    pos += 2;
    const f_o_x64flags_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_o_x64flags: U16 = U16 { bytes: f_o_x64flags_b };
    pos += 2;
    const f_o_resv3a_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_o_resv3a: U16 = U16 { bytes: f_o_resv3a_b };
    pos += 2;
    let f_o_resv3: [2]U32 = [U32 { bytes: [0, 0, 0, 0] }; 2];
    let f_o_resv3_i: usize = 0;
    while (f_o_resv3_i < 2) {
        const f_o_resv3_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
        f_o_resv3[f_o_resv3_i] = U32 { bytes: f_o_resv3_b };
        pos += 4;
        f_o_resv3_i += 1;
    }
    return XcoffAuxHeader64 {
        o_mflag: f_o_mflag,
        o_vstamp: f_o_vstamp,
        o_debugger: f_o_debugger,
        o_text_start: f_o_text_start,
        o_data_start: f_o_data_start,
        o_toc: f_o_toc,
        o_snentry: f_o_snentry,
        o_sntext: f_o_sntext,
        o_sndata: f_o_sndata,
        o_sntoc: f_o_sntoc,
        o_snloader: f_o_snloader,
        o_snbss: f_o_snbss,
        o_algntext: f_o_algntext,
        o_algndata: f_o_algndata,
        o_modtype: f_o_modtype,
        o_cpuflag: f_o_cpuflag,
        o_cputype: f_o_cputype,
        o_textpsize: f_o_textpsize,
        o_datapsize: f_o_datapsize,
        o_stackpsize: f_o_stackpsize,
        o_flags: f_o_flags,
        o_tsize: f_o_tsize,
        o_dsize: f_o_dsize,
        o_bsize: f_o_bsize,
        o_entry: f_o_entry,
        o_maxstack: f_o_maxstack,
        o_maxdata: f_o_maxdata,
        o_sntdata: f_o_sntdata,
        o_sntbss: f_o_sntbss,
        o_x64flags: f_o_x64flags,
        o_resv3a: f_o_resv3a,
        o_resv3: f_o_resv3,
    };
}

/// Encode a `XcoffAuxHeader64` (`120` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeXcoffAuxHeader64(out: *SliceWriter, v: XcoffAuxHeader64, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.o_mflag.bytes[0..2])?;
    out.writeBytes(v.o_vstamp.bytes[0..2])?;
    out.writeBytes(v.o_debugger.bytes[0..4])?;
    out.writeBytes(v.o_text_start.bytes[0..8])?;
    out.writeBytes(v.o_data_start.bytes[0..8])?;
    out.writeBytes(v.o_toc.bytes[0..8])?;
    out.writeBytes(v.o_snentry.bytes[0..2])?;
    out.writeBytes(v.o_sntext.bytes[0..2])?;
    out.writeBytes(v.o_sndata.bytes[0..2])?;
    out.writeBytes(v.o_sntoc.bytes[0..2])?;
    out.writeBytes(v.o_snloader.bytes[0..2])?;
    out.writeBytes(v.o_snbss.bytes[0..2])?;
    out.writeBytes(v.o_algntext.bytes[0..2])?;
    out.writeBytes(v.o_algndata.bytes[0..2])?;
    out.writeBytes(v.o_modtype.bytes[0..2])?;
    out.writeU8(v.o_cpuflag)?;
    out.writeU8(v.o_cputype)?;
    out.writeU8(v.o_textpsize)?;
    out.writeU8(v.o_datapsize)?;
    out.writeU8(v.o_stackpsize)?;
    out.writeU8(v.o_flags)?;
    out.writeBytes(v.o_tsize.bytes[0..8])?;
    out.writeBytes(v.o_dsize.bytes[0..8])?;
    out.writeBytes(v.o_bsize.bytes[0..8])?;
    out.writeBytes(v.o_entry.bytes[0..8])?;
    out.writeBytes(v.o_maxstack.bytes[0..8])?;
    out.writeBytes(v.o_maxdata.bytes[0..8])?;
    out.writeBytes(v.o_sntdata.bytes[0..2])?;
    out.writeBytes(v.o_sntbss.bytes[0..2])?;
    out.writeBytes(v.o_x64flags.bytes[0..2])?;
    out.writeBytes(v.o_resv3a.bytes[0..2])?;
    let e_o_resv3_i: usize = 0;
    while (e_o_resv3_i < 2) {
        out.writeBytes(v.o_resv3[e_o_resv3_i].bytes[0..4])?;
        e_o_resv3_i += 1;
    }
}

/// Decode a `XcoffSectionHeader32` (`40` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeXcoffSectionHeader32(data: []const u8, off: usize, endian: Endianness): ReadObjError!XcoffSectionHeader32 {
    if (off + 40 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    let f_s_name: [8]u8 = [0; 8];
    let f_s_name_i: usize = 0;
    while (f_s_name_i < 8) {
        f_s_name[f_s_name_i] = data[pos + f_s_name_i];
        f_s_name_i += 1;
    }
    pos += 8;
    const f_s_paddr_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_s_paddr: U32 = U32 { bytes: f_s_paddr_b };
    pos += 4;
    const f_s_vaddr_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_s_vaddr: U32 = U32 { bytes: f_s_vaddr_b };
    pos += 4;
    const f_s_size_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_s_size: U32 = U32 { bytes: f_s_size_b };
    pos += 4;
    const f_s_scnptr_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_s_scnptr: U32 = U32 { bytes: f_s_scnptr_b };
    pos += 4;
    const f_s_relptr_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_s_relptr: U32 = U32 { bytes: f_s_relptr_b };
    pos += 4;
    const f_s_lnnoptr_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_s_lnnoptr: U32 = U32 { bytes: f_s_lnnoptr_b };
    pos += 4;
    const f_s_nreloc_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_s_nreloc: U16 = U16 { bytes: f_s_nreloc_b };
    pos += 2;
    const f_s_nlnno_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_s_nlnno: U16 = U16 { bytes: f_s_nlnno_b };
    pos += 2;
    const f_s_flags_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_s_flags: U32 = U32 { bytes: f_s_flags_b };
    pos += 4;
    return XcoffSectionHeader32 {
        s_name: f_s_name,
        s_paddr: f_s_paddr,
        s_vaddr: f_s_vaddr,
        s_size: f_s_size,
        s_scnptr: f_s_scnptr,
        s_relptr: f_s_relptr,
        s_lnnoptr: f_s_lnnoptr,
        s_nreloc: f_s_nreloc,
        s_nlnno: f_s_nlnno,
        s_flags: f_s_flags,
    };
}

/// Encode a `XcoffSectionHeader32` (`40` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeXcoffSectionHeader32(out: *SliceWriter, v: XcoffSectionHeader32, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.s_name[0..8])?;
    out.writeBytes(v.s_paddr.bytes[0..4])?;
    out.writeBytes(v.s_vaddr.bytes[0..4])?;
    out.writeBytes(v.s_size.bytes[0..4])?;
    out.writeBytes(v.s_scnptr.bytes[0..4])?;
    out.writeBytes(v.s_relptr.bytes[0..4])?;
    out.writeBytes(v.s_lnnoptr.bytes[0..4])?;
    out.writeBytes(v.s_nreloc.bytes[0..2])?;
    out.writeBytes(v.s_nlnno.bytes[0..2])?;
    out.writeBytes(v.s_flags.bytes[0..4])?;
}

/// Decode a `XcoffSectionHeader64` (`72` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeXcoffSectionHeader64(data: []const u8, off: usize, endian: Endianness): ReadObjError!XcoffSectionHeader64 {
    if (off + 72 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    let f_s_name: [8]u8 = [0; 8];
    let f_s_name_i: usize = 0;
    while (f_s_name_i < 8) {
        f_s_name[f_s_name_i] = data[pos + f_s_name_i];
        f_s_name_i += 1;
    }
    pos += 8;
    const f_s_paddr_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_s_paddr: U64 = U64 { bytes: f_s_paddr_b };
    pos += 8;
    const f_s_vaddr_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_s_vaddr: U64 = U64 { bytes: f_s_vaddr_b };
    pos += 8;
    const f_s_size_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_s_size: U64 = U64 { bytes: f_s_size_b };
    pos += 8;
    const f_s_scnptr_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_s_scnptr: U64 = U64 { bytes: f_s_scnptr_b };
    pos += 8;
    const f_s_relptr_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_s_relptr: U64 = U64 { bytes: f_s_relptr_b };
    pos += 8;
    const f_s_lnnoptr_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_s_lnnoptr: U64 = U64 { bytes: f_s_lnnoptr_b };
    pos += 8;
    const f_s_nreloc_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_s_nreloc: U32 = U32 { bytes: f_s_nreloc_b };
    pos += 4;
    const f_s_nlnno_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_s_nlnno: U32 = U32 { bytes: f_s_nlnno_b };
    pos += 4;
    const f_s_flags_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_s_flags: U32 = U32 { bytes: f_s_flags_b };
    pos += 4;
    const f_s_reserve_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_s_reserve: U32 = U32 { bytes: f_s_reserve_b };
    pos += 4;
    return XcoffSectionHeader64 {
        s_name: f_s_name,
        s_paddr: f_s_paddr,
        s_vaddr: f_s_vaddr,
        s_size: f_s_size,
        s_scnptr: f_s_scnptr,
        s_relptr: f_s_relptr,
        s_lnnoptr: f_s_lnnoptr,
        s_nreloc: f_s_nreloc,
        s_nlnno: f_s_nlnno,
        s_flags: f_s_flags,
        s_reserve: f_s_reserve,
    };
}

/// Encode a `XcoffSectionHeader64` (`72` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeXcoffSectionHeader64(out: *SliceWriter, v: XcoffSectionHeader64, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.s_name[0..8])?;
    out.writeBytes(v.s_paddr.bytes[0..8])?;
    out.writeBytes(v.s_vaddr.bytes[0..8])?;
    out.writeBytes(v.s_size.bytes[0..8])?;
    out.writeBytes(v.s_scnptr.bytes[0..8])?;
    out.writeBytes(v.s_relptr.bytes[0..8])?;
    out.writeBytes(v.s_lnnoptr.bytes[0..8])?;
    out.writeBytes(v.s_nreloc.bytes[0..4])?;
    out.writeBytes(v.s_nlnno.bytes[0..4])?;
    out.writeBytes(v.s_flags.bytes[0..4])?;
    out.writeBytes(v.s_reserve.bytes[0..4])?;
}

/// Decode a `XcoffSymbolBytes` (`18` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeXcoffSymbolBytes(data: []const u8, off: usize, endian: Endianness): ReadObjError!XcoffSymbolBytes {
    if (off + 18 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    let f_value: [18]u8 = [0; 18];
    let f_value_i: usize = 0;
    while (f_value_i < 18) {
        f_value[f_value_i] = data[pos + f_value_i];
        f_value_i += 1;
    }
    pos += 18;
    return XcoffSymbolBytes {
        value: f_value,
    };
}

/// Encode a `XcoffSymbolBytes` (`18` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeXcoffSymbolBytes(out: *SliceWriter, v: XcoffSymbolBytes, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.value[0..18])?;
}

/// Decode a `XcoffSymbol32` (`18` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeXcoffSymbol32(data: []const u8, off: usize, endian: Endianness): ReadObjError!XcoffSymbol32 {
    if (off + 18 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    let f_n_name: [8]u8 = [0; 8];
    let f_n_name_i: usize = 0;
    while (f_n_name_i < 8) {
        f_n_name[f_n_name_i] = data[pos + f_n_name_i];
        f_n_name_i += 1;
    }
    pos += 8;
    const f_n_value_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_n_value: U32 = U32 { bytes: f_n_value_b };
    pos += 4;
    const f_n_scnum_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_n_scnum: I16 = I16 { bytes: f_n_scnum_b };
    pos += 2;
    const f_n_type_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_n_type: U16 = U16 { bytes: f_n_type_b };
    pos += 2;
    const f_n_sclass: u8 = data[pos];
    pos += 1;
    const f_n_numaux: u8 = data[pos];
    pos += 1;
    return XcoffSymbol32 {
        n_name: f_n_name,
        n_value: f_n_value,
        n_scnum: f_n_scnum,
        n_type: f_n_type,
        n_sclass: f_n_sclass,
        n_numaux: f_n_numaux,
    };
}

/// Encode a `XcoffSymbol32` (`18` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeXcoffSymbol32(out: *SliceWriter, v: XcoffSymbol32, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.n_name[0..8])?;
    out.writeBytes(v.n_value.bytes[0..4])?;
    out.writeBytes(v.n_scnum.bytes[0..2])?;
    out.writeBytes(v.n_type.bytes[0..2])?;
    out.writeU8(v.n_sclass)?;
    out.writeU8(v.n_numaux)?;
}

/// Decode a `XcoffSymbol64` (`18` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeXcoffSymbol64(data: []const u8, off: usize, endian: Endianness): ReadObjError!XcoffSymbol64 {
    if (off + 18 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_n_value_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_n_value: U64 = U64 { bytes: f_n_value_b };
    pos += 8;
    const f_n_offset_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_n_offset: U32 = U32 { bytes: f_n_offset_b };
    pos += 4;
    const f_n_scnum_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_n_scnum: I16 = I16 { bytes: f_n_scnum_b };
    pos += 2;
    const f_n_type_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_n_type: U16 = U16 { bytes: f_n_type_b };
    pos += 2;
    const f_n_sclass: u8 = data[pos];
    pos += 1;
    const f_n_numaux: u8 = data[pos];
    pos += 1;
    return XcoffSymbol64 {
        n_value: f_n_value,
        n_offset: f_n_offset,
        n_scnum: f_n_scnum,
        n_type: f_n_type,
        n_sclass: f_n_sclass,
        n_numaux: f_n_numaux,
    };
}

/// Encode a `XcoffSymbol64` (`18` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeXcoffSymbol64(out: *SliceWriter, v: XcoffSymbol64, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.n_value.bytes[0..8])?;
    out.writeBytes(v.n_offset.bytes[0..4])?;
    out.writeBytes(v.n_scnum.bytes[0..2])?;
    out.writeBytes(v.n_type.bytes[0..2])?;
    out.writeU8(v.n_sclass)?;
    out.writeU8(v.n_numaux)?;
}

/// Decode a `XcoffFileAux32` (`18` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeXcoffFileAux32(data: []const u8, off: usize, endian: Endianness): ReadObjError!XcoffFileAux32 {
    if (off + 18 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    let f_x_fname: [8]u8 = [0; 8];
    let f_x_fname_i: usize = 0;
    while (f_x_fname_i < 8) {
        f_x_fname[f_x_fname_i] = data[pos + f_x_fname_i];
        f_x_fname_i += 1;
    }
    pos += 8;
    let f_x_fpad: [6]u8 = [0; 6];
    let f_x_fpad_i: usize = 0;
    while (f_x_fpad_i < 6) {
        f_x_fpad[f_x_fpad_i] = data[pos + f_x_fpad_i];
        f_x_fpad_i += 1;
    }
    pos += 6;
    const f_x_ftype: u8 = data[pos];
    pos += 1;
    let f_x_freserve: [3]u8 = [0; 3];
    let f_x_freserve_i: usize = 0;
    while (f_x_freserve_i < 3) {
        f_x_freserve[f_x_freserve_i] = data[pos + f_x_freserve_i];
        f_x_freserve_i += 1;
    }
    pos += 3;
    return XcoffFileAux32 {
        x_fname: f_x_fname,
        x_fpad: f_x_fpad,
        x_ftype: f_x_ftype,
        x_freserve: f_x_freserve,
    };
}

/// Encode a `XcoffFileAux32` (`18` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeXcoffFileAux32(out: *SliceWriter, v: XcoffFileAux32, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.x_fname[0..8])?;
    out.writeBytes(v.x_fpad[0..6])?;
    out.writeU8(v.x_ftype)?;
    out.writeBytes(v.x_freserve[0..3])?;
}

/// Decode a `XcoffFileAux64` (`18` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeXcoffFileAux64(data: []const u8, off: usize, endian: Endianness): ReadObjError!XcoffFileAux64 {
    if (off + 18 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    let f_x_fname: [8]u8 = [0; 8];
    let f_x_fname_i: usize = 0;
    while (f_x_fname_i < 8) {
        f_x_fname[f_x_fname_i] = data[pos + f_x_fname_i];
        f_x_fname_i += 1;
    }
    pos += 8;
    let f_x_fpad: [6]u8 = [0; 6];
    let f_x_fpad_i: usize = 0;
    while (f_x_fpad_i < 6) {
        f_x_fpad[f_x_fpad_i] = data[pos + f_x_fpad_i];
        f_x_fpad_i += 1;
    }
    pos += 6;
    const f_x_ftype: u8 = data[pos];
    pos += 1;
    let f_x_freserve: [2]u8 = [0; 2];
    let f_x_freserve_i: usize = 0;
    while (f_x_freserve_i < 2) {
        f_x_freserve[f_x_freserve_i] = data[pos + f_x_freserve_i];
        f_x_freserve_i += 1;
    }
    pos += 2;
    const f_x_auxtype: u8 = data[pos];
    pos += 1;
    return XcoffFileAux64 {
        x_fname: f_x_fname,
        x_fpad: f_x_fpad,
        x_ftype: f_x_ftype,
        x_freserve: f_x_freserve,
        x_auxtype: f_x_auxtype,
    };
}

/// Encode a `XcoffFileAux64` (`18` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeXcoffFileAux64(out: *SliceWriter, v: XcoffFileAux64, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.x_fname[0..8])?;
    out.writeBytes(v.x_fpad[0..6])?;
    out.writeU8(v.x_ftype)?;
    out.writeBytes(v.x_freserve[0..2])?;
    out.writeU8(v.x_auxtype)?;
}

/// Decode a `XcoffCsectAux32` (`18` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeXcoffCsectAux32(data: []const u8, off: usize, endian: Endianness): ReadObjError!XcoffCsectAux32 {
    if (off + 18 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_x_scnlen_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_x_scnlen: U32 = U32 { bytes: f_x_scnlen_b };
    pos += 4;
    const f_x_parmhash_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_x_parmhash: U32 = U32 { bytes: f_x_parmhash_b };
    pos += 4;
    const f_x_snhash_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_x_snhash: U16 = U16 { bytes: f_x_snhash_b };
    pos += 2;
    const f_x_smtyp: u8 = data[pos];
    pos += 1;
    const f_x_smclas: u8 = data[pos];
    pos += 1;
    const f_x_stab_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_x_stab: U32 = U32 { bytes: f_x_stab_b };
    pos += 4;
    const f_x_snstab_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_x_snstab: U16 = U16 { bytes: f_x_snstab_b };
    pos += 2;
    return XcoffCsectAux32 {
        x_scnlen: f_x_scnlen,
        x_parmhash: f_x_parmhash,
        x_snhash: f_x_snhash,
        x_smtyp: f_x_smtyp,
        x_smclas: f_x_smclas,
        x_stab: f_x_stab,
        x_snstab: f_x_snstab,
    };
}

/// Encode a `XcoffCsectAux32` (`18` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeXcoffCsectAux32(out: *SliceWriter, v: XcoffCsectAux32, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.x_scnlen.bytes[0..4])?;
    out.writeBytes(v.x_parmhash.bytes[0..4])?;
    out.writeBytes(v.x_snhash.bytes[0..2])?;
    out.writeU8(v.x_smtyp)?;
    out.writeU8(v.x_smclas)?;
    out.writeBytes(v.x_stab.bytes[0..4])?;
    out.writeBytes(v.x_snstab.bytes[0..2])?;
}

/// Decode a `XcoffCsectAux64` (`18` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeXcoffCsectAux64(data: []const u8, off: usize, endian: Endianness): ReadObjError!XcoffCsectAux64 {
    if (off + 18 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_x_scnlen_lo_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_x_scnlen_lo: U32 = U32 { bytes: f_x_scnlen_lo_b };
    pos += 4;
    const f_x_parmhash_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_x_parmhash: U32 = U32 { bytes: f_x_parmhash_b };
    pos += 4;
    const f_x_snhash_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_x_snhash: U16 = U16 { bytes: f_x_snhash_b };
    pos += 2;
    const f_x_smtyp: u8 = data[pos];
    pos += 1;
    const f_x_smclas: u8 = data[pos];
    pos += 1;
    const f_x_scnlen_hi_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_x_scnlen_hi: U32 = U32 { bytes: f_x_scnlen_hi_b };
    pos += 4;
    const f_pad: u8 = data[pos];
    pos += 1;
    const f_x_auxtype: u8 = data[pos];
    pos += 1;
    return XcoffCsectAux64 {
        x_scnlen_lo: f_x_scnlen_lo,
        x_parmhash: f_x_parmhash,
        x_snhash: f_x_snhash,
        x_smtyp: f_x_smtyp,
        x_smclas: f_x_smclas,
        x_scnlen_hi: f_x_scnlen_hi,
        pad: f_pad,
        x_auxtype: f_x_auxtype,
    };
}

/// Encode a `XcoffCsectAux64` (`18` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeXcoffCsectAux64(out: *SliceWriter, v: XcoffCsectAux64, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.x_scnlen_lo.bytes[0..4])?;
    out.writeBytes(v.x_parmhash.bytes[0..4])?;
    out.writeBytes(v.x_snhash.bytes[0..2])?;
    out.writeU8(v.x_smtyp)?;
    out.writeU8(v.x_smclas)?;
    out.writeBytes(v.x_scnlen_hi.bytes[0..4])?;
    out.writeU8(v.pad)?;
    out.writeU8(v.x_auxtype)?;
}

/// Decode a `XcoffFunAux32` (`18` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeXcoffFunAux32(data: []const u8, off: usize, endian: Endianness): ReadObjError!XcoffFunAux32 {
    if (off + 18 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_x_exptr_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_x_exptr: U32 = U32 { bytes: f_x_exptr_b };
    pos += 4;
    const f_x_fsize_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_x_fsize: U32 = U32 { bytes: f_x_fsize_b };
    pos += 4;
    const f_x_lnnoptr_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_x_lnnoptr: U32 = U32 { bytes: f_x_lnnoptr_b };
    pos += 4;
    const f_x_endndx_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_x_endndx: U32 = U32 { bytes: f_x_endndx_b };
    pos += 4;
    const f_pad_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_pad: U16 = U16 { bytes: f_pad_b };
    pos += 2;
    return XcoffFunAux32 {
        x_exptr: f_x_exptr,
        x_fsize: f_x_fsize,
        x_lnnoptr: f_x_lnnoptr,
        x_endndx: f_x_endndx,
        pad: f_pad,
    };
}

/// Encode a `XcoffFunAux32` (`18` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeXcoffFunAux32(out: *SliceWriter, v: XcoffFunAux32, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.x_exptr.bytes[0..4])?;
    out.writeBytes(v.x_fsize.bytes[0..4])?;
    out.writeBytes(v.x_lnnoptr.bytes[0..4])?;
    out.writeBytes(v.x_endndx.bytes[0..4])?;
    out.writeBytes(v.pad.bytes[0..2])?;
}

/// Decode a `XcoffFunAux64` (`18` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeXcoffFunAux64(data: []const u8, off: usize, endian: Endianness): ReadObjError!XcoffFunAux64 {
    if (off + 18 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_x_lnnoptr_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_x_lnnoptr: U64 = U64 { bytes: f_x_lnnoptr_b };
    pos += 8;
    const f_x_fsize_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_x_fsize: U32 = U32 { bytes: f_x_fsize_b };
    pos += 4;
    const f_x_endndx_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_x_endndx: U32 = U32 { bytes: f_x_endndx_b };
    pos += 4;
    const f_pad: u8 = data[pos];
    pos += 1;
    const f_x_auxtype: u8 = data[pos];
    pos += 1;
    return XcoffFunAux64 {
        x_lnnoptr: f_x_lnnoptr,
        x_fsize: f_x_fsize,
        x_endndx: f_x_endndx,
        pad: f_pad,
        x_auxtype: f_x_auxtype,
    };
}

/// Encode a `XcoffFunAux64` (`18` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeXcoffFunAux64(out: *SliceWriter, v: XcoffFunAux64, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.x_lnnoptr.bytes[0..8])?;
    out.writeBytes(v.x_fsize.bytes[0..4])?;
    out.writeBytes(v.x_endndx.bytes[0..4])?;
    out.writeU8(v.pad)?;
    out.writeU8(v.x_auxtype)?;
}

/// Decode a `XcoffExpAux` (`18` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeXcoffExpAux(data: []const u8, off: usize, endian: Endianness): ReadObjError!XcoffExpAux {
    if (off + 18 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_x_exptr_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_x_exptr: U64 = U64 { bytes: f_x_exptr_b };
    pos += 8;
    const f_x_fsize_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_x_fsize: U32 = U32 { bytes: f_x_fsize_b };
    pos += 4;
    const f_x_endndx_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_x_endndx: U32 = U32 { bytes: f_x_endndx_b };
    pos += 4;
    const f_pad: u8 = data[pos];
    pos += 1;
    const f_x_auxtype: u8 = data[pos];
    pos += 1;
    return XcoffExpAux {
        x_exptr: f_x_exptr,
        x_fsize: f_x_fsize,
        x_endndx: f_x_endndx,
        pad: f_pad,
        x_auxtype: f_x_auxtype,
    };
}

/// Encode a `XcoffExpAux` (`18` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeXcoffExpAux(out: *SliceWriter, v: XcoffExpAux, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.x_exptr.bytes[0..8])?;
    out.writeBytes(v.x_fsize.bytes[0..4])?;
    out.writeBytes(v.x_endndx.bytes[0..4])?;
    out.writeU8(v.pad)?;
    out.writeU8(v.x_auxtype)?;
}

/// Decode a `XcoffBlockAux32` (`18` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeXcoffBlockAux32(data: []const u8, off: usize, endian: Endianness): ReadObjError!XcoffBlockAux32 {
    if (off + 18 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    let f_pad: [2]u8 = [0; 2];
    let f_pad_i: usize = 0;
    while (f_pad_i < 2) {
        f_pad[f_pad_i] = data[pos + f_pad_i];
        f_pad_i += 1;
    }
    pos += 2;
    const f_x_lnnohi_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_x_lnnohi: U16 = U16 { bytes: f_x_lnnohi_b };
    pos += 2;
    const f_x_lnnolo_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_x_lnnolo: U16 = U16 { bytes: f_x_lnnolo_b };
    pos += 2;
    let f_pad2: [12]u8 = [0; 12];
    let f_pad2_i: usize = 0;
    while (f_pad2_i < 12) {
        f_pad2[f_pad2_i] = data[pos + f_pad2_i];
        f_pad2_i += 1;
    }
    pos += 12;
    return XcoffBlockAux32 {
        pad: f_pad,
        x_lnnohi: f_x_lnnohi,
        x_lnnolo: f_x_lnnolo,
        pad2: f_pad2,
    };
}

/// Encode a `XcoffBlockAux32` (`18` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeXcoffBlockAux32(out: *SliceWriter, v: XcoffBlockAux32, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.pad[0..2])?;
    out.writeBytes(v.x_lnnohi.bytes[0..2])?;
    out.writeBytes(v.x_lnnolo.bytes[0..2])?;
    out.writeBytes(v.pad2[0..12])?;
}

/// Decode a `XcoffBlockAux64` (`18` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeXcoffBlockAux64(data: []const u8, off: usize, endian: Endianness): ReadObjError!XcoffBlockAux64 {
    if (off + 18 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_x_lnno_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_x_lnno: U32 = U32 { bytes: f_x_lnno_b };
    pos += 4;
    let f_pad: [13]u8 = [0; 13];
    let f_pad_i: usize = 0;
    while (f_pad_i < 13) {
        f_pad[f_pad_i] = data[pos + f_pad_i];
        f_pad_i += 1;
    }
    pos += 13;
    const f_x_auxtype: u8 = data[pos];
    pos += 1;
    return XcoffBlockAux64 {
        x_lnno: f_x_lnno,
        pad: f_pad,
        x_auxtype: f_x_auxtype,
    };
}

/// Encode a `XcoffBlockAux64` (`18` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeXcoffBlockAux64(out: *SliceWriter, v: XcoffBlockAux64, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.x_lnno.bytes[0..4])?;
    out.writeBytes(v.pad[0..13])?;
    out.writeU8(v.x_auxtype)?;
}

/// Decode a `XcoffStatAux` (`18` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeXcoffStatAux(data: []const u8, off: usize, endian: Endianness): ReadObjError!XcoffStatAux {
    if (off + 18 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_x_scnlen_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_x_scnlen: U32 = U32 { bytes: f_x_scnlen_b };
    pos += 4;
    const f_x_nreloc_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_x_nreloc: U16 = U16 { bytes: f_x_nreloc_b };
    pos += 2;
    const f_x_nlinno_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_x_nlinno: U16 = U16 { bytes: f_x_nlinno_b };
    pos += 2;
    let f_pad: [10]u8 = [0; 10];
    let f_pad_i: usize = 0;
    while (f_pad_i < 10) {
        f_pad[f_pad_i] = data[pos + f_pad_i];
        f_pad_i += 1;
    }
    pos += 10;
    return XcoffStatAux {
        x_scnlen: f_x_scnlen,
        x_nreloc: f_x_nreloc,
        x_nlinno: f_x_nlinno,
        pad: f_pad,
    };
}

/// Encode a `XcoffStatAux` (`18` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeXcoffStatAux(out: *SliceWriter, v: XcoffStatAux, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.x_scnlen.bytes[0..4])?;
    out.writeBytes(v.x_nreloc.bytes[0..2])?;
    out.writeBytes(v.x_nlinno.bytes[0..2])?;
    out.writeBytes(v.pad[0..10])?;
}

/// Decode a `XcoffDwarfAux32` (`18` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeXcoffDwarfAux32(data: []const u8, off: usize, endian: Endianness): ReadObjError!XcoffDwarfAux32 {
    if (off + 18 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_x_scnlen_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_x_scnlen: U32 = U32 { bytes: f_x_scnlen_b };
    pos += 4;
    let f_pad: [4]u8 = [0; 4];
    let f_pad_i: usize = 0;
    while (f_pad_i < 4) {
        f_pad[f_pad_i] = data[pos + f_pad_i];
        f_pad_i += 1;
    }
    pos += 4;
    const f_x_nreloc_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_x_nreloc: U32 = U32 { bytes: f_x_nreloc_b };
    pos += 4;
    let f_pad2: [6]u8 = [0; 6];
    let f_pad2_i: usize = 0;
    while (f_pad2_i < 6) {
        f_pad2[f_pad2_i] = data[pos + f_pad2_i];
        f_pad2_i += 1;
    }
    pos += 6;
    return XcoffDwarfAux32 {
        x_scnlen: f_x_scnlen,
        pad: f_pad,
        x_nreloc: f_x_nreloc,
        pad2: f_pad2,
    };
}

/// Encode a `XcoffDwarfAux32` (`18` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeXcoffDwarfAux32(out: *SliceWriter, v: XcoffDwarfAux32, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.x_scnlen.bytes[0..4])?;
    out.writeBytes(v.pad[0..4])?;
    out.writeBytes(v.x_nreloc.bytes[0..4])?;
    out.writeBytes(v.pad2[0..6])?;
}

/// Decode a `XcoffDwarfAux64` (`18` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeXcoffDwarfAux64(data: []const u8, off: usize, endian: Endianness): ReadObjError!XcoffDwarfAux64 {
    if (off + 18 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_x_scnlen_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_x_scnlen: U64 = U64 { bytes: f_x_scnlen_b };
    pos += 8;
    const f_x_nreloc_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_x_nreloc: U64 = U64 { bytes: f_x_nreloc_b };
    pos += 8;
    const f_pad: u8 = data[pos];
    pos += 1;
    const f_x_auxtype: u8 = data[pos];
    pos += 1;
    return XcoffDwarfAux64 {
        x_scnlen: f_x_scnlen,
        x_nreloc: f_x_nreloc,
        pad: f_pad,
        x_auxtype: f_x_auxtype,
    };
}

/// Encode a `XcoffDwarfAux64` (`18` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeXcoffDwarfAux64(out: *SliceWriter, v: XcoffDwarfAux64, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.x_scnlen.bytes[0..8])?;
    out.writeBytes(v.x_nreloc.bytes[0..8])?;
    out.writeU8(v.pad)?;
    out.writeU8(v.x_auxtype)?;
}
