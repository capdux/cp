// Source: npm/interpret@3.1.1 (https://github.com/gulpjs/interpret, MIT) | Upstream LOC: 544 -> CP LOC: 563 (103.5%)
const std = @import("std");
import { relativePosix } from "cap:path";

pub const CJS_STUB: []const u8 = "cjs-stub";
pub const MJS_STUB: []const u8 = "mjs-stub";

pub const MatcherFn = *const fn ([]const u8) bool;

// Full-extension matchers (matching upstream interpret@3.1.1)
pub fn endsInJsx(filename: []const u8): bool {
    return std.mem.endsWith(u8, filename, ".jsx");
}
pub fn endsInTs(filename: []const u8): bool {
    return std.mem.endsWith(u8, filename, ".ts");
}
pub fn endsInTsx(filename: []const u8): bool {
    return std.mem.endsWith(u8, filename, ".tsx");
}
pub fn endsInBabelJs(filename: []const u8): bool {
    return std.mem.endsWith(u8, filename, ".babel.js");
}
pub fn endsInBabelJsx(filename: []const u8): bool {
    return std.mem.endsWith(u8, filename, ".babel.jsx");
}
pub fn endsInBabelTs(filename: []const u8): bool {
    return std.mem.endsWith(u8, filename, ".babel.ts");
}
pub fn endsInBabelTsx(filename: []const u8): bool {
    return std.mem.endsWith(u8, filename, ".babel.tsx");
}
pub fn endsInEsbuildJs(filename: []const u8): bool {
    return std.mem.endsWith(u8, filename, ".esbuild.js");
}
pub fn endsInEsbuildJsx(filename: []const u8): bool {
    return std.mem.endsWith(u8, filename, ".esbuild.jsx");
}
pub fn endsInEsbuildTs(filename: []const u8): bool {
    return std.mem.endsWith(u8, filename, ".esbuild.ts");
}
pub fn endsInEsbuildTsx(filename: []const u8): bool {
    return std.mem.endsWith(u8, filename, ".esbuild.tsx");
}
pub fn endsInSucraseJs(filename: []const u8): bool {
    return std.mem.endsWith(u8, filename, ".sucrase.js");
}
pub fn endsInSucraseJsx(filename: []const u8): bool {
    return std.mem.endsWith(u8, filename, ".sucrase.jsx");
}
pub fn endsInSucraseTs(filename: []const u8): bool {
    return std.mem.endsWith(u8, filename, ".sucrase.ts");
}
pub fn endsInSucraseTsx(filename: []const u8): bool {
    return std.mem.endsWith(u8, filename, ".sucrase.tsx");
}
pub fn endsInSwcJs(filename: []const u8): bool {
    return std.mem.endsWith(u8, filename, ".swc.js");
}
pub fn endsInSwcJsx(filename: []const u8): bool {
    return std.mem.endsWith(u8, filename, ".swc.jsx");
}
pub fn endsInSwcTs(filename: []const u8): bool {
    return std.mem.endsWith(u8, filename, ".swc.ts");
}
pub fn endsInSwcTsx(filename: []const u8): bool {
    return std.mem.endsWith(u8, filename, ".swc.tsx");
}

/// Checks if `file` relative to `cwd` lies inside a `node_modules` path segment.
pub fn isNodeModules(cwd: []const u8, file: []const u8): bool {
    let buf: [4096]u8 = undefined;
    const rel = relativePosix(cwd, file, &buf);
    return std.mem.indexOf(u8, rel, "node_modules") != null;
}

/// Formats esbuild target string (`"node" + version[1..]`) matching upstream.
pub fn buildEsbuildTarget(alloc: std.mem.Allocator, node_version: []const u8): ![]u8 {
    const stripped = if (node_version.len > 0 and node_version[0] == 'v') node_version[1..] else node_version;
    return std.mem.concat(alloc, u8, &.{ "node", stripped });
}

pub enum HookKind {
    NativeNull,
    SimpleModule,
    StubModule,
    BabelRegister,
    EsbuildRegister,
    EsmLoader,
    SucraseRegisterJS,
    SucraseRegisterJSX,
    SucraseRegisterTS,
    SucraseRegisterTSX,
    SwcRegister,
    TomlInstall,
}

pub enum ParserSyntax {
    None,
    Ecmascript,
    Typescript,
}

