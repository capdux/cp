// goblin/src/pe/exception.cp — PE x64/ARM64 Exception Directory (`.pdata` / Unwind Info)

import { GoblinError } from "../error.cp";
import { LE, preadU8, preadU16, preadU32, greadU8, greadU16, greadU32, checkedAdd } from "../container.cp";
import { DataDirectory } from "./data_directories.cp";
import { SectionTable } from "./section_table.cp";
import { PeOptions } from "./options.cp";
import { findOffset } from "./utils.cp";

pub const SIZEOF_RUNTIME_FUNCTION: usize = 12;

// Unwind info flags
pub const UNW_FLAG_NHANDLER: u8 = 0x0;
pub const UNW_FLAG_EHANDLER: u8 = 0x1;
pub const UNW_FLAG_UHANDLER: u8 = 0x2;
pub const UNW_FLAG_CHAININFO: u8 = 0x4;

// Unwind operation codes (x64)
pub const UWOP_PUSH_NONVOL: u8 = 0;
pub const UWOP_ALLOC_LARGE: u8 = 1;
pub const UWOP_ALLOC_SMALL: u8 = 2;
pub const UWOP_SET_FPREG: u8 = 3;
pub const UWOP_SAVE_NONVOL: u8 = 4;
pub const UWOP_SAVE_NONVOL_FAR: u8 = 5;
pub const UWOP_EPILOG: u8 = 6;
pub const UWOP_SPARE_CODE: u8 = 7;
pub const UWOP_SAVE_XMM128: u8 = 8;
pub const UWOP_SAVE_XMM128_FAR: u8 = 9;
pub const UWOP_PUSH_MACHFRAME: u8 = 10;

pub fn x64RegisterName(reg: u8): []const u8 {
    switch (reg) {
        0 => return "RAX",
        1 => return "RCX",
        2 => return "RDX",
        3 => return "RBX",
        4 => return "RSP",
        5 => return "RBP",
        6 => return "RSI",
        7 => return "RDI",
        8 => return "R8",
        9 => return "R9",
        10 => return "R10",
        11 => return "R11",
        12 => return "R12",
        13 => return "R13",
        14 => return "R14",
        15 => return "R15",
        else => return "UNKNOWN_REG",
    }
}

pub fn unwindOpToStr(op: u8): []const u8 {
    switch (op) {
        UWOP_PUSH_NONVOL => return "UWOP_PUSH_NONVOL",
        UWOP_ALLOC_LARGE => return "UWOP_ALLOC_LARGE",
        UWOP_ALLOC_SMALL => return "UWOP_ALLOC_SMALL",
        UWOP_SET_FPREG => return "UWOP_SET_FPREG",
        UWOP_SAVE_NONVOL => return "UWOP_SAVE_NONVOL",
        UWOP_SAVE_NONVOL_FAR => return "UWOP_SAVE_NONVOL_FAR",
        UWOP_EPILOG => return "UWOP_EPILOG",
        UWOP_SPARE_CODE => return "UWOP_SPARE_CODE",
        UWOP_SAVE_XMM128 => return "UWOP_SAVE_XMM128",
        UWOP_SAVE_XMM128_FAR => return "UWOP_SAVE_XMM128_FAR",
        UWOP_PUSH_MACHFRAME => return "UWOP_PUSH_MACHFRAME",
        else => return "UWOP_UNKNOWN",
    }
}

/// x64 `RUNTIME_FUNCTION` entry in `.pdata` (12 bytes).
pub struct RuntimeFunction {
    pub begin_address: u32;
    pub end_address: u32;
    pub unwind_info_address: u32;

    pub static fn parse(bytes: []const u8, offset: *usize): !RuntimeFunction {
        const begin_address = try greadU32(bytes, offset, LE);
        const end_address = try greadU32(bytes, offset, LE);
        const unwind_info_address = try greadU32(bytes, offset, LE);
        return RuntimeFunction{
            begin_address: begin_address,
            end_address: end_address,
            unwind_info_address: unwind_info_address,
        };
    }

    pub fn contains(rva: u32): bool {
        return rva >= _.begin_address and rva < _.end_address;
    }

    pub fn codeSize(): u32 {
        if (_.end_address <= _.begin_address) return 0;
        return _.end_address - _.begin_address;
    }
}

/// Decoded x64 Unwind Operation.
pub union(enum) UnwindOperation {
    PushNonVolatile: u8,
    AllocLarge: u32,
    AllocSmall: u32,
    SetFPRegister: void,
    SaveNonVolatile: struct { register: u8, stack_offset: u32 },
    SaveXMM128: struct { register: u8, stack_offset: u32 },
    Epilog: struct { flags: u8, offset: u8 },
    PushMachineFrame: bool,
    Unknown: u8,
}

