const std = @import("std");
import * as inst from "../../packages/instability/src/index.cp";

pub fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. UnstableAttribute feature flag & expansion
    const u_def = inst.UnstableAttribute.default();
    const f_def = try u_def.featureFlag(allocator);
    defer allocator.free(f_def);
    if (!std.mem.eql(u8, f_def, "unstable")) return error.BadDefaultFlag;

    const parsed_u = try inst.parseAttributeArgs("feature = \"experimental\", issue = \"#123\"");
    const u_attr = parsed_u.toUnstable();
    const f_exp = try u_attr.featureFlag(allocator);
    defer allocator.free(f_exp);
    if (!std.mem.eql(u8, f_exp, "unstable-experimental")) return error.BadCustomFlag;

    const fields: [2]inst.ChildField = .{
        inst.ChildField.init("x", "i32", inst.Visibility.Public),
        inst.ChildField.init("secret", "u8", inst.Visibility.Inherited),
    };
    const pub_struct = inst.ItemDecl.init(inst.ItemKind.Struct, inst.Visibility.Public, "Widget", "").withFields(&fields);
    const expanded_u = try u_attr.expand(allocator, pub_struct);
    defer allocator.free(expanded_u);
    if (std.mem.indexOf(u8, expanded_u, "#[cfg(any(doc, feature = \"unstable-experimental\"))]") == null) return error.MissingCfgGate;
    if (std.mem.indexOf(u8, expanded_u, "pub(crate) struct Widget") == null) return error.MissingCrateFallback;
    if (std.mem.indexOf(u8, expanded_u, "pub(crate) x: i32") == null) return error.MissingFieldDowngrade;
    if (std.mem.indexOf(u8, expanded_u, "#[allow(dead_code)]") == null) return error.MissingAllowLint;

    // 2. Non-public item untouched
    const priv_fn = inst.ItemDecl.init(inst.ItemKind.Fn, inst.Visibility.Inherited, "helper", "() {}");
    const expanded_priv = try u_attr.expand(allocator, priv_fn);
    defer allocator.free(expanded_priv);
    if (!std.mem.eql(u8, expanded_priv, "fn helper () {}")) return error.BadPrivItem;

    // 3. StableAttribute since="v1.2.0" strips leading 'v'
    const parsed_s = try inst.parseAttributeArgs("since = \"v1.2.0\", issue = \"#456\"");
    const s_attr = parsed_s.toStable();
    const pub_fn = inst.ItemDecl.init(inst.ItemKind.Fn, inst.Visibility.Public, "stable_fn", "() {}");
    const expanded_s = try s_attr.expand(allocator, pub_fn);
    defer allocator.free(expanded_s);
    if (std.mem.indexOf(u8, expanded_s, "This API was stabilized in version 1.2.0.") == null) return error.BadStableSince;
    if (std.mem.indexOf(u8, expanded_s, "The tracking issue is: `#456`.") == null) return error.BadStableIssue;

    // 4. Impl block expansion has no pub(crate) fallback
    const impl_item = inst.ItemDecl.init(inst.ItemKind.Impl, inst.Visibility.Inherited, "Default for Widget", "{}");
    const expanded_impl = try u_attr.expand(allocator, impl_item);
    defer allocator.free(expanded_impl);
    if (std.mem.indexOf(u8, expanded_impl, "pub(crate)") != null) return error.UnexpectedCrateOnImpl;
}
