// HLSL Backend MatCx2 struct-matrix helpers, RayQuery helpers,
// Immediate/root-constant unpacking helpers, and Mesh/Task shader helpers.
// Ported from `naga-31.0.1/src/back/hlsl/{help,ray,immediates,mesh_shader}.rs`.

const std = @import("std");
import { Handle } from "./arena.cp";
import {
    Type,
    TypeInner,
    Scalar,
    ScalarKind,
    VectorSize,
    ArraySize,
    BuiltIn,
    Binding,
} from "./ir_types.cp";
import {
    GlobalVariable,
    Expression,
} from "./ir_expr.cp";
import {
    Module,
    EntryPoint,
    MeshStageInfo,
    MeshOutputTopology,
    ShaderStage,
    PredeclaredType,
} from "./ir_stmt.cp";
import { NameMap, NameKey } from "./proc_namer.cp";
import { Alignment, roundUp } from "./proc_layouter.cp";
import { INDENT, Level, RayFlag } from "./back_common.cp";
import {
    ShaderModel,
    BindTarget,
    Options,
    Wrapped,
    WrappedType,
    WrappedStructMatrixAccess,
    StructMatrixAccessKind,
    WrappedMatCx2,
    TaskDispatchLimits,
} from "./back_hlsl_types.cp";
import {
    scalarToHlslStr,
    scalarKindToHlslCast,
    vectorSizeToHlslStr,
    vectorSizeU32,
    typeInnerSizeHlsl,
    typeInnerIsMatCx2,
    writeHlslRegisterBinding,
    writeHlslScalarOrVector,
    writeHlslMatrixType,
    writeHlslSemantic,
    writeHlslBindingModifiers,
    meshTopologyToHlslStr,
} from "./back_hlsl_conv.cp";
import {
    writeHlslTypePrefix,
    writeHlslTypeArraySuffix,
} from "./back_hlsl_help.cp";

// ============================================================================
// Struct MatCx2 Helpers (GetMat / SetMat / SetMatVec / SetMatScalar)
// ============================================================================

/// Writes the name of a `GetMat<member>On<Struct>` helper function.
pub fn writeWrappedStructMatrixGetFunctionName(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    ty: Handle(Type),
    member_index: u32,
    names: *const NameMap,
): void! {
    const sname = names.get(.Type(ty)) ?? "Struct";
    const mname = names.get(.StructMember { ty: ty, member: member_index }) ?? "member";
    try out.appendSlice(allocator, "GetMat");
    try out.appendSlice(allocator, mname);
    try out.appendSlice(allocator, "On");
    try out.appendSlice(allocator, sname);
}

/// Emits `GetMat<member>On<Struct>(Struct obj)` reconstructing `floatCx2` from `obj.m_0, obj.m_1, ...`.
pub fn writeWrappedStructMatrixGetFunction(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    wrapped: *Wrapped,
    ty: Handle(Type),
    member_index: u32,
    module: *const Module,
    names: *const NameMap,
): void! {
    const key = WrappedStructMatrixAccess{
        ty: ty,
        index: member_index,
        kind: .Get,
    };
    if (!(try wrapped.insert(allocator, .StructMatrixAccess(key)))) {
        return;
    }
    let members = module.types.get(ty).inner;
    const ms = switch (members) {
        .Struct { members: s_members } => s_members,
        else => return error.InvalidType,
    };
    if (member_index >= ms.len) {
        return;
    }
    const m = ms[member_index];
    const mat_inner = module.types.get(m.ty).inner;
    const cols: VectorSize = switch (mat_inner) {
        .Matrix { columns } => columns,
        else => return error.InvalidType,
    };
    const scalar: Scalar = switch (mat_inner) {
        .Matrix { scalar: sc } => sc,
        else => return error.InvalidType,
    };
    const sname = names.get(.Type(ty)) ?? "Struct";
    const mname = names.get(.StructMember { ty: ty, member: member_index }) ?? "member";

    try writeHlslMatrixType(allocator, out, cols, .Bi, scalar, false);
    try out.append(allocator, ' ');
    try writeWrappedStructMatrixGetFunctionName(allocator, out, ty, member_index, names);
    try out.append(allocator, '(');
    try out.appendSlice(allocator, sname);
    try out.appendSlice(allocator, " obj)\n{\n    return ");
    try writeHlslMatrixType(allocator, out, cols, .Bi, scalar, false);
    try out.append(allocator, '(');
    const col_count = vectorSizeU32(cols);
    let c: u32 = 0;
    while (c < col_count) {
        if (c > 0) {
            try out.appendSlice(allocator, ", ");
        }
        let buf: [64]u8 = [0; 64];
        const s = std.fmt.bufPrint(&buf, "obj.{s}_{d}", [mname, c]) catch "";
        try out.appendSlice(allocator, s);
        c += 1;
    }
    try out.appendSlice(allocator, ");\n}\n\n");
}

/// Writes the name of a `SetMat<member>On<Struct>` helper function.
pub fn writeWrappedStructMatrixSetFunctionName(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    ty: Handle(Type),
    member_index: u32,
    names: *const NameMap,
): void! {
    const sname = names.get(.Type(ty)) ?? "Struct";
    const mname = names.get(.StructMember { ty: ty, member: member_index }) ?? "member";
    try out.appendSlice(allocator, "SetMat");
    try out.appendSlice(allocator, mname);
    try out.appendSlice(allocator, "On");
    try out.appendSlice(allocator, sname);
}

