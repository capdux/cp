// Source: crates.io/object (https://github.com/gimli-rs/object)
// Safe binary decode/encode codecs for PE format structures (part 1).

import { Endianness } from "./common.cp";
import { U16, U32, U64, I16, I32, I64, U16Bytes, U32Bytes, U64Bytes, I16Bytes, I32Bytes, I64Bytes } from "./endian.cp";
import { ReadObjError } from "./read/mod.cp";
import { SliceWriter, WriteObjError } from "./write/mod.cp";
import { ImageDosHeader, ImageOs2Header, ImageVxdHeader, MaskedRichHeaderEntry, ImageFileHeader, ImageDataDirectory, ImageOptionalHeader32, ImageRomOptionalHeader, ImageOptionalHeader64, ImageNtHeaders64, ImageNtHeaders32, ImageRomHeaders, Guid, AnonObjectHeader, AnonObjectHeaderV2, AnonObjectHeaderBigobj, ImageSectionHeader, ImageSymbol, ImageSymbolBytes, ImageSymbolEx, ImageSymbolExBytes, ImageAuxSymbolTokenDef, ImageAuxSymbolFunction, ImageAuxSymbolFunctionBeginEnd, ImageAuxSymbolWeak, ImageAuxSymbolSection, ImageAuxSymbolCrc, ImageRelocation, ImageLinenumber, ImageBaseRelocation, ImageArchiveMemberHeader, ImageExportDirectory, ImageImportByName, ImageThunkData64, ImageThunkData32, ImageTlsDirectory64, ImageTlsDirectory32, ImageImportDescriptor, ImageBoundImportDescriptor, ImageBoundForwarderRef, ImageDelayloadDescriptor, ImageResourceDirectory, ImageResourceDirectoryEntry, ImageResourceDirectoryString, ImageResourceDirStringU, ImageResourceDataEntry, ImageLoadConfigCodeIntegrity, ImageDynamicRelocationTable, ImageDynamicRelocation32, ImageDynamicRelocation64, ImageDynamicRelocation32V2, ImageDynamicRelocation64V2, ImagePrologueDynamicRelocationHeader, ImageEpilogueDynamicRelocationHeader, ImageImportControlTransferDynamicRelocation, ImageIndirControlTransferDynamicRelocation, ImageSwitchtableBranchDynamicRelocation, ImageLoadConfigDirectory32, ImageLoadConfigDirectory64, ImageHotPatchInfo, ImageHotPatchBase, ImageHotPatchHashes, ImageCeRuntimeFunctionEntry, ImageArmRuntimeFunctionEntry, ImageArm64RuntimeFunctionEntry, ImageAlpha64RuntimeFunctionEntry, ImageAlphaRuntimeFunctionEntry, ImageRuntimeFunctionEntry, ImageEnclaveConfig32, ImageEnclaveConfig64, ImageEnclaveImport, ImageDebugDirectory, ImageCoffSymbolsHeader, FpoData, ImageDebugMisc, ImageFunctionEntry, ImageFunctionEntry64, ImageSeparateDebugHeader, NonPagedDebugInfo, ImageArchitectureHeader, ImageArchitectureEntry, ImportObjectHeader, ImageCor20Header } from "./pe_struct_1.cp";

const FEATURE_OBJECT_CODEC: bool = true;

/// Decode a `ImageDosHeader` (`64` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageDosHeader(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageDosHeader {
    if (off + 64 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_e_magic_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_e_magic: U16 = U16 { bytes: f_e_magic_b };
    pos += 2;
    const f_e_cblp_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_e_cblp: U16 = U16 { bytes: f_e_cblp_b };
    pos += 2;
    const f_e_cp_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_e_cp: U16 = U16 { bytes: f_e_cp_b };
    pos += 2;
    const f_e_crlc_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_e_crlc: U16 = U16 { bytes: f_e_crlc_b };
    pos += 2;
    const f_e_cparhdr_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_e_cparhdr: U16 = U16 { bytes: f_e_cparhdr_b };
    pos += 2;
    const f_e_minalloc_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_e_minalloc: U16 = U16 { bytes: f_e_minalloc_b };
    pos += 2;
    const f_e_maxalloc_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_e_maxalloc: U16 = U16 { bytes: f_e_maxalloc_b };
    pos += 2;
    const f_e_ss_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_e_ss: U16 = U16 { bytes: f_e_ss_b };
    pos += 2;
    const f_e_sp_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_e_sp: U16 = U16 { bytes: f_e_sp_b };
    pos += 2;
    const f_e_csum_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_e_csum: U16 = U16 { bytes: f_e_csum_b };
    pos += 2;
    const f_e_ip_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_e_ip: U16 = U16 { bytes: f_e_ip_b };
    pos += 2;
    const f_e_cs_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_e_cs: U16 = U16 { bytes: f_e_cs_b };
    pos += 2;
    const f_e_lfarlc_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_e_lfarlc: U16 = U16 { bytes: f_e_lfarlc_b };
    pos += 2;
    const f_e_ovno_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_e_ovno: U16 = U16 { bytes: f_e_ovno_b };
    pos += 2;
    let f_e_res: [4]U16 = [U16 { bytes: [0, 0] }; 4];
    let f_e_res_i: usize = 0;
    while (f_e_res_i < 4) {
        const f_e_res_b: [2]u8 = [data[pos + 0], data[pos + 1]];
        f_e_res[f_e_res_i] = U16 { bytes: f_e_res_b };
        pos += 2;
        f_e_res_i += 1;
    }
    const f_e_oemid_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_e_oemid: U16 = U16 { bytes: f_e_oemid_b };
    pos += 2;
    const f_e_oeminfo_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_e_oeminfo: U16 = U16 { bytes: f_e_oeminfo_b };
    pos += 2;
    let f_e_res2: [10]U16 = [U16 { bytes: [0, 0] }; 10];
    let f_e_res2_i: usize = 0;
    while (f_e_res2_i < 10) {
        const f_e_res2_b: [2]u8 = [data[pos + 0], data[pos + 1]];
        f_e_res2[f_e_res2_i] = U16 { bytes: f_e_res2_b };
        pos += 2;
        f_e_res2_i += 1;
    }
    const f_e_lfanew_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e_lfanew: U32 = U32 { bytes: f_e_lfanew_b };
    pos += 4;
    return ImageDosHeader {
        e_magic: f_e_magic,
        e_cblp: f_e_cblp,
        e_cp: f_e_cp,
        e_crlc: f_e_crlc,
        e_cparhdr: f_e_cparhdr,
        e_minalloc: f_e_minalloc,
        e_maxalloc: f_e_maxalloc,
        e_ss: f_e_ss,
        e_sp: f_e_sp,
        e_csum: f_e_csum,
        e_ip: f_e_ip,
        e_cs: f_e_cs,
        e_lfarlc: f_e_lfarlc,
        e_ovno: f_e_ovno,
        e_res: f_e_res,
        e_oemid: f_e_oemid,
        e_oeminfo: f_e_oeminfo,
        e_res2: f_e_res2,
        e_lfanew: f_e_lfanew,
    };
}

