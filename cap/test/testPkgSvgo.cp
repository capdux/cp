// Comprehensive test suite for packages/svgo (npm/svgo@4.1.0)
// Tests XAST parser/stringifier/selectors, SVG collections, path parser/optimizer,
// 2D affine transforms, CSS style/color/numeric engines, removal/cleanup/conversion plugins,
// CLI/config loader, and end-to-end multipass optimize().

const std = @import("std");
import {
    VERSION,
    builtinPlugins,
    isBuiltinPlugin,
    getBuiltinPlugin,
    XastDoc,
    XastAttr,
    matches,
    querySelector,
    querySelectorAll,
    parseSvg,
    stringifySvg,
    StringifyOptions,
    DataUriKind,
    encodeSVGDatauri,
    decodeSVGDatauri,
    isKnownElem,
    isShapeElem,
    isContainerElem,
    isEditorNamespace,
    isElemAllowedAttr,
    getDefaultAttrValue,
    lookupColorNameToHex,
    lookupHexToShortColorName,
    parsePathData,
    stringifyPathData,
    StringifyPathOptions,
    convertPathToAbsolute,
    convertPathToRelative,
    computePathBBox,
    a2c,
    findCircumcircle,
    computePathLength,
    optimizePathData,
    ConvertPathDataParams,
    transform2js,
    transformsMultiply,
    invertMatrix,
    optimizeTransformString,
    ConvertTransformParams,
    applyMatrixToPathData,
    computeSelectorSpecificity,
    parseInlineStyle,
    freeCssDecls,
    minifyCssString,
    convertColorValue,
    ConvertColorsParams,
    cleanupNumericValue,
    CleanupNumericParams,
    cleanupListOfValuesString,
    CleanupListParams,
    PluginId,
    GlobalPluginParams,
    PrefixIdsParams,
    AddClassesToSVGElementParams,
    AddAttributesToSVGElementParams,
    OptimizeConfig,
    optimize,
    loadConfig,
    optimizeWithLoadedConfig,
    parseCliArgs,
    formatOptimizationStats,
} from "../../packages/svgo/src/index.cp";

fn expectTrue(cond: bool, msg: string): void! {
    if (!cond) {
        std.debug.print("FAIL: {s}\n", .{ msg });
        return error.TestExpectedEqual;
    }
}

fn expectStrEq(actual: []const u8, expected: []const u8, label: string): void! {
    if (!std.mem.eql(u8, actual, expected)) {
        std.debug.print("FAIL {s}:\n  expected: {s}\n  actual:   {s}\n", .{ label, expected, actual });
        return error.TestExpectedEqual;
    }
}

fn expectContains(hay: []const u8, needle: []const u8, label: string): void! {
    if (std.mem.indexOf(u8, hay, needle) == null) {
        std.debug.print("FAIL {s}: expected to contain '{s}' in:\n  {s}\n", .{ label, needle, hay });
        return error.TestExpectedEqual;
    }
}

fn expectNotContains(hay: []const u8, needle: []const u8, label: string): void! {
    if (std.mem.indexOf(u8, hay, needle) != null) {
        std.debug.print("FAIL {s}: expected NOT to contain '{s}' in:\n  {s}\n", .{ label, needle, hay });
        return error.TestExpectedEqual;
    }
}