/// Emits `void SetMat<member>On<Struct>(inout Struct obj, floatCx2 mat)`.
pub fn writeWrappedStructMatrixSetFunction(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    wrapped: *Wrapped,
    ty: Handle(Type),
    member_index: u32,
    module: *const Module,
    names: *const NameMap,
): void! {
    const key = WrappedStructMatrixAccess{
        ty: ty,
        index: member_index,
        kind: .Set,
    };
    if (!(try wrapped.insert(allocator, .StructMatrixAccess(key)))) {
        return;
    }
    let members = module.types.get(ty).inner;
    const ms = switch (members) {
        .Struct { members: s_members } => s_members,
        else => return error.InvalidType,
    };
    if (member_index >= ms.len) {
        return;
    }
    const m = ms[member_index];
    const mat_inner = module.types.get(m.ty).inner;
    const cols: VectorSize = switch (mat_inner) {
        .Matrix { columns } => columns,
        else => return error.InvalidType,
    };
    const scalar: Scalar = switch (mat_inner) {
        .Matrix { scalar: sc } => sc,
        else => return error.InvalidType,
    };
    const sname = names.get(.Type(ty)) ?? "Struct";
    const mname = names.get(.StructMember { ty: ty, member: member_index }) ?? "member";

    try out.appendSlice(allocator, "void ");
    try writeWrappedStructMatrixSetFunctionName(allocator, out, ty, member_index, names);
    try out.appendSlice(allocator, "(inout ");
    try out.appendSlice(allocator, sname);
    try out.appendSlice(allocator, " obj, ");
    try writeHlslMatrixType(allocator, out, cols, .Bi, scalar, false);
    try out.appendSlice(allocator, " mat)\n{\n");
    const col_count = vectorSizeU32(cols);
    let c: u32 = 0;
    while (c < col_count) {
        let buf: [64]u8 = [0; 64];
        const s = std.fmt.bufPrint(&buf, "    obj.{s}_{d} = mat[{d}];\n", [mname, c, c]) catch "";
        try out.appendSlice(allocator, s);
        c += 1;
    }
    try out.appendSlice(allocator, "}\n\n");
}

/// Writes the name of a `SetMatVec<member>On<Struct>` helper function.
pub fn writeWrappedStructMatrixSetVecFunctionName(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    ty: Handle(Type),
    member_index: u32,
    names: *const NameMap,
): void! {
    const sname = names.get(.Type(ty)) ?? "Struct";
    const mname = names.get(.StructMember { ty: ty, member: member_index }) ?? "member";
    try out.appendSlice(allocator, "SetMatVec");
    try out.appendSlice(allocator, mname);
    try out.appendSlice(allocator, "On");
    try out.appendSlice(allocator, sname);
}

/// Emits `void SetMatVec<member>On<Struct>(inout Struct obj, float2 vec, uint mat_idx)`.
pub fn writeWrappedStructMatrixSetVecFunction(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    wrapped: *Wrapped,
    ty: Handle(Type),
    member_index: u32,
    module: *const Module,
    names: *const NameMap,
): void! {
    const key = WrappedStructMatrixAccess{
        ty: ty,
        index: member_index,
        kind: .SetVec,
    };
    if (!(try wrapped.insert(allocator, .StructMatrixAccess(key)))) {
        return;
    }
    let members = module.types.get(ty).inner;
    const ms = switch (members) {
        .Struct { members: s_members } => s_members,
        else => return error.InvalidType,
    };
    if (member_index >= ms.len) {
        return;
    }
    const m = ms[member_index];
    const mat_inner = module.types.get(m.ty).inner;
    const cols: VectorSize = switch (mat_inner) {
        .Matrix { columns } => columns,
        else => return error.InvalidType,
    };
    const scalar: Scalar = switch (mat_inner) {
        .Matrix { scalar: sc } => sc,
        else => return error.InvalidType,
    };
    const sname = names.get(.Type(ty)) ?? "Struct";
    const mname = names.get(.StructMember { ty: ty, member: member_index }) ?? "member";

    try out.appendSlice(allocator, "void ");
    try writeWrappedStructMatrixSetVecFunctionName(allocator, out, ty, member_index, names);
    try out.appendSlice(allocator, "(inout ");
    try out.appendSlice(allocator, sname);
    try out.appendSlice(allocator, " obj, ");
    try writeHlslScalarOrVector(allocator, out, scalar, .Bi);
    try out.appendSlice(allocator, " vec, uint mat_idx)\n{\n    switch(mat_idx) {\n");
    const col_count = vectorSizeU32(cols);
    let c: u32 = 0;
    while (c < col_count) {
        let buf: [80]u8 = [0; 80];
        const s = std.fmt.bufPrint(&buf, "        case {d}: {{ obj.{s}_{d} = vec; break; }}\n", [c, mname, c]) catch "";
        try out.appendSlice(allocator, s);
        c += 1;
    }
    try out.appendSlice(allocator, "    }\n}\n\n");
}

/// Writes the name of a `SetMatScalar<member>On<Struct>` helper function.
pub fn writeWrappedStructMatrixSetScalarFunctionName(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    ty: Handle(Type),
    member_index: u32,
    names: *const NameMap,
): void! {
    const sname = names.get(.Type(ty)) ?? "Struct";
    const mname = names.get(.StructMember { ty: ty, member: member_index }) ?? "member";
    try out.appendSlice(allocator, "SetMatScalar");
    try out.appendSlice(allocator, mname);
    try out.appendSlice(allocator, "On");
    try out.appendSlice(allocator, sname);
}

