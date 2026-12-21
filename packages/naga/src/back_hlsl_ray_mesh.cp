// HLSL backend Ray Query (DXR 1.1) and Mesh / Task (Amplification) Shader code generation.
// Ported from `naga-31.0.1/src/back/hlsl/{ray,mesh_shader}.rs`.

const std = @import("std");
import { Handle, UniqueArena } from "./arena.cp";
import {
    Type,
    TypeInner,
    Scalar,
    ScalarKind,
    VectorSize,
    ArraySize,
    BuiltIn,
    Binding,
    StructMember,
} from "./ir_types.cp";
import {
    Expression,
    GlobalVariable,
    LocalVariable,
} from "./ir_expr.cp";
import {
    Function,
    EntryPoint,
    Module,
    ShaderStage,
    MeshOutputTopology,
    MeshStageInfo,
    RayQueryFunction,
    RayPipelineFunction,
} from "./ir_stmt.cp";
import { NameKey, NameMap, EntryPointIndex } from "./proc_namer.cp";
import { Level, INDENT, RayFlag, FunctionType, FunctionCtx } from "./back_common.cp";
import {
    LOCATION_SEMANTIC,
    ShaderModel,
    TaskDispatchLimits,
    Options,
    EpStructMember,
    EntryPointInterface,
} from "./back_hlsl_types.cp";
import {
    builtInToHlslStr,
    meshTopologyToHlslStr,
    writeHlslSemantic,
    writeHlslBindingModifiers,
} from "./back_hlsl_conv.cp";
import {
    writeHlslTypePrefix,
    writeHlslTypeArraySuffix,
} from "./back_hlsl_help.cp";

// ============================================================================
// Formatting Helpers
// ============================================================================

/// Format-append helper for HLSL ray/mesh code generation buffers.
pub fn hlslRayMeshAppendFmt(
    allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), comptime fmt: string, args: anytype,
): void! {
    const tmp = try std.fmt.allocPrint(allocator, fmt, args);
    defer { unsafe { allocator.free(tmp); } }
    try out.appendSlice(allocator, tmp);
}

/// Writes indentation spaces for `level` into `out`.
pub fn writeHlslRayMeshIndent(
    allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), level: Level,
): void! {
    let i: usize = 0;
    while (i < level.depth) {
        try out.appendSlice(allocator, INDENT);
        i += 1;
    }
}

// ============================================================================
// Part 1: DXR 1.1 Ray Query Code Generation (from `back/hlsl/ray.rs`)
// ============================================================================

/// Runtime state-tracking bitflags for Naga's portable ray query initialization & traversal validation.
/// Mirrors `naga::back::RayQueryPoint`.
pub struct RayQueryPoint {
    bits: u32 = 0,

    pub const EMPTY: RayQueryPoint = RayQueryPoint{ bits: 0 };
    pub const INITIALIZED: RayQueryPoint = RayQueryPoint{ bits: 1 << 0 };
    pub const PROCEED: RayQueryPoint = RayQueryPoint{ bits: 1 << 1 };
    pub const FINISHED_TRAVERSAL: RayQueryPoint = RayQueryPoint{ bits: 1 << 2 };

    pub fn contains(other: RayQueryPoint): bool {
        return (_.bits & other.bits) == other.bits;
    }

    pub fn unionWith(other: RayQueryPoint): RayQueryPoint {
        return RayQueryPoint{ bits: _.bits | other.bits };
    }
}

/// Tracks which HLSL ray-query helper functions must be emitted at module scope.
pub struct RayQueryHelperFlags {
    ray_desc_ctor: bool = false,
    committed_intersection: bool = false,
    candidate_intersection: bool = false,
    committed_vertex_positions: bool = false,
    candidate_vertex_positions: bool = false,

    pub static fn empty(): RayQueryHelperFlags {
        return RayQueryHelperFlags{};
    }

    pub fn anyUsed(): bool {
        return _.ray_desc_ctor || _.committed_intersection || _.candidate_intersection ||
            _.committed_vertex_positions || _.candidate_vertex_positions;
    }
}

/// Emits an IEEE-754 non-finite (`inf` or `NaN`) check in HLSL: `((asuint(expr) & 0x7f800000) == 0x7f800000)`.
/// Avoids relying on driver-inconsistent `isnan()` / `isinf()` implementations in FXC/DXC.
/// Mirrors `Writer::write_not_finite`.
pub fn writeHlslNotFinite(
    allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), expr: string,
): void! {
    try hlslRayMeshAppendFmt(allocator, out, "((asuint({s}) & 0x7f800000u) == 0x7f800000u)", .{expr});
}

/// Emits an IEEE-754 `NaN` check in HLSL:
/// `(((asuint(expr) & 0x7f800000u) == 0x7f800000u) && ((asuint(expr) & 0x7fffffu) != 0u))`.
/// Mirrors `Writer::write_nan`.
pub fn writeHlslIsNan(
    allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), expr: string,
): void! {
    try out.append(allocator, '(');
    try writeHlslNotFinite(allocator, out, expr);
    try hlslRayMeshAppendFmt(allocator, out, " && ((asuint({s}) & 0x7fffffu) != 0u))", .{expr});
}

/// Emits an HLSL bitwise flag containment test: `((expr & flags) == flags)`.
/// Mirrors `Writer::write_contains_flags`.
pub fn writeHlslContainsFlags(
    allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), expr: string, flags: u32,
): void! {
    try hlslRayMeshAppendFmt(allocator, out, "(({s} & {d}u) == {d}u)", .{ expr, flags, flags });
}

/// Emits a boolean expression that evaluates to `true` iff fewer than two of `conds` are true
/// (used to validate mutually-exclusive ray flags such as `CULL_BACK_FACING` vs `CULL_FRONT_FACING`).
/// Mirrors `less_than_two_true` in `back/hlsl/ray.rs`.
pub fn writeHlslLessThanTwoTrue(
    allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), conds: []const string,
): void! {
    if (conds.len < 2) {
        try out.appendSlice(allocator, "true");
        return;
    }
    try out.append(allocator, '(');
    let first = true;
    let i: usize = 0;
    while (i < conds.len) {
        let j: usize = i + 1;
        while (j < conds.len) {
            if (!first) {
                try out.appendSlice(allocator, " && ");
            }
            first = false;
            try hlslRayMeshAppendFmt(allocator, out, "!({s} && {s})", .{ conds[i], conds[j] });
            j += 1;
        }
        i += 1;
    }
    try out.append(allocator, ')');
}

/// Emits the HLSL type declaration for a `RayQuery` variable (`RayQuery<RAY_FLAG_NONE>`).
pub fn writeHlslRayQueryType(
    allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
): void! {
    try out.appendSlice(allocator, "RayQuery<RAY_FLAG_NONE>");
}

/// Emits the companion `uint` state-tracker variable name for a ray query variable `base_name`.
pub fn writeHlslRayQueryTrackerName(
    allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), base_name: string,
): void! {
    try hlslRayMeshAppendFmt(allocator, out, "{s}_tracker", .{base_name});
}

