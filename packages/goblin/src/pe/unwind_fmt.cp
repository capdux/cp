// goblin/src/pe/unwind_fmt.cp — x64/ARM64 Unwind Operation Formatters and RuntimeFunction Writers

import { GoblinError } from "../error.cp";
import { LE, pwriteU32, checkedAdd } from "../container.cp";
import { RuntimeFunction, UnwindCode, UnwindOperation, x64RegisterName, SIZEOF_RUNTIME_FUNCTION } from "./exception.cp";
import { Arm64RuntimeFunction, Arm64UnwindCode, SIZEOF_ARM64_RUNTIME_FUNCTION } from "./exception_arm64.cp";

/// Formats an x64 `UnwindCode` into a human-readable disassembly string.
pub fn formatX64UnwindCode(code: UnwindCode, buf: []u8): ![]const u8 {
    switch (code.operation) {
        UnwindOperation.PushNonVolatile => |reg| {
            return std.fmt.bufPrint(buf, "+0x{x:0>2}: PUSH {s}", .{ code.code_offset, x64RegisterName(reg) }) catch return GoblinError.BufferTooShort;
        },
        UnwindOperation.AllocLarge => |sz| {
            return std.fmt.bufPrint(buf, "+0x{x:0>2}: ALLOC_LARGE 0x{x}", .{ code.code_offset, sz }) catch return GoblinError.BufferTooShort;
        },
        UnwindOperation.AllocSmall => |sz| {
            return std.fmt.bufPrint(buf, "+0x{x:0>2}: ALLOC_SMALL 0x{x}", .{ code.code_offset, sz }) catch return GoblinError.BufferTooShort;
        },
        UnwindOperation.SetFPRegister => {
            return std.fmt.bufPrint(buf, "+0x{x:0>2}: SET_FPREG", .{code.code_offset}) catch return GoblinError.BufferTooShort;
        },
        UnwindOperation.SaveNonVolatile => |snv| {
            return std.fmt.bufPrint(buf, "+0x{x:0>2}: SAVE_NONVOL {s} @ [RSP+0x{x}]", .{ code.code_offset, x64RegisterName(snv.register), snv.stack_offset }) catch return GoblinError.BufferTooShort;
        },
        UnwindOperation.SaveXMM128 => |sx| {
            return std.fmt.bufPrint(buf, "+0x{x:0>2}: SAVE_XMM128 XMM{d} @ [RSP+0x{x}]", .{ code.code_offset, sx.register, sx.stack_offset }) catch return GoblinError.BufferTooShort;
        },
        UnwindOperation.Epilog => |ep| {
            return std.fmt.bufPrint(buf, "+0x{x:0>2}: EPILOG flags=0x{x}", .{ code.code_offset, ep.flags }) catch return GoblinError.BufferTooShort;
        },
        UnwindOperation.PushMachineFrame => |has_err| {
            if (has_err) {
                return std.fmt.bufPrint(buf, "+0x{x:0>2}: PUSH_MACHFRAME (with error code)", .{code.code_offset}) catch return GoblinError.BufferTooShort;
            }
            return std.fmt.bufPrint(buf, "+0x{x:0>2}: PUSH_MACHFRAME", .{code.code_offset}) catch return GoblinError.BufferTooShort;
        },
        UnwindOperation.Unknown => |op| {
            return std.fmt.bufPrint(buf, "+0x{x:0>2}: UNKNOWN(0x{x})", .{ code.code_offset, op }) catch return GoblinError.BufferTooShort;
        },
    }
}

