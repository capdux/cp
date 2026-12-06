// cap/test/testPkgBasicToml.cp — Comprehensive unit tests for basic-toml package
import { test, expect } from "cap:test";
import {
    fromStr,
    fromSlice,
    toString,
    TomlDoc,
    TomlValueKind,
    DeErrorKind,
    bytesEqual,
} from "basic-toml";

test("basic-toml: parse Cargo-style manifest with tables, strings, arrays, comments", () => {
    const src = "# Sample manifest\n[package]\nname = \"basic-toml\"\nversion = \"0.1.10\"\nedition = 2021\nactive = true\nauthors = [\"Alex Crichton\", \"David Tolnay\"]\n\n[dependencies]\nserde = \"^1.0\"\n";
    const res = fromStr(src);
    expect(res.isOk()).toBe(true);
    const name_n = res.doc.getPath("package.name");
    expect(bytesEqual(res.doc.asString(name_n), "basic-toml")).toBe(true);
    const ed_n = res.doc.getPath("package.edition");
    expect(res.doc.asInt(ed_n) == 2021).toBe(true);
    const act_n = res.doc.getPath("package.active");
    expect(res.doc.asBool(act_n)).toBe(true);
    const auth_n = res.doc.getPath("package.authors");
    expect(res.doc.arrayLen(auth_n) == 2).toBe(true);
    expect(bytesEqual(res.doc.asString(res.doc.arrayGet(auth_n, 0)), "Alex Crichton")).toBe(true);
    const serde_n = res.doc.getPath("dependencies.serde");
    expect(bytesEqual(res.doc.asString(serde_n), "^1.0")).toBe(true);
});

test("basic-toml: integers (dec/hex/oct/bin), floats, inline tables, dotted keys", () => {
    const src = "hex = 0xdead_beef\noct = 0o755\nbin = 0b1010_0101\nneg = -42\npi = 3.1415\nsci = 1.5e2\npoint = { x = 10, y = 20 }\na.b.c = 'literal'\n";
    const res = fromSlice(src);
    expect(res.isOk()).toBe(true);
    expect(res.doc.asInt(res.doc.getPath("hex")) == 0xdeadbeef).toBe(true);
    expect(res.doc.asInt(res.doc.getPath("oct")) == 493).toBe(true);
    expect(res.doc.asInt(res.doc.getPath("bin")) == 165).toBe(true);
    expect(res.doc.asInt(res.doc.getPath("neg")) == -42).toBe(true);
    expect(res.doc.asFloat(res.doc.getPath("pi")) > 3.14 && res.doc.asFloat(res.doc.getPath("pi")) < 3.15).toBe(true);
    expect(res.doc.asFloat(res.doc.getPath("sci")) == 150.0).toBe(true);
    expect(res.doc.asInt(res.doc.getPath("point.x")) == 10).toBe(true);
    expect(res.doc.asInt(res.doc.getPath("point.y")) == 20).toBe(true);
    expect(bytesEqual(res.doc.asString(res.doc.getPath("a.b.c")), "literal")).toBe(true);
});

test("basic-toml: arrays of tables and error reporting", () => {
    const src = "[[products]]\nname = \"Hammer\"\nsku = 738594937\n\n[[products]]\nname = \"Nail\"\nsku = 284758393\n";
    const res = fromStr(src);
    expect(res.isOk()).toBe(true);
    const prods = res.doc.getPath("products");
    expect(res.doc.arrayLen(prods) == 2).toBe(true);
    const p1 = res.doc.arrayGet(prods, 1);
    expect(bytesEqual(res.doc.asString(res.doc.tableGet(p1, "name")), "Nail")).toBe(true);

    // Duplicate key error
    const dup = fromStr("k = 1\nk = 2\n");
    expect(dup.isErr()).toBe(true);
    expect(dup.err.de_kind == DeErrorKind.DuplicateKey).toBe(true);
});

test("basic-toml: toString roundtrip serialization", () => {
    let doc = TomlDoc.init();
    * = doc.setString(0, "title", "TOML Example");
    * = doc.setInt(0, "port", 8080);
    * = doc.setBool(0, "enabled", true);
    let db = doc.addTable(0, "database");
    * = doc.setString(db, "host", "localhost");
    * = doc.setFloat(db, "timeout", 2.5);

    const out = toString(doc);
    expect(out.isOk()).toBe(true);
    const parsed = fromSlice(out.asSlice());
    expect(parsed.isOk()).toBe(true);
    expect(bytesEqual(parsed.doc.asString(parsed.doc.getPath("title")), "TOML Example")).toBe(true);
    expect(parsed.doc.asInt(parsed.doc.getPath("port")) == 8080).toBe(true);
    expect(bytesEqual(parsed.doc.asString(parsed.doc.getPath("database.host")), "localhost")).toBe(true);
});