/// Encode a `ImageDosHeader` (`64` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageDosHeader(out: *SliceWriter, v: ImageDosHeader, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.e_magic.bytes[0..2])?;
    out.writeBytes(v.e_cblp.bytes[0..2])?;
    out.writeBytes(v.e_cp.bytes[0..2])?;
    out.writeBytes(v.e_crlc.bytes[0..2])?;
    out.writeBytes(v.e_cparhdr.bytes[0..2])?;
    out.writeBytes(v.e_minalloc.bytes[0..2])?;
    out.writeBytes(v.e_maxalloc.bytes[0..2])?;
    out.writeBytes(v.e_ss.bytes[0..2])?;
    out.writeBytes(v.e_sp.bytes[0..2])?;
    out.writeBytes(v.e_csum.bytes[0..2])?;
    out.writeBytes(v.e_ip.bytes[0..2])?;
    out.writeBytes(v.e_cs.bytes[0..2])?;
    out.writeBytes(v.e_lfarlc.bytes[0..2])?;
    out.writeBytes(v.e_ovno.bytes[0..2])?;
    let e_e_res_i: usize = 0;
    while (e_e_res_i < 4) {
        out.writeBytes(v.e_res[e_e_res_i].bytes[0..2])?;
        e_e_res_i += 1;
    }
    out.writeBytes(v.e_oemid.bytes[0..2])?;
    out.writeBytes(v.e_oeminfo.bytes[0..2])?;
    let e_e_res2_i: usize = 0;
    while (e_e_res2_i < 10) {
        out.writeBytes(v.e_res2[e_e_res2_i].bytes[0..2])?;
        e_e_res2_i += 1;
    }
    out.writeBytes(v.e_lfanew.bytes[0..4])?;
}

/// Decode a `ImageOs2Header` (`64` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageOs2Header(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageOs2Header {
    if (off + 64 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_ne_magic_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_ne_magic: U16 = U16 { bytes: f_ne_magic_b };
    pos += 2;
    const f_ne_ver: i8 = data[pos] as i8;
    pos += 1;
    const f_ne_rev: i8 = data[pos] as i8;
    pos += 1;
    const f_ne_enttab_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_ne_enttab: U16 = U16 { bytes: f_ne_enttab_b };
    pos += 2;
    const f_ne_cbenttab_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_ne_cbenttab: U16 = U16 { bytes: f_ne_cbenttab_b };
    pos += 2;
    const f_ne_crc_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_ne_crc: I32 = I32 { bytes: f_ne_crc_b };
    pos += 4;
    const f_ne_flags_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_ne_flags: U16 = U16 { bytes: f_ne_flags_b };
    pos += 2;
    const f_ne_autodata_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_ne_autodata: U16 = U16 { bytes: f_ne_autodata_b };
    pos += 2;
    const f_ne_heap_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_ne_heap: U16 = U16 { bytes: f_ne_heap_b };
    pos += 2;
    const f_ne_stack_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_ne_stack: U16 = U16 { bytes: f_ne_stack_b };
    pos += 2;
    const f_ne_csip_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_ne_csip: I32 = I32 { bytes: f_ne_csip_b };
    pos += 4;
    const f_ne_sssp_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_ne_sssp: I32 = I32 { bytes: f_ne_sssp_b };
    pos += 4;
    const f_ne_cseg_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_ne_cseg: U16 = U16 { bytes: f_ne_cseg_b };
    pos += 2;
    const f_ne_cmod_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_ne_cmod: U16 = U16 { bytes: f_ne_cmod_b };
    pos += 2;
    const f_ne_cbnrestab_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_ne_cbnrestab: U16 = U16 { bytes: f_ne_cbnrestab_b };
    pos += 2;
    const f_ne_segtab_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_ne_segtab: U16 = U16 { bytes: f_ne_segtab_b };
    pos += 2;
    const f_ne_rsrctab_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_ne_rsrctab: U16 = U16 { bytes: f_ne_rsrctab_b };
    pos += 2;
    const f_ne_restab_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_ne_restab: U16 = U16 { bytes: f_ne_restab_b };
    pos += 2;
    const f_ne_modtab_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_ne_modtab: U16 = U16 { bytes: f_ne_modtab_b };
    pos += 2;
    const f_ne_imptab_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_ne_imptab: U16 = U16 { bytes: f_ne_imptab_b };
    pos += 2;
    const f_ne_nrestab_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_ne_nrestab: I32 = I32 { bytes: f_ne_nrestab_b };
    pos += 4;
    const f_ne_cmovent_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_ne_cmovent: U16 = U16 { bytes: f_ne_cmovent_b };
    pos += 2;
    const f_ne_align_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_ne_align: U16 = U16 { bytes: f_ne_align_b };
    pos += 2;
    const f_ne_cres_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_ne_cres: U16 = U16 { bytes: f_ne_cres_b };
    pos += 2;
    const f_ne_exetyp: u8 = data[pos];
    pos += 1;
    const f_ne_flagsothers: u8 = data[pos];
    pos += 1;
    const f_ne_pretthunks_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_ne_pretthunks: U16 = U16 { bytes: f_ne_pretthunks_b };
    pos += 2;
    const f_ne_psegrefbytes_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_ne_psegrefbytes: U16 = U16 { bytes: f_ne_psegrefbytes_b };
    pos += 2;
    const f_ne_swaparea_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_ne_swaparea: U16 = U16 { bytes: f_ne_swaparea_b };
    pos += 2;
    const f_ne_expver_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_ne_expver: U16 = U16 { bytes: f_ne_expver_b };
    pos += 2;
    return ImageOs2Header {
        ne_magic: f_ne_magic,
        ne_ver: f_ne_ver,
        ne_rev: f_ne_rev,
        ne_enttab: f_ne_enttab,
        ne_cbenttab: f_ne_cbenttab,
        ne_crc: f_ne_crc,
        ne_flags: f_ne_flags,
        ne_autodata: f_ne_autodata,
        ne_heap: f_ne_heap,
        ne_stack: f_ne_stack,
        ne_csip: f_ne_csip,
        ne_sssp: f_ne_sssp,
        ne_cseg: f_ne_cseg,
        ne_cmod: f_ne_cmod,
        ne_cbnrestab: f_ne_cbnrestab,
        ne_segtab: f_ne_segtab,
        ne_rsrctab: f_ne_rsrctab,
        ne_restab: f_ne_restab,
        ne_modtab: f_ne_modtab,
        ne_imptab: f_ne_imptab,
        ne_nrestab: f_ne_nrestab,
        ne_cmovent: f_ne_cmovent,
        ne_align: f_ne_align,
        ne_cres: f_ne_cres,
        ne_exetyp: f_ne_exetyp,
        ne_flagsothers: f_ne_flagsothers,
        ne_pretthunks: f_ne_pretthunks,
        ne_psegrefbytes: f_ne_psegrefbytes,
        ne_swaparea: f_ne_swaparea,
        ne_expver: f_ne_expver,
    };
}