/// Emits the HLSL helper function `RayDescFromRayDesc_` that converts a Naga `RayDesc` struct
/// into the DXR built-in `RayDesc` struct.
/// Mirrors `Writer::write_ray_desc_from_ray_desc_constructor_function`.
pub fn writeRayDescFromRayDescHelper(
    allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
    module: *const Module, names: *const NameMap,
): void! {
    const ray_desc_ty = module.special_types.ray_desc ?? return error.MissingRayDescType;
    const ty_name = names.get(.Type(ray_desc_ty)) ?? "NagaRayDesc";
    try hlslRayMeshAppendFmt(allocator, out, "RayDesc RayDescFromRayDesc_({s} arg0) {{\n", .{ty_name});
    try out.appendSlice(allocator, "    RayDesc ret = (RayDesc)0;\n");
    try out.appendSlice(allocator, "    ret.Origin = arg0.origin;\n");
    try out.appendSlice(allocator, "    ret.TMin = arg0.tmin;\n");
    try out.appendSlice(allocator, "    ret.Direction = arg0.dir;\n");
    try out.appendSlice(allocator, "    ret.TMax = arg0.tmax;\n");
    try out.appendSlice(allocator, "    return ret;\n");
    try out.appendSlice(allocator, "}\n\n");
}

/// Emits the HLSL helper function `GetCommittedIntersection(RayQuery<RAY_FLAG_NONE> rq, uint rq_tracker)`
/// that populates a Naga `RayIntersection` struct from DXR committed intersection intrinsics.
/// Mirrors `Writer::write_committed_intersection_function`.
pub fn writeCommittedIntersectionHelper(
    allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
    module: *const Module, names: *const NameMap, track_init: bool,
): void! {
    const inter_ty = module.special_types.ray_intersection ?? return error.MissingRayIntersectionType;
    const ty_name = names.get(.Type(inter_ty)) ?? "NagaRayIntersection";

    try hlslRayMeshAppendFmt(
        allocator, out,
        "{s} GetCommittedIntersection(RayQuery<RAY_FLAG_NONE> rq, uint rq_tracker) {{\n",
        .{ty_name},
    );
    try hlslRayMeshAppendFmt(allocator, out, "    {s} ret = ({s})0;\n", .{ ty_name, ty_name });

    let extra = Level.ZERO.next();
    if (track_init) {
        try out.appendSlice(allocator, "    if (");
        try writeHlslContainsFlags(allocator, out, "rq_tracker", RayQueryPoint.FINISHED_TRAVERSAL.bits);
        try out.appendSlice(allocator, ") {\n");
        extra = extra.next();
    }

    try writeHlslRayMeshIndent(allocator, out, extra);
    try out.appendSlice(allocator, "ret.kind = rq.CommittedStatus();\n");
    try writeHlslRayMeshIndent(allocator, out, extra);
    try out.appendSlice(allocator, "if (rq.CommittedStatus() == COMMITTED_NOTHING) {} else {\n");
    const hit_lvl = extra.next();
    try writeHlslRayMeshIndent(allocator, out, hit_lvl);
    try out.appendSlice(allocator, "ret.t = rq.CommittedRayT();\n");
    try writeHlslRayMeshIndent(allocator, out, hit_lvl);
    try out.appendSlice(allocator, "ret.instance_custom_data = rq.CommittedInstanceID();\n");
    try writeHlslRayMeshIndent(allocator, out, hit_lvl);
    try out.appendSlice(allocator, "ret.instance_index = rq.CommittedInstanceIndex();\n");
    try writeHlslRayMeshIndent(allocator, out, hit_lvl);
    try out.appendSlice(allocator, "ret.sbt_record_offset = rq.CommittedInstanceContributionToHitGroupIndex();\n");
    try writeHlslRayMeshIndent(allocator, out, hit_lvl);
    try out.appendSlice(allocator, "ret.geometry_index = rq.CommittedGeometryIndex();\n");
    try writeHlslRayMeshIndent(allocator, out, hit_lvl);
    try out.appendSlice(allocator, "ret.primitive_index = rq.CommittedPrimitiveIndex();\n");
    try writeHlslRayMeshIndent(allocator, out, hit_lvl);
    try out.appendSlice(allocator, "if (rq.CommittedStatus() == COMMITTED_TRIANGLE_HIT) {\n");
    const tri_lvl = hit_lvl.next();
    try writeHlslRayMeshIndent(allocator, out, tri_lvl);
    try out.appendSlice(allocator, "ret.barycentrics = rq.CommittedTriangleBarycentrics();\n");
    try writeHlslRayMeshIndent(allocator, out, tri_lvl);
    try out.appendSlice(allocator, "ret.front_face = rq.CommittedTriangleFrontFace();\n");
    try writeHlslRayMeshIndent(allocator, out, hit_lvl);
    try out.appendSlice(allocator, "}\n");
    try writeHlslRayMeshIndent(allocator, out, hit_lvl);
    try out.appendSlice(allocator, "ret.object_to_world = rq.CommittedObjectToWorld3x4();\n");
    try writeHlslRayMeshIndent(allocator, out, hit_lvl);
    try out.appendSlice(allocator, "ret.world_to_object = rq.CommittedWorldToObject3x4();\n");
    try writeHlslRayMeshIndent(allocator, out, extra);
    try out.appendSlice(allocator, "}\n");

    if (track_init) {
        try out.appendSlice(allocator, "    }\n");
    }
    try out.appendSlice(allocator, "    return ret;\n");
    try out.appendSlice(allocator, "}\n\n");
}

/// Emits the HLSL helper function `GetCandidateIntersection(RayQuery<RAY_FLAG_NONE> rq, uint rq_tracker)`
/// that populates a Naga `RayIntersection` struct from DXR candidate intersection intrinsics.
/// Mirrors `Writer::write_candidate_intersection_function`.
pub fn writeCandidateIntersectionHelper(
    allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
    module: *const Module, names: *const NameMap, track_init: bool,
): void! {
    const inter_ty = module.special_types.ray_intersection ?? return error.MissingRayIntersectionType;
    const ty_name = names.get(.Type(inter_ty)) ?? "NagaRayIntersection";

    try hlslRayMeshAppendFmt(
        allocator, out,
        "{s} GetCandidateIntersection(RayQuery<RAY_FLAG_NONE> rq, uint rq_tracker) {{\n",
        .{ty_name},
    );
    try hlslRayMeshAppendFmt(allocator, out, "    {s} ret = ({s})0;\n", .{ ty_name, ty_name });

    let extra = Level.ZERO.next();
    if (track_init) {
        try out.appendSlice(allocator, "    if (");
        try writeHlslContainsFlags(allocator, out, "rq_tracker", RayQueryPoint.PROCEED.bits);
        try out.appendSlice(allocator, " && !");
        try writeHlslContainsFlags(allocator, out, "rq_tracker", RayQueryPoint.FINISHED_TRAVERSAL.bits);
        try out.appendSlice(allocator, ") {\n");
        extra = extra.next();
    }

    try writeHlslRayMeshIndent(allocator, out, extra);
    try out.appendSlice(allocator, "uint candidate_type = rq.CandidateType();\n");
    try writeHlslRayMeshIndent(allocator, out, extra);
    try out.appendSlice(allocator, "if (candidate_type == CANDIDATE_NON_OPAQUE_TRIANGLE) {\n");
    const tri_lvl = extra.next();
    try writeHlslRayMeshIndent(allocator, out, tri_lvl);
    try out.appendSlice(allocator, "ret.kind = 1u;\n");
    try writeHlslRayMeshIndent(allocator, out, tri_lvl);
    try out.appendSlice(allocator, "ret.t = rq.CandidateTriangleRayT();\n");
    try writeHlslRayMeshIndent(allocator, out, tri_lvl);
    try out.appendSlice(allocator, "ret.barycentrics = rq.CandidateTriangleBarycentrics();\n");
    try writeHlslRayMeshIndent(allocator, out, tri_lvl);
    try out.appendSlice(allocator, "ret.front_face = rq.CandidateTriangleFrontFace();\n");
    try writeHlslRayMeshIndent(allocator, out, extra);
    try out.appendSlice(allocator, "} else {\n");
    try writeHlslRayMeshIndent(allocator, out, tri_lvl);
    try out.appendSlice(allocator, "ret.kind = 3u;\n");
    try writeHlslRayMeshIndent(allocator, out, extra);
    try out.appendSlice(allocator, "}\n");
    try writeHlslRayMeshIndent(allocator, out, extra);
    try out.appendSlice(allocator, "ret.instance_custom_data = rq.CandidateInstanceID();\n");
    try writeHlslRayMeshIndent(allocator, out, extra);
    try out.appendSlice(allocator, "ret.instance_index = rq.CandidateInstanceIndex();\n");
    try writeHlslRayMeshIndent(allocator, out, extra);
    try out.appendSlice(allocator, "ret.sbt_record_offset = rq.CandidateInstanceContributionToHitGroupIndex();\n");
    try writeHlslRayMeshIndent(allocator, out, extra);
    try out.appendSlice(allocator, "ret.geometry_index = rq.CandidateGeometryIndex();\n");
    try writeHlslRayMeshIndent(allocator, out, extra);
    try out.appendSlice(allocator, "ret.primitive_index = rq.CandidatePrimitiveIndex();\n");
    try writeHlslRayMeshIndent(allocator, out, extra);
    try out.appendSlice(allocator, "ret.object_to_world = rq.CandidateObjectToWorld3x4();\n");
    try writeHlslRayMeshIndent(allocator, out, extra);
    try out.appendSlice(allocator, "ret.world_to_object = rq.CandidateWorldToObject3x4();\n");

    if (track_init) {
        try out.appendSlice(allocator, "    }\n");
    }
    try out.appendSlice(allocator, "    return ret;\n");
    try out.appendSlice(allocator, "}\n\n");
}

