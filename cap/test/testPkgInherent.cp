const std = @import("std");
import * as inh from "../../packages/inherent/src/index.cp";

pub fn main(): !void {
    const allocator = std.heap.page_allocator;

    try inh.validateEmptyArgs("   ");
    const params: [1]inh.MethodParam = .{inh.MethodParam.init("x", "i32")};
    const no_params = params[0..0];
    const methods: [2]inh.TraitMethod = .{
        inh.TraitMethod.init("pub", "compute", inh.ReceiverKind.Ref, &params, "i32", "{ x + 1 }"),
        inh.TraitMethod.init("pub", "fetch", inh.ReceiverKind.Value, no_params, "u64", "{ 42 }").withAsync(true),
    };
    const decl = inh.TraitImpl.init("MyTrait", "MyStruct", &methods);
    const expanded = try inh.expandInherent(allocator, decl);
    defer allocator.free(expanded);

    if (std.mem.indexOf(u8, expanded, "impl MyStruct {") == null) return error.MissingInherentImpl;
    if (std.mem.indexOf(u8, expanded, "<Self as MyTrait>::compute(self, x)") == null) return error.MissingForward;
    if (std.mem.indexOf(u8, expanded, "<Self as MyTrait>::fetch(self).await") == null) return error.MissingAsyncForward;
    if (std.mem.indexOf(u8, expanded, "impl MyTrait for MyStruct {") == null) return error.MissingTraitImpl;
}
