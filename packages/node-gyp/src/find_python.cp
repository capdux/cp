// packages/node-gyp/src/find_python.cp
// Pure-CP port of node-gyp `lib/find-python.js` PythonFinder.

const std = @import("std");
import { trim, eqIgnoreCase } from "cap:ascii";
import { Logger, SemverTriple, parseSemver, semverGte } from "./log_util.cp";

pub const MIN_PYTHON_MAJOR: u32 = 3;
pub const MIN_PYTHON_MINOR: u32 = 8;

/// Source where a Python candidate path was discovered.
pub enum PythonSource {
    ConfigOption = 0,
    EnvVar = 1,
    PathLookup = 2,
    WindowsLauncher = 3,
    WindowsFallback = 4,
}

/// Candidate Python executable probe entry.
pub struct PythonCandidate {
    pub path: string = "";
    pub versionStr: string = "";
    pub source: PythonSource = PythonSource.PathLookup;
    pub executable: bool = true;
}

/// Result of Python discovery.
pub struct PythonFindResult {
    pub found: bool = false;
    pub pythonPath: string = "";
    pub version: SemverTriple = SemverTriple{},
    pub source: PythonSource = PythonSource.PathLookup;
    pub errorSummary: []u8 = "";

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.errorSummary.len > 0) alloc.free(_.errorSummary);
    }
}

/// Recorded failed check for diagnostic reporting.
pub struct PythonCheckFailure {
    pub candidate: string = "";
    pub reason: string = "";
}

/// Validate whether a Python version satisfies node-gyp >= 3.8 requirement.
pub fn isSupportedPythonVersion(sv: SemverTriple): bool {
    if (!sv.valid) return false;
    if (sv.major < MIN_PYTHON_MAJOR) return false;
    if (sv.major == MIN_PYTHON_MAJOR && sv.minor < MIN_PYTHON_MINOR) return false;
    return true;
}

/// Pure-CP port of `PythonFinder` (`lib/find-python.js`).
pub struct PythonFinder {
    pub configPython: string;
    pub envPython: string;
    pub isWindows: bool;
    pub minVersion: SemverTriple;
    pub failures: std.ArrayListUnmanaged(PythonCheckFailure);

    pub static fn init(configPython: string, envPython: string, isWindows: bool): PythonFinder {
        return PythonFinder{
            configPython: trim(configPython),
            envPython: trim(envPython),
            isWindows: isWindows,
            minVersion: SemverTriple{ major: MIN_PYTHON_MAJOR, minor: MIN_PYTHON_MINOR, patch: 0, valid: true },
            failures: .empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.failures.deinit(alloc);
    }

    /// Return ordered default executable guesses by platform.
    pub fn defaultGuesses(alloc: std.mem.Allocator): std.ArrayListUnmanaged(string)! {
        let out: std.ArrayListUnmanaged(string) = .empty;
        errdefer out.deinit(alloc);
        if (_.isWindows) {
            try out.append(alloc, "python3");
            try out.append(alloc, "python");
            try out.append(alloc, "py");
        } else {
            try out.append(alloc, "python3");
            try out.append(alloc, "python");
        }
        return out;
    }

    /// Check if a candidate matches the requested config or env override.
    pub fn matchesPreferred(cand: PythonCandidate): bool {
        if (_.configPython.len > 0 && eqIgnoreCase(cand.path, _.configPython)) return true;
        if (_.envPython.len > 0 && eqIgnoreCase(cand.path, _.envPython)) return true;
        return false;
    }

    /// Inspect a single Python candidate and record failure reasons if incompatible.
    pub fn checkCandidate(*_, alloc: std.mem.Allocator, logger: *Logger, cand: PythonCandidate): PythonFindResult? {
        if (!cand.executable || cand.path.len == 0) {
            _.failures.append(alloc, PythonCheckFailure{
                candidate: cand.path,
                reason: "executable not found or not accessible",
            }) catch {};
            return null;
        }

        const sv = parseSemver(cand.versionStr);
        if (!sv.valid) {
            _.failures.append(alloc, PythonCheckFailure{
                candidate: cand.path,
                reason: "unparseable Python version string",
            }) catch {};
            logger.verbose(alloc, "find Python", "ignoring candidate with invalid version") catch {};
            return null;
        }

        if (!semverGte(sv, _.minVersion)) {
            _.failures.append(alloc, PythonCheckFailure{
                candidate: cand.path,
                reason: "Python version is below minimum required 3.8.0",
            }) catch {};
            logger.verbose(alloc, "find Python", "candidate version too old (< 3.8.0)") catch {};
            return null;
        }

        logger.verbose(alloc, "find Python", "found compatible Python executable") catch {};
        return PythonFindResult{
            found: true,
            pythonPath: cand.path,
            version: sv,
            source: cand.source,
        };
    }

    /// Evaluate candidates in upstream priority order:
    /// 1) `--python` CLI / npm_config_python
    /// 2) `PYTHON` environment variable
    /// 3) PATH lookups (`python3`, `python`)
    /// 4) Windows `py.exe` launcher & fallback dirs
    pub fn findPython(*_, alloc: std.mem.Allocator, logger: *Logger, candidates: []const PythonCandidate): PythonFindResult! {
        _.failures.clearRetainingCapacity();

        // Pass 1: explicit configPython
        if (_.configPython.len > 0) {
            let i: usize = 0;
            while (i < candidates.len) {
                if (eqIgnoreCase(candidates[i].path, _.configPython)) {
                    if (res := _.checkCandidate(alloc, logger, candidates[i])) {
                        return res;
                    }
                }
                i += 1;
            }
        }

        // Pass 2: PYTHON env var
        if (_.envPython.len > 0) {
            let i: usize = 0;
            while (i < candidates.len) {
                if (eqIgnoreCase(candidates[i].path, _.envPython)) {
                    if (res := _.checkCandidate(alloc, logger, candidates[i])) {
                        return res;
                    }
                }
                i += 1;
            }
        }

        // Pass 3: PATH lookup candidates
        let i: usize = 0;
        while (i < candidates.len) {
            if (candidates[i].source == PythonSource.PathLookup) {
                if (res := _.checkCandidate(alloc, logger, candidates[i])) {
                    return res;
                }
            }
            i += 1;
        }

        // Pass 4: Windows launcher / fallback
        if (_.isWindows) {
            i = 0;
            while (i < candidates.len) {
                if (candidates[i].source == PythonSource.WindowsLauncher || candidates[i].source == PythonSource.WindowsFallback) {
                    if (res := _.checkCandidate(alloc, logger, candidates[i])) {
                        return res;
                    }
                }
                i += 1;
            }
        }

        const msg = try _.formatFailureReport(alloc);
        return PythonFindResult{
            found: false,
            errorSummary: msg,
        };
    }

    /// Format actionable error message matching node-gyp PythonFinder `fail()`.
    pub fn formatFailureReport(alloc: std.mem.Allocator): []u8! {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        try out.appendSlice(alloc, "Could not find any Python installation to use (requires >= 3.8.0).\n");
        let i: usize = 0;
        while (i < _.failures.items.len) {
            try out.appendSlice(alloc, "  - ");
            try out.appendSlice(alloc, _.failures.items[i].candidate);
            try out.appendSlice(alloc, ": ");
            try out.appendSlice(alloc, _.failures.items[i].reason);
            try out.append(alloc, '\n');
            i += 1;
        }
        try out.appendSlice(alloc, "Set the PYTHON environment variable or pass --python=/path/to/python3.");
        return out.toOwnedSlice(alloc);
    }
}
