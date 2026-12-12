// Core `delegate!` codegen engine mirroring `delegate/src/lib.rs`.

const std = @import("std");
import {
    AssociatedConstant,
    DelegateError,
    MethodAttributes,
    ReturnExpression,
    SegmentAttributes,
    combineAttributes,
    parseMethodAttributes,
    parseSegmentAttributes,
} from "./attributes.cp";
import {
    DelegatedInput,
    DelegatedMethod,
    DelegatedSegment,
    TargetExpr,
    formatTurbofishGenerics,
} from "./inputs.cp";

fn renderDelegatedCallExpr(
    allocator: std.mem.Allocator,
    target_expr: []const u8,
    method: DelegatedMethod,
    attrs: MethodAttributes,
    member_name: []const u8,
    turbofish: []const u8,
    call_args: []const u8,
    generate_await: bool,
): ![]u8 {
    let body: []u8 = undefined;
    if (tr := attrs.target_trait) {
        if (call_args.len > 0) {
            body = try std.fmt.allocPrint(allocator, "{s}::{s}{s}({s}, {s})", .{ tr, member_name, turbofish, target_expr, call_args });
        } else {
            body = try std.fmt.allocPrint(allocator, "{s}::{s}{s}({s})", .{ tr, member_name, turbofish, target_expr });
        }
    } else if (ac := attrs.associated_constant) {
        const ret_sig = if (method.return_type.len > 0)
            try std.fmt.allocPrint(allocator, " -> {s}", .{method.return_type})
        else
            try allocator.dupe(u8, "");
        defer allocator.free(ret_sig);
        body = try std.fmt.allocPrint(
            allocator,
            "{{ const fn get_const<T: {s}>(t: &T){s} {{ <T as {s}>::{s} }} get_const({s}) }}",
            .{ ac.trait_path, ret_sig, ac.trait_path, ac.const_name, target_expr },
        );
    } else if (method.hasReceiver()) {
        if (ts := attrs.target_specifier) {
            if (ts.kind == .Field) {
                const ref_tok = ts.field_attr.referenceTokens();
                body = try std.fmt.allocPrint(allocator, "{s}{s}.{s}", .{ ref_tok, target_expr, member_name });
            } else {
                body = try std.fmt.allocPrint(allocator, "{s}.{s}{s}({s})", .{ target_expr, member_name, turbofish, call_args });
            }
        } else {
            body = try std.fmt.allocPrint(allocator, "{s}.{s}{s}({s})", .{ target_expr, member_name, turbofish, call_args });
        }
    } else {
        body = try std.fmt.allocPrint(allocator, "{s}::{s}{s}({s})", .{ target_expr, member_name, turbofish, call_args });
    }

    if (generate_await) {
        const awaited = try std.fmt.allocPrint(allocator, "{s}.await", .{body});
        allocator.free(body);
        body = awaited;
    }

    let i: usize = 0;
    while (i < attrs.expressions.items.len) {
        const expr_mod = attrs.expressions.items[i];
        let next: []u8 = undefined;
        switch (expr_mod.kind) {
            .Into => {
                if (ty := expr_mod.into_type) {
                    next = try std.fmt.allocPrint(allocator, "::core::convert::Into::<{s}>::into({s})", .{ ty, body });
                } else {
                    next = try std.fmt.allocPrint(allocator, "::core::convert::Into::into({s})", .{body});
                }
            },
            .TryInto => {
                next = try std.fmt.allocPrint(allocator, "::core::convert::TryInto::try_into({s})", .{body});
            },
            .Unwrap => {
                next = try std.fmt.allocPrint(allocator, "{s}.unwrap()", .{body});
            },
        }
        allocator.free(body);
        body = next;
        i += 1;
    }

    return body;
}

