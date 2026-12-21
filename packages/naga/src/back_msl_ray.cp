// Metal raytracing intersector, ray query, and acceleration structure helpers.
// Ported from `naga-31.0.1/src/back/msl/ray.rs`.

const std = @import("std");
import { Handle } from "./arena.cp";
import { StorageAccess } from "./ir_types.cp";
import { Expression } from "./ir_expr.cp";
import {
    Module,
    RayQueryFunction,
    RayQueryIntersection,
} from "./ir_stmt.cp";
import { INDENT, Level, RayFlag } from "./back_common.cp";
import {
    MSL_NAMESPACE,
    Options,
    RayQueryPoint,
    WrappedFunction,
} from "./back_msl_types.cp";
import {
    RT_NAMESPACE,
    METAL_INTERSECTOR_TY,
    MslWriterCore,
    ExpressionContext,
    PutExprFn,
    writeTypeHandle,
} from "./back_msl_writer_types.cp";

/// Helper function name prefix for ray query intersection extraction.
pub const INTERSECTION_FUNCTION_NAME: string = "ray_query_get_intersection";

/// Prefix for synthetic ray query state initialization tracker locals.
pub const RAY_QUERY_TRACKER_VARIABLE_PREFIX: string = "naga_query_init_tracker_for_";

/// Prefix for synthetic ray query tmax tracker locals.
pub const RAY_QUERY_T_MAX_TRACKER_VARIABLE_PREFIX: string = "naga_query_tmax_tracker_for_";

/// Callback for writing a statement result assignment (`<ty> <name> = ` or `<name> = `)
/// and returning the assigned variable name slice.
pub type WriteResultAssignFn = *const fn(
    writer: *MslWriterCore,
    allocator: std.mem.Allocator,
    result: Handle(Expression),
    context: *const ExpressionContext,
) string!anyerror;

/// Returns the Metal `intersection_query` template type string.
/// Mirrors `naga::back::msl::ray::metal_intersector_ty`.
pub fn metalIntersectorTy(): string {
    return METAL_INTERSECTOR_TY;
}

/// Emits `((expr & flags) == flags)`.
pub fn writeContainsFlags(
    writer: *MslWriterCore,
    allocator: std.mem.Allocator,
    expr: string,
    flags: u32,
): void! {
    try writer.writeStr(allocator, "((");
    try writer.writeStr(allocator, expr);
    try writer.writeStr(allocator, " & ");
    try writer.writeU32(allocator, flags);
    try writer.writeStr(allocator, ") == ");
    try writer.writeU32(allocator, flags);
    try writer.writeByte(allocator, ')');
}

/// Emits `((as_type<uint>(expr) & 0x7f800000) == 0x7f800000)`.
pub fn writeNotFinite(
    writer: *MslWriterCore,
    allocator: std.mem.Allocator,
    expr: string,
): void! {
    try writer.writeStr(allocator, "((as_type<uint>(");
    try writer.writeStr(allocator, expr);
    try writer.writeStr(allocator, ") & 2139095040) == 2139095040)");
}

/// Emits an IEEE-754 f32 NaN check for `expr`.
pub fn writeIsNan(
    writer: *MslWriterCore,
    allocator: std.mem.Allocator,
    expr: string,
): void! {
    try writer.writeByte(allocator, '(');
    try writeNotFinite(writer, allocator, expr);
    try writer.writeStr(allocator, " && ((as_type<uint>(");
    try writer.writeStr(allocator, expr);
    try writer.writeStr(allocator, ") & 0x7fffff) != 0))");
}

/// Formats the initialization tracker variable name for a ray query local variable.
pub fn formatTrackerName(
    allocator: std.mem.Allocator,
    local_name: string,
): ([]u8)! {
    return try std.fmt.allocPrint(allocator, "{s}{s}", [RAY_QUERY_TRACKER_VARIABLE_PREFIX, local_name]);
}

/// Formats the tmax tracker variable name for a ray query local variable.
pub fn formatTmaxTrackerName(
    allocator: std.mem.Allocator,
    local_name: string,
): ([]u8)! {
    return try std.fmt.allocPrint(allocator, "{s}{s}", [RAY_QUERY_T_MAX_TRACKER_VARIABLE_PREFIX, local_name]);
}

