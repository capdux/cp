const std = @import("std");
import * as pp from "../../packages/profiling-procmacros/src/index.cp";

pub fn main(): !void {
    const allocator = std.heap.page_allocator;

    const tracy_fn = try pp.expandFunction(allocator, pp.ProfilerBackend.Tracy, "render", "fn render()", "draw();");
    defer allocator.free(tracy_fn);
    if (std.mem.indexOf(u8, tracy_fn, "profiling::function_scope!();") == null) return error.MissingScope;

    const tracing_fn = try pp.expandFunction(allocator, pp.ProfilerBackend.Tracing, "render", "fn render()", "draw();");
    defer allocator.free(tracing_fn);
    if (std.mem.indexOf(u8, tracing_fn, "Level::INFO, \"render\"") == null) return error.MissingSpan;

    const methods: [2]pp.ImplMethod = .{
        pp.ImplMethod.init("tick", "pub fn tick(&mut self)", "step();"),
        pp.ImplMethod.init("cheap", "pub fn cheap(&self)", "return 1;").withSkip(true),
    };
    const expanded_impl = try pp.expandAllFunctions(allocator, pp.ProfilerBackend.Tracing, "Engine", &methods);
    defer allocator.free(expanded_impl);
    if (std.mem.indexOf(u8, expanded_impl, "\"Engine: tick\"") == null) return error.MissingTickSpan;
    if (std.mem.indexOf(u8, expanded_impl, "\"Engine: cheap\"") != null) return error.UnexpectedCheapSpan;

    if (!pp.isProfilingSkipAttr("profiling::skip")) return error.BadSkipAttr;
}
