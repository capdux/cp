// Source: crates.io/object (https://github.com/gimli-rs/object)
// Complete PE32/PE32+ image builder: section RVA/file layout, import/export
// directory writers, base relocation block builder, debug directory builder,
// and PE checksum calculator mirroring `object::write::pe`.

import { Endianness } from "../common.cp";
import {
    IMAGE_FILE_EXECUTABLE_IMAGE,
    IMAGE_FILE_LARGE_ADDRESS_AWARE,
    IMAGE_SCN_CNT_CODE,
    IMAGE_SCN_MEM_EXECUTE,
    IMAGE_SCN_MEM_READ,
    IMAGE_NUMBEROF_DIRECTORY_ENTRIES,
    IMAGE_DEBUG_TYPE_CODEVIEW,
} from "../pe.cp";
import { alignUp } from "../read/mod.cp";
import { SliceWriter, WriteObjError } from "./mod.cp";
import { CoffWriteSectionHeader, PeWriteNtHeaders, PeWriter } from "./coff_pe.cp";

const FEATURE_OBJECT_WRITE_PE_BUILDER: bool = true;

/// Reserved file and virtual layout for a single PE section.
@cfg(FEATURE_OBJECT_WRITE_PE_BUILDER)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct PeSectionRange {
    /// Virtual address (RVA) of the section.
    pub virtual_address: u32 = 0,
    /// Unaligned virtual size of the section.
    pub virtual_size: u32 = 0,
    /// File offset of raw data.
    pub file_offset: u32 = 0,
    /// File-aligned raw data size.
    pub file_size: u32 = 0,
}

/// Reserve a section in a `PeWriter` and return its computed `PeSectionRange`.
@cfg(FEATURE_OBJECT_WRITE_PE_BUILDER)
pub fn peReserveSection(pw: *PeWriter, virtual_size: u32, raw_size: u32): PeSectionRange {
    const rva = pw.virtual_len;
    const foff = pw.file_len;
    const aligned_raw = alignUp(raw_size as u64, pw.file_alignment as u64) as u32;
    const aligned_virt = alignUp(virtual_size as u64, pw.section_alignment as u64) as u32;
    pw.file_len += aligned_raw;
    pw.virtual_len += aligned_virt;
    return PeSectionRange {
        virtual_address: rva,
        virtual_size: virtual_size,
        file_offset: foff,
        file_size: aligned_raw,
    };
}

/// Write a 20-byte `ImageImportDescriptor` entry.
@cfg(FEATURE_OBJECT_WRITE_PE_BUILDER)
pub fn peWriteImportDescriptor(
    out: *SliceWriter,
    original_first_thunk: u32,
    time_date_stamp: u32,
    forwarder_chain: u32,
    name_rva: u32,
    first_thunk: u32,
): WriteObjError!void {
    out.writeU32(original_first_thunk, Endianness.Little)?;
    out.writeU32(time_date_stamp, Endianness.Little)?;
    out.writeU32(forwarder_chain, Endianness.Little)?;
    out.writeU32(name_rva, Endianness.Little)?;
    out.writeU32(first_thunk, Endianness.Little)?;
}

/// Write a 40-byte `ImageExportDirectory` entry.
@cfg(FEATURE_OBJECT_WRITE_PE_BUILDER)
pub fn peWriteExportDirectory(
    out: *SliceWriter,
    name_rva: u32,
    ordinal_base: u32,
    num_functions: u32,
    num_names: u32,
    addr_of_functions: u32,
    addr_of_names: u32,
    addr_of_ordinals: u32,
): WriteObjError!void {
    out.writeU32(0, Endianness.Little)?; // characteristics
    out.writeU32(0, Endianness.Little)?; // time_date_stamp
    out.writeU16(0, Endianness.Little)?; // major_version
    out.writeU16(0, Endianness.Little)?; // minor_version
    out.writeU32(name_rva, Endianness.Little)?;
    out.writeU32(ordinal_base, Endianness.Little)?;
    out.writeU32(num_functions, Endianness.Little)?;
    out.writeU32(num_names, Endianness.Little)?;
    out.writeU32(addr_of_functions, Endianness.Little)?;
    out.writeU32(addr_of_names, Endianness.Little)?;
    out.writeU32(addr_of_ordinals, Endianness.Little)?;
}

/// Write a PE base relocation block (`page_rva`, `block_size`, and packed 16-bit entries).
@cfg(FEATURE_OBJECT_WRITE_PE_BUILDER)
pub fn peWriteBaseRelocBlock(out: *SliceWriter, page_rva: u32, entries: []const u16): WriteObjError!void {
    const pad_entry: usize = if ((entries.len & 1) != 0) 1 else 0;
    const block_size = (8 + (entries.len + pad_entry) * 2) as u32;
    out.writeU32(page_rva, Endianness.Little)?;
    out.writeU32(block_size, Endianness.Little)?;
    let i: usize = 0;
    while (i < entries.len) {
        out.writeU16(entries[i], Endianness.Little)?;
        i += 1;
    }
    if (pad_entry != 0) {
        out.writeU16(0, Endianness.Little)?;
    }
}