/// Emits the `ray_query_get_intersection_{true,false}` helper function for extracting
/// committed or candidate intersections from a Metal `intersection_query`.
/// Mirrors `Writer::write_rq_get_intersection_function`.
pub fn writeRqGetIntersectionFunction(
    writer: *MslWriterCore,
    allocator: std.mem.Allocator,
    module: *const Module,
    committed: bool,
    options: *const Options,
): void! {
    const inserted = try writer.wrapped_functions.insert(
        allocator,
        .RayQueryGetIntersection { committed: committed },
    );
    if (!inserted) {
        return;
    }

    const intersection_ty = module.special_types.ray_intersection ?? return error.GenericValidation;
    const ty_prefix: string = if (committed) "committed" else "candidate";
    const committed_str: string = if (committed) "true" else "false";
    let base_level = Level.init(1);

    try writeTypeHandle(writer, allocator, module, intersection_ty, StorageAccess.EMPTY, false);
    try writer.writeByte(allocator, ' ');
    try writer.writeStr(allocator, INTERSECTION_FUNCTION_NAME);
    try writer.writeByte(allocator, '_');
    try writer.writeStr(allocator, committed_str);
    try writer.writeByte(allocator, '(');
    try writer.writeStr(allocator, METAL_INTERSECTOR_TY);
    try writer.writeLine(allocator, " intersector");
    if (options.ray_query_initialization_tracking) {
        try writer.writeLine(allocator, ", uint intersector_tracker");
    }
    try writer.writeLine(allocator, ") {");

    // Default-initialize the intersection struct to zero.
    try writer.writeLevel(allocator, base_level);
    try writeTypeHandle(writer, allocator, module, intersection_ty, StorageAccess.EMPTY, false);
    try writer.writeStr(allocator, " intersection = ");
    try writeTypeHandle(writer, allocator, module, intersection_ty, StorageAccess.EMPTY, false);
    try writer.writeLine(allocator, " {};");

    if (options.ray_query_initialization_tracking) {
        try writer.writeLevel(allocator, base_level);
        try writer.writeStr(allocator, "if (");
        if (committed) {
            try writeContainsFlags(writer, allocator, "intersector_tracker", RayQueryPoint.FINISHED_TRAVERSAL.bits);
        } else {
            try writeContainsFlags(writer, allocator, "intersector_tracker", RayQueryPoint.PROCEED.bits);
            try writer.writeStr(allocator, " && !");
            try writeContainsFlags(writer, allocator, "intersector_tracker", RayQueryPoint.FINISHED_TRAVERSAL.bits);
        }
        try writer.writeLine(allocator, ") {");
        base_level = base_level.next();
    }

    try writer.writeLevel(allocator, base_level);
    try writer.writeStr(allocator, RT_NAMESPACE);
    try writer.writeStr(allocator, "::intersection_type ty = intersector.get_");
    try writer.writeStr(allocator, ty_prefix);
    try writer.writeLine(allocator, "_intersection_type();");

    // Triangle hit branch
    try writer.writeLevel(allocator, base_level);
    try writer.writeStr(allocator, "if (ty == ");
    try writer.writeStr(allocator, RT_NAMESPACE);
    try writer.writeLine(allocator, "::intersection_type::triangle) {");

    try writer.writeLevel(allocator, base_level);
    try writer.writeStr(allocator, INDENT);
    try writer.writeStr(allocator, "intersection.kind = ");
    try writer.writeU32(allocator, @intFromEnum(RayQueryIntersection.Triangle));
    try writer.writeLine(allocator, ";");

    if (!committed) {
        try writer.writeLevel(allocator, base_level);
        try writer.writeStr(allocator, INDENT);
        try writer.writeLine(allocator, "intersection.t = intersector.get_candidate_triangle_distance();");
    }

    try writer.writeLevel(allocator, base_level);
    try writer.writeStr(allocator, INDENT);
    try writer.writeStr(allocator, "intersection.barycentrics = intersector.get_");
    try writer.writeStr(allocator, ty_prefix);
    try writer.writeLine(allocator, "_triangle_barycentric_coord();");

    try writer.writeLevel(allocator, base_level);
    try writer.writeStr(allocator, INDENT);
    try writer.writeStr(allocator, "intersection.front_face = intersector.is_");
    try writer.writeStr(allocator, ty_prefix);
    try writer.writeLine(allocator, "_triangle_front_facing();");

    // Bounding box (AABB) hit branch
    try writer.writeLevel(allocator, base_level);
    try writer.writeStr(allocator, "} else if (ty == ");
    try writer.writeStr(allocator, RT_NAMESPACE);
    try writer.writeLine(allocator, "::intersection_type::bounding_box) {");

    try writer.writeLevel(allocator, base_level);
    try writer.writeStr(allocator, INDENT);
    try writer.writeStr(allocator, "intersection.kind = ");
    if (committed) {
        try writer.writeU32(allocator, @intFromEnum(RayQueryIntersection.Generated));
    } else {
        try writer.writeU32(allocator, @intFromEnum(RayQueryIntersection.Aabb));
    }
    try writer.writeLine(allocator, ";");

    try writer.writeLevel(allocator, base_level);
    try writer.writeLine(allocator, "}");

    // Common non-empty intersection properties
    try writer.writeLevel(allocator, base_level);
    try writer.writeStr(allocator, "if (ty != ");
    try writer.writeStr(allocator, RT_NAMESPACE);
    try writer.writeLine(allocator, "::intersection_type::none) {");

    if (committed) {
        try writer.writeLevel(allocator, base_level);
        try writer.writeStr(allocator, INDENT);
        try writer.writeLine(allocator, "intersection.t = intersector.get_committed_distance();");
    }

    try writer.writeLevel(allocator, base_level);
    try writer.writeStr(allocator, INDENT);
    try writer.writeStr(allocator, "intersection.instance_custom_data = intersector.get_");
    try writer.writeStr(allocator, ty_prefix);
    try writer.writeLine(allocator, "_user_instance_id();");

    try writer.writeLevel(allocator, base_level);
    try writer.writeStr(allocator, INDENT);
    try writer.writeStr(allocator, "intersection.instance_index = intersector.get_");
    try writer.writeStr(allocator, ty_prefix);
    try writer.writeLine(allocator, "_instance_id();");

    try writer.writeLevel(allocator, base_level);
    try writer.writeStr(allocator, INDENT);
    try writer.writeStr(allocator, "intersection.geometry_index = intersector.get_");
    try writer.writeStr(allocator, ty_prefix);
    try writer.writeLine(allocator, "_geometry_id();");

    try writer.writeLevel(allocator, base_level);
    try writer.writeStr(allocator, INDENT);
    try writer.writeStr(allocator, "intersection.primitive_index = intersector.get_");
    try writer.writeStr(allocator, ty_prefix);
    try writer.writeLine(allocator, "_primitive_id();");

    try writer.writeLevel(allocator, base_level);
    try writer.writeStr(allocator, INDENT);
    try writer.writeStr(allocator, "intersection.object_to_world = intersector.get_");
    try writer.writeStr(allocator, ty_prefix);
    try writer.writeLine(allocator, "_object_to_world_transform();");

    try writer.writeLevel(allocator, base_level);
    try writer.writeStr(allocator, INDENT);
    try writer.writeStr(allocator, "intersection.world_to_object = intersector.get_");
    try writer.writeStr(allocator, ty_prefix);
    try writer.writeLine(allocator, "_world_to_object_transform();");

    try writer.writeLevel(allocator, base_level);
    try writer.writeLine(allocator, "}");

    if (options.ray_query_initialization_tracking) {
        try writer.writeStr(allocator, INDENT);
        try writer.writeLine(allocator, "}");
    }

    try writer.writeStr(allocator, INDENT);
    try writer.writeLine(allocator, "return intersection;");
    try writer.writeLine(allocator, "}");
}

