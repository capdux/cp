// Type definitions for CP

export class AsyncFnDecl {
    visibility: &[]u8,
    is_async: bool,
    name: &[]u8,
    inputs: &[]u8,
    return_type: &[]u8,
    body: &[]u8,
    attrs: &[]&[]u8,
    fn init(visibility: &[]u8, is_async: bool, name: &[]u8, inputs: &[]u8, return_type: &[]u8, body: &[]u8): AsyncFnDecl;
    fn withAttrs(attrs: &[]&[]u8): AsyncFnDecl;
}

export fn expandMain(allocator: std.mem.Allocator, decl: AsyncFnDecl): ![]u8;
export fn expandTest(allocator: std.mem.Allocator, decl: AsyncFnDecl): ![]u8;
export fn expandBench(allocator: std.mem.Allocator, decl: AsyncFnDecl): ![]u8;
export fn compileErrorMessage(err_code: AsyncAttrError): &[]u8;
export fn appendVis(out: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, vis: &[]u8): !void;
export fn appendRet(out: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, ret: &[]u8): !void;
export fn appendAttrs(out: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, attrs: &[]&[]u8, indent: &[]u8): !void;
