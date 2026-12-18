// packages/trybuild/src/run.cp — TestCases API, Project runner, and UI test outcome evaluation
// Ported 1:1 from crates.io/trybuild@1.0.127 (src/run.rs & src/lib.rs)

import { CpVec } from "cap:col";
import { StrBuf, Directory, UpdateMode, withExtensionInto, strEquals } from "./env_path.cp";
import { TrybuildError, TrybuildErrorKind } from "./error.cp";
import { Expected, TestSpec, ExpandedTest, expectedLabel, expandTestSpecs, filterExpandedTests } from "./expand.cp";
import { Edition, BuildManifest, Dependency } from "./manifest.cp";
import { NormalizeContext, NormalizationLevel, normalizeDiagnostics, matchesAnyVariation } from "./normalize.cp";
import { MessageWriter, MessageLevel } from "./term_message.cp";
import { CargoCommand, buildTestCommand, buildAllTestsCommand, runTestCommand, parseCargoJsonLine, CargoMessageReason } from "./cargo.cp";
import { splitLines } from "./diff.cp";

/// Individual test execution outcome matching `trybuild/src/run.rs::Outcome`.
pub enum Outcome {
    Passed,
    FailedToBuild,
    ShouldNotHaveCompiled,
    StderrMismatch,
    StderrWipCreated,
    StderrOverwritten,
    RunFailed,
}

/// Returns true if an `Outcome` counts as a test suite pass.
pub fn outcomeIsSuccess(o: Outcome): bool {
    return o == Outcome.Passed || o == Outcome.StderrOverwritten;
}

/// Path dependency entry recorded on a trybuild `Project`.
pub struct PathDependency {
    pub name: string;
    pub normalized_path: string;

    pub static fn new(name: string, normalized_path: string): PathDependency {
        return PathDependency {
            name: name,
            normalized_path: normalized_path,
        };
    }
}

/// Trybuild scratch project metadata used to compile and evaluate UI tests.
pub struct Project {
    pub dir: Directory;
    pub source_dir: Directory;
    pub target_dir: Directory;
    pub name: string;
    pub edition: Edition;
    pub update: UpdateMode;
    pub has_pass: bool;
    pub has_compile_fail: bool;
    pub features: CpVec<string>;
    pub workspace: Directory;
    pub path_dependencies: CpVec<PathDependency>;
    pub keep_going: bool;

    pub static fn new(name: string, source_dir: string, target_dir: string, workspace: string): Project {
        return Project {
            dir: Directory.new(target_dir),
            source_dir: Directory.new(source_dir),
            target_dir: Directory.new(target_dir),
            name: name,
            edition: Edition.E2021,
            update: UpdateMode.Wip,
            has_pass: false,
            has_compile_fail: false,
            features: CpVec<string>.new(),
            workspace: Directory.new(workspace),
            path_dependencies: CpVec<PathDependency>.new(),
            keep_going: true,
        };
    }

    pub fn deinit(*_) {
        _.features.deinit();
        _.path_dependencies.deinit();
    }

    pub fn addFeature(*_, feat: string) {
        _.features.push(feat);
    }

    pub fn addPathDependency(*_, name: string, path: string) {
        _.path_dependencies.push(PathDependency.new(name, path));
    }

    pub fn makeNormalizeContext(input_file: string): NormalizeContext {
        let ctx = NormalizeContext.new(_.name, _.source_dir.path, _.workspace.path, input_file);
        ctx.target_dir = _.target_dir.path;
        let i: usize = 0;
        while (i < _.path_dependencies.len) {
            ctx.addPathDependency(_.path_dependencies.data[i].name, _.path_dependencies.data[i].normalized_path);
            i += 1;
        }
        return ctx;
    }