fn testRegistryAndCollections(): void! {
    try expectStrEq(VERSION, "4.1.0", "svgo version");
    try expectTrue(builtinPlugins.len >= 50, "builtinPlugins count >= 50");
    try expectTrue(isBuiltinPlugin("preset-default"), "preset-default registered");
    try expectTrue(isBuiltinPlugin("convertPathData"), "convertPathData registered");
    try expectTrue(isBuiltinPlugin("removeScriptElement"), "removeScriptElement alias");
    try expectTrue(!isBuiltinPlugin("nonExistentPlugin"), "unknown plugin false");

    const info = getBuiltinPlugin("cleanupIds");
    try expectTrue(info != null, "getBuiltinPlugin cleanupIds");

    // Collections
    try expectTrue(isKnownElem("path"), "path known");
    try expectTrue(isShapeElem("rect"), "rect is shape");
    try expectTrue(isContainerElem("g"), "g is container");
    try expectTrue(isEditorNamespace("http://www.inkscape.org/namespaces/inkscape"), "inkscape ns");
    try expectTrue(isElemAllowedAttr("rect", "width"), "rect allows width");
    try expectTrue(!isElemAllowedAttr("rect", "bogusAttr"), "rect rejects bogusAttr");

    if (def_x := getDefaultAttrValue("rect", "x")) {
        try expectStrEq(def_x, "0", "rect default x");
    } else {
        return error.TestExpectedEqual;
    }

    if (hex := lookupColorNameToHex("cornflowerblue")) {
        try expectStrEq(hex, "#6495ed", "cornflowerblue hex");
    } else {
        return error.TestExpectedEqual;
    }
    if (sname := lookupHexToShortColorName("#ff0000")) {
        try expectStrEq(sname, "red", "#ff0000 -> red");
    } else {
        return error.TestExpectedEqual;
    }
}

fn testParserStringifierAndSelectors(alloc: std.mem.Allocator): void! {
    const svg =
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>" ++
        "<!DOCTYPE svg PUBLIC \"-//W3C//DTD SVG 1.1//EN\" \"http://www.w3.org/Graphics/SVG/1.1/DTD/svg11.dtd\">" ++
        "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 100 100\">" ++
        "<!-- comment -->" ++
        "<g id=\"grp\" class=\"layer main\">" ++
        "<rect x=\"10\" y=\"20\" width=\"30\" height=\"40\" fill=\"#ff0000\"/>" ++
        "<text>Hello &amp; &lt;World&gt;</text>" ++
        "</g>" ++
        "</svg>";

    let doc = try parseSvg(alloc, svg);
    defer doc.deinit();

    // Selectors
    const rect_opt = querySelector(&doc, doc.root_id, "svg > g#grp.main rect[fill=\"#ff0000\"]");
    try expectTrue(rect_opt != null, "querySelector rect");
    if (rid := rect_opt) {
        try expectTrue(matches(&doc, rid, "rect:first-child"), "matches :first-child");
        try expectTrue(matches(&doc, rid, ":not(circle)"), "matches :not(circle)");
    }

    const all_g_children = try querySelectorAll(alloc, &doc, doc.root_id, "g > *");
    defer alloc.free(all_g_children);
    try expectTrue(all_g_children.len == 2, "g > * matches 2 children");

    // Stringifier roundtrip & pretty mode
    const out = try stringifySvg(alloc, &doc, StringifyOptions{});
    defer alloc.free(out);
    try expectContains(out, "Hello &amp; &lt;World&gt;", "entity roundtrip");

    const pretty = try stringifySvg(alloc, &doc, StringifyOptions{ pretty: true, indent: 2 });
    defer alloc.free(pretty);
    try expectContains(pretty, "\n  <g ", "pretty indent");

    // Data URI roundtrip
    const b64_uri = try encodeSVGDatauri(alloc, "<svg/>", .Base64);
    defer alloc.free(b64_uri);
    try expectContains(b64_uri, "data:image/svg+xml;base64,", "base64 prefix");
    const decoded_b64 = try decodeSVGDatauri(alloc, b64_uri);
    defer alloc.free(decoded_b64);
    try expectStrEq(decoded_b64, "<svg/>", "base64 decode roundtrip");

    const enc_uri = try encodeSVGDatauri(alloc, "<svg/>", .Enc);
    defer alloc.free(enc_uri);
    const decoded_enc = try decodeSVGDatauri(alloc, enc_uri);
    defer alloc.free(decoded_enc);
    try expectStrEq(decoded_enc, "<svg/>", "enc decode roundtrip");
}

