// cap/test/testPkgReferencing.cp — Comprehensive unit tests for `referencing@0.64.1` package
const std = @import("std");
import { test, expect } from "cap:test";
import { JSON, JsonValue } from "cap:json";
import {
    Draft,
    RefError,
    RefErrorKind,
    UriRef,
    parseUriRef,
    parseUri,
    resolveAgainst,
    fromStr,
    normalizeUri,
    splitFragment,
    JsonPointer,
    unescapeSegment,
    escapeSegment,
    pointerResolve,
    parseIndex,
    Location,
    Segments,
    List,
    SmallMap,
    UriCache,
    Vocabulary,
    VocabularyKind,
    VocabularySet,
    findVocabularies,
    Anchor,
    AnchorKind,
    isValidAnchorName,
    anchorsIn,
    Resource,
    ResourceRef,
    Retriever,
    RetrieveResult,
    MapRetriever,
    DefaultRetriever,
    bundledMetaSchemaDraft,
    metasForDraft,
    Registry,
    RegistryBuilder,
    Resolver,
    resolverWithBaseUri,
    DRAFT4,
    DRAFT6,
    DRAFT7,
    DRAFT201909,
    DRAFT202012,
} from "referencing";

fn customRetrieveFn(allocator: std.mem.Allocator, uri: []const u8): RetrieveResult {
    if (std.mem.eql(u8, uri, "https://example.com/external/address.json")) {
        const doc = JSON.parse(
            allocator,
            "{\"$id\":\"https://example.com/external/address.json\",\"type\":\"object\",\"properties\":{\"city\":{\"type\":\"string\"}}}",
        ) catch return RetrieveResult.failure("parse error");
        return RetrieveResult.success(doc);
    }
    return RetrieveResult.failure("not found");
}

test("referencing: draft detection, id vs $id, and known keywords", () => {
    const allocator = std.testing.allocator;

    expect(Draft.fromSchemaUri("https://json-schema.org/draft/2020-12/schema") == .Draft202012).toBe(true);
    expect(Draft.fromSchemaUri("https://json-schema.org/draft/2020-12/schema#") == .Draft202012).toBe(true);
    expect(Draft.fromSchemaUri("https://json-schema.org/draft/2019-09/schema") == .Draft201909).toBe(true);
    expect(Draft.fromSchemaUri("http://json-schema.org/draft-07/schema#") == .Draft7).toBe(true);
    expect(Draft.fromSchemaUri("https://json-schema.org/draft-06/schema") == .Draft6).toBe(true);
    expect(Draft.fromSchemaUri("http://json-schema.org/draft-04/schema#") == .Draft4).toBe(true);
    expect(Draft.fromSchemaUri("https://json-schema.org/schema") == .Draft202012).toBe(true);
    expect(Draft.fromSchemaUri("https://example.com/custom-meta") == .Unknown).toBe(true);

    let arena = std.heap.ArenaAllocator.init(allocator);
    defer arena.deinit();
    const a = arena.allocator();

    const d4 = try JSON.parse(a, "{\"$schema\":\"http://json-schema.org/draft-04/schema#\",\"id\":\"http://example.com/d4\"}");
    expect(Draft.Draft7.detect(d4) == .Draft4).toBe(true);
    expect(std.mem.eql(u8, Draft.Draft4.idKeyword(), "id")).toBe(true);
    expect(std.mem.eql(u8, Draft.Draft4.idOf(d4).?, "http://example.com/d4")).toBe(true);

    const d7 = try JSON.parse(a, "{\"$schema\":\"http://json-schema.org/draft-07/schema#\",\"$id\":\"http://example.com/d7\"}");
    expect(Draft.Draft202012.detect(d7) == .Draft7).toBe(true);
    expect(std.mem.eql(u8, Draft.Draft7.idKeyword(), "$id")).toBe(true);
    expect(std.mem.eql(u8, Draft.Draft7.idOf(d7).?, "http://example.com/d7")).toBe(true);

    // Draft 4/6/7 suppress id/$id when $ref is sibling
    const d7_with_ref = try JSON.parse(a, "{\"$id\":\"http://example.com/ignored\",\"$ref\":\"#/definitions/a\"}");
    expect(Draft.Draft7.idOf(d7_with_ref) == null).toBe(true);
    expect(Draft.Draft202012.idOf(d7_with_ref) != null).toBe(true);

    // Known keywords across drafts
    expect(Draft.Draft202012.isKnownKeyword("prefixItems")).toBe(true);
    expect(Draft.Draft201909.isKnownKeyword("prefixItems")).toBe(false);
    expect(Draft.Draft7.isKnownKeyword("if")).toBe(true);
    expect(Draft.Draft6.isKnownKeyword("if")).toBe(false);
    expect(Draft.Draft4.isKnownKeyword("id")).toBe(true);
    expect(Draft.Draft202012.isKnownKeyword("id")).toBe(false);
});

