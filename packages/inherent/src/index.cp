// Source: crates.io/inherent@1.0.14 (https://github.com/dtolnay/inherent, MIT OR Apache-2.0) | Upstream LOC: 352 -> CP LOC: 304 (86.4%)
// Expands `#[inherent] impl Trait for Type { ... }` into forwarding inherent methods on `impl Type` plus stripped trait impl.

const std = @import("std");

pub const InherentError = error{
    UnexpectedAttributeArgs,
    MissingTraitPath,
    EmptyMethodName,
    OutOfMemory,
};

/// Receiver form of a trait method (`self`, `&self`, `&mut self`, or associated function with no receiver).
pub enum ReceiverKind {
    None,
    Value,
    Ref,
    RefMut,

    pub fn signatureSyntax(): []const u8 {
        return switch (_) {
            .None => "",
            .Value => "self",
            .Ref => "&self",
            .RefMut => "&mut self",
        };
    }

    pub fn forwardArg(): []const u8 {
        return switch (_) {
            .None => "",
            .Value, .Ref, .RefMut => "self",
        };
    }
}

/// Non-receiver parameter descriptor for a trait method.
pub struct MethodParam {
    pub name: []const u8,
    pub ty: []const u8,

    pub static fn init(name: []const u8, ty: []const u8): MethodParam {
        return MethodParam{ .name = name, .ty = ty };
    }
}

/// Method inside `#[inherent] impl Trait for SelfType`.
pub struct TraitMethod {
    pub visibility: []const u8,
    pub is_async: bool,
    pub is_unsafe: bool,
    pub is_const: bool,
    pub name: []const u8,
    pub generics: []const u8,
    pub receiver: ReceiverKind,
    pub params: []const MethodParam,
    pub return_type: []const u8,
    pub body: []const u8,
    pub doc: ([]const u8)?,

    pub static fn init(
        visibility: []const u8,
        name: []const u8,
        receiver: ReceiverKind,
        params: []const MethodParam,
        return_type: []const u8,
        body: []const u8,
    ): TraitMethod {
        return TraitMethod{
            .visibility = visibility,
            .is_async = false,
            .is_unsafe = false,
            .is_const = false,
            .name = name,
            .generics = "",
            .receiver = receiver,
            .params = params,
            .return_type = return_type,
            .body = body,
            .doc = null,
        };
    }

    pub fn withAsync(flag: bool): TraitMethod {
        return TraitMethod{
            .visibility = _.visibility,
            .is_async = flag,
            .is_unsafe = _.is_unsafe,
            .is_const = _.is_const,
            .name = _.name,
            .generics = _.generics,
            .receiver = _.receiver,
            .params = _.params,
            .return_type = _.return_type,
            .body = _.body,
            .doc = _.doc,
        };
    }

    pub fn withDoc(doc_str: []const u8): TraitMethod {
        return TraitMethod{
            .visibility = _.visibility,
            .is_async = _.is_async,
            .is_unsafe = _.is_unsafe,
            .is_const = _.is_const,
            .name = _.name,
            .generics = _.generics,
            .receiver = _.receiver,
            .params = _.params,
            .return_type = _.return_type,
            .body = _.body,
            .doc = doc_str,
        };
    }
}

/// Full `#[inherent] impl<G> Trait for SelfType where ...` declaration.
pub struct TraitImpl {
    pub generics: []const u8,
    pub trait_path: []const u8,
    pub self_ty: []const u8,
    pub where_clause: []const u8,
    pub methods: []const TraitMethod,

    pub static fn init(trait_path: []const u8, self_ty: []const u8, methods: []const TraitMethod): TraitImpl {
        return TraitImpl{
            .generics = "",
            .trait_path = trait_path,
            .self_ty = self_ty,
            .where_clause = "",
            .methods = methods,
        };
    }

    pub fn withGenerics(generics: []const u8, where_clause: []const u8): TraitImpl {
        return TraitImpl{
            .generics = generics,
            .trait_path = _.trait_path,
            .self_ty = _.self_ty,
            .where_clause = where_clause,
            .methods = _.methods,
        };
    }
}

/// Expand `#[inherent]` on `trait_impl`, producing:
/// 1. `impl<G> SelfType` with forwarding methods `<Self as Trait>::method(args...)` (with visibility preserved);
/// 2. `impl<G> Trait for SelfType` with visibility qualifiers stripped from trait items.
pub fn expandInherent(allocator: std.mem.Allocator, trait_impl: TraitImpl): ![]u8 {
    if (trait_impl.trait_path.len == 0) return InherentError.MissingTraitPath;

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);

    // 1. Inherent impl block forwarding to `<Self as Trait>::method(...)`
    const inh_hdr = try formatImplHeader(allocator, trait_impl.generics, null, trait_impl.self_ty, trait_impl.where_clause);
    defer allocator.free(inh_hdr);
    try out.appendSlice(allocator, inh_hdr);
    try out.appendSlice(allocator, " {\n");

    let i: usize = 0;
    while (i < trait_impl.methods.len) {
        const m = trait_impl.methods[i];
        if (m.name.len == 0) return InherentError.EmptyMethodName;
        const fwd = try formatForwardingMethod(allocator, trait_impl.trait_path, m);
        defer allocator.free(fwd);
        try out.appendSlice(allocator, fwd);
        try out.append(allocator, '\n');
        i += 1;
    }
    try out.appendSlice(allocator, "}\n\n");

    // 2. Clean trait impl block with visibility stripped from methods
    const tr_hdr = try formatImplHeader(allocator, trait_impl.generics, trait_impl.trait_path, trait_impl.self_ty, trait_impl.where_clause);
    defer allocator.free(tr_hdr);
    try out.appendSlice(allocator, tr_hdr);
    try out.appendSlice(allocator, " {\n");

    let j: usize = 0;
    while (j < trait_impl.methods.len) {
        const tm = try formatTraitImplMethod(allocator, trait_impl.methods[j]);
        defer allocator.free(tm);
        try out.appendSlice(allocator, tm);
        try out.append(allocator, '\n');
        j += 1;
    }
    try out.append(allocator, '}');
    return out.toOwnedSlice(allocator);
}

