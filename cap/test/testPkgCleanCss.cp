// Comprehensive test suite for packages/clean-css (npm clean-css@5.3.3 port)
import { OwnedBytes } from "cap:col";
import { strEq } from "cap:ascii";
import {
    CleanCSS,
    CleanCssOptions,
    Compatibility,
    FormatOptions,
    OptimizationLevels,
    RoundingPrecision,
    SelectorsSortingMethod,
    SpecialCommentsMode,
    BatchInput,
    RebaseConfig,
    extractImportUrlAndMedia,
    rewriteUrl,
    calculateSpecificity,
    encodeVlqValue,
    decodeVlqValue,
    SourceMapBuilder,
    SourceMapping,
    minifyCss,
} from "../../packages/clean-css/src/index.cp";
const std = @import("std");

fn expectStrEq(actual: string, expected: string, label: string)! {
    if (!strEq(actual, expected)) {
        std.debug.print("FAIL [{s}]:\n  actual:   \"{s}\"\n  expected: \"{s}\"\n", .{ label, actual, expected });
        return error.TestExpectedEqual;
    }
}

fn expectTrue(cond: bool, label: string)! {
    if (!cond) {
        std.debug.print("FAIL [{s}]: expected true\n", .{label});
        return error.TestExpectedTrue;
    }
}