/// Encode a `ImageOs2Header` (`64` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageOs2Header(out: *SliceWriter, v: ImageOs2Header, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.ne_magic.bytes[0..2])?;
    out.writeU8(v.ne_ver as u8)?;
    out.writeU8(v.ne_rev as u8)?;
    out.writeBytes(v.ne_enttab.bytes[0..2])?;
    out.writeBytes(v.ne_cbenttab.bytes[0..2])?;
    out.writeBytes(v.ne_crc.bytes[0..4])?;
    out.writeBytes(v.ne_flags.bytes[0..2])?;
    out.writeBytes(v.ne_autodata.bytes[0..2])?;
    out.writeBytes(v.ne_heap.bytes[0..2])?;
    out.writeBytes(v.ne_stack.bytes[0..2])?;
    out.writeBytes(v.ne_csip.bytes[0..4])?;
    out.writeBytes(v.ne_sssp.bytes[0..4])?;
    out.writeBytes(v.ne_cseg.bytes[0..2])?;
    out.writeBytes(v.ne_cmod.bytes[0..2])?;
    out.writeBytes(v.ne_cbnrestab.bytes[0..2])?;
    out.writeBytes(v.ne_segtab.bytes[0..2])?;
    out.writeBytes(v.ne_rsrctab.bytes[0..2])?;
    out.writeBytes(v.ne_restab.bytes[0..2])?;
    out.writeBytes(v.ne_modtab.bytes[0..2])?;
    out.writeBytes(v.ne_imptab.bytes[0..2])?;
    out.writeBytes(v.ne_nrestab.bytes[0..4])?;
    out.writeBytes(v.ne_cmovent.bytes[0..2])?;
    out.writeBytes(v.ne_align.bytes[0..2])?;
    out.writeBytes(v.ne_cres.bytes[0..2])?;
    out.writeU8(v.ne_exetyp)?;
    out.writeU8(v.ne_flagsothers)?;
    out.writeBytes(v.ne_pretthunks.bytes[0..2])?;
    out.writeBytes(v.ne_psegrefbytes.bytes[0..2])?;
    out.writeBytes(v.ne_swaparea.bytes[0..2])?;
    out.writeBytes(v.ne_expver.bytes[0..2])?;
}