/// Emits `void SetMatScalar<member>On<Struct>(inout Struct obj, float scalar, uint mat_idx, uint vec_idx)`.
pub fn writeWrappedStructMatrixSetScalarFunction(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    wrapped: *Wrapped,
    ty: Handle(Type),
    member_index: u32,
    module: *const Module,
    names: *const NameMap,
): void! {
    const key = WrappedStructMatrixAccess{
        ty: ty,
        index: member_index,
        kind: .SetScalar,
    };
    if (!(try wrapped.insert(allocator, .StructMatrixAccess(key)))) {
        return;
    }
    let members = module.types.get(ty).inner;
    const ms = switch (members) {
        .Struct { members: s_members } => s_members,
        else => return error.InvalidType,
    };
    if (member_index >= ms.len) {
        return;
    }
    const m = ms[member_index];
    const mat_inner = module.types.get(m.ty).inner;
    const cols: VectorSize = switch (mat_inner) {
        .Matrix { columns } => columns,
        else => return error.InvalidType,
    };
    const scalar: Scalar = switch (mat_inner) {
        .Matrix { scalar: sc } => sc,
        else => return error.InvalidType,
    };
    const sname = names.get(.Type(ty)) ?? "Struct";
    const mname = names.get(.StructMember { ty: ty, member: member_index }) ?? "member";

    try out.appendSlice(allocator, "void ");
    try writeWrappedStructMatrixSetScalarFunctionName(allocator, out, ty, member_index, names);
    try out.appendSlice(allocator, "(inout ");
    try out.appendSlice(allocator, sname);
    try out.appendSlice(allocator, " obj, ");
    try out.appendSlice(allocator, try scalarToHlslStr(scalar));
    try out.appendSlice(allocator, " scalar, uint mat_idx, uint vec_idx)\n{\n    switch(mat_idx) {\n");
    const col_count = vectorSizeU32(cols);
    let c: u32 = 0;
    while (c < col_count) {
        let buf: [96]u8 = [0; 96];
        const s = std.fmt.bufPrint(&buf, "        case {d}: {{ obj.{s}_{d}[vec_idx] = scalar; break; }}\n", [c, mname, c]) catch "";
        try out.appendSlice(allocator, s);
        c += 1;
    }
    try out.appendSlice(allocator, "    }\n}\n\n");
}

/// Emits the standalone `__matCx2` wrapper struct and `GetMatCx2` / `SetMatCx2` helpers
/// used when arrays of `matCx2` appear in uniform buffers.
pub fn writeMatCx2TypedefAndFunctions(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    wrapped: *Wrapped,
    columns: VectorSize,
): void! {
    const key = WrappedMatCx2{ columns: columns };
    if (!(try wrapped.insert(allocator, .MatCx2(key)))) {
        return;
    }
    const c_str = vectorSizeToHlslStr(columns);
    const col_count = vectorSizeU32(columns);
    let buf: [96]u8 = [0; 96];

    const hdr = std.fmt.bufPrint(&buf, "struct __mat{s}x2 {{\n", [c_str]) catch "";
    try out.appendSlice(allocator, hdr);
    let c: u32 = 0;
    while (c < col_count) {
        const fld = std.fmt.bufPrint(&buf, "    float2 _{d};\n", [c]) catch "";
        try out.appendSlice(allocator, fld);
        c += 1;
    }
    try out.appendSlice(allocator, "};\n");

    const get_sig = std.fmt.bufPrint(&buf, "float{s}x2 __get_mat{s}x2(__mat{s}x2 m) {{ return float{s}x2(", [c_str, c_str, c_str, c_str]) catch "";
    try out.appendSlice(allocator, get_sig);
    c = 0;
    while (c < col_count) {
        if (c > 0) {
            try out.appendSlice(allocator, ", ");
        }
        const arg = std.fmt.bufPrint(&buf, "m._{d}", [c]) catch "";
        try out.appendSlice(allocator, arg);
        c += 1;
    }
    try out.appendSlice(allocator, "); }\n\n");
}

// ============================================================================
// RayQuery Helpers (Ported from `ray.rs`)
// ============================================================================

/// Emits `RayDescFromRayDesc_(<naga_ray_desc>)` converting Naga's `RayDesc` struct to HLSL `RayDesc`.
pub fn writeRayDescConstructorFunction(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    naga_ray_desc_type: string,
): void! {
    try out.appendSlice(allocator, "RayDesc RayDescFromRayDesc_(");
    try out.appendSlice(allocator, naga_ray_desc_type);
    try out.appendSlice(allocator, " arg0)\n{\n");
    try out.appendSlice(allocator, "    RayDesc ret = (RayDesc)0;\n");
    try out.appendSlice(allocator, "    ret.Origin = arg0.origin;\n");
    try out.appendSlice(allocator, "    ret.TMin = arg0.tmin;\n");
    try out.appendSlice(allocator, "    ret.Direction = arg0.dir;\n");
    try out.appendSlice(allocator, "    ret.TMax = arg0.tmax;\n");
    try out.appendSlice(allocator, "    return ret;\n}\n\n");
}

