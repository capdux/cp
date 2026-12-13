// Unit tests for packages/impl-more (crates.io/impl-more@0.3.11)
const std = @import("std");
import {
    AsRefSpec,
    DerefSpec,
    DisplayVariant,
    EnumFromVariant,
    ErrorVariant,
    ExpansionBuffer,
    FieldSelector,
    FmtTrait,
    FromNewtypeSpec,
    FromStrArm,
    GenericParam,
    IterForwardSpec,
    TypeSpec,
    expandSimpleInvocation,
    genAsRefBundle,
    genDerefBundle,
    genDisplayEnum,
    genErrorEnum,
    genForwardAllFmt,
    genForwardFromStr,
    genForwardIteratorBundle,
    genFromEnumVariants,
    genFromNewtype,
    genFromStrEnum,
    genIntoInner,
    parseSimpleInvocation,
} from "../../packages/impl-more/src/index.cp";

pub fn main(): !void {
    const allocator = std.heap.page_allocator;

    const gen_t: [1]GenericParam = .{GenericParam.typeParam("T", "Clone")};
    const wrapper_ty = TypeSpec.withGenerics("MyBox", &gen_t);

    // 1. AsRef + AsMut
    const as_ref_code = try genAsRefBundle(allocator, AsRefSpec.direct(wrapper_ty, FieldSelector.index(0), "T").withAsMut());
    defer allocator.free(as_ref_code);
    try std.testing.expect(std.mem.indexOf(u8, as_ref_code, "AsRef<T>") != null);
    try std.testing.expect(std.mem.indexOf(u8, as_ref_code, "AsMut<T>") != null);

    // 2. Deref + DerefMut
    const deref_code = try genDerefBundle(allocator, DerefSpec.forwarded(TypeSpec.simple("MyStr"), FieldSelector.index(0), "str").withMut());
    defer allocator.free(deref_code);
    try std.testing.expect(std.mem.indexOf(u8, deref_code, "type Target = str;") != null);
    try std.testing.expect(std.mem.indexOf(u8, deref_code, "DerefMut::deref_mut") != null);

    // 3. From + Into + Enum From
    const from_code = try genFromNewtype(allocator, .{ .target = TypeSpec.simple("UserId"), .source_type = "u64" });
    defer allocator.free(from_code);
    try std.testing.expect(std.mem.indexOf(u8, from_code, "Self(val)") != null);

    const into_code = try genIntoInner(allocator, TypeSpec.simple("UserId"), FieldSelector.index(0), "u64");
    defer allocator.free(into_code);
    try std.testing.expect(std.mem.indexOf(u8, into_code, "val.0") != null);

    const evs: [2]EnumFromVariant = .{
        .{ .variant_name = "Io", .source_type = "std::io::Error" },
        .{ .variant_name = "Utf8", .source_type = "std::str::Utf8Error" },
    };
    const enum_from_code = try genFromEnumVariants(allocator, TypeSpec.simple("AppError"), &evs);
    defer allocator.free(enum_from_code);
    try std.testing.expect(std.mem.indexOf(u8, enum_from_code, "Self::Io(val)") != null);

    // 4. Display enum + forward_fmt
    const dvars: [2]DisplayVariant = .{
        DisplayVariant.unit("NotFound", "resource not found"),
        DisplayVariant.transparent("Io"),
    };
    const disp_code = try genDisplayEnum(allocator, TypeSpec.simple("AppError"), &dvars);
    defer allocator.free(disp_code);
    try std.testing.expect(std.mem.indexOf(u8, disp_code, "f.write_str(\"resource not found\")") != null);

    const all_fmt = try genForwardAllFmt(allocator, TypeSpec.simple("HexNum"), FieldSelector.index(0));
    defer allocator.free(all_fmt);
    try std.testing.expect(std.mem.indexOf(u8, all_fmt, "::core::fmt::LowerHex") != null);
    try std.testing.expect(std.mem.indexOf(u8, all_fmt, "::core::fmt::Pointer") != null);

    // 5. Error enum + FromStr enum
    const err_vars: [2]ErrorVariant = .{
        ErrorVariant.leaf("NotFound"),
        ErrorVariant.wrapping("Io"),
    };
    const err_code = try genErrorEnum(allocator, TypeSpec.simple("AppError"), &err_vars, false);
    defer allocator.free(err_code);
    try std.testing.expect(std.mem.indexOf(u8, err_code, "Option::Some(err)") != null);

    const arms: [2]FromStrArm = .{
        .{ .literal = "get", .variant_name = "Get" },
        .{ .literal = "post", .variant_name = "Post" },
    };
    const fs_code = try genFromStrEnum(allocator, TypeSpec.simple("Method"), "ParseErr", "ParseErr", &arms, true);
    defer allocator.free(fs_code);
    try std.testing.expect(std.mem.indexOf(u8, fs_code, "eq_ignore_ascii_case(\"get\")") != null);

    const fwd_fs = try genForwardFromStr(allocator, TypeSpec.simple("Port"), "u16", null);
    defer allocator.free(fwd_fs);
    try std.testing.expect(std.mem.indexOf(u8, fwd_fs, "FromStr>::Err") != null);

    // 6. Iterator bundle + macro engine
    const iter_code = try genForwardIteratorBundle(allocator, .{
        .ty = TypeSpec.simple("MyIter"),
        .field = FieldSelector.field("inner"),
        .item_type = "u8",
        .include_double_ended = true,
        .include_exact_size = true,
        .include_fused = true,
    });
    defer allocator.free(iter_code);
    try std.testing.expect(std.mem.indexOf(u8, iter_code, "DoubleEndedIterator") != null);
    try std.testing.expect(std.mem.indexOf(u8, iter_code, "ExactSizeIterator") != null);
    try std.testing.expect(std.mem.indexOf(u8, iter_code, "FusedIterator") != null);

    let inv = try parseSimpleInvocation(allocator, "forward_deref_and_deref_mut!(MyVec.inner => [u8])");
    defer inv.deinit(allocator);
    let buf = ExpansionBuffer.init();
    defer buf.deinit(allocator);
    try buf.pushOwned(allocator, try expandSimpleInvocation(allocator, &inv));
    const joined = try buf.joinAll(allocator);
    defer allocator.free(joined);
    try std.testing.expect(std.mem.indexOf(u8, joined, "self.inner") != null);

    std.debug.print("testPkgImplMore: PASS\n", .{});
}
