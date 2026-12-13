// cap/test/testPkgSpirv.cp — Comprehensive test suite for packages/spirv (crates.io/spirv@0.4.0+sdk-1.4.341.0)

const std = @import("std");
import {
    Word,
    MAGIC_NUMBER,
    MAJOR_VERSION,
    MINOR_VERSION,
    REVISION,
    VERSION_WORD,
    encodeVersion,
    decodeMajorVersion,
    decodeMinorVersion,
    encodeInstructionWord,
    decodeWordCount,
    decodeOpcode,
    SpirvHeader,
    ImageOperands,
    FPFastMathMode,
    SelectionControl,
    LoopControl,
    FunctionControl,
    MemorySemantics,
    MemoryAccess,
    SourceLanguage,
    sourceLanguageToU32,
    sourceLanguageFromU32,
    sourceLanguageFromStr,
    sourceLanguageName,
    ExecutionModel,
    executionModelToU32,
    executionModelFromU32,
    executionModelFromStr,
    StorageClass,
    storageClassFromU32,
    Decoration,
    decorationToU32,
    decorationFromU32,
    decorationFromStr,
    BuiltIn,
    builtInFromU32,
    builtInName,
    Capability,
    capabilityToU32,
    capabilityFromU32,
    capabilityFromStr,
    Op,
    opToU32,
    opFromU32,
    opFromStr,
    opName,
    GlslStd450Op,
    glslStd450OpFromU32,
    glslStd450OpFromStr,
    OpenclStd100Op,
    openclStd100OpFromU32,
} from "../../packages/spirv/src/index.cp";

fn assertTrue(cond: bool, msg: []const u8) {
    if (!cond) {
        std.debug.print("ASSERT FAILED: {s}\n", .{msg});
        std.process.exit(1);
    }
}

