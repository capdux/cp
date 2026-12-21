// Compiled ncurses terminfo binary parser (16-bit 0x011A and 32-bit 0x021E)
// 1:1 port of terminfo/src/parser/compiled.rs

const std = @import("std");
import { ManagedVec } from "cap:col";

import { TerminfoError } from "./error.cp";
import { Value } from "./capability.cp";
import { booleanName, numberName, stringName } from "./names.cp";
import { Database, Builder } from "./database.cp";

/// Standard capability section of a compiled terminfo entry.
pub struct CompiledStandard {
    pub booleans: []bool,
    pub numbers: []i32,
    pub strings: []i32,
    pub table: []const u8,
}

/// Optional extended capability section of a compiled terminfo entry.
pub struct CompiledExtended {
    pub booleans: []bool,
    pub numbers: []i32,
    pub strings: []i32,
    pub names: []i32,
    pub table: []const u8,
}

/// Parsed raw structure of a compiled terminfo binary.
pub struct CompiledDatabase {
    pub names: []const u8,
    pub standard: CompiledStandard,
    pub extended: CompiledExtended?,
    allocator: std.mem.Allocator,

    /// Releases temporary slice arrays allocated during binary parsing.
    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.standard.booleans); }
        unsafe { _.allocator.free(_.standard.numbers); }
        unsafe { _.allocator.free(_.standard.strings); }
        if (ext := _.extended) {
            unsafe { _.allocator.free(ext.booleans); }
            unsafe { _.allocator.free(ext.numbers); }
            unsafe { _.allocator.free(ext.strings); }
            unsafe { _.allocator.free(ext.names); }
        }
    }

    /// Converts this parsed binary structure into a [`Database`].
    pub fn intoDatabase(allocator: std.mem.Allocator) -> TerminfoError!Database {
        let builder = Builder.init(allocator);
        errdefer builder.deinit();

        let name_parts = ManagedVec<[]const u8>.init(allocator);

        let it = std.mem.splitScalar(u8, _.names, '|');
        while (seg := it.next()) {
            const trimmed = std.mem.trim(u8, seg, " \t\r\n");
            name_parts.push(trimmed) catch return TerminfoError.OutOfMemory;
        }
        if (name_parts.items.len == 0) {
            return TerminfoError.Parse;
        }
        * = try builder.name(name_parts.items[0]);
        if (name_parts.items.len >= 2) {
            const desc = name_parts.items[name_parts.items.len - 1];
            * = try builder.description(desc);
            if (name_parts.items.len > 2) {
                * = try builder.aliases(name_parts.items[1 .. name_parts.items.len - 1]);
            }
        }

        // Standard booleans
        let bi: usize = 0;
        while (bi < _.standard.booleans.len) : (bi += 1) {
            if (_.standard.booleans[bi]) {
                if (cname := booleanName(bi)) {
                    * = try builder.raw(cname, Value { .True = {} });
                }
            }
        }

        // Standard numbers
        let ni: usize = 0;
        while (ni < _.standard.numbers.len) : (ni += 1) {
            const val = _.standard.numbers[ni];
            if (val >= 0) {
                if (cname := numberName(ni)) {
                    * = try builder.raw(cname, Value { .Number = val });
                }
            }
        }

        // Standard strings
        let si: usize = 0;
        while (si < _.standard.strings.len) : (si += 1) {
            const offset = _.standard.strings[si];
            if (offset >= 0) {
                if (cname := stringName(si)) {
                    const off_u: usize = @as(usize, @intCast(offset));
                    if (off_u < _.standard.table.len) {
                        const tail = _.standard.table[off_u..];
                        const nul = std.mem.indexOfScalar(u8, tail, 0) orelse tail.len;
                        const owned = unsafe { allocator.dupe(u8, tail[0..nul]) } catch return TerminfoError.OutOfMemory;
                        * = builder.raw(cname, Value { .String = owned }) catch |e| {
                            unsafe { allocator.free(owned); }
                            return e;
                        };
                    }
                }
            }
        }

        // Extended capabilities
        if (ext := _.extended) {
            let valid_str_count: usize = 0;
            for (off of ext.strings) {
                if (off >= 0) {
                    valid_str_count += 1;
                }
            }

            let ext_names = ManagedVec<[]const u8>.init(allocator);
            let skip_rem = valid_str_count;
            let table_it = std.mem.splitScalar(u8, ext.table, 0);
            while (seg := table_it.next()) {
                if (skip_rem > 0) {
                    skip_rem -= 1;
                    continue;
                }
                ext_names.push(seg) catch return TerminfoError.OutOfMemory;
            }

            let ebi: usize = 0;
            while (ebi < ext.booleans.len) : (ebi += 1) {
                if (ext.booleans[ebi] and ebi < ext_names.items.len) {
                    * = try builder.raw(ext_names.items[ebi], Value { .True = {} });
                }
            }

            let eni: usize = 0;
            while (eni < ext.numbers.len) : (eni += 1) {
                const val = ext.numbers[eni];
                const name_idx = ext.booleans.len + eni;
                if (val >= 0 and name_idx < ext_names.items.len) {
                    * = try builder.raw(ext_names.items[name_idx], Value { .Number = val });
                }
            }

            let esi: usize = 0;
            while (esi < ext.strings.len) : (esi += 1) {
                const offset = ext.strings[esi];
                const name_idx = ext.booleans.len + ext.numbers.len + esi;
                if (offset >= 0 and name_idx < ext_names.items.len) {
                    const off_u: usize = @as(usize, @intCast(offset));
                    if (off_u < ext.table.len) {
                        const tail = ext.table[off_u..];
                        const nul = std.mem.indexOfScalar(u8, tail, 0) orelse tail.len;
                        const owned = unsafe { allocator.dupe(u8, tail[0..nul]) } catch return TerminfoError.OutOfMemory;
                        * = builder.raw(ext_names.items[name_idx], Value { .String = owned }) catch |e| {
                            unsafe { allocator.free(owned); }
                            return e;
                        };
                    }
                }
            }
        }

        return builder.build();
    }
}

