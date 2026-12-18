// Comprehensive E2E test for CP @[...] derive macros across struct, unit enum, tagged enum, and class.
import { print } from "cap:io";

@[Copy, Clone, PartialEq, Eq, Comparable, Hash, Debug, Default, ToString, Json]
pub enum Mode {
    Auto,
    Fixed,
    Stretch,
}

@[Copy, Clone, PartialEq, Eq, Comparable, Hash, Debug, Default, ToString, Json]
pub enum Dim {
    Auto,
    Length(f32),
    Percent(f32),
}

@[Copy, Clone, PartialEq, Eq, Comparable, Hash, Debug, Default, ToString]
pub struct InnerPt {
    pub x: f32 = 1.5;
    pub y: f32 = 2.5;
}

@[Copy, Clone, PartialEq, Eq, Comparable, Hash, Debug, Default, ToString, Json]
pub struct LayoutBox {
    pub const ZERO_TAG: u32 = 0;
    pub width: f32 = 0.0;
    pub visible: bool = true;
    pub opt_val: f32? = null;
    pub mode: Mode = .Auto;
    pub dim: Dim = Dim.Auto;
    pub pt: InnerPt;
}

@[Clone, PartialEq, Comparable, Hash, Debug, Default, ToString, Json]
pub class HeapItem {
    pub id: i32;
    pub label: string;
}

fn assertTrue(cond: bool, msg: string)! {
    if (!cond) {
        std.debug.print("ASSERT FAILED: {s}\n", .{msg});
        return error.AssertionFailed;
    }
}

fn main()! {
    // 1. Unit enum
    const m0 = Mode.default();
    try assertTrue(m0 == .Auto, "Mode.default == Auto");
    try assertTrue(m0.clone() == .Auto, "Mode.clone");
    try assertTrue(m0.eq(.Auto), "Mode.eq true");
    try assertTrue(!m0.eq(.Fixed), "Mode.eq false");
    try assertTrue(m0.cmp(.Fixed) < 0, "Mode.cmp < 0");
    try assertTrue(Mode.Stretch.cmp(.Fixed) > 0, "Mode.cmp > 0");
    try assertTrue(m0.hash() != Mode.Fixed.hash(), "Mode.hash distinct");
    try assertTrue(std.mem.eql(u8, m0.toString(), "Auto"), "Mode.toString");
    try assertTrue(std.mem.eql(u8, m0.fmt_debug(), "Auto"), "Mode.fmt_debug");
    try assertTrue(std.mem.eql(u8, m0.toJson(), "\"Auto\""), "Mode.toJson");

    // 2. Tagged enum (with f32 payload)
    const d0 = Dim.default();
    const d1 = Dim{ Length: 12.5 };
    const d2 = Dim{ Length: 12.5 };
    const d3 = Dim{ Length: 20.0 };
    try assertTrue(d0.eq(.Auto), "Dim.default == Auto");
    try assertTrue(d1.clone().eq(d2), "Dim.clone + eq");
    try assertTrue(!d1.eq(d3), "Dim.eq payload diff");
    try assertTrue(d1.cmp(d3) < 0, "Dim.cmp payload < 0");
    try assertTrue(d1.hash() == d2.hash(), "Dim.hash deterministic");
    try assertTrue(d1.hash() != d3.hash(), "Dim.hash payload distinct");
    try assertTrue(std.mem.eql(u8, d1.toString(), "Length"), "Dim.toString");
    try assertTrue(std.mem.eql(u8, d1.fmt_debug(), "Length"), "Dim.fmt_debug");
    try assertTrue(std.mem.eql(u8, d1.toJson(), "\"Length\""), "Dim.toJson");
    try assertTrue(std.mem.eql(u8, d0.toString(), "Auto"), "Dim.default toString");

    // 3. Value struct with f32, bool, optional, nested struct, unit enum, tagged enum, static const
    const b0 = LayoutBox.default();
    try assertTrue(b0.width == 0.0, "LayoutBox.default width");
    try assertTrue(b0.visible == true, "LayoutBox.default visible");
    try assertTrue(b0.opt_val == null, "LayoutBox.default opt_val");
    try assertTrue(b0.mode == .Auto, "LayoutBox.default mode");
    try assertTrue(b0.pt.x == 1.5 && b0.pt.y == 2.5, "LayoutBox.default nested InnerPt.default");

    const b1 = LayoutBox{
        width: 100.0,
        visible: false,
        opt_val: 42.0,
        mode: .Fixed,
        dim: Dim{ Percent: 50.0 },
        pt: InnerPt{ x: 3.0, y: 4.0 },
    };
    const b1c = b1.clone();
    try assertTrue(b1.eq(b1c), "LayoutBox.clone + eq");
    try assertTrue(!b1.eq(b0), "LayoutBox.eq false");
    try assertTrue(b0.cmp(b1) < 0, "LayoutBox.cmp");
    try assertTrue(b1.hash() == b1c.hash(), "LayoutBox.hash deterministic");
    try assertTrue(b1.hash() != b0.hash(), "LayoutBox.hash distinct");
    try assertTrue(b1.toString().len > 0, "LayoutBox.toString");
    try assertTrue(b1.fmt_debug().len > 0, "LayoutBox.fmt_debug");
    try assertTrue(b1.toJson().len > 0, "LayoutBox.toJson");

    // 4. Heap class
    const h0 = HeapItem.default();
    try assertTrue(h0.id == 0, "HeapItem.default id");
    const h1 = new HeapItem(7, "alpha");
    const h2 = h1.clone();
    try assertTrue(h1.eq(h2), "HeapItem.clone + eq");
    try assertTrue(h0.cmp(h1) < 0, "HeapItem.cmp");
    try assertTrue(h1.hash() == h2.hash(), "HeapItem.hash");
    try assertTrue(std.mem.eql(u8, h1.toJson(), "{\"id\":7,\"label\":\"alpha\"}"), "HeapItem.toJson");

    print("testDeriveMacrosDeep: ALL DERIVE MACRO SUITES PASSED");
}