test("referencing: JSON Pointer RFC 6901 unescaping, array indices, and pointer errors", () => {
    const allocator = std.testing.allocator;

    const u1 = try unescapeSegment(allocator, "a~1b~0c");
    defer allocator.free(u1);
    expect(std.mem.eql(u8, u1, "a/b~c")).toBe(true);

    const u2 = try unescapeSegment(allocator, "~01");
    defer allocator.free(u2);
    expect(std.mem.eql(u8, u2, "~1")).toBe(true);

    const e1 = try escapeSegment(allocator, "a/b~c");
    defer allocator.free(e1);
    expect(std.mem.eql(u8, e1, "a~1b~0c")).toBe(true);

    expect(parseIndex("0").? == 0).toBe(true);
    expect(parseIndex("42").? == 42).toBe(true);
    expect(parseIndex("01") == null).toBe(true);
    expect(parseIndex("+1") == null).toBe(true);
    expect(parseIndex("one") == null).toBe(true);

    let builder = Registry.new(allocator);
    defer builder.deinit();
    const add_res = builder.addJson(
        "http://example.com",
        "{\"type\":\"object\",\"definitions\":{\"a/b\":{\"type\":\"integer\"},\"c~d\":{\"type\":\"boolean\"}},\"properties\":{\"bar\":{\"type\":\"array\",\"items\":[{\"type\":\"number\"},{\"type\":\"string\"}]}}}",
    );
    expect(add_res.isOk()).toBe(true);

    let reg_res = builder.prepare();
    expect(reg_res.isOk()).toBe(true);
    let reg = reg_res.value;
    defer reg.deinit();

    let r_res = resolverWithBaseUri(allocator, &reg, "http://example.com");
    expect(r_res.isOk()).toBe(true);
    let resolver = r_res.value;
    defer resolver.deinit();

    // Escaped slash and tilde
    let r1 = resolver.lookup("#/definitions/a~1b");
    expect(r1.isOk()).toBe(true);
    expect(std.mem.eql(u8, r1.value.contents.get("type").?.asString().?, "integer")).toBe(true);
    r1.value.deinit();

    let r2 = resolver.lookup("#/definitions/c~0d");
    expect(r2.isOk()).toBe(true);
    expect(std.mem.eql(u8, r2.value.contents.get("type").?.asString().?, "boolean")).toBe(true);
    r2.value.deinit();

    // Array index lookup
    let r3 = resolver.lookup("#/properties/bar/items/1");
    expect(r3.isOk()).toBe(true);
    expect(std.mem.eql(u8, r3.value.contents.get("type").?.asString().?, "string")).toBe(true);
    r3.value.deinit();

    // Out of bounds array index -> PointerToNowhere
    const r_oob = resolver.lookup("#/properties/bar/items/2");
    expect(r_oob.isErr()).toBe(true);
    expect(r_oob.err.isPointerToNowhere()).toBe(true);

    // Non-numeric array index -> InvalidArrayIndex
    const r_bad_idx = resolver.lookup("#/properties/bar/items/one");
    expect(r_bad_idx.isErr()).toBe(true);
    expect(r_bad_idx.err.isInvalidArrayIndex()).toBe(true);

    // Invalid percent-encoded UTF-8 -> InvalidPercentEncoding
    const r_bad_pct = resolver.lookup("#/%FF");
    expect(r_bad_pct.isErr()).toBe(true);
    expect(r_bad_pct.err.isInvalidPercentEncoding()).toBe(true);
});

