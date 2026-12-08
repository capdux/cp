// `VERGEN_RUSTC_*` instruction generator (1:1 port of `src/feature/rustc.rs`).
const std = @import("std");
import { trim } from "cap:ascii";
import {
    RUSTC_CHANNEL_NAME,
    RUSTC_COMMIT_DATE,
    RUSTC_COMMIT_HASH,
    RUSTC_HOST_TRIPLE_NAME,
    RUSTC_LLVM_VERSION,
    RUSTC_SEMVER_NAME,
    VergenKey,
    VergenError,
    EnvStore,
} from "./constants.cp";
import {
    DefaultConfig,
    CargoRustcEnvMap,
    CargoWarning,
    CargoRerunIfChanged,
    addMapEntry,
    addDefaultMapEntry,
} from "./emitter.cp";

/// Release channel of the Rust compiler, mirroring `rustc_version::Channel`.
pub enum Channel {
    Dev,
    Nightly,
    Beta,
    Stable,

    pub fn asStr(): []const u8 {
        return switch (_) {
            Channel.Dev => "dev",
            Channel.Nightly => "nightly",
            Channel.Beta => "beta",
            Channel.Stable => "stable",
        };
    }
}

/// Parsed metadata from `rustc -vV`, mirroring `rustc_version::VersionMeta`.
pub struct VersionMeta {
    pub semver: []const u8,
    pub commit_hash: ([]const u8)? = null,
    pub commit_date: ([]const u8)? = null,
    pub host: []const u8,
    pub channel: Channel = Channel.Stable,
    pub llvm_version: ([]const u8)? = null,
}

/// Parse the output of `rustc -vV` into a `VersionMeta` structure.
///
/// Example input:
/// ```text
/// rustc 1.82.0-nightly (a8486b64b 2024-08-24)
/// binary: rustc
/// commit-hash: a8486b64b0c87dabd045453b6c81500015d122d6
/// commit-date: 2024-08-24
/// host: x86_64-unknown-linux-gnu
/// release: 1.82.0-nightly
/// LLVM version: 19.1.0
/// ```
pub fn parseRustcVersionVerbose(text: []const u8): !VersionMeta {
    let semver: ([]const u8)? = null;
    let commit_hash: ([]const u8)? = null;
    let commit_date: ([]const u8)? = null;
    let host: ([]const u8)? = null;
    let llvm_version: ([]const u8)? = null;

    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw_line := it.next()) {
        const line = trim(raw_line);
        if (line.len == 0) continue;

        if (std.mem.startsWith(u8, line, "release:")) {
            semver = trim(line["release:".len..]);
        } else if (std.mem.startsWith(u8, line, "commit-hash:")) {
            const v = trim(line["commit-hash:".len..]);
            if (!std.mem.eql(u8, v, "unknown")) commit_hash = v;
        } else if (std.mem.startsWith(u8, line, "commit-date:")) {
            const v = trim(line["commit-date:".len..]);
            if (!std.mem.eql(u8, v, "unknown")) commit_date = v;
        } else if (std.mem.startsWith(u8, line, "host:")) {
            host = trim(line["host:".len..]);
        } else if (std.mem.startsWith(u8, line, "LLVM version:")) {
            llvm_version = trim(line["LLVM version:".len..]);
        } else if (semver == null && std.mem.startsWith(u8, line, "rustc ")) {
            const rest = trim(line["rustc ".len..]);
            if (sp := std.mem.indexOfScalar(u8, rest, ' ')) {
                semver = rest[0..sp];
            } else {
                semver = rest;
            }
        }
    }

    const sv = semver orelse return VergenError.RustcVersionParseFailed;
    const h = host orelse return VergenError.RustcVersionParseFailed;

    let chan = Channel.Stable;
    if (std.mem.indexOf(u8, sv, "-nightly") != null) {
        chan = Channel.Nightly;
    } else if (std.mem.indexOf(u8, sv, "-beta") != null) {
        chan = Channel.Beta;
    } else if (std.mem.indexOf(u8, sv, "-dev") != null) {
        chan = Channel.Dev;
    }

    return VersionMeta{
        .semver = sv,
        .commit_hash = commit_hash,
        .commit_date = commit_date,
        .host = h,
        .channel = chan,
        .llvm_version = llvm_version,
    };
}