/// Write a 28-byte `ImageDebugDirectory` entry.
@cfg(FEATURE_OBJECT_WRITE_PE_BUILDER)
pub fn peWriteDebugDirectory(
    out: *SliceWriter,
    timestamp: u32,
    typ: u32,
    size_of_data: u32,
    addr_of_raw_data: u32,
    ptr_to_raw_data: u32,
): WriteObjError!void {
    out.writeU32(0, Endianness.Little)?;
    out.writeU32(timestamp, Endianness.Little)?;
    out.writeU16(0, Endianness.Little)?;
    out.writeU16(0, Endianness.Little)?;
    out.writeU32(typ, Endianness.Little)?;
    out.writeU32(size_of_data, Endianness.Little)?;
    out.writeU32(addr_of_raw_data, Endianness.Little)?;
    out.writeU32(ptr_to_raw_data, Endianness.Little)?;
}

/// Write a CodeView RSDS PDB debug record (`"RSDS"` + GUID + age + NUL-terminated path).
@cfg(FEATURE_OBJECT_WRITE_PE_BUILDER)
pub fn peWriteCodeViewRsds(out: *SliceWriter, guid: [16]u8, age: u32, pdb_path: []const u8): WriteObjError!void {
    const rsds: [4]u8 = [0x52, 0x53, 0x44, 0x53];
    out.writeBytes(rsds[0..4])?;
    out.writeBytes(guid[0..16])?;
    out.writeU32(age, Endianness.Little)?;
    out.writeBytes(pdb_path)?;
    out.writeU8(0)?;
}

/// Compute the standard Windows PE image checksum (16-bit one's-complement folded sum + file length).
@cfg(FEATURE_OBJECT_WRITE_PE_BUILDER)
pub fn peCalculateChecksum(image: []const u8, checksum_field_offset: usize): u32 {
    let sum: u64 = 0;
    let i: usize = 0;
    while (i + 1 < image.len) {
        if (i != checksum_field_offset && i != checksum_field_offset + 2) {
            const word = (image[i] as u64) | ((image[i + 1] as u64) << 8);
            sum += word;
            sum = (sum & 0xFFFF) + (sum >> 16);
        }
        i += 2;
    }
    if ((image.len & 1) != 0) {
        sum += image[image.len - 1] as u64;
        sum = (sum & 0xFFFF) + (sum >> 16);
    }
    sum = (sum & 0xFFFF) + (sum >> 16);
    return ((sum as u32) + (image.len as u32));
}

/// Emit a minimal runnable PE32+ executable image with a single `.text` section.
@cfg(FEATURE_OBJECT_WRITE_PE_BUILDER)
pub fn emitMinimalPeImage(
    out_buf: []u8,
    hdr: PeWriteNtHeaders,
    text_bytes: []const u8,
): WriteObjError!usize {
    let pw = PeWriter.new(true, hdr.section_alignment, hdr.file_alignment);
    pw.reserveHeaders(IMAGE_NUMBEROF_DIRECTORY_ENTRIES as u32, 1);
    const text_range = peReserveSection(&pw, text_bytes.len as u32, text_bytes.len as u32);

    let sw = SliceWriter.new(out_buf);
    pw.writeDosHeader(&sw)?;
    let final_hdr = hdr;
    final_hdr.address_of_entry_point = text_range.virtual_address;
    final_hdr.characteristics = IMAGE_FILE_EXECUTABLE_IMAGE | IMAGE_FILE_LARGE_ADDRESS_AWARE;
    pw.writeNtHeaders(&sw, final_hdr, 1, IMAGE_NUMBEROF_DIRECTORY_ENTRIES as u32)?;
    let d: usize = 0;
    while (d < IMAGE_NUMBEROF_DIRECTORY_ENTRIES) {
        pw.writeDataDirectory(&sw, 0, 0)?;
        d += 1;
    }
    const text_name: [8]u8 = [0x2E, 0x74, 0x65, 0x78, 0x74, 0, 0, 0];
    sw.writeBytes(text_name[0..8])?;
    sw.writeU32(text_range.virtual_size, Endianness.Little)?;
    sw.writeU32(text_range.virtual_address, Endianness.Little)?;
    sw.writeU32(text_range.file_size, Endianness.Little)?;
    sw.writeU32(text_range.file_offset, Endianness.Little)?;
    sw.writeU32(0, Endianness.Little)?;
    sw.writeU32(0, Endianness.Little)?;
    sw.writeU16(0, Endianness.Little)?;
    sw.writeU16(0, Endianness.Little)?;
    sw.writeU32(IMAGE_SCN_CNT_CODE | IMAGE_SCN_MEM_EXECUTE | IMAGE_SCN_MEM_READ, Endianness.Little)?;

    if (sw.pos < (pw.size_of_headers as usize)) {
        sw.writeZeros((pw.size_of_headers as usize) - sw.pos)?;
    }
    sw.writeBytes(text_bytes)?;
    if (text_bytes.len < (text_range.file_size as usize)) {
        sw.writeZeros((text_range.file_size as usize) - text_bytes.len)?;
    }
    return sw.pos;
}
