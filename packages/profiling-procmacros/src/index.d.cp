// Type definitions for CP

export enum ProfilerBackend {
    None,
    Puffin,
    Optick,
    Superluminal,
    Tracy,
    Tracing
}

export class ImplMethod {
    name: &[]u8,
    signature: &[]u8,
    body: &[]u8,
    has_profiling_skip: bool,
    fn init(name: &[]u8, signature: &[]u8, body: &[]u8): ImplMethod;
    fn withSkip(flag: bool): ImplMethod;
}

export fn wrapBody(allocator: std.mem.Allocator, backend: ProfilerBackend, body: &[]u8, instrumented_name: &[]u8): ![]u8;
export fn expandFunction(allocator: std.mem.Allocator, backend: ProfilerBackend, fn_name: &[]u8, signature: &[]u8, body: &[]u8): ![]u8;
export fn expandSkip(allocator: std.mem.Allocator, item_src: &[]u8): ![]u8;
export fn expandAllFunctions(allocator: std.mem.Allocator, backend: ProfilerBackend, struct_name: &[]u8, methods: &[]ImplMethod): ![]u8;
export fn isProfilingSkipAttr(attr_path: &[]u8): bool;
