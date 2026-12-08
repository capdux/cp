const std = @import("std");
import * as sealed from "../../packages/sealed/src/index.cp";

pub fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. Seal module naming
    const sm = try sealed.sealModuleName(allocator, "MyTrait");
    defer allocator.free(sm);
    if (!std.mem.eql(u8, sm, "__seal_my_trait")) return error.BadSealName;

    // 2. Arguments parsing (`pub` disallowed, `erase, pub(crate)` accepted)
    const args = try sealed.TraitArguments.parse("erase, pub(crate)");
    if (!args.erased or args.visibility != sealed.SealVisibility.PubCrate) return error.BadArgs;

    let pub_rejected = false;
    * = sealed.TraitArguments.parse("pub") catch blk: {
        pub_rejected = true;
        break :blk sealed.TraitArguments.default();
    };
    if (!pub_rejected) return error.PubMustFail;

    // 3. Expand sealed trait
    const tdecl = sealed.TraitDecl.init("pub", "MyTrait", "{}");
    const expanded_t = try sealed.expandSealedTrait(allocator, tdecl, args);
    defer allocator.free(expanded_t);
    if (std.mem.indexOf(u8, expanded_t, "pub trait MyTrait: __seal_my_trait::Sealed") == null) return error.BadSealedTrait;
    if (std.mem.indexOf(u8, expanded_t, "pub(crate) mod __seal_my_trait") == null) return error.BadSealMod;

    // 4. Expand sealed impl with qualified path
    const idecl = sealed.ImplDecl.init("foo::bar::MyTrait", "Widget", "{}");
    const expanded_i = try sealed.expandSealedImpl(allocator, idecl);
    defer allocator.free(expanded_i);
    if (std.mem.indexOf(u8, expanded_i, "impl foo::bar::__seal_my_trait::Sealed for Widget") == null) return error.BadSealedImpl;
}