pub const LoaderSpec = struct {
    module: []const u8,
    hook: HookKind = .SimpleModule,
    target_ext: []const u8 = "",
    matcher: MatcherFn? = null,
    presets: []const []const u8 = &.{},
    is_tsx: bool = false,
    all_extensions: bool = false,
    syntax: ParserSyntax = .None,
    jsx: bool = false,
    tsx: bool = false,
    ignore_node_modules: bool = false,
    root_mode: []const u8 = "",
};

pub const ExtensionEntry = struct {
    ext: []const u8,
    is_js_variant: bool,
    is_native_null: bool,
    loaders: []const LoaderSpec,
};

const PRESETS_ENV: [1][]const u8 = .{ "@babel/preset-env" };
const PRESETS_ENV_REACT: [2][]const u8 = .{ "@babel/preset-env", "@babel/preset-react" };
const PRESETS_ENV_TS: [2][]const u8 = .{ "@babel/preset-env", "@babel/preset-typescript" };
const PRESETS_ENV_REACT_TS: [3][]const u8 = .{
    "@babel/preset-env",
    "@babel/preset-react",
    "@babel/preset-typescript",
};

const LOADERS_BABEL_JS: [1]LoaderSpec = .{
    LoaderSpec{
        module: "@babel/register",
        hook: .BabelRegister,
        target_ext: ".js",
        matcher: &endsInBabelJs,
        presets: &PRESETS_ENV,
        root_mode: "upward-optional",
    },
};

const LOADERS_BABEL_JSX: [1]LoaderSpec = .{
    LoaderSpec{
        module: "@babel/register",
        hook: .BabelRegister,
        target_ext: ".jsx",
        matcher: &endsInBabelJsx,
        presets: &PRESETS_ENV_REACT,
        root_mode: "upward-optional",
    },
};

const LOADERS_BABEL_TS: [1]LoaderSpec = .{
    LoaderSpec{
        module: "@babel/register",
        hook: .BabelRegister,
        target_ext: ".ts",
        matcher: &endsInBabelTs,
        presets: &PRESETS_ENV_TS,
        root_mode: "upward-optional",
    },
};

const LOADERS_BABEL_TSX: [1]LoaderSpec = .{
    LoaderSpec{
        module: "@babel/register",
        hook: .BabelRegister,
        target_ext: ".tsx",
        matcher: &endsInBabelTsx,
        presets: &PRESETS_ENV_REACT_TS,
        is_tsx: true,
        all_extensions: true,
        root_mode: "upward-optional",
    },
};

const LOADERS_CJS: [1]LoaderSpec = .{
    LoaderSpec{
        module: CJS_STUB,
        hook: .StubModule,
        target_ext: ".cjs",
    },
};

const LOADERS_COFFEE: [1]LoaderSpec = .{
    LoaderSpec{
        module: "coffeescript/register",
        hook: .SimpleModule,
    },
};

const LOADERS_ESBUILD_JS: [1]LoaderSpec = .{
    LoaderSpec{
        module: "esbuild-register/dist/node",
        hook: .EsbuildRegister,
        target_ext: ".js",
        matcher: &endsInEsbuildJs,
    },
};

const LOADERS_ESBUILD_JSX: [1]LoaderSpec = .{
    LoaderSpec{
        module: "esbuild-register/dist/node",
        hook: .EsbuildRegister,
        target_ext: ".jsx",
        matcher: &endsInEsbuildJsx,
    },
};

const LOADERS_ESBUILD_TS: [1]LoaderSpec = .{
    LoaderSpec{
        module: "esbuild-register/dist/node",
        hook: .EsbuildRegister,
        target_ext: ".ts",
        matcher: &endsInEsbuildTs,
    },
};

const LOADERS_ESBUILD_TSX: [1]LoaderSpec = .{
    LoaderSpec{
        module: "esbuild-register/dist/node",
        hook: .EsbuildRegister,
        target_ext: ".tsx",
        matcher: &endsInEsbuildTsx,
    },
};

const LOADERS_ESM_JS: [1]LoaderSpec = .{
    LoaderSpec{
        module: "esm",
        hook: .EsmLoader,
        target_ext: ".js",
    },
};

const LOADERS_JSON5: [1]LoaderSpec = .{
    LoaderSpec{
        module: "json5/lib/register",
        hook: .SimpleModule,
    },
};

