// goblin/src/elf/sym_helpers.cp — ELF Symbol Table Query, Filtering, and Address Resolution Helpers

import { GoblinError } from "../error.cp";
import { bytesEqual } from "../container.cp";
import { Sym, Symtab, STB_LOCAL, STB_GLOBAL, STB_WEAK, STT_FUNC, STT_OBJECT } from "./sym.cp";
import { Strtab } from "../strtab.cp";

pub struct NamedElfSym {
    pub index: usize;
    pub name: []const u8;
    pub sym: Sym;
}

/// Finds the first symbol with exact `name` in `symtab`.
pub fn findElfSymbolByName(symtab: Symtab, strtab: Strtab, name: []const u8): NamedElfSym? {
    let i: usize = 0;
    while (i < symtab.len()) {
        if (sym := symtab.get(i)) {
            if (sname := strtab.getAt(sym.st_name)) {
                if (bytesEqual(sname, name)) {
                    return NamedElfSym{ index: i, name: sname, sym: sym };
                }
            }
        }
        i += 1;
    }
    return null;
}

/// Finds the symbol whose `[st_value, st_value + st_size)` range covers `addr`.
pub fn findElfSymbolByAddr(symtab: Symtab, strtab: Strtab, addr: u64): NamedElfSym? {
    let i: usize = 0;
    while (i < symtab.len()) {
        if (sym := symtab.get(i)) {
            if (sym.st_value != 0) {
                const end = if (sym.st_size > 0) sym.st_value +| sym.st_size else sym.st_value +| 1;
                if (addr >= sym.st_value and addr < end) {
                    const sname = strtab.getAt(sym.st_name) orelse "";
                    return NamedElfSym{ index: i, name: sname, sym: sym };
                }
            }
        }
        i += 1;
    }
    return null;
}

/// Counts defined function symbols (`STT_FUNC` with non-zero `st_shndx`).
pub fn countElfFunctions(symtab: Symtab): usize {
    let count: usize = 0;
    let i: usize = 0;
    while (i < symtab.len()) {
        if (sym := symtab.get(i)) {
            if (sym.symType() == STT_FUNC and sym.st_shndx != 0) {
                count += 1;
            }
        }
        i += 1;
    }
    return count;
}

/// Counts exported (global/weak defined) symbols in `symtab`.
pub fn countElfExports(symtab: Symtab): usize {
    let count: usize = 0;
    let i: usize = 0;
    while (i < symtab.len()) {
        if (sym := symtab.get(i)) {
            if (sym.isExport()) {
                count += 1;
            }
        }
        i += 1;
    }
    return count;
}

/// Counts imported (global/weak undefined) symbols in `symtab`.
pub fn countElfImports(symtab: Symtab): usize {
    let count: usize = 0;
    let i: usize = 0;
    while (i < symtab.len()) {
        if (sym := symtab.get(i)) {
            if (sym.isImport()) {
                count += 1;
            }
        }
        i += 1;
    }
    return count;
}

/// Collects all exported symbol names from `symtab` into a newly allocated list.
pub fn collectElfExportNames(
    allocator: std.mem.Allocator,
    symtab: Symtab,
    strtab: Strtab,
): !std.ArrayListUnmanaged([]const u8) {
    let out = std.ArrayListUnmanaged([]const u8).empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < symtab.len()) {
        if (sym := symtab.get(i)) {
            if (sym.isExport()) {
                if (sname := strtab.getAt(sym.st_name)) {
                    if (sname.len > 0) {
                        out.append(allocator, sname) catch return GoblinError.OutOfMemory;
                    }
                }
            }
        }
        i += 1;
    }
    return out;
}

/// Collects all imported symbol names from `symtab` into a newly allocated list.
pub fn collectElfImportNames(
    allocator: std.mem.Allocator,
    symtab: Symtab,
    strtab: Strtab,
): !std.ArrayListUnmanaged([]const u8) {
    let out = std.ArrayListUnmanaged([]const u8).empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < symtab.len()) {
        if (sym := symtab.get(i)) {
            if (sym.isImport()) {
                if (sname := strtab.getAt(sym.st_name)) {
                    if (sname.len > 0) {
                        out.append(allocator, sname) catch return GoblinError.OutOfMemory;
                    }
                }
            }
        }
        i += 1;
    }
    return out;
}

/// Counts symbols matching a specific binding (`STB_LOCAL`, `STB_GLOBAL`, `STB_WEAK`) and type (`STT_FUNC`, `STT_OBJECT`).
pub fn countElfSymbolsByBindAndType(symtab: Symtab, bind: u8, typ: u8): usize {
    let count: usize = 0;
    let i: usize = 0;
    while (i < symtab.len()) {
        if (sym := symtab.get(i)) {
            if (sym.bind() == bind and sym.symType() == typ) {
                count += 1;
            }
        }
        i += 1;
    }
    return count;
}

/// Returns true if `symtab` contains any global/weak function symbol.
pub fn hasGlobalFunction(symtab: Symtab): bool {
    return countElfSymbolsByBindAndType(symtab, STB_GLOBAL, STT_FUNC) > 0 or
        countElfSymbolsByBindAndType(symtab, STB_WEAK, STT_FUNC) > 0;
}

/// Returns true if `symtab` contains any local data object symbol.
pub fn hasLocalObject(symtab: Symtab): bool {
    return countElfSymbolsByBindAndType(symtab, STB_LOCAL, STT_OBJECT) > 0;
}
