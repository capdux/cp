// packages/trybuild/src/cargo.cp — Cargo invocation builder, metadata model, and JSON message parser
// Ported 1:1 from crates.io/trybuild@1.0.127 (src/cargo.rs)

import { CpVec } from "cap:col";
import { StrBuf, strContains, strFind, strStartsWith } from "./env_path.cp";

/// Target kind metadata from `cargo metadata`.
pub struct BuildTarget {
    pub name: string;
    pub kind: string;
    pub src_path: string;

    pub static fn new(name: string, kind: string, src_path: string): BuildTarget {
        return BuildTarget {
            name: name,
            kind: kind,
            src_path: src_path,
        };
    }

    pub fn isLib(): bool {
        return _.kind == "lib" || _.kind == "rlib" || _.kind == "proc-macro";
    }

    pub fn isBin(): bool {
        return _.kind == "bin";
    }
}

/// Package entry from `cargo metadata`.
pub struct PackageMetadata {
    pub name: string;
    pub version: string;
    pub manifest_path: string;
    pub edition: string;
    pub targets: CpVec<BuildTarget>;

    pub static fn new(name: string, version: string, manifest_path: string, edition: string): PackageMetadata {
        return PackageMetadata {
            name: name,
            version: version,
            manifest_path: manifest_path,
            edition: edition,
            targets: CpVec<BuildTarget>.new(),
        };
    }

    pub fn deinit(*_) {
        _.targets.deinit();
    }

    pub fn addTarget(*_, target: BuildTarget) {
        _.targets.push(target);
    }
}

/// Top-level `cargo metadata` snapshot.
pub struct CargoMetadata {
    pub target_directory: string;
    pub workspace_root: string;
    pub packages: CpVec<PackageMetadata>;

    pub static fn new(target_directory: string, workspace_root: string): CargoMetadata {
        return CargoMetadata {
            target_directory: target_directory,
            workspace_root: workspace_root,
            packages: CpVec<PackageMetadata>.new(),
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.packages.len) {
            _.packages.data[i].deinit();
            i += 1;
        }
        _.packages.deinit();
    }

    pub fn addPackage(*_, pkg: PackageMetadata) {
        _.packages.push(pkg);
    }

    pub fn findPackageIndex(name: string): usize? {
        let i: usize = 0;
        while (i < _.packages.len) {
            if (_.packages.data[i].name == name) {
                return i;
            }
            i += 1;
        }
        return null;
    }
}

/// Constructed Cargo command line specification (program, args, env).
pub struct CargoCommand {
    pub program: string;
    pub args: CpVec<string>;
    pub target_dir: string;
    pub manifest_path: string;
    pub color_always: bool;

    pub static fn new(program: string, target_dir: string, manifest_path: string): CargoCommand {
        return CargoCommand {
            program: program,
            args: CpVec<string>.new(),
            target_dir: target_dir,
            manifest_path: manifest_path,
            color_always: false,
        };
    }

    pub fn deinit(*_) {
        _.args.deinit();
    }

    pub fn arg(*_, a: string) {
        _.args.push(a);
    }

    pub fn argCount(): usize {
        return _.args.len;
    }

    /// Renders the full command line for debugging or logging into `out`.
    pub fn formatCommandLine(out: *StrBuf) {
        out.clear();
        out.pushStr(_.program);
        let i: usize = 0;
        while (i < _.args.len) {
            out.pushByte(32);
            out.pushStr(_.args.data[i]);
            i += 1;
        }
    }
}

/// Builds a `cargo check --manifest-path ... --target-dir ... --message-format=json` command
/// for building a single trybuild test binary.
pub fn buildTestCommand(target_dir: string, manifest_path: string, bin_name: string, features: []const string): CargoCommand {
    let cmd = CargoCommand.new("cargo", target_dir, manifest_path);
    cmd.arg("build");
    cmd.arg("--target-dir");
    cmd.arg(target_dir);
    cmd.arg("--manifest-path");
    cmd.arg(manifest_path);
    cmd.arg("--bin");
    cmd.arg(bin_name);
    cmd.arg("--message-format=json");
    if (features.len > 0) {
        cmd.arg("--no-default-features");
        let i: usize = 0;
        while (i < features.len) {
            cmd.arg("--features");
            cmd.arg(features[i]);
            i += 1;
        }
    }
    return cmd;
}

