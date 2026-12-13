// cap/test/testPkgVirtue.cp — Comprehensive unit tests for virtue package
import { test, expect } from "cap:test";
import {
    TokenArena,
    Parse,
    Generator,
    FnBuilder,
    FnSelfArg,
    GenConst,
    GenStruct,
    GenEnum,
    EnumValue,
    GenerateMod,
    Field,
    StreamBuilder,
    parseReprAttributes,
    hasDerive,
    getAttributeProperty,
    hasAttributeTag,
    hasLifetimeParam,
    hasTypeParam,
    hasConstParam,
    generateFieldNamesConst,
    generateDefaultBody,
    generateVariantNameMatch,
    strEq,
} from "virtue";

test("virtue: parse generic struct with attributes, visibility, lifetimes, const generics, where clause", () => {
    let arena = TokenArena.new();
    const src = "#[derive(Debug, Clone)] #[repr(C)] #[bincode(crate = \"my_crate\", bounds = \"T: Copy\")] pub struct Message<'a, T: Clone, const N: usize> where T: Send { pub id: u64, pub(crate) payload: &'a [T; N], }";
    const res = Parse.fromStr(*arena, src);
    expect(res.ok).toBe(true);
    const p = res.value;
    expect(p.isStruct()).toBe(true);
    expect(strEq(p.name(arena), "Message")).toBe(true);
    expect(p.visibility.isPub()).toBe(true);
    expect(p.generics.len() == 3).toBe(true);
    expect(p.generics.lifetimeCount() == 1).toBe(true);
    expect(p.generics.typeParamCount() == 1).toBe(true);
    expect(p.generics.constParamCount() == 1).toBe(true);
    expect(hasLifetimeParam(arena, p.generics, "a")).toBe(true);
    expect(hasTypeParam(arena, p.generics, "T")).toBe(true);
    expect(hasConstParam(arena, p.generics, "N")).toBe(true);
    expect(p.generic_constraints.len() == 1).toBe(true);
    expect(p.body.struct_body.fieldCount() == 2).toBe(true);

    const repr = parseReprAttributes(arena, p.attributes.asSlice());
    expect(repr.hasC()).toBe(true);
    expect(hasDerive(arena, p.attributes.asSlice(), "Debug")).toBe(true);
    expect(hasDerive(arena, p.attributes.asSlice(), "Clone")).toBe(true);
    const prop = getAttributeProperty(arena, p.attributes.asSlice(), "bincode", "crate");
    expect(prop != null).toBe(true);
    if (v := prop) {
        expect(strEq(v, "\"my_crate\"")).toBe(true);
    }
});

test("virtue: parse enum with unit, tuple, struct variants and explicit discriminants", () => {
    let arena = TokenArena.new();
    const src = "#[repr(u8)] pub(crate) enum Packet<T> { Ping = 1, Data(u32, T), Error { code: u16, msg: String } }";
    const res = Parse.fromStr(*arena, src);
    expect(res.ok).toBe(true);
    const p = res.value;
    expect(p.isEnum()).toBe(true);
    expect(p.visibility.isPubCrate()).toBe(true);
    expect(p.body.enum_body.variantCount() == 3).toBe(true);

    const v0 = p.body.enum_body.getVariant(0);
    expect(strEq(v0.name(arena), "Ping")).toBe(true);
    expect(v0.hasDiscriminant()).toBe(true);
    expect(v0.fields.isUnit()).toBe(true);

    const v1 = p.body.enum_body.getVariant(1);
    expect(strEq(v1.name(arena), "Data")).toBe(true);
    expect(v1.fields.isTuple()).toBe(true);
    expect(v1.fields.len() == 2).toBe(true);

    const v2 = p.body.enum_body.getVariant(2);
    expect(strEq(v2.name(arena), "Error")).toBe(true);
    expect(v2.fields.isStruct()).toBe(true);
    expect(v2.fields.len() == 2).toBe(true);

    const match_res = generateVariantNameMatch(*arena, p);
    expect(match_res.ok).toBe(true);
    const rendered = match_res.value.toString(arena);
    expect(rendered.len > 20).toBe(true);
});

test("virtue: Generator emits impl, impl_for, GenStruct, GenEnum, GenerateMod", () => {
    let arena = TokenArena.new();
    const parsed = Parse.fromStr(*arena, "pub struct Point<T> { pub x: T, pub y: T }");
    expect(parsed.ok).toBe(true);

    let gen = Generator.fromParse(arena, parsed.value);

    // impl<T> Default for Point<T> where T: Default { fn default() -> Self { ... } }
    let imp_def = gen.newImplFor("core::default::Default");
    imp_def.modifyGenericConstraints("T: core::default::Default");
    let fn_def = FnBuilder.new("default");
    fn_def.withReturnType("Self");
    const def_body = generateDefaultBody(*arena, parsed.value);
    expect(def_body.ok).toBe(true);
    fn_def.bodyBuilder(def_body.value);
    expect(imp_def.generateFn(*arena, fn_def).ok).toBe(true);
    expect(gen.emitImplFor(*arena, imp_def).ok).toBe(true);

    // Inherent impl with const + method
    let imp = gen.newImpl();
    let c = GenConst.new("DIMS", "usize");
    c.makePub();
    c.withValue("2");
    expect(imp.generateConst(*arena, c).ok).toBe(true);

    let fn_len = FnBuilder.new("is_origin");
    fn_len.makePub();
    fn_len.withSelfArg(FnSelfArg.RefSelf);
    fn_len.withReturnType("bool");
    expect(fn_len.body(*arena, "false").ok).toBe(true);
    expect(imp.generateFn(*arena, fn_len).ok).toBe(true);
    expect(gen.emitImpl(*arena, imp).ok).toBe(true);

    // Helper struct and enum inside a generated mod
    let gm = GenerateMod.new("generated");
    gm.makePub();
    let gs = GenStruct.new("Meta");
    gs.makePub();
    gs.addNamedField("version", "u32", true);
    expect(gm.addStruct(*arena, gs).ok).toBe(true);
    let ge = GenEnum.new("Axis");
    ge.makePub();
    ge.addValue(EnumValue.unit("X"));
    ge.addValue(EnumValue.unit("Y"));
    expect(gm.addEnum(*arena, ge).ok).toBe(true);
    expect(gen.emitMod(*arena, gm).ok).toBe(true);

    const out = gen.finishString(arena);
    expect(out.len > 100).toBe(true);

    // Field names const helper
    const fnames = generateFieldNamesConst(*arena, parsed.value, "FIELDS");
    expect(fnames.toString(arena).len > 20).toBe(true);
});