/// Decode a `ImageVxdHeader` (`196` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageVxdHeader(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageVxdHeader {
    if (off + 196 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_e32_magic_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_e32_magic: U16 = U16 { bytes: f_e32_magic_b };
    pos += 2;
    const f_e32_border: u8 = data[pos];
    pos += 1;
    const f_e32_worder: u8 = data[pos];
    pos += 1;
    const f_e32_level_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e32_level: U32 = U32 { bytes: f_e32_level_b };
    pos += 4;
    const f_e32_cpu_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_e32_cpu: U16 = U16 { bytes: f_e32_cpu_b };
    pos += 2;
    const f_e32_os_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_e32_os: U16 = U16 { bytes: f_e32_os_b };
    pos += 2;
    const f_e32_ver_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e32_ver: U32 = U32 { bytes: f_e32_ver_b };
    pos += 4;
    const f_e32_mflags_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e32_mflags: U32 = U32 { bytes: f_e32_mflags_b };
    pos += 4;
    const f_e32_mpages_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e32_mpages: U32 = U32 { bytes: f_e32_mpages_b };
    pos += 4;
    const f_e32_startobj_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e32_startobj: U32 = U32 { bytes: f_e32_startobj_b };
    pos += 4;
    const f_e32_eip_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e32_eip: U32 = U32 { bytes: f_e32_eip_b };
    pos += 4;
    const f_e32_stackobj_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e32_stackobj: U32 = U32 { bytes: f_e32_stackobj_b };
    pos += 4;
    const f_e32_esp_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e32_esp: U32 = U32 { bytes: f_e32_esp_b };
    pos += 4;
    const f_e32_pagesize_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e32_pagesize: U32 = U32 { bytes: f_e32_pagesize_b };
    pos += 4;
    const f_e32_lastpagesize_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e32_lastpagesize: U32 = U32 { bytes: f_e32_lastpagesize_b };
    pos += 4;
    const f_e32_fixupsize_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e32_fixupsize: U32 = U32 { bytes: f_e32_fixupsize_b };
    pos += 4;
    const f_e32_fixupsum_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e32_fixupsum: U32 = U32 { bytes: f_e32_fixupsum_b };
    pos += 4;
    const f_e32_ldrsize_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e32_ldrsize: U32 = U32 { bytes: f_e32_ldrsize_b };
    pos += 4;
    const f_e32_ldrsum_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e32_ldrsum: U32 = U32 { bytes: f_e32_ldrsum_b };
    pos += 4;
    const f_e32_objtab_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e32_objtab: U32 = U32 { bytes: f_e32_objtab_b };
    pos += 4;
    const f_e32_objcnt_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e32_objcnt: U32 = U32 { bytes: f_e32_objcnt_b };
    pos += 4;
    const f_e32_objmap_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e32_objmap: U32 = U32 { bytes: f_e32_objmap_b };
    pos += 4;
    const f_e32_itermap_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e32_itermap: U32 = U32 { bytes: f_e32_itermap_b };
    pos += 4;
    const f_e32_rsrctab_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e32_rsrctab: U32 = U32 { bytes: f_e32_rsrctab_b };
    pos += 4;
    const f_e32_rsrccnt_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e32_rsrccnt: U32 = U32 { bytes: f_e32_rsrccnt_b };
    pos += 4;
    const f_e32_restab_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e32_restab: U32 = U32 { bytes: f_e32_restab_b };
    pos += 4;
    const f_e32_enttab_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e32_enttab: U32 = U32 { bytes: f_e32_enttab_b };
    pos += 4;
    const f_e32_dirtab_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e32_dirtab: U32 = U32 { bytes: f_e32_dirtab_b };
    pos += 4;
    const f_e32_dircnt_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e32_dircnt: U32 = U32 { bytes: f_e32_dircnt_b };
    pos += 4;
    const f_e32_fpagetab_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e32_fpagetab: U32 = U32 { bytes: f_e32_fpagetab_b };
    pos += 4;
    const f_e32_frectab_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e32_frectab: U32 = U32 { bytes: f_e32_frectab_b };
    pos += 4;
    const f_e32_impmod_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e32_impmod: U32 = U32 { bytes: f_e32_impmod_b };
    pos += 4;
    const f_e32_impmodcnt_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e32_impmodcnt: U32 = U32 { bytes: f_e32_impmodcnt_b };
    pos += 4;
    const f_e32_impproc_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e32_impproc: U32 = U32 { bytes: f_e32_impproc_b };
    pos += 4;
    const f_e32_pagesum_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e32_pagesum: U32 = U32 { bytes: f_e32_pagesum_b };
    pos += 4;
    const f_e32_datapage_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e32_datapage: U32 = U32 { bytes: f_e32_datapage_b };
    pos += 4;
    const f_e32_preload_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e32_preload: U32 = U32 { bytes: f_e32_preload_b };
    pos += 4;
    const f_e32_nrestab_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e32_nrestab: U32 = U32 { bytes: f_e32_nrestab_b };
    pos += 4;
    const f_e32_cbnrestab_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e32_cbnrestab: U32 = U32 { bytes: f_e32_cbnrestab_b };
    pos += 4;
    const f_e32_nressum_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e32_nressum: U32 = U32 { bytes: f_e32_nressum_b };
    pos += 4;
    const f_e32_autodata_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e32_autodata: U32 = U32 { bytes: f_e32_autodata_b };
    pos += 4;
    const f_e32_debuginfo_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e32_debuginfo: U32 = U32 { bytes: f_e32_debuginfo_b };
    pos += 4;
    const f_e32_debuglen_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e32_debuglen: U32 = U32 { bytes: f_e32_debuglen_b };
    pos += 4;
    const f_e32_instpreload_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e32_instpreload: U32 = U32 { bytes: f_e32_instpreload_b };
    pos += 4;
    const f_e32_instdemand_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e32_instdemand: U32 = U32 { bytes: f_e32_instdemand_b };
    pos += 4;
    const f_e32_heapsize_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e32_heapsize: U32 = U32 { bytes: f_e32_heapsize_b };
    pos += 4;
    let f_e32_res3: [12]u8 = [0; 12];
    let f_e32_res3_i: usize = 0;
    while (f_e32_res3_i < 12) {
        f_e32_res3[f_e32_res3_i] = data[pos + f_e32_res3_i];
        f_e32_res3_i += 1;
    }
    pos += 12;
    const f_e32_winresoff_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e32_winresoff: U32 = U32 { bytes: f_e32_winresoff_b };
    pos += 4;
    const f_e32_winreslen_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_e32_winreslen: U32 = U32 { bytes: f_e32_winreslen_b };
    pos += 4;
    const f_e32_devid_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_e32_devid: U16 = U16 { bytes: f_e32_devid_b };
    pos += 2;
    const f_e32_ddkver_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_e32_ddkver: U16 = U16 { bytes: f_e32_ddkver_b };
    pos += 2;
    return ImageVxdHeader {
        e32_magic: f_e32_magic,
        e32_border: f_e32_border,
        e32_worder: f_e32_worder,
        e32_level: f_e32_level,
        e32_cpu: f_e32_cpu,
        e32_os: f_e32_os,
        e32_ver: f_e32_ver,
        e32_mflags: f_e32_mflags,
        e32_mpages: f_e32_mpages,
        e32_startobj: f_e32_startobj,
        e32_eip: f_e32_eip,
        e32_stackobj: f_e32_stackobj,
        e32_esp: f_e32_esp,
        e32_pagesize: f_e32_pagesize,
        e32_lastpagesize: f_e32_lastpagesize,
        e32_fixupsize: f_e32_fixupsize,
        e32_fixupsum: f_e32_fixupsum,
        e32_ldrsize: f_e32_ldrsize,
        e32_ldrsum: f_e32_ldrsum,
        e32_objtab: f_e32_objtab,
        e32_objcnt: f_e32_objcnt,
        e32_objmap: f_e32_objmap,
        e32_itermap: f_e32_itermap,
        e32_rsrctab: f_e32_rsrctab,
        e32_rsrccnt: f_e32_rsrccnt,
        e32_restab: f_e32_restab,
        e32_enttab: f_e32_enttab,
        e32_dirtab: f_e32_dirtab,
        e32_dircnt: f_e32_dircnt,
        e32_fpagetab: f_e32_fpagetab,
        e32_frectab: f_e32_frectab,
        e32_impmod: f_e32_impmod,
        e32_impmodcnt: f_e32_impmodcnt,
        e32_impproc: f_e32_impproc,
        e32_pagesum: f_e32_pagesum,
        e32_datapage: f_e32_datapage,
        e32_preload: f_e32_preload,
        e32_nrestab: f_e32_nrestab,
        e32_cbnrestab: f_e32_cbnrestab,
        e32_nressum: f_e32_nressum,
        e32_autodata: f_e32_autodata,
        e32_debuginfo: f_e32_debuginfo,
        e32_debuglen: f_e32_debuglen,
        e32_instpreload: f_e32_instpreload,
        e32_instdemand: f_e32_instdemand,
        e32_heapsize: f_e32_heapsize,
        e32_res3: f_e32_res3,
        e32_winresoff: f_e32_winresoff,
        e32_winreslen: f_e32_winreslen,
        e32_devid: f_e32_devid,
        e32_ddkver: f_e32_ddkver,
    };
}

/// Encode a `ImageVxdHeader` (`196` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageVxdHeader(out: *SliceWriter, v: ImageVxdHeader, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.e32_magic.bytes[0..2])?;
    out.writeU8(v.e32_border)?;
    out.writeU8(v.e32_worder)?;
    out.writeBytes(v.e32_level.bytes[0..4])?;
    out.writeBytes(v.e32_cpu.bytes[0..2])?;
    out.writeBytes(v.e32_os.bytes[0..2])?;
    out.writeBytes(v.e32_ver.bytes[0..4])?;
    out.writeBytes(v.e32_mflags.bytes[0..4])?;
    out.writeBytes(v.e32_mpages.bytes[0..4])?;
    out.writeBytes(v.e32_startobj.bytes[0..4])?;
    out.writeBytes(v.e32_eip.bytes[0..4])?;
    out.writeBytes(v.e32_stackobj.bytes[0..4])?;
    out.writeBytes(v.e32_esp.bytes[0..4])?;
    out.writeBytes(v.e32_pagesize.bytes[0..4])?;
    out.writeBytes(v.e32_lastpagesize.bytes[0..4])?;
    out.writeBytes(v.e32_fixupsize.bytes[0..4])?;
    out.writeBytes(v.e32_fixupsum.bytes[0..4])?;
    out.writeBytes(v.e32_ldrsize.bytes[0..4])?;
    out.writeBytes(v.e32_ldrsum.bytes[0..4])?;
    out.writeBytes(v.e32_objtab.bytes[0..4])?;
    out.writeBytes(v.e32_objcnt.bytes[0..4])?;
    out.writeBytes(v.e32_objmap.bytes[0..4])?;
    out.writeBytes(v.e32_itermap.bytes[0..4])?;
    out.writeBytes(v.e32_rsrctab.bytes[0..4])?;
    out.writeBytes(v.e32_rsrccnt.bytes[0..4])?;
    out.writeBytes(v.e32_restab.bytes[0..4])?;
    out.writeBytes(v.e32_enttab.bytes[0..4])?;
    out.writeBytes(v.e32_dirtab.bytes[0..4])?;
    out.writeBytes(v.e32_dircnt.bytes[0..4])?;
    out.writeBytes(v.e32_fpagetab.bytes[0..4])?;
    out.writeBytes(v.e32_frectab.bytes[0..4])?;
    out.writeBytes(v.e32_impmod.bytes[0..4])?;
    out.writeBytes(v.e32_impmodcnt.bytes[0..4])?;
    out.writeBytes(v.e32_impproc.bytes[0..4])?;
    out.writeBytes(v.e32_pagesum.bytes[0..4])?;
    out.writeBytes(v.e32_datapage.bytes[0..4])?;
    out.writeBytes(v.e32_preload.bytes[0..4])?;
    out.writeBytes(v.e32_nrestab.bytes[0..4])?;
    out.writeBytes(v.e32_cbnrestab.bytes[0..4])?;
    out.writeBytes(v.e32_nressum.bytes[0..4])?;
    out.writeBytes(v.e32_autodata.bytes[0..4])?;
    out.writeBytes(v.e32_debuginfo.bytes[0..4])?;
    out.writeBytes(v.e32_debuglen.bytes[0..4])?;
    out.writeBytes(v.e32_instpreload.bytes[0..4])?;
    out.writeBytes(v.e32_instdemand.bytes[0..4])?;
    out.writeBytes(v.e32_heapsize.bytes[0..4])?;
    out.writeBytes(v.e32_res3[0..12])?;
    out.writeBytes(v.e32_winresoff.bytes[0..4])?;
    out.writeBytes(v.e32_winreslen.bytes[0..4])?;
    out.writeBytes(v.e32_devid.bytes[0..2])?;
    out.writeBytes(v.e32_ddkver.bytes[0..2])?;
}