pub struct UnwindCode {
    pub code_offset: u8;
    pub operation: UnwindOperation;
}

/// Parsed x64 `UNWIND_INFO` structure.
pub struct UnwindInfo {
    pub version: u8;
    pub flags: u8;
    pub size_of_prolog: u8;
    pub count_of_codes: u8;
    pub frame_register: u8;
    pub frame_offset: u8;
    pub unwind_codes: std.ArrayListUnmanaged(UnwindCode);
    pub exception_handler_rva: u32?;
    pub chained_function: RuntimeFunction?;
    pub allocator: std.mem.Allocator;

    pub static fn parse(allocator: std.mem.Allocator, bytes: []const u8, offset: usize): !UnwindInfo {
        if (offset + 4 > bytes.len) return GoblinError.BufferTooShort;
        let off: usize = offset + 0;
        const ver_flags = try greadU8(bytes, *off);
        const version = ver_flags & 0x07;
        const flags = ver_flags >> 3;
        const size_of_prolog = try greadU8(bytes, *off);
        const count_of_codes = try greadU8(bytes, *off);
        const frame_reg_off = try greadU8(bytes, *off);
        const frame_register = frame_reg_off & 0x0f;
        const frame_offset = (frame_reg_off >> 4) * 16;

        let unwind_codes = std.ArrayListUnmanaged(UnwindCode).empty;
        errdefer unwind_codes.deinit(allocator);

        const codes_end = try checkedAdd(off, @as(usize, count_of_codes) * 2);
        if (codes_end > bytes.len) return GoblinError.BufferTooShort;

        let idx: usize = 0;
        while (idx < @as(usize, count_of_codes)) {
            const slot_off = off + idx * 2;
            const code_offset = try preadU8(bytes, slot_off);
            const op_info_byte = try preadU8(bytes, slot_off + 1);
            const op_code = op_info_byte & 0x0f;
            const op_info = op_info_byte >> 4;
            idx += 1;

            switch (op_code) {
                UWOP_PUSH_NONVOL => {
                    unwind_codes.append(allocator, UnwindCode{
                        code_offset: code_offset,
                        operation: UnwindOperation{ PushNonVolatile: op_info },
                    }) catch return GoblinError.OutOfMemory;
                },
                UWOP_ALLOC_LARGE => {
                    let alloc_size: u32 = 0;
                    if (op_info == 0 and idx < @as(usize, count_of_codes)) {
                        alloc_size = @as(u32, try preadU16(bytes, off + idx * 2, LE)) * 8;
                        idx += 1;
                    } else if (op_info == 1 and idx + 1 < @as(usize, count_of_codes)) {
                        alloc_size = try preadU32(bytes, off + idx * 2, LE);
                        idx += 2;
                    }
                    unwind_codes.append(allocator, UnwindCode{
                        code_offset: code_offset,
                        operation: UnwindOperation{ AllocLarge: alloc_size },
                    }) catch return GoblinError.OutOfMemory;
                },
                UWOP_ALLOC_SMALL => {
                    const alloc_size: u32 = (@as(u32, op_info) * 8) + 8;
                    unwind_codes.append(allocator, UnwindCode{
                        code_offset: code_offset,
                        operation: UnwindOperation{ AllocSmall: alloc_size },
                    }) catch return GoblinError.OutOfMemory;
                },
                UWOP_SET_FPREG => {
                    unwind_codes.append(allocator, UnwindCode{
                        code_offset: code_offset,
                        operation: UnwindOperation.SetFPRegister,
                    }) catch return GoblinError.OutOfMemory;
                },
                UWOP_SAVE_NONVOL => {
                    let stack_off: u32 = 0;
                    if (idx < @as(usize, count_of_codes)) {
                        stack_off = @as(u32, try preadU16(bytes, off + idx * 2, LE)) * 8;
                        idx += 1;
                    }
                    unwind_codes.append(allocator, UnwindCode{
                        code_offset: code_offset,
                        operation: UnwindOperation{ SaveNonVolatile: .{ register: op_info, stack_offset: stack_off } },
                    }) catch return GoblinError.OutOfMemory;
                },
                UWOP_SAVE_NONVOL_FAR => {
                    let stack_off: u32 = 0;
                    if (idx + 1 < @as(usize, count_of_codes)) {
                        stack_off = try preadU32(bytes, off + idx * 2, LE);
                        idx += 2;
                    }
                    unwind_codes.append(allocator, UnwindCode{
                        code_offset: code_offset,
                        operation: UnwindOperation{ SaveNonVolatile: .{ register: op_info, stack_offset: stack_off } },
                    }) catch return GoblinError.OutOfMemory;
                },
                UWOP_SAVE_XMM128 => {
                    let stack_off: u32 = 0;
                    if (idx < @as(usize, count_of_codes)) {
                        stack_off = @as(u32, try preadU16(bytes, off + idx * 2, LE)) * 16;
                        idx += 1;
                    }
                    unwind_codes.append(allocator, UnwindCode{
                        code_offset: code_offset,
                        operation: UnwindOperation{ SaveXMM128: .{ register: op_info, stack_offset: stack_off } },
                    }) catch return GoblinError.OutOfMemory;
                },
                UWOP_SAVE_XMM128_FAR => {
                    let stack_off: u32 = 0;
                    if (idx + 1 < @as(usize, count_of_codes)) {
                        stack_off = try preadU32(bytes, off + idx * 2, LE);
                        idx += 2;
                    }
                    unwind_codes.append(allocator, UnwindCode{
                        code_offset: code_offset,
                        operation: UnwindOperation{ SaveXMM128: .{ register: op_info, stack_offset: stack_off } },
                    }) catch return GoblinError.OutOfMemory;
                },
                UWOP_EPILOG => {
                    unwind_codes.append(allocator, UnwindCode{
                        code_offset: code_offset,
                        operation: UnwindOperation{ Epilog: .{ flags: op_info, offset: code_offset } },
                    }) catch return GoblinError.OutOfMemory;
                },
                UWOP_PUSH_MACHFRAME => {
                    unwind_codes.append(allocator, UnwindCode{
                        code_offset: code_offset,
                        operation: UnwindOperation{ PushMachineFrame: op_info != 0 },
                    }) catch return GoblinError.OutOfMemory;
                },
                else => {
                    unwind_codes.append(allocator, UnwindCode{
                        code_offset: code_offset,
                        operation: UnwindOperation{ Unknown: op_code },
                    }) catch return GoblinError.OutOfMemory;
                },
            }
        }

        // Align to 4-byte boundary after unwind codes array
        let tail_off = codes_end;
        if ((count_of_codes & 1) != 0) {
            tail_off += 2;
        }

        let handler_rva: u32? = null;
        let chained: RuntimeFunction? = null;
        if ((flags & UNW_FLAG_CHAININFO) != 0) {
            if (tail_off + SIZEOF_RUNTIME_FUNCTION <= bytes.len) {
                let coff: usize = tail_off + 0;
                chained = RuntimeFunction.parse(bytes, *coff) catch null;
            }
        } else if ((flags & (UNW_FLAG_EHANDLER | UNW_FLAG_UHANDLER)) != 0) {
            if (tail_off + 4 <= bytes.len) {
                handler_rva = preadU32(bytes, tail_off, LE) catch null;
            }
        }

        return UnwindInfo{
            version: version,
            flags: flags,
            size_of_prolog: size_of_prolog,
            count_of_codes: count_of_codes,
            frame_register: frame_register,
            frame_offset: frame_offset,
            unwind_codes: unwind_codes,
            exception_handler_rva: handler_rva,
            chained_function: chained,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.unwind_codes.deinit(_.allocator);
    }
}

/// Parsed PE Exception Table (`.pdata`).
pub struct ExceptionData {
    pub functions: std.ArrayListUnmanaged(RuntimeFunction);
    pub allocator: std.mem.Allocator;

