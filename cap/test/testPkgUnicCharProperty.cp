// Tests for unic-char-property (crates.io/unic-char-property@0.9.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { CharRange } from "unic-char-range";
import {
    PKG_NAME,
    PKG_VERSION,
    PKG_DESCRIPTION,
    PropertyKind,
    PropertyMeta,
    EnumVariantMeta,
    CharDataTable,
    DirectEntry,
    RangeEntry,
    CharSetTable,
    CharSetRangeEntry,
    BinaryPropertyConfig,
    BinaryProperty,
    EnumeratedProperty,
    NumericProperty,
    CustomProperty,
    assertCharProperty,
    assertBinaryCharProperty,
    assertEnumeratedCharProperty,
    assertNumericCharProperty,
    assertCustomCharProperty,
    assertTotalCharProperty,
    eqIgnoreAsciiCase,
    parseBinaryStr,
} from "unic-char-property";

enum SampleEnum {
    Alpha,
    Beta,
    Gamma,
}

const SAMPLE_VARIANTS: [3]EnumVariantMeta<SampleEnum> = [
    EnumVariantMeta<SampleEnum> { value: SampleEnum.Alpha, abbr: "Al", long: "Alpha_Long", human: "Alpha Human" },
    EnumVariantMeta<SampleEnum> { value: SampleEnum.Beta, abbr: "Be", long: "Beta_Long", human: "Beta Human" },
    EnumVariantMeta<SampleEnum> { value: SampleEnum.Gamma, abbr: "Ga", long: "Gamma_Long", human: "Gamma Human" },
];

const SampleEnumProp = EnumeratedProperty(
    SampleEnum,
    "se",
    "Sample_Enum",
    "Sample Enum",
    &SAMPLE_VARIANTS,
);

const WS_RANGES: [3]CharSetRangeEntry = [
    CharSetRangeEntry.closed(0x0009, 0x000D, undefined),
    CharSetRangeEntry.closed(0x0020, 0x0020, undefined),
    CharSetRangeEntry.closed(0x0085, 0x0085, undefined),
];

const WhiteSpaceProp = BinaryProperty(BinaryPropertyConfig {
    abbr: "WSpace",
    long: "White_Space",
    human: "White Space",
    table: CharSetTable.range(&WS_RANGES),
});

const CCC_RANGES: [2]RangeEntry(u8) = [
    RangeEntry(u8).closed(0x0300, 0x0314, 230),
    RangeEntry(u8).closed(0x0316, 0x0319, 220),
];

const CccProp = NumericProperty(
    u8,
    "ccc",
    "Canonical_Combining_Class",
    "Canonical Combining Class",
    0,
    CharDataTable(u8).range(&CCC_RANGES),
);

const AGE_RANGES: [2]RangeEntry(u16) = [
    RangeEntry(u16).closed(0x0000, 0x007F, 11),
    RangeEntry(u16).closed(0x20AC, 0x20AC, 21),
];

const AgeProp = CustomProperty(
    u16,
    "age",
    "Age",
    "Age",
    CharDataTable(u16).range(&AGE_RANGES),
);

