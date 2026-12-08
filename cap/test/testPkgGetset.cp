const std = @import("std");
import * as gs from "../../packages/getset/src/index.cp";

pub fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. Parse #[getset(...)] attribute string
    let parsed = try gs.parseGetsetAttr(allocator, "get = \"pub with_prefix\", set = \"pub\", get_mut = \"pub(crate)\"");
    defer parsed.deinit(allocator);
    if (parsed.items.len != 3) return error.BadAttrCount;
    if (!parsed.items[0].with_prefix or !gs.isPublicVisibility(parsed.items[0].visibility)) return error.BadGetParam;

    // 2. Build StructSpec and generate all impl blocks
    const p_copy = gs.pubCopySetWithParams();
    const p_clone = gs.pubCloneMutParams();
    const fields: [3]gs.FieldSpec = .{
        gs.FieldSpec.init("name", "String", parsed.items).withDoc("User display name"),
        gs.FieldSpec.init("age", "u32", &p_copy),
        gs.FieldSpec.init("tag", "Arc<str>", &p_clone),
    };
    const spec = gs.StructSpec.init("User", &fields);
    try gs.validateStructSpec(spec);

    if (gs.countGeneratedMethods(spec) != 8) return error.BadMethodCount;

    const getters_impl = try gs.deriveGetters(allocator, spec);
    defer allocator.free(getters_impl);
    if (std.mem.indexOf(u8, getters_impl, "pub fn get_name(&self) -> &String") == null) return error.MissingPrefixedGetter;

    const setters_impl = try gs.deriveSetters(allocator, spec);
    defer allocator.free(setters_impl);
    if (std.mem.indexOf(u8, setters_impl, "pub fn set_age(&mut self, val: u32) -> &mut Self") == null) return error.MissingSetter;

    const with_impl = try gs.deriveWithSetters(allocator, spec);
    defer allocator.free(with_impl);
    if (std.mem.indexOf(u8, with_impl, "pub fn with_age(mut self, val: u32) -> Self") == null) return error.MissingWithSetter;

    const clone_impl = try gs.deriveCloneGetters(allocator, spec);
    defer allocator.free(clone_impl);
    if (std.mem.indexOf(u8, clone_impl, "self.tag.clone()") == null) return error.MissingCloneGetter;

    const cp_methods = try gs.generateCpMethods(allocator, spec);
    defer allocator.free(cp_methods);
    if (std.mem.indexOf(u8, cp_methods, "pub fn set_age(*_, val: u32)") == null) return error.MissingCpSetter;
}
