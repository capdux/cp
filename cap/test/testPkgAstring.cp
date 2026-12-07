// Tests for astring (npm/astring@1.9.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    AstArena,
    AstNode,
    Comment,
    GenerateOptions,
    SourceMapBuffer,
    SourcePos,
    generate,
} from "astring";

test("astring: variable declaration, binary precedence, and function declaration", () => {
    const alloc = std.testing.allocator;
    let arena = AstArena.init(alloc);
    defer arena.deinit();

    // function add(a, b) { return (a + b) * 2; }
    const id_add = try arena.ident("add");
    const id_a = try arena.ident("a");
    const id_b = try arena.ident("b");
    const sum = try arena.binary("+", id_a, id_b);
    const two = try arena.numLit("2");
    const prod = try arena.binary("*", sum, two);
    const ret = try arena.add(AstNode { kind: .ReturnStatement, a: prod });
    const body = try arena.block(&.{ ret });
    const fn_decl = try arena.add(AstNode {
        kind: .FunctionDeclaration,
        a: id_add,
        b: body,
        children: try arena.slice(&.{ id_a, id_b }),
    });
    const prog = try arena.program(&.{ fn_decl });

    const code = try generate(alloc, &arena, prog, GenerateOptions {});
    defer alloc.free(code);
    const expected = "function add(a, b) {\n  return (a + b) * 2;\n}\n";
    expect(std.mem.eql(u8, code, expected)).toBe(true);
});

test("astring: custom indent, lineEnd, comments, and sourceMap hooks", () => {
    const alloc = std.testing.allocator;
    let arena = AstArena.init(alloc);
    defer arena.deinit();

    const id_x = try arena.add(AstNode {
        kind: .Identifier,
        name: "x",
        loc: SourcePos { line: 1, column: 6 },
    });
    const lit = try arena.strLit("hi\nthere");
    const decl_item = try arena.add(AstNode { kind: .VariableDeclarator, a: id_x, b: lit });
    const cmt = try arena.commentsSlice(&.{ Comment { kind: .Line, value: " greeting" } });
    const var_decl = try arena.add(AstNode {
        kind: .VariableDeclaration,
        decl_kind: "const",
        children: try arena.slice(&.{ decl_item }),
        comments: cmt,
    });
    const prog = try arena.program(&.{ var_decl });

    let sm = SourceMapBuffer.init(alloc);
    defer sm.deinit();

    const code = try generate(alloc, &arena, prog, GenerateOptions {
        indent: "    ",
        line_end: "\r\n",
        comments: true,
        source_map: &sm,
    });
    defer alloc.free(code);
    expect(std.mem.eql(u8, code, "// greeting\r\nconst x = \"hi\\nthere\";\r\n")).toBe(true);
    expect(sm.count() == 1).toBe(true);
    expect(sm.mappings.items[0].gen_line == 2 && sm.mappings.items[0].gen_column == 6).toBe(true);
});

test("astring: imports, arrow functions, template literals, and classes", () => {
    const alloc = std.testing.allocator;
    let arena = AstArena.init(alloc);
    defer arena.deinit();

    // import def, { foo as bar } from "mod";
    const id_def = try arena.ident("def");
    const id_foo = try arena.ident("foo");
    const id_bar = try arena.ident("bar");
    const sp_def = try arena.add(AstNode { kind: .ImportDefaultSpecifier, a: id_def });
    const sp_named = try arena.add(AstNode { kind: .ImportSpecifier, a: id_foo, b: id_bar });
    const src_mod = try arena.strLit("mod");
    const imp = try arena.add(AstNode {
        kind: .ImportDeclaration,
        a: src_mod,
        children: try arena.slice(&.{ sp_def, sp_named }),
    });

    // const greet = x => `hi ${x}!`;
    const id_greet = try arena.ident("greet");
    const id_x = try arena.ident("x");
    const q1 = try arena.add(AstNode { kind: .TemplateElement, raw: "hi " });
    const q2 = try arena.add(AstNode { kind: .TemplateElement, raw: "!", flag_tail: true });
    const tpl = try arena.add(AstNode {
        kind: .TemplateLiteral,
        children: try arena.slice(&.{ q1, q2 }),
        extra: try arena.slice(&.{ id_x }),
    });
    const arrow = try arena.add(AstNode {
        kind: .ArrowFunctionExpression,
        b: tpl,
        children: try arena.slice(&.{ id_x }),
    });
    const decl = try arena.add(AstNode {
        kind: .VariableDeclaration,
        decl_kind: "const",
        children: try arena.slice(&.{ try arena.add(AstNode { kind: .VariableDeclarator, a: id_greet, b: arrow }) }),
    });

    const prog = try arena.program(&.{ imp, decl });
    const code = try generate(alloc, &arena, prog, GenerateOptions {});
    defer alloc.free(code);
    const expected = "import def, {foo as bar} from \"mod\";\nconst greet = x => `hi ${x}!`;\n";
    expect(std.mem.eql(u8, code, expected)).toBe(true);
});
