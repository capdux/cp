// Regression test for Batch 96a:
// @[ToString], @[Debug], @[Json] (and companion derive macros) on pure enum,
// tagged enum with primitive/struct/string payloads, value struct, and ref class.
import { print } from "cap:io";

@[Copy, Clone, PartialEq, Eq, Comparable, Hash, Debug, Default, ToString, Json]
pub enum Align {
    Start,
    Center,
    End,
}

@[Copy, Clone, PartialEq, Eq, Comparable, Hash, Debug, Default, ToString, Json]
pub enum Dim {
    Auto,
    Px(i32),
    Pct(f32),
}

@[Copy, Clone, PartialEq, Eq, Comparable, Hash, Debug, Default, ToString, Json]
pub enum Token {
    Eof,
    Ident(string),
    Pair { key: string, val: i32 },
}

@[Copy, Clone, PartialEq, Eq, Comparable, Hash, Debug, Default, ToString, Json]
pub struct StyleSpec {
    pub align: Align = .Start;
    pub width: Dim = Dim.Auto;
    pub token: Token = Token.Eof;
    pub z_index: i32 = 1;
}

@[Clone, PartialEq, Comparable, Hash, Debug, Default, ToString, Json]
pub class NodeBox {
    pub id: i32;
    pub name: string;
}

fn assertTrue(cond: bool, msg: string)! {
    if (!cond) {
        std.debug.print("ASSERT FAILED: {s}\n", .{msg});
        return error.AssertionFailed;
    }
}

fn inspectDimPtr(d: &Dim): string {
    return d.toString();
}

fn main()! {
    // 1. Pure unit enum
    const a0 = Align.default();
    try assertTrue(a0 == .Start, "Align.default");
    try assertTrue(std.mem.eql(u8, a0.toString(), "Start"), "Align.toString");
    try assertTrue(std.mem.eql(u8, a0.fmt_debug(), "Start"), "Align.fmt_debug");
    try assertTrue(std.mem.eql(u8, a0.toJson(), "\"Start\""), "Align.toJson");
    try assertTrue(std.mem.eql(u8, Align.Center.toString(), "Center"), "Align.Center.toString");

    // 2. Tagged enum with numeric payloads
    const d0 = Dim.default();
    const d1 = Dim{ Px: 120 };
    const d2 = Dim{ Pct: 50.0 };
    try assertTrue(d0.eq(.Auto), "Dim.default eq Auto");
    try assertTrue(std.mem.eql(u8, d0.toString(), "Auto"), "Dim.Auto toString");
    try assertTrue(std.mem.eql(u8, d0.fmt_debug(), "Auto"), "Dim.Auto fmt_debug");
    try assertTrue(std.mem.eql(u8, d0.toJson(), "\"Auto\""), "Dim.Auto toJson");
    try assertTrue(std.mem.eql(u8, d1.toString(), "Px"), "Dim.Px toString");
    try assertTrue(std.mem.eql(u8, d1.fmt_debug(), "Px"), "Dim.Px fmt_debug");
    try assertTrue(std.mem.eql(u8, d1.toJson(), "\"Px\""), "Dim.Px toJson");
    try assertTrue(std.mem.eql(u8, d2.toString(), "Pct"), "Dim.Pct toString");
    try assertTrue(std.mem.eql(u8, inspectDimPtr(&d1), "Px"), "Dim &ptr toString");
    try assertTrue(d1.clone().eq(Dim{ Px: 120 }), "Dim.clone");
    try assertTrue(d1.hash() != d2.hash(), "Dim.hash distinct");

    // 3. Tagged enum with string & struct payloads (self is *const Token even for clone)
    const t0 = Token.default();
    const t1 = Token{ Ident: "hello" };
    const t2 = Token{ Pair: .{ .key = "k", .val = 42 } };
    try assertTrue(std.mem.eql(u8, t0.toString(), "Eof"), "Token.Eof toString");
    try assertTrue(std.mem.eql(u8, t1.toString(), "Ident"), "Token.Ident toString");
    try assertTrue(std.mem.eql(u8, t1.fmt_debug(), "Ident"), "Token.Ident fmt_debug");
    try assertTrue(std.mem.eql(u8, t1.toJson(), "\"Ident\""), "Token.Ident toJson");
    try assertTrue(std.mem.eql(u8, t2.toString(), "Pair"), "Token.Pair toString");
    try assertTrue(std.mem.eql(u8, t2.fmt_debug(), "Pair"), "Token.Pair fmt_debug");
    try assertTrue(std.mem.eql(u8, t2.toJson(), "\"Pair\""), "Token.Pair toJson");
    try assertTrue(t1.clone().eq(Token{ Ident: "hello" }), "Token.Ident clone + eq");
    try assertTrue(t2.clone().eq(Token{ Pair: .{ .key = "k", .val = 42 } }), "Token.Pair clone + eq");

    // 4. Value struct containing pure enum & tagged enums
    const s0 = StyleSpec.default();
    const s1 = StyleSpec{
        align: .End,
        width: d1,
        token: t1,
        z_index: 9,
    };
    try assertTrue(s0.align == .Start, "StyleSpec.default align");
    try assertTrue(s1.clone().eq(s1), "StyleSpec.clone + eq");
    try assertTrue(s1.toString().len > 0, "StyleSpec.toString");
    try assertTrue(s1.fmt_debug().len > 0, "StyleSpec.fmt_debug");
    try assertTrue(s1.toJson().len > 0, "StyleSpec.toJson");

    // 5. Reference class
    const n1 = new NodeBox(7, "root");
    try assertTrue(n1.toString().len > 0, "NodeBox.toString");
    try assertTrue(n1.fmt_debug().len > 0, "NodeBox.fmt_debug");
    try assertTrue(std.mem.eql(u8, n1.toJson(), "{\"id\":7,\"name\":\"root\"}"), "NodeBox.toJson");

    print("testCpcDeriveTaggedEnum: ALL PASSED");
}
