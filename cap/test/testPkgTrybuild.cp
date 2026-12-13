// cap/test/testPkgTrybuild.cp — Comprehensive tests for trybuild package
import { test, expect } from "cap:test";
import {
    TrybuildErrorKind,
    TrybuildError,
    UpdateMode,
    parseUpdateEnv,
    StrBuf,
    CanonicalPath,
    Directory,
    withExtensionInto,
    LineDiff,
    MessageWriter,
    Edition,
    Dependency,
    BuildManifest,
    buildRustflagsToml,
    FileLock,
    extractFeaturesFromFingerprint,
    ArtifactNameParts,
    Expected,
    globMatch,
    NormalizeContext,
    NormalizationLevel,
    normalizeDiagnostics,
    matchesAnyVariation,
    buildTestCommand,
    parseCargoJsonLine,
    CargoMessageReason,
    Outcome,
    Project,
    TestReport,
    CompileResult,
    evaluateTestCase,
    TargetDiagnostics,
    TestCases,
} from "trybuild";

test("trybuild: TestCases glob expansion, filtering, and Cargo manifest generation", () => {
    let tc = TestCases.new();
    defer tc.deinit();
    tc.pass("tests/ui/pass-*.rs");
    tc.compileFail("tests/ui/fail-*.rs");

    let candidates: [4]string = [
        "tests/ui/pass-basic.rs",
        "tests/ui/pass-generic.rs",
        "tests/ui/fail-borrow.rs",
        "tests/ui/other.rs",
    ];
    let expanded = tc.expand(candidates[0..4], "");
    defer expanded.deinit();
    expect(expanded.len == 3).toBe(true);
    expect(globMatch("tests/**/fail-*.rs", "tests/ui/fail-borrow.rs")).toBe(true);
    expect(globMatch("tests/ui/pass-*.rs", "tests/ui/fail-borrow.rs")).toBe(false);

    let proj = Project.new("my_crate_tests", "/repo/crate", "/repo/target/tests", "/repo");
    defer proj.deinit();
    proj.addFeature("serde");
    proj.addPathDependency("my_crate", "/repo/crate");

    let manifest = proj.buildManifest(expanded.data[0..expanded.len]);
    defer manifest.deinit();
    let toml_out = StrBuf.new();
    defer toml_out.deinit();
    manifest.toToml(*toml_out);
    let toml_s = toml_out.asSlice();
    expect(toml_s.len > 100).toBe(true);

    let flags_out = StrBuf.new();
    defer flags_out.deinit();
    let extra: [1]string = ["-Dwarnings"];
    buildRustflagsToml(*flags_out, extra[0..1], true);
    expect(flags_out.len() > 20).toBe(true);
});

test("trybuild: stderr normalization, registry rewriting, and variation matching", () => {
    let ctx = NormalizeContext.new("demo", "/home/dev/demo", "/home/dev", "tests/ui/fail.rs");
    defer ctx.deinit();

    const raw_stderr = "error[E0308]: mismatched types\n"
        + "  --> /home/dev/demo/tests/ui/fail.rs:12:5\n"
        + "   |\n"
        + "12 |     let x: i32 = \"hello\";\n"
        + "   |                  ^^^^^^^ expected `i32`, found `&str`\n"
        + "   = note: in /home/dev/.cargo/registry/src/index.crates.io-6f17d22bba15001f/serde-1.0.200/src/lib.rs\n"
        + "For more information about this error, try `rustc --explain E0308`.\n"
        + "error: could not compile `demo` (bin \"fail\") due to 1 previous error\n";

    let norm = StrBuf.new();
    defer norm.deinit();
    normalizeDiagnostics(raw_stderr, ctx, NormalizationLevel.Full, *norm);
    let ns = norm.asSlice();
    expect(ns.len > 0).toBe(true);

    const expected = "error[E0308]: mismatched types\n"
        + "  --> $DIR/tests/ui/fail.rs:12:5\n"
        + " |\n"
        + "12 |     let x: i32 = \"hello\";\n"
        + " |                  ^^^^^^^ expected `i32`, found `&str`\n"
        + " = note: in $CARGO/serde-1.0.200/src/lib.rs\n";

    expect(matchesAnyVariation(expected, raw_stderr, ctx)).toBe(true);

    let diff = LineDiff.compute("line1\nline2\n", "line1\nline3\n");
    defer diff.deinit();
    expect(diff.hasChanges()).toBe(true);
    expect(diff.delete_count == 1).toBe(true);
    expect(diff.insert_count == 1).toBe(true);
});

test("trybuild: evaluateTestCase, Cargo JSON parsing, flock, and feature extraction", () => {
    let proj = Project.new("demo", "/repo/demo", "/repo/target", "/repo");
    defer proj.deinit();
    proj.has_pass = true;
    proj.has_compile_fail = true;

    let writer = MessageWriter.new(false);
    defer writer.deinit();
    let report = TestReport.empty();

    let tc = TestCases.new();
    defer tc.deinit();
    tc.pass("tests/pass.rs");
    tc.compileFail("tests/fail.rs");
    let cands: [2]string = ["tests/pass.rs", "tests/fail.rs"];
    let exp = tc.expand(cands[0..2], "");
    defer exp.deinit();

    let o1 = evaluateTestCase(proj, exp.data[0], CompileResult.ok(""), null, *writer);
    report.record(o1);
    expect(o1 == Outcome.Passed).toBe(true);

    let o2 = evaluateTestCase(
        proj,
        exp.data[1],
        CompileResult.compileError("error[E0425]: cannot find value `x`\n"),
        "error[E0425]: cannot find value `x`\n",
        *writer,
    );
    report.record(o2);
    expect(o2 == Outcome.Passed).toBe(true);
    expect(report.allPassed()).toBe(true);

    const cargo_json = "{\"reason\":\"compiler-message\",\"target\":{\"name\":\"fail\"},\"message\":{\"level\":\"error\",\"rendered\":\"error: boom\"}}\n"
        + "{\"reason\":\"build-finished\",\"success\":false}\n";
    let diag = TargetDiagnostics.parseForTarget(cargo_json, "fail");
    defer diag.deinit();
    expect(diag.error_count == 1).toBe(true);

    let lock = FileLock.acquireExclusive("/tmp/trybuild.lock");
    expect(lock.isLocked()).toBe(true);
    lock.unlock();
    expect(lock.isLocked()).toBe(false);

    let feats = extractFeaturesFromFingerprint("--cfg feature=\"std\" --cfg feature=\"derive\"");
    defer feats.deinit();
    expect(feats.len == 2).toBe(true);

    let parts = ArtifactNameParts.parse("trybuild_test-0123456789abcdef");
    expect(parts.valid).toBe(true);
    expect(parts.base_name == "trybuild_test").toBe(true);
    expect(parseUpdateEnv("overwrite") == UpdateMode.Overwrite).toBe(true);
});