test("referencing: URI resolution, fragment splitting, and base URI changes in subresources", () => {
    const allocator = std.testing.allocator;

    const sp = splitFragment("https://example.com/a/b.json#/$defs/foo");
    expect(sp.has_fragment).toBe(true);
    expect(std.mem.eql(u8, sp.uri, "https://example.com/a/b.json")).toBe(true);
    expect(std.mem.eql(u8, sp.fragment, "/$defs/foo")).toBe(true);

    const u1 = resolveAgainst(allocator, "https://example.com/dir/sub/schema.json", "../other.json#frag");
    expect(u1.isOk()).toBe(true);
    defer allocator.free(u1.value);
    expect(std.mem.eql(u8, u1.value, "https://example.com/dir/other.json#frag")).toBe(true);

    const u2 = fromStr(allocator, "relative/path.json");
    expect(u2.isOk()).toBe(true);
    defer allocator.free(u2.value);
    expect(std.mem.eql(u8, u2.value, "json-schema:///relative/path.json")).toBe(true);

    // Pointer through nested $schema + id switches draft and base URI
    let builder = Registry.new(allocator);
    defer builder.deinit();
    const add_res = builder.addJson(
        "http://example.com",
        "{\"properties\":{\"a\":{}},\"$defs\":{\"x\":{\"$schema\":\"http://json-schema.org/draft-04/schema#\",\"allOf\":[{}],\"definitions\":{\"z\":{\"id\":\"http://example.com/z\",\"type\":\"number\"}}},\"y\":{\"$schema\":\"http://json-schema.org/draft-04/schema#\",\"id\":\"http://example.com/y\"}}}",
    );
    expect(add_res.isOk()).toBe(true);

    let reg_res = builder.prepare();
    expect(reg_res.isOk()).toBe(true);
    let reg = reg_res.value;
    defer reg.deinit();

    let r_res = resolverWithBaseUri(allocator, &reg, "http://example.com");
    expect(r_res.isOk()).toBe(true);
    let resolver = r_res.value;
    defer resolver.deinit();

    let res_z = resolver.lookup("#/$defs/x/definitions/z");
    expect(res_z.isOk()).toBe(true);
    expect(res_z.value.draft == .Draft4).toBe(true);
    expect(std.mem.eql(u8, res_z.value.resolver.baseUri(), "http://example.com/z")).toBe(true);
    expect(std.mem.eql(u8, res_z.value.contents.get("type").?.asString().?, "number")).toBe(true);
    res_z.value.deinit();
});