/// Emits HLSL helper `naga_ray_query_get_vertex_positions` for SM 6.9 / DXR vertex return.
pub fn writeRayQueryVertexPositionsHelper(
    allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
    committed: bool, track_init: bool,
): void! {
    const fn_name: string = if (committed) "GetCommittedVertexPositions" else "GetCandidateVertexPositions";
    const rq_method: string = if (committed) "CommittedTriangleVertexPositions" else "CandidateTriangleVertexPositions";
    const status_check: string = if (committed)
        "rq.CommittedStatus() == COMMITTED_TRIANGLE_HIT"
    else
        "rq.CandidateType() == CANDIDATE_NON_OPAQUE_TRIANGLE";

    try out.appendSlice(allocator, "typedef float3 ret_ray_vertex_positions[3];\n");
    try hlslRayMeshAppendFmt(
        allocator, out,
        "ret_ray_vertex_positions {s}(RayQuery<RAY_FLAG_NONE> rq, uint rq_tracker) {{\n",
        .{fn_name},
    );
    try out.appendSlice(allocator, "    float3 ret[3] = { float3(0.0, 0.0, 0.0), float3(0.0, 0.0, 0.0), float3(0.0, 0.0, 0.0) };\n");
    let extra = Level.ZERO.next();
    if (track_init) {
        try out.appendSlice(allocator, "    if (");
        if (committed) {
            try writeHlslContainsFlags(allocator, out, "rq_tracker", RayQueryPoint.FINISHED_TRAVERSAL.bits);
        } else {
            try writeHlslContainsFlags(allocator, out, "rq_tracker", RayQueryPoint.PROCEED.bits);
            try out.appendSlice(allocator, " && !");
            try writeHlslContainsFlags(allocator, out, "rq_tracker", RayQueryPoint.FINISHED_TRAVERSAL.bits);
        }
        try out.appendSlice(allocator, ") {\n");
        extra = extra.next();
    }
    try writeHlslRayMeshIndent(allocator, out, extra);
    try hlslRayMeshAppendFmt(allocator, out, "if ({s}) {{\n", .{status_check});
    try writeHlslRayMeshIndent(allocator, out, extra.next());
    try hlslRayMeshAppendFmt(allocator, out, "ret = rq.{s}();\n", .{rq_method});
    try writeHlslRayMeshIndent(allocator, out, extra);
    try out.appendSlice(allocator, "}\n");
    if (track_init) {
        try out.appendSlice(allocator, "    }\n");
    }
    try out.appendSlice(allocator, "    return ret;\n");
    try out.appendSlice(allocator, "}\n\n");
}

/// Emits all requested DXR 1.1 ray query helper functions into `out`.
pub fn writeAllRayQueryHelpers(
    allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
    module: *const Module, names: *const NameMap,
    flags: *const RayQueryHelperFlags, track_init: bool,
): void! {
    if (!flags.anyUsed()) {
        return;
    }
    if (flags.ray_desc_ctor) {
        try writeRayDescFromRayDescHelper(allocator, out, module, names);
    }
    if (flags.committed_intersection) {
        try writeCommittedIntersectionHelper(allocator, out, module, names, track_init);
    }
    if (flags.candidate_intersection) {
        try writeCandidateIntersectionHelper(allocator, out, module, names, track_init);
    }
    if (flags.committed_vertex_positions) {
        try writeRayQueryVertexPositionsHelper(allocator, out, true, track_init);
    }
    if (flags.candidate_vertex_positions) {
        try writeRayQueryVertexPositionsHelper(allocator, out, false, track_init);
    }
}

