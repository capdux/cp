// goblin/src/pe/exception_arm64.cp — PE ARM64 Exception/Unwind Info & x64 SEH Scope Tables

import { GoblinError } from "../error.cp";
import { LE, preadU8, preadU16, preadU32, greadU8, greadU32, checkedAdd } from "../container.cp";

pub const SIZEOF_ARM64_RUNTIME_FUNCTION: usize = 8;
pub const SIZEOF_SEH_SCOPE_RECORD: usize = 16;

// ARM64 Runtime Function flag values (bits 0..1 of unwind_data)
pub const ARM64_PDATA_REF_TO_FULL_XDATA: u32 = 0;
pub const ARM64_PDATA_PACKED_UNWIND_FUNCTION: u32 = 1;
pub const ARM64_PDATA_PACKED_UNWIND_FRAGMENT: u32 = 2;

/// x64 C_SPECIFIC_HANDLER Scope Record (`SCOPE_RECORD`, 16 bytes).
pub struct ScopeRecord {
    pub begin_address: u32;
    pub end_address: u32;
    pub handler_address: u32;
    pub jump_target: u32;

    pub static fn parse(bytes: []const u8, offset: *usize): !ScopeRecord {
        const begin_address = try greadU32(bytes, offset, LE);
        const end_address = try greadU32(bytes, offset, LE);
        const handler_address = try greadU32(bytes, offset, LE);
        const jump_target = try greadU32(bytes, offset, LE);
        return ScopeRecord{
            begin_address: begin_address,
            end_address: end_address,
            handler_address: handler_address,
            jump_target: jump_target,
        };
    }

    pub fn isFinally(): bool {
        return _.jump_target == 0;
    }
}

/// x64 SEH Scope Table (`SCOPE_TABLE`).
pub struct ScopeTable {
    pub count: u32;
    pub records: std.ArrayListUnmanaged(ScopeRecord);
    pub allocator: std.mem.Allocator;

    pub static fn parse(allocator: std.mem.Allocator, bytes: []const u8, offset: usize): !ScopeTable {
        if (offset + 4 > bytes.len) return GoblinError.BufferTooShort;
        let off: usize = offset + 0;
        const count = try greadU32(bytes, *off, LE);
        let records = std.ArrayListUnmanaged(ScopeRecord).empty;
        errdefer records.deinit(allocator);

        let i: u32 = 0;
        while (i < count and off + SIZEOF_SEH_SCOPE_RECORD <= bytes.len) {
            const rec = try ScopeRecord.parse(bytes, *off);
            records.append(allocator, rec) catch return GoblinError.OutOfMemory;
            i += 1;
        }
        return ScopeTable{ count: count, records: records, allocator: allocator };
    }

    pub fn deinit(*_) {
        _.records.deinit(_.allocator);
    }
}

/// ARM64 `.pdata` entry (`IMAGE_ARM64_RUNTIME_FUNCTION_ENTRY`, 8 bytes).
pub struct Arm64RuntimeFunction {
    pub begin_address: u32;
    pub unwind_data: u32;

    pub static fn parse(bytes: []const u8, offset: *usize): !Arm64RuntimeFunction {
        const begin_address = try greadU32(bytes, offset, LE);
        const unwind_data = try greadU32(bytes, offset, LE);
        return Arm64RuntimeFunction{
            begin_address: begin_address,
            unwind_data: unwind_data,
        };
    }

    pub fn flag(): u32 {
        return _.unwind_data & 0x3;
    }

    pub fn isPacked(): bool {
        const f = _.flag();
        return f == ARM64_PDATA_PACKED_UNWIND_FUNCTION or f == ARM64_PDATA_PACKED_UNWIND_FRAGMENT;
    }

    pub fn xdataRva(): u32? {
        if (_.flag() != ARM64_PDATA_REF_TO_FULL_XDATA) return null;
        return _.unwind_data & ~@as(u32, 0x3);
    }