    /// Generates the scratch `BuildManifest` for the given expanded tests.
    pub fn buildManifest(tests: []const ExpandedTest): BuildManifest {
        let m = BuildManifest.new(_.name, _.edition);
        let i: usize = 0;
        while (i < tests.len) {
            m.addBin(tests[i].name, tests[i].path);
            i += 1;
        }
        let fi: usize = 0;
        while (fi < _.features.len) {
            m.addFeature(_.features.data[fi]);
            fi += 1;
        }
        let di: usize = 0;
        while (di < _.path_dependencies.len) {
            let pd = _.path_dependencies.data[di];
            m.addDependency(Dependency.fromPath(pd.name, pd.normalized_path));
            di += 1;
        }
        return m;
    }
}

/// Summary report of executing a batch of trybuild UI tests.
pub struct TestReport {
    pub total: usize;
    pub passed: usize;
    pub failed: usize;
    pub wip_created: usize;
    pub overwritten: usize;

    pub static fn empty(): TestReport {
        return TestReport {
            total: 0,
            passed: 0,
            failed: 0,
            wip_created: 0,
            overwritten: 0,
        };
    }

    pub fn record(*_, outcome: Outcome) {
        _.total += 1;
        match (outcome) {
            Outcome.Passed => _.passed += 1,
            Outcome.StderrOverwritten => {
                _.passed += 1;
                _.overwritten += 1;
            },
            Outcome.StderrWipCreated => {
                _.failed += 1;
                _.wip_created += 1;
            },
            Outcome.FailedToBuild => _.failed += 1,
            Outcome.ShouldNotHaveCompiled => _.failed += 1,
            Outcome.StderrMismatch => _.failed += 1,
            Outcome.RunFailed => _.failed += 1,
        }
    }

    pub fn allPassed(): bool {
        return _.failed == 0;
    }
}

/// Simulated or captured compiler execution result for evaluating a single UI test.
pub struct CompileResult {
    pub compile_success: bool;
    pub run_success: bool;
    pub stderr: string;
    pub stdout: string;
    pub warnings: string;

    pub static fn ok(stdout: string): CompileResult {
        return CompileResult {
            compile_success: true,
            run_success: true,
            stderr: "",
            stdout: stdout,
            warnings: "",
        };
    }

    pub static fn compileError(stderr: string): CompileResult {
        return CompileResult {
            compile_success: false,
            run_success: false,
            stderr: stderr,
            stdout: "",
            warnings: "",
        };
    }

    pub static fn runtimeError(stdout: string, stderr: string): CompileResult {
        return CompileResult {
            compile_success: true,
            run_success: false,
            stderr: stderr,
            stdout: stdout,
            warnings: "",
        };
    }
}

/// Evaluates a single `ExpandedTest` against its `CompileResult` and optional expected `.stderr` snapshot.
pub fn evaluateTestCase(
    project: Project,
    t: ExpandedTest,
    res: CompileResult,
    expected_stderr: string?,
    writer: *MessageWriter,
): Outcome {
    let show_exp = project.has_pass && project.has_compile_fail;
    writer.beginTest(t.path, expectedLabel(t.expected), show_exp);

    if (t.expected == Expected.Pass) {
        if (!res.compile_success) {
            writer.failedToBuild(res.stderr);
            return Outcome.FailedToBuild;
        }
        if (!res.run_success) {
            writer.failOutput(MessageLevel.Failure, res.stdout);
            writer.testFail(TrybuildError.new(TrybuildErrorKind.RunFailed));
            return Outcome.RunFailed;
        }
        if (res.warnings.len > 0) {
            writer.warnings(res.warnings);
        }
        writer.ok();
        return Outcome.Passed;
    }

    // Expected.CompileFail
    if (res.compile_success) {
        writer.shouldNotHaveCompiled();
        return Outcome.ShouldNotHaveCompiled;
    }

    let ctx = project.makeNormalizeContext(t.path);
    defer ctx.deinit();

    let norm_actual = StrBuf.new();
    defer norm_actual.deinit();
    normalizeDiagnostics(res.stderr, ctx, NormalizationLevel.Full, *norm_actual);

    let stderr_path = StrBuf.new();
    defer stderr_path.deinit();
    withExtensionInto(*stderr_path, t.path, "stderr");

    if (exp := expected_stderr) {
        if (matchesAnyVariation(exp, res.stderr, ctx)) {
            writer.ok();
            return Outcome.Passed;
        }
        if (project.update == UpdateMode.Overwrite) {
            writer.overwriteStderr(stderr_path.asSlice(), norm_actual.asSlice());
            return Outcome.StderrOverwritten;
        }
        writer.mismatch(exp, norm_actual.asSlice());
        return Outcome.StderrMismatch;
    }

    // No expected .stderr file exists yet
    if (project.update == UpdateMode.Overwrite) {
        writer.overwriteStderr(stderr_path.asSlice(), norm_actual.asSlice());
        return Outcome.StderrOverwritten;
    }
    let wip_path = StrBuf.new();
    defer wip_path.deinit();
    wip_path.pushStr("wip/");
    wip_path.pushStr(stderr_path.asSlice());
    writer.writeStderrWip(wip_path.asSlice(), stderr_path.asSlice(), norm_actual.asSlice());
    return Outcome.StderrWipCreated;
}