/// Emits a validated `RayQuery::TraceRayInline` initialization sequence with optional
/// portable DXR parameter validation (flags mutual exclusion, finite origin/dir, valid tmin/tmax).
/// Mirrors the `.Initialize` arm of `Writer::write_ray_query_function` in `back/hlsl/ray.rs`.
pub fn writeRayQueryInitializeChecked(
    allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
    query_str: string, tracker_str: string, accel_str: string, desc_str: string,
    desc_ty_name: string, track_init: bool, level: Level,
): void! {
    const inner_lvl = level.next();
    try writeHlslRayMeshIndent(allocator, out, level);
    try out.appendSlice(allocator, "{\n");
    try writeHlslRayMeshIndent(allocator, out, inner_lvl);
    try hlslRayMeshAppendFmt(allocator, out, "{s} _naga_desc = {s};\n", .{ desc_ty_name, desc_str });

    if (track_init) {
        // Validate ray descriptor per WebGPU / DXR portability rules
        try writeHlslRayMeshIndent(allocator, out, inner_lvl);
        try out.appendSlice(allocator, "bool _naga_valid_t = (_naga_desc.tmin >= 0.0) && (_naga_desc.tmin <= _naga_desc.tmax) && !");
        try writeHlslNotFinite(allocator, out, "_naga_desc.tmax");
        try out.appendSlice(allocator, ";\n");

        try writeHlslRayMeshIndent(allocator, out, inner_lvl);
        try out.appendSlice(allocator, "bool _naga_valid_origin = !");
        try writeHlslNotFinite(allocator, out, "_naga_desc.origin.x");
        try out.appendSlice(allocator, " && !");
        try writeHlslNotFinite(allocator, out, "_naga_desc.origin.y");
        try out.appendSlice(allocator, " && !");
        try writeHlslNotFinite(allocator, out, "_naga_desc.origin.z");
        try out.appendSlice(allocator, ";\n");

        try writeHlslRayMeshIndent(allocator, out, inner_lvl);
        try out.appendSlice(allocator, "bool _naga_valid_dir = !");
        try writeHlslNotFinite(allocator, out, "_naga_desc.dir.x");
        try out.appendSlice(allocator, " && !");
        try writeHlslNotFinite(allocator, out, "_naga_desc.dir.y");
        try out.appendSlice(allocator, " && !");
        try writeHlslNotFinite(allocator, out, "_naga_desc.dir.z");
        try out.appendSlice(allocator, ";\n");

        // Mutually exclusive ray flag groups
        try writeHlslRayMeshIndent(allocator, out, inner_lvl);
        try out.appendSlice(allocator, "bool _naga_flag_opaque = ");
        try writeHlslContainsFlags(allocator, out, "_naga_desc.flags", RayFlag.FORCE_OPAQUE.bits);
        try out.appendSlice(allocator, ";\n");
        try writeHlslRayMeshIndent(allocator, out, inner_lvl);
        try out.appendSlice(allocator, "bool _naga_flag_no_opaque = ");
        try writeHlslContainsFlags(allocator, out, "_naga_desc.flags", RayFlag.FORCE_NO_OPAQUE.bits);
        try out.appendSlice(allocator, ";\n");
        try writeHlslRayMeshIndent(allocator, out, inner_lvl);
        try out.appendSlice(allocator, "bool _naga_flag_cull_back = ");
        try writeHlslContainsFlags(allocator, out, "_naga_desc.flags", RayFlag.CULL_BACK_FACING.bits);
        try out.appendSlice(allocator, ";\n");
        try writeHlslRayMeshIndent(allocator, out, inner_lvl);
        try out.appendSlice(allocator, "bool _naga_flag_cull_front = ");
        try writeHlslContainsFlags(allocator, out, "_naga_desc.flags", RayFlag.CULL_FRONT_FACING.bits);
        try out.appendSlice(allocator, ";\n");
        try writeHlslRayMeshIndent(allocator, out, inner_lvl);
        try out.appendSlice(allocator, "bool _naga_flag_cull_opaque = ");
        try writeHlslContainsFlags(allocator, out, "_naga_desc.flags", RayFlag.CULL_OPAQUE.bits);
        try out.appendSlice(allocator, ";\n");
        try writeHlslRayMeshIndent(allocator, out, inner_lvl);
        try out.appendSlice(allocator, "bool _naga_flag_cull_no_opaque = ");
        try writeHlslContainsFlags(allocator, out, "_naga_desc.flags", RayFlag.CULL_NO_OPAQUE.bits);
        try out.appendSlice(allocator, ";\n");
        try writeHlslRayMeshIndent(allocator, out, inner_lvl);
        try out.appendSlice(allocator, "bool _naga_flag_skip_tri = ");
        try writeHlslContainsFlags(allocator, out, "_naga_desc.flags", RayFlag.SKIP_TRIANGLES.bits);
        try out.appendSlice(allocator, ";\n");
        try writeHlslRayMeshIndent(allocator, out, inner_lvl);
        try out.appendSlice(allocator, "bool _naga_flag_skip_aabb = ");
        try writeHlslContainsFlags(allocator, out, "_naga_desc.flags", RayFlag.SKIP_AABBS.bits);
        try out.appendSlice(allocator, ";\n");

        const opaque_group: []const string = [
            "_naga_flag_opaque",
            "_naga_flag_no_opaque",
            "_naga_flag_cull_opaque",
            "_naga_flag_cull_no_opaque",
        ];
        const cull_group: []const string = [
            "_naga_flag_cull_back",
            "_naga_flag_cull_front",
            "_naga_flag_skip_tri",
        ];
        const skip_group: []const string = [
            "_naga_flag_skip_tri",
            "_naga_flag_skip_aabb",
        ];

        try writeHlslRayMeshIndent(allocator, out, inner_lvl);
        try out.appendSlice(allocator, "bool _naga_valid_flags = ");
        try writeHlslLessThanTwoTrue(allocator, out, opaque_group);
        try out.appendSlice(allocator, " && ");
        try writeHlslLessThanTwoTrue(allocator, out, cull_group);
        try out.appendSlice(allocator, " && ");
        try writeHlslLessThanTwoTrue(allocator, out, skip_group);
        try out.appendSlice(allocator, ";\n");

        try writeHlslRayMeshIndent(allocator, out, inner_lvl);
        try out.appendSlice(allocator, "if (_naga_valid_t && _naga_valid_origin && _naga_valid_dir && _naga_valid_flags) {\n");
        const ok_lvl = inner_lvl.next();
        try writeHlslRayMeshIndent(allocator, out, ok_lvl);
        try hlslRayMeshAppendFmt(
            allocator, out,
            "{s}.TraceRayInline({s}, _naga_desc.flags, _naga_desc.cull_mask, RayDescFromRayDesc_(_naga_desc));\n",
            .{ query_str, accel_str },
        );
        try writeHlslRayMeshIndent(allocator, out, ok_lvl);
        try hlslRayMeshAppendFmt(allocator, out, "{s} = {d}u;\n", .{ tracker_str, RayQueryPoint.INITIALIZED.bits });
        try writeHlslRayMeshIndent(allocator, out, inner_lvl);
        try out.appendSlice(allocator, "} else {\n");
        try writeHlslRayMeshIndent(allocator, out, ok_lvl);
        try hlslRayMeshAppendFmt(allocator, out, "{s} = 0u;\n", .{tracker_str});
        try writeHlslRayMeshIndent(allocator, out, inner_lvl);
        try out.appendSlice(allocator, "}\n");
    } else {
        try writeHlslRayMeshIndent(allocator, out, inner_lvl);
        try hlslRayMeshAppendFmt(
            allocator, out,
            "{s}.TraceRayInline({s}, _naga_desc.flags, _naga_desc.cull_mask, RayDescFromRayDesc_(_naga_desc));\n",
            .{ query_str, accel_str },
        );
    }

    try writeHlslRayMeshIndent(allocator, out, level);
    try out.appendSlice(allocator, "}\n");
}

/// Emits a validated `RayQuery::Proceed()` statement that stores the boolean result in `result_name`.
pub fn writeRayQueryProceedChecked(
    allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
    query_str: string, tracker_str: string, result_name: string,
    track_init: bool, level: Level,
): void! {
    try writeHlslRayMeshIndent(allocator, out, level);
    try hlslRayMeshAppendFmt(allocator, out, "bool {s} = false;\n", .{result_name});
    if (track_init) {
        try writeHlslRayMeshIndent(allocator, out, level);
        try out.appendSlice(allocator, "if (");
        try writeHlslContainsFlags(allocator, out, tracker_str, RayQueryPoint.INITIALIZED.bits);
        try out.appendSlice(allocator, ") {\n");
        const inner = level.next();
        try writeHlslRayMeshIndent(allocator, out, inner);
        try hlslRayMeshAppendFmt(allocator, out, "{s} = {s}.Proceed();\n", .{ result_name, query_str });
        try writeHlslRayMeshIndent(allocator, out, inner);
        try hlslRayMeshAppendFmt(
            allocator, out,
            "{s} = {s} | ({s} ? {d}u : {d}u);\n",
            .{ tracker_str, tracker_str, result_name, RayQueryPoint.PROCEED.bits, RayQueryPoint.FINISHED_TRAVERSAL.bits },
        );
        try writeHlslRayMeshIndent(allocator, out, level);
        try out.appendSlice(allocator, "}\n");
    } else {
        try writeHlslRayMeshIndent(allocator, out, level);
        try hlslRayMeshAppendFmt(allocator, out, "{s} = {s}.Proceed();\n", .{ result_name, query_str });
    }
}

