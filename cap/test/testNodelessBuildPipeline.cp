const std = @import("std");
import * as less from "../../lib/css/less.cp";
import * as purge from "../../lib/css/purge.cp";
import * as twgen from "../../lib/css/tailwindGen.cp";
import * as hmin from "../../lib/html/minify.cp";
import * as bman from "../../lib/bundler/bundleManifest.cp";
import * as json from "cap:json";

pub fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. Less compiler (variables, math, nesting with &, mixins, #wiapage-id scoping, minify)
    const less_src =
        "// single-line comment\n" ++
        "@primary: #2563eb;\n" ++
        "@pad: 8px;\n" ++
        ".pill(@bg: #fff) { background: @bg; border-radius: 9999px; }\n" ++
        "#wiapage-id {\n" ++
        "  .btn {\n" ++
        "    color: @primary;\n" ++
        "    padding: @pad + 4px;\n" ++
        "    .pill(@primary);\n" ++
        "    &:hover { opacity: 0.9; }\n" ++
        "  }\n" ++
        "}\n";
    let less_opts = less.LessCompileOptions.default();
    less_opts.page_scope_id = "#star-etrip-attend-index";
    const compiled_css = try less.compileLess(allocator, less_src, less_opts);
    defer allocator.free(compiled_css);
    if (std.mem.indexOf(u8, compiled_css, "#star-etrip-attend-index .btn") == null) return error.BadLessScope;
    if (std.mem.indexOf(u8, compiled_css, "color: #2563eb;") == null) return error.BadLessVar;
    if (std.mem.indexOf(u8, compiled_css, "padding: 12px;") == null) return error.BadLessMath;
    if (std.mem.indexOf(u8, compiled_css, "border-radius: 9999px;") == null) return error.BadLessMixin;
    if (std.mem.indexOf(u8, compiled_css, "#star-etrip-attend-index .btn:hover") == null) return error.BadLessHover;

    // 2. HTML Minifier (whitespace collapse, comment strip, <pre> preservation, empty href rewrite)
    const raw_html =
        "<!-- remove me -->\n" ++
        "<div   class=\"card\">\n" ++
        "  <a href=\"\">Link</a>\n" ++
        "  <pre>  keep   spaces  </pre>\n" ++
        "</div>\n";
    let min_res = try hmin.minifyHtmlWithStats(allocator, raw_html, hmin.HtmlMinifyOptions.aggressive());
    defer min_res.deinit(allocator);
    if (min_res.stats.comments_removed != 1) return error.BadCommentCount;
    if (std.mem.indexOf(u8, min_res.html, "href=\"javascript:;\"") == null) return error.BadHrefFix;
    if (std.mem.indexOf(u8, min_res.html, "<pre>  keep   spaces  </pre>") == null) return error.BadPrePreserve;
    if (std.mem.indexOf(u8, min_res.html, "remove me") != null) return error.CommentNotRemoved;

    // 3. Unused CSS Purge (tree-shaking against HTML + JS sources)
    const big_css =
        ":root { --brand: #00f; }\n" ++
        ".card { padding: 16px; }\n" ++
        ".unused-widget { display: block; }\n" ++
        ".dynamic-toast { opacity: 1; }\n" ++
        "@media (min-width: 768px) { .card { padding: 24px; } .dead-md { color: red; } }\n";
    const html_srcs: [1][]const u8 = .{min_res.html};
    const js_srcs: [1][]const u8 = .{"el.className = 'dynamic-toast';"};
    let purged = try purge.purgeCssFromSources(allocator, big_css, &html_srcs, &js_srcs, purge.CssPurgeOptions.default());
    defer purged.deinit(allocator);
    if (std.mem.indexOf(u8, purged.css, ".card") == null) return error.PurgeDroppedUsed;
    if (std.mem.indexOf(u8, purged.css, ".dynamic-toast") == null) return error.PurgeDroppedJsClass;
    if (std.mem.indexOf(u8, purged.css, ".unused-widget") != null) return error.PurgeKeptUnused;
    if (std.mem.indexOf(u8, purged.css, ".dead-md") != null) return error.PurgeKeptDeadMedia;
    if (std.mem.indexOf(u8, purged.css, ":root") == null) return error.PurgeDroppedRoot;

    // 4. On-Demand Tailwind Atomic CSS Generator
    const tw_srcs: [2][]const u8 = .{
        "<div class=\"flex items-center p-4 bg-blue-500 text-white rounded-lg hover:bg-blue-600 md:w-1/2 w-[120px]\"></div>",
        "const cls = 'gap-2 shadow-md';",
    };
    let tw_res = try twgen.compileTailwindFromSources(allocator, &tw_srcs, twgen.TailwindGenOptions.default());
    defer tw_res.deinit(allocator);
    if (tw_res.rules_generated < 9) return error.TooFewTwRules;
    if (std.mem.indexOf(u8, tw_res.css, ".flex { display: flex; }") == null) return error.MissingTwFlex;
    if (std.mem.indexOf(u8, tw_res.css, "padding: 1rem;") == null) return error.MissingTwPad;
    if (std.mem.indexOf(u8, tw_res.css, "@media (min-width: 768px)") == null) return error.MissingTwMedia;
    if (std.mem.indexOf(u8, tw_res.css, ":hover { background-color: #2563eb; }") == null) return error.MissingTwHover;
    if (std.mem.indexOf(u8, tw_res.css, "width: 120px;") == null) return error.MissingTwArbitrary;

    // 5. cap.bundle.json Named Module Dictionary (`{id, h, m}`)
    let manifest = bman.CapBundleManifest.init(allocator);
    defer manifest.deinit();
    const id1 = try manifest.addModuleFromContent("page/home/index", "page/home/index.js", "export default function Home() {}");
    const id2 = try manifest.addModuleFromContent("app", "app.js", "import Home from './page/home/index.js';");
    if (id1 != 1 or id2 != 2 or manifest.count() != 2) return error.BadManifestIds;

    const bundle_json = try manifest.toJson(true);
    defer allocator.free(bundle_json);
    if (!json.validateJsonStrict(bundle_json)) return error.InvalidBundleJson;
    if (std.mem.indexOf(u8, bundle_json, "\"page/home/index\"") == null) return error.MissingHomeEntry;
    if (std.mem.indexOf(u8, bundle_json, "\"m\": \"page/home/index.js\"") == null) return error.MissingModulePath;
}