fn testPathParserAndOptimizer(alloc: std.mem.Allocator): void! {
    let parsed = try parsePathData(alloc, "M 10 20 L 30 20 L 30 40 L 10 40 L 10 20 Z");
    defer parsed.deinit(alloc);
    try expectTrue(parsed.len() == 6, "parsed 6 path items");

    const bbox = try computePathBBox(alloc, parsed.items.items);
    try expectTrue(bbox.valid && bbox.min_x == 10.0 && bbox.max_x == 30.0 && bbox.min_y == 20.0 && bbox.max_y == 40.0, "path bbox");

    const plen = try computePathLength(alloc, parsed.items.items);
    try expectTrue(@abs(plen - 80.0) < 1e-6, "rectangle perimeter == 80");

    let opt = try optimizePathData(alloc, parsed.items.items, ConvertPathDataParams{});
    defer opt.deinit(alloc);
    const opt_str = try stringifyPathData(alloc, opt.items.items, StringifyPathOptions{});
    defer alloc.free(opt_str);
    try expectTrue(opt_str.len < 25, "optimized path shorter than input");

    // Arc to cubic & circumcircle
    const cubics = a2c(0.0, 0.0, 10.0, 10.0, 0.0, 0.0, 1.0, 10.0, 10.0);
    try expectTrue(cubics.count >= 1, "a2c generates cubic segments");

    const circ_opt = findCircumcircle(0.0, 0.0, 10.0, 0.0, 5.0, 5.0);
    try expectTrue(circ_opt != null, "circumcircle found");
    if (c := circ_opt) {
        try expectTrue(@abs(c.cx - 5.0) < 1e-6 && @abs(c.cy - 0.0) < 1e-6 && @abs(c.radius - 5.0) < 1e-6, "circumcircle values");
    }

    // Relative <-> absolute roundtrip
    let rel = try convertPathToRelative(alloc, parsed.items.items);
    defer rel.deinit(alloc);
    let abs = try convertPathToAbsolute(alloc, rel.items.items);
    defer abs.deinit(alloc);
    try expectTrue(abs.len() == parsed.len(), "rel/abs roundtrip len");
}

fn testTransformsEngine(alloc: std.mem.Allocator): void! {
    let items = try transform2js(alloc, "translate(10, 0) scale(2, 2) rotate(0)");
    defer items.deinit(alloc);
    try expectTrue(items.items.len == 3, "parsed 3 transforms");

    const mat = transformsMultiply(items.items);
    try expectTrue(@abs(mat.a - 2.0) < 1e-6 && @abs(mat.d - 2.0) < 1e-6 && @abs(mat.e - 10.0) < 1e-6, "matrix multiply");

    const inv_opt = invertMatrix(mat);
    try expectTrue(inv_opt != null, "matrix invertible");
    if (inv := inv_opt) {
        const prod = mat.multiply(inv);
        try expectTrue(prod.isIdentity(1e-6), "M * M^-1 == I");
    }

    const opt_t = try optimizeTransformString(alloc, "translate(10, 0) scale(2, 2) rotate(0)", ConvertTransformParams{});
    defer alloc.free(opt_t);
    try expectStrEq(opt_t, "matrix(2 0 0 2 10 0)", "optimized transform picks shortest form");

    const opt_t2 = try optimizeTransformString(alloc, "translate(10, 0) rotate(0)", ConvertTransformParams{});
    defer alloc.free(opt_t2);
    try expectStrEq(opt_t2, "translate(10)", "optimized translate drops zero y and zero rotate");

    const useless_t = try optimizeTransformString(alloc, "translate(0, 0) scale(1)", ConvertTransformParams{});
    defer alloc.free(useless_t);
    try expectStrEq(useless_t, "", "useless transform removed");

    // Apply matrix to path
    let p = try parsePathData(alloc, "M0 0L10 0");
    defer p.deinit(alloc);
    let tp = try applyMatrixToPathData(alloc, p.items.items, mat);
    defer tp.deinit(alloc);
    try expectTrue(@abs(tp.items.items[0].args[0] - 10.0) < 1e-6, "transformed M x");
    try expectTrue(@abs(tp.items.items[1].args[0] - 30.0) < 1e-6, "transformed L x");
}