/// Emits a validated `RayQuery::CommitProceduralPrimitiveHit(t)` statement.
pub fn writeRayQueryGenerateIntersectionChecked(
    allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
    query_str: string, tracker_str: string, hit_t_str: string,
    track_init: bool, level: Level,
): void! {
    if (track_init) {
        try writeHlslRayMeshIndent(allocator, out, level);
        try out.appendSlice(allocator, "if (");
        try writeHlslContainsFlags(allocator, out, tracker_str, RayQueryPoint.PROCEED.bits);
        try out.appendSlice(allocator, " && !");
        try writeHlslContainsFlags(allocator, out, tracker_str, RayQueryPoint.FINISHED_TRAVERSAL.bits);
        try hlslRayMeshAppendFmt(
            allocator, out,
            " && ({s}.CandidateType() == CANDIDATE_PROCEDURAL_PRIMITIVE)) {{\n",
            .{query_str},
        );
        const inner = level.next();
        try writeHlslRayMeshIndent(allocator, out, inner);
        try hlslRayMeshAppendFmt(allocator, out, "float _naga_hit_t = {s};\n", .{hit_t_str});
        try writeHlslRayMeshIndent(allocator, out, inner);
        try hlslRayMeshAppendFmt(
            allocator, out,
            "if ((_naga_hit_t >= {s}.RayTMin()) && (_naga_hit_t <= {s}.CommittedRayT())) {{\n",
            .{ query_str, query_str },
        );
        try writeHlslRayMeshIndent(allocator, out, inner.next());
        try hlslRayMeshAppendFmt(allocator, out, "{s}.CommitProceduralPrimitiveHit(_naga_hit_t);\n", .{query_str});
        try writeHlslRayMeshIndent(allocator, out, inner);
        try out.appendSlice(allocator, "}\n");
        try writeHlslRayMeshIndent(allocator, out, level);
        try out.appendSlice(allocator, "}\n");
    } else {
        try writeHlslRayMeshIndent(allocator, out, level);
        try hlslRayMeshAppendFmt(allocator, out, "{s}.CommitProceduralPrimitiveHit({s});\n", .{ query_str, hit_t_str });
    }
}

/// Emits a validated `RayQuery::CommitNonOpaqueTriangleHit()` statement.
pub fn writeRayQueryConfirmIntersectionChecked(
    allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
    query_str: string, tracker_str: string, track_init: bool, level: Level,
): void! {
    if (track_init) {
        try writeHlslRayMeshIndent(allocator, out, level);
        try out.appendSlice(allocator, "if (");
        try writeHlslContainsFlags(allocator, out, tracker_str, RayQueryPoint.PROCEED.bits);
        try out.appendSlice(allocator, " && !");
        try writeHlslContainsFlags(allocator, out, tracker_str, RayQueryPoint.FINISHED_TRAVERSAL.bits);
        try hlslRayMeshAppendFmt(
            allocator, out,
            " && ({s}.CandidateType() == CANDIDATE_NON_OPAQUE_TRIANGLE)) {{\n",
            .{query_str},
        );
        try writeHlslRayMeshIndent(allocator, out, level.next());
        try hlslRayMeshAppendFmt(allocator, out, "{s}.CommitNonOpaqueTriangleHit();\n", .{query_str});
        try writeHlslRayMeshIndent(allocator, out, level);
        try out.appendSlice(allocator, "}\n");
    } else {
        try writeHlslRayMeshIndent(allocator, out, level);
        try hlslRayMeshAppendFmt(allocator, out, "{s}.CommitNonOpaqueTriangleHit();\n", .{query_str});
    }
}

/// Emits a validated `RayQuery::Abort()` statement.
pub fn writeRayQueryTerminateChecked(
    allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
    query_str: string, tracker_str: string, track_init: bool, level: Level,
): void! {
    if (track_init) {
        try writeHlslRayMeshIndent(allocator, out, level);
        try out.appendSlice(allocator, "if (");
        try writeHlslContainsFlags(allocator, out, tracker_str, RayQueryPoint.INITIALIZED.bits);
        try out.appendSlice(allocator, ") {\n");
        try writeHlslRayMeshIndent(allocator, out, level.next());
        try hlslRayMeshAppendFmt(allocator, out, "{s}.Abort();\n", .{query_str});
        try writeHlslRayMeshIndent(allocator, out, level.next());
        try hlslRayMeshAppendFmt(allocator, out, "{s} |= {d}u;\n", .{ tracker_str, RayQueryPoint.FINISHED_TRAVERSAL.bits });
        try writeHlslRayMeshIndent(allocator, out, level);
        try out.appendSlice(allocator, "}\n");
    } else {
        try writeHlslRayMeshIndent(allocator, out, level);
        try hlslRayMeshAppendFmt(allocator, out, "{s}.Abort();\n", .{query_str});
    }
}

/// Emits a `GetCommittedIntersection` or `GetCandidateIntersection` call expression.
pub fn writeRayQueryGetIntersectionExpr(
    allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
    query_str: string, tracker_str: string, committed: bool,
): void! {
    const fn_name: string = if (committed) "GetCommittedIntersection" else "GetCandidateIntersection";
    try hlslRayMeshAppendFmt(allocator, out, "{s}({s}, {s})", .{ fn_name, query_str, tracker_str });
}

/// Emits a `GetCommittedVertexPositions` or `GetCandidateVertexPositions` call expression.
pub fn writeRayQueryVertexPositionsExpr(
    allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
    query_str: string, tracker_str: string, committed: bool,
): void! {
    const fn_name: string = if (committed) "GetCommittedVertexPositions" else "GetCandidateVertexPositions";
    try hlslRayMeshAppendFmt(allocator, out, "{s}({s}, {s})", .{ fn_name, query_str, tracker_str });
}

/// Emits an HLSL ray-tracing pipeline control statement (`TraceRay`, `IgnoreHit`, `AcceptHitAndEndSearch`).
pub fn writeRayPipelineStatement(
    allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
    fun: RayPipelineFunction, level: Level,
): void! {
    try writeHlslRayMeshIndent(allocator, out, level);
    switch (fun) {
        .TraceRay => try out.appendSlice(allocator, "// TraceRay dispatched via pipeline payload\n"),
        .IgnoreHit => try out.appendSlice(allocator, "IgnoreHit();\n"),
        .AcceptHitAndEndSearch => try out.appendSlice(allocator, "AcceptHitAndEndSearch();\n"),
        else => try out.appendSlice(allocator, "// RayPipelineFunction\n"),
    }
}

// ============================================================================
// Part 2: SM 6.5 Mesh & Task (Amplification) Shaders (from `back/hlsl/mesh_shader.rs`)
// ============================================================================

/// Arguments forwarded from an outer HLSL mesh/task shader entry-point wrapper
/// to the nested Naga-generated inner function.
/// Mirrors `NestedEntryPointArgs` in `back/hlsl/mesh_shader.rs`.
pub struct NestedEntryPointArgs {
    user_args: std.ArrayListUnmanaged([]u8) = std.ArrayListUnmanaged([]u8).empty,
    task_payload: ([]u8)? = null,
    local_invocation_index: []u8 = "",