/// Emits `GetCommittedIntersection(RayQuery<RAY_FLAG_NONE> rq, ...)` helper returning Naga's `RayIntersection`.
pub fn writeCommittedIntersectionFunction(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    intersection_type: string,
    tracking: bool,
): void! {
    try out.appendSlice(allocator, intersection_type);
    try out.appendSlice(allocator, " GetCommittedIntersection(RayQuery<RAY_FLAG_NONE> rq");
    if (tracking) {
        try out.appendSlice(allocator, ", uint rq_tracker");
    }
    try out.appendSlice(allocator, ")\n{\n");
    try out.appendSlice(allocator, "    ");
    try out.appendSlice(allocator, intersection_type);
    try out.appendSlice(allocator, " ret = (");
    try out.appendSlice(allocator, intersection_type);
    try out.appendSlice(allocator, ")0;\n");
    if (tracking) {
        try out.appendSlice(allocator, "    if ((rq_tracker & 4u) == 0u) { return ret; }\n");
    }
    try out.appendSlice(allocator, "    uint status = rq.CommittedStatus();\n");
    try out.appendSlice(allocator, "    ret.kind = status;\n");
    try out.appendSlice(allocator, "    if (status != COMMITTED_NOTHING) {\n");
    try out.appendSlice(allocator, "        ret.t = rq.CommittedRayT();\n");
    try out.appendSlice(allocator, "        ret.instance_custom_data = rq.CommittedInstanceID();\n");
    try out.appendSlice(allocator, "        ret.instance_index = rq.CommittedInstanceIndex();\n");
    try out.appendSlice(allocator, "        ret.sbt_record_offset = rq.CommittedInstanceContributionToHitGroupIndex();\n");
    try out.appendSlice(allocator, "        ret.geometry_index = rq.CommittedGeometryIndex();\n");
    try out.appendSlice(allocator, "        ret.primitive_index = rq.CommittedPrimitiveIndex();\n");
    try out.appendSlice(allocator, "        if (status == COMMITTED_TRIANGLE_HIT) {\n");
    try out.appendSlice(allocator, "            ret.barycentrics = rq.CommittedTriangleBarycentrics();\n");
    try out.appendSlice(allocator, "            ret.front_face = rq.CommittedTriangleFrontFace();\n");
    try out.appendSlice(allocator, "        }\n");
    try out.appendSlice(allocator, "        ret.object_to_world = rq.CommittedObjectToWorld4x3();\n");
    try out.appendSlice(allocator, "        ret.world_to_object = rq.CommittedWorldToObject4x3();\n");
    try out.appendSlice(allocator, "    }\n");
    try out.appendSlice(allocator, "    return ret;\n}\n\n");
}

/// Emits `GetCandidateIntersection(RayQuery<RAY_FLAG_NONE> rq, ...)` helper returning Naga's `RayIntersection`.
pub fn writeCandidateIntersectionFunction(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    intersection_type: string,
    tracking: bool,
): void! {
    try out.appendSlice(allocator, intersection_type);
    try out.appendSlice(allocator, " GetCandidateIntersection(RayQuery<RAY_FLAG_NONE> rq");
    if (tracking) {
        try out.appendSlice(allocator, ", uint rq_tracker");
    }
    try out.appendSlice(allocator, ")\n{\n");
    try out.appendSlice(allocator, "    ");
    try out.appendSlice(allocator, intersection_type);
    try out.appendSlice(allocator, " ret = (");
    try out.appendSlice(allocator, intersection_type);
    try out.appendSlice(allocator, ")0;\n");
    if (tracking) {
        try out.appendSlice(allocator, "    if ((rq_tracker & 2u) == 0u) { return ret; }\n");
    }
    try out.appendSlice(allocator, "    uint status = rq.CandidateType();\n");
    try out.appendSlice(allocator, "    ret.kind = status + 1u;\n");
    try out.appendSlice(allocator, "    ret.instance_custom_data = rq.CandidateInstanceID();\n");
    try out.appendSlice(allocator, "    ret.instance_index = rq.CandidateInstanceIndex();\n");
    try out.appendSlice(allocator, "    ret.sbt_record_offset = rq.CandidateInstanceContributionToHitGroupIndex();\n");
    try out.appendSlice(allocator, "    ret.geometry_index = rq.CandidateGeometryIndex();\n");
    try out.appendSlice(allocator, "    ret.primitive_index = rq.CandidatePrimitiveIndex();\n");
    try out.appendSlice(allocator, "    if (status == CANDIDATE_NON_OPAQUE_TRIANGLE) {\n");
    try out.appendSlice(allocator, "        ret.t = rq.CandidateTriangleRayT();\n");
    try out.appendSlice(allocator, "        ret.barycentrics = rq.CandidateTriangleBarycentrics();\n");
    try out.appendSlice(allocator, "        ret.front_face = rq.CandidateTriangleFrontFace();\n");
    try out.appendSlice(allocator, "    }\n");
    try out.appendSlice(allocator, "    ret.object_to_world = rq.CandidateObjectToWorld4x3();\n");
    try out.appendSlice(allocator, "    ret.world_to_object = rq.CandidateWorldToObject4x3();\n");
    try out.appendSlice(allocator, "    return ret;\n}\n\n");
}

