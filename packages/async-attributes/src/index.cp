// Source: crates.io/async-attributes@1.1.2 (https://github.com/async-rs/async-attributes, MIT OR Apache-2.0) | Upstream LOC: 172 -> CP LOC: 155 (90.1%)
// Attribute macro expanders for `#[async_std::main]`, `#[async_std::test]`, and `#[async_std::bench]`.

const std = @import("std");

pub const AsyncAttrError = error{
    OnlyMainAllowed,
    MissingAsyncKeyword,
    BenchCannotTakeArgs,
    OutOfMemory,
};

/// Function declaration input parsed for `#[async_attributes::main|test|bench]`.
pub struct AsyncFnDecl {
    pub visibility: []const u8,
    pub is_async: bool,
    pub name: []const u8,
    pub inputs: []const u8,
    pub return_type: []const u8,
    pub body: []const u8,
    pub attrs: []const []const u8,

    pub static fn init(
        visibility: []const u8,
        is_async: bool,
        name: []const u8,
        inputs: []const u8,
        return_type: []const u8,
        body: []const u8,
    ): AsyncFnDecl {
        return AsyncFnDecl{
            .visibility = visibility,
            .is_async = is_async,
            .name = name,
            .inputs = inputs,
            .return_type = return_type,
            .body = body,
            .attrs = EMPTY_ATTRS,
        };
    }

    pub fn withAttrs(attrs: []const []const u8): AsyncFnDecl {
        return AsyncFnDecl{
            .visibility = _.visibility,
            .is_async = _.is_async,
            .name = _.name,
            .inputs = _.inputs,
            .return_type = _.return_type,
            .body = _.body,
            .attrs = attrs,
        };
    }
}

const EMPTY_ATTRS_BACKING: [1][]const u8 = .{""};
const EMPTY_ATTRS: []const []const u8 = EMPTY_ATTRS_BACKING[0..0];

/// Expand `#[async_std::main]` (mirrors `async_attributes::main`).
pub fn expandMain(allocator: std.mem.Allocator, decl: AsyncFnDecl): ![]u8 {
    if (!std.mem.eql(u8, decl.name, "main")) return AsyncAttrError.OnlyMainAllowed;
    if (!decl.is_async) return AsyncAttrError.MissingAsyncKeyword;

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);

    try appendVis(&out, allocator, decl.visibility);
    try out.appendSlice(allocator, "fn main()");
    try appendRet(&out, allocator, decl.return_type);
    try out.appendSlice(allocator, " {\n");
    try appendAttrs(&out, allocator, decl.attrs, "    ");

    const inner_sig = try std.fmt.allocPrint(allocator, "    async fn main({s})", .{decl.inputs});
    defer { unsafe { allocator.free(inner_sig); } }
    try out.appendSlice(allocator, inner_sig);
    try appendRet(&out, allocator, decl.return_type);
    try out.appendSlice(allocator, " ");
    try out.appendSlice(allocator, decl.body);
    try out.appendSlice(allocator, "\n\n    async_std::task::block_on(async {\n        main().await\n    })\n}");
    return out.toOwnedSlice(allocator);
}

/// Expand `#[async_std::test]` (mirrors `async_attributes::test`).
pub fn expandTest(allocator: std.mem.Allocator, decl: AsyncFnDecl): ![]u8 {
    if (!decl.is_async) return AsyncAttrError.MissingAsyncKeyword;

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);

    try out.appendSlice(allocator, "#[::core::prelude::v1::test]\n");
    try appendAttrs(&out, allocator, decl.attrs, "");
    try appendVis(&out, allocator, decl.visibility);
    const sig = try std.fmt.allocPrint(allocator, "fn {s}()", .{decl.name});
    defer { unsafe { allocator.free(sig); } }
    try out.appendSlice(allocator, sig);
    try appendRet(&out, allocator, decl.return_type);
    try out.appendSlice(allocator, " {\n    async_std::task::block_on(async ");
    try out.appendSlice(allocator, decl.body);
    try out.appendSlice(allocator, ")\n}");
    return out.toOwnedSlice(allocator);
}

/// Expand `#[async_std::bench]` (mirrors `async_attributes::bench`).
pub fn expandBench(allocator: std.mem.Allocator, decl: AsyncFnDecl): ![]u8 {
    if (!decl.is_async) return AsyncAttrError.MissingAsyncKeyword;
    if (std.mem.trim(u8, decl.inputs, " \t\n\r").len != 0) return AsyncAttrError.BenchCannotTakeArgs;

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);

    try out.appendSlice(allocator, "#[::core::prelude::v1::bench]\n");
    try appendAttrs(&out, allocator, decl.attrs, "");
    try appendVis(&out, allocator, decl.visibility);
    const sig = try std.fmt.allocPrint(allocator, "fn {s}(b: &mut test::Bencher)", .{decl.name});
    defer { unsafe { allocator.free(sig); } }
    try out.appendSlice(allocator, sig);
    try appendRet(&out, allocator, decl.return_type);
    try out.appendSlice(allocator, " {\n    task::block_on(task::spawn(async ");
    try out.appendSlice(allocator, decl.body);
    try out.appendSlice(allocator, "))\n}");
    return out.toOwnedSlice(allocator);
}

/// Format the compile_error! message matching upstream diagnostics.
pub fn compileErrorMessage(err_code: AsyncAttrError): []const u8 {
    return switch (err_code) {
        AsyncAttrError.OnlyMainAllowed => "only the main function can be tagged with #[async_std::main]",
        AsyncAttrError.MissingAsyncKeyword => "the async keyword is missing from the function declaration",
        AsyncAttrError.BenchCannotTakeArgs => "async benchmarks don't take any arguments",
        AsyncAttrError.OutOfMemory => "out of memory",
    };
}

fn appendVis(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, vis: []const u8): !void {
    if (vis.len > 0) {
        try out.appendSlice(alloc, vis);
        try out.append(alloc, ' ');
    }
}

fn appendRet(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, ret: []const u8): !void {
    if (ret.len > 0) {
        try out.appendSlice(alloc, " -> ");
        try out.appendSlice(alloc, ret);
    }
}

fn appendAttrs(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, attrs: []const []const u8, indent: []const u8): !void {
    let i: usize = 0;
    while (i < attrs.len) {
        try out.appendSlice(alloc, indent);
        try out.appendSlice(alloc, attrs[i]);
        try out.append(alloc, '\n');
        i += 1;
    }
}