    pub fn packedUnwindData(): Arm64PackedUnwindData? {
        if (!_.isPacked()) return null;
        return Arm64PackedUnwindData.decode(_.unwind_data);
    }
}

/// Decoded ARM64 packed unwind data (30-bit bitfield).
pub struct Arm64PackedUnwindData {
    pub flag: u8;
    pub function_length: u32;
    pub reg_f: u8;
    pub reg_i: u8;
    pub h: bool;
    pub cr: u8;
    pub frame_size: u32;

    pub static fn decode(word: u32): Arm64PackedUnwindData {
        return Arm64PackedUnwindData{
            flag: @truncate(word & 0x3),
            function_length: ((word >> 2) & 0x7ff) * 4,
            reg_f: @truncate((word >> 13) & 0x7),
            reg_i: @truncate((word >> 16) & 0xf),
            h: ((word >> 20) & 0x1) != 0,
            cr: @truncate((word >> 21) & 0x3),
            frame_size: ((word >> 23) & 0x1ff) * 16,
        };
    }

    pub fn usesFramePointer(): bool {
        return _.cr == 3;
    }

    pub fn savesLinkRegister(): bool {
        return _.cr == 1 or _.cr == 2 or _.cr == 3;
    }
}

/// ARM64 `.xdata` epilog scope descriptor (4 bytes).
pub struct Arm64EpilogScope {
    pub epilog_start_offset: u32;
    pub epilog_start_index: u16;

    pub static fn parse(bytes: []const u8, offset: *usize): !Arm64EpilogScope {
        const word = try greadU32(bytes, offset, LE);
        return Arm64EpilogScope{
            epilog_start_offset: (word & 0x3ffff) * 4,
            epilog_start_index: @truncate((word >> 22) & 0x3ff),
        };
    }
}

/// ARM64 `.xdata` unwind code operations.
pub union(enum) Arm64UnwindCode {
    AllocS: u32,
    SaveR19R20X: u32,
    SaveFpLr: u32,
    SaveFpLrX: u32,
    AllocM: u32,
    SaveRegP: struct { reg: u8, offset: u32 },
    SaveRegPX: struct { reg: u8, offset: u32 },
    SaveReg: struct { reg: u8, offset: u32 },
    SaveRegX: struct { reg: u8, offset: u32 },
    SaveLrPair: struct { reg: u8, offset: u32 },
    SaveFRegP: struct { reg: u8, offset: u32 },
    SaveFRegPX: struct { reg: u8, offset: u32 },
    SaveFReg: struct { reg: u8, offset: u32 },
    SaveFRegX: struct { reg: u8, offset: u32 },
    AllocL: u32,
    SetFp: void,
    AddFp: u32,
    Nop: void,
    End: void,
    EndC: void,
    SaveNext: void,
    PacSignLr: void,
    Unknown: u8,
}

/// Full ARM64 `.xdata` Unwind Info record.
pub struct Arm64UnwindInfo {
    pub function_length: u32;
    pub version: u8;
    pub has_exception_data: bool;
    pub single_epilog_packed: bool;
    pub epilog_count: u16;
    pub code_words: u8;
    pub epilog_scopes: std.ArrayListUnmanaged(Arm64EpilogScope);
    pub unwind_codes: std.ArrayListUnmanaged(Arm64UnwindCode);
    pub exception_handler_rva: u32?;
    pub allocator: std.mem.Allocator;