fn testStyleColorAndNumeric(alloc: std.mem.Allocator): void! {
    const sp1 = computeSelectorSpecificity("#header .nav > a:hover");
    try expectTrue(sp1.a == 1 && sp1.b == 2 && sp1.c == 1, "specificity (1,2,1)");

    let decls = try parseInlineStyle(alloc, "fill: #ff0000; stroke-width: 2px !important;");
    defer freeCssDecls(alloc, &decls);
    try expectTrue(decls.items.len == 2 && decls.items[1].important, "inline style parse");

    const min_css = try minifyCssString(alloc, "/* c */ .a { fill: red; stroke: none; } ");
    defer alloc.free(min_css);
    try expectStrEq(min_css, ".a{fill:red;stroke:none}", "minifyCssString");

    const c1 = try convertColorValue(alloc, "#ff0000", ConvertColorsParams{});
    defer alloc.free(c1);
    try expectStrEq(c1, "red", "#ff0000 -> red");

    const c2 = try convertColorValue(alloc, "rgb(255, 0, 255)", ConvertColorsParams{});
    defer alloc.free(c2);
    try expectStrEq(c2, "#f0f", "rgb(255,0,255) -> #f0f");

    const n1 = try cleanupNumericValue(alloc, "10.000px", CleanupNumericParams{});
    defer alloc.free(n1);
    try expectStrEq(n1, "10", "10.000px -> 10");

    const n2 = try cleanupNumericValue(alloc, "0.500", CleanupNumericParams{});
    defer alloc.free(n2);
    try expectStrEq(n2, ".5", "0.500 -> .5");

    const lv = try cleanupListOfValuesString(alloc, "0.0, 0.0, 100.00px, 200.50px", CleanupListParams{});
    defer alloc.free(lv);
    try expectStrEq(lv, "0 0 100 200.5", "cleanupListOfValues");
}