/// Emits inline ray-query initialization statement with optional validation/state tracking.
pub fn writeRayQueryInitializeStmt(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    level: Level,
    query_name: string,
    accel_str: string,
    desc_str: string,
    tracking: bool,
): void! {
    if (tracking) {
        try level.write(allocator, out);
        try out.appendSlice(allocator, "{\n");
        const inner = level.next();
        try inner.write(allocator, out);
        try out.appendSlice(allocator, "RayDesc _naga_desc = RayDescFromRayDesc_(");
        try out.appendSlice(allocator, desc_str);
        try out.appendSlice(allocator, ");\n");
        try inner.write(allocator, out);
        try out.appendSlice(allocator, "bool _naga_valid = (_naga_desc.TMin >= 0.0) && (_naga_desc.TMin <= _naga_desc.TMax) && !any(isnan(_naga_desc.Origin)) && !any(isinf(_naga_desc.Origin)) && !any(isnan(_naga_desc.Direction)) && !any(isinf(_naga_desc.Direction));\n");
        try inner.write(allocator, out);
        try out.appendSlice(allocator, "if (_naga_valid) {\n");
        const inner2 = inner.next();
        try inner2.write(allocator, out);
        try out.appendSlice(allocator, query_name);
        try out.appendSlice(allocator, ".TraceRayInline(");
        try out.appendSlice(allocator, accel_str);
        try out.appendSlice(allocator, ", ");
        try out.appendSlice(allocator, desc_str);
        try out.appendSlice(allocator, ".flags, ");
        try out.appendSlice(allocator, desc_str);
        try out.appendSlice(allocator, ".cull_mask, _naga_desc);\n");
        try inner2.write(allocator, out);
        try out.appendSlice(allocator, query_name);
        try out.appendSlice(allocator, "_tracker = 1u;\n");
        try inner.write(allocator, out);
        try out.appendSlice(allocator, "}\n");
        try level.write(allocator, out);
        try out.appendSlice(allocator, "}\n");
    } else {
        try level.write(allocator, out);
        try out.appendSlice(allocator, query_name);
        try out.appendSlice(allocator, ".TraceRayInline(");
        try out.appendSlice(allocator, accel_str);
        try out.appendSlice(allocator, ", ");
        try out.appendSlice(allocator, desc_str);
        try out.appendSlice(allocator, ".flags, ");
        try out.appendSlice(allocator, desc_str);
        try out.appendSlice(allocator, ".cull_mask, RayDescFromRayDesc_(");
        try out.appendSlice(allocator, desc_str);
        try out.appendSlice(allocator, "));\n");
    }
}

/// Emits `bool <result> = <query>.Proceed();` with optional tracker state update.
pub fn writeRayQueryProceedStmt(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    level: Level,
    query_name: string,
    result_name: string,
    tracking: bool,
): void! {
    try level.write(allocator, out);
    if (tracking) {
        try out.appendSlice(allocator, "bool ");
        try out.appendSlice(allocator, result_name);
        try out.appendSlice(allocator, " = false;\n");
        try level.write(allocator, out);
        try out.appendSlice(allocator, "if ((");
        try out.appendSlice(allocator, query_name);
        try out.appendSlice(allocator, "_tracker & 1u) != 0u) {\n");
        const inner = level.next();
        try inner.write(allocator, out);
        try out.appendSlice(allocator, result_name);
        try out.appendSlice(allocator, " = ");
        try out.appendSlice(allocator, query_name);
        try out.appendSlice(allocator, ".Proceed();\n");
        try inner.write(allocator, out);
        try out.appendSlice(allocator, query_name);
        try out.appendSlice(allocator, "_tracker = ");
        try out.appendSlice(allocator, result_name);
        try out.appendSlice(allocator, " ? (");
        try out.appendSlice(allocator, query_name);
        try out.appendSlice(allocator, "_tracker | 2u) : ((");
        try out.appendSlice(allocator, query_name);
        try out.appendSlice(allocator, "_tracker & ~2u) | 4u);\n");
        try level.write(allocator, out);
        try out.appendSlice(allocator, "}\n");
    } else {
        try out.appendSlice(allocator, "bool ");
        try out.appendSlice(allocator, result_name);
        try out.appendSlice(allocator, " = ");
        try out.appendSlice(allocator, query_name);
        try out.appendSlice(allocator, ".Proceed();\n");
    }
}

/// Emits `<query>.CommitProceduralPrimitiveHit(<hit_t>);`.
pub fn writeRayQueryGenerateIntersectionStmt(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    level: Level,
    query_name: string,
    hit_t_str: string,
    tracking: bool,
): void! {
    try level.write(allocator, out);
    if (tracking) {
        try out.appendSlice(allocator, "if ((");
        try out.appendSlice(allocator, query_name);
        try out.appendSlice(allocator, "_tracker & 2u) != 0u && ");
        try out.appendSlice(allocator, query_name);
        try out.appendSlice(allocator, ".CandidateType() == CANDIDATE_PROCEDURAL_PRIMITIVE) {\n");
        const inner = level.next();
        try inner.write(allocator, out);
        try out.appendSlice(allocator, query_name);
        try out.appendSlice(allocator, ".CommitProceduralPrimitiveHit(");
        try out.appendSlice(allocator, hit_t_str);
        try out.appendSlice(allocator, ");\n");
        try level.write(allocator, out);
        try out.appendSlice(allocator, "}\n");
    } else {
        try out.appendSlice(allocator, query_name);
        try out.appendSlice(allocator, ".CommitProceduralPrimitiveHit(");
        try out.appendSlice(allocator, hit_t_str);
        try out.appendSlice(allocator, ");\n");
    }
}