const LOADERS_JSX: [2]LoaderSpec = .{
    LoaderSpec{
        module: "@babel/register",
        hook: .BabelRegister,
        target_ext: ".jsx",
        matcher: &endsInJsx,
        presets: &PRESETS_ENV_REACT,
        root_mode: "upward-optional",
    },
    LoaderSpec{
        module: "sucrase/register/jsx",
        hook: .SimpleModule,
    },
};

const LOADERS_MDX: [1]LoaderSpec = .{
    LoaderSpec{
        module: "@mdx-js/register",
        hook: .SimpleModule,
    },
};

const LOADERS_MJS: [1]LoaderSpec = .{
    LoaderSpec{
        module: MJS_STUB,
        hook: .StubModule,
        target_ext: ".mjs",
    },
};

const LOADERS_SUCRASE_JS: [1]LoaderSpec = .{
    LoaderSpec{
        module: "sucrase/dist/register",
        hook: .SucraseRegisterJS,
        target_ext: ".js",
        matcher: &endsInSucraseJs,
    },
};

const LOADERS_SUCRASE_JSX: [1]LoaderSpec = .{
    LoaderSpec{
        module: "sucrase/dist/register",
        hook: .SucraseRegisterJSX,
        target_ext: ".jsx",
        matcher: &endsInSucraseJsx,
    },
};

const LOADERS_SUCRASE_TS: [1]LoaderSpec = .{
    LoaderSpec{
        module: "sucrase/dist/register",
        hook: .SucraseRegisterTS,
        target_ext: ".ts",
        matcher: &endsInSucraseTs,
    },
};

const LOADERS_SUCRASE_TSX: [1]LoaderSpec = .{
    LoaderSpec{
        module: "sucrase/dist/register",
        hook: .SucraseRegisterTSX,
        target_ext: ".tsx",
        matcher: &endsInSucraseTsx,
    },
};

const LOADERS_SWC_JS: [1]LoaderSpec = .{
    LoaderSpec{
        module: "@swc/register",
        hook: .SwcRegister,
        target_ext: ".js",
        matcher: &endsInSwcJs,
        syntax: .Ecmascript,
        ignore_node_modules: true,
    },
};

const LOADERS_SWC_JSX: [1]LoaderSpec = .{
    LoaderSpec{
        module: "@swc/register",
        hook: .SwcRegister,
        target_ext: ".jsx",
        matcher: &endsInSwcJsx,
        syntax: .Ecmascript,
        jsx: true,
        ignore_node_modules: true,
    },
};

const LOADERS_SWC_TS: [1]LoaderSpec = .{
    LoaderSpec{
        module: "@swc/register",
        hook: .SwcRegister,
        target_ext: ".ts",
        matcher: &endsInSwcTs,
        syntax: .Typescript,
        ignore_node_modules: true,
    },
};

const LOADERS_SWC_TSX: [1]LoaderSpec = .{
    LoaderSpec{
        module: "@swc/register",
        hook: .SwcRegister,
        target_ext: ".tsx",
        matcher: &endsInSwcTsx,
        syntax: .Typescript,
        tsx: true,
        ignore_node_modules: true,
    },
};

const LOADERS_TOML: [1]LoaderSpec = .{
    LoaderSpec{
        module: "toml-require",
        hook: .TomlInstall,
    },
};

const LOADERS_TS: [5]LoaderSpec = .{
    LoaderSpec{
        module: "ts-node/register",
        hook: .SimpleModule,
    },
    LoaderSpec{
        module: "sucrase/register/ts",
        hook: .SimpleModule,
    },
    LoaderSpec{
        module: "@babel/register",
        hook: .BabelRegister,
        target_ext: ".ts",
        matcher: &endsInTs,
        presets: &PRESETS_ENV_TS,
        root_mode: "upward-optional",
    },
    LoaderSpec{
        module: "esbuild-register/dist/node",
        hook: .EsbuildRegister,
        target_ext: ".ts",
        matcher: &endsInTs,
    },
    LoaderSpec{
        module: "@swc/register",
        hook: .SwcRegister,
        target_ext: ".ts",
        matcher: &endsInTs,
        syntax: .Typescript,
        ignore_node_modules: true,
    },
};