/// Extracts all compiler error and warning messages for a given target from a multi-line Cargo JSON log.
pub struct TargetDiagnostics {
    pub errors: StrBuf;
    pub warnings: StrBuf;
    pub error_count: usize;
    pub warning_count: usize;

    pub static fn parseForTarget(cargo_json_output: string, target_name: string): TargetDiagnostics {
        let diag = TargetDiagnostics {
            errors: StrBuf.new(),
            warnings: StrBuf.new(),
            error_count: 0,
            warning_count: 0,
        };
        let lines = splitLines(cargo_json_output);
        defer lines.deinit();
        let i: usize = 0;
        while (i < lines.len) {
            let msg = parseCargoJsonLine(lines.data[i]);
            if (msg.reason == CargoMessageReason.CompilerMessage) {
                if (target_name.len == 0 || strEquals(msg.target_name, target_name)) {
                    if (msg.isError()) {
                        diag.errors.pushLine(msg.rendered);
                        diag.error_count += 1;
                    } else if (msg.isWarning()) {
                        diag.warnings.pushLine(msg.rendered);
                        diag.warning_count += 1;
                    }
                }
            }
            i += 1;
        }
        return diag;
    }

    pub fn deinit(*_) {
        _.errors.deinit();
        _.warnings.deinit();
    }
}

/// Primary public entry point matching `trybuild::TestCases`.
///
/// Users register `.pass("tests/ui/*.rs")` and `.compileFail("tests/ui/err-*.rs")`
/// specs, then expand and execute them against a `Project`.
pub struct TestCases {
    pub specs: CpVec<TestSpec>;
    pub has_pass: bool;
    pub has_compile_fail: bool;

    pub static fn new(): TestCases {
        return TestCases {
            specs: CpVec<TestSpec>.new(),
            has_pass: false,
            has_compile_fail: false,
        };
    }

    pub fn deinit(*_) {
        _.specs.deinit();
    }

    /// Registers a test file or glob pattern expected to compile and run successfully.
    pub fn pass(*_, path: string) {
        _.specs.push(TestSpec.pass(path));
        _.has_pass = true;
    }

    /// Registers a test file or glob pattern expected to fail compilation with matching `.stderr`.
    pub fn compileFail(*_, path: string) {
        _.specs.push(TestSpec.compileFail(path));
        _.has_compile_fail = true;
    }

    pub fn len(): usize {
        return _.specs.len;
    }

    pub fn isEmpty(): bool {
        return _.specs.len == 0;
    }

    /// Expands all registered test specs against a candidate file list and optional filter.
    pub fn expand(candidates: []const string, filter_substr: string): CpVec<ExpandedTest> {
        let all = expandTestSpecs(_.specs.data[0.._.specs.len], candidates);
        if (filter_substr.len == 0) {
            return all;
        }
        defer all.deinit();
        return filterExpandedTests(all.data[0..all.len], filter_substr);
    }
}