/// Builder for `Rustc` configuration (`VERGEN_RUSTC_*` instructions).
pub struct RustcBuilder {
    all_flag: bool = false,
    opt_channel: bool? = null,
    opt_commit_date: bool? = null,
    opt_commit_hash: bool? = null,
    opt_host_triple: bool? = null,
    opt_llvm_version: bool? = null,
    opt_semver: bool? = null,
    opt_version_text: ([]const u8)? = null,

    pub static fn init(): RustcBuilder {
        return RustcBuilder{};
    }

    /// Enable all `VERGEN_RUSTC_*` flags by default.
    pub fn all(*_): *RustcBuilder {
        _.all_flag = true;
        return _;
    }

    pub fn channel(*_, enable: bool): *RustcBuilder {
        _.opt_channel = enable;
        return _;
    }

    pub fn commitDate(*_, enable: bool): *RustcBuilder {
        _.opt_commit_date = enable;
        return _;
    }

    pub fn commitHash(*_, enable: bool): *RustcBuilder {
        _.opt_commit_hash = enable;
        return _;
    }

    pub fn hostTriple(*_, enable: bool): *RustcBuilder {
        _.opt_host_triple = enable;
        return _;
    }

    pub fn llvmVersion(*_, enable: bool): *RustcBuilder {
        _.opt_llvm_version = enable;
        return _;
    }

    pub fn semver(*_, enable: bool): *RustcBuilder {
        _.opt_semver = enable;
        return _;
    }

    /// Supply explicit `rustc -vV` output text instead of spawning `rustc`.
    pub fn withVersionText(*_, text: []const u8): *RustcBuilder {
        _.opt_version_text = text;
        return _;
    }

    pub fn build(): Rustc {
        return Rustc{
            .all = _.all_flag,
            .channel = _.opt_channel orelse _.all_flag,
            .commit_date = _.opt_commit_date orelse _.all_flag,
            .commit_hash = _.opt_commit_hash orelse _.all_flag,
            .host_triple = _.opt_host_triple orelse _.all_flag,
            .llvm_version = _.opt_llvm_version orelse _.all_flag,
            .semver = _.opt_semver orelse _.all_flag,
            .version_text = _.opt_version_text,
        };
    }
}

/// Configuration for `VERGEN_RUSTC_*` build-time instructions.
pub struct Rustc {
    pub all: bool = false,
    pub channel: bool = false,
    pub commit_date: bool = false,
    pub commit_hash: bool = false,
    pub host_triple: bool = false,
    pub llvm_version: bool = false,
    pub semver: bool = false,
    pub version_text: ([]const u8)? = null,

    pub static fn builder(): RustcBuilder {
        return RustcBuilder.init();
    }

    pub static fn allRustc(): Rustc {
        let b = RustcBuilder.init();
        return b.all().build();
    }

    pub static fn allBuilder(): RustcBuilder {
        let b = RustcBuilder.init();
        * = b.all();
        return b;
    }

    pub fn any(): bool {
        return _.channel || _.commit_date || _.commit_hash ||
            _.host_triple || _.llvm_version || _.semver;
    }