/// Decode a `MaskedRichHeaderEntry` (`8` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMaskedRichHeaderEntry(data: []const u8, off: usize, endian: Endianness): ReadObjError!MaskedRichHeaderEntry {
    if (off + 8 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_masked_comp_id_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_masked_comp_id: U32 = U32 { bytes: f_masked_comp_id_b };
    pos += 4;
    const f_masked_count_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_masked_count: U32 = U32 { bytes: f_masked_count_b };
    pos += 4;
    return MaskedRichHeaderEntry {
        masked_comp_id: f_masked_comp_id,
        masked_count: f_masked_count,
    };
}

/// Encode a `MaskedRichHeaderEntry` (`8` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMaskedRichHeaderEntry(out: *SliceWriter, v: MaskedRichHeaderEntry, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.masked_comp_id.bytes[0..4])?;
    out.writeBytes(v.masked_count.bytes[0..4])?;
}

/// Decode a `ImageFileHeader` (`20` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageFileHeader(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageFileHeader {
    if (off + 20 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_machine_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_machine: U16 = U16 { bytes: f_machine_b };
    pos += 2;
    const f_number_of_sections_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_number_of_sections: U16 = U16 { bytes: f_number_of_sections_b };
    pos += 2;
    const f_time_date_stamp_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_time_date_stamp: U32 = U32 { bytes: f_time_date_stamp_b };
    pos += 4;
    const f_pointer_to_symbol_table_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_pointer_to_symbol_table: U32 = U32 { bytes: f_pointer_to_symbol_table_b };
    pos += 4;
    const f_number_of_symbols_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_number_of_symbols: U32 = U32 { bytes: f_number_of_symbols_b };
    pos += 4;
    const f_size_of_optional_header_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_size_of_optional_header: U16 = U16 { bytes: f_size_of_optional_header_b };
    pos += 2;
    const f_characteristics_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_characteristics: U16 = U16 { bytes: f_characteristics_b };
    pos += 2;
    return ImageFileHeader {
        machine: f_machine,
        number_of_sections: f_number_of_sections,
        time_date_stamp: f_time_date_stamp,
        pointer_to_symbol_table: f_pointer_to_symbol_table,
        number_of_symbols: f_number_of_symbols,
        size_of_optional_header: f_size_of_optional_header,
        characteristics: f_characteristics,
    };
}

/// Encode a `ImageFileHeader` (`20` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageFileHeader(out: *SliceWriter, v: ImageFileHeader, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.machine.bytes[0..2])?;
    out.writeBytes(v.number_of_sections.bytes[0..2])?;
    out.writeBytes(v.time_date_stamp.bytes[0..4])?;
    out.writeBytes(v.pointer_to_symbol_table.bytes[0..4])?;
    out.writeBytes(v.number_of_symbols.bytes[0..4])?;
    out.writeBytes(v.size_of_optional_header.bytes[0..2])?;
    out.writeBytes(v.characteristics.bytes[0..2])?;
}

/// Decode a `ImageDataDirectory` (`8` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageDataDirectory(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageDataDirectory {
    if (off + 8 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_virtual_address_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_virtual_address: U32 = U32 { bytes: f_virtual_address_b };
    pos += 4;
    const f_size_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_size: U32 = U32 { bytes: f_size_b };
    pos += 4;
    return ImageDataDirectory {
        virtual_address: f_virtual_address,
        size: f_size,
    };
}

/// Encode a `ImageDataDirectory` (`8` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageDataDirectory(out: *SliceWriter, v: ImageDataDirectory, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.virtual_address.bytes[0..4])?;
    out.writeBytes(v.size.bytes[0..4])?;
}

