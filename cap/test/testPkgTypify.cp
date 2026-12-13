// cap/test/testPkgTypify.cp — Test suite for packages/typify (crates.io/typify@0.11.0)

const std = @import("std");
import {
    TYPIFY_VERSION,
    UnknownPolicy,
    TypeSpaceImpl,
    TypifyErrorKind,
    TypifyError,
    CrateVers,
    TypeId,
    TypeSpacePatch,
    TypeSpaceSettings,
    TypeSpace,
    acceptAsIdent,
    importTypes,
} from "../../packages/typify/src/index.cp";

fn assertTrue(cond: bool, msg: []const u8) {
    if (!cond) {
        std.debug.print("FAIL: {s}\n", .{msg});
        std.process.exit(1);
    }
}

pub fn main() {
    assertTrue(std.mem.eql(u8, TYPIFY_VERSION, "0.11.0"), "version");

    let any_v = CrateVers.any();
    assertTrue(any_v.matches(1, 2, 3), "CrateVers.any matches");
    let exact_v = CrateVers.version(0, 11, 0);
    assertTrue(exact_v.matches(0, 11, 0), "CrateVers exact match");
    assertTrue(!exact_v.matches(0, 12, 0), "CrateVers mismatch");

    assertTrue(acceptAsIdent("Veggie"), "valid ident");
    assertTrue(acceptAsIdent("_foo_123"), "valid underscore ident");
    assertTrue(!acceptAsIdent("123abc"), "digit start invalid");
    assertTrue(!acceptAsIdent(""), "empty invalid");

    let err_obj = TypifyError.init(TypifyErrorKind.InvalidSchema, "bad schema");
    assertTrue(std.mem.eql(u8, err_obj.message, "bad schema"), "error message");

    let patch = TypeSpacePatch.init();
    * = patch.withRename("Vegetable");
    * = patch.withDerive("JsonSchema");

    let settings = TypeSpaceSettings.init();
    * = settings.withStructBuilder(true);
    * = settings.withUnknownCrates(UnknownPolicy.Deny);
    * = settings.withDerive("Serialize");
    * = settings.withPatch("Veggie", patch);

    let ts = TypeSpace.init(settings);
    let id1 = ts.addType("Veggie", "object");
    let id2 = ts.addType("Ipv6Cidr", "string");
    assertTrue(!id1.equals(id2), "distinct TypeIds");

    let view = ts.toTypespace();
    assertTrue(view.typeCount() == 2, "two types in view");
    assertTrue(view.has_builder, "builder enabled");
    assertTrue(view.findByName("Vegetable") != null, "patched rename applied");
    assertTrue(view.findByName("Ipv6Cidr") != null, "unpatched name preserved");

    let ts2 = importTypes("example.json", true);
    assertTrue(ts2.toTypespace().typeCount() == 1, "importTypes adds root");

    let impl_kind = TypeSpaceImpl.Serialize;
    assertTrue(impl_kind == TypeSpaceImpl.Serialize, "TypeSpaceImpl enum");

    std.debug.print("PASS testPkgTypify (all assertions succeeded)\n", .{});
}