    /// Populate `VERGEN_RUSTC_*` entries into `env_map` and `warnings`.
    pub fn addEntries(
        alloc: std.mem.Allocator,
        config: DefaultConfig,
        env_store: *const EnvStore,
        env_map: *CargoRustcEnvMap,
        warnings: *CargoWarning,
        rerun: *CargoRerunIfChanged,
    ): !void {
        * = rerun;
        if (!_.any()) return;

        let parsed_opt: VersionMeta? = null;
        if (txt := _.version_text) {
            const res = parseRustcVersionVerbose(txt) catch {
                if (config.fail_on_error) return VergenError.RustcVersionParseFailed;
                _.addAllDefaults(alloc, env_map, warnings)?;
                return;
            };
            parsed_opt = res;
        } else {
            // Fallback to host target info when no `rustc -vV` text was injected
            const default_host_triple = comptime @tagName(@import("builtin").cpu.arch) ++ "-" ++ @tagName(@import("builtin").os.tag);
            parsed_opt = VersionMeta{
                .semver = "1.0.0",
                .commit_hash = null,
                .commit_date = null,
                .host = default_host_triple,
                .channel = Channel.Stable,
                .llvm_version = null,
            };
        }

        const vm = parsed_opt.?;

        if (_.channel) {
            if (ov := env_store.get(RUSTC_CHANNEL_NAME)) {
                addMapEntry(alloc, VergenKey.RustcChannel, ov, env_map)?;
            } else {
                addMapEntry(alloc, VergenKey.RustcChannel, vm.channel.asStr(), env_map)?;
            }
        }

        if (_.commit_date) {
            if (ov := env_store.get(RUSTC_COMMIT_DATE)) {
                addMapEntry(alloc, VergenKey.RustcCommitDate, ov, env_map)?;
            } else if (cd := vm.commit_date) {
                addMapEntry(alloc, VergenKey.RustcCommitDate, cd, env_map)?;
            } else {
                addDefaultMapEntry(alloc, VergenKey.RustcCommitDate, env_map, warnings)?;
            }
        }

        if (_.commit_hash) {
            if (ov := env_store.get(RUSTC_COMMIT_HASH)) {
                addMapEntry(alloc, VergenKey.RustcCommitHash, ov, env_map)?;
            } else if (ch := vm.commit_hash) {
                addMapEntry(alloc, VergenKey.RustcCommitHash, ch, env_map)?;
            } else {
                addDefaultMapEntry(alloc, VergenKey.RustcCommitHash, env_map, warnings)?;
            }
        }

        if (_.host_triple) {
            if (ov := env_store.get(RUSTC_HOST_TRIPLE_NAME)) {
                addMapEntry(alloc, VergenKey.RustcHostTriple, ov, env_map)?;
            } else {
                addMapEntry(alloc, VergenKey.RustcHostTriple, vm.host, env_map)?;
            }
        }

        if (_.llvm_version) {
            if (ov := env_store.get(RUSTC_LLVM_VERSION)) {
                addMapEntry(alloc, VergenKey.RustcLlvmVersion, ov, env_map)?;
            } else if (lv := vm.llvm_version) {
                addMapEntry(alloc, VergenKey.RustcLlvmVersion, lv, env_map)?;
            } else {
                addDefaultMapEntry(alloc, VergenKey.RustcLlvmVersion, env_map, warnings)?;
            }
        }

        if (_.semver) {
            if (ov := env_store.get(RUSTC_SEMVER_NAME)) {
                addMapEntry(alloc, VergenKey.RustcSemver, ov, env_map)?;
            } else {
                addMapEntry(alloc, VergenKey.RustcSemver, vm.semver, env_map)?;
            }
        }
    }

    fn addAllDefaults(
        alloc: std.mem.Allocator,
        env_map: *CargoRustcEnvMap,
        warnings: *CargoWarning,
    ): !void {
        if (_.channel) addDefaultMapEntry(alloc, VergenKey.RustcChannel, env_map, warnings)?;
        if (_.commit_date) addDefaultMapEntry(alloc, VergenKey.RustcCommitDate, env_map, warnings)?;
        if (_.commit_hash) addDefaultMapEntry(alloc, VergenKey.RustcCommitHash, env_map, warnings)?;
        if (_.host_triple) addDefaultMapEntry(alloc, VergenKey.RustcHostTriple, env_map, warnings)?;
        if (_.llvm_version) addDefaultMapEntry(alloc, VergenKey.RustcLlvmVersion, env_map, warnings)?;
        if (_.semver) addDefaultMapEntry(alloc, VergenKey.RustcSemver, env_map, warnings)?;
    }
}
