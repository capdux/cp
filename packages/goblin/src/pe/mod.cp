// goblin/src/pe/mod.cp — High-level PE32 / PE32+ and COFF Object parsers

import { GoblinError } from "../error.cp";
import { LE, preadU32, checkedAdd, checkedMul } from "../container.cp";
import { Strtab } from "../strtab.cp";
import { PeHeader, CoffHeader } from "./header.cp";
import { isDll } from "./characteristic.cp";
import { SectionTable } from "./section_table.cp";
import { PeOptions } from "./options.cp";
import { ExportData } from "./export.cp";
import { ImportData } from "./import.cp";
import { BaseRelocations } from "./relocation.cp";
import { DebugData } from "./debug.cp";
import { ExceptionData } from "./exception.cp";
import { ResourceData } from "./resource.cp";
import { CoffSymbolTable, SIZEOF_COFF_SYMBOL } from "./symbol.cp";
import { TlsData } from "./tls.cp";
import { LoadConfigData } from "./load_config.cp";
import { AttributeCertificate, parseCertificates } from "./certificate_table.cp";
import { Cor20Header } from "./clr.cp";

/// High-level parsed PE32 / PE32+ binary.
pub struct PE {
    pub header: PeHeader;
    pub sections: std.ArrayListUnmanaged(SectionTable);
    pub size: usize;
    pub name: ([]const u8)?;
    pub is_lib: bool;
    pub is_64: bool;
    pub entry: usize;
    pub image_base: u64;
    pub export_data: ExportData?;
    pub import_data: ImportData?;
    pub base_relocations: BaseRelocations?;
    pub debug_data: DebugData?;
    pub exception_data: ExceptionData?;
    pub resource_data: ResourceData?;
    pub tls_data: TlsData?;
    pub load_config: LoadConfigData?;
    pub certificates: std.ArrayListUnmanaged(AttributeCertificate);
    pub clr_header: Cor20Header?;
    pub allocator: std.mem.Allocator;

    pub static fn parse(allocator: std.mem.Allocator, bytes: []const u8): !PE {
        return PE.parseWithOpts(allocator, bytes, PeOptions.defaultOptions());
    }