test("referencing: anchors ($anchor in 2019-09/2020-12 and legacy #anchor in Draft 4/6/7)", () => {
    const allocator = std.testing.allocator;

    expect(isValidAnchorName("foo")).toBe(true);
    expect(isValidAnchorName("_bar-1.2")).toBe(true);
    expect(isValidAnchorName("123invalid")).toBe(false);
    expect(isValidAnchorName("a/b")).toBe(false);

    let builder = Registry.new(allocator);
    defer builder.deinit();

    // Draft 2020-12 $anchor
    expect(builder.addJson(
        "https://example.com/modern",
        "{\"$schema\":\"https://json-schema.org/draft/2020-12/schema\",\"$id\":\"https://example.com/modern\",\"$defs\":{\"a\":{\"$anchor\":\"myAnchor\",\"type\":\"string\"}}}",
    ).isOk()).toBe(true);

    // Draft 7 legacy #anchor in $id
    expect(builder.addJson(
        "https://example.com/d7",
        "{\"$schema\":\"http://json-schema.org/draft-07/schema#\",\"$id\":\"https://example.com/d7\",\"definitions\":{\"b\":{\"$id\":\"#legacy7\",\"type\":\"integer\"}}}",
    ).isOk()).toBe(true);

    // Draft 4 legacy #anchor in id
    expect(builder.addJson(
        "https://example.com/d4",
        "{\"$schema\":\"http://json-schema.org/draft-04/schema#\",\"id\":\"https://example.com/d4\",\"definitions\":{\"c\":{\"id\":\"#legacy4\",\"type\":\"boolean\"}}}",
    ).isOk()).toBe(true);

    let reg_res = builder.prepare();
    expect(reg_res.isOk()).toBe(true);
    let reg = reg_res.value;
    defer reg.deinit();

    // Lookup Draft 2020-12 anchor
    let r2020 = resolverWithBaseUri(allocator, &reg, "https://example.com/modern").value;
    defer r2020.deinit();
    let a1 = r2020.lookup("#myAnchor");
    expect(a1.isOk()).toBe(true);
    expect(std.mem.eql(u8, a1.value.contents.get("type").?.asString().?, "string")).toBe(true);
    a1.value.deinit();

    // Missing anchor -> NoSuchAnchor; slash anchor -> InvalidAnchor
    const missing = r2020.lookup("#nonexistent");
    expect(missing.isErr()).toBe(true);
    expect(missing.err.isNoSuchAnchor()).toBe(true);

    // Lookup Draft 7 legacy anchor
    let r7 = resolverWithBaseUri(allocator, &reg, "https://example.com/d7").value;
    defer r7.deinit();
    let a7 = r7.lookup("#legacy7");
    expect(a7.isOk()).toBe(true);
    expect(std.mem.eql(u8, a7.value.contents.get("type").?.asString().?, "integer")).toBe(true);
    a7.value.deinit();

    // Lookup Draft 4 legacy anchor
    let r4 = resolverWithBaseUri(allocator, &reg, "https://example.com/d4").value;
    defer r4.deinit();
    let a4 = r4.lookup("#legacy4");
    expect(a4.isOk()).toBe(true);
    expect(std.mem.eql(u8, a4.value.contents.get("type").?.asString().?, "boolean")).toBe(true);
    a4.value.deinit();
});

