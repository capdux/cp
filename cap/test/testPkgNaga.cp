// Comprehensive integration test for `packages/naga` (crates.io/naga@31.0.1)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    NAGA_VERSION,
    version,
    Span,
    Scalar,
    ScalarKind,
    VectorSize,
    AddressSpace,
    StorageAccess,
    ImageDimension,
    StorageFormat,
    BuiltIn,
    Interpolation,
    Sampling,
    Literal,
    UnaryOperator,
    BinaryOperator,
    AtomicFunction,
    MathFunction,
    SwizzleComponent,
    SubgroupOperation,
    CollectiveOperation,
    ShaderStage,
    Barrier,
    CompactBitSet,
    CompactIndexMap,
    ModuleCompactionPlan,
    FunctionCompactionPlan,
    CompactExprNode,
    traceFunctionExpressions,
    adjustCompactExprNodes,
    compactEmitRange,
    CompactEmitRange,
    FunctionCallEdge,
    verifyCallGraphAcyclic,
    topologicalSortFunctions,
    ShaderStageMask,
    BinaryOperandDesc,
    validateLiteralValue,
    validateUnaryOp,
    validateBinaryOp,
    validateSelectOp,
    validateSwizzleOp,
    validateMathCall,
    validateCastOp,
    validateAtomicOp,
    validateSubgroupOp,
    HandleAuditReport,
    MslCodeBuffer,
    mslMathFunctionName,
    mslBuiltInAttribute,
    mslStageKeyword,
    mslSubgroupIntrinsic,
    emitMslBarrierStmt,
    emitMslPolyfillPrelude,
    WgslBuiltinKind,
    resolveWgslBuiltinCall,
    wgslScalarConversionRank,
    ConversionFeasibility,
    wgslConsensusScalar,
    resolveWgslPredeclaredConstructor,
    WgslConstructorKind,
    parseWgslSwizzle,
    resolveWgslAddressSpace,
    resolveWgslBuiltInName,
    SPV_MAGIC_NUMBER,
    SpvParseErrorKind,
    parseSpvHeader,
    SpvWordStream,
    SpvDecorationInfo,
    mapSpvExecutionModel,
    mapSpvBuiltIn,
    mapGlslStd450Op,
    scanSpvBinaryModule,
    ScalarSetMask,
    OverloadArgType,
    resolveMathOverload,
    HlslShaderModel,
    hlslBuiltInSemantic,
    hlslMathIntrinsic,
    hlslBarrierCall,
    hlslTextureTypeName,
    formatHlslRegisterBinding,
    resolveGlslBuiltInVar,
    resolveGlslBuiltinFunction,
    resolveGlslStorageFormat,
    GlslTargetVersion,
    glslVectorTypeName,
    glslStorageFormatQualifier,
    WgslEnableFlags,
    wgslScalarName,
    wgslMathFunctionName,
    wgslStorageFormatName,
    ConstScalarVal,
    evalConstScalarUnary,
    evalConstScalarBinary,
    evalConstMathUnaryF64,
    evalConstBitOpU32,
    evalPack4x8Unorm,
    evalUnpack4x8Unorm,
    SpvTargetVersion,
    SpvCapabilityCode,
    spvCapabilityForScalar,
    spvExtensionForCapability,
    SpvRequirementTracker,
    LayoutStandard,
    layoutScalar,
    layoutVector,
    layoutMatrix,
    layoutArray,
    StructFieldLayoutInput,
    computeStructLayout,
    validateArrayStrideForSpace,
    LayoutCheckError,
} from "naga";

test("naga version and span", () => {
    expect(std.mem.eql(u8, version(), "31.0.1")).toBe(true);
    expect(std.mem.eql(u8, NAGA_VERSION, "31.0.1")).toBe(true);
    const sp = Span.new(10, 42);
    expect(sp.start).toBe(10);
    expect(sp.end).toBe(42);
});

