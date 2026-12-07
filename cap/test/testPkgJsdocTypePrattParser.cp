// Tests for jsdoc-type-pratt-parser (npm/jsdoc-type-pratt-parser@9.5.1)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    ParseMode, NodeKind, CatharsisKind,
    parse, tryParseDefault, stringify, catharsisTransform, countNodes, nodeTypeName
} from "jsdoc-type-pratt-parser";

test("jsdoc-type-pratt-parser: Name, Generic, Union, Nullable, Optional, Variadic", () => {
    const alloc = std.testing.allocator;

    let r1 = try parse(alloc, "Array<string | number>", .typescript);
    defer r1.deinit();
    expect(r1.root.kind).toBe(NodeKind.generic);
    expect(r1.root.typeName()).toBe("JsdocTypeGeneric");
    expect(r1.root.elements.len).toBe(1);
    expect(r1.root.elements[0].kind).toBe(NodeKind.union_type);
    const s1 = try r1.toString(alloc);
    defer alloc.free(s1);
    expect(s1).toBe("Array<string | number>");

    let r2 = try parse(alloc, "?string=", .jsdoc);
    defer r2.deinit();
    expect(r2.root.kind).toBe(NodeKind.optional);
    expect(r2.root.element.?.kind).toBe(NodeKind.nullable);
    const s2 = try stringify(alloc, r2.root);
    defer alloc.free(s2);
    expect(s2).toBe("?string=");

    let r3 = try parse(alloc, "...number", .jsdoc);
    defer r3.deinit();
    expect(r3.root.kind).toBe(NodeKind.variadic);
    expect(r3.root.element.?.text).toBe("number");
    const s3 = try r3.toString(alloc);
    defer alloc.free(s3);
    expect(s3).toBe("...number");
});

test("jsdoc-type-pratt-parser: Record/Object, Function, Arrow, Conditional, and Catharsis", () => {
    const alloc = std.testing.allocator;

    let rObj = try parse(alloc, "{ a: string, b?: number }", .typescript);
    defer rObj.deinit();
    expect(rObj.root.kind).toBe(NodeKind.object_type);
    expect(rObj.root.elements.len).toBe(2);
    expect(rObj.root.elements[1].meta.optional).toBe(true);
    const sObj = try rObj.toString(alloc);
    defer alloc.free(sObj);
    expect(sObj).toBe("{ a: string, b?: number }");

    let rFn = try parse(alloc, "function(string, number): boolean", .jsdoc);
    defer rFn.deinit();
    expect(rFn.root.kind).toBe(NodeKind.function_type);
    expect(rFn.root.parameters.len).toBe(2);
    expect(rFn.root.returnType.?.text).toBe("boolean");

    let rArrow = try parse(alloc, "(x: number) => string", .typescript);
    defer rArrow.deinit();
    expect(rArrow.root.kind).toBe(NodeKind.function_type);
    expect(rArrow.root.meta.arrow).toBe(true);
    const sArrow = try rArrow.toString(alloc);
    defer alloc.free(sArrow);
    expect(sArrow).toBe("(x: number) => string");

    let rCond = try tryParseDefault(alloc, "T extends string ? number : boolean");
    defer rCond.deinit();
    expect(rCond.root.kind).toBe(NodeKind.conditional);
    expect(countNodes(rCond.root)).toBe(5);
    expect(nodeTypeName(rCond.root.kind)).toBe("JsdocTypeConditional");

    let cathArena = std.heap.ArenaAllocator.init(alloc);
    defer cathArena.deinit();
    const cath = try catharsisTransform(cathArena.allocator(), rObj.root);
    expect(cath.kind).toBe(CatharsisKind.record_type);
    expect(cath.fields.len).toBe(2);
});