test("referencing: $dynamicAnchor, $dynamicRef, and Draft 2019-09 $recursiveRef", () => {
    const allocator = std.testing.allocator;

    // 1. $dynamicRef vs lexical $ref
    let b1 = Registry.new(allocator);
    defer b1.deinit();
    expect(b1.addJson(
        "https://example.com/root",
        "{\"$id\":\"https://example.com/root\",\"$defs\":{\"outer\":{\"$dynamicAnchor\":\"item\",\"type\":\"null\"},\"inner\":{\"$id\":\"inner\",\"$dynamicAnchor\":\"item\",\"type\":\"string\"}}}",
    ).isOk()).toBe(true);

    let reg1 = b1.prepare().value;
    defer reg1.deinit();

    let res1 = resolverWithBaseUri(allocator, &reg1, "https://example.com/root").value;
    defer res1.deinit();

    // Plain lookup ("$ref") ignores dynamic scope -> resolves to inner ("string")
    let lex = res1.lookup("inner#item");
    expect(lex.isOk()).toBe(true);
    expect(std.mem.eql(u8, lex.value.contents.get("type").?.asString().?, "string")).toBe(true);
    expect(std.mem.eql(u8, lex.value.resolver.baseUri(), "https://example.com/inner")).toBe(true);
    lex.value.deinit();

    // Dynamic lookup ("$dynamicRef") resolves to outermost matching dynamic anchor -> outer ("null")
    let dyn_res = res1.lookupDynamicRef("inner#item");
    expect(dyn_res.isOk()).toBe(true);
    expect(std.mem.eql(u8, dyn_res.value.contents.get("type").?.asString().?, "null")).toBe(true);
    expect(std.mem.eql(u8, dyn_res.value.resolver.baseUri(), "https://example.com/root")).toBe(true);
    dyn_res.value.deinit();

    // 2. Draft 2019-09 $recursiveAnchor + $recursiveRef
    let b2 = Registry.new(allocator);
    defer b2.deinit();
    expect(b2.addJson(
        "https://example.com/base",
        "{\"$schema\":\"https://json-schema.org/draft/2019-09/schema\",\"$id\":\"https://example.com/base\",\"$recursiveAnchor\":true,\"title\":\"base\",\"$defs\":{\"child\":{\"$id\":\"https://example.com/child\",\"$recursiveAnchor\":true,\"title\":\"child\"}}}",
    ).isOk()).toBe(true);

    let reg2 = b2.prepare().value;
    defer reg2.deinit();

    let root_resolver = resolverWithBaseUri(allocator, &reg2, "https://example.com/base").value;
    defer root_resolver.deinit();

    // Navigate from base -> child, then resolve $recursiveRef -> lands back on outermost base
    let entered_child = root_resolver.lookup("https://example.com/child");
    expect(entered_child.isOk()).toBe(true);
    defer entered_child.value.deinit();

    let rec = entered_child.value.resolver.lookupRecursiveRef();
    expect(rec.isOk()).toBe(true);
    expect(std.mem.eql(u8, rec.value.contents.get("title").?.asString().?, "base")).toBe(true);
    rec.value.deinit();
});

test("referencing: built-in meta-schemas and custom Retriever (MapRetriever & RetrieveFn)", () => {
    const allocator = std.testing.allocator;

    expect(bundledMetaSchemaDraft("https://json-schema.org/draft/2020-12/schema").? == .Draft202012).toBe(true);
    expect(bundledMetaSchemaDraft("http://json-schema.org/draft-07/schema#").? == .Draft7).toBe(true);
    expect(bundledMetaSchemaDraft("https://example.com/other") == null).toBe(true);

    // Pre-loaded meta-schema registry
    let meta_reg_res = Registry.fromMetaSchemas(allocator);
    expect(meta_reg_res.isOk()).toBe(true);
    let meta_reg = meta_reg_res.value;
    defer meta_reg.deinit();

    expect(meta_reg.containsResource(allocator, DRAFT202012)).toBe(true);
    expect(meta_reg.containsResource(allocator, DRAFT201909)).toBe(true);
    expect(meta_reg.containsResource(allocator, DRAFT7)).toBe(true);
    expect(meta_reg.containsResource(allocator, DRAFT4)).toBe(true);

    // Custom RetrieveFn callback fetches external $ref automatically on prepare()
    let b1 = Registry.new(allocator);
    defer b1.deinit();
    * = b1.withRetriever(Retriever.fromFn(customRetrieveFn));
    expect(b1.addJson(
        "https://example.com/root.json",
        "{\"$id\":\"https://example.com/root.json\",\"properties\":{\"addr\":{\"$ref\":\"https://example.com/external/address.json\"}}}",
    ).isOk()).toBe(true);

    let reg1 = b1.prepare().value;
    defer reg1.deinit();
    expect(reg1.containsResource(allocator, "https://example.com/external/address.json")).toBe(true);

    let r1 = resolverWithBaseUri(allocator, &reg1, "https://example.com/root.json").value;
    defer r1.deinit();
    let ext = r1.lookup("https://example.com/external/address.json#/properties/city");
    expect(ext.isOk()).toBe(true);
    expect(std.mem.eql(u8, ext.value.contents.get("type").?.asString().?, "string")).toBe(true);
    ext.value.deinit();

    // MapRetriever
    let map_ret = MapRetriever.init(allocator);
    defer map_ret.deinit();
    try map_ret.insertJson(
        "https://example.com/defs/tag.json",
        "{\"$id\":\"https://example.com/defs/tag.json\",\"type\":\"string\",\"minLength\":1}",
    );

    let b2 = Registry.new(allocator);
    defer b2.deinit();
    * = b2.withRetriever(Retriever.fromMap(&map_ret));
    expect(b2.addJson(
        "https://example.com/main.json",
        "{\"$id\":\"https://example.com/main.json\",\"items\":{\"$ref\":\"defs/tag.json\"}}",
    ).isOk()).toBe(true);

    let reg2 = b2.prepare().value;
    defer reg2.deinit();
    expect(reg2.containsResource(allocator, "https://example.com/defs/tag.json")).toBe(true);
});