test("naga compaction bitset, remapping, and call graph", () => {
    const alloc = std.heap.page_allocator;
    let bs = CompactBitSet.initCapacity(alloc, 128) catch unreachable;
    defer bs.deinit(alloc);
    expect(bs.insert(alloc, 5) catch unreachable).toBe(true);
    expect(bs.insert(alloc, 5) catch unreachable).toBe(false);
    expect(bs.insert(alloc, 70) catch unreachable).toBe(true);
    expect(bs.countOnes()).toBe(2);
    expect(bs.contains(5)).toBe(true);
    expect(bs.contains(70)).toBe(true);
    expect(bs.contains(6)).toBe(false);

    let imap = CompactIndexMap.fromBitSet(alloc, &bs, 128) catch unreachable;
    defer imap.deinit(alloc);
    expect(imap.kept_count).toBe(2);
    expect(imap.tryAdjust(5).?).toBe(0);
    expect(imap.tryAdjust(70).?).toBe(1);
    expect(imap.tryAdjust(6) == null).toBe(true);

    let ranges: std.ArrayListUnmanaged(CompactEmitRange) = .empty;
    defer ranges.deinit(alloc);
    const n_ranges = compactEmitRange(alloc, 0, 80, &imap, &ranges) catch unreachable;
    expect(n_ranges).toBe(1);
    expect(ranges.items[0].start).toBe(0);
    expect(ranges.items[0].end).toBe(2);

    const edges: [2]FunctionCallEdge = [
        FunctionCallEdge{ caller: 0, callee: 1 },
        FunctionCallEdge{ caller: 1, callee: 2 },
    ];
    expect(verifyCallGraphAcyclic(alloc, 3, &edges) catch unreachable).toBe(true);

    let order: std.ArrayListUnmanaged(u32) = .empty;
    defer order.deinit(alloc);
    expect(topologicalSortFunctions(alloc, 3, &edges, &order) catch unreachable).toBe(true);
    expect(order.items[0]).toBe(2);
    expect(order.items[1]).toBe(1);
    expect(order.items[2]).toBe(0);
});

test("naga expression, math, atomic, and handle validation", () => {
    const f32_s = Scalar{ kind: ScalarKind.Float, width: 4 };
    const i32_s = Scalar{ kind: ScalarKind.Sint, width: 4 };
    const u32_s = Scalar{ kind: ScalarKind.Uint, width: 4 };
    const bool_s = Scalar{ kind: ScalarKind.Bool, width: 1 };

    expect(validateLiteralValue(Literal{ .F32 = 3.14 }).isOk()).toBe(true);
    expect(validateUnaryOp(UnaryOperator.Negate, f32_s, false, false).isOk()).toBe(true);
    expect(validateUnaryOp(UnaryOperator.LogicalNot, bool_s, false, false).isOk()).toBe(true);
    expect(validateUnaryOp(UnaryOperator.BitwiseNot, u32_s, false, false).isOk()).toBe(true);
    expect(validateUnaryOp(UnaryOperator.LogicalNot, f32_s, false, false).isOk()).toBe(false);

    const m4 = BinaryOperandDesc.fromMatrix(f32_s, 4, 4);
    const v4 = BinaryOperandDesc.fromVector(f32_s, 4);
    expect(validateBinaryOp(BinaryOperator.Multiply, m4, v4).isOk()).toBe(true);
    expect(validateBinaryOp(BinaryOperator.Add, m4, v4).isOk()).toBe(false);

    expect(validateSelectOp(true, 1, 4, true).isOk()).toBe(true);
    expect(validateMathCall(MathFunction.Cross, 2, f32_s, false, 3).isOk()).toBe(true);
    expect(validateMathCall(MathFunction.Cross, 2, f32_s, false, 2).isOk()).toBe(false);
    expect(validateCastOp(i32_s, false, ScalarKind.Float, 4).isOk()).toBe(true);

    const rw_storage = AddressSpace{ .Storage = .{ .access = StorageAccess.LOAD.unionWith(StorageAccess.STORE) } };
    expect(validateAtomicOp(AtomicFunction.Add, rw_storage, u32_s, u32_s).isOk()).toBe(true);
    expect(validateSubgroupOp(SubgroupOperation.Add, CollectiveOperation.Reduce, f32_s, false).isOk()).toBe(true);

    let audit = HandleAuditReport.empty();
    expect(audit.checkIndex("types", 2, 10)).toBe(true);
    expect(audit.checkIndex("types", 12, 10)).toBe(false);
    expect(audit.isOk()).toBe(false);
});