fn readLeI16(input: []const u8, pos: *usize) -> TerminfoError!i16 {
    if (pos.* + 2 > input.len) {
        return TerminfoError.Parse;
    }
    const val = std.mem.readInt(i16, input[pos.* .. pos.* + 2][0..2], .little);
    pos.* += 2;
    return val;
}

fn readLeI32(input: []const u8, pos: *usize) -> TerminfoError!i32 {
    if (pos.* + 4 > input.len) {
        return TerminfoError.Parse;
    }
    const val = std.mem.readInt(i32, input[pos.* .. pos.* + 4][0..4], .little);
    pos.* += 4;
    return val;
}

fn readSize(input: []const u8, pos: *usize) -> TerminfoError!usize {
    const n = try readLeI16(input, pos);
    if (n == -1) {
        return 0;
    }
    if (n >= 0) {
        return @as(usize, @intCast(n));
    }
    return TerminfoError.Parse;
}

fn readBooleans(allocator: std.mem.Allocator, input: []const u8, pos: *usize, count: usize) -> TerminfoError![]bool {
    if (pos.* + count > input.len) {
        return TerminfoError.Parse;
    }
    let out = unsafe { allocator.alloc(bool, count) } catch return TerminfoError.OutOfMemory;
    let i: usize = 0;
    while (i < count) : (i += 1) {
        const b = input[pos.* + i];
        if (b == 0) {
            out[i] = false;
        } else if (b == 1) {
            out[i] = true;
        } else {
            unsafe { allocator.free(out); }
            return TerminfoError.Parse;
        }
    }
    pos.* += count;
    return out;
}

fn readCapabilities(allocator: std.mem.Allocator, input: []const u8, pos: *usize, count: usize, bits: usize) -> TerminfoError![]i32 {
    let out = unsafe { allocator.alloc(i32, count) } catch return TerminfoError.OutOfMemory;
    errdefer { unsafe { allocator.free(out); } }
    let i: usize = 0;
    while (i < count) : (i += 1) {
        const val: i32 = if (bits == 16)
            @as(i32, @intCast(try readLeI16(input, pos)))
        else
            try readLeI32(input, pos);
        if (val < -2) {
            return TerminfoError.Parse;
        }
        out[i] = val;
    }
    return out;
}