    pub static fn parseWithOpts(allocator: std.mem.Allocator, bytes: []const u8, opts: PeOptions): !PE {
        const header = try PeHeader.parse(bytes);
        const permissive = opts.isPermissive();

        const sections = try SectionTable.parseAll(
            allocator,
            bytes,
            header.sections_offset,
            @as(usize, header.coff_header.number_of_sections),
            null,
        );
        errdefer {
            let s = sections;
            s.deinit(allocator);
        }

        const is_lib = isDll(header.coff_header.characteristics);
        let is_64 = false;
        let entry: usize = 0;
        let image_base: u64 = 0;
        let file_alignment: u32 = 512;
        let export_data: ExportData? = null;
        let import_data: ImportData? = null;
        let base_relocations: BaseRelocations? = null;
        let debug_data: DebugData? = null;
        let exception_data: ExceptionData? = null;
        let resource_data: ResourceData? = null;
        let tls_data: TlsData? = null;
        let load_config: LoadConfigData? = null;
        let certificates = std.ArrayListUnmanaged(AttributeCertificate).empty;
        let clr_header: Cor20Header? = null;
        let name: ([]const u8)? = null;

        if (opt := header.optional_header) {
            is_64 = opt.is64();
            entry = @intCast(opt.standard_fields.address_of_entry_point);
            image_base = opt.windows_fields.image_base;
            file_alignment = opt.windows_fields.file_alignment;
            const dirs = opt.data_directories;

            if (dd := dirs.getExportTable()) {
                if (permissive) {
                    export_data = ExportData.parse(allocator, bytes, dd, sections.items, file_alignment, opts) catch null;
                } else {
                    export_data = try ExportData.parse(allocator, bytes, dd, sections.items, file_alignment, opts);
                }
                if (ed := export_data) {
                    name = ed.name;
                }
            }
            if (dd := dirs.getImportTable()) {
                if (permissive) {
                    import_data = ImportData.parse(allocator, bytes, dd, sections.items, file_alignment, is_64, opts) catch null;
                } else {
                    import_data = try ImportData.parse(allocator, bytes, dd, sections.items, file_alignment, is_64, opts);
                }
            }
            if (dd := dirs.getBaseRelocationTable()) {
                base_relocations = BaseRelocations.parse(allocator, bytes, dd, sections.items, file_alignment, opts) catch null;
            }
            if (dd := dirs.getDebugTable()) {
                debug_data = DebugData.parse(bytes, dd, sections.items, file_alignment, opts) catch null;
            }
            if (dd := dirs.getExceptionTable()) {
                exception_data = ExceptionData.parse(allocator, bytes, dd, sections.items, file_alignment, opts) catch null;
            }
            if (dd := dirs.getResourceTable()) {
                resource_data = ResourceData.parse(allocator, bytes, dd, sections.items, file_alignment, opts) catch null;
            }
            if (opts.parse_tls_data) {
                if (dd := dirs.getTlsTable()) {
                    tls_data = TlsData.parse(allocator, bytes, image_base, dd, sections.items, file_alignment, is_64, opts) catch null;
                }
            }
            if (dd := dirs.getLoadConfigTable()) {
                load_config = LoadConfigData.parse(bytes, dd, sections.items, file_alignment, is_64, opts) catch null;
            }
            if (opts.parse_attribute_certificates) {
                if (dd := dirs.getCertificateTable()) {
                    certificates = parseCertificates(allocator, bytes, dd) catch std.ArrayListUnmanaged(AttributeCertificate).empty;
                }
            }
            if (dd := dirs.getClrRuntimeHeader()) {
                clr_header = Cor20Header.parse(bytes, dd, sections.items, file_alignment, opts) catch null;
            }
        }

        return PE{
            header: header,
            sections: sections,
            size: bytes.len,
            name: name,
            is_lib: is_lib,
            is_64: is_64,
            entry: entry,
            image_base: image_base,
            export_data: export_data,
            import_data: import_data,
            base_relocations: base_relocations,
            debug_data: debug_data,
            exception_data: exception_data,
            resource_data: resource_data,
            tls_data: tls_data,
            load_config: load_config,
            certificates: certificates,
            clr_header: clr_header,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.sections.deinit(_.allocator);
        if (_.export_data != null) _.export_data.?.deinit();
        if (_.import_data != null) _.import_data.?.deinit();
        if (_.base_relocations != null) _.base_relocations.?.deinit();
        if (_.exception_data != null) _.exception_data.?.deinit();
        if (_.resource_data != null) _.resource_data.?.deinit();
        if (_.tls_data != null) _.tls_data.?.deinit();
        _.certificates.deinit(_.allocator);
    }
}

/// High-level parsed COFF Object file (`.obj`).
pub struct Coff {
    pub header: CoffHeader;
    pub sections: std.ArrayListUnmanaged(SectionTable);
    pub symbols: CoffSymbolTable?;
    pub strings: Strtab;
    pub allocator: std.mem.Allocator;

    pub static fn parse(allocator: std.mem.Allocator, bytes: []const u8): !Coff {
        let off: usize = 0;
        const header = try CoffHeader.parse(bytes, *off);
        const sections_off = try checkedAdd(off, @as(usize, header.size_of_optional_header));

        let symbols: CoffSymbolTable? = null;
        let strings = Strtab.empty();
        errdefer strings.deinit();

        if (header.pointer_to_symbol_table > 0 and header.number_of_symbols > 0) {
            const sym_off: usize = @as(usize, header.pointer_to_symbol_table);
            const sym_count: usize = @as(usize, header.number_of_symbols);
            symbols = try CoffSymbolTable.parse(bytes, sym_off, sym_count);

            const strtab_off = try checkedAdd(sym_off, try checkedMul(sym_count, SIZEOF_COFF_SYMBOL));
            if (strtab_off + 4 <= bytes.len) {
                const strtab_len: usize = @as(usize, try preadU32(bytes, strtab_off, LE));
                if (strtab_len >= 4 and strtab_off + strtab_len <= bytes.len) {
                    strings = try Strtab.parse(allocator, bytes, strtab_off, strtab_len, 0);
                }
            }
        }

        const sections = try SectionTable.parseAll(
            allocator,
            bytes,
            sections_off,
            @as(usize, header.number_of_sections),
            strings,
        );

        return Coff{
            header: header,
            sections: sections,
            symbols: symbols,
            strings: strings,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.sections.deinit(_.allocator);
        _.strings.deinit();
    }
}
