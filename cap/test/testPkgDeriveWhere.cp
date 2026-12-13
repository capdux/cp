// cap/test/testPkgDeriveWhere.cp — Comprehensive tests for derive-where package
import { test, expect } from "cap:test";
import {
    TraitKind,
    SkipGroup,
    DeriveErrorKind,
    FieldsStyle,
    DeriveWhereBuilder,
    DiscriminantTable,
    EnumReprKind,
    parseReprAttr,
    parseIntLiteral,
    parseDeriveInputFromSource,
    expandDeriveWhereSource,
    ErrorBag,
    CodeBuffer,
} from "derive-where";

test("derive-where: basic generic struct expansion with custom where-bounds and skip(Debug)", () => {
    const src = "#[derive_where(Clone, Debug, PartialEq, Eq, Hash; T)]\n"
        + "pub struct Wrapper<T, U> {\n"
        + "    pub value: T,\n"
        + "    #[derive_where(skip(Debug, EqHashOrd))]\n"
        + "    pub marker: PhantomData<U>,\n"
        + "}\n";

    let out = expandDeriveWhereSource(src);
    defer out.deinit();

    expect(out.isOk()).toBe(true);
    expect(out.impl_count == 5).toBe(true);
    expect(out.derived_traits.contains(TraitKind.Clone)).toBe(true);
    expect(out.derived_traits.contains(TraitKind.Debug)).toBe(true);
    expect(out.derived_traits.contains(TraitKind.PartialEq)).toBe(true);
    expect(out.derived_traits.contains(TraitKind.Eq)).toBe(true);
    expect(out.derived_traits.contains(TraitKind.Hash)).toBe(true);

    // Only T is bounded, U is NOT bounded
    expect(out.containsCode("T: ::core::clone::Clone")).toBe(true);
    expect(out.containsCode("U: ::core::clone::Clone")).toBe(false);
    // `marker` skipped in Debug & PartialEq & Hash
    expect(out.containsCode("\"value\"")).toBe(true);
    expect(out.containsCode("\"marker\"")).toBe(false);
});

test("derive-where: enum with #[derive_where(default)], incomparable, and Ord/PartialOrd", () => {
    const enum_src = "#[repr(u8)]\n"
        + "#[derive_where(Clone, Default, PartialEq, PartialOrd; T)]\n"
        + "pub enum Status<T> {\n"
        + "    #[derive_where(default)]\n"
        + "    Pending = 0,\n"
        + "    Ready(T) = 1,\n"
        + "    #[derive_where(incomparable)]\n"
        + "    NaN = 2,\n"
        + "}\n";

    let out = expandDeriveWhereSource(enum_src);
    defer out.deinit();

    expect(out.isOk()).toBe(true);
    expect(out.impl_count == 4).toBe(true);
    expect(out.containsCode("Status::Pending")).toBe(true);
    expect(out.containsCode("::core::option::Option::None")).toBe(true);

    // Discriminant table verification
    let errs = ErrorBag.new();
    defer errs.deinit();
    let parsed = parseDeriveInputFromSource(enum_src, *errs);
    defer parsed.deinit();
    let tbl = DiscriminantTable.build(parsed);
    defer tbl.deinit();
    expect(tbl.len() == 3).toBe(true);
    expect(tbl.repr.kind == EnumReprKind.U8).toBe(true);
    expect(tbl.valueOf("NaN") == 2).toBe(true);
    expect(tbl.is_contiguous_zero_based).toBe(true);
    expect(parseIntLiteral("-0x10") == -16).toBe(true);
});

test("derive-where: Zeroize, ZeroizeOnDrop, Serialize, Deserialize expansion", () => {
    let b = DeriveWhereBuilder.forStruct("SecretBox", FieldsStyle.Named);
    defer b.deinit();

    b.addTypeParam("T");
    b.addAttr("Zeroize, ZeroizeOnDrop, Serialize, Deserialize; T");
    b.addAttr("Zeroize(fqs)");
    b.addField("secret", "T", "");
    b.addField("tag", "u64", "skip(Zeroize)");

    let out = b.expand();
    defer out.deinit();

    expect(out.isOk()).toBe(true);
    expect(out.impl_count == 4).toBe(true);
    expect(out.containsCode("::zeroize::Zeroize::zeroize(&mut self.secret)")).toBe(true);
    expect(out.containsCode("self.tag")).toBe(true); // present in Serialize
    expect(out.containsCode("::zeroize::ZeroizeOnDrop")).toBe(true);
    expect(out.containsCode("::core::ops::Drop")).toBe(true);
    expect(out.containsCode("::serde::Serialize")).toBe(true);
    expect(out.containsCode("::serde::Deserialize<'__de>")).toBe(true);
});

test("derive-where: semantic validation rejects invalid combinations", () => {
    // 1. Copy without Clone
    let out1 = expandDeriveWhereSource("#[derive_where(Copy)]\nstruct Bad1<T>(T);\n");
    defer out1.deinit();
    expect(out1.isOk()).toBe(false);
    expect(out1.errors.hasKind(DeriveErrorKind.CopyWithoutClone)).toBe(true);

    // 2. incomparable with Eq/Ord
    let out2 = expandDeriveWhereSource(
        "#[derive_where(PartialEq, Eq)]\nenum Bad2<T> { #[derive_where(incomparable)] A(T) }\n"
    );
    defer out2.deinit();
    expect(out2.isOk()).toBe(false);
    expect(out2.errors.hasKind(DeriveErrorKind.IncomparableWithTotalOrder)).toBe(true);

    // 3. Default on enum without #[derive_where(default)]
    let out3 = expandDeriveWhereSource("#[derive_where(Default)]\nenum Bad3<T> { A(T), B }\n");
    defer out3.deinit();
    expect(out3.isOk()).toBe(false);
    expect(out3.errors.hasKind(DeriveErrorKind.MissingDefaultVariant)).toBe(true);

    // 4. Union with unsupported trait Debug
    let out4 = expandDeriveWhereSource("#[derive_where(Debug)]\nunion Bad4<T> { a: T }\n");
    defer out4.deinit();
    expect(out4.isOk()).toBe(false);
    expect(out4.errors.hasKind(DeriveErrorKind.UnsupportedUnionTrait)).toBe(true);
});
