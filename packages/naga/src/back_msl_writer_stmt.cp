// Source: crates.io/naga@31.0.1 (https://github.com/gfx-rs/wgpu, MIT OR Apache-2.0)
// Metal Shading Language (MSL) expression, statement, math-intrinsic, subgroup, and stage-IO writer.
// Ported from `src/back/msl/writer.rs`.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import {
    Scalar,
    ScalarKind,
    VectorSize,
    AddressSpace,
    StorageAccess,
    BuiltIn,
    Binding,
    Interpolation,
    Sampling,
    ImageDimension,
    StorageFormat,
} from "./ir_types.cp";
import {
    Literal,
    UnaryOperator,
    BinaryOperator,
    AtomicFunction,
    DerivativeAxis,
    DerivativeControl,
    RelationalFunction,
    MathFunction,
    SwizzleComponent,
    SubgroupOperation,
    CollectiveOperation,
} from "./ir_expr.cp";
import {
    ShaderStage,
    Barrier,
} from "./ir_stmt.cp";

// ---------------------------------------------------------------------------
// MSL Indentation & Code Buffer Helper
// ---------------------------------------------------------------------------

pub struct MslCodeBuffer {
    pub out: OwnedBytes,
    pub indent_level: u32,

    pub static fn init() -> MslCodeBuffer {
        return MslCodeBuffer{
            out: OwnedBytes.init(std.heap.page_allocator),
            indent_level: 0,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.out.deinit();
        _.indent_level = 0;
    }

    pub fn slice() -> []const u8 {
        return _.out.items;
    }

    pub fn pushIndent(*_) {
        _.indent_level += 1;
    }

    pub fn popIndent(*_) {
        if (_.indent_level > 0) _.indent_level -= 1;
    }

    pub fn writeIndent(*_, allocator: std.mem.Allocator) -> void! {
        * = allocator;
        let i: u32 = 0;
        while (i < _.indent_level) {
            try _.out.appendSlice("    ");
            i += 1;
        }
    }

    pub fn writeStr(*_, allocator: std.mem.Allocator, s: []const u8) -> void! {
        * = allocator;
        try _.out.appendSlice(s);
    }

    pub fn writeByte(*_, allocator: std.mem.Allocator, b: u8) -> void! {
        * = allocator;
        try _.out.appendByte(b);
    }

    pub fn writeLine(*_, allocator: std.mem.Allocator, s: []const u8) -> void! {
        try _.writeIndent(allocator);
        try _.out.appendSlice(s);
        try _.out.appendByte('\n');
    }

    pub fn writeU32(*_, allocator: std.mem.Allocator, val: u32) -> void! {
        * = allocator;
        let buf: [16]u8 = undefined;
        const rendered = std.fmt.bufPrint(&buf, "{d}", .{val}) catch return;
        try _.out.appendSlice(rendered);
    }

    pub fn writeI32(*_, allocator: std.mem.Allocator, val: i32) -> void! {
        * = allocator;
        let buf: [16]u8 = undefined;
        const rendered = std.fmt.bufPrint(&buf, "{d}", .{val}) catch return;
        try _.out.appendSlice(rendered);
    }

    pub fn writeU64(*_, allocator: std.mem.Allocator, val: u64) -> void! {
        * = allocator;
        let buf: [24]u8 = undefined;
        const rendered = std.fmt.bufPrint(&buf, "{d}", .{val}) catch return;
        try _.out.appendSlice(rendered);
    }

    pub fn writeI64(*_, allocator: std.mem.Allocator, val: i64) -> void! {
        * = allocator;
        let buf: [24]u8 = undefined;
        const rendered = std.fmt.bufPrint(&buf, "{d}", .{val}) catch return;
        try _.out.appendSlice(rendered);
    }

    pub fn writeF32(*_, allocator: std.mem.Allocator, val: f32) -> void! {
        * = allocator;
        let buf: [32]u8 = undefined;
        const rendered = std.fmt.bufPrint(&buf, "{d}", .{val}) catch return;
        try _.out.appendSlice(rendered);
    }

    pub fn openBlock(*_, allocator: std.mem.Allocator, header: []const u8) -> void! {
        try _.writeIndent(allocator);
        if (header.len > 0) {
            try _.out.appendSlice(header);
            try _.out.appendByte(' ');
        }
        try _.out.appendSlice("{\n");
        _.pushIndent();
    }

    pub fn closeBlock(*_, allocator: std.mem.Allocator) -> void! {
        _.popIndent();
        try _.writeLine(allocator, "}");
    }

    pub fn closeBlockSemicolon(*_, allocator: std.mem.Allocator) -> void! {
        _.popIndent();
        try _.writeLine(allocator, "};");
    }
}

// ---------------------------------------------------------------------------
// MSL Operator, Builtin, Interpolation, and Math Function Mapping
// ---------------------------------------------------------------------------

pub fn mslUnaryOperatorStr(op: UnaryOperator) -> string {
    return switch (op) {
        .Negate => "-",
        .LogicalNot => "!",
        .BitwiseNot => "~",
    };
}

pub fn mslBinaryOperatorStr(op: BinaryOperator) -> string {
    return switch (op) {
        .Add => "+",
        .Subtract => "-",
        .Multiply => "*",
        .Divide => "/",
        .Modulo => "%",
        .Equal => "==",
        .NotEqual => "!=",
        .Less => "<",
        .LessEqual => "<=",
        .Greater => ">",
        .GreaterEqual => ">=",
        .And => "&",
        .ExclusiveOr => "^",
        .InclusiveOr => "|",
        .LogicalAnd => "&&",
        .LogicalOr => "||",
        .ShiftLeft => "<<",
        .ShiftRight => ">>",
    };
}

pub fn mslSwizzleChar(c: SwizzleComponent) -> u8 {
    return switch (c) {
        .X => 'x',
        .Y => 'y',
        .Z => 'z',
        .W => 'w',
    };
}

pub fn mslDerivativeIntrinsic(axis: DerivativeAxis, ctrl: DerivativeControl) -> string {
    * = ctrl;
    return switch (axis) {
        .X => "metal::dfdx",
        .Y => "metal::dfdy",
        .Width => "metal::fwidth",
    };
}

pub fn mslRelationalIntrinsic(fun: RelationalFunction) -> string {
    return switch (fun) {
        .All => "metal::all",
        .Any => "metal::any",
        .IsNan => "metal::isnan",
        .IsInf => "metal::isinf",
    };
}

/// Map a Naga `MathFunction` to its Metal standard library (`metal::*`) function name.
pub fn mslMathFunctionName(fun: MathFunction) -> string {
    return switch (fun) {
        .Abs => "metal::abs",
        .Min => "metal::min",
        .Max => "metal::max",
        .Clamp => "metal::clamp",
        .Saturate => "metal::saturate",
        .Cos => "metal::cos",
        .Cosh => "metal::cosh",
        .Sin => "metal::sin",
        .Sinh => "metal::sinh",
        .Tan => "metal::tan",
        .Tanh => "metal::tanh",
        .Acos => "metal::acos",
        .Asin => "metal::asin",
        .Atan => "metal::atan",
        .Atan2 => "metal::atan2",
        .Asinh => "metal::asinh",
        .Acosh => "metal::acosh",
        .Atanh => "metal::atanh",
        .Radians => "_naga_radians",
        .Degrees => "_naga_degrees",
        .Ceil => "metal::ceil",
        .Floor => "metal::floor",
        .Round => "metal::rint",
        .Fract => "metal::fract",
        .Trunc => "metal::trunc",
        .Modf => "_naga_modf",
        .Frexp => "_naga_frexp",
        .Ldexp => "metal::ldexp",
        .Exp => "metal::exp",
        .Exp2 => "metal::exp2",
        .Log => "metal::log",
        .Log2 => "metal::log2",
        .Pow => "metal::pow",
        .Dot => "metal::dot",
        .Outer => "_naga_outer",
        .Cross => "metal::cross",
        .Distance => "metal::distance",
        .Length => "metal::length",
        .Normalize => "metal::normalize",
        .FaceForward => "metal::faceforward",
        .Reflect => "metal::reflect",
        .Refract => "metal::refract",
        .Sign => "metal::sign",
        .Fma => "metal::fma",
        .Mix => "metal::mix",
        .Step => "metal::step",
        .SmoothStep => "metal::smoothstep",
        .Sqrt => "metal::sqrt",
        .InverseSqrt => "metal::rsqrt",
        .Inverse => "_naga_inverse",
        .Transpose => "metal::transpose",
        .Determinant => "metal::determinant",
        .QuantizeToF16 => "_naga_quantize_f16",
        .CountTrailingZeros => "metal::ctz",
        .CountLeadingZeros => "metal::clz",
        .CountOneBits => "metal::popcount",
        .ReverseBits => "metal::reverse_bits",
        .ExtractBits => "metal::extract_bits",
        .InsertBits => "metal::insert_bits",
        .FirstTrailingBit => "_naga_first_trailing_bit",
        .FirstLeadingBit => "_naga_first_leading_bit",
        .Pack4x8snorm => "metal::pack_float_to_snorm4x8",
        .Pack4x8unorm => "metal::pack_float_to_unorm4x8",
        .Pack2x16snorm => "metal::pack_float_to_snorm2x16",
        .Pack2x16unorm => "metal::pack_float_to_unorm2x16",
        .Pack2x16float => "_naga_pack2x16float",
        .Unpack4x8snorm => "metal::unpack_snorm4x8_to_float",
        .Unpack4x8unorm => "metal::unpack_unorm4x8_to_float",
        .Unpack2x16snorm => "metal::unpack_snorm2x16_to_float",
        .Unpack2x16unorm => "metal::unpack_unorm2x16_to_float",
        .Unpack2x16float => "_naga_unpack2x16float",
        .Dot4I8Packed => "_naga_dot4_i8_packed",
        .Dot4U8Packed => "_naga_dot4_u8_packed",
        else => "_naga_math_ext",
    };
}

/// Map a Naga `BuiltIn` to its Metal attribute string (`[[...]]`).
pub fn mslBuiltInAttribute(bi: BuiltIn, is_output: bool) -> string? {
    return switch (bi) {
        .Position => "[[position]]",
        .ViewIndex => "[[amplification_id]]",
        .BaseInstance => "[[base_instance]]",
        .BaseVertex => "[[base_vertex]]",
        .ClipDistances => "[[clip_distance]]",
        .CullDistance => null,
        .InstanceIndex => "[[instance_id]]",
        .PointSize => "[[point_size]]",
        .VertexIndex => "[[vertex_id]]",
        .DrawID => null,
        .FragDepth => "[[depth(any)]]",
        .PointCoord => "[[point_coord]]",
        .FrontFacing => "[[front_facing]]",
        .PrimitiveIndex => "[[primitive_id]]",
        .SampleIndex => "[[sample_id]]",
        .SampleMask => "[[sample_mask]]",
        .GlobalInvocationId => "[[thread_position_in_grid]]",
        .LocalInvocationId => "[[thread_position_in_threadgroup]]",
        .LocalInvocationIndex => "[[thread_index_in_threadgroup]]",
        .WorkGroupId => "[[threadgroup_position_in_grid]]",
        .WorkGroupSize => "[[threads_per_threadgroup]]",
        .NumWorkGroups => "[[threadgroups_per_grid]]",
        .NumSubgroups => "[[simdgroups_per_threadgroup]]",
        .SubgroupId => "[[simdgroup_index_in_threadgroup]]",
        .SubgroupSize => "[[threads_per_simdgroup]]",
        .SubgroupInvocationId => "[[thread_index_in_simdgroup]]",
        .Barycentric => "[[barycentric_coord]]",
        else => if (is_output) null else null,
    };
}

/// Map a Naga `Interpolation` + `Sampling` pair to its Metal attribute qualifier.
pub fn mslInterpolationAttribute(interp: Interpolation, sampling: Sampling?) -> string {
    return switch (interp) {
        .Flat => "[[flat]]",
        .Linear => if (s := sampling) switch (s) {
            .Center => "[[center_no_perspective]]",
            .Centroid => "[[centroid_no_perspective]]",
            .Sample => "[[sample_no_perspective]]",
            else => "[[center_no_perspective]]",
        } else "[[center_no_perspective]]",
        .Perspective => if (s := sampling) switch (s) {
            .Center => "[[center_perspective]]",
            .Centroid => "[[centroid_perspective]]",
            .Sample => "[[sample_perspective]]",
            else => "[[center_perspective]]",
        } else "[[center_perspective]]",
        else => "[[center_perspective]]",
    };
}

/// Map a Naga `ShaderStage` to its Metal entry-point function keyword.
pub fn mslStageKeyword(stage: ShaderStage) -> string {
    return switch (stage) {
        .Vertex => "vertex",
        .Fragment => "fragment",
        .Compute => "kernel",
        .Task => "object",
        .Mesh => "mesh",
        else => "kernel",
    };
}

/// Map a Naga `SubgroupOperation` + `CollectiveOperation` to its Metal SIMD-group intrinsic.
pub fn mslSubgroupIntrinsic(op: SubgroupOperation, collective: CollectiveOperation) -> string {
    return switch (collective) {
        .Reduce => switch (op) {
            .All => "metal::simd_all",
            .Any => "metal::simd_any",
            .Add => "metal::simd_sum",
            .Mul => "metal::simd_product",
            .Min => "metal::simd_min",
            .Max => "metal::simd_max",
            .And => "metal::simd_and",
            .Or => "metal::simd_or",
            .Xor => "metal::simd_xor",
        },
        .InclusiveScan => switch (op) {
            .Add => "metal::simd_prefix_inclusive_sum",
            .Mul => "metal::simd_prefix_inclusive_product",
            else => "metal::simd_prefix_inclusive_sum",
        },
        .ExclusiveScan => switch (op) {
            .Add => "metal::simd_prefix_exclusive_sum",
            .Mul => "metal::simd_prefix_exclusive_product",
            else => "metal::simd_prefix_exclusive_sum",
        },
    };
}

// ---------------------------------------------------------------------------
// MSL Statement & Control-Flow Emitters
// ---------------------------------------------------------------------------

pub fn emitMslReturn(buf: *MslCodeBuffer, allocator: std.mem.Allocator, expr_str: string?) -> void! {
    try buf.writeIndent(allocator);
    if (e := expr_str) {
        try buf.writeStr(allocator, "return ");
        try buf.writeStr(allocator, e);
        try buf.writeStr(allocator, ";\n");
    } else {
        try buf.writeStr(allocator, "return;\n");
    }
}

pub fn emitMslDiscard(buf: *MslCodeBuffer, allocator: std.mem.Allocator) -> void! {
    try buf.writeLine(allocator, "metal::discard_fragment();");
}

pub fn emitMslBreak(buf: *MslCodeBuffer, allocator: std.mem.Allocator) -> void! {
    try buf.writeLine(allocator, "break;");
}

pub fn emitMslContinue(buf: *MslCodeBuffer, allocator: std.mem.Allocator) -> void! {
    try buf.writeLine(allocator, "continue;");
}

pub fn emitMslStore(
    buf: *MslCodeBuffer,
    allocator: std.mem.Allocator,
    pointer_expr: string,
    value_expr: string,
    needs_deref: bool,
) -> void! {
    try buf.writeIndent(allocator);
    if (needs_deref) {
        try buf.writeStr(allocator, "*(");
        try buf.writeStr(allocator, pointer_expr);
        try buf.writeStr(allocator, ")");
    } else {
        try buf.writeStr(allocator, pointer_expr);
    }
    try buf.writeStr(allocator, " = ");
    try buf.writeStr(allocator, value_expr);
    try buf.writeStr(allocator, ";\n");
}

pub fn emitMslLocalDecl(
    buf: *MslCodeBuffer,
    allocator: std.mem.Allocator,
    type_str: string,
    var_name: string,
    init_expr: string?,
) -> void! {
    try buf.writeIndent(allocator);
    try buf.writeStr(allocator, type_str);
    try buf.writeByte(allocator, ' ');
    try buf.writeStr(allocator, var_name);
    if (init_s := init_expr) {
        try buf.writeStr(allocator, " = ");
        try buf.writeStr(allocator, init_s);
    } else {
        try buf.writeStr(allocator, " = {}");
    }
    try buf.writeStr(allocator, ";\n");
}

pub fn emitMslIfHeader(buf: *MslCodeBuffer, allocator: std.mem.Allocator, cond_expr: string) -> void! {
    try buf.writeIndent(allocator);
    try buf.writeStr(allocator, "if (");
    try buf.writeStr(allocator, cond_expr);
    try buf.writeStr(allocator, ") {\n");
    buf.pushIndent();
}

pub fn emitMslElseBranch(buf: *MslCodeBuffer, allocator: std.mem.Allocator) -> void! {
    buf.popIndent();
    try buf.writeLine(allocator, "} else {");
    buf.pushIndent();
}

pub fn emitMslSwitchHeader(buf: *MslCodeBuffer, allocator: std.mem.Allocator, selector_expr: string) -> void! {
    try buf.writeIndent(allocator);
    try buf.writeStr(allocator, "switch (");
    try buf.writeStr(allocator, selector_expr);
    try buf.writeStr(allocator, ") {\n");
    buf.pushIndent();
}

pub fn emitMslSwitchCaseInt(buf: *MslCodeBuffer, allocator: std.mem.Allocator, val: i32, open_brace: bool) -> void! {
    try buf.writeIndent(allocator);
    try buf.writeStr(allocator, "case ");
    try buf.writeI32(allocator, val);
    if (open_brace) {
        try buf.writeStr(allocator, ": {\n");
        buf.pushIndent();
    } else {
        try buf.writeStr(allocator, ":\n");
    }
}

pub fn emitMslSwitchCaseUint(buf: *MslCodeBuffer, allocator: std.mem.Allocator, val: u32, open_brace: bool) -> void! {
    try buf.writeIndent(allocator);
    try buf.writeStr(allocator, "case ");
    try buf.writeU32(allocator, val);
    if (open_brace) {
        try buf.writeStr(allocator, "u: {\n");
        buf.pushIndent();
    } else {
        try buf.writeStr(allocator, "u:\n");
    }
}

pub fn emitMslSwitchDefault(buf: *MslCodeBuffer, allocator: std.mem.Allocator, open_brace: bool) -> void! {
    try buf.writeIndent(allocator);
    if (open_brace) {
        try buf.writeStr(allocator, "default: {\n");
        buf.pushIndent();
    } else {
        try buf.writeStr(allocator, "default:\n");
    }
}

pub fn emitMslLoopOpen(
    buf: *MslCodeBuffer,
    allocator: std.mem.Allocator,
    has_continuing: bool,
    loop_init_var: string,
) -> void! {
    if (has_continuing) {
        try buf.writeIndent(allocator);
        try buf.writeStr(allocator, "bool ");
        try buf.writeStr(allocator, loop_init_var);
        try buf.writeStr(allocator, " = true;\n");
    }
    try buf.writeLine(allocator, "while (true) {");
    buf.pushIndent();
    if (has_continuing) {
        try buf.writeIndent(allocator);
        try buf.writeStr(allocator, "if (!");
        try buf.writeStr(allocator, loop_init_var);
        try buf.writeStr(allocator, ") {\n");
        buf.pushIndent();
    }
}

pub fn emitMslLoopContinuingEnd(
    buf: *MslCodeBuffer,
    allocator: std.mem.Allocator,
    loop_init_var: string,
    break_if_expr: string?,
) -> void! {
    if (cond := break_if_expr) {
        try buf.writeIndent(allocator);
        try buf.writeStr(allocator, "if (");
        try buf.writeStr(allocator, cond);
        try buf.writeStr(allocator, ") { break; }\n");
    }
    buf.popIndent();
    try buf.writeLine(allocator, "}");
    try buf.writeIndent(allocator);
    try buf.writeStr(allocator, loop_init_var);
    try buf.writeStr(allocator, " = false;\n");
}

pub fn emitMslBarrierStmt(buf: *MslCodeBuffer, allocator: std.mem.Allocator, barrier: Barrier) -> void! {
    if (barrier.bits == 0) {
        try buf.writeLine(allocator, "metal::threadgroup_barrier(metal::mem_flags::mem_none);");
        return;
    }
    try buf.writeIndent(allocator);
    try buf.writeStr(allocator, "metal::threadgroup_barrier(");
    let wrote_any = false;
    if ((barrier.bits & Barrier.STORAGE.bits) != 0) {
        try buf.writeStr(allocator, "metal::mem_flags::mem_device");
        wrote_any = true;
    }
    if ((barrier.bits & Barrier.WORK_GROUP.bits) != 0) {
        if (wrote_any) try buf.writeStr(allocator, " | ");
        try buf.writeStr(allocator, "metal::mem_flags::mem_threadgroup");
        wrote_any = true;
    }
    if ((barrier.bits & Barrier.TEXTURE.bits) != 0) {
        if (wrote_any) try buf.writeStr(allocator, " | ");
        try buf.writeStr(allocator, "metal::mem_flags::mem_texture");
        wrote_any = true;
    }
    if (!wrote_any) {
        try buf.writeStr(allocator, "metal::mem_flags::mem_none");
    }
    try buf.writeStr(allocator, ");\n");
}

pub fn emitMslAtomicStmt(
    buf: *MslCodeBuffer,
    allocator: std.mem.Allocator,
    fun: AtomicFunction,
    ptr_expr: string,
    value_expr: string,
    result_var: string?,
    compare_expr: string?,
) -> void! {
    try buf.writeIndent(allocator);
    if (fun == AtomicFunction.Exchange) {
        if (cmp := compare_expr) {
            if (rv := result_var) {
                try buf.writeStr(allocator, "auto ");
                try buf.writeStr(allocator, rv);
                try buf.writeStr(allocator, " = _naga_atomic_compare_exchange(");
            } else {
                try buf.writeStr(allocator, "_naga_atomic_compare_exchange(");
            }
            try buf.writeStr(allocator, ptr_expr);
            try buf.writeStr(allocator, ", ");
            try buf.writeStr(allocator, cmp);
            try buf.writeStr(allocator, ", ");
            try buf.writeStr(allocator, value_expr);
            try buf.writeStr(allocator, ");\n");
            return;
        }
    }
    const fn_name = switch (fun) {
        .Add => "metal::atomic_fetch_add_explicit",
        .Subtract => "metal::atomic_fetch_sub_explicit",
        .And => "metal::atomic_fetch_and_explicit",
        .ExclusiveOr => "metal::atomic_fetch_xor_explicit",
        .InclusiveOr => "metal::atomic_fetch_or_explicit",
        .Min => "metal::atomic_fetch_min_explicit",
        .Max => "metal::atomic_fetch_max_explicit",
        .Exchange => "metal::atomic_exchange_explicit",
    };
    if (rv := result_var) {
        try buf.writeStr(allocator, "auto ");
        try buf.writeStr(allocator, rv);
        try buf.writeStr(allocator, " = ");
    }
    try buf.writeStr(allocator, fn_name);
    try buf.writeByte(allocator, '(');
    try buf.writeStr(allocator, ptr_expr);
    try buf.writeStr(allocator, ", ");
    try buf.writeStr(allocator, value_expr);
    try buf.writeStr(allocator, ", metal::memory_order_relaxed);\n");
}

pub fn emitMslWorkgroupUniformLoad(
    buf: *MslCodeBuffer,
    allocator: std.mem.Allocator,
    result_var: string,
    ptr_expr: string,
) -> void! {
    try buf.writeLine(allocator, "metal::threadgroup_barrier(metal::mem_flags::mem_threadgroup);");
    try buf.writeIndent(allocator);
    try buf.writeStr(allocator, "auto ");
    try buf.writeStr(allocator, result_var);
    try buf.writeStr(allocator, " = *(");
    try buf.writeStr(allocator, ptr_expr);
    try buf.writeStr(allocator, ");\n");
    try buf.writeLine(allocator, "metal::threadgroup_barrier(metal::mem_flags::mem_threadgroup);");
}

pub fn emitMslSubgroupBallot(
    buf: *MslCodeBuffer,
    allocator: std.mem.Allocator,
    result_var: string,
    predicate_expr: string?,
) -> void! {
    try buf.writeIndent(allocator);
    try buf.writeStr(allocator, "metal::uint4 ");
    try buf.writeStr(allocator, result_var);
    try buf.writeStr(allocator, " = metal::uint4(static_cast<metal::uint2>(metal::simd_ballot(");
    if (pred := predicate_expr) {
        try buf.writeStr(allocator, pred);
    } else {
        try buf.writeStr(allocator, "true");
    }
    try buf.writeStr(allocator, ")), 0u, 0u);\n");
}

pub fn emitMslSubgroupCollective(
    buf: *MslCodeBuffer,
    allocator: std.mem.Allocator,
    op: SubgroupOperation,
    collective: CollectiveOperation,
    result_var: string,
    arg_expr: string,
) -> void! {
    try buf.writeIndent(allocator);
    try buf.writeStr(allocator, "auto ");
    try buf.writeStr(allocator, result_var);
    try buf.writeStr(allocator, " = ");
    try buf.writeStr(allocator, mslSubgroupIntrinsic(op, collective));
    try buf.writeByte(allocator, '(');
    try buf.writeStr(allocator, arg_expr);
    try buf.writeStr(allocator, ");\n");
}

pub fn emitMslCallStmt(
    buf: *MslCodeBuffer,
    allocator: std.mem.Allocator,
    fn_name: string,
    args: []const string,
    result_var: string?,
) -> void! {
    try buf.writeIndent(allocator);
    if (rv := result_var) {
        try buf.writeStr(allocator, "auto ");
        try buf.writeStr(allocator, rv);
        try buf.writeStr(allocator, " = ");
    }
    try buf.writeStr(allocator, fn_name);
    try buf.writeByte(allocator, '(');
    let i: usize = 0;
    while (i < args.len) {
        if (i != 0) try buf.writeStr(allocator, ", ");
        try buf.writeStr(allocator, args[i]);
        i += 1;
    }
    try buf.writeStr(allocator, ");\n");
}

// ---------------------------------------------------------------------------
// MSL Entry-Point Signature & Stage Interface Emitters
// ---------------------------------------------------------------------------

pub struct MslStageParam {
    pub type_name: string,
    pub param_name: string,
    pub attribute: string,
}

pub fn emitMslEntryPointSignature(
    buf: *MslCodeBuffer,
    allocator: std.mem.Allocator,
    stage: ShaderStage,
    return_type: string,
    ep_name: string,
    params: []const MslStageParam,
) -> void! {
    try buf.writeIndent(allocator);
    try buf.writeStr(allocator, mslStageKeyword(stage));
    try buf.writeByte(allocator, ' ');
    try buf.writeStr(allocator, return_type);
    try buf.writeByte(allocator, ' ');
    try buf.writeStr(allocator, ep_name);
    try buf.writeStr(allocator, "(\n");
    buf.pushIndent();
    let i: usize = 0;
    while (i < params.len) {
        const p = params[i];
        try buf.writeIndent(allocator);
        try buf.writeStr(allocator, p.type_name);
        try buf.writeByte(allocator, ' ');
        try buf.writeStr(allocator, p.param_name);
        if (p.attribute.len > 0) {
            try buf.writeByte(allocator, ' ');
            try buf.writeStr(allocator, p.attribute);
        }
        if (i + 1 < params.len) {
            try buf.writeStr(allocator, ",\n");
        } else {
            try buf.writeByte(allocator, '\n');
        }
        i += 1;
    }
    buf.popIndent();
    try buf.writeLine(allocator, ") {");
    buf.pushIndent();
}

pub fn emitMslStageStruct(
    buf: *MslCodeBuffer,
    allocator: std.mem.Allocator,
    struct_name: string,
    fields: []const MslStageParam,
) -> void! {
    try buf.writeIndent(allocator);
    try buf.writeStr(allocator, "struct ");
    try buf.writeStr(allocator, struct_name);
    try buf.writeStr(allocator, " {\n");
    buf.pushIndent();
    for (f of fields) {
        try buf.writeIndent(allocator);
        try buf.writeStr(allocator, f.type_name);
        try buf.writeByte(allocator, ' ');
        try buf.writeStr(allocator, f.param_name);
        if (f.attribute.len > 0) {
            try buf.writeByte(allocator, ' ');
            try buf.writeStr(allocator, f.attribute);
        }
        try buf.writeStr(allocator, ";\n");
    }
    buf.popIndent();
    try buf.writeLine(allocator, "};");
}

/// Emit a Metal `[[buffer(N)]]` / `[[texture(N)]]` / `[[sampler(N)]]` resource binding attribute.
pub fn formatMslResourceAttribute(
    allocator: std.mem.Allocator,
    kind_prefix: string,
    slot_index: u32,
) -> []u8! {
    let out = OwnedBytes.init(allocator);
    try out.appendSlice("[[");
    try out.appendSlice(kind_prefix);
    try out.appendByte('(');
    let num_buf: [16]u8 = undefined;
    const rendered = std.fmt.bufPrint(&num_buf, "{d}", .{slot_index}) catch "";
    try out.appendSlice(rendered);
    try out.appendSlice(")]]");
    return out.toOwnedSlice();
}

/// Emit standard MSL polyfill helpers (`_naga_radians`, `_naga_degrees`, `_naga_modf`, `_naga_frexp`).
pub fn emitMslPolyfillPrelude(buf: *MslCodeBuffer, allocator: std.mem.Allocator) -> void! {
    try buf.writeLine(allocator, "template<typename T>");
    try buf.writeLine(allocator, "inline T _naga_radians(T deg) { return deg * static_cast<T>(0.017453292519943295); }");
    try buf.writeLine(allocator, "template<typename T>");
    try buf.writeLine(allocator, "inline T _naga_degrees(T rad) { return rad * static_cast<T>(57.29577951308232); }");
    try buf.writeLine(allocator, "inline uint _naga_pack2x16float(metal::float2 v) {");
    try buf.writeLine(allocator, "    return as_type<uint>(metal::half2(v));");
    try buf.writeLine(allocator, "}");
    try buf.writeLine(allocator, "inline metal::float2 _naga_unpack2x16float(uint v) {");
    try buf.writeLine(allocator, "    return metal::float2(as_type<metal::half2>(v));");
    try buf.writeLine(allocator, "}");
}