    pub static fn parse(
        allocator: std.mem.Allocator,
        bytes: []const u8,
        dd: DataDirectory,
        sections: []const SectionTable,
        file_alignment: u32,
        opts: PeOptions,
    ): !ExceptionData {
        let functions = std.ArrayListUnmanaged(RuntimeFunction).empty;
        errdefer functions.deinit(allocator);

        const dir_off = findOffset(@as(usize, dd.virtual_address), sections, file_alignment, opts) orelse return GoblinError.Malformed;
        const dir_end = try checkedAdd(dir_off, @as(usize, dd.size));
        if (dir_end > bytes.len) return GoblinError.BufferTooShort;

        let cur: usize = dir_off + 0;
        while (cur + SIZEOF_RUNTIME_FUNCTION <= dir_end) {
            const rf = try RuntimeFunction.parse(bytes, *cur);
            if (rf.begin_address == 0 and rf.end_address == 0 and rf.unwind_info_address == 0) break;
            functions.append(allocator, rf) catch return GoblinError.OutOfMemory;
        }

        return ExceptionData{ functions: functions, allocator: allocator };
    }

    pub fn deinit(*_) {
        _.functions.deinit(_.allocator);
    }

    pub fn len(): usize {
        return _.functions.items.len;
    }

    pub fn findFunction(rva: u32): RuntimeFunction? {
        let i: usize = 0;
        while (i < _.functions.items.len) {
            if (_.functions.items[i].contains(rva)) {
                return _.functions.items[i];
            }
            i += 1;
        }
        return null;
    }
}
