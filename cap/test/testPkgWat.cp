import * as wat from "../../packages/wat/src/index.cp";
import { print } from "cap:io";

const std = @import("std");

pub fn main() !void {
    const alloc = std.heap.page_allocator;

    // 1. Format detection
    const text_src = ";; line comment\n(; block (; nested ;) comment ;)\n(module (func (export \"main\") nop) (memory 1))";
    if (wat.Detect.fromBytes(text_src) != .wasm_text) return error.DetectTextFailed;
    if (!wat.Detect.fromBytes(text_src).isWasm()) return error.IsWasmFailed;
    if (wat.Detect.fromBytes("\x00asm\x01\x00\x00\x00") != .wasm_binary) return error.DetectBinFailed;
    if (wat.Detect.fromBytes("not wasm") != .unknown) return error.DetectUnknownFailed;

    // 2. Parse WAT to WASM binary
    const wasm = try wat.parseStr(alloc, text_src);
    defer alloc.free(wasm);
    if (wasm.len < 8) return error.WasmTooShort;
    if (!std.mem.eql(u8, wasm[0..4], "\x00asm")) return error.BadMagic;
    if (wasm[4] != 1 or wasm[5] != 0 or wasm[6] != 0 or wasm[7] != 0) return error.BadVersion;

    // 3. Binary passthrough
    const bin_in = "\x00asm\x01\x00\x00\x00";
    const bin_out = try wat.parseBytes(alloc, bin_in);
    defer alloc.free(bin_out);
    if (!std.mem.eql(u8, bin_out, bin_in)) return error.PassthroughMismatch;

    // 4. Error cases
    const bad_utf8: ([]u8)? = wat.parseBytes(alloc, "\xff") catch null;
    if (bad_utf8 != null) return error.ExpectedUtf8Error;

    const empty_parens: ([]u8)? = wat.parseStr(alloc, "()") catch null;
    if (empty_parens != null) return error.ExpectedInvalidField;

    // 5. ErrorDetail formatting
    let err_d = wat.ErrorDetail.init("input bytes aren't valid utf-8", 0);
    err_d.setPath("foo.wat");
    const msg = try err_d.formatAlloc(alloc);
    defer alloc.free(msg);
    if (!std.mem.eql(u8, msg, "failed to parse `foo.wat`: input bytes aren't valid utf-8")) return error.ErrMsgMismatch;

    print("testPkgWat: ALL PASSED\n");
}
