// goblin/src/pe/export_import_ext.cp — PE Export/Import Lookup & Address Conversion Utilities

import { bytesEqual } from "../container.cp";
import { SectionTable } from "./section_table.cp";
import { ExportData, PeExport } from "./export.cp";
import { ImportData, PeImport } from "./import.cp";

/// Converts a virtual address (VA) to an RVA given `image_base`.
pub fn vaToRva(va: u64, image_base: u64): usize? {
    if (va < image_base) return null;
    return @intCast(va - image_base);
}

/// Converts an RVA to a virtual address (VA) given `image_base`.
pub fn rvaToVa(rva: usize, image_base: u64): u64 {
    return image_base +| @as(u64, rva);
}

/// Finds the index of the PE section containing `rva`.
pub fn rvaToSectionIndex(rva: usize, sections: []const SectionTable): usize? {
    let i: usize = 0;
    while (i < sections.len) {
        const sec = sections[i];
        const start: usize = @as(usize, sec.virtual_address);
        const span: usize = if (sec.virtual_size > 0) @as(usize, sec.virtual_size) else @as(usize, sec.size_of_raw_data);
        if (rva >= start and rva < start +| span) {
            return i;
        }
        i += 1;
    }
    return null;
}

/// Translates a raw file offset back into an RVA using the PE section table.
pub fn offsetToRva(file_offset: usize, sections: []const SectionTable): usize? {
    let i: usize = 0;
    while (i < sections.len) {
        const sec = sections[i];
        const raw_start: usize = @as(usize, sec.pointer_to_raw_data);
        const raw_size: usize = @as(usize, sec.size_of_raw_data);
        if (raw_size > 0 and file_offset >= raw_start and file_offset < raw_start +| raw_size) {
            return @as(usize, sec.virtual_address) + (file_offset - raw_start);
        }
        i += 1;
    }
    return null;
}

/// Finds a PE export by exact symbol name.
pub fn findExportByName(ed: ExportData, name: []const u8): PeExport? {
    let i: usize = 0;
    while (i < ed.exports.items.len) {
        const exp = ed.exports.items[i];
        if (ename := exp.name) {
            if (bytesEqual(ename, name)) {
                return exp;
            }
        }
        i += 1;
    }
    return null;
}

/// Finds a PE export by ordinal number.
pub fn findExportByOrdinal(ed: ExportData, ordinal: u32): PeExport? {
    let i: usize = 0;
    while (i < ed.exports.items.len) {
        if (ed.exports.items[i].ordinal == ordinal) {
            return ed.exports.items[i];
        }
        i += 1;
    }
    return null;
}

/// Finds a PE import by symbol name.
pub fn findImportByName(imp: ImportData, name: []const u8): PeImport? {
    let i: usize = 0;
    while (i < imp.imports.items.len) {
        if (!imp.imports.items[i].is_ordinal and bytesEqual(imp.imports.items[i].name, name)) {
            return imp.imports.items[i];
        }
        i += 1;
    }
    return null;
}

/// Counts how many symbols are imported from a specific DLL name.
pub fn countImportsByDll(imp: ImportData, dll_name: []const u8): usize {
    let count: usize = 0;
    let i: usize = 0;
    while (i < imp.imports.items.len) {
        if (bytesEqual(imp.imports.items[i].dll, dll_name)) {
            count += 1;
        }
        i += 1;
    }
    return count;
}