/// Formats an ARM64 `Arm64UnwindCode` into a human-readable string.
pub fn formatArm64UnwindCode(code: Arm64UnwindCode, buf: []u8): ![]const u8 {
    switch (code) {
        Arm64UnwindCode.AllocS => |sz| return std.fmt.bufPrint(buf, "alloc_s 0x{x}", .{sz}) catch return GoblinError.BufferTooShort,
        Arm64UnwindCode.SaveR19R20X => |off| return std.fmt.bufPrint(buf, "save_r19r20_x 0x{x}", .{off}) catch return GoblinError.BufferTooShort,
        Arm64UnwindCode.SaveFpLr => |off| return std.fmt.bufPrint(buf, "save_fplr 0x{x}", .{off}) catch return GoblinError.BufferTooShort,
        Arm64UnwindCode.SaveFpLrX => |off| return std.fmt.bufPrint(buf, "save_fplr_x 0x{x}", .{off}) catch return GoblinError.BufferTooShort,
        Arm64UnwindCode.AllocM => |sz| return std.fmt.bufPrint(buf, "alloc_m 0x{x}", .{sz}) catch return GoblinError.BufferTooShort,
        Arm64UnwindCode.SaveRegP => |sr| return std.fmt.bufPrint(buf, "save_regp x{d} 0x{x}", .{ sr.reg, sr.offset }) catch return GoblinError.BufferTooShort,
        Arm64UnwindCode.SaveRegPX => |sr| return std.fmt.bufPrint(buf, "save_regp_x x{d} 0x{x}", .{ sr.reg, sr.offset }) catch return GoblinError.BufferTooShort,
        Arm64UnwindCode.SaveReg => |sr| return std.fmt.bufPrint(buf, "save_reg x{d} 0x{x}", .{ sr.reg, sr.offset }) catch return GoblinError.BufferTooShort,
        Arm64UnwindCode.SaveRegX => |sr| return std.fmt.bufPrint(buf, "save_reg_x x{d} 0x{x}", .{ sr.reg, sr.offset }) catch return GoblinError.BufferTooShort,
        Arm64UnwindCode.SaveLrPair => |sr| return std.fmt.bufPrint(buf, "save_lrpair x{d} 0x{x}", .{ sr.reg, sr.offset }) catch return GoblinError.BufferTooShort,
        Arm64UnwindCode.SaveFRegP => |sr| return std.fmt.bufPrint(buf, "save_fregp d{d} 0x{x}", .{ sr.reg, sr.offset }) catch return GoblinError.BufferTooShort,
        Arm64UnwindCode.SaveFRegPX => |sr| return std.fmt.bufPrint(buf, "save_fregp_x d{d} 0x{x}", .{ sr.reg, sr.offset }) catch return GoblinError.BufferTooShort,
        Arm64UnwindCode.SaveFReg => |sr| return std.fmt.bufPrint(buf, "save_freg d{d} 0x{x}", .{ sr.reg, sr.offset }) catch return GoblinError.BufferTooShort,
        Arm64UnwindCode.SaveFRegX => |sr| return std.fmt.bufPrint(buf, "save_freg_x d{d} 0x{x}", .{ sr.reg, sr.offset }) catch return GoblinError.BufferTooShort,
        Arm64UnwindCode.AllocL => |sz| return std.fmt.bufPrint(buf, "alloc_l 0x{x}", .{sz}) catch return GoblinError.BufferTooShort,
        Arm64UnwindCode.SetFp => return std.fmt.bufPrint(buf, "set_fp", .{}) catch return GoblinError.BufferTooShort,
        Arm64UnwindCode.AddFp => |off| return std.fmt.bufPrint(buf, "add_fp 0x{x}", .{off}) catch return GoblinError.BufferTooShort,
        Arm64UnwindCode.Nop => return std.fmt.bufPrint(buf, "nop", .{}) catch return GoblinError.BufferTooShort,
        Arm64UnwindCode.End => return std.fmt.bufPrint(buf, "end", .{}) catch return GoblinError.BufferTooShort,
        Arm64UnwindCode.EndC => return std.fmt.bufPrint(buf, "end_c", .{}) catch return GoblinError.BufferTooShort,
        Arm64UnwindCode.SaveNext => return std.fmt.bufPrint(buf, "save_next", .{}) catch return GoblinError.BufferTooShort,
        Arm64UnwindCode.PacSignLr => return std.fmt.bufPrint(buf, "pac_sign_lr", .{}) catch return GoblinError.BufferTooShort,
        Arm64UnwindCode.Unknown => |b| return std.fmt.bufPrint(buf, "unknown(0x{x})", .{b}) catch return GoblinError.BufferTooShort,
    }
}

/// Serializes an x64 12-byte `RuntimeFunction` into `buf` at `offset`.
pub fn pwriteRuntimeFunction(buf: []u8, offset: usize, rf: RuntimeFunction): !usize {
    const end = try checkedAdd(offset, SIZEOF_RUNTIME_FUNCTION);
    if (end > buf.len) return GoblinError.BufferTooShort;
    try pwriteU32(buf, offset + 0, rf.begin_address, LE);
    try pwriteU32(buf, offset + 4, rf.end_address, LE);
    try pwriteU32(buf, offset + 8, rf.unwind_info_address, LE);
    return SIZEOF_RUNTIME_FUNCTION;
}

/// Serializes an ARM64 8-byte `Arm64RuntimeFunction` into `buf` at `offset`.
pub fn pwriteArm64RuntimeFunction(buf: []u8, offset: usize, rf: Arm64RuntimeFunction): !usize {
    const end = try checkedAdd(offset, SIZEOF_ARM64_RUNTIME_FUNCTION);
    if (end > buf.len) return GoblinError.BufferTooShort;
    try pwriteU32(buf, offset + 0, rf.begin_address, LE);
    try pwriteU32(buf, offset + 4, rf.unwind_data, LE);
    return SIZEOF_ARM64_RUNTIME_FUNCTION;
}