    pub static fn init(): NestedEntryPointArgs {
        return NestedEntryPointArgs{
            user_args: std.ArrayListUnmanaged([]u8).empty,
            task_payload: null,
            local_invocation_index: "",
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (a of _.user_args.items) {
            unsafe { allocator.free(a); }
        }
        _.user_args.deinit(allocator);
        if (tp := _.task_payload) {
            unsafe { allocator.free(tp); }
        }
        if (_.local_invocation_index.len > 0) {
            unsafe { allocator.free(_.local_invocation_index); }
        }
    }

    /// Writes the comma-separated argument list for calling the nested entry point function.
    /// Mirrors `NestedEntryPointArgs::write_call_args`.
    pub fn writeCallArgs(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): void! {
        let count: usize = 0;
        for (arg of _.user_args.items) {
            if (count != 0) try out.appendSlice(allocator, ", ");
            try out.appendSlice(allocator, arg);
            count += 1;
        }
        if (tp := _.task_payload) {
            if (count != 0) try out.appendSlice(allocator, ", ");
            try out.appendSlice(allocator, tp);
            count += 1;
        }
        if (_.local_invocation_index.len > 0) {
            if (count != 0) try out.appendSlice(allocator, ", ");
            try out.appendSlice(allocator, _.local_invocation_index);
        }
    }
}

/// Metadata describing a single HLSL mesh output parameter (`out vertices`, `out primitives`, or `out indices`).
pub struct MeshOutputParamInfo {
    ty_name: []u8,
    arg_name: []u8,
    source_member_name: []u8,
    member_count: u32 = 0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.ty_name); }
        unsafe { allocator.free(_.arg_name); }
        unsafe { allocator.free(_.source_member_name); }
    }
}

/// Complete HLSL interface descriptor for a Mesh Shader entry point.
pub struct MeshShaderInterface {
    vertices: MeshOutputParamInfo,
    primitives: MeshOutputParamInfo,
    indices: MeshOutputParamInfo,
    vertex_count_field: []u8,
    primitive_count_field: []u8,
    vertex_struct_ty: Handle(Type)?,
    primitive_struct_ty: Handle(Type)?,
    topology: MeshOutputTopology,
    max_vertices: u32,
    max_primitives: u32,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.vertices.deinit(allocator);
        _.primitives.deinit(allocator);
        _.indices.deinit(allocator);
        unsafe { allocator.free(_.vertex_count_field); }
        unsafe { allocator.free(_.primitive_count_field); }
    }
}

/// Returns the HLSL `out indices` element type for a `MeshOutputTopology` (`uint`, `uint2`, `uint3`).
pub fn meshIndicesElementType(topo: MeshOutputTopology): string {
    return switch (topo) {
        .Points => "uint",
        .Lines => "uint2",
        .Triangles => "uint3",
    };
}

/// Returns the number of vertex indices per primitive for a `MeshOutputTopology` (1, 2, or 3).
pub fn meshIndicesPerPrimitive(topo: MeshOutputTopology): u32 {
    return switch (topo) {
        .Points => 1,
        .Lines => 2,
        .Triangles => 3,
    };
}

/// Computes the total number of threads in an entry point's workgroup (`x * y * z`).
pub fn entryPointWorkgroupSizeTotal(ep: *const EntryPoint): u32 {
    return ep.workgroup_size[0] * ep.workgroup_size[1] * ep.workgroup_size[2];
}

/// Builds a `MeshShaderInterface` from `ep.mesh_info` and the module's mesh output struct type.
pub fn buildMeshShaderInterface(
    allocator: std.mem.Allocator,
    module: *const Module,
    names: *const NameMap,
    ep: *const EntryPoint,
    ep_name: string,
): MeshShaderInterface! {
    const mesh_info = ep.mesh_info ?? return error.MissingMeshInfo;
    const out_gv = module.global_variables.get(mesh_info.output_variable);
    const out_ty_inner = module.types.get(out_gv.ty).inner;

    let vertex_count_field = try unsafe { allocator.dupe(u8, "vertex_count") };
    let primitive_count_field = try unsafe { allocator.dupe(u8, "primitive_count") };
    let vertices_field = try unsafe { allocator.dupe(u8, "vertices") };
    let primitives_field = try unsafe { allocator.dupe(u8, "primitives") };
    let vert_ty: Handle(Type)? = null;
    let prim_ty: Handle(Type)? = null;

    switch (out_ty_inner) {
        .Struct { members } => {
            let m_idx: u32 = 0;
            while (m_idx < members.len) {
                const m = members[m_idx];
                const m_name = names.get(.StructMember { ty: out_gv.ty, member: m_idx }) ?? "_m";
                if (binding := m.binding) {
                    switch (binding) {
                        .BuiltIn => |bi| switch (bi) {
                            .VertexCount => {
                                unsafe { allocator.free(vertex_count_field); }
                                vertex_count_field = try unsafe { allocator.dupe(u8, m_name) };
                            },
                            .PrimitiveCount => {
                                unsafe { allocator.free(primitive_count_field); }
                                primitive_count_field = try unsafe { allocator.dupe(u8, m_name) };
                            },
                            .Vertices => {
                                unsafe { allocator.free(vertices_field); }
                                vertices_field = try unsafe { allocator.dupe(u8, m_name) };
                                switch (module.types.get(m.ty).inner) {
                                    .Array { base } => { vert_ty = base; },
                                    else => {},
                                }
                            },
                            .Primitives => {
                                unsafe { allocator.free(primitives_field); }
                                primitives_field = try unsafe { allocator.dupe(u8, m_name) };
                                switch (module.types.get(m.ty).inner) {
                                    .Array { base } => { prim_ty = base; },
                                    else => {},
                                }
                            },
                            else => {},
                        },
                        else => {},
                    }
                }
                m_idx += 1;
            }
        },
        else => {},
    }

    const vert_ty_name = try std.fmt.allocPrint(allocator, "MeshVertexOutput_{s}", .{ep_name});
    const prim_ty_name = try std.fmt.allocPrint(allocator, "MeshPrimitiveOutput_{s}", .{ep_name});
    const idx_ty_name = try unsafe { allocator.dupe(u8, meshIndicesElementType(mesh_info.topology)) };

    const vert_arg_name = try unsafe { allocator.dupe(u8, "_naga_vertices") };
    const prim_arg_name = try unsafe { allocator.dupe(u8, "_naga_primitives") };
    const idx_arg_name = try unsafe { allocator.dupe(u8, "_naga_indices") };
    const idx_src_name = try unsafe { allocator.dupe(u8, "indices") };

    return MeshShaderInterface{
        vertices: MeshOutputParamInfo{
            ty_name: vert_ty_name,
            arg_name: vert_arg_name,
            source_member_name: vertices_field,
            member_count: 0,
        },
        primitives: MeshOutputParamInfo{
            ty_name: prim_ty_name,
            arg_name: prim_arg_name,
            source_member_name: primitives_field,
            member_count: 0,
        },
        indices: MeshOutputParamInfo{
            ty_name: idx_ty_name,
            arg_name: idx_arg_name,
            source_member_name: idx_src_name,
            member_count: meshIndicesPerPrimitive(mesh_info.topology),
        },
        vertex_count_field: vertex_count_field,
        primitive_count_field: primitive_count_field,
        vertex_struct_ty: vert_ty,
        primitive_struct_ty: prim_ty,
        topology: mesh_info.topology,
        max_vertices: mesh_info.max_vertices,
        max_primitives: mesh_info.max_primitives,
    };
}

