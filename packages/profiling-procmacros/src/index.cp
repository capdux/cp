// Source: crates.io/profiling-procmacros@1.0.18 (https://github.com/aclysma/profiling, MIT OR Apache-2.0) | Upstream LOC: 140 -> CP LOC: 132 (94.3%)
// Profiling instrumentation attribute expander: `#[profiling::function]`, `#[profiling::all_functions]`, and `#[profiling::skip]`.

const std = @import("std");

import { OwnedBytes } from "cap:col";

/// Active profiler backend selected by Cargo feature flags.
pub enum ProfilerBackend {
    None,
    Puffin,
    Optick,
    Superluminal,
    Tracy,
    Tracing,

    pub fn usesFunctionScopeMacro(): bool {
        return switch (_) {
            .Puffin, .Optick, .Superluminal, .Tracy => true,
            .None, .Tracing => false,
        };
    }

    pub fn usesTracingSpan(): bool {
        return _ == ProfilerBackend.Tracing;
    }
}

/// Method descriptor inside an `impl <TypeName>` block processed by `#[profiling::all_functions]`.
pub struct ImplMethod {
    pub name: []const u8,
    pub signature: []const u8,
    pub body: []const u8,
    pub has_profiling_skip: bool,

    pub static fn init(name: []const u8, signature: []const u8, body: []const u8): ImplMethod {
        return ImplMethod{
            .name = name,
            .signature = signature,
            .body = body,
            .has_profiling_skip = false,
        };
    }

    pub fn withSkip(flag: bool): ImplMethod {
        return ImplMethod{
            .name = _.name,
            .signature = _.signature,
            .body = _.body,
            .has_profiling_skip = flag,
        };
    }
}

/// Wrap a function body block according to `backend` and `instrumented_name` (mirrors `impl_block`).
pub fn wrapBody(
    allocator: std.mem.Allocator,
    backend: ProfilerBackend,
    body: []const u8,
    instrumented_name: []const u8,
): ![]u8 {
    if (backend.usesTracingSpan()) {
        return std.fmt.allocPrint(
            allocator,
            "{{\n    let _fn_span = profiling::tracing::span!(profiling::tracing::Level::INFO, \"{s}\");\n    let _fn_span_entered = _fn_span.enter();\n    {s}\n}}",
            .{ instrumented_name, body },
        );
    }
    if (backend.usesFunctionScopeMacro()) {
        return std.fmt.allocPrint(allocator, "{{\n    profiling::function_scope!();\n    {s}\n}}", .{body});
    }
    return std.fmt.allocPrint(allocator, "{{\n    {s}\n}}", .{body});
}

/// Expand `#[profiling::function]` on a standalone function.
pub fn expandFunction(
    allocator: std.mem.Allocator,
    backend: ProfilerBackend,
    fn_name: []const u8,
    signature: []const u8,
    body: []const u8,
): ![]u8 {
    const wrapped = try wrapBody(allocator, backend, body, fn_name);
    defer { unsafe { allocator.free(wrapped); } }
    return std.fmt.allocPrint(allocator, "{s} {s}", .{ signature, wrapped });
}

/// Expand `#[profiling::skip]`: identity pass-through leaving the item unmodified.
pub fn expandSkip(allocator: std.mem.Allocator, item_src: []const u8): ![]u8 {
    return unsafe { allocator.dupe(u8, item_src) };
}

/// Expand `#[profiling::all_functions]` across all methods of `impl <struct_name>`, honoring `#[profiling::skip]`.
pub fn expandAllFunctions(
    allocator: std.mem.Allocator,
    backend: ProfilerBackend,
    struct_name: []const u8,
    methods: []const ImplMethod,
): ![]u8 {
    let out = OwnedBytes.init(allocator);

    const hdr = try std.fmt.allocPrint(allocator, "impl {s} {{\n", .{struct_name});
    defer { unsafe { allocator.free(hdr); } }
    try out.appendSlice(hdr);

    let i: usize = 0;
    while (i < methods.len) {
        const m = methods[i];
        if (m.has_profiling_skip) {
            const raw = try std.fmt.allocPrint(allocator, "    {s} {{ {s} }}\n", .{ m.signature, m.body });
            defer { unsafe { allocator.free(raw); } }
            try out.appendSlice(raw);
        } else {
            const calling_info = try std.fmt.allocPrint(allocator, "{s}: {s}", .{ struct_name, m.name });
            defer { unsafe { allocator.free(calling_info); } }
            const wrapped = try wrapBody(allocator, backend, m.body, calling_info);
            defer { unsafe { allocator.free(wrapped); } }
            const full = try std.fmt.allocPrint(allocator, "    {s} {s}\n", .{ m.signature, wrapped });
            defer { unsafe { allocator.free(full); } }
            try out.appendSlice(full);
        }
        i += 1;
    }

    try out.appendByte('}');
    return out.toOwnedSlice(allocator);
}

/// Return true if an attribute path equals `profiling::skip`.
pub fn isProfilingSkipAttr(attr_path: []const u8): bool {
    const trimmed = std.mem.trim(u8, attr_path, " \t");
    return std.mem.eql(u8, trimmed, "profiling::skip") or std.mem.eql(u8, trimmed, "::profiling::skip");
}
