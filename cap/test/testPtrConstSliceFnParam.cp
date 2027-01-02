// Regression test for task-bun-20270103-ptr-const-slice-fn-param:
// `*([]const u8)!` must lower to `*[]const u8` (mutable pointer to const slice),
// not `*const []u8`, across function pointer types, normal function params,
// and struct fields. Also verifies `*[]const u8`, `*([]const u8)`,
// `&[]const u8`, `*const []const u8`, `*const ([]const u8)!`, `*const []u8!`.

import { test, expect_eq } from "cap:test";

pub err Failure { OutOfMemory, Damaged }

pub struct OutBuf {
    pub len: usize = 0,
    pub last_byte: u8 = 0,
}

pub const DecodeFn = *const fn (ctx: *!, input: *([]const u8)!, out: *OutBuf, max: usize) Failure!bool;

pub struct SliceHolder {
    pub raw_input: *([]const u8)!,
    pub const_input_ptr: *const ([]const u8)!,
    pub ro_ref: &[]const u8,
    pub ro_ptr: *const []const u8,
}

fn decodeOne(ctx: *!, input: *([]const u8)!, out: *OutBuf, max: usize): Failure!bool {
    * = ctx;
    const cur = unsafe { input.* };
    if (cur.len == 0) return false;
    if (cur.len > max) return Failure.Damaged;
    out.last_byte = cur[0];
    out.len += 1;
    unsafe {
        input.* = cur[1..];
    }
    return true;
}

fn runDecode(cb: DecodeFn, ctx: *!, data: []const u8, out: *OutBuf, max: usize): Failure!usize {
    let remaining: []const u8 = data;
    let steps: usize = 0;
    while (cb(ctx, unsafe { &remaining }, out, max)?) {
        steps += 1;
    }
    return steps;
}

fn advanceRawParam(input: *([]const u8)!, n: usize): usize {
    const cur = unsafe { input.* };
    const take = if (n < cur.len) n else cur.len;
    unsafe {
        input.* = cur[take..];
    }
    return take;
}

fn advanceMutBorrowParam(input: *[]const u8, n: usize): usize {
    const cur = input.*;
    const take = if (n < cur.len) n else cur.len;
    input.* = cur[take..];
    return take;
}

fn advanceParenParam(input: *([]const u8), n: usize): usize {
    const cur = input.*;
    const take = if (n < cur.len) n else cur.len;
    input.* = cur[take..];
    return take;
}

fn peekConstPtrParam(input: *const ([]const u8)!): usize {
    return unsafe { input.*.len };
}

fn peekConstMutSlicePtr(input: *const []u8!): usize {
    return unsafe { input.*.len };
}

test("fn pointer param *([]const u8)! mutates caller const slice", () => {
    let dummy: u8 = 0;
    let out = OutBuf{};
    const ctx: *! = unsafe { @ptrCast(&dummy) };
    const steps = runDecode(decodeOne, ctx, "abc", &out, 8) catch 0;
    expect_eq(steps, 3 as usize);
    expect_eq(out.len, 3 as usize);
    expect_eq(out.last_byte, 'c');
});

test("fn params *([]const u8)!, *[]const u8, *([]const u8) & struct fields", () => {
    let s1: []const u8 = "hello";
    const t1 = advanceRawParam(unsafe { &s1 }, 2);
    expect_eq(t1, 2 as usize);
    expect_eq(s1.len, 3 as usize);
    expect_eq(s1[0], 'l');

    let s2: []const u8 = "world";
    const t2 = advanceMutBorrowParam(&s2, 3);
    expect_eq(t2, 3 as usize);
    expect_eq(s2.len, 2 as usize);
    expect_eq(s2[0], 'l');

    let s3: []const u8 = "cp-lang";
    const t3 = advanceParenParam(&s3, 3);
    expect_eq(t3, 3 as usize);
    expect_eq(s3.len, 4 as usize);
    expect_eq(s3[0], 'l');

    const holder = SliceHolder{
        raw_input: unsafe { &s1 },
        const_input_ptr: unsafe { &s2 },
        ro_ref: &s3,
        ro_ptr: &s3,
    };
    unsafe {
        holder.raw_input.* = holder.raw_input.*[1..];
    }
    expect_eq(s1.len, 2 as usize);
    expect_eq(peekConstPtrParam(holder.const_input_ptr), 2 as usize);
    expect_eq(holder.ro_ref.*.len, 4 as usize);
    expect_eq(holder.ro_ptr.*.len, 4 as usize);

    let buf: [4]u8 = [1, 2, 3, 4];
    let mut_slice: []u8 = buf[0..];
    expect_eq(peekConstMutSlicePtr(unsafe { &mut_slice }), 4 as usize);
});