/// Decode a `ImageOptionalHeader32` (`96` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageOptionalHeader32(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageOptionalHeader32 {
    if (off + 96 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_magic_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_magic: U16 = U16 { bytes: f_magic_b };
    pos += 2;
    const f_major_linker_version: u8 = data[pos];
    pos += 1;
    const f_minor_linker_version: u8 = data[pos];
    pos += 1;
    const f_size_of_code_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_size_of_code: U32 = U32 { bytes: f_size_of_code_b };
    pos += 4;
    const f_size_of_initialized_data_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_size_of_initialized_data: U32 = U32 { bytes: f_size_of_initialized_data_b };
    pos += 4;
    const f_size_of_uninitialized_data_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_size_of_uninitialized_data: U32 = U32 { bytes: f_size_of_uninitialized_data_b };
    pos += 4;
    const f_address_of_entry_point_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_address_of_entry_point: U32 = U32 { bytes: f_address_of_entry_point_b };
    pos += 4;
    const f_base_of_code_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_base_of_code: U32 = U32 { bytes: f_base_of_code_b };
    pos += 4;
    const f_base_of_data_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_base_of_data: U32 = U32 { bytes: f_base_of_data_b };
    pos += 4;
    const f_image_base_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_image_base: U32 = U32 { bytes: f_image_base_b };
    pos += 4;
    const f_section_alignment_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_section_alignment: U32 = U32 { bytes: f_section_alignment_b };
    pos += 4;
    const f_file_alignment_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_file_alignment: U32 = U32 { bytes: f_file_alignment_b };
    pos += 4;
    const f_major_operating_system_version_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_major_operating_system_version: U16 = U16 { bytes: f_major_operating_system_version_b };
    pos += 2;
    const f_minor_operating_system_version_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_minor_operating_system_version: U16 = U16 { bytes: f_minor_operating_system_version_b };
    pos += 2;
    const f_major_image_version_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_major_image_version: U16 = U16 { bytes: f_major_image_version_b };
    pos += 2;
    const f_minor_image_version_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_minor_image_version: U16 = U16 { bytes: f_minor_image_version_b };
    pos += 2;
    const f_major_subsystem_version_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_major_subsystem_version: U16 = U16 { bytes: f_major_subsystem_version_b };
    pos += 2;
    const f_minor_subsystem_version_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_minor_subsystem_version: U16 = U16 { bytes: f_minor_subsystem_version_b };
    pos += 2;
    const f_win32_version_value_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_win32_version_value: U32 = U32 { bytes: f_win32_version_value_b };
    pos += 4;
    const f_size_of_image_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_size_of_image: U32 = U32 { bytes: f_size_of_image_b };
    pos += 4;
    const f_size_of_headers_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_size_of_headers: U32 = U32 { bytes: f_size_of_headers_b };
    pos += 4;
    const f_check_sum_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_check_sum: U32 = U32 { bytes: f_check_sum_b };
    pos += 4;
    const f_subsystem_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_subsystem: U16 = U16 { bytes: f_subsystem_b };
    pos += 2;
    const f_dll_characteristics_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_dll_characteristics: U16 = U16 { bytes: f_dll_characteristics_b };
    pos += 2;
    const f_size_of_stack_reserve_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_size_of_stack_reserve: U32 = U32 { bytes: f_size_of_stack_reserve_b };
    pos += 4;
    const f_size_of_stack_commit_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_size_of_stack_commit: U32 = U32 { bytes: f_size_of_stack_commit_b };
    pos += 4;
    const f_size_of_heap_reserve_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_size_of_heap_reserve: U32 = U32 { bytes: f_size_of_heap_reserve_b };
    pos += 4;
    const f_size_of_heap_commit_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_size_of_heap_commit: U32 = U32 { bytes: f_size_of_heap_commit_b };
    pos += 4;
    const f_loader_flags_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_loader_flags: U32 = U32 { bytes: f_loader_flags_b };
    pos += 4;
    const f_number_of_rva_and_sizes_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_number_of_rva_and_sizes: U32 = U32 { bytes: f_number_of_rva_and_sizes_b };
    pos += 4;
    return ImageOptionalHeader32 {
        magic: f_magic,
        major_linker_version: f_major_linker_version,
        minor_linker_version: f_minor_linker_version,
        size_of_code: f_size_of_code,
        size_of_initialized_data: f_size_of_initialized_data,
        size_of_uninitialized_data: f_size_of_uninitialized_data,
        address_of_entry_point: f_address_of_entry_point,
        base_of_code: f_base_of_code,
        base_of_data: f_base_of_data,
        image_base: f_image_base,
        section_alignment: f_section_alignment,
        file_alignment: f_file_alignment,
        major_operating_system_version: f_major_operating_system_version,
        minor_operating_system_version: f_minor_operating_system_version,
        major_image_version: f_major_image_version,
        minor_image_version: f_minor_image_version,
        major_subsystem_version: f_major_subsystem_version,
        minor_subsystem_version: f_minor_subsystem_version,
        win32_version_value: f_win32_version_value,
        size_of_image: f_size_of_image,
        size_of_headers: f_size_of_headers,
        check_sum: f_check_sum,
        subsystem: f_subsystem,
        dll_characteristics: f_dll_characteristics,
        size_of_stack_reserve: f_size_of_stack_reserve,
        size_of_stack_commit: f_size_of_stack_commit,
        size_of_heap_reserve: f_size_of_heap_reserve,
        size_of_heap_commit: f_size_of_heap_commit,
        loader_flags: f_loader_flags,
        number_of_rva_and_sizes: f_number_of_rva_and_sizes,
    };
}

/// Encode a `ImageOptionalHeader32` (`96` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageOptionalHeader32(out: *SliceWriter, v: ImageOptionalHeader32, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.magic.bytes[0..2])?;
    out.writeU8(v.major_linker_version)?;
    out.writeU8(v.minor_linker_version)?;
    out.writeBytes(v.size_of_code.bytes[0..4])?;
    out.writeBytes(v.size_of_initialized_data.bytes[0..4])?;
    out.writeBytes(v.size_of_uninitialized_data.bytes[0..4])?;
    out.writeBytes(v.address_of_entry_point.bytes[0..4])?;
    out.writeBytes(v.base_of_code.bytes[0..4])?;
    out.writeBytes(v.base_of_data.bytes[0..4])?;
    out.writeBytes(v.image_base.bytes[0..4])?;
    out.writeBytes(v.section_alignment.bytes[0..4])?;
    out.writeBytes(v.file_alignment.bytes[0..4])?;
    out.writeBytes(v.major_operating_system_version.bytes[0..2])?;
    out.writeBytes(v.minor_operating_system_version.bytes[0..2])?;
    out.writeBytes(v.major_image_version.bytes[0..2])?;
    out.writeBytes(v.minor_image_version.bytes[0..2])?;
    out.writeBytes(v.major_subsystem_version.bytes[0..2])?;
    out.writeBytes(v.minor_subsystem_version.bytes[0..2])?;
    out.writeBytes(v.win32_version_value.bytes[0..4])?;
    out.writeBytes(v.size_of_image.bytes[0..4])?;
    out.writeBytes(v.size_of_headers.bytes[0..4])?;
    out.writeBytes(v.check_sum.bytes[0..4])?;
    out.writeBytes(v.subsystem.bytes[0..2])?;
    out.writeBytes(v.dll_characteristics.bytes[0..2])?;
    out.writeBytes(v.size_of_stack_reserve.bytes[0..4])?;
    out.writeBytes(v.size_of_stack_commit.bytes[0..4])?;
    out.writeBytes(v.size_of_heap_reserve.bytes[0..4])?;
    out.writeBytes(v.size_of_heap_commit.bytes[0..4])?;
    out.writeBytes(v.loader_flags.bytes[0..4])?;
    out.writeBytes(v.number_of_rva_and_sizes.bytes[0..4])?;
}

