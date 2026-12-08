import * as cn from "../../packages/cranelift-native/src/index.cp";
import { print } from "cap:io";

const std = @import("std");

pub fn main() !void {
    const alloc = std.heap.page_allocator;
    let b = try cn.builder(alloc);
    defer b.deinit();

    const triple_str = try b.triple.formatAlloc(alloc);
    defer alloc.free(triple_str);
    if (triple_str.len == 0) return error.EmptyTriple;

    const isa = b.finish();
    if (isa.pointerBytes() != 8) return error.PointerBytesMismatch;

    // Test RISC-V ISA string parser
    let rb = cn.IsaBuilder.init(alloc, cn.TargetTriple{ .arch = .riscv64, .os = .linux });
    defer rb.deinit();
    try cn.parseRiscvIsaString("rv64imafdc_zba_zbb_zbs_zicond", &rb);
    if (!rb.isEnabled("has_m") or !rb.isEnabled("has_zba") or !rb.isEnabled("has_zicond")) {
        return error.RiscvParseFailed;
    }
    if (!cn.isKnownX86Flag("has_avx2") or cn.isKnownX86Flag("has_fake")) {
        return error.KnownFlagCheckFailed;
    }

    print("testPkgCraneliftNative: ALL PASSED\n");
}