fn main() !void {
    // 1. Header & version encoding/decoding
    assertTrue(MAGIC_NUMBER == 0x07230203, "MAGIC_NUMBER");
    assertTrue(MAJOR_VERSION == 1 && MINOR_VERSION == 6 && REVISION == 4, "SPIR-V version 1.6.4");
    const ver = encodeVersion(MAJOR_VERSION, MINOR_VERSION);
    assertTrue(ver == VERSION_WORD, "encodeVersion == VERSION_WORD");
    assertTrue(decodeMajorVersion(ver) == 1, "decodeMajorVersion");
    assertTrue(decodeMinorVersion(ver) == 6, "decodeMinorVersion");

    const hdr = SpirvHeader.init(0x000D0001, 42);
    assertTrue(hdr.isValid(), "SpirvHeader valid");
    assertTrue(hdr.majorVersion() == 1 && hdr.minorVersion() == 6, "SpirvHeader version");
    assertTrue(hdr.bound == 42, "SpirvHeader bound");

    // 2. Instruction word packing
    const inst = encodeInstructionWord(4, @intCast(opToU32(Op.TypeInt)));
    assertTrue(decodeWordCount(inst) == 4, "decodeWordCount");
    assertTrue(decodeOpcode(inst) == 21, "decodeOpcode OpTypeInt == 21");

    // 3. Bitflags operations
    const img_a = ImageOperands.fromBits(ImageOperands.BIAS | ImageOperands.LOD);
    const img_b = ImageOperands.fromBits(ImageOperands.LOD | ImageOperands.CONST_OFFSET);
    assertTrue(!img_a.isEmpty(), "img_a not empty");
    assertTrue(img_a.contains(ImageOperands.fromBits(ImageOperands.BIAS)), "img_a contains BIAS");
    const img_u = img_a.unionWith(img_b);
    assertTrue(img_u.contains(ImageOperands.fromBits(ImageOperands.CONST_OFFSET)), "union contains CONST_OFFSET");
    const img_i = img_a.intersect(img_b);
    assertTrue(img_i.raw() == ImageOperands.LOD, "intersect == LOD");
    const img_d = img_a.difference(img_b);
    assertTrue(img_d.raw() == ImageOperands.BIAS, "difference == BIAS");

    const fp_fast = FPFastMathMode.fromBits(FPFastMathMode.NOT_NAN | FPFastMathMode.NOT_INF | FPFastMathMode.FAST);
    assertTrue(fp_fast.contains(FPFastMathMode.fromBits(FPFastMathMode.FAST)), "FPFastMathMode FAST");
    const sel = SelectionControl.fromBits(SelectionControl.FLATTEN);
    assertTrue(sel.raw() == 1, "SelectionControl.FLATTEN");
    const loop_c = LoopControl.fromBits(LoopControl.UNROLL);
    assertTrue(loop_c.raw() == 1, "LoopControl.UNROLL");
    const fn_c = FunctionControl.fromBits(FunctionControl.INLINE | FunctionControl.PURE);
    assertTrue(fn_c.contains(FunctionControl.fromBits(FunctionControl.PURE)), "FunctionControl PURE");
    const mem_s = MemorySemantics.fromBits(MemorySemantics.ACQUIRE_RELEASE);
    assertTrue(mem_s.raw() == 8, "MemorySemantics.ACQUIRE_RELEASE");
    const mem_a = MemoryAccess.fromBits(MemoryAccess.ALIGNED);
    assertTrue(mem_a.raw() == 2, "MemoryAccess.ALIGNED");

    // 4. Core enums roundtrip
    assertTrue(sourceLanguageToU32(SourceLanguage.Zig) == 12, "SourceLanguage.Zig == 12");
    assertTrue(sourceLanguageFromU32(2) == SourceLanguage.GLSL, "sourceLanguageFromU32(2) == GLSL");
    assertTrue(sourceLanguageFromU32(9999) == null, "sourceLanguageFromU32(9999) == null");
    assertTrue(sourceLanguageFromStr("Rust") == SourceLanguage.Rust, "sourceLanguageFromStr Rust");
    assertTrue(std.mem.eql(u8, sourceLanguageName(SourceLanguage.WGSL), "WGSL"), "sourceLanguageName WGSL");

    assertTrue(executionModelToU32(ExecutionModel.GLCompute) == 5, "ExecutionModel.GLCompute == 5");
    assertTrue(executionModelFromU32(0) == ExecutionModel.Vertex, "ExecutionModel.Vertex");
    assertTrue(executionModelFromStr("Fragment") == ExecutionModel.Fragment, "ExecutionModel.Fragment");
    assertTrue(storageClassFromU32(7) == StorageClass.Function, "StorageClass.Function");

    assertTrue(decorationToU32(Decoration.Location) == 30, "Decoration.Location == 30");
    assertTrue(decorationFromU32(33) == Decoration.Binding, "Decoration.Binding == 33");
    assertTrue(decorationFromStr("DescriptorSet") == Decoration.DescriptorSet, "Decoration.DescriptorSet");

    const bi = builtInFromU32(0);
    assertTrue(bi == BuiltIn.Position, "BuiltIn.Position");
    assertTrue(std.mem.eql(u8, builtInName(BuiltIn.Position), "Position"), "builtInName Position");

    // 5. Capability & Op & Extended Ops
    assertTrue(capabilityToU32(Capability.Shader) == 1, "Capability.Shader == 1");
    assertTrue(capabilityFromU32(0) == Capability.Matrix, "Capability.Matrix");
    assertTrue(capabilityFromStr("Float64") == Capability.Float64, "Capability.Float64");

    assertTrue(opToU32(Op.Nop) == 0, "Op.Nop == 0");
    assertTrue(opFromU32(17) == Op.Capability, "Op.Capability == 17");
    assertTrue(opFromStr("FAdd") == Op.FAdd, "Op.FAdd");
    assertTrue(std.mem.eql(u8, opName(Op.Return), "Return"), "opName Return");

    assertTrue(glslStd450OpFromU32(1) == GlslStd450Op.Round, "GlslStd450Op.Round");
    assertTrue(glslStd450OpFromStr("Sin") == GlslStd450Op.Sin, "GlslStd450Op.Sin");
    assertTrue(openclStd100OpFromU32(0) == OpenclStd100Op.acos, "OpenclStd100Op.acos");

    std.debug.print("testPkgSpirv: ALL PASSED\n", .{});
}