const LOADERS_CTS: [1]LoaderSpec = .{
    LoaderSpec{
        module: "ts-node/register",
        hook: .SimpleModule,
    },
};

const LOADERS_TSX: [5]LoaderSpec = .{
    LoaderSpec{
        module: "ts-node/register",
        hook: .SimpleModule,
    },
    LoaderSpec{
        module: "sucrase/register/tsx",
        hook: .SimpleModule,
    },
    LoaderSpec{
        module: "@babel/register",
        hook: .BabelRegister,
        target_ext: ".tsx",
        matcher: &endsInTsx,
        presets: &PRESETS_ENV_REACT_TS,
        is_tsx: true,
        all_extensions: true,
        root_mode: "upward-optional",
    },
    LoaderSpec{
        module: "esbuild-register/dist/node",
        hook: .EsbuildRegister,
        target_ext: ".tsx",
        matcher: &endsInTsx,
    },
    LoaderSpec{
        module: "@swc/register",
        hook: .SwcRegister,
        target_ext: ".tsx",
        matcher: &endsInTsx,
        syntax: .Typescript,
        tsx: true,
        ignore_node_modules: true,
    },
};

const LOADERS_YAML: [1]LoaderSpec = .{
    LoaderSpec{
        module: "yaml-hook/register",
        hook: .SimpleModule,
    },
};

pub const EXTENSIONS: [33]ExtensionEntry = .{
    ExtensionEntry{ ext: ".babel.js", is_js_variant: true, is_native_null: false, loaders: &LOADERS_BABEL_JS },
    ExtensionEntry{ ext: ".babel.jsx", is_js_variant: true, is_native_null: false, loaders: &LOADERS_BABEL_JSX },
    ExtensionEntry{ ext: ".babel.ts", is_js_variant: true, is_native_null: false, loaders: &LOADERS_BABEL_TS },
    ExtensionEntry{ ext: ".babel.tsx", is_js_variant: true, is_native_null: false, loaders: &LOADERS_BABEL_TSX },
    ExtensionEntry{ ext: ".cjs", is_js_variant: true, is_native_null: false, loaders: &LOADERS_CJS },
    ExtensionEntry{ ext: ".coffee", is_js_variant: true, is_native_null: false, loaders: &LOADERS_COFFEE },
    ExtensionEntry{ ext: ".coffee.md", is_js_variant: true, is_native_null: false, loaders: &LOADERS_COFFEE },
    ExtensionEntry{ ext: ".esbuild.js", is_js_variant: true, is_native_null: false, loaders: &LOADERS_ESBUILD_JS },
    ExtensionEntry{ ext: ".esbuild.jsx", is_js_variant: true, is_native_null: false, loaders: &LOADERS_ESBUILD_JSX },
    ExtensionEntry{ ext: ".esbuild.ts", is_js_variant: true, is_native_null: false, loaders: &LOADERS_ESBUILD_TS },
    ExtensionEntry{ ext: ".esbuild.tsx", is_js_variant: true, is_native_null: false, loaders: &LOADERS_ESBUILD_TSX },
    ExtensionEntry{ ext: ".esm.js", is_js_variant: true, is_native_null: false, loaders: &LOADERS_ESM_JS },
    ExtensionEntry{ ext: ".js", is_js_variant: true, is_native_null: true, loaders: &.{} },
    ExtensionEntry{ ext: ".json", is_js_variant: false, is_native_null: true, loaders: &.{} },
    ExtensionEntry{ ext: ".json5", is_js_variant: false, is_native_null: false, loaders: &LOADERS_JSON5 },
    ExtensionEntry{ ext: ".jsx", is_js_variant: true, is_native_null: false, loaders: &LOADERS_JSX },
    ExtensionEntry{ ext: ".litcoffee", is_js_variant: true, is_native_null: false, loaders: &LOADERS_COFFEE },
    ExtensionEntry{ ext: ".mdx", is_js_variant: true, is_native_null: false, loaders: &LOADERS_MDX },
    ExtensionEntry{ ext: ".mjs", is_js_variant: true, is_native_null: false, loaders: &LOADERS_MJS },
    ExtensionEntry{ ext: ".node", is_js_variant: false, is_native_null: true, loaders: &.{} },
    ExtensionEntry{ ext: ".sucrase.js", is_js_variant: true, is_native_null: false, loaders: &LOADERS_SUCRASE_JS },
    ExtensionEntry{ ext: ".sucrase.jsx", is_js_variant: true, is_native_null: false, loaders: &LOADERS_SUCRASE_JSX },
    ExtensionEntry{ ext: ".sucrase.ts", is_js_variant: true, is_native_null: false, loaders: &LOADERS_SUCRASE_TS },
    ExtensionEntry{ ext: ".sucrase.tsx", is_js_variant: true, is_native_null: false, loaders: &LOADERS_SUCRASE_TSX },
    ExtensionEntry{ ext: ".swc.js", is_js_variant: true, is_native_null: false, loaders: &LOADERS_SWC_JS },
    ExtensionEntry{ ext: ".swc.jsx", is_js_variant: true, is_native_null: false, loaders: &LOADERS_SWC_JSX },
    ExtensionEntry{ ext: ".swc.ts", is_js_variant: true, is_native_null: false, loaders: &LOADERS_SWC_TS },
    ExtensionEntry{ ext: ".swc.tsx", is_js_variant: true, is_native_null: false, loaders: &LOADERS_SWC_TSX },
    ExtensionEntry{ ext: ".toml", is_js_variant: false, is_native_null: false, loaders: &LOADERS_TOML },
    ExtensionEntry{ ext: ".ts", is_js_variant: true, is_native_null: false, loaders: &LOADERS_TS },
    ExtensionEntry{ ext: ".cts", is_js_variant: false, is_native_null: false, loaders: &LOADERS_CTS },
    ExtensionEntry{ ext: ".tsx", is_js_variant: true, is_native_null: false, loaders: &LOADERS_TSX },
    ExtensionEntry{ ext: ".yaml", is_js_variant: false, is_native_null: false, loaders: &LOADERS_YAML },
};

