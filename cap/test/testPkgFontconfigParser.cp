// cap/test/testPkgFontconfigParser.cp — Tests for fontconfig-parser package
import {
    ParseErrorKind,
    Constant,
    PropertyKindTag,
    PropertyKind,
    ValueKind,
    ExpressionKind,
    ListOp,
    DirPrefix,
    MatchTarget,
    TestCompare,
    EditMode,
    EditBinding,
    ConfigPartKind,
    parseConfigParts,
    FontConfig,
} from "fontconfig-parser";

const std = @import("std");

fn assertTrue(cond: bool) {
    if (!cond) @panic("assertion failed");
}

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Constant resolution (matches upstream constant::convert_test)
    assertTrue(Constant.Roman.getValue(PropertyKindTag.Slant) == 0);
    assertTrue(Constant.Bold.getValue(PropertyKindTag.Weight) == 200);
    assertTrue(Constant.Normal.getValue(PropertyKindTag.Weight) == 80);
    assertTrue(Constant.Normal.getValue(PropertyKindTag.Width) == 100);
    assertTrue(Constant.Hintslight.getValue(PropertyKindTag.HintStyle) == 1);
    assertTrue(Constant.fromStr("rgb") == Constant.Rgb);
    assertTrue(Constant.Rgb.getValue(PropertyKindTag.Rgba) == 1);

    // 2. PropertyKind known + dynamic fallback
    const pk_fam = PropertyKind.fromStr("family");
    assertTrue(pk_fam.tag == PropertyKindTag.Family);
    const pk_dyn = PropertyKind.fromStr("x_custom_prop");
    assertTrue(pk_dyn.tag == PropertyKindTag.Dynamic);
    assertTrue(std.mem.eql(u8, pk_dyn.asStr(), "x_custom_prop"));

    // 3. Parse full Fontconfig XML with DOCTYPE, dirs, alias, config, selectfont, match/test/edit
    const sample_xml =
        "<?xml version=\"1.0\"?>\n" ++
        "<!DOCTYPE fontconfig SYSTEM \"urn:fontconfig:fonts.dtd\">\n" ++
        "<fontconfig>\n" ++
        "  <description>Test fontconfig</description>\n" ++
        "  <dir salt=\"s1\">/usr/share/fonts</dir>\n" ++
        "  <cachedir prefix=\"relative\">cache</cachedir>\n" ++
        "  <alias>\n" ++
        "    <family>sans-serif</family>\n" ++
        "    <prefer><family>Inter</family><family>Noto Sans</family></prefer>\n" ++
        "    <default><family>DejaVu Sans</family></default>\n" ++
        "  </alias>\n" ++
        "  <config>\n" ++
        "    <rescan><int>30</int></rescan>\n" ++
        "    <blank><range><int>0x200b</int><int>0x200f</int></range></blank>\n" ++
        "  </config>\n" ++
        "  <selectfont>\n" ++
        "    <rejectfont><glob>/usr/share/fonts/bitmap/*</glob></rejectfont>\n" ++
        "  </selectfont>\n" ++
        "  <match target=\"font\">\n" ++
        "    <test name=\"weight\" compare=\"more_eq\"><const>bold</const></test>\n" ++
        "    <edit name=\"hintstyle\" mode=\"assign\" binding=\"strong\"><const>hintslight</const></edit>\n" ++
        "    <edit name=\"pixelsize\" mode=\"assign\"><times><name target=\"pattern\">pixelsize</name><double>1.5</double></times></edit>\n" ++
        "  </match>\n" ++
        "</fontconfig>\n";

    let res = parseConfigParts(alloc, sample_xml);
    defer res.deinit();
    assertTrue(res.ok);
    assertTrue(res.parts.len == 7);
    assertTrue(res.parts[0].kind == ConfigPartKind.Description);
    assertTrue(std.mem.eql(u8, res.parts[0].description, "Test fontconfig"));
    assertTrue(res.parts[1].kind == ConfigPartKind.Dir);
    assertTrue(std.mem.eql(u8, res.parts[1].dir.path, "/usr/share/fonts"));
    assertTrue(std.mem.eql(u8, res.parts[1].dir.salt, "s1"));
    assertTrue(res.parts[2].kind == ConfigPartKind.CacheDir);
    assertTrue(res.parts[2].cache_dir.prefix == DirPrefix.Relative);

    // Alias checks
    const al = res.parts[3].alias;
    assertTrue(std.mem.eql(u8, al.alias, "sans-serif"));
    assertTrue(al.prefer.len == 2);
    assertTrue(std.mem.eql(u8, al.prefer[0], "Inter"));
    assertTrue(al.default_families.len == 1);

    // Match/Test/Edit checks
    const mr = res.parts[6].match_rule;
    assertTrue(mr.target == MatchTarget.Font);
    assertTrue(mr.tests.len == 1);
    assertTrue(mr.tests[0].compare == TestCompare.MoreEq);
    assertTrue(mr.tests[0].value.kind.tag == PropertyKindTag.Weight);
    assertTrue(mr.tests[0].value.expr.value.kind == ValueKind.Constant);
    assertTrue(mr.tests[0].value.expr.value.const_val == Constant.Bold);
    assertTrue(mr.edits.len == 2);
    assertTrue(mr.edits[0].mode == EditMode.Assign);
    assertTrue(mr.edits[0].binding == EditBinding.Strong);
    assertTrue(mr.edits[1].value.expr.kind == ExpressionKind.List);
    assertTrue(mr.edits[1].value.expr.list_op == ListOp.Times);

    // 4. FontConfig document merge + reset-dirs
    let fc = try FontConfig.init(alloc);
    defer fc.deinit();
    const e1 = fc.mergeXmlString(sample_xml, "/etc/fonts/fonts.conf");
    assertTrue(e1.isOk());
    assertTrue(fc.dirs.items.len == 1);
    assertTrue(fc.cache_dirs.items.len == 1);
    assertTrue(std.mem.eql(u8, fc.cache_dirs.items[0], "/etc/fonts/cache"));
    assertTrue(fc.aliases.items.len == 1);
    assertTrue(fc.matches.items.len == 1);
    assertTrue(fc.rescans.items.len == 1 && fc.rescans.items[0] == 30);

    const e2 = fc.mergeXmlString("<fontconfig><reset-dirs/><dir>/opt/fonts</dir></fontconfig>", "/etc/fonts/local.conf");
    assertTrue(e2.isOk());
    assertTrue(fc.dirs.items.len == 1);
    assertTrue(std.mem.eql(u8, fc.dirs.items[0].path, "/opt/fonts"));

    // 5. Missing <fontconfig> root error
    let bad = parseConfigParts(alloc, "<notfontconfig/>");
    defer bad.deinit();
    assertTrue(!bad.ok && bad.err.kind == ParseErrorKind.NoFontconfig);
}