/// Emits the HLSL vertex and primitive output `struct` declarations for a Mesh Shader entry point.
pub fn writeMeshShaderOutputStructs(
    allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
    module: *const Module, names: *const NameMap,
    iface: *const MeshShaderInterface, shader_model: ShaderModel,
): void! {
    // 1. Vertex output struct
    try hlslRayMeshAppendFmt(allocator, out, "struct {s} {{\n", .{iface.vertices.ty_name});
    if (vty := iface.vertex_struct_ty) {
        try writeMeshStructMembers(allocator, out, module, names, vty, false, shader_model);
    } else {
        try out.appendSlice(allocator, "    float4 position : SV_Position;\n");
    }
    try out.appendSlice(allocator, "};\n\n");

    // 2. Primitive output struct
    try hlslRayMeshAppendFmt(allocator, out, "struct {s} {{\n", .{iface.primitives.ty_name});
    if (pty := iface.primitive_struct_ty) {
        try writeMeshStructMembers(allocator, out, module, names, pty, true, shader_model);
    } else {
        try out.appendSlice(allocator, "    uint _dummy : LOC0;\n");
    }
    try out.appendSlice(allocator, "};\n\n");
}

/// Writes semantic-annotated members of a mesh vertex or primitive output struct.
fn writeMeshStructMembers(
    allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
    module: *const Module, names: *const NameMap,
    struct_ty: Handle(Type), is_primitive: bool, shader_model: ShaderModel,
): void! {
    * = shader_model;
    switch (module.types.get(struct_ty).inner) {
        .Struct { members } => {
            let m_idx: u32 = 0;
            while (m_idx < members.len) {
                const m = members[m_idx];
                // Skip built-in index arrays inside primitive struct (those go to `out indices`)
                let skip = false;
                if (is_primitive) {
                    if (b := m.binding) {
                        switch (b) {
                            .BuiltIn => |bi| switch (bi) {
                                .PointIndex | .LineIndices | .TriangleIndices => { skip = true; },
                                else => {},
                            },
                            else => {},
                        }
                    }
                }
                if (!skip) {
                    try out.appendSlice(allocator, INDENT);
                    if (b := m.binding) {
                        try writeHlslBindingModifiers(allocator, out, b, module.types.get(m.ty).inner, true);
                    }
                    try writeHlslTypePrefix(allocator, out, module, names, m.ty);
                    try out.append(allocator, ' ');
                    const m_name = names.get(.StructMember { ty: struct_ty, member: m_idx }) ?? "_m";
                    try out.appendSlice(allocator, m_name);
                    try writeHlslTypeArraySuffix(allocator, out, module, m.ty);
                    if (b := m.binding) {
                        try out.appendSlice(allocator, " : ");
                        try writeHlslSemantic(allocator, out, b, .Mesh, true);
                    }
                    try out.appendSlice(allocator, ";\n");
                }
                m_idx += 1;
            }
        },
        else => {},
    }
}

/// Emits the outer HLSL Mesh Shader entry-point wrapper function:
/// - `[outputtopology("...")]` and `[numthreads(x, y, z)]`
/// - `out indices`, `out vertices`, `out primitives`, optional `in payload`
/// - calls the nested inner entry point function
/// - synchronizes with `GroupMemoryBarrierWithGroupSync()`
/// - calls `SetMeshOutputCounts(min(v_count, max_v), min(p_count, max_p))`
/// - copies vertices, primitives, and indices in parallel across the workgroup.
/// Mirrors `Writer::write_mesh_shader_wrapper`.
pub fn writeMeshShaderWrapper(
    allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
    module: *const Module, names: *const NameMap,
    ep: *const EntryPoint, ep_name: string, nested_name: string,
    iface: *const MeshShaderInterface, args: *const NestedEntryPointArgs,
    has_prior_params: bool, zero_init_wg: bool,
): void! {
    const mesh_info = ep.mesh_info ?? return error.MissingMeshInfo;
    const topo_str = try meshTopologyToHlslStr(mesh_info.topology);

    // Attributes
    try hlslRayMeshAppendFmt(allocator, out, "[outputtopology(\"{s}\")]\n", .{topo_str});
    try hlslRayMeshAppendFmt(
        allocator, out,
        "[numthreads({d}, {d}, {d})]\n",
        .{ ep.workgroup_size[0], ep.workgroup_size[1], ep.workgroup_size[2] },
    );

    // Outer signature
    try hlslRayMeshAppendFmt(allocator, out, "void {s}(", .{ep_name});
    if (has_prior_params) {
        try out.appendSlice(allocator, ", ");
    }

    // `out indices`, `out vertices`, `out primitives`
    try hlslRayMeshAppendFmt(
        allocator, out,
        "out indices {s} {s}[{d}], out vertices {s} {s}[{d}], out primitives {s} {s}[{d}]",
        .{
            iface.indices.ty_name, iface.indices.arg_name, iface.max_primitives,
            iface.vertices.ty_name, iface.vertices.arg_name, iface.max_vertices,
            iface.primitives.ty_name, iface.primitives.arg_name, iface.max_primitives,
        },
    );

    // Optional `in payload` parameter from Task Shader
    if (tp_gh := ep.task_payload) {
        const tp_gv = module.global_variables.get(tp_gh);
        const tp_name = names.get(.GlobalVariable(tp_gh)) ?? "_payload";
        try out.appendSlice(allocator, ", in payload ");
        try writeHlslTypePrefix(allocator, out, module, names, tp_gv.ty);
        try hlslRayMeshAppendFmt(allocator, out, " {s}", .{tp_name});
        try writeHlslTypeArraySuffix(allocator, out, module, tp_gv.ty);
    }

    // Ensure local invocation index is available for parallel copy loops
    if (args.local_invocation_index.len > 0) {
        try hlslRayMeshAppendFmt(allocator, out, ", uint {s} : SV_GroupIndex", .{args.local_invocation_index});
    } else {
        try out.appendSlice(allocator, ", uint _naga_local_idx : SV_GroupIndex");
    }

    try out.appendSlice(allocator, ") {\n");

    const local_idx_name: string = if (args.local_invocation_index.len > 0) args.local_invocation_index else "_naga_local_idx";
    const out_var_name = names.get(.GlobalVariable(mesh_info.output_variable)) ?? "_mesh_out";
    const wg_total = entryPointWorkgroupSizeTotal(ep);

    // Zero-initialize mesh output workgroup struct if requested
    if (zero_init_wg) {
        const out_gv = module.global_variables.get(mesh_info.output_variable);
        try hlslRayMeshAppendFmt(allocator, out, "    if ({s} == 0u) {{\n", .{local_idx_name});
        try hlslRayMeshAppendFmt(allocator, out, "        {s} = (", .{out_var_name});
        try writeHlslTypePrefix(allocator, out, module, names, out_gv.ty);
        try out.appendSlice(allocator, ")0;\n");
        try out.appendSlice(allocator, "    }\n");
        try out.appendSlice(allocator, "    GroupMemoryBarrierWithGroupSync();\n");
    }

    // Call nested entry point
    try hlslRayMeshAppendFmt(allocator, out, "    {s}(", .{nested_name});
    try args.writeCallArgs(allocator, out);
    try out.appendSlice(allocator, ");\n");
    try out.appendSlice(allocator, "    GroupMemoryBarrierWithGroupSync();\n");

    // Clamp vertex & primitive counts and invoke `SetMeshOutputCounts`
    try hlslRayMeshAppendFmt(
        allocator, out,
        "    uint _naga_vert_count = min({s}.{s}, {d}u);\n",
        .{ out_var_name, iface.vertex_count_field, iface.max_vertices },
    );
    try hlslRayMeshAppendFmt(
        allocator, out,
        "    uint _naga_prim_count = min({s}.{s}, {d}u);\n",
        .{ out_var_name, iface.primitive_count_field, iface.max_primitives },
    );
    try out.appendSlice(allocator, "    SetMeshOutputCounts(_naga_vert_count, _naga_prim_count);\n");

    // Parallel vertex copy loop
    try hlslRayMeshAppendFmt(
        allocator, out,
        "    for (uint _vi = {s}; _vi < _naga_vert_count; _vi += {d}u) {{\n",
        .{ local_idx_name, wg_total },
    );
    if (vty := iface.vertex_struct_ty) {
        try writeMeshCopyStructMembers(
            allocator, out, module, names, vty,
            iface.vertices.arg_name, out_var_name, iface.vertices.source_member_name, "_vi", false,
        );
    }
    try out.appendSlice(allocator, "    }\n");

    // Parallel primitive & index copy loop
    try hlslRayMeshAppendFmt(
        allocator, out,
        "    for (uint _pi = {s}; _pi < _naga_prim_count; _pi += {d}u) {{\n",
        .{ local_idx_name, wg_total },
    );
    if (pty := iface.primitive_struct_ty) {
        try writeMeshCopyStructMembers(
            allocator, out, module, names, pty,
            iface.primitives.arg_name, out_var_name, iface.primitives.source_member_name, "_pi", true,
        );
        try writeMeshCopyPrimitiveIndices(
            allocator, out, module, names, pty,
            iface.indices.arg_name, out_var_name, iface.primitives.source_member_name, "_pi",
        );
    }
    try out.appendSlice(allocator, "    }\n");
    try out.appendSlice(allocator, "}\n\n");
}