fn main()! {
    let allocator = std.heap.page_allocator;

    // 1. Basic Level 1 minification: whitespace, empty rules, trailing semicolons
    {
        let css = CleanCSS.initDefault();
        let out = css.minify(allocator, "a { color: #ffffff;  margin: 10px 10px 10px 10px; } .empty { }")?;
        defer out.deinit(allocator);
        expectStrEq(out.styles, "a{color:#fff;margin:10px}", "basic level 1 minify")?;
        expectTrue(out.stats.original_size > out.stats.minified_size, "stats size reduction")?;
        expectTrue(out.stats.efficiency > 0.4, "stats efficiency")?;
        expectTrue(out.errors.items.len == 0, "no errors")?;
    }

    // 2. Color shortening: hex 6->3, named <-> hex, rgb(), rgba(), hsl()
    {
        let css = CleanCSS.initDefault();
        let out = css.minify(
            allocator,
            "a { color: #ff0000; background-color: white; border-color: rgb(0, 255, 0); outline-color: hsl(0, 100%, 50%); }",
        )?;
        defer out.deinit(allocator);
        expectStrEq(
            out.styles,
            "a{color:red;background-color:#fff;border-color:#0f0;outline-color:red}",
            "color shortening",
        )?;
    }

    // 3. rgba(0,0,0,0) -> transparent and rgba(..., 1) -> hex
    {
        let css = CleanCSS.initDefault();
        let out = css.minify(
            allocator,
            "a { color: rgba(0, 0, 0, 0); border-color: rgba(255, 255, 255, 1); }",
        )?;
        defer out.deinit(allocator);
        expectStrEq(out.styles, "a{color:transparent;border-color:#fff}", "rgba shortening")?;
    }

    // 4. Zero units, fractions, time units, degrees, rounding precision
    {
        let opts = CleanCssOptions.defaults();
        opts.level.level1.rounding_precision = RoundingPrecision.fromString("px=2");
        let out = minifyCss(
            allocator,
            "a { margin: 0px 0em 0rem 0pt; opacity: 0.50; transition-duration: 1000ms; width: 12.3456px; }",
            opts,
        )?;
        defer out.deinit(allocator);
        expectStrEq(
            out.styles,
            "a{margin:0;opacity:.5;transition-duration:1s;width:12.35px}",
            "units fractions time precision",
        )?;
    }

    // 5. Property optimizers: font-weight, outline, background, negative padding, border-radius
    {
        let css = CleanCSS.initDefault();
        let out = css.minify(
            allocator,
            "p { font-weight: bold; outline: none; background: none; padding-top: -5px; border-radius: 4px 4px 4px 4px; }",
        )?;
        defer out.deinit(allocator);
        expectStrEq(
            out.styles,
            "p{font-weight:700;outline:0;background:0 0;border-radius:4px}",
            "property optimizers",
        )?;
    }

    // 6. Comments: regular comments stripped, special /*! kept per policy, ignore:start/end raw
    {
        let css = CleanCSS.initDefault();
        let out = css.minify(
            allocator,
            "/* normal */ /*! keep1 */ /*! keep2 */ /* clean-css ignore:start */.raw { color: #ffffff; }/* clean-css ignore:end */ a { color: black; }",
        )?;
        defer out.deinit(allocator);
        expectStrEq(
            out.styles,
            "/*! keep1 *//*! keep2 */.raw { color: #ffffff; }a{color:#000}",
            "comments and raw ignore block",
        )?;

        let opts_first = CleanCssOptions.defaults();
        opts_first.level.level1.special_comments = SpecialCommentsMode.FirstOnly;
        let out_first = minifyCss(allocator, "/*! c1 *//*! c2 */a{color:red}", opts_first)?;
        defer out_first.deinit(allocator);
        expectStrEq(out_first.styles, "/*! c1 */a{color:red}", "special comments first only")?;

        let opts_none = CleanCssOptions.defaults();
        opts_none.level.level1.special_comments = SpecialCommentsMode.None;
        let out_none = minifyCss(allocator, "/*! c1 */a{color:red}", opts_none)?;
        defer out_none.deinit(allocator);
        expectStrEq(out_none.styles, "a{color:red}", "special comments none")?;
    }

    // 7. @charset deduplication and hoisting + selector tidying and sorting
    {
        let css = CleanCSS.initDefault();
        let out = css.minify(
            allocator,
            "div > p , a + b { color: red; } @charset \"utf-8\"; @charset \"ascii\";",
        )?;
        defer out.deinit(allocator);
        expectStrEq(
            out.styles,
            "@charset \"utf-8\";a+b,div>p{color:red}",
            "charset hoisting and selector sorting",
        )?;
    }

    // 8. Level 0 passthrough (no level 1 optimizations)
    {
        let css = CleanCSS.initLevel(0);
        let out = css.minify(allocator, "a { color: #ffffff; }")?;
        defer out.deinit(allocator);
        expectStrEq(out.styles, "a{color:#ffffff}", "level 0 passthrough")?;
    }

    // 9. Level 2: property override & !important preservation
    {
        let css = CleanCSS.initLevel(2);
        let out = css.minify(
            allocator,
            "a { color: red; color: blue; padding: 10px !important; padding: 5px; }",
        )?;
        defer out.deinit(allocator);
        expectStrEq(out.styles, "a{color:#00f;padding:10px!important}", "level 2 property override")?;
    }

    // 10. Level 2: shorthand merging (margin-*, padding-*, overflow-*)
    {
        let css = CleanCSS.initLevel(2);
        let out = css.minify(
            allocator,
            "div { margin-top: 10px; margin-right: 20px; margin-bottom: 10px; margin-left: 20px; overflow-x: hidden; overflow-y: hidden; }",
        )?;
        defer out.deinit(allocator);
        expectStrEq(out.styles, "div{margin:10px 20px;overflow:hidden}", "level 2 shorthand merging")?;
    }

    // 11. Level 2: adjacent rule merging (by selector and by body) + duplicate removal
    {
        let css = CleanCSS.initLevel(2);
        let out = css.minify(
            allocator,
            "a { color: red; } a { display: block; } .x { font-size: 12px; } .y { font-size: 12px; }",
        )?;
        defer out.deinit(allocator);
        expectStrEq(out.styles, "a{color:red;display:block}.x,.y{font-size:12px}", "level 2 adjacent merge")?;
    }

    // 12. Level 2: @media merging & unused @keyframes removal
    {
        let opts = CleanCssOptions.withLevel(2);
        opts.level.level2.remove_unused_at_rules = true;
        let out = minifyCss(
            allocator,
            "@keyframes unusedAnim { from { opacity: 0; } to { opacity: 1; } } @keyframes usedAnim { from { opacity: 0; } to { opacity: 1; } } @media screen { a { color: red; } } @media screen { b { color: blue; } } .box { animation: usedAnim 1s; }",
            opts,
        )?;
        defer out.deinit(allocator);
        expectStrEq(
            out.styles,
            "@keyframes usedAnim{from{opacity:0}to{opacity:1}}@media screen{a{color:red}b{color:#00f}}.box{animation:usedAnim 1s}",
            "level 2 media merge and unused keyframes",
        )?;
    }

    // 13. Level 2: rule restructuring (restructureRules: true)
    {
        let opts = CleanCssOptions.withLevel(2);
        opts.level.level2.restructure_rules = true;
        let out = minifyCss(
            allocator,
            ".btn-primary { display: inline-block; padding: 10px 20px; font-weight: bold; color: #fff; } .btn-danger { display: inline-block; padding: 10px 20px; font-weight: bold; color: red; }",
            opts,
        )?;
        defer out.deinit(allocator);
        expectTrue(out.styles.len < 130, "restructure reduces byte size")?;
    }

    // 14. Formatting: beautify & keep-breaks
    {
        let opts = CleanCssOptions.withBeautify();
        let out = minifyCss(allocator, "a{color:red;margin:0}", opts)?;
        defer out.deinit(allocator);
        expectStrEq(out.styles, "a {\n  color: red;\n  margin: 0\n}", "beautify format")?;

        let opts_kb = CleanCssOptions.defaults();
        opts_kb.format = FormatOptions.fromString("keep-breaks");
        let out_kb = minifyCss(allocator, "a{color:red}b{color:blue}", opts_kb)?;
        defer out_kb.deinit(allocator);
        expectStrEq(out_kb.styles, "a{color:red}\nb{color:#00f}", "keep-breaks format")?;
    }

    // 15. Compatibility presets & flags
    {
        let ie8 = Compatibility.fromString("ie8,+colors.opacity");
        expectTrue(ie8.colors.opacity, "ie8 override +colors.opacity")?;
        expectTrue(ie8.properties.ie_prefix_hack, "ie8 prefix hack")?;
        expectTrue(!ie8.units.rem, "ie8 no rem")?;
    }

    // 16. Reader helpers: extractImportUrlAndMedia & rewriteUrl
    {
        let spec = extractImportUrlAndMedia("@import url('styles/base.css') screen and (min-width: 600px)");
        expectStrEq(spec.uri, "styles/base.css", "extract import uri")?;
        expectStrEq(spec.media_query, "screen and (min-width: 600px)", "extract import media")?;

        let rebased = rewriteUrl(
            allocator,
            "url(img/logo.png)",
            RebaseConfig{ from_base: "/app/css", to_base: "/app/dist/css", absolute: false },
            false,
        )?;
        defer allocator.free(rebased);
        expectStrEq(rebased, "url(../../css/img/logo.png)", "rebase relative url")?;
    }

    // 17. Specificity calculation
    {
        let s1 = calculateSpecificity("#header .nav > li:hover::before");
        expectTrue(s1.ids == 1 && s1.classes == 2 && s1.elements == 2, "specificity calculation")?;
    }

    // 18. Source map generation & VLQ roundtrip
    {
        let opts = CleanCssOptions.defaults();
        opts.source_map = true;
        opts.source_map_inline_sources = true;
        let out = minifyCss(allocator, "a { color: #ffffff; }", opts)?;
        defer out.deinit(allocator);
        expectTrue(out.source_map.len > 20, "source map generated")?;

        let vlq_buf = OwnedBytes.init(allocator);
        encodeVlqValue(allocator, -15, *vlq_buf)?;
        let decoded = decodeVlqValue(vlq_buf.asSlice(), 0);
        expectTrue(decoded.valid && decoded.value == -15, "VLQ encode/decode roundtrip")?;

        let smb = SourceMapBuilder.init();
        defer smb.deinit(allocator);
        smb.addMapping(allocator, SourceMapping{ gen_line: 0, gen_col: 0, src_idx: 0, orig_line: 0, orig_col: 0 })?;
        let enc = smb.encodeMappings(allocator)?;
        defer allocator.free(enc);
        expectStrEq(enc, "AAAA", "source map builder AAAA")?;
    }

    // 19. Batch minification & malformed CSS warnings
    {
        let css = CleanCSS.initDefault();
        let batch_items: [2]BatchInput = [
            BatchInput{ key: "a.css", styles: "a { color: #ffffff; }" },
            BatchInput{ key: "b.css", styles: "b { color: #000000; }" },
        ];
        let batch_out = css.minifyBatch(allocator, batch_items[0..])?;
        defer batch_out.deinit(allocator);
        let a_res = batch_out.get("a.css").?;
        let b_res = batch_out.get("b.css").?;
        expectStrEq(a_res.styles, "a{color:#fff}", "batch a.css")?;
        expectStrEq(b_res.styles, "b{color:#000}", "batch b.css")?;

        let bad_out = css.minify(allocator, "a { color: red; } /* unclosed comment")?;
        defer bad_out.deinit(allocator);
        expectTrue(bad_out.warnings.items.len > 0, "unclosed comment warning")?;
    }

    std.debug.print("All 19 clean-css test groups passed!\n", .{});
}
