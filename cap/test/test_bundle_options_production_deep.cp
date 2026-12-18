// Source: cp/cap/test/test_bundle_options_production_deep.cp
const std = @import("std");
import { test, expect_eq } from "cap:test";
import cap from "cap";
import {
    Format,
    parseFormat,
    GlobalCache,
    parseGlobalCache,
    OfflineMode,
    parseOfflineMode,
    NodeLinker,
    parseNodeLinker,
    WindowsOptions,
} from "cap:bundler";

fn main() {
    test("bundle_options: Format enum & ESM semantics", () => {
        const esm = parseFormat("esm") ?? unreachable;
        const cjs = parseFormat("cjs") ?? unreachable;
        expect_eq(esm.isESM(), true);
        expect_eq(esm.keepES6ImportExportSyntax(), true);
        expect_eq(esm.isAlwaysStrictMode(), true);
        expect_eq(cjs.isESM(), false);
        expect_eq(parseFormat("umd") == null, true);
    });

    test("bundle_options: GlobalCache policy matrix with/without node_modules", () => {
        const auto_gc = parseGlobalCache("auto") ?? unreachable;
        const force_gc = parseGlobalCache("force") ?? unreachable;
        const disable_gc = parseGlobalCache("disable") ?? unreachable;

        expect_eq(auto_gc.canUse(false), true);
        expect_eq(auto_gc.canUse(true), false);
        expect_eq(auto_gc.canInstall(), true);

        expect_eq(force_gc.allowVersionSpecifier(), true);
        expect_eq(force_gc.canUse(true), true);

        expect_eq(disable_gc.isEnabled(), false);
        expect_eq(disable_gc.canInstall(), false);
    });

    test("bundle_options: OfflineMode & NodeLinker parsing", () => {
        expect_eq((parseOfflineMode("offline") ?? unreachable) == OfflineMode.offline, true);
        expect_eq((parseOfflineMode("latest") ?? unreachable) == OfflineMode.latest, true);
        expect_eq((parseOfflineMode("online") ?? unreachable) == OfflineMode.online, true);
        expect_eq((parseNodeLinker("hoisted") ?? unreachable) == NodeLinker.hoisted, true);
        expect_eq((parseNodeLinker("isolated") ?? unreachable) == NodeLinker.isolated, true);
    });

    test("bundle_options: WindowsOptions defaults", () => {
        const w = WindowsOptions{ hide_console: true, title: "App" };
        expect_eq(w.hide_console, true);
        expect_eq(w.icon == null, true);
    });

    test("bundle_options: cap.bundle_options dynamic mount", () => {
        expect_eq((cap.bundler.parseFormat("iife") ?? unreachable) == Format.iife, true);
        expect_eq((cap.bundler.parseGlobalCache("fallback") ?? unreachable).canUse(true), true);
    });
}
