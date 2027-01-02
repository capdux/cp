import std from "std";
import { test, expect_eq } from "cap:test";

struct Defaults {
    pub const Order: [2][]const u8 = [".mjs", ".js"];
}

const _nm_esm = Defaults.Order;
pub const default_nm_esm: []const []const u8 = &_nm_esm;
pub const direct_nm_esm: []const []const u8 = &Defaults.Order;

const plain_arr: [3]i32 = [10, 20, 30];
pub const plain_slice: []const i32 = &plain_arr;

struct Mod {
    pub const SubStruct = struct {
        val: i32,
    };
}

const Sub = Mod.SubStruct;
type SubPtr = &Sub;
const SubPtr2 = &Sub;

fn readSubPtr(p: SubPtr): i32 {
    return p.val;
}

fn readSubPtr2(p: SubPtr2): i32 {
    return p.val;
}

pub fn main()! {
    test("addr-of const array aliased from struct const member", fn()! {
        expect_eq(default_nm_esm.len, 2 as usize);
        expect_eq(std.mem.eql(u8, default_nm_esm[0], ".mjs"), true);
        expect_eq(std.mem.eql(u8, default_nm_esm[1], ".js"), true);

        expect_eq(direct_nm_esm.len, 2 as usize);
        expect_eq(std.mem.eql(u8, direct_nm_esm[0], ".mjs"), true);
        expect_eq(std.mem.eql(u8, direct_nm_esm[1], ".js"), true);
    });

    test("addr-of plain module const array and local const array", fn()! {
        expect_eq(plain_slice.len, 3 as usize);
        expect_eq(plain_slice[0], 10 as i32);
        expect_eq(plain_slice[1], 20 as i32);
        expect_eq(plain_slice[2], 30 as i32);

        const local_nm = Defaults.Order;
        const local_slice: []const []const u8 = &local_nm;
        expect_eq(local_slice.len, 2 as usize);
        expect_eq(std.mem.eql(u8, local_slice[0], ".mjs"), true);
        expect_eq(std.mem.eql(u8, local_slice[1], ".js"), true);
    });

    test("type alias from struct member remains valid in pointer type exprs", fn()! {
        const s = Sub{ val: 42 };
        expect_eq(readSubPtr(&s), 42 as i32);
        expect_eq(readSubPtr2(&s), 42 as i32);
    });
}