test("naga WGSL, GLSL, SPIR-V, HLSL, MSL frontends & backends", () => {
    const alloc = std.heap.page_allocator;

    // WGSL lowering & constructors
    const b_norm = resolveWgslBuiltinCall("normalize");
    expect(b_norm.kind == WgslBuiltinKind.Math).toBe(true);
    expect(b_norm.math_fn.? == MathFunction.Normalize).toBe(true);
    const b_tex = resolveWgslBuiltinCall("textureSample");
    expect(b_tex.kind == WgslBuiltinKind.TextureSample).toBe(true);

    const c_v3f = resolveWgslPredeclaredConstructor("vec3f");
    expect(c_v3f.kind == WgslConstructorKind.Vector).toBe(true);
    expect(c_v3f.vec_size).toBe(3);
    const c_m4 = resolveWgslPredeclaredConstructor("mat4x4f");
    expect(c_m4.kind == WgslConstructorKind.Matrix).toBe(true);
    expect(c_m4.mat_cols).toBe(4);
    expect(c_m4.mat_rows).toBe(4);

    const swz = parseWgslSwizzle("zyxw").?;
    expect(swz.count).toBe(4);
    expect(parseWgslSwizzle("xrgb") == null).toBe(true);
    expect(resolveWgslAddressSpace("uniform", null) != null).toBe(true);
    expect(resolveWgslBuiltInName("global_invocation_id") != null).toBe(true);

    // SPIR-V binary header & scanner
    const spv_words: [8]u32 = [
        SPV_MAGIC_NUMBER,
        0x0001_0500, // SPIR-V 1.5
        0,
        16,
        0,
        (2 << 16) | 17, // OpCapability Shader
        1,
        (1 << 16) | 0, // OpNop
    ];
    const hres = parseSpvHeader(&spv_words);
    expect(hres.err == SpvParseErrorKind.Ok).toBe(true);
    expect(hres.header.?.version_major).toBe(1);
    expect(hres.header.?.version_minor).toBe(5);
    const scan = scanSpvBinaryModule(&spv_words);
    expect(scan.err == SpvParseErrorKind.Ok).toBe(true);
    expect(scan.capability_count).toBe(1);
    expect(scan.instruction_count).toBe(2);
    expect(mapSpvExecutionModel(5).? == ShaderStage.Compute).toBe(true);
    expect(mapGlslStd450Op(70).? == MathFunction.Normalize).toBe(true);

    // MSL emitter
    let msl = MslCodeBuffer.init();
    defer msl.deinit(alloc);
    emitMslPolyfillPrelude(&msl, alloc) catch unreachable;
    emitMslBarrierStmt(&msl, alloc, Barrier.WORK_GROUP) catch unreachable;
    expect(msl.slice().len > 60).toBe(true);
    expect(std.mem.eql(u8, mslMathFunctionName(MathFunction.Fract), "metal::fract")).toBe(true);
    expect(std.mem.eql(u8, mslStageKeyword(ShaderStage.Compute), "kernel")).toBe(true);

    // HLSL & GLSL & WGSL helpers
    expect(HlslShaderModel.V6_5.supportsRayQuery()).toBe(true);
    expect(HlslShaderModel.V5_1.supportsWaveOps()).toBe(false);
    expect(std.mem.eql(u8, hlslBuiltInSemantic(BuiltIn.VertexIndex).?, "SV_VertexID")).toBe(true);
    expect(std.mem.eql(u8, hlslMathIntrinsic(MathFunction.Mix), "lerp")).toBe(true);
    const reg_s = formatHlslRegisterBinding(alloc, 'b', 2, 1) catch unreachable;
    defer alloc.free(reg_s);
    expect(std.mem.eql(u8, reg_s, "register(b2, space1)")).toBe(true);

    const glsl_v = GlslTargetVersion.desktop(450);
    expect(glsl_v.supportsComputeShaders()).toBe(true);
    expect(resolveGlslBuiltInVar("gl_GlobalInvocationID", ShaderStage.Compute) != null).toBe(true);
    expect(resolveGlslStorageFormat("rgba16f").? == StorageFormat.Rgba16Float).toBe(true);
    expect(std.mem.eql(u8, wgslMathFunctionName(MathFunction.InverseSqrt), "inverseSqrt")).toBe(true);
});