/// Emits `<query>.CommitNonOpaqueTriangleHit();`.
pub fn writeRayQueryConfirmIntersectionStmt(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    level: Level,
    query_name: string,
    tracking: bool,
): void! {
    try level.write(allocator, out);
    if (tracking) {
        try out.appendSlice(allocator, "if ((");
        try out.appendSlice(allocator, query_name);
        try out.appendSlice(allocator, "_tracker & 2u) != 0u && ");
        try out.appendSlice(allocator, query_name);
        try out.appendSlice(allocator, ".CandidateType() == CANDIDATE_NON_OPAQUE_TRIANGLE) {\n");
        const inner = level.next();
        try inner.write(allocator, out);
        try out.appendSlice(allocator, query_name);
        try out.appendSlice(allocator, ".CommitNonOpaqueTriangleHit();\n");
        try level.write(allocator, out);
        try out.appendSlice(allocator, "}\n");
    } else {
        try out.appendSlice(allocator, query_name);
        try out.appendSlice(allocator, ".CommitNonOpaqueTriangleHit();\n");
    }
}

/// Emits `<query>.Abort();`.
pub fn writeRayQueryTerminateStmt(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    level: Level,
    query_name: string,
    tracking: bool,
): void! {
    try level.write(allocator, out);
    if (tracking) {
        try out.appendSlice(allocator, "if ((");
        try out.appendSlice(allocator, query_name);
        try out.appendSlice(allocator, "_tracker & 1u) != 0u) {\n");
        const inner = level.next();
        try inner.write(allocator, out);
        try out.appendSlice(allocator, query_name);
        try out.appendSlice(allocator, ".Abort();\n");
        try inner.write(allocator, out);
        try out.appendSlice(allocator, query_name);
        try out.appendSlice(allocator, "_tracker = 4u;\n");
        try level.write(allocator, out);
        try out.appendSlice(allocator, "}\n");
    } else {
        try out.appendSlice(allocator, query_name);
        try out.appendSlice(allocator, ".Abort();\n");
    }
}

// ============================================================================
// Immediate / Root Constant Helpers (Ported from `immediates.rs`)
// ============================================================================

/// Formats an indexed word access into the raw `uint4` immediate cbuffer array:
/// `<raw>[word / 4].<comp>`.
pub fn writeImmediateWord(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    raw_name: string,
    word: u32,
): void! {
    const vec_idx = word / 4;
    const comp_idx = word % 4;
    const comp_ch: u8 = switch (comp_idx) {
        0 => 'x',
        1 => 'y',
        2 => 'z',
        else => 'w',
    };
    let buf: [64]u8 = [0; 64];
    const s = std.fmt.bufPrint(&buf, "{s}[{d}].{c}", [raw_name, vec_idx, comp_ch]) catch "";
    try out.appendSlice(allocator, s);
}

/// Emits the global declaration for an `AddressSpace.Immediate` variable:
/// a raw `cbuffer` of `uint4` words plus a `static` typed variable unpacked in entry points.
pub fn writeGlobalImmediate(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    var_name: string,
    raw_name: string,
    ty: Handle(Type),
    target: BindTarget,
    sm: ShaderModel,
    module: *const Module,
    names: *const NameMap,
): void! {
    const byte_size = try typeInnerSizeHlsl(module.types.get(ty).inner, module);
    const num_vec4 = (byte_size + 15) / 16;
    const count = if (num_vec4 == 0) u32(1) else num_vec4;

    try out.appendSlice(allocator, "cbuffer ");
    try out.appendSlice(allocator, raw_name);
    try out.appendSlice(allocator, "_cbuf");
    try writeHlslRegisterBinding(allocator, out, 'b', target, sm);
    try out.appendSlice(allocator, " {\n");
    let buf: [64]u8 = [0; 64];
    const decl = std.fmt.bufPrint(&buf, "    uint4 {s}[{d}];\n", [raw_name, count]) catch "";
    try out.appendSlice(allocator, decl);
    try out.appendSlice(allocator, "};\n");

    try out.appendSlice(allocator, "static ");
    try writeHlslTypePrefix(allocator, out, ty, module, names);
    try out.append(allocator, ' ');
    try out.appendSlice(allocator, var_name);
    try writeHlslTypeArraySuffix(allocator, out, ty, module);
    try out.appendSlice(allocator, ";\n\n");
}

/// Emits an HLSL expression loading a single scalar from `raw_name` at `byte_offset`.
pub fn writeImmediateScalarLoad(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    raw_name: string,
    scalar: Scalar,
    byte_offset: u32,
): void! {
    const word = byte_offset / 4;
    switch (scalar.kind) {
        .Float => switch (scalar.width) {
            4 => {
                try out.appendSlice(allocator, "asfloat(");
                try writeImmediateWord(allocator, out, raw_name, word);
                try out.append(allocator, ')');
            },
            2 => {
                const shift = (byte_offset % 4) * 8;
                try out.appendSlice(allocator, "half(f16tof32((");
                try writeImmediateWord(allocator, out, raw_name, word);
                if (shift > 0) {
                    try out.appendSlice(allocator, " >> 16u");
                }
                try out.appendSlice(allocator, ") & 0xFFFFu))");
            },
            8 => {
                try out.appendSlice(allocator, "asdouble(");
                try writeImmediateWord(allocator, out, raw_name, word);
                try out.appendSlice(allocator, ", ");
                try writeImmediateWord(allocator, out, raw_name, word + 1);
                try out.append(allocator, ')');
            },
            else => return error.UnsupportedScalar,
        },
        .Sint => switch (scalar.width) {
            4 => {
                try out.appendSlice(allocator, "asint(");
                try writeImmediateWord(allocator, out, raw_name, word);
                try out.append(allocator, ')');
            },
            8 => {
                try out.appendSlice(allocator, "(int64_t(");
                try writeImmediateWord(allocator, out, raw_name, word);
                try out.appendSlice(allocator, ") | (int64_t(");
                try writeImmediateWord(allocator, out, raw_name, word + 1);
                try out.appendSlice(allocator, ") << 32))");
            },
            else => {
                try out.appendSlice(allocator, "asint(");
                try writeImmediateWord(allocator, out, raw_name, word);
                try out.append(allocator, ')');
            },
        },
        .Uint => switch (scalar.width) {
            4 => {
                try writeImmediateWord(allocator, out, raw_name, word);
            },
            8 => {
                try out.appendSlice(allocator, "(uint64_t(");
                try writeImmediateWord(allocator, out, raw_name, word);
                try out.appendSlice(allocator, ") | (uint64_t(");
                try writeImmediateWord(allocator, out, raw_name, word + 1);
                try out.appendSlice(allocator, ") << 32u))");
            },
            else => {
                try writeImmediateWord(allocator, out, raw_name, word);
            },
        },
        .Bool => {
            try out.append(allocator, '(');
            try writeImmediateWord(allocator, out, raw_name, word);
            try out.appendSlice(allocator, " != 0u)");
        },
        else => return error.UnsupportedScalar,
    }
}