/// Copies all non-index struct members from workgroup mesh output array into HLSL `out vertices` / `out primitives`.
fn writeMeshCopyStructMembers(
    allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
    module: *const Module, names: *const NameMap,
    struct_ty: Handle(Type), dst_arr: string, src_root: string, src_arr: string,
    idx_var: string, is_primitive: bool,
): void! {
    switch (module.types.get(struct_ty).inner) {
        .Struct { members } => {
            let m_idx: u32 = 0;
            while (m_idx < members.len) {
                const m = members[m_idx];
                let is_index_member = false;
                if (is_primitive) {
                    if (b := m.binding) {
                        switch (b) {
                            .BuiltIn => |bi| switch (bi) {
                                .PointIndex | .LineIndices | .TriangleIndices => { is_index_member = true; },
                                else => {},
                            },
                            else => {},
                        }
                    }
                }
                if (!is_index_member) {
                    const m_name = names.get(.StructMember { ty: struct_ty, member: m_idx }) ?? "_m";
                    try hlslRayMeshAppendFmt(
                        allocator, out,
                        "        {s}[{s}].{s} = {s}.{s}[{s}].{s};\n",
                        .{ dst_arr, idx_var, m_name, src_root, src_arr, idx_var, m_name },
                    );
                }
                m_idx += 1;
            }
        },
        else => {},
    }
}

/// Copies the primitive's index member (`PointIndex` / `LineIndices` / `TriangleIndices`) into HLSL `out indices`.
fn writeMeshCopyPrimitiveIndices(
    allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
    module: *const Module, names: *const NameMap,
    prim_ty: Handle(Type), dst_indices: string, src_root: string, src_prims: string, idx_var: string,
): void! {
    switch (module.types.get(prim_ty).inner) {
        .Struct { members } => {
            let m_idx: u32 = 0;
            while (m_idx < members.len) {
                const m = members[m_idx];
                if (b := m.binding) {
                    switch (b) {
                        .BuiltIn => |bi| switch (bi) {
                            .PointIndex | .LineIndices | .TriangleIndices => {
                                const m_name = names.get(.StructMember { ty: prim_ty, member: m_idx }) ?? "_idx";
                                try hlslRayMeshAppendFmt(
                                    allocator, out,
                                    "        {s}[{s}] = {s}.{s}[{s}].{s};\n",
                                    .{ dst_indices, idx_var, src_root, src_prims, idx_var, m_name },
                                );
                            },
                            else => {},
                        },
                        else => {},
                    }
                }
                m_idx += 1;
            }
        },
        else => {},
    }
}

/// Emits the outer HLSL Task (Amplification) Shader entry-point wrapper function:
/// - `[numthreads(x, y, z)]`
/// - invokes the nested inner entry point returning `uint3` mesh dispatch grid dimensions
/// - clamps dispatch dimensions against `TaskDispatchLimits` if configured
/// - emits `GroupMemoryBarrierWithGroupSync()` + `DispatchMesh(grid.x, grid.y, grid.z, payload)`.
/// Mirrors `Writer::write_task_shader_wrapper`.
pub fn writeTaskShaderWrapper(
    allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
    module: *const Module, names: *const NameMap,
    ep: *const EntryPoint, ep_name: string, nested_name: string,
    args: *const NestedEntryPointArgs, limits: TaskDispatchLimits?,
): void! {
    try hlslRayMeshAppendFmt(
        allocator, out,
        "[numthreads({d}, {d}, {d})]\n",
        .{ ep.workgroup_size[0], ep.workgroup_size[1], ep.workgroup_size[2] },
    );
    try hlslRayMeshAppendFmt(allocator, out, "void {s}(", .{ep_name});
    if (args.local_invocation_index.len > 0) {
        try hlslRayMeshAppendFmt(allocator, out, "uint {s} : SV_GroupIndex", .{args.local_invocation_index});
    }
    try out.appendSlice(allocator, ") {\n");

    // Invoke nested task function returning `uint3`
    try hlslRayMeshAppendFmt(allocator, out, "    uint3 _naga_grid = {s}(", .{nested_name});
    try args.writeCallArgs(allocator, out);
    try out.appendSlice(allocator, ");\n");
    try out.appendSlice(allocator, "    GroupMemoryBarrierWithGroupSync();\n");

    // Enforce TaskDispatchLimits (zero out dispatch if any dimension or total product exceeds limits)
    if (lim := limits) {
        try hlslRayMeshAppendFmt(
            allocator, out,
            "    if (_naga_grid.x > {d}u || _naga_grid.y > {d}u || _naga_grid.z > {d}u || ((uint64_t)_naga_grid.x * (uint64_t)_naga_grid.y * (uint64_t)_naga_grid.z) > {d}u) {{\n",
            .{ lim.max_mesh_workgroups_per_dim, lim.max_mesh_workgroups_per_dim, lim.max_mesh_workgroups_per_dim, lim.max_mesh_workgroups_total },
        );
        try out.appendSlice(allocator, "        _naga_grid = uint3(0u, 0u, 0u);\n");
        try out.appendSlice(allocator, "    }\n");
    }

    // DispatchMesh with task payload (or dummy empty payload if none)
    if (tp_gh := ep.task_payload) {
        const tp_name = names.get(.GlobalVariable(tp_gh)) ?? "_payload";
        try hlslRayMeshAppendFmt(
            allocator, out,
            "    DispatchMesh(_naga_grid.x, _naga_grid.y, _naga_grid.z, {s});\n",
            .{tp_name},
        );
    } else {
        try out.appendSlice(allocator, "    struct _NagaEmptyPayload { uint _dummy; };\n");
        try out.appendSlice(allocator, "    _NagaEmptyPayload _naga_empty_payload = (_NagaEmptyPayload)0;\n");
        try out.appendSlice(allocator, "    DispatchMesh(_naga_grid.x, _naga_grid.y, _naga_grid.z, _naga_empty_payload);\n");
    }

    try out.appendSlice(allocator, "}\n\n");
}
