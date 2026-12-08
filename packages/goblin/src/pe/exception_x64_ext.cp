// goblin/src/pe/exception_x64_ext.cp — x64 Frame Analysis, Binary Search .pdata, and ARM32/Thumb-2 Unwind

import { GoblinError } from "../error.cp";
import { LE, greadU32 } from "../container.cp";
import { RuntimeFunction, UnwindInfo, UnwindOperation } from "./exception.cp";

/// Summary of an x64 function's stack frame computed from its `UnwindInfo`.
pub struct X64FrameSummary {
    pub total_stack_alloc: u32;
    pub saved_nonvol_mask: u16;
    pub saved_xmm_mask: u16;
    pub uses_frame_pointer: bool;
    pub frame_register: u8;
    pub frame_offset: u8;
    pub has_exception_handler: bool;
    pub is_chained: bool;

    pub static fn analyze(info: UnwindInfo): X64FrameSummary {
        let total_alloc: u32 = 0;
        let nonvol_mask: u16 = 0;
        let xmm_mask: u16 = 0;
        let uses_fp = false;

        let i: usize = 0;
        while (i < info.unwind_codes.items.len) {
            const code = info.unwind_codes.items[i];
            switch (code.operation) {
                UnwindOperation.PushNonVolatile => |reg| {
                    total_alloc += 8;
                    if (reg < 16) {
                        nonvol_mask |= @as(u16, 1) << @intCast(reg);
                    }
                },
                UnwindOperation.AllocLarge => |sz| {
                    total_alloc += sz;
                },
                UnwindOperation.AllocSmall => |sz| {
                    total_alloc += sz;
                },
                UnwindOperation.SetFPRegister => {
                    uses_fp = true;
                },
                UnwindOperation.SaveNonVolatile => |snv| {
                    if (snv.register < 16) {
                        nonvol_mask |= @as(u16, 1) << @intCast(snv.register);
                    }
                },
                UnwindOperation.SaveXMM128 => |sx| {
                    if (sx.register < 16) {
                        xmm_mask |= @as(u16, 1) << @intCast(sx.register);
                    }
                },
                UnwindOperation.PushMachineFrame => |has_err| {
                    total_alloc += if (has_err) 48 else 40;
                },
                else => {},
            }
            i += 1;
        }

        return X64FrameSummary{
            total_stack_alloc: total_alloc,
            saved_nonvol_mask: nonvol_mask,
            saved_xmm_mask: xmm_mask,
            uses_frame_pointer: uses_fp,
            frame_register: info.frame_register,
            frame_offset: info.frame_offset,
            has_exception_handler: info.exception_handler_rva != null,
            is_chained: info.chained_function != null,
        };
    }

    pub fn savedRegisterCount(): u32 {
        let count: u32 = 0;
        let m = _.saved_nonvol_mask;
        while (m != 0) {
            count += @as(u32, m & 1);
            m >>= 1;
        }
        return count;
    }
}

/// Binary search over a sorted slice of x64 `RuntimeFunction` entries for the function covering `rva`.
pub fn findRuntimeFunctionBinary(functions: []const RuntimeFunction, rva: u32): RuntimeFunction? {
    if (functions.len == 0) return null;
    let lo: usize = 0;
    let hi: usize = functions.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const f = functions[mid];
        if (rva < f.begin_address) {
            hi = mid;
        } else if (rva >= f.end_address) {
            lo = mid + 1;
        } else {
            return f;
        }
    }
    return null;
}

// ARM32 / Thumb-2 Windows `.pdata` constants
pub const ARM32_PDATA_REF_TO_FULL_XDATA: u32 = 0;
pub const ARM32_PDATA_PACKED_UNWIND_FUNCTION: u32 = 1;
pub const ARM32_PDATA_PACKED_UNWIND_FRAGMENT: u32 = 2;

/// ARM32 / Thumb-2 `.pdata` entry (`IMAGE_ARM_RUNTIME_FUNCTION_ENTRY`, 8 bytes).
pub struct Arm32RuntimeFunction {
    pub begin_address: u32;
    pub unwind_data: u32;

    pub static fn parse(bytes: []const u8, offset: *usize): !Arm32RuntimeFunction {
        const begin_address = try greadU32(bytes, offset, LE);
        const unwind_data = try greadU32(bytes, offset, LE);
        return Arm32RuntimeFunction{
            begin_address: begin_address,
            unwind_data: unwind_data,
        };
    }

    pub fn flag(): u32 {
        return _.unwind_data & 0x3;
    }

    pub fn isPacked(): bool {
        const f = _.flag();
        return f == ARM32_PDATA_PACKED_UNWIND_FUNCTION or f == ARM32_PDATA_PACKED_UNWIND_FRAGMENT;
    }

    pub fn functionLength(): u32 {
        return ((_.unwind_data >> 2) & 0x7ff) * 2;
    }

    pub fn retCode(): u8 {
        return @truncate((_.unwind_data >> 13) & 0x3);
    }

    pub fn homesParams(): bool {
        return ((_.unwind_data >> 15) & 1) != 0;
    }

    pub fn savedIntRegs(): u8 {
        return @truncate((_.unwind_data >> 16) & 0x7);
    }

    pub fn savedFloatRegs(): u8 {
        return @truncate((_.unwind_data >> 20) & 0x7);
    }

    pub fn stackAdjust(): u32 {
        return ((_.unwind_data >> 22) & 0x3ff) * 4;
    }
}