/// Decode a `ImageRomOptionalHeader` (`56` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageRomOptionalHeader(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageRomOptionalHeader {
    if (off + 56 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_magic_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_magic: U16 = U16 { bytes: f_magic_b };
    pos += 2;
    const f_major_linker_version: u8 = data[pos];
    pos += 1;
    const f_minor_linker_version: u8 = data[pos];
    pos += 1;
    const f_size_of_code_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_size_of_code: U32 = U32 { bytes: f_size_of_code_b };
    pos += 4;
    const f_size_of_initialized_data_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_size_of_initialized_data: U32 = U32 { bytes: f_size_of_initialized_data_b };
    pos += 4;
    const f_size_of_uninitialized_data_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_size_of_uninitialized_data: U32 = U32 { bytes: f_size_of_uninitialized_data_b };
    pos += 4;
    const f_address_of_entry_point_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_address_of_entry_point: U32 = U32 { bytes: f_address_of_entry_point_b };
    pos += 4;
    const f_base_of_code_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_base_of_code: U32 = U32 { bytes: f_base_of_code_b };
    pos += 4;
    const f_base_of_data_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_base_of_data: U32 = U32 { bytes: f_base_of_data_b };
    pos += 4;
    const f_base_of_bss_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_base_of_bss: U32 = U32 { bytes: f_base_of_bss_b };
    pos += 4;
    const f_gpr_mask_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_gpr_mask: U32 = U32 { bytes: f_gpr_mask_b };
    pos += 4;
    let f_cpr_mask: [4]U32 = [U32 { bytes: [0, 0, 0, 0] }; 4];
    let f_cpr_mask_i: usize = 0;
    while (f_cpr_mask_i < 4) {
        const f_cpr_mask_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
        f_cpr_mask[f_cpr_mask_i] = U32 { bytes: f_cpr_mask_b };
        pos += 4;
        f_cpr_mask_i += 1;
    }
    const f_gp_value_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_gp_value: U32 = U32 { bytes: f_gp_value_b };
    pos += 4;
    return ImageRomOptionalHeader {
        magic: f_magic,
        major_linker_version: f_major_linker_version,
        minor_linker_version: f_minor_linker_version,
        size_of_code: f_size_of_code,
        size_of_initialized_data: f_size_of_initialized_data,
        size_of_uninitialized_data: f_size_of_uninitialized_data,
        address_of_entry_point: f_address_of_entry_point,
        base_of_code: f_base_of_code,
        base_of_data: f_base_of_data,
        base_of_bss: f_base_of_bss,
        gpr_mask: f_gpr_mask,
        cpr_mask: f_cpr_mask,
        gp_value: f_gp_value,
    };
}

/// Encode a `ImageRomOptionalHeader` (`56` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageRomOptionalHeader(out: *SliceWriter, v: ImageRomOptionalHeader, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.magic.bytes[0..2])?;
    out.writeU8(v.major_linker_version)?;
    out.writeU8(v.minor_linker_version)?;
    out.writeBytes(v.size_of_code.bytes[0..4])?;
    out.writeBytes(v.size_of_initialized_data.bytes[0..4])?;
    out.writeBytes(v.size_of_uninitialized_data.bytes[0..4])?;
    out.writeBytes(v.address_of_entry_point.bytes[0..4])?;
    out.writeBytes(v.base_of_code.bytes[0..4])?;
    out.writeBytes(v.base_of_data.bytes[0..4])?;
    out.writeBytes(v.base_of_bss.bytes[0..4])?;
    out.writeBytes(v.gpr_mask.bytes[0..4])?;
    let e_cpr_mask_i: usize = 0;
    while (e_cpr_mask_i < 4) {
        out.writeBytes(v.cpr_mask[e_cpr_mask_i].bytes[0..4])?;
        e_cpr_mask_i += 1;
    }
    out.writeBytes(v.gp_value.bytes[0..4])?;
}

/// Decode a `ImageOptionalHeader64` (`112` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageOptionalHeader64(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageOptionalHeader64 {
    if (off + 112 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_magic_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_magic: U16 = U16 { bytes: f_magic_b };
    pos += 2;
    const f_major_linker_version: u8 = data[pos];
    pos += 1;
    const f_minor_linker_version: u8 = data[pos];
    pos += 1;
    const f_size_of_code_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_size_of_code: U32 = U32 { bytes: f_size_of_code_b };
    pos += 4;
    const f_size_of_initialized_data_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_size_of_initialized_data: U32 = U32 { bytes: f_size_of_initialized_data_b };
    pos += 4;
    const f_size_of_uninitialized_data_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_size_of_uninitialized_data: U32 = U32 { bytes: f_size_of_uninitialized_data_b };
    pos += 4;
    const f_address_of_entry_point_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_address_of_entry_point: U32 = U32 { bytes: f_address_of_entry_point_b };
    pos += 4;
    const f_base_of_code_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_base_of_code: U32 = U32 { bytes: f_base_of_code_b };
    pos += 4;
    const f_image_base_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_image_base: U64 = U64 { bytes: f_image_base_b };
    pos += 8;
    const f_section_alignment_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_section_alignment: U32 = U32 { bytes: f_section_alignment_b };
    pos += 4;
    const f_file_alignment_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_file_alignment: U32 = U32 { bytes: f_file_alignment_b };
    pos += 4;
    const f_major_operating_system_version_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_major_operating_system_version: U16 = U16 { bytes: f_major_operating_system_version_b };
    pos += 2;
    const f_minor_operating_system_version_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_minor_operating_system_version: U16 = U16 { bytes: f_minor_operating_system_version_b };
    pos += 2;
    const f_major_image_version_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_major_image_version: U16 = U16 { bytes: f_major_image_version_b };
    pos += 2;
    const f_minor_image_version_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_minor_image_version: U16 = U16 { bytes: f_minor_image_version_b };
    pos += 2;
    const f_major_subsystem_version_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_major_subsystem_version: U16 = U16 { bytes: f_major_subsystem_version_b };
    pos += 2;
    const f_minor_subsystem_version_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_minor_subsystem_version: U16 = U16 { bytes: f_minor_subsystem_version_b };
    pos += 2;
    const f_win32_version_value_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_win32_version_value: U32 = U32 { bytes: f_win32_version_value_b };
    pos += 4;
    const f_size_of_image_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_size_of_image: U32 = U32 { bytes: f_size_of_image_b };
    pos += 4;
    const f_size_of_headers_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_size_of_headers: U32 = U32 { bytes: f_size_of_headers_b };
    pos += 4;
    const f_check_sum_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_check_sum: U32 = U32 { bytes: f_check_sum_b };
    pos += 4;
    const f_subsystem_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_subsystem: U16 = U16 { bytes: f_subsystem_b };
    pos += 2;
    const f_dll_characteristics_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_dll_characteristics: U16 = U16 { bytes: f_dll_characteristics_b };
    pos += 2;
    const f_size_of_stack_reserve_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_size_of_stack_reserve: U64 = U64 { bytes: f_size_of_stack_reserve_b };
    pos += 8;
    const f_size_of_stack_commit_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_size_of_stack_commit: U64 = U64 { bytes: f_size_of_stack_commit_b };
    pos += 8;
    const f_size_of_heap_reserve_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_size_of_heap_reserve: U64 = U64 { bytes: f_size_of_heap_reserve_b };
    pos += 8;
    const f_size_of_heap_commit_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_size_of_heap_commit: U64 = U64 { bytes: f_size_of_heap_commit_b };
    pos += 8;
    const f_loader_flags_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_loader_flags: U32 = U32 { bytes: f_loader_flags_b };
    pos += 4;
    const f_number_of_rva_and_sizes_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_number_of_rva_and_sizes: U32 = U32 { bytes: f_number_of_rva_and_sizes_b };
    pos += 4;
    return ImageOptionalHeader64 {
        magic: f_magic,
        major_linker_version: f_major_linker_version,
        minor_linker_version: f_minor_linker_version,
        size_of_code: f_size_of_code,
        size_of_initialized_data: f_size_of_initialized_data,
        size_of_uninitialized_data: f_size_of_uninitialized_data,
        address_of_entry_point: f_address_of_entry_point,
        base_of_code: f_base_of_code,
        image_base: f_image_base,
        section_alignment: f_section_alignment,
        file_alignment: f_file_alignment,
        major_operating_system_version: f_major_operating_system_version,
        minor_operating_system_version: f_minor_operating_system_version,
        major_image_version: f_major_image_version,
        minor_image_version: f_minor_image_version,
        major_subsystem_version: f_major_subsystem_version,
        minor_subsystem_version: f_minor_subsystem_version,
        win32_version_value: f_win32_version_value,
        size_of_image: f_size_of_image,
        size_of_headers: f_size_of_headers,
        check_sum: f_check_sum,
        subsystem: f_subsystem,
        dll_characteristics: f_dll_characteristics,
        size_of_stack_reserve: f_size_of_stack_reserve,
        size_of_stack_commit: f_size_of_stack_commit,
        size_of_heap_reserve: f_size_of_heap_reserve,
        size_of_heap_commit: f_size_of_heap_commit,
        loader_flags: f_loader_flags,
        number_of_rva_and_sizes: f_number_of_rva_and_sizes,
    };
}