test("referencing: Registry crawling nested subresources, SmallMap, List, and VocabularySet", () => {
    const allocator = std.testing.allocator;

    // Crawl $defs, properties, items, allOf, anyOf, oneOf, patternProperties, dependentSchemas
    let builder = Registry.new(allocator);
    defer builder.deinit();
    expect(builder.addJson(
        "https://example.com/crawl",
        "{\"$id\":\"https://example.com/crawl\",\"$defs\":{\"d1\":{\"$id\":\"sub/d1\",\"type\":\"string\"}},\"properties\":{\"p1\":{\"$id\":\"sub/p1\",\"type\":\"number\"}},\"items\":{\"$id\":\"sub/item\",\"type\":\"boolean\"},\"allOf\":[{\"$id\":\"sub/all0\",\"type\":\"null\"}],\"anyOf\":[{\"$id\":\"sub/any0\",\"type\":\"array\"}],\"oneOf\":[{\"$id\":\"sub/one0\",\"type\":\"object\"}],\"patternProperties\":{\"^x-\":{\"$id\":\"sub/pat\",\"type\":\"integer\"}},\"dependentSchemas\":{\"k\":{\"$id\":\"sub/dep\",\"type\":\"string\"}}}",
    ).isOk()).toBe(true);

    let reg = builder.prepare().value;
    defer reg.deinit();

    expect(reg.containsResource(allocator, "https://example.com/sub/d1")).toBe(true);
    expect(reg.containsResource(allocator, "https://example.com/sub/p1")).toBe(true);
    expect(reg.containsResource(allocator, "https://example.com/sub/item")).toBe(true);
    expect(reg.containsResource(allocator, "https://example.com/sub/all0")).toBe(true);
    expect(reg.containsResource(allocator, "https://example.com/sub/any0")).toBe(true);
    expect(reg.containsResource(allocator, "https://example.com/sub/one0")).toBe(true);
    expect(reg.containsResource(allocator, "https://example.com/sub/pat")).toBe(true);
    expect(reg.containsResource(allocator, "https://example.com/sub/dep")).toBe(true);

    // SmallMap inline -> large promotion
    let sm = SmallMap(u32).init(allocator);
    defer sm.deinit();
    try sm.insert("k1", 10);
    try sm.insert("k2", 20);
    try sm.insert("k3", 30);
    try sm.insert("k4", 40);
    expect(sm.isSmall()).toBe(true);
    try sm.insert("k5", 50);
    expect(!sm.isSmall()).toBe(true);
    expect(sm.get("k1").? == 10).toBe(true);
    expect(sm.get("k5").? == 50).toBe(true);

    // VocabularySet
    let vs = Draft.Draft202012.defaultVocabularies(allocator);
    defer vs.deinit();
    expect(vs.containsKind(.Core)).toBe(true);
    expect(vs.containsKind(.Applicator)).toBe(true);
    expect(vs.containsKind(.Unevaluated)).toBe(true);
    expect(vs.containsKind(.FormatAnnotation)).toBe(true);
    expect(vs.containsKind(.FormatAssertion)).toBe(false);
});