/// Format a forwarding inherent method (`pub fn f(self, x: i32) -> i32 { <Self as Trait>::f(self, x) }`).
pub fn formatForwardingMethod(allocator: std.mem.Allocator, trait_path: []const u8, m: TraitMethod): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);

    if (doc := m.doc) {
        const d = try std.fmt.allocPrint(allocator, "    /// {s}\n", .{doc});
        defer allocator.free(d);
        try out.appendSlice(allocator, d);
    }

    try out.appendSlice(allocator, "    #[allow(dead_code)]\n    ");
    if (m.visibility.len > 0) {
        try out.appendSlice(allocator, m.visibility);
        try out.append(allocator, ' ');
    }
    try appendMethodSignature(allocator, &out, m);
    try out.appendSlice(allocator, " {\n        <Self as ");
    try out.appendSlice(allocator, trait_path);
    try out.appendSlice(allocator, ">::");
    try out.appendSlice(allocator, m.name);
    try out.append(allocator, '(');

    let arg_count: usize = 0;
    const recv_arg = m.receiver.forwardArg();
    if (recv_arg.len > 0) {
        try out.appendSlice(allocator, recv_arg);
        arg_count += 1;
    }
    let i: usize = 0;
    while (i < m.params.len) {
        if (arg_count > 0) try out.appendSlice(allocator, ", ");
        try out.appendSlice(allocator, m.params[i].name);
        arg_count += 1;
        i += 1;
    }
    try out.append(allocator, ')');
    if (m.is_async) try out.appendSlice(allocator, ".await");
    try out.appendSlice(allocator, "\n    }");
    return out.toOwnedSlice(allocator);
}

/// Format a method inside the emitted `impl Trait for Self` block (visibility removed).
pub fn formatTraitImplMethod(allocator: std.mem.Allocator, m: TraitMethod): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, "    ");
    try appendMethodSignature(allocator, &out, m);
    try out.appendSlice(allocator, " ");
    try out.appendSlice(allocator, m.body);
    return out.toOwnedSlice(allocator);
}

fn appendMethodSignature(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), m: TraitMethod): !void {
    if (m.is_const) try out.appendSlice(allocator, "const ");
    if (m.is_async) try out.appendSlice(allocator, "async ");
    if (m.is_unsafe) try out.appendSlice(allocator, "unsafe ");
    try out.appendSlice(allocator, "fn ");
    try out.appendSlice(allocator, m.name);
    try out.appendSlice(allocator, m.generics);
    try out.append(allocator, '(');

    let pcount: usize = 0;
    const rsig = m.receiver.signatureSyntax();
    if (rsig.len > 0) {
        try out.appendSlice(allocator, rsig);
        pcount += 1;
    }
    let i: usize = 0;
    while (i < m.params.len) {
        if (pcount > 0) try out.appendSlice(allocator, ", ");
        const p = try std.fmt.allocPrint(allocator, "{s}: {s}", .{ m.params[i].name, m.params[i].ty });
        defer allocator.free(p);
        try out.appendSlice(allocator, p);
        pcount += 1;
        i += 1;
    }
    try out.append(allocator, ')');
    if (m.return_type.len > 0) {
        try out.appendSlice(allocator, " -> ");
        try out.appendSlice(allocator, m.return_type);
    }
}

fn formatImplHeader(
    allocator: std.mem.Allocator,
    generics: []const u8,
    trait_path: ([]const u8)?,
    self_ty: []const u8,
    where_clause: []const u8,
): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, "impl");
    try out.appendSlice(allocator, generics);
    try out.append(allocator, ' ');
    if (tp := trait_path) {
        try out.appendSlice(allocator, tp);
        try out.appendSlice(allocator, " for ");
    }
    try out.appendSlice(allocator, self_ty);
    if (where_clause.len > 0) {
        try out.append(allocator, ' ');
        try out.appendSlice(allocator, where_clause);
    }
    return out.toOwnedSlice(allocator);
}

/// Validate that `#[inherent]` received no attribute arguments (mirrors `parse_macro_input!(args as Nothing)`).
pub fn validateEmptyArgs(raw_args: []const u8): !void {
    if (std.mem.trim(u8, raw_args, " \t\n\r").len != 0) {
        return InherentError.UnexpectedAttributeArgs;
    }
}