test("unic-char-property: CharDataTable direct & range lookup and iteration", () => {
    expect(std.mem.eql(u8, PKG_NAME, "unic-char-property")).toBe(true);
    expect(std.mem.eql(u8, PKG_VERSION, "0.9.0")).toBe(true);
    expect(PKG_DESCRIPTION.len > 0).toBe(true);

    const empty = CharDataTable(u32).default();
    expect(empty.isEmpty()).toBe(true);
    expect(empty.contains('A')).toBe(false);
    expect(empty.find('A') == null).toBe(true);
    expect(empty.findOrDefault('A', 99)).toBe(99);

    const direct_entries: [3]DirectEntry(u32) = [
        DirectEntry(u32).init('A', 1),
        DirectEntry(u32).init('C', 3),
        DirectEntry(u32).init('Z', 26),
    ];
    const dt = CharDataTable(u32).direct(&direct_entries);
    expect(dt.len()).toBe(3);
    expect(dt.contains('A')).toBe(true);
    expect(dt.contains('B')).toBe(false);
    expect(dt.find('C').?).toBe(3);
    expect(dt.findWithRange('C') == null).toBe(true);
    expect(dt.findOrDefault('B', 42)).toBe(42);

    let it = dt.iter();
    let count: usize = 0;
    while (item := it.next()) {
        expect(item.range.len()).toBe(1);
        count += 1;
    }
    expect(count).toBe(3);

    const range_entries: [2]RangeEntry(u32) = [
        RangeEntry(u32).closed('a', 'f', 10),
        RangeEntry(u32).closed('m', 'z', 20),
    ];
    const rt = CharDataTable(u32).range(&range_entries);
    expect(rt.contains('d')).toBe(true);
    expect(rt.contains('g')).toBe(false);
    expect(rt.find('p').?).toBe(20);
    const found_range = rt.findWithRange('d').?;
    expect(found_range.range.equals(CharRange.closed('a', 'f'))).toBe(true);
    expect(found_range.value).toBe(10);
});

test("unic-char-property: Binary, Enumerated, Numeric, Custom properties", () => {
    comptime {
        assertCharProperty(WhiteSpaceProp);
        assertBinaryCharProperty(WhiteSpaceProp);
        assertTotalCharProperty(WhiteSpaceProp);
        assertEnumeratedCharProperty(SampleEnumProp);
        assertNumericCharProperty(CccProp, u8);
        assertCustomCharProperty(AgeProp);
    }

    expect(eqIgnoreAsciiCase("Yes", "yEs")).toBe(true);
    expect(try parseBinaryStr("TRUE")).toBe(true);
    expect(try parseBinaryStr("no")).toBe(false);

    // BinaryProperty
    expect(WhiteSpaceProp.isProp(' ')).toBe(true);
    expect(WhiteSpaceProp.isProp('\t')).toBe(true);
    expect(WhiteSpaceProp.isProp('A')).toBe(false);
    const ws = WhiteSpaceProp.of(' ');
    expect(ws.asBool()).toBe(true);
    expect(std.mem.eql(u8, ws.abbrName(), "Y")).toBe(true);
    expect(std.mem.eql(u8, ws.longName(), "Yes")).toBe(true);
    expect(std.mem.eql(u8, ws.display(), "Yes")).toBe(true);
    expect((try WhiteSpaceProp.fromStr("yes")).asBool()).toBe(true);
    expect((try WhiteSpaceProp.fromStr("F")).asBool()).toBe(false);

    // EnumeratedProperty
    const vals = SampleEnumProp.allValues();
    expect(vals.len).toBe(3);
    const b = SampleEnumProp.init(SampleEnum.Beta);
    expect(std.mem.eql(u8, b.abbrName(), "Be")).toBe(true);
    expect(std.mem.eql(u8, b.longName(), "Beta_Long")).toBe(true);
    expect(std.mem.eql(u8, b.humanName(), "Beta Human")).toBe(true);
    expect((try SampleEnumProp.fromStr("be")).value).toBe(SampleEnum.Beta);
    expect((try SampleEnumProp.fromStr("GAMMA_LONG")).value).toBe(SampleEnum.Gamma);

    // NumericProperty
    expect(CccProp.of(0x0301).number()).toBe(230);
    expect(CccProp.of(0x0317).number()).toBe(220);
    expect(CccProp.of('A').number()).toBe(0);

    // CustomProperty
    expect(AgeProp.of('A').?.actual()).toBe(11);
    expect(AgeProp.of(0x20AC).?.actual()).toBe(21);
    expect(AgeProp.of(0xFFFF) == null).toBe(true);

    const meta = PropertyMeta.init("WSpace", "White_Space", "White Space", PropertyKind.Binary);
    expect(meta.eql(PropertyMeta.init("WSpace", "White_Space", "White Space", PropertyKind.Binary))).toBe(true);
});
