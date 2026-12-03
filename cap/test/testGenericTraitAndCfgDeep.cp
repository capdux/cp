// Comprehensive E2E test for Ticket 787 (derive Clone/Eq/Hash/Debug on ptr-self structs with slices/optionals)
// and Ticket 788 (generic traits, multi-instantiation impl Trait<T> for Target, top-level @if, and @cfg(...)).
import { print } from "cap:io";

pub const FEATURE_GRID: bool = true;
pub const FEATURE_DISABLED: bool = false;

@if (FEATURE_GRID) {
    pub const GRID_ENABLED: bool = true;
} else {
    pub const GRID_ENABLED: bool = false;
}

@if (FEATURE_DISABLED) {
    pub const SHOULD_NOT_EXIST: i32 = 999;
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct WithSliceAndCfg {
    pub name: []const u8 = "default";
    pub opt_val: f32? = null;
    @cfg(FEATURE_GRID)
    pub grid_cols: i32 = 4;
    @cfg(FEATURE_DISABLED)
    pub ghost_field: i32 = 0;
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub enum DisplayMode {
    Block,
    Flex,
    @cfg(FEATURE_GRID)
    Grid,
    @cfg(FEATURE_DISABLED)
    DisabledVariant,
}

pub trait From<T> {
    static fn from(val: T): Self;
}

pub trait Add<Rhs> {
    fn add(rhs: Rhs): Self;
}

pub struct MyVal {
    pub x: i32 = 0;
}

impl From<i32> for MyVal {
    static fn from(val: i32): MyVal {
        return MyVal{ x: val };
    }
}

impl From<f32> for MyVal {
    static fn from(val: f32): MyVal {
        return MyVal{ x: val as i32 };
    }
}

impl Add<MyVal> for MyVal {
    fn add(rhs: MyVal): MyVal {
        return MyVal{ x: _.x + rhs.x };
    }
}

@cfg(FEATURE_DISABLED)
impl From<bool> for MyVal {
    static fn from(val: bool): MyVal {
        return MyVal{ x: if (val) 1 else 0 };
    }
}

fn assertTrue(cond: bool, msg: string)! {
    if (!cond) {
        std.debug.print("ASSERT FAILED: {s}\n", .{msg});
        return error.AssertionFailed;
    }
}

fn main()! {
    // 1. Ticket 787: ptr-self value struct with []const u8 slice + f32? optional + @cfg field
    const a = WithSliceAndCfg{ name: "parley", opt_val: 1.5, grid_cols: 12 };
    const b = a.clone();
    try assertTrue(a.eq(b), "WithSliceAndCfg clone + eq");
    try assertTrue(a.hash() == b.hash(), "WithSliceAndCfg hash");
    try assertTrue(a.toString().len > 0, "WithSliceAndCfg toString");
    try assertTrue(a.fmt_debug().len > 0, "WithSliceAndCfg fmt_debug");
    const d = WithSliceAndCfg.default();
    try assertTrue(d.grid_cols == 4 && d.opt_val == null, "WithSliceAndCfg default");

    // 2. Ticket 788: @if + @cfg on enum variants
    try assertTrue(GRID_ENABLED, "top-level @if GRID_ENABLED");
    const dm = DisplayMode.Grid;
    try assertTrue(dm.eq(.Grid), "@cfg enum variant Grid enabled");

    // 3. Ticket 788: generic traits & multiple impl From<A> / From<B> / Add<MyVal>
    const v1 = __cp_impl_From_i32_for_MyVal.from(10);
    const v2 = __cp_impl_From_f32_for_MyVal.from(5.9);
    const v3 = v1.add(v2);
    try assertTrue(v1.x == 10 && v2.x == 5 && v3.x == 15, "generic impl From<i32>/From<f32>/Add<MyVal>");

    print("testGenericTraitAndCfgDeep: ALL SUITES PASSED");
}
