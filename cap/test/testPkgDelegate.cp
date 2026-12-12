const std = @import("std");
import * as del from "../../packages/delegate/src/index.cp";

fn main(): !void {
    const allocator = std.heap.page_allocator;

    const empty_attrs_backing: [1][]const u8 = .{""};
    const empty_attrs: []const []const u8 = empty_attrs_backing[0..0];

    // 1. Simple method delegation with #[call(push)], #[into], #[unwrap], #[expr(...)]
    const m1_attrs: [1][]const u8 = .{"call(push)"};
    const m1_inputs: [2]del.DelegatedInput = .{
        del.DelegatedInput.receiver("&mut self"),
        del.DelegatedInput.param("value", "u32"),
    };
    const m2_attrs: [2][]const u8 = .{ "unwrap", "into(u64)" };
    const m2_inputs: [2]del.DelegatedInput = .{
        del.DelegatedInput.receiver("&self"),
        del.DelegatedInput.paramWithModifier("x", "Wrapper", .Into),
    };
    const m3_attrs: [2][]const u8 = .{ "call(get)", "expr(*$.unwrap())" };
    const m3_inputs: [2]del.DelegatedInput = .{
        del.DelegatedInput.receiver("&self"),
        del.DelegatedInput.bracketedArg("self.idx"),
    };
    const methods: [3]del.DelegatedMethod = .{
        .{
            .attrs = &m1_attrs,
            .visibility = "pub",
            .is_const = false,
            .is_async = false,
            .is_unsafe = false,
            .ident = "add",
            .generics = "",
            .inputs = &m1_inputs,
            .return_type = "",
            .where_clause = "",
        },
        .{
            .attrs = &m2_attrs,
            .visibility = "pub",
            .is_const = false,
            .is_async = true,
            .is_unsafe = false,
            .ident = "fetch",
            .generics = "<'a, T: Clone>",
            .inputs = &m2_inputs,
            .return_type = "u64",
            .where_clause = "",
        },
        .{
            .attrs = &m3_attrs,
            .visibility = "",
            .is_const = false,
            .is_async = false,
            .is_unsafe = false,
            .ident = "current",
            .generics = "",
            .inputs = &m3_inputs,
            .return_type = "u8",
            .where_clause = "",
        },
    };
    const segs: [1]del.DelegatedSegment = .{
        .{
            .attrs = empty_attrs,
            .target = del.TargetExpr.simple("self.inner"),
            .methods = &methods,
        },
    };

    const out = try del.delegate(allocator, &segs);
    defer allocator.free(out);

    if (std.mem.indexOf(u8, out, "pub fn add(&mut self, value: u32) {\n    self.inner.push(value);\n}") == null) {
        return error.MissingAdd;
    }
    if (std.mem.indexOf(u8, out, "::core::convert::Into::<u64>::into(self.inner.fetch::<T>(x.into()).await.unwrap())") == null) {
        return error.MissingAsyncIntoUnwrap;
    }
    if (std.mem.indexOf(u8, out, "*self.inner.get(self.idx).unwrap()") == null) {
        return error.MissingExprTemplate;
    }

    // 2. Match enum delegation + #[const(WithConst::TOTO)]
    const arms: [2]del.MatchArm = .{
        .{ .pattern = "Self::A(a)", .body = "a" },
        .{ .pattern = "Self::B(b)", .body = "b" },
    };
    const c_attrs: [1][]const u8 = .{"const(WithConst::TOTO)"};
    const c_inputs: [1]del.DelegatedInput = .{del.DelegatedInput.receiver("&self")};
    const c_methods: [1]del.DelegatedMethod = .{.{
        .attrs = &c_attrs,
        .visibility = "",
        .is_const = false,
        .is_async = false,
        .is_unsafe = false,
        .ident = "get_toto",
        .generics = "",
        .inputs = &c_inputs,
        .return_type = "u8",
        .where_clause = "",
    }};
    const match_segs: [1]del.DelegatedSegment = .{.{
        .attrs = empty_attrs,
        .target = del.TargetExpr.matchExpr("self", &arms),
        .methods = &c_methods,
    }};
    const m_out = try del.delegate(allocator, &match_segs);
    defer allocator.free(m_out);
    if (std.mem.indexOf(u8, m_out, "Self::A(a) => { const fn get_const<T: WithConst>") == null) {
        return error.MissingMatchConst;
    }

    // 3. Deprecated `target` keyword & `#[try_into(unwrap)]` rejected
    try std.testing.expectError(del.DelegateError.DeprecatedTargetKeyword, del.validateSegmentKeyword("target self.inner"));
    const bad_ti: [1][]const u8 = .{"try_into(unwrap)"};
    try std.testing.expectError(del.DelegateError.TryIntoUnwrapDeprecated, del.parseMethodAttributes(allocator, &bad_ti));

    // 4. End-to-end text-level parser + closure target
    const src =
        \\to |k: u32| self.content(k) {
        \\    #[call(compute)]
        \\    pub fn run(&self, [ self.base ], #[as_ref] name: String) -> u32;
        \\}
    ;
    const src_out = try del.delegateFromSource(allocator, src);
    defer allocator.free(src_out);
    if (std.mem.indexOf(u8, src_out, "pub fn run(&self, k: u32, name: String) -> u32") == null) {
        return error.MissingParsedClosureSig;
    }
    if (std.mem.indexOf(u8, src_out, "self.content(k).compute(self.base, name.as_ref())") == null) {
        return error.MissingParsedClosureBody;
    }

    std.debug.print("testPkgDelegate: PASS\n", .{});
}