test("naga overload resolution, const-eval, SPIR-V caps, and std140/WGSL layouter", () => {
    const alloc = std.heap.page_allocator;
    const f32_s = Scalar{ kind: ScalarKind.Float, width: 4 };
    const abs_int = Scalar{ kind: ScalarKind.AbstractInt, width: 8 };

    // Overload resolution
    const args: [2]OverloadArgType = [
        OverloadArgType.vecArg(f32_s, 3),
        OverloadArgType.vecArg(abs_int, 3),
    ];
    const ov = resolveMathOverload(MathFunction.Dot, &args);
    expect(ov.matched).toBe(true);
    expect(ov.resolved_scalar.kind == ScalarKind.Float).toBe(true);
    expect(ov.return_type.isScalar()).toBe(true);

    // Constant evaluation
    const sum = evalConstScalarBinary(BinaryOperator.Add, ConstScalarVal.fromI32(19), ConstScalarVal.fromI32(23));
    expect(sum.isOk()).toBe(true);
    expect(sum.val.asI32()).toBe(42);
    const sq = evalConstMathUnaryF64(MathFunction.Sqrt, 16.0);
    expect(sq.isOk()).toBe(true);
    expect(sq.val.f64_val).toBe(4.0);
    const pop = evalConstBitOpU32(MathFunction.CountOneBits, 0b101101);
    expect(pop.isOk()).toBe(true);
    expect(pop.val.asU32()).toBe(4);
    const packed = evalPack4x8Unorm([ 1.0, 0.0, 1.0, 0.0 ]);
    const unpacked = evalUnpack4x8Unorm(packed);
    expect(unpacked[0]).toBe(1.0);
    expect(unpacked[1]).toBe(0.0);

    // SPIR-V capability tracker
    let caps = SpvRequirementTracker.init(SpvTargetVersion.v1_2());
    defer caps.deinit(alloc);
    caps.requireCapability(alloc, SpvCapabilityCode.MultiView) catch unreachable;
    expect(caps.hasCapability(SpvCapabilityCode.MultiView)).toBe(true);
    expect(caps.hasExtension("SPV_KHR_multiview")).toBe(true);

    // Layouter (WGSL / std140)
    const v3_l = layoutVector(f32_s, VectorSize.Tri);
    expect(v3_l.size).toBe(12);
    expect(v3_l.alignment.bytes).toBe(16);
    const fields: [2]StructFieldLayoutInput = [
        StructFieldLayoutInput{ member_layout: layoutScalar(f32_s), explicit_align: null, explicit_size: null },
        StructFieldLayoutInput{ member_layout: v3_l, explicit_align: null, explicit_size: null },
    ];
    let sl = computeStructLayout(alloc, &fields, LayoutStandard.Wgsl) catch unreachable;
    defer sl.deinit(alloc);
    expect(sl.members.items[0].offset).toBe(0);
    expect(sl.members.items[1].offset).toBe(16);
    expect(sl.total_size).toBe(32);
    expect(validateArrayStrideForSpace(8, 4, AddressSpace.Uniform) == LayoutCheckError.UniformArrayStrideNotMultipleOf16).toBe(true);
});