fn testOptimizeEndToEndAndPlugins(alloc: std.mem.Allocator): void! {
    const dirty_svg =
        "<?xml version=\"1.0\" encoding=\"utf-8\"?>" ++
        "<!DOCTYPE svg PUBLIC \"-//W3C//DTD SVG 1.1//EN\" \"http://www.w3.org/Graphics/SVG/1.1/DTD/svg11.dtd\">" ++
        "<!-- Generated by Illustrator -->" ++
        "<svg xmlns=\"http://www.w3.org/2000/svg\" xmlns:inkscape=\"http://www.inkscape.org/namespaces/inkscape\" " ++
        "xmlns:unused=\"http://example.com/unused\" width=\"100.00px\" height=\"100.00px\" viewBox=\"0 0 100 100\">" ++
        "<metadata>author</metadata>" ++
        "<desc>Created with Sketch</desc>" ++
        "<defs><linearGradient id=\"unusedGrad\"><stop stop-color=\"#fff\"/></linearGradient></defs>" ++
        "<g><g></g><rect x=\"0\" y=\"0\" width=\"50\" height=\"50\" fill=\"rgb(255, 0, 0)\" inkscape:label=\"box\"/></g>" ++
        "<ellipse cx=\"50\" cy=\"50\" rx=\"20\" ry=\"20\" fill=\"#00ff00\"/>" ++
        "<rect width=\"0\" height=\"10\" fill=\"blue\"/>" ++
        "</svg>";

    let res = try optimize(alloc, dirty_svg, OptimizeConfig{ multipass: true });
    defer res.deinit(alloc);

    try expectTrue(res.data.len < dirty_svg.len / 2, "significant size reduction");
    try expectNotContains(res.data, "<?xml", "xml proc inst removed");
    try expectNotContains(res.data, "<!DOCTYPE", "doctype removed");
    try expectNotContains(res.data, "<!--", "comment removed");
    try expectNotContains(res.data, "<metadata", "metadata removed");
    try expectNotContains(res.data, "<desc", "editor desc removed");
    try expectNotContains(res.data, "inkscape", "editor ns removed");
    try expectNotContains(res.data, "xmlns:unused", "unused ns removed");
    try expectNotContains(res.data, "<ellipse", "ellipse converted to circle");
    try expectContains(res.data, "<circle", "circle present");
    try expectContains(res.data, "fill=\"red\"", "rgb(255,0,0) -> red");
    try expectContains(res.data, "fill=\"#0f0\"", "#00ff00 -> #0f0");

    // Test prefixIds + addClassesToSVGElement + removeScripts
    const script_svg = "<svg xmlns=\"http://www.w3.org/2000/svg\"><script>alert(1)</script><g id=\"box\" onclick=\"x()\"><use href=\"#box\"/></g></svg>";
    const custom_plugins: [3]PluginId = [ PluginId.RemoveScripts, PluginId.PrefixIds, PluginId.AddClassesToSVGElement ];
    let gparams = GlobalPluginParams{};
    gparams.prefix_ids = PrefixIdsParams{ prefix: "ico", delim: "_" };
    const cls_arr: [1][]const u8 = [ "svg-icon" ];
    gparams.add_classes = AddClassesToSVGElementParams{ class_names: &cls_arr };

    let res2 = try optimize(alloc, script_svg, OptimizeConfig{
        plugins: custom_plugins[0..],
        plugin_params: gparams,
    });
    defer res2.deinit(alloc);

    try expectNotContains(res2.data, "<script", "script removed");
    try expectNotContains(res2.data, "onclick", "event handler removed");
    try expectContains(res2.data, "id=\"ico_box\"", "id prefixed");
    try expectContains(res2.data, "href=\"#ico_box\"", "href prefixed");
    try expectContains(res2.data, "class=\"svg-icon\"", "class added");

    // Test loadConfig + optimizeWithLoadedConfig + parseCliArgs
    const cfg_json = "{\"multipass\":true,\"floatPrecision\":2,\"plugins\":[\"removeComments\",\"convertColors\"]}";
    let loaded = try loadConfig(alloc, cfg_json);
    defer loaded.deinit(alloc);
    try expectTrue(loaded.multipass, "loadConfig multipass");
    try expectTrue(loaded.plugins.items.len == 2, "loadConfig plugins len");

    let res3 = try optimizeWithLoadedConfig(alloc, "<svg><!-- hi --><rect fill=\"#ffffff\"/></svg>", &loaded);
    defer res3.deinit(alloc);
    try expectStrEq(res3.data, "<svg><rect fill=\"#fff\"/></svg>", "optimizeWithLoadedConfig");

    const argv_arr: [7][]const u8 = [ "--multipass", "-p", "2", "--pretty", "--datauri", "base64", "in.svg" ];
    const argv: []const []const u8 = &argv_arr;
    let cli = try parseCliArgs(alloc, argv);
    defer cli.deinit(alloc);
    try expectTrue(cli.multipass && cli.pretty && cli.datauri == .Base64 && cli.inputs.items.len == 1, "parseCliArgs");

    const stats = try formatOptimizationStats(alloc, 1024, 512, 5);
    defer alloc.free(stats);
    try expectContains(stats, "50.0%", "formatOptimizationStats");
}

pub fn main(): void! {
    const alloc = std.heap.page_allocator;

    try testRegistryAndCollections();
    try testParserStringifierAndSelectors(alloc);
    try testPathParserAndOptimizer(alloc);
    try testTransformsEngine(alloc);
    try testStyleColorAndNumeric(alloc);
    try testOptimizeEndToEndAndPlugins(alloc);

    std.debug.print("testPkgSvgo: ALL TESTS PASSED\n", .{});
}
