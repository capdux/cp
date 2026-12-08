// goblin/src/pe/builder.cp — PE32 / PE32+ Executable & DLL In-Memory Builder and Formatters

import { GoblinError } from "../error.cp";
import { LE, pwriteU32 } from "../container.cp";
import { DosHeader, CoffHeader, DOS_MAGIC, PE_MAGIC, COFF_MACHINE_X86, COFF_MACHINE_X86_64, SIZEOF_DOS_HEADER, SIZEOF_PE_MAGIC, SIZEOF_COFF_HEADER, machineToStr } from "./header.cp";
import { OptionalHeader, StandardFields, WindowsFields, MAGIC_32, MAGIC_64 } from "./optional_header.cp";
import { DataDirectories, DataDirectory, NUM_DATA_DIRECTORIES } from "./data_directories.cp";
import { SectionTable, SIZEOF_SECTION_TABLE } from "./section_table.cp";
import { IMAGE_FILE_EXECUTABLE_IMAGE, IMAGE_FILE_LARGE_ADDRESS_AWARE, IMAGE_FILE_32BIT_MACHINE, IMAGE_FILE_DLL } from "./characteristic.cp";
import { IMAGE_SUBSYSTEM_WINDOWS_CUI, subsystemToStr } from "./subsystem.cp";
import { pwriteDosHeader, pwriteCoffHeader, pwriteSectionTable, computePeChecksum } from "./bigobj_import_lib.cp";
import { pwriteOptionalHeader } from "./delay_import.cp";
import { alignUp } from "./utils.cp";

pub struct PeSectionSpec {
    pub name: []const u8;
    pub virtual_address: u32;
    pub virtual_size: u32;
    pub characteristics: u32;
    pub data: []const u8;
}

/// Formats a PE header summary line.
pub fn formatPeSummary(machine: u16, is_64: bool, is_dll: bool, subsystem: u16, entry: usize, buf: []u8): ![]const u8 {
    const kind: []const u8 = if (is_dll) "DLL" else "EXE";
    const bits: []const u8 = if (is_64) "PE32+" else "PE32";
    return std.fmt.bufPrint(
        buf,
        "{s} {s} {s} ({s}) entry=0x{x}",
        .{ bits, kind, machineToStr(machine), subsystemToStr(subsystem), entry },
    ) catch return GoblinError.BufferTooShort;
}

/// In-memory PE32 / PE32+ binary builder for constructing valid PE images.
pub struct PeBuilder {
    pub is_64: bool;
    pub is_dll: bool;
    pub machine: u16;
    pub subsystem: u16;
    pub image_base: u64;
    pub entry_point: u32;
    pub section_alignment: u32;
    pub file_alignment: u32;
    pub dll_characteristics: u16;
    pub data_directories: DataDirectories;
    pub sections: std.ArrayListUnmanaged(PeSectionSpec);
    pub allocator: std.mem.Allocator;

    pub static fn init64(allocator: std.mem.Allocator): PeBuilder {
        return PeBuilder{
            is_64: true,
            is_dll: false,
            machine: COFF_MACHINE_X86_64,
            subsystem: IMAGE_SUBSYSTEM_WINDOWS_CUI,
            image_base: 0x0000_0001_4000_0000,
            entry_point: 0x1000,
            section_alignment: 0x1000,
            file_alignment: 0x200,
            dll_characteristics: 0x8160,
            data_directories: DataDirectories.empty(),
            sections: std.ArrayListUnmanaged(PeSectionSpec).empty,
            allocator: allocator,
        };
    }