/// Expand a single `DelegatedMethod` inside a `DelegatedSegment`.
pub fn expandDelegatedMethod(
    allocator: std.mem.Allocator,
    target: TargetExpr,
    seg_attrs: SegmentAttributes,
    method: DelegatedMethod,
): ![]u8 {
    let attrs = try parseMethodAttributes(allocator, method.attrs);
    defer attrs.deinit(allocator);
    try combineAttributes(allocator, &attrs, seg_attrs);

    // Build signature parameters (merging closure additional params after receiver) and call arguments
    let sig_params: std.ArrayListUnmanaged(u8) = .empty;
    defer sig_params.deinit(allocator);
    let call_args: std.ArrayListUnmanaged(u8) = .empty;
    defer call_args.deinit(allocator);

    let sig_count: usize = 0;
    let arg_count: usize = 0;
    let closure_inserted = false;

    const appendClosureParams = target.kind == .Closure and target.closure_params.len > 0;
    if (appendClosureParams and !method.hasReceiver()) {
        let cp: usize = 0;
        while (cp < target.closure_params.len) {
            if (sig_count > 0) try sig_params.appendSlice(allocator, ", ");
            try sig_params.appendSlice(allocator, target.closure_params[cp].name_or_expr);
            try sig_params.appendSlice(allocator, ": ");
            try sig_params.appendSlice(allocator, target.closure_params[cp].ty);
            sig_count += 1;
            cp += 1;
        }
        closure_inserted = true;
    }

    let i: usize = 0;
    while (i < method.inputs.len) {
        const inp = method.inputs[i];
        switch (inp.kind) {
            .Receiver => {
                if (sig_count > 0) try sig_params.appendSlice(allocator, ", ");
                try sig_params.appendSlice(allocator, inp.name_or_expr);
                sig_count += 1;
                if (appendClosureParams and !closure_inserted) {
                    let cp: usize = 0;
                    while (cp < target.closure_params.len) {
                        try sig_params.appendSlice(allocator, ", ");
                        try sig_params.appendSlice(allocator, target.closure_params[cp].name_or_expr);
                        try sig_params.appendSlice(allocator, ": ");
                        try sig_params.appendSlice(allocator, target.closure_params[cp].ty);
                        sig_count += 1;
                        cp += 1;
                    }
                    closure_inserted = true;
                }
            },
            .TypedParam => {
                if (sig_count > 0) try sig_params.appendSlice(allocator, ", ");
                try sig_params.appendSlice(allocator, inp.name_or_expr);
                try sig_params.appendSlice(allocator, ": ");
                try sig_params.appendSlice(allocator, inp.ty);
                sig_count += 1;

                if (!std.mem.eql(u8, inp.name_or_expr, "self")) {
                    const arg_s = try inp.modifier.applyToArg(allocator, inp.name_or_expr);
                    defer allocator.free(arg_s);
                    if (arg_count > 0) try call_args.appendSlice(allocator, ", ");
                    try call_args.appendSlice(allocator, arg_s);
                    arg_count += 1;
                }
            },
            .BracketedArg => {
                if (arg_count > 0) try call_args.appendSlice(allocator, ", ");
                try call_args.appendSlice(allocator, inp.name_or_expr);
                arg_count += 1;
            },
        }
        i += 1;
    }

    const member_name = if (ts := attrs.target_specifier) ts.getMember(method.ident) else method.ident;
    const turbofish = try formatTurbofishGenerics(allocator, method.generics);
    defer allocator.free(turbofish);
    const gen_await = attrs.generate_await orelse method.is_async;

    let body: []u8 = undefined;
    if (target.kind == .Match) {
        let arms_buf: std.ArrayListUnmanaged(u8) = .empty;
        errdefer arms_buf.deinit(allocator);
        let a: usize = 0;
        while (a < target.match_arms.len) {
            const arm = target.match_arms[a];
            const arm_expr = try renderDelegatedCallExpr(
                allocator,
                arm.body,
                method,
                attrs,
                member_name,
                turbofish,
                call_args.items,
                gen_await,
            );
            defer allocator.free(arm_expr);
            try arms_buf.appendSlice(allocator, "        ");
            try arms_buf.appendSlice(allocator, arm.pattern);
            try arms_buf.appendSlice(allocator, " => ");
            try arms_buf.appendSlice(allocator, arm_expr);
            try arms_buf.appendSlice(allocator, ",\n");
            a += 1;
        }
        body = try std.fmt.allocPrint(allocator, "match {s} {{\n{s}    }}", .{ target.expr, arms_buf.items });
        arms_buf.deinit(allocator);
    } else {
        body = try renderDelegatedCallExpr(
            allocator,
            target.expr,
            method,
            attrs,
            member_name,
            turbofish,
            call_args.items,
            gen_await,
        );
    }

    if (method.return_type.len == 0) {
        const with_semi = try std.fmt.allocPrint(allocator, "{s};", .{body});
        allocator.free(body);
        body = with_semi;
    }

    if (tmpl := attrs.expr_attr) {
        const expanded = try tmpl.expandTemplate(allocator, body);
        allocator.free(body);
        body = expanded;
    }
    defer allocator.free(body);

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);

    let ai: usize = 0;
    while (ai < attrs.other_attrs.items.len) {
        try out.appendSlice(allocator, "#[");
        try out.appendSlice(allocator, attrs.other_attrs.items[ai]);
        try out.appendSlice(allocator, "]\n");
        ai += 1;
    }
    if (!attrs.hasInlineAttribute()) {
        try out.appendSlice(allocator, "#[inline]\n");
    }

    if (method.visibility.len > 0) {
        try out.appendSlice(allocator, method.visibility);
        try out.append(allocator, ' ');
    }
    if (method.is_const) try out.appendSlice(allocator, "const ");
    if (method.is_async) try out.appendSlice(allocator, "async ");
    if (method.is_unsafe) try out.appendSlice(allocator, "unsafe ");
    try out.appendSlice(allocator, "fn ");
    try out.appendSlice(allocator, method.ident);
    try out.appendSlice(allocator, method.generics);
    try out.append(allocator, '(');
    try out.appendSlice(allocator, sig_params.items);
    try out.append(allocator, ')');
    if (method.return_type.len > 0) {
        try out.appendSlice(allocator, " -> ");
        try out.appendSlice(allocator, method.return_type);
    }
    if (method.where_clause.len > 0) {
        try out.append(allocator, ' ');
        try out.appendSlice(allocator, method.where_clause);
    }
    try out.appendSlice(allocator, " {\n    ");
    try out.appendSlice(allocator, body);
    try out.appendSlice(allocator, "\n}");
    return out.toOwnedSlice(allocator);
}

/// Expand all methods in a single `to <target> { ... }` segment.
pub fn expandDelegatedSegment(allocator: std.mem.Allocator, seg: DelegatedSegment): ![]u8 {
    let seg_attrs = try parseSegmentAttributes(allocator, seg.attrs);
    defer seg_attrs.deinit(allocator);

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < seg.methods.len) {
        const rendered = try expandDelegatedMethod(allocator, seg.target, seg_attrs, seg.methods[i]);
        defer allocator.free(rendered);
        if (i > 0) try out.appendSlice(allocator, "\n\n");
        try out.appendSlice(allocator, rendered);
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}

/// Expand a complete `delegate! { to ... { ... } ... }` block across all segments.
pub fn expandDelegationBlock(allocator: std.mem.Allocator, segments: []const DelegatedSegment): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < segments.len) {
        const rendered = try expandDelegatedSegment(allocator, segments[i]);
        defer allocator.free(rendered);
        if (i > 0 and rendered.len > 0) try out.appendSlice(allocator, "\n\n");
        try out.appendSlice(allocator, rendered);
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}