/// Recursively emits statements unpacking `ty` from `raw_name` at `byte_offset` into `dst_expr`.
pub fn writeImmediateUnpackStmts(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    level: Level,
    dst_expr: string,
    raw_name: string,
    ty: Handle(Type),
    byte_offset: u32,
    module: *const Module,
    names: *const NameMap,
): void! {
    const inner = module.types.get(ty).inner;
    switch (inner) {
        .Scalar => |sc| {
            try level.write(allocator, out);
            try out.appendSlice(allocator, dst_expr);
            try out.appendSlice(allocator, " = ");
            try writeImmediateScalarLoad(allocator, out, raw_name, sc, byte_offset);
            try out.appendSlice(allocator, ";\n");
        },
        .Vector { size, scalar } => {
            try level.write(allocator, out);
            try out.appendSlice(allocator, dst_expr);
            try out.appendSlice(allocator, " = ");
            try writeHlslScalarOrVector(allocator, out, scalar, size);
            try out.append(allocator, '(');
            const n = vectorSizeU32(size);
            let i: u32 = 0;
            while (i < n) {
                if (i > 0) {
                    try out.appendSlice(allocator, ", ");
                }
                try writeImmediateScalarLoad(allocator, out, raw_name, scalar, byte_offset + i * u32(scalar.width));
                i += 1;
            }
            try out.appendSlice(allocator, ");\n");
        },
        .Matrix { columns, rows, scalar } => {
            const col_stride = Alignment.fromVectorSize(rows).value * u32(scalar.width);
            const col_count = vectorSizeU32(columns);
            let c: u32 = 0;
            while (c < col_count) {
                let cbuf: [128]u8 = [0; 128];
                const col_dst = std.fmt.bufPrint(&cbuf, "{s}[{d}]", [dst_expr, c]) catch dst_expr;
                try level.write(allocator, out);
                try out.appendSlice(allocator, col_dst);
                try out.appendSlice(allocator, " = ");
                try writeHlslScalarOrVector(allocator, out, scalar, rows);
                try out.append(allocator, '(');
                const r_count = vectorSizeU32(rows);
                let r: u32 = 0;
                while (r < r_count) {
                    if (r > 0) {
                        try out.appendSlice(allocator, ", ");
                    }
                    try writeImmediateScalarLoad(
                        allocator,
                        out,
                        raw_name,
                        scalar,
                        byte_offset + c * col_stride + r * u32(scalar.width),
                    );
                    r += 1;
                }
                try out.appendSlice(allocator, ");\n");
                c += 1;
            }
        },
        .Array { base, size, stride } => {
            const count: u32 = switch (size) {
                .Constant => |n| n,
                else => 1,
            };
            let i: u32 = 0;
            while (i < count) {
                const elem_dst = try std.fmt.allocPrint(allocator, "{s}[{d}]", [dst_expr, i]);
                defer { unsafe { allocator.free(elem_dst); } }
                try writeImmediateUnpackStmts(
                    allocator,
                    out,
                    level,
                    elem_dst,
                    raw_name,
                    base,
                    byte_offset + i * stride,
                    module,
                    names,
                );
                i += 1;
            }
        },
        .Struct { members } => {
            let m_idx: usize = 0;
            while (m_idx < members.len) {
                const m = members[m_idx];
                const mname = names.get(.StructMember { ty: ty, member: u32(m_idx) }) ?? "member";
                const m_inner = module.types.get(m.ty).inner;
                if (typeInnerIsMatCx2(m_inner)) {
                    const cols = switch (m_inner) {
                        .Matrix { columns } => vectorSizeU32(columns),
                        else => 2,
                    };
                    const sc = switch (m_inner) {
                        .Matrix { scalar } => scalar,
                        else => Scalar.F32,
                    };
                    const col_stride = u32(sc.width) * 2;
                    let c: u32 = 0;
                    while (c < cols) {
                        try level.write(allocator, out);
                        let lbuf: [128]u8 = [0; 128];
                        const field_dst = std.fmt.bufPrint(&lbuf, "{s}.{s}_{d}", [dst_expr, mname, c]) catch "";
                        try out.appendSlice(allocator, field_dst);
                        try out.appendSlice(allocator, " = ");
                        try writeHlslScalarOrVector(allocator, out, sc, .Bi);
                        try out.append(allocator, '(');
                        try writeImmediateScalarLoad(allocator, out, raw_name, sc, byte_offset + m.offset + c * col_stride);
                        try out.appendSlice(allocator, ", ");
                        try writeImmediateScalarLoad(allocator, out, raw_name, sc, byte_offset + m.offset + c * col_stride + u32(sc.width));
                        try out.appendSlice(allocator, ");\n");
                        c += 1;
                    }
                } else {
                    const field_dst = try std.fmt.allocPrint(allocator, "{s}.{s}", [dst_expr, mname]);
                    defer { unsafe { allocator.free(field_dst); } }
                    try writeImmediateUnpackStmts(
                        allocator,
                        out,
                        level,
                        field_dst,
                        raw_name,
                        m.ty,
                        byte_offset + m.offset,
                        module,
                        names,
                    );
                }
                m_idx += 1;
            }
        },
        else => {},
    }
}