/// Parses a compiled terminfo binary buffer (supports both legacy 16-bit `0x011A` and extended 32-bit `0x021E`).
pub fn parseCompiled(allocator: std.mem.Allocator, input: []const u8) -> TerminfoError!CompiledDatabase {
    if (input.len < 12) {
        return TerminfoError.Parse;
    }
    let num_bits: usize = 16;
    if (input[0] == 0x1A and input[1] == 0x01) {
        num_bits = 16;
    } else if (input[0] == 0x1E and input[1] == 0x02) {
        num_bits = 32;
    } else {
        return TerminfoError.Parse;
    }

    let pos: usize = 2;
    const name_size = try readSize(input, &pos);
    const bool_count = try readSize(input, &pos);
    const num_count = try readSize(input, &pos);
    const str_count = try readSize(input, &pos);
    const table_size = try readSize(input, &pos);

    if (pos + name_size > input.len) {
        return TerminfoError.Parse;
    }
    const raw_names = input[pos .. pos + name_size];
    pos += name_size;
    const nul_pos = std.mem.indexOfScalar(u8, raw_names, 0) orelse return TerminfoError.Parse;
    const names_slice = raw_names[0..nul_pos];

    const booleans = try readBooleans(allocator, input, &pos, bool_count);
    errdefer { unsafe { allocator.free(booleans); } }

    if ((name_size + bool_count) % 2 != 0) {
        if (pos >= input.len) {
            return TerminfoError.Parse;
        }
        pos += 1;
    }

    const numbers = try readCapabilities(allocator, input, &pos, num_count, num_bits);
    errdefer { unsafe { allocator.free(numbers); } }

    const strings = try readCapabilities(allocator, input, &pos, str_count, 16);
    errdefer { unsafe { allocator.free(strings); } }

    if (pos + table_size > input.len) {
        return TerminfoError.Parse;
    }
    const table_slice = input[pos .. pos + table_size];
    pos += table_size;

    let extended: CompiledExtended? = null;
    if (pos < input.len) {
        let ext_pos = pos;
        if (table_size % 2 != 0 and ext_pos < input.len) {
            ext_pos += 1;
        }
        if (ext_pos + 10 <= input.len) {
            const ext_bool_count = readSize(input, &ext_pos) catch 0;
            const ext_num_count = readSize(input, &ext_pos) catch 0;
            const ext_str_count = readSize(input, &ext_pos) catch 0;
            * = readSize(input, &ext_pos) catch 0;
            const ext_table_size = readSize(input, &ext_pos) catch 0;

            if (ext_bool_count + ext_num_count + ext_str_count > 0 or ext_table_size > 0) {
                const ext_bools = readBooleans(allocator, input, &ext_pos, ext_bool_count) catch null;
                if (eb := ext_bools) {
                    if (ext_bool_count % 2 != 0 and ext_pos < input.len) {
                        ext_pos += 1;
                    }
                    const ext_nums = readCapabilities(allocator, input, &ext_pos, ext_num_count, num_bits) catch null;
                    if (en := ext_nums) {
                        const ext_strs = readCapabilities(allocator, input, &ext_pos, ext_str_count, 16) catch null;
                        if (es := ext_strs) {
                            const total_names = ext_bool_count + ext_num_count + ext_str_count;
                            const ext_names = readCapabilities(allocator, input, &ext_pos, total_names, 16) catch null;
                            if (enm := ext_names) {
                                if (ext_pos + ext_table_size <= input.len) {
                                    extended = CompiledExtended {
                                        booleans: eb,
                                        numbers: en,
                                        strings: es,
                                        names: enm,
                                        table: input[ext_pos .. ext_pos + ext_table_size],
                                    };
                                } else {
                                    unsafe { allocator.free(enm); }
                                    unsafe { allocator.free(es); }
                                    unsafe { allocator.free(en); }
                                    unsafe { allocator.free(eb); }
                                }
                            } else {
                                unsafe { allocator.free(es); }
                                unsafe { allocator.free(en); }
                                unsafe { allocator.free(eb); }
                            }
                        } else {
                            unsafe { allocator.free(en); }
                            unsafe { allocator.free(eb); }
                        }
                    } else {
                        unsafe { allocator.free(eb); }
                    }
                }
            }
        }
    }

    return CompiledDatabase {
        names: names_slice,
        standard: CompiledStandard {
            booleans: booleans,
            numbers: numbers,
            strings: strings,
            table: table_slice,
        },
        extended: extended,
        allocator: allocator,
    };
}
