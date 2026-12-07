// Tests for jsep (npm/jsep@1.6.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { parse, parseWithConfig, JsepConfig, JsepError, LiteralValue, VERSION } from "jsep";

test("jsep: literals, identifiers, and this", () => {
    const alloc = std.testing.allocator;
    expect(std.mem.eql(u8, VERSION, "1.6.0")).toBe(true);

    let r1 = try parse(alloc, "42");
    defer r1.deinit();
    expect(r1.expr.* == .literal).toBe(true);
    expect(r1.expr.literal.value.number == 42.0).toBe(true);

    let r2 = try parse(alloc, ".5e2");
    defer r2.deinit();
    expect(r2.expr.literal.value.number == 50.0).toBe(true);

    let r3 = try parse(alloc, "'hello\\nworld'");
    defer r3.deinit();
    expect(std.mem.eql(u8, r3.expr.literal.value.str, "hello\nworld")).toBe(true);

    let r4 = try parse(alloc, "true");
    defer r4.deinit();
    expect(r4.expr.literal.value.boolean).toBe(true);

    let r5 = try parse(alloc, "null");
    defer r5.deinit();
    expect(r5.expr.literal.value == .null_val).toBe(true);

    let r6 = try parse(alloc, "this");
    defer r6.deinit();
    expect(r6.expr.* == .this_expr).toBe(true);

    let r7 = try parse(alloc, "$foo_1");
    defer r7.deinit();
    expect(std.mem.eql(u8, r7.expr.identifier.name, "$foo_1")).toBe(true);
});

test("jsep: unary, binary precedence, and right-associativity", () => {
    const alloc = std.testing.allocator;

    // 1 + 2 * 3 => +(1, *(2, 3))
    let r1 = try parse(alloc, "1 + 2 * 3");
    defer r1.deinit();
    expect(std.mem.eql(u8, r1.expr.binary.operator, "+")).toBe(true);
    expect(r1.expr.binary.left.literal.value.number == 1.0).toBe(true);
    expect(std.mem.eql(u8, r1.expr.binary.right.binary.operator, "*")).toBe(true);

    // 2 ** 3 ** 2 => **(2, **(3, 2)) (right-associative)
    let r2 = try parse(alloc, "2 ** 3 ** 2");
    defer r2.deinit();
    expect(std.mem.eql(u8, r2.expr.binary.operator, "**")).toBe(true);
    expect(r2.expr.binary.left.literal.value.number == 2.0).toBe(true);
    expect(std.mem.eql(u8, r2.expr.binary.right.binary.operator, "**")).toBe(true);
    expect(r2.expr.binary.right.binary.left.literal.value.number == 3.0).toBe(true);
    expect(r2.expr.binary.right.binary.right.literal.value.number == 2.0).toBe(true);

    // Unary expression
    let r3 = try parse(alloc, "!flag");
    defer r3.deinit();
    expect(r3.expr.* == .unary).toBe(true);
    expect(std.mem.eql(u8, r3.expr.unary.operator, "!")).toBe(true);
    expect(r3.expr.unary.prefix).toBe(true);
    expect(std.mem.eql(u8, r3.expr.unary.argument.identifier.name, "flag")).toBe(true);
});

test("jsep: members, optional chaining, calls, arrays, sequences, compound", () => {
    const alloc = std.testing.allocator;

    let r1 = try parse(alloc, "Math.max(a?.b, c?.[0])");
    defer r1.deinit();
    expect(r1.expr.* == .call).toBe(true);
    expect(r1.expr.call.arguments.len).toBe(2);
    expect(r1.expr.call.arguments[0].member.optional).toBe(true);
    expect(r1.expr.call.arguments[0].member.computed).toBe(false);
    expect(r1.expr.call.arguments[1].member.optional).toBe(true);
    expect(r1.expr.call.arguments[1].member.computed).toBe(true);

    // Sparse array [1,,3]
    let r2 = try parse(alloc, "[1,,3]");
    defer r2.deinit();
    expect(r2.expr.* == .array).toBe(true);
    expect(r2.expr.array.elements.len).toBe(3);
    expect(r2.expr.array.elements[0].?.literal.value.number == 1.0).toBe(true);
    expect(r2.expr.array.elements[1] == null).toBe(true);
    expect(r2.expr.array.elements[2].?.literal.value.number == 3.0).toBe(true);

    // Sequence expression (a, b)
    let r3 = try parse(alloc, "(a, b)");
    defer r3.deinit();
    expect(r3.expr.* == .sequence).toBe(true);
    expect(r3.expr.sequence.expressions.len).toBe(2);

    // Compound expression a; b
    let r4 = try parse(alloc, "a; b");
    defer r4.deinit();
    expect(r4.expr.* == .compound).toBe(true);
    expect(r4.expr.compound.body.len).toBe(2);
});

test("jsep: ternary, custom config, and error handling", () => {
    const alloc = std.testing.allocator;

    let r1 = try parse(alloc, "a > 0 ? b : c");
    defer r1.deinit();
    expect(r1.expr.* == .conditional).toBe(true);
    expect(std.mem.eql(u8, r1.expr.conditional.test_expr.binary.operator, ">")).toBe(true);
    expect(std.mem.eql(u8, r1.expr.conditional.consequent.identifier.name, "b")).toBe(true);
    expect(std.mem.eql(u8, r1.expr.conditional.alternate.identifier.name, "c")).toBe(true);

    // Custom config: assignment op <= 0.9 interacts with ternary: x = a ? b : c => =(x, ?:(a, b, c))
    let cfg = try JsepConfig.initDefault(alloc);
    defer cfg.deinit(alloc);
    try cfg.addBinaryOp(alloc, "=", 0.9, false);
    try cfg.addLiteral(alloc, "PI", LiteralValue{ number: 3.14 });

    let r2 = try parseWithConfig(alloc, "x = a ? PI : 0", &cfg);
    defer r2.deinit();
    expect(r2.expr.* == .binary).toBe(true);
    expect(std.mem.eql(u8, r2.expr.binary.operator, "=")).toBe(true);
    expect(r2.expr.binary.right.* == .conditional).toBe(true);
    expect(r2.expr.binary.right.conditional.consequent.literal.value.number == 3.14).toBe(true);

    // Syntax error cases
    expect(std.meta.isError(parse(alloc, "(1 + 2"))).toBe(true);
    expect(std.meta.isError(parse(alloc, "[1, 2"))).toBe(true);
    expect(std.meta.isError(parse(alloc, "'unclosed"))).toBe(true);
    expect(std.meta.isError(parse(alloc, "123abc"))).toBe(true);
    expect(std.meta.isError(parse(alloc, "a ? b"))).toBe(true);
    expect(std.meta.isError(parse(alloc, "fn(1,)"))).toBe(true);
});