// ============================================================================
// Mesh & Task Shader Helpers (Ported from `mesh_shader.rs`)
// ============================================================================

/// Writes the HLSL `[outputtopology("triangle"|"line")]` attribute for a mesh entry point.
pub fn writeMeshOutputTopologyAttr(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    topology: MeshOutputTopology,
): void! {
    const topo_str = try meshTopologyToHlslStr(topology);
    try out.appendSlice(allocator, "[outputtopology(\"");
    try out.appendSlice(allocator, topo_str);
    try out.appendSlice(allocator, "\")]\n");
}

/// Writes the HLSL `DispatchMesh(x, y, z, payload)` call for a task shader entry point,
/// clamping grid dimensions to `TaskDispatchLimits` if configured.
pub fn writeTaskDispatchMeshCall(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    level: Level,
    grid_expr: string,
    payload_var: string,
    limits: TaskDispatchLimits?,
): void! {
    try level.write(allocator, out);
    try out.appendSlice(allocator, "uint3 _naga_grid = ");
    try out.appendSlice(allocator, grid_expr);
    try out.appendSlice(allocator, ";\n");
    if (lim := limits) {
        let buf: [160]u8 = [0; 160];
        const s = std.fmt.bufPrint(
            &buf,
            "if (_naga_grid.x > {d}u || _naga_grid.y > {d}u || _naga_grid.z > {d}u || (uint64_t(_naga_grid.x) * uint64_t(_naga_grid.y) * uint64_t(_naga_grid.z)) > {d}uL) {{ _naga_grid = uint3(0u, 0u, 0u); }}\n",
            [lim.max_mesh_workgroups_per_dim, lim.max_mesh_workgroups_per_dim, lim.max_mesh_workgroups_per_dim, lim.max_mesh_workgroups_total],
        ) catch "";
        try level.write(allocator, out);
        try out.appendSlice(allocator, s);
    }
    try level.write(allocator, out);
    try out.appendSlice(allocator, "DispatchMesh(_naga_grid.x, _naga_grid.y, _naga_grid.z, ");
    try out.appendSlice(allocator, payload_var);
    try out.appendSlice(allocator, ");\n");
}

/// Writes an HLSL mesh shader vertex or primitive output struct.
pub fn writeEpMeshOutputStruct(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    struct_name: string,
    ty: Handle(Type),
    module: *const Module,
    names: *const NameMap,
): void! {
    const ms = switch (module.types.get(ty).inner) {
        .Struct { members: s_members } => s_members,
        else => return error.InvalidType,
    };
    try out.appendSlice(allocator, "struct ");
    try out.appendSlice(allocator, struct_name);
    try out.appendSlice(allocator, " {\n");
    let i: usize = 0;
    while (i < ms.len) {
        const m = ms[i];
        const mname = names.get(.StructMember { ty: ty, member: u32(i) }) ?? "member";
        // Skip virtual mesh builtins (PointIndex / LineIndices / TriangleIndices)
        let is_virtual = false;
        if (b := m.binding) {
            switch (b) {
                .BuiltIn => |bi| {
                    switch (bi) {
                        .PointIndex | .LineIndices | .TriangleIndices => {
                            is_virtual = true;
                        },
                        else => {},
                    }
                },
                else => {},
            }
        }
        if (!is_virtual) {
            try out.appendSlice(allocator, INDENT);
            if (b := m.binding) {
                try writeHlslBindingModifiers(allocator, out, b);
            }
            try writeHlslTypePrefix(allocator, out, m.ty, module, names);
            try out.append(allocator, ' ');
            try out.appendSlice(allocator, mname);
            try writeHlslTypeArraySuffix(allocator, out, m.ty, module);
            if (b := m.binding) {
                try writeHlslSemantic(allocator, out, b, .Mesh, true, null);
            }
            try out.appendSlice(allocator, ";\n");
        }
        i += 1;
    }
    try out.appendSlice(allocator, "};\n\n");
}

/// Writes the HLSL `out indices uint2|uint3` parameter for a mesh shader entry point.
pub fn writeEpMeshOutputIndicesParam(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    topology: MeshOutputTopology,
    max_primitives: u32,
): void! {
    const idx_ty = switch (topology) {
        .Lines => "uint2",
        .Triangles => "uint3",
        .Points => "uint",
    };
    let buf: [64]u8 = [0; 64];
    const s = std.fmt.bufPrint(&buf, "out indices {s} _naga_indices[{d}]", [idx_ty, max_primitives]) catch "";
    try out.appendSlice(allocator, s);
}