/// Emits a `Statement.RayQuery` operation (`Initialize`, `Proceed`, `GenerateIntersection`,
/// `ConfirmIntersection`, `Terminate`, `Begin`).
/// Mirrors `Writer::write_ray_query_stmt`.
/// Callback type aliases are kept for documentation; `writeRayQueryStmt` accepts
/// `comptime` function callbacks for zero-overhead dispatch.
pub fn writeRayQueryStmt(
    writer: *MslWriterCore,
    allocator: std.mem.Allocator,
    level: Level,
    context: *const ExpressionContext,
    query: Handle(Expression),
    fun: RayQueryFunction,
    comptime put_expr: anytype,
    comptime write_result_assign: anytype,
): void! {
    if (context.lang_version.lt(2, 4)) {
        return error.UnsupportedRayTracing;
    }

    const query_var = switch (context.function.expressions.get(query)) {
        .LocalVariable(lv) => lv,
        else => return error.GenericValidation,
    };

    const local_name = writer.getName(context.origin.localKey(query_var));
    const tracker_expr_name = try formatTrackerName(allocator, local_name);
    defer { unsafe { allocator.free(tracker_expr_name); } }
    const tmax_tracker_expr_name = try formatTmaxTrackerName(allocator, local_name);
    defer { unsafe { allocator.free(tmax_tracker_expr_name); } }

    switch (fun) {
        .Initialize { acceleration_structure, descriptor } => {
            try writer.writeLevel(allocator, level);
            try writer.writeLine(allocator, "{");
            const inner_level = level.next();

            const ray_desc_ty = context.module.special_types.ray_desc ?? return error.GenericValidation;
            try writer.writeLevel(allocator, inner_level);
            try writeTypeHandle(writer, allocator, context.module, ray_desc_ty, StorageAccess.EMPTY, false);
            try writer.writeStr(allocator, " desc = ");
            try put_expr(writer, allocator, descriptor, context, false);
            try writer.writeLine(allocator, ";");

            try writer.writeLevel(allocator, inner_level);
            try writer.writeStr(allocator, RT_NAMESPACE);
            try writer.writeLine(allocator, "::intersection_params params;");

            // Opacity cull mode
            const f_cull_opaque = RayFlag.CULL_OPAQUE.bits;
            const f_cull_no_opaque = RayFlag.CULL_NO_OPAQUE.bits;
            try writer.writeLevel(allocator, inner_level);
            try writer.writeStr(allocator, RT_NAMESPACE);
            try writer.writeLine(allocator, "::opacity_cull_mode cull_mode =");
            try writer.writeLevel(allocator, inner_level);
            try writer.writeStr(allocator, INDENT);
            try writer.writeStr(allocator, "(desc.flags & ");
            try writer.writeU32(allocator, f_cull_opaque);
            try writer.writeStr(allocator, ") != 0 ? ");
            try writer.writeStr(allocator, RT_NAMESPACE);
            try writer.writeLine(allocator, "::opacity_cull_mode::opaque : (");
            try writer.writeLevel(allocator, inner_level);
            try writer.writeStr(allocator, INDENT);
            try writer.writeStr(allocator, INDENT);
            try writer.writeStr(allocator, "(desc.flags & ");
            try writer.writeU32(allocator, f_cull_no_opaque);
            try writer.writeStr(allocator, ") != 0 ? ");
            try writer.writeStr(allocator, RT_NAMESPACE);
            try writer.writeStr(allocator, "::opacity_cull_mode::non_opaque : ");
            try writer.writeStr(allocator, RT_NAMESPACE);
            try writer.writeLine(allocator, "::opacity_cull_mode::none");
            try writer.writeLevel(allocator, inner_level);
            try writer.writeStr(allocator, INDENT);
            try writer.writeLine(allocator, ");");

            try writer.writeLevel(allocator, inner_level);
            try writer.writeLine(allocator, "params.set_opacity_cull_mode(cull_mode);");

            if (context.ray_query_initialization_tracking) {
                try writer.writeLevel(allocator, inner_level);
                try writer.writeStr(allocator, "bool force_opacity = cull_mode == ");
                try writer.writeStr(allocator, RT_NAMESPACE);
                try writer.writeLine(allocator, "::opacity_cull_mode::none;");
            }

            // Force opacity
            let cur_level = inner_level;
            if (context.ray_query_initialization_tracking) {
                try writer.writeLevel(allocator, inner_level);
                try writer.writeLine(allocator, "if (force_opacity) {");
                cur_level = cur_level.next();
            }
            const f_opaque = RayFlag.FORCE_OPAQUE.bits;
            const f_no_opaque = RayFlag.FORCE_NO_OPAQUE.bits;
            try writer.writeLevel(allocator, cur_level);
            try writer.writeLine(allocator, "params.force_opacity(");
            try writer.writeLevel(allocator, cur_level);
            try writer.writeStr(allocator, INDENT);
            try writer.writeStr(allocator, "(desc.flags & ");
            try writer.writeU32(allocator, f_opaque);
            try writer.writeStr(allocator, ") != 0 ? ");
            try writer.writeStr(allocator, RT_NAMESPACE);
            try writer.writeLine(allocator, "::forced_opacity::opaque : (");
            try writer.writeLevel(allocator, cur_level);
            try writer.writeStr(allocator, INDENT);
            try writer.writeStr(allocator, INDENT);
            try writer.writeStr(allocator, "(desc.flags & ");
            try writer.writeU32(allocator, f_no_opaque);
            try writer.writeStr(allocator, ") != 0 ? ");
            try writer.writeStr(allocator, RT_NAMESPACE);
            try writer.writeStr(allocator, "::forced_opacity::non_opaque : ");
            try writer.writeStr(allocator, RT_NAMESPACE);
            try writer.writeLine(allocator, "::forced_opacity::none");
            try writer.writeLevel(allocator, cur_level);
            try writer.writeStr(allocator, INDENT);
            try writer.writeLine(allocator, ")");
            try writer.writeLevel(allocator, cur_level);
            try writer.writeLine(allocator, ");");

            if (context.ray_query_initialization_tracking) {
                try writer.writeLevel(allocator, inner_level);
                try writer.writeLine(allocator, "}");
            }

            // Accept any intersection (terminate on first hit)
            try writer.writeLevel(allocator, inner_level);
            try writer.writeStr(allocator, "params.accept_any_intersection((desc.flags & ");
            try writer.writeU32(allocator, RayFlag.TERMINATE_ON_FIRST_HIT.bits);
            try writer.writeLine(allocator, ") != 0);");

            // Ray construction
            try writer.writeLevel(allocator, inner_level);
            try writer.writeStr(allocator, RT_NAMESPACE);
            try writer.writeStr(allocator, "::ray ray = ");
            try writer.writeStr(allocator, RT_NAMESPACE);
            try writer.writeLine(allocator, "::ray(desc.origin, desc.dir, desc.tmin, desc.tmax);");

            let init_level = inner_level;
            if (context.ray_query_initialization_tracking) {
                try writer.writeLevel(allocator, inner_level);
                try writer.writeStr(allocator, "bool invalid_nan_infs = ");
                const fields: [7]string = [
                    "desc.origin.x",
                    "desc.origin.y",
                    "desc.origin.z",
                    "desc.dir.x",
                    "desc.dir.y",
                    "desc.dir.z",
                    "desc.tmin",
                ];
                let idx: usize = 0;
                while (idx < fields.len) {
                    if (idx != 0) {
                        try writer.writeStr(allocator, " || ");
                    }
                    try writeNotFinite(writer, allocator, fields[idx]);
                    idx += 1;
                }
                try writer.writeStr(allocator, " || ");
                try writeIsNan(writer, allocator, "desc.tmax");
                try writer.writeLine(allocator, ";");

                try writer.writeLevel(allocator, inner_level);
                try writer.writeLine(allocator, "bool invalid_t = (desc.tmin > desc.tmax) || (desc.tmin < 0.0);");

                try writer.writeLevel(allocator, inner_level);
                try writer.writeStr(allocator, "bool invalid_dir = ");
                try writer.writeStr(allocator, MSL_NAMESPACE);
                try writer.writeStr(allocator, "::all(");
                try writer.writeStr(allocator, MSL_NAMESPACE);
                try writer.writeLine(allocator, "::abs(desc.dir) == 0.0);");

                try writer.writeLevel(allocator, inner_level);
                try writer.writeLine(allocator, "if (!(invalid_dir || invalid_t || invalid_nan_infs)) {");
                init_level = init_level.next();
            }

            try writer.writeLevel(allocator, init_level);
            try put_expr(writer, allocator, query, context, true);
            try writer.writeStr(allocator, ".reset(ray, ");
            try put_expr(writer, allocator, acceleration_structure, context, true);
            try writer.writeLine(allocator, ", desc.cull_mask, params);");

            if (context.ray_query_initialization_tracking) {
                try writer.writeLevel(allocator, init_level);
                try writer.writeStr(allocator, tracker_expr_name);
                try writer.writeStr(allocator, " = ");
                try writer.writeU32(allocator, RayQueryPoint.INITIALIZED.bits);
                try writer.writeLine(allocator, ";");

                try writer.writeLevel(allocator, init_level);
                try writer.writeStr(allocator, tmax_tracker_expr_name);
                try writer.writeLine(allocator, " = desc.tmax;");

                try writer.writeLevel(allocator, inner_level);
                try writer.writeLine(allocator, "}");
            }

            try writer.writeLevel(allocator, level);
            try writer.writeLine(allocator, "}");
        },
        .Proceed { result } => {
            let cur_level = level;
            try writer.writeLevel(allocator, cur_level);
            const name = try write_result_assign(writer, allocator, result, context);
            try writer.writeLine(allocator, "false;");

            if (context.ray_query_initialization_tracking) {
                try writer.writeLevel(allocator, level);
                try writer.writeStr(allocator, "if (");
                try writeContainsFlags(writer, allocator, tracker_expr_name, RayQueryPoint.INITIALIZED.bits);
                try writer.writeStr(allocator, " && !");
                try writeContainsFlags(writer, allocator, tracker_expr_name, RayQueryPoint.FINISHED_TRAVERSAL.bits);
                try writer.writeLine(allocator, ") {");
                cur_level = cur_level.next();
            }

            try writer.writeLevel(allocator, cur_level);
            try writer.writeStr(allocator, name);
            try writer.writeStr(allocator, " = ");
            try put_expr(writer, allocator, query, context, true);
            try writer.writeLine(allocator, ".next();");

            if (context.ray_query_initialization_tracking) {
                const proceed_bits = RayQueryPoint.PROCEED.bits;
                const finished_bits = RayQueryPoint.PROCEED.unionWith(RayQueryPoint.FINISHED_TRAVERSAL).bits;
                try writer.writeLevel(allocator, cur_level);
                try writer.writeStr(allocator, tracker_expr_name);
                try writer.writeStr(allocator, " = ");
                try writer.writeStr(allocator, tracker_expr_name);
                try writer.writeStr(allocator, " | (");
                try writer.writeStr(allocator, name);
                try writer.writeStr(allocator, " ? ");
                try writer.writeU32(allocator, proceed_bits);
                try writer.writeStr(allocator, " : ");
                try writer.writeU32(allocator, finished_bits);
                try writer.writeLine(allocator, ");");

                try writer.writeLevel(allocator, level);
                try writer.writeLine(allocator, "}");
            }
        },
        .GenerateIntersection { hit_t } => {
            let cur_level = level;
            if (context.ray_query_initialization_tracking) {
                try writer.writeLevel(allocator, level);
                try writer.writeStr(allocator, "if (");
                try writeContainsFlags(writer, allocator, tracker_expr_name, RayQueryPoint.PROCEED.bits);
                try writer.writeStr(allocator, " && !");
                try writeContainsFlags(writer, allocator, tracker_expr_name, RayQueryPoint.FINISHED_TRAVERSAL.bits);
                try writer.writeLine(allocator, ") {");
            } else {
                try writer.writeLevel(allocator, level);
                try writer.writeLine(allocator, "{");
            }
            cur_level = cur_level.next();

            try writer.writeLevel(allocator, cur_level);
            try writer.writeStr(allocator, "float t = ");
            try put_expr(writer, allocator, hit_t, context, true);
            try writer.writeLine(allocator, ";");

            if (context.ray_query_initialization_tracking) {
                try writer.writeLevel(allocator, cur_level);
                try writer.writeStr(allocator, "float current_max_t = ");
                try writer.writeStr(allocator, tmax_tracker_expr_name);
                try writer.writeLine(allocator, ";");

                try writer.writeLevel(allocator, cur_level);
                try writer.writeStr(allocator, "if (");
                try put_expr(writer, allocator, query, context, true);
                try writer.writeStr(allocator, ".get_committed_intersection_type() != ");
                try writer.writeStr(allocator, RT_NAMESPACE);
                try writer.writeLine(allocator, "::intersection_type::none) {");

                try writer.writeLevel(allocator, cur_level);
                try writer.writeStr(allocator, INDENT);
                try writer.writeStr(allocator, "current_max_t = ");
                try put_expr(writer, allocator, query, context, true);
                try writer.writeLine(allocator, ".get_committed_distance();");

                try writer.writeLevel(allocator, cur_level);
                try writer.writeLine(allocator, "}");

                try writer.writeLevel(allocator, cur_level);
                try writer.writeStr(allocator, "if (");
                try put_expr(writer, allocator, query, context, true);
                try writer.writeStr(allocator, ".get_candidate_intersection_type() == ");
                try writer.writeStr(allocator, RT_NAMESPACE);
                try writer.writeStr(allocator, "::intersection_type::bounding_box && (");
                try put_expr(writer, allocator, query, context, true);
                try writer.writeLine(allocator, ".get_ray_min_distance() <= t) && (t <= current_max_t)) {");
                cur_level = cur_level.next();
            }

            try writer.writeLevel(allocator, cur_level);
            try put_expr(writer, allocator, query, context, true);
            try writer.writeLine(allocator, ".commit_bounding_box_intersection(t);");

            if (context.ray_query_initialization_tracking) {
                try writer.writeLevel(allocator, level);
                try writer.writeStr(allocator, INDENT);
                try writer.writeLine(allocator, "}");
            }
            try writer.writeLevel(allocator, level);
            try writer.writeLine(allocator, "}");
        },
        .ConfirmIntersection => {
            let cur_level = level;
            if (context.ray_query_initialization_tracking) {
                try writer.writeLevel(allocator, level);
                try writer.writeStr(allocator, "if (");
                try writeContainsFlags(writer, allocator, tracker_expr_name, RayQueryPoint.PROCEED.bits);
                try writer.writeStr(allocator, " && !");
                try writeContainsFlags(writer, allocator, tracker_expr_name, RayQueryPoint.FINISHED_TRAVERSAL.bits);
                try writer.writeLine(allocator, ") {");
                cur_level = cur_level.next();

                try writer.writeLevel(allocator, cur_level);
                try writer.writeStr(allocator, "if (");
                try put_expr(writer, allocator, query, context, true);
                try writer.writeStr(allocator, ".get_candidate_intersection_type() == ");
                try writer.writeStr(allocator, RT_NAMESPACE);
                try writer.writeLine(allocator, "::intersection_type::triangle) {");
                cur_level = cur_level.next();
            }

            try writer.writeLevel(allocator, cur_level);
            try put_expr(writer, allocator, query, context, true);
            try writer.writeLine(allocator, ".commit_triangle_intersection();");

            if (context.ray_query_initialization_tracking) {
                try writer.writeLevel(allocator, level);
                try writer.writeStr(allocator, INDENT);
                try writer.writeLine(allocator, "}");
                try writer.writeLevel(allocator, level);
                try writer.writeLine(allocator, "}");
            }
        },
        .Terminate => {
            let cur_level = level;
            if (context.ray_query_initialization_tracking) {
                try writer.writeLevel(allocator, level);
                try writer.writeStr(allocator, "if (");
                try writeContainsFlags(writer, allocator, tracker_expr_name, RayQueryPoint.PROCEED.bits);
                try writer.writeStr(allocator, " && !");
                try writeContainsFlags(writer, allocator, tracker_expr_name, RayQueryPoint.FINISHED_TRAVERSAL.bits);
                try writer.writeLine(allocator, ") {");
                cur_level = cur_level.next();
            }

            try writer.writeLevel(allocator, cur_level);
            try put_expr(writer, allocator, query, context, true);
            try writer.writeLine(allocator, ".abort();");

            if (context.ray_query_initialization_tracking) {
                try writer.writeLevel(allocator, level);
                try writer.writeLine(allocator, "}");
            }
        },
        .Begin => {
            if (context.ray_query_initialization_tracking) {
                try writer.writeLevel(allocator, level);
                try writer.writeStr(allocator, tracker_expr_name);
                try writer.writeLine(allocator, " = 0u;");
            }
        },
    }
}