/// Builds a `cargo build --bins` command to compile all UI tests in parallel.
pub fn buildAllTestsCommand(target_dir: string, manifest_path: string): CargoCommand {
    let cmd = CargoCommand.new("cargo", target_dir, manifest_path);
    cmd.arg("build");
    cmd.arg("--bins");
    cmd.arg("--target-dir");
    cmd.arg(target_dir);
    cmd.arg("--manifest-path");
    cmd.arg(manifest_path);
    cmd.arg("--keep-going");
    cmd.arg("--message-format=json");
    return cmd;
}

/// Builds a `cargo run --bin <name>` command for running a `pass` test case.
pub fn runTestCommand(target_dir: string, manifest_path: string, bin_name: string): CargoCommand {
    let cmd = CargoCommand.new("cargo", target_dir, manifest_path);
    cmd.arg("run");
    cmd.arg("--target-dir");
    cmd.arg(target_dir);
    cmd.arg("--manifest-path");
    cmd.arg(manifest_path);
    cmd.arg("--bin");
    cmd.arg(bin_name);
    cmd.arg("--quiet");
    return cmd;
}

/// Reason field from Cargo's `--message-format=json` stream.
pub enum CargoMessageReason {
    CompilerMessage,
    CompilerArtifact,
    BuildScriptExecuted,
    BuildFinished,
    Unknown,
}

/// Parsed single JSON message emitted by Cargo during compilation.
pub struct ParsedCargoMessage {
    pub reason: CargoMessageReason;
    pub target_name: string;
    pub level: string;
    pub rendered: string;
    pub success: bool;

    pub static fn unknown(): ParsedCargoMessage {
        return ParsedCargoMessage {
            reason: CargoMessageReason.Unknown,
            target_name: "",
            level: "",
            rendered: "",
            success: false,
        };
    }

    pub fn isError(): bool {
        return _.reason == CargoMessageReason.CompilerMessage && _.level == "error";
    }

    pub fn isWarning(): bool {
        return _.reason == CargoMessageReason.CompilerMessage && _.level == "warning";
    }
}

/// Extracts a JSON string value for a given `"key":"value"` field from a single JSON line.
pub fn extractJsonStringField(line: string, key: string): string {
    let i: usize = 0;
    while (i + key.len + 3 < line.len) {
        if (line[i] == 34) {
            let matched = true;
            let k: usize = 0;
            while (k < key.len) {
                if (line[i + 1 + k] != key[k]) {
                    matched = false;
                    break;
                }
                k += 1;
            }
            if (matched && line[i + 1 + key.len] == 34) {
                let p = i + 2 + key.len;
                while (p < line.len && (line[p] == 32 || line[p] == 58)) {
                    p += 1;
                }
                if (p < line.len && line[p] == 34) {
                    p += 1;
                    let start = p;
                    while (p < line.len) {
                        if (line[p] == 92 && p + 1 < line.len) {
                            p += 2;
                            continue;
                        }
                        if (line[p] == 34) {
                            return line[start..p];
                        }
                        p += 1;
                    }
                }
            }
        }
        i += 1;
    }
    return "";
}

/// Parses a single line of Cargo `--message-format=json` output into a `ParsedCargoMessage`.
pub fn parseCargoJsonLine(line: string): ParsedCargoMessage {
    let reason_str = extractJsonStringField(line, "reason");
    let msg = ParsedCargoMessage.unknown();
    if (reason_str == "compiler-message") {
        msg.reason = CargoMessageReason.CompilerMessage;
        msg.target_name = extractJsonStringField(line, "name");
        msg.level = extractJsonStringField(line, "level");
        msg.rendered = extractJsonStringField(line, "rendered");
    } else if (reason_str == "compiler-artifact") {
        msg.reason = CargoMessageReason.CompilerArtifact;
        msg.target_name = extractJsonStringField(line, "name");
        msg.success = true;
    } else if (reason_str == "build-script-executed") {
        msg.reason = CargoMessageReason.BuildScriptExecuted;
    } else if (reason_str == "build-finished") {
        msg.reason = CargoMessageReason.BuildFinished;
        msg.success = strContains(line, "\"success\":true");
    }
    return msg;
}