    pub static fn init32(allocator: std.mem.Allocator): PeBuilder {
        return PeBuilder{
            is_64: false,
            is_dll: false,
            machine: COFF_MACHINE_X86,
            subsystem: IMAGE_SUBSYSTEM_WINDOWS_CUI,
            image_base: 0x0040_0000,
            entry_point: 0x1000,
            section_alignment: 0x1000,
            file_alignment: 0x200,
            dll_characteristics: 0x8140,
            data_directories: DataDirectories.empty(),
            sections: std.ArrayListUnmanaged(PeSectionSpec).empty,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.sections.deinit(_.allocator);
    }

    pub fn setDll(*_, is_dll: bool) {
        _.is_dll = is_dll;
    }

    pub fn setEntryPoint(*_, rva: u32) {
        _.entry_point = rva;
    }

    pub fn setDataDirectory(*_, index: usize, dd: DataDirectory) {
        if (index < NUM_DATA_DIRECTORIES) {
            _.data_directories.data_directories[index] = dd;
        }
    }

    pub fn addSection(*_, spec: PeSectionSpec): !void {
        _.sections.append(_.allocator, spec) catch return GoblinError.OutOfMemory;
    }

    /// Serializes the configured PE32 or PE32+ image into a newly allocated byte buffer.
    pub fn build(allocator: std.mem.Allocator): ![]u8 {
        const pe_offset: usize = 0x80;
        const opt_size: usize = if (_.is_64) 240 else 224;
        const sec_table_off = pe_offset + SIZEOF_PE_MAGIC + SIZEOF_COFF_HEADER + opt_size;
        const headers_raw_end = sec_table_off + _.sections.items.len * SIZEOF_SECTION_TABLE;
        const size_of_headers = alignUp(headers_raw_end, @as(usize, _.file_alignment));

        let cur_file_off = size_of_headers;
        let max_vaddr_end: usize = alignUp(size_of_headers, @as(usize, _.section_alignment));

        let raw_offsets = std.ArrayListUnmanaged(usize).empty;
        defer raw_offsets.deinit(allocator);
        let raw_sizes = std.ArrayListUnmanaged(usize).empty;
        defer raw_sizes.deinit(allocator);

        let i: usize = 0;
        while (i < _.sections.items.len) {
            const sp = _.sections.items[i];
            const aligned_raw = if (sp.data.len > 0) alignUp(sp.data.len, @as(usize, _.file_alignment)) else 0;
            raw_offsets.append(allocator, if (aligned_raw > 0) cur_file_off else 0) catch return GoblinError.OutOfMemory;
            raw_sizes.append(allocator, aligned_raw) catch return GoblinError.OutOfMemory;
            cur_file_off += aligned_raw;

            const vsz = if (sp.virtual_size > 0) @as(usize, sp.virtual_size) else sp.data.len;
            const vend = alignUp(@as(usize, sp.virtual_address) + vsz, @as(usize, _.section_alignment));
            if (vend > max_vaddr_end) max_vaddr_end = vend;
            i += 1;
        }

        const total_size = cur_file_off;
        const out = allocator.alloc(u8, total_size) catch return GoblinError.OutOfMemory;
        @memset(out, 0);

        const dos = DosHeader{
            signature: DOS_MAGIC,
            bytes_on_last_page: 0x90,
            pages_in_file: 3,
            relocations: 0,
            size_of_header_in_paragraphs: 4,
            minimum_extra_paragraphs_needed: 0,
            maximum_extra_paragraphs_needed: 0xffff,
            initial_relative_ss: 0,
            initial_sp: 0xb8,
            checksum: 0,
            initial_ip: 0,
            initial_relative_cs: 0,
            file_address_of_relocation_table: 0x40,
            overlay_number: 0,
            reserved: [0; 4],
            oem_id: 0,
            oem_information: 0,
            reserved2: [0; 10],
            pe_pointer: @intCast(pe_offset),
        };
        * = try pwriteDosHeader(out, 0, dos);
        try pwriteU32(out, pe_offset, PE_MAGIC, LE);

        let chars: u16 = IMAGE_FILE_EXECUTABLE_IMAGE;
        if (_.is_64) {
            chars |= IMAGE_FILE_LARGE_ADDRESS_AWARE;
        } else {
            chars |= IMAGE_FILE_32BIT_MACHINE;
        }
        if (_.is_dll) {
            chars |= IMAGE_FILE_DLL;
        }

        const coff = CoffHeader{
            machine: _.machine,
            number_of_sections: @intCast(_.sections.items.len),
            time_date_stamp: 0,
            pointer_to_symbol_table: 0,
            number_of_symbols: 0,
            size_of_optional_header: @intCast(opt_size),
            characteristics: chars,
        };
        * = try pwriteCoffHeader(out, pe_offset + SIZEOF_PE_MAGIC, coff);

        const opt = OptionalHeader{
            standard_fields: StandardFields{
                magic: if (_.is_64) MAGIC_64 else MAGIC_32,
                major_linker_version: 14,
                minor_linker_version: 0,
                size_of_code: 0,
                size_of_initialized_data: 0,
                size_of_uninitialized_data: 0,
                address_of_entry_point: @as(u64, _.entry_point),
                base_of_code: 0x1000,
                base_of_data: if (_.is_64) 0 else 0x2000,
            },
            windows_fields: WindowsFields{
                image_base: _.image_base,
                section_alignment: _.section_alignment,
                file_alignment: _.file_alignment,
                major_operating_system_version: 6,
                minor_operating_system_version: 0,
                major_image_version: 0,
                minor_image_version: 0,
                major_subsystem_version: 6,
                minor_subsystem_version: 0,
                win32_version_value: 0,
                size_of_image: @intCast(max_vaddr_end),
                size_of_headers: @intCast(size_of_headers),
                check_sum: 0,
                subsystem: _.subsystem,
                dll_characteristics: _.dll_characteristics,
                size_of_stack_reserve: 0x100000,
                size_of_stack_commit: 0x1000,
                size_of_heap_reserve: 0x100000,
                size_of_heap_commit: 0x1000,
                loader_flags: 0,
                number_of_rva_and_sizes: @intCast(NUM_DATA_DIRECTORIES),
            },
            data_directories: _.data_directories,
        };
        const opt_off = pe_offset + SIZEOF_PE_MAGIC + SIZEOF_COFF_HEADER;
        * = try pwriteOptionalHeader(out, opt_off, opt);

        let si: usize = 0;
        while (si < _.sections.items.len) {
            const sp = _.sections.items[si];
            let sname: [8]u8 = [0; 8];
            const nlen = if (sp.name.len <= 8) sp.name.len else 8;
            @memcpy(sname[0..nlen], sp.name[0..nlen]);
            const sec = SectionTable{
                name: sname,
                real_name: null,
                virtual_size: if (sp.virtual_size > 0) sp.virtual_size else @intCast(sp.data.len),
                virtual_address: sp.virtual_address,
                size_of_raw_data: @intCast(raw_sizes.items[si]),
                pointer_to_raw_data: @intCast(raw_offsets.items[si]),
                pointer_to_relocations: 0,
                pointer_to_linenumbers: 0,
                number_of_relocations: 0,
                number_of_linenumbers: 0,
                characteristics: sp.characteristics,
            };
            * = try pwriteSectionTable(out, sec_table_off + si * SIZEOF_SECTION_TABLE, sec);
            if (sp.data.len > 0) {
                const roff = raw_offsets.items[si];
                @memcpy(out[roff .. roff + sp.data.len], sp.data);
            }
            si += 1;
        }

        // Compute and patch PE CheckSum
        const csum_off = opt_off + 64;
        const csum = computePeChecksum(out, csum_off);
        try pwriteU32(out, csum_off, csum, LE);

        return out;
    }
}