    pub static fn parse(allocator: std.mem.Allocator, bytes: []const u8, offset: usize): !Arm64UnwindInfo {
        if (offset + 4 > bytes.len) return GoblinError.BufferTooShort;
        let cur: usize = offset + 0;
        const header = try greadU32(bytes, *cur, LE);

        const function_length = (header & 0x3ffff) * 4;
        const version: u8 = @truncate((header >> 18) & 0x3);
        const has_x = ((header >> 20) & 0x1) != 0;
        const e_bit = ((header >> 21) & 0x1) != 0;
        let epilog_count: u16 = @truncate((header >> 22) & 0x1f);
        let code_words: u8 = @truncate((header >> 27) & 0x1f);

        if (epilog_count == 0 and code_words == 0) {
            const ext = try greadU32(bytes, *cur, LE);
            epilog_count = @truncate(ext & 0xffff);
            code_words = @truncate((ext >> 16) & 0xff);
        }

        let epilog_scopes = std.ArrayListUnmanaged(Arm64EpilogScope).empty;
        errdefer epilog_scopes.deinit(allocator);
        if (!e_bit) {
            let i: u16 = 0;
            while (i < epilog_count) {
                const scope = try Arm64EpilogScope.parse(bytes, *cur);
                epilog_scopes.append(allocator, scope) catch return GoblinError.OutOfMemory;
                i += 1;
            }
        }

        const code_bytes_len = @as(usize, code_words) * 4;
        const code_end = try checkedAdd(cur, code_bytes_len);
        if (code_end > bytes.len) return GoblinError.BufferTooShort;

        let unwind_codes = std.ArrayListUnmanaged(Arm64UnwindCode).empty;
        errdefer unwind_codes.deinit(allocator);

        let cp = cur;
        while (cp < code_end) {
            const b0 = try preadU8(bytes, cp);
            cp += 1;
            if ((b0 & 0xe0) == 0x00) {
                // alloc_s: 000xxxxx
                const sz = @as(u32, b0 & 0x1f) * 16;
                unwind_codes.append(allocator, Arm64UnwindCode{ AllocS: sz }) catch return GoblinError.OutOfMemory;
            } else if ((b0 & 0xe0) == 0x20) {
                // save_r19r20_x: 001zzzzz
                const off_val = @as(u32, b0 & 0x1f) * 8;
                unwind_codes.append(allocator, Arm64UnwindCode{ SaveR19R20X: off_val }) catch return GoblinError.OutOfMemory;
            } else if ((b0 & 0xc0) == 0x40) {
                // save_fplr: 01zzzzzz
                const off_val = @as(u32, b0 & 0x3f) * 8;
                unwind_codes.append(allocator, Arm64UnwindCode{ SaveFpLr: off_val }) catch return GoblinError.OutOfMemory;
            } else if ((b0 & 0xc0) == 0x80) {
                // save_fplr_x: 10zzzzzz
                const off_val = (@as(u32, b0 & 0x3f) + 1) * 8;
                unwind_codes.append(allocator, Arm64UnwindCode{ SaveFpLrX: off_val }) catch return GoblinError.OutOfMemory;
            } else if ((b0 & 0xf8) == 0xc0 and cp < code_end) {
                // alloc_m: 11000xxx xxxxxxxx
                const b1 = try preadU8(bytes, cp);
                cp += 1;
                const sz = ((@as(u32, b0 & 0x07) << 8) | @as(u32, b1)) * 16;
                unwind_codes.append(allocator, Arm64UnwindCode{ AllocM: sz }) catch return GoblinError.OutOfMemory;
            } else if ((b0 & 0xfc) == 0xc8 and cp < code_end) {
                // save_regp / save_regp_x
                const b1 = try preadU8(bytes, cp);
                cp += 1;
                const reg: u8 = @as(u8, 19) + (((b0 & 0x03) << 2) | (b1 >> 6));
                const off_val = @as(u32, b1 & 0x3f) * 8;
                unwind_codes.append(allocator, Arm64UnwindCode{ SaveRegP: .{ reg: reg, offset: off_val } }) catch return GoblinError.OutOfMemory;
            } else if ((b0 & 0xfc) == 0xcc and cp < code_end) {
                const b1 = try preadU8(bytes, cp);
                cp += 1;
                const reg: u8 = @as(u8, 19) + (((b0 & 0x03) << 2) | (b1 >> 6));
                const off_val = (@as(u32, b1 & 0x3f) + 1) * 8;
                unwind_codes.append(allocator, Arm64UnwindCode{ SaveRegPX: .{ reg: reg, offset: off_val } }) catch return GoblinError.OutOfMemory;
            } else if ((b0 & 0xfc) == 0xd0 and cp < code_end) {
                const b1 = try preadU8(bytes, cp);
                cp += 1;
                const reg: u8 = @as(u8, 19) + (((b0 & 0x03) << 2) | (b1 >> 6));
                const off_val = @as(u32, b1 & 0x3f) * 8;
                unwind_codes.append(allocator, Arm64UnwindCode{ SaveReg: .{ reg: reg, offset: off_val } }) catch return GoblinError.OutOfMemory;
            } else if ((b0 & 0xfe) == 0xd4 and cp < code_end) {
                const b1 = try preadU8(bytes, cp);
                cp += 1;
                const reg: u8 = @as(u8, 19) + (((b0 & 0x01) << 3) | (b1 >> 5));
                const off_val = (@as(u32, b1 & 0x1f) + 1) * 8;
                unwind_codes.append(allocator, Arm64UnwindCode{ SaveRegX: .{ reg: reg, offset: off_val } }) catch return GoblinError.OutOfMemory;
            } else if (b0 == 0xe0 and cp + 3 <= code_end) {
                const b1 = try preadU8(bytes, cp);
                const b2 = try preadU8(bytes, cp + 1);
                const b3 = try preadU8(bytes, cp + 2);
                cp += 3;
                const sz = ((@as(u32, b1) << 16) | (@as(u32, b2) << 8) | @as(u32, b3)) * 16;
                unwind_codes.append(allocator, Arm64UnwindCode{ AllocL: sz }) catch return GoblinError.OutOfMemory;
            } else if (b0 == 0xe1) {
                unwind_codes.append(allocator, Arm64UnwindCode.SetFp) catch return GoblinError.OutOfMemory;
            } else if (b0 == 0xe2 and cp < code_end) {
                const b1 = try preadU8(bytes, cp);
                cp += 1;
                unwind_codes.append(allocator, Arm64UnwindCode{ AddFp: @as(u32, b1) * 8 }) catch return GoblinError.OutOfMemory;
            } else if (b0 == 0xe3) {
                unwind_codes.append(allocator, Arm64UnwindCode.Nop) catch return GoblinError.OutOfMemory;
            } else if (b0 == 0xe4) {
                unwind_codes.append(allocator, Arm64UnwindCode.End) catch return GoblinError.OutOfMemory;
            } else if (b0 == 0xe5) {
                unwind_codes.append(allocator, Arm64UnwindCode.EndC) catch return GoblinError.OutOfMemory;
            } else if (b0 == 0xe6) {
                unwind_codes.append(allocator, Arm64UnwindCode.SaveNext) catch return GoblinError.OutOfMemory;
            } else if (b0 == 0xfc) {
                unwind_codes.append(allocator, Arm64UnwindCode.PacSignLr) catch return GoblinError.OutOfMemory;
            } else {
                unwind_codes.append(allocator, Arm64UnwindCode{ Unknown: b0 }) catch return GoblinError.OutOfMemory;
            }
        }

        let handler_rva: u32? = null;
        if (has_x and code_end + 4 <= bytes.len) {
            handler_rva = preadU32(bytes, code_end, LE) catch null;
        }

        return Arm64UnwindInfo{
            function_length: function_length,
            version: version,
            has_exception_data: has_x,
            single_epilog_packed: e_bit,
            epilog_count: epilog_count,
            code_words: code_words,
            epilog_scopes: epilog_scopes,
            unwind_codes: unwind_codes,
            exception_handler_rva: handler_rva,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.epilog_scopes.deinit(_.allocator);
        _.unwind_codes.deinit(_.allocator);
    }
}
