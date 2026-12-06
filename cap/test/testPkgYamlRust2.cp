// cap/test/testPkgYamlRust2.cp — Comprehensive unit tests for yaml-rust2 package
import { test, expect } from "cap:test";
import {
    YamlKind,
    YamlLoader,
    YamlEmitter,
    Scanner,
    Parser,
    EventKind,
    TokenTypeKind,
    TScalarStyle,
    bytesEq,
    needQuotes,
    parseIntScalar,
    parseFloatScalar,
    parseBoolScalar,
    isNullScalar,
} from "yaml-rust2";

test("yaml-rust2: parse block mappings, nested sequences, scalars, and comments", () => {
    const src = "# Sample YAML 1.2 document\nfoo:\n  - list1\n  - list2\nbar:\n  - 1\n  - 2.5\n  - true\n  - null\nname: yaml-rust2\n";
    const res = YamlLoader.loadFromStr(src);
    expect(res.isOk()).toBe(true);
    expect(res.doc.docCount() == 1).toBe(true);

    const root = res.doc.docRoot(0);
    expect(res.doc.isHash(root)).toBe(true);

    const foo = res.doc.hashGet(root, "foo");
    expect(res.doc.isArray(foo)).toBe(true);
    expect(res.doc.arrayLen(foo) == 2).toBe(true);
    expect(bytesEq(res.doc.strBytes(res.doc.arrayGet(foo, 0)), "list1")).toBe(true);
    expect(bytesEq(res.doc.strBytes(res.doc.arrayGet(foo, 1)), "list2")).toBe(true);

    const bar = res.doc.hashGet(root, "bar");
    expect(res.doc.arrayLen(bar) == 4).toBe(true);
    const b0 = res.doc.asI64(res.doc.arrayGet(bar, 0));
    expect(b0 != null).toBe(true);
    if (v := b0) {
        expect(v == 1).toBe(true);
    }
    const b1 = res.doc.asF64(res.doc.arrayGet(bar, 1));
    expect(b1 != null).toBe(true);
    if (v := b1) {
        expect(v > 2.4 && v < 2.6).toBe(true);
    }
    const b2 = res.doc.asBool(res.doc.arrayGet(bar, 2));
    expect(b2 != null).toBe(true);
    if (v := b2) {
        expect(v).toBe(true);
    }
    expect(res.doc.isNull(res.doc.arrayGet(bar, 3))).toBe(true);
    expect(bytesEq(res.doc.strBytes(res.doc.getPath("name")), "yaml-rust2")).toBe(true);
});

test("yaml-rust2: flow collections, quoted escapes, hex/octal ints, anchors & aliases", () => {
    const src = "nums: [1, 0x10, 0o10, -42]\nmeta: { key: \"hello\\nworld\", single: 'it''s' }\nbase: &ref\n  x: 100\ncopy: *ref\n";
    const res = YamlLoader.loadFromStr(src);
    expect(res.isOk()).toBe(true);

    const nums = res.doc.getPath("nums");
    expect(res.doc.arrayLen(nums) == 4).toBe(true);
    if (v := res.doc.asI64(res.doc.arrayGet(nums, 1))) {
        expect(v == 16).toBe(true);
    }
    if (v := res.doc.asI64(res.doc.arrayGet(nums, 2))) {
        expect(v == 8).toBe(true);
    }
    if (v := res.doc.asI64(res.doc.arrayGet(nums, 3))) {
        expect(v == -42).toBe(true);
    }

    expect(bytesEq(res.doc.strBytes(res.doc.getPath("meta.key")), "hello\nworld")).toBe(true);
    expect(bytesEq(res.doc.strBytes(res.doc.getPath("meta.single")), "it's")).toBe(true);

    if (v := res.doc.asI64(res.doc.getPath("copy.x"))) {
        expect(v == 100).toBe(true);
    }
});

test("yaml-rust2: multi-document stream, block scalars, and YamlEmitter dump", () => {
    const src = "---\nfirst: 1\n...\n---\nsecond: |\n  line1\n  line2\n";
    const res = YamlLoader.loadFromStr(src);
    expect(res.isOk()).toBe(true);
    expect(res.doc.docCount() == 2).toBe(true);

    const d0 = res.doc.docRoot(0);
    if (v := res.doc.asI64(res.doc.hashGet(d0, "first"))) {
        expect(v == 1).toBe(true);
    }

    const d1 = res.doc.docRoot(1);
    expect(bytesEq(res.doc.strBytes(res.doc.hashGet(d1, "second")), "line1\nline2\n")).toBe(true);

    let emitter = YamlEmitter.new();
    const ok = emitter.dump(res.doc, d0);
    expect(ok).toBe(true);
    expect(bytesEq(emitter.asStr(), "---\nfirst: 1")).toBe(true);

    expect(needQuotes("true")).toBe(true);
    expect(needQuotes("hello")).toBe(false);
    expect(isNullScalar("~")).toBe(true);
    expect(parseBoolScalar("TRUE") != null).toBe(true);
    expect(parseIntScalar("0xff").value == 255).toBe(true);
    expect(parseFloatScalar("3.5").ok).toBe(true);
});

test("yaml-rust2: low-level Scanner and Event Parser APIs", () => {
    let scanner = Scanner.newFromStr("[1, 2]");
    const t0 = scanner.nextToken();
    expect(t0.kind == TokenTypeKind.StreamStart).toBe(true);
    const t1 = scanner.nextToken();
    expect(t1.kind == TokenTypeKind.FlowSequenceStart).toBe(true);

    let parser = Parser.newFromStr("a: b");
    const e0 = parser.nextEvent();
    expect(e0.ok).toBe(true);
    expect(e0.marked.event.kind == EventKind.StreamStart).toBe(true);
    const e1 = parser.nextEvent();
    expect(e1.ok).toBe(true);
    expect(e1.marked.event.kind == EventKind.DocumentStart).toBe(true);
});
