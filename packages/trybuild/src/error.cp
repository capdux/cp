// packages/trybuild/src/error.cp — Diagnostic error types for trybuild test harness
// Ported 1:1 from crates.io/trybuild@1.0.127 (src/error.rs)

import { Vec } from "cap:collections";

/// Complete catalog of error kinds in `trybuild`.
pub enum TrybuildErrorKind {
    Cargo,
    CargoFail,
    Glob,
    Io,
    Metadata,
    Mismatch,
    Open,
    Pattern,
    PkgName,
    ProjectDir,
    ReadStderr,
    RunFailed,
    ShouldNotHaveCompiled,
    TomlDe,
    TomlSer,
    UpdateVar,
    WriteStderr,
}

/// Returns a human-readable default message for each `TrybuildErrorKind`.
pub fn errorKindDefaultMessage(kind: TrybuildErrorKind): string {
    match (kind) {
        TrybuildErrorKind.Cargo => return "failed to invoke cargo subprocess",
        TrybuildErrorKind.CargoFail => return "cargo reported an error",
        TrybuildErrorKind.Glob => return "failed to expand glob pattern",
        TrybuildErrorKind.Io => return "I/O error during test execution",
        TrybuildErrorKind.Metadata => return "failed to parse cargo metadata",
        TrybuildErrorKind.Mismatch => return "compiler stderr did not match expected .stderr file",
        TrybuildErrorKind.Open => return "failed to open test file",
        TrybuildErrorKind.Pattern => return "invalid glob pattern syntax",
        TrybuildErrorKind.PkgName => return "could not determine package name",
        TrybuildErrorKind.ProjectDir => return "could not determine project directory",
        TrybuildErrorKind.ReadStderr => return "failed to read expected .stderr file",
        TrybuildErrorKind.RunFailed => return "test binary exited with non-zero status",
        TrybuildErrorKind.ShouldNotHaveCompiled => return "expected test case to fail to compile, but it succeeded",
        TrybuildErrorKind.TomlDe => return "failed to deserialize Cargo.toml manifest",
        TrybuildErrorKind.TomlSer => return "failed to serialize Cargo.toml manifest",
        TrybuildErrorKind.UpdateVar => return "unrecognized value of TRYBUILD environment variable",
        TrybuildErrorKind.WriteStderr => return "failed to write .stderr file",
    }
}

/// Returns a stable error code identifier for each `TrybuildErrorKind`.
pub fn errorKindCode(kind: TrybuildErrorKind): string {
    match (kind) {
        TrybuildErrorKind.Cargo => return "TB001",
        TrybuildErrorKind.CargoFail => return "TB002",
        TrybuildErrorKind.Glob => return "TB003",
        TrybuildErrorKind.Io => return "TB004",
        TrybuildErrorKind.Metadata => return "TB005",
        TrybuildErrorKind.Mismatch => return "TB006",
        TrybuildErrorKind.Open => return "TB007",
        TrybuildErrorKind.Pattern => return "TB008",
        TrybuildErrorKind.PkgName => return "TB009",
        TrybuildErrorKind.ProjectDir => return "TB010",
        TrybuildErrorKind.ReadStderr => return "TB011",
        TrybuildErrorKind.RunFailed => return "TB012",
        TrybuildErrorKind.ShouldNotHaveCompiled => return "TB013",
        TrybuildErrorKind.TomlDe => return "TB014",
        TrybuildErrorKind.TomlSer => return "TB015",
        TrybuildErrorKind.UpdateVar => return "TB016",
        TrybuildErrorKind.WriteStderr => return "TB017",
    }
}

/// Structured error returned by trybuild preparation and test execution stages.
pub struct TrybuildError {
    pub kind: TrybuildErrorKind;
    pub message: string;
    pub path: string;
    pub detail: string;

    pub static fn new(kind: TrybuildErrorKind): TrybuildError {
        return TrybuildError {
            kind: kind,
            message: errorKindDefaultMessage(kind),
            path: "",
            detail: "",
        };
    }

    pub static fn withDetail(kind: TrybuildErrorKind, detail: string): TrybuildError {
        return TrybuildError {
            kind: kind,
            message: errorKindDefaultMessage(kind),
            path: "",
            detail: detail,
        };
    }

    pub static fn withPath(kind: TrybuildErrorKind, path: string, detail: string): TrybuildError {
        return TrybuildError {
            kind: kind,
            message: errorKindDefaultMessage(kind),
            path: path,
            detail: detail,
        };
    }

    pub fn code(): string {
        return errorKindCode(_.kind);
    }

    pub fn isTestFailure(): bool {
        return _.kind == TrybuildErrorKind.Mismatch
            || _.kind == TrybuildErrorKind.RunFailed
            || _.kind == TrybuildErrorKind.ShouldNotHaveCompiled
            || _.kind == TrybuildErrorKind.CargoFail;
    }

    pub fn isPrepareFailure(): bool {
        return !_.isTestFailure();
    }

    pub fn hasPath(): bool {
        return _.path.len > 0;
    }

    pub fn hasDetail(): bool {
        return _.detail.len > 0;
    }
}

/// Collection of errors accumulated across a trybuild run.
pub struct ErrorList {
    pub items: Vec<TrybuildError>;

    pub static fn new(): ErrorList {
        return ErrorList {
            items: Vec<TrybuildError>.new(),
        };
    }

    pub fn deinit(*_) {
        _.items.deinit();
    }

    pub fn push(*_, err: TrybuildError) {
        _.items.push(err);
    }

    pub fn len(): usize {
        return _.items.len;
    }

    pub fn isEmpty(): bool {
        return _.items.len == 0;
    }

    pub fn hasKind(kind: TrybuildErrorKind): bool {
        let i: usize = 0;
        while (i < _.items.len) {
            if (_.items.data[i].kind == kind) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn clear(*_) {
        _.items.clear();
    }
}