/// Encode a `ImageOptionalHeader64` (`112` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageOptionalHeader64(out: *SliceWriter, v: ImageOptionalHeader64, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.magic.bytes[0..2])?;
    out.writeU8(v.major_linker_version)?;
    out.writeU8(v.minor_linker_version)?;
    out.writeBytes(v.size_of_code.bytes[0..4])?;
    out.writeBytes(v.size_of_initialized_data.bytes[0..4])?;
    out.writeBytes(v.size_of_uninitialized_data.bytes[0..4])?;
    out.writeBytes(v.address_of_entry_point.bytes[0..4])?;
    out.writeBytes(v.base_of_code.bytes[0..4])?;
    out.writeBytes(v.image_base.bytes[0..8])?;
    out.writeBytes(v.section_alignment.bytes[0..4])?;
    out.writeBytes(v.file_alignment.bytes[0..4])?;
    out.writeBytes(v.major_operating_system_version.bytes[0..2])?;
    out.writeBytes(v.minor_operating_system_version.bytes[0..2])?;
    out.writeBytes(v.major_image_version.bytes[0..2])?;
    out.writeBytes(v.minor_image_version.bytes[0..2])?;
    out.writeBytes(v.major_subsystem_version.bytes[0..2])?;
    out.writeBytes(v.minor_subsystem_version.bytes[0..2])?;
    out.writeBytes(v.win32_version_value.bytes[0..4])?;
    out.writeBytes(v.size_of_image.bytes[0..4])?;
    out.writeBytes(v.size_of_headers.bytes[0..4])?;
    out.writeBytes(v.check_sum.bytes[0..4])?;
    out.writeBytes(v.subsystem.bytes[0..2])?;
    out.writeBytes(v.dll_characteristics.bytes[0..2])?;
    out.writeBytes(v.size_of_stack_reserve.bytes[0..8])?;
    out.writeBytes(v.size_of_stack_commit.bytes[0..8])?;
    out.writeBytes(v.size_of_heap_reserve.bytes[0..8])?;
    out.writeBytes(v.size_of_heap_commit.bytes[0..8])?;
    out.writeBytes(v.loader_flags.bytes[0..4])?;
    out.writeBytes(v.number_of_rva_and_sizes.bytes[0..4])?;
}

/// Decode a `ImageNtHeaders64` (`136` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageNtHeaders64(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageNtHeaders64 {
    if (off + 136 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_signature_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_signature: U32 = U32 { bytes: f_signature_b };
    pos += 4;
    const f_file_header: ImageFileHeader = decodeImageFileHeader(data, pos, endian)?;
    pos += 20;
    const f_optional_header: ImageOptionalHeader64 = decodeImageOptionalHeader64(data, pos, endian)?;
    pos += 112;
    return ImageNtHeaders64 {
        signature: f_signature,
        file_header: f_file_header,
        optional_header: f_optional_header,
    };
}

/// Encode a `ImageNtHeaders64` (`136` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageNtHeaders64(out: *SliceWriter, v: ImageNtHeaders64, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.signature.bytes[0..4])?;
    encodeImageFileHeader(out, v.file_header, endian)?;
    encodeImageOptionalHeader64(out, v.optional_header, endian)?;
}

/// Decode a `ImageNtHeaders32` (`120` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageNtHeaders32(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageNtHeaders32 {
    if (off + 120 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_signature_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_signature: U32 = U32 { bytes: f_signature_b };
    pos += 4;
    const f_file_header: ImageFileHeader = decodeImageFileHeader(data, pos, endian)?;
    pos += 20;
    const f_optional_header: ImageOptionalHeader32 = decodeImageOptionalHeader32(data, pos, endian)?;
    pos += 96;
    return ImageNtHeaders32 {
        signature: f_signature,
        file_header: f_file_header,
        optional_header: f_optional_header,
    };
}

/// Encode a `ImageNtHeaders32` (`120` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageNtHeaders32(out: *SliceWriter, v: ImageNtHeaders32, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.signature.bytes[0..4])?;
    encodeImageFileHeader(out, v.file_header, endian)?;
    encodeImageOptionalHeader32(out, v.optional_header, endian)?;
}

/// Decode a `ImageRomHeaders` (`76` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageRomHeaders(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageRomHeaders {
    if (off + 76 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_file_header: ImageFileHeader = decodeImageFileHeader(data, pos, endian)?;
    pos += 20;
    const f_optional_header: ImageRomOptionalHeader = decodeImageRomOptionalHeader(data, pos, endian)?;
    pos += 56;
    return ImageRomHeaders {
        file_header: f_file_header,
        optional_header: f_optional_header,
    };
}

/// Encode a `ImageRomHeaders` (`76` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageRomHeaders(out: *SliceWriter, v: ImageRomHeaders, endian: Endianness): WriteObjError!void {
    const _e = endian;
    encodeImageFileHeader(out, v.file_header, endian)?;
    encodeImageRomOptionalHeader(out, v.optional_header, endian)?;
}

/// Decode a `Guid` (`16` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeGuid(data: []const u8, off: usize, endian: Endianness): ReadObjError!Guid {
    if (off + 16 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    let f_value: [16]u8 = [0; 16];
    let f_value_i: usize = 0;
    while (f_value_i < 16) {
        f_value[f_value_i] = data[pos + f_value_i];
        f_value_i += 1;
    }
    pos += 16;
    return Guid {
        value: f_value,
    };
}

/// Encode a `Guid` (`16` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeGuid(out: *SliceWriter, v: Guid, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.value[0..16])?;
}