pub const YML_ENTRY = ExtensionEntry{
    ext: ".yml",
    is_js_variant: false,
    is_native_null: false,
    loaders: &LOADERS_YAML,
};

pub const JS_VARIANT_EXTENSIONS: [27][]const u8 = .{
    ".js",
    ".babel.js",
    ".babel.jsx",
    ".babel.ts",
    ".babel.tsx",
    ".esbuild.js",
    ".esbuild.jsx",
    ".esbuild.ts",
    ".esbuild.tsx",
    ".cjs",
    ".coffee",
    ".coffee.md",
    ".esm.js",
    ".jsx",
    ".litcoffee",
    ".mdx",
    ".mjs",
    ".sucrase.js",
    ".sucrase.jsx",
    ".sucrase.ts",
    ".sucrase.tsx",
    ".swc.js",
    ".swc.jsx",
    ".swc.ts",
    ".swc.tsx",
    ".ts",
    ".tsx",
};

pub fn allExtensions(): []const ExtensionEntry {
    return &EXTENSIONS;
}

pub fn allJsVariantExtensions(): []const []const u8 {
    return &JS_VARIANT_EXTENSIONS;
}

pub fn lookupExtension(ext: []const u8): ExtensionEntry? {
    if (std.mem.eql(u8, ext, ".yml")) return YML_ENTRY;
    for (i of 0..EXTENSIONS.len) {
        if (std.mem.eql(u8, EXTENSIONS[i].ext, ext)) return EXTENSIONS[i];
    }
    return null;
}

pub fn lookupJsVariant(ext: []const u8): ExtensionEntry? {
    if (entry := lookupExtension(ext)) {
        if (entry.is_js_variant) return entry;
    }
    return null;
}

pub fn isJsVariant(ext: []const u8): bool {
    return lookupJsVariant(ext) != null;
}

/// Finds the longest matching extension entry for `filename` (e.g. `gulpfile.babel.ts` -> `.babel.ts`).
pub fn matchExtensionForFile(filename: []const u8): ExtensionEntry? {
    let best: ExtensionEntry? = null;
    let best_len: usize = 0;
    for (i of 0..EXTENSIONS.len) {
        const e = EXTENSIONS[i];
        if (e.ext.len > best_len and std.mem.endsWith(u8, filename, e.ext)) {
            best = e;
            best_len = e.ext.len;
        }
    }
    if (YML_ENTRY.ext.len > best_len and std.mem.endsWith(u8, filename, YML_ENTRY.ext)) {
        best = YML_ENTRY;
    }
    return best;
}
