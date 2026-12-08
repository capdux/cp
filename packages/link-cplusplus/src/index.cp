// Source: crates.io/link-cplusplus@1.0.12 (https://github.com/dtolnay/link-cplusplus, MIT OR Apache-2.0) | Upstream LOC: 66 -> CP LOC: 61 (92.4%)
// Linker selection for C++ standard libraries (`-lstdc++`, `-lc++`, platform default, or disabled).

const std = @import("std");

/// Selected C++ standard library linkage mode (mirrors `libstdc++`, `libc++`, `nothing`, and default features).
pub enum CppStdlib {
    LibStdCpp,
    LibCpp,
    PlatformDefault,
    Nothing,

    /// Return the linker library name (`"stdc++" | "c++"`), or `null` for `Nothing`.
    pub fn linkLibName(): ([]const u8)? {
        return switch (_) {
            .LibStdCpp => "stdc++",
            .LibCpp => "c++",
            .PlatformDefault => defaultForHost(),
            .Nothing => null,
        };
    }

    /// Return the Cargo `cargo:rustc-link-lib=<name>` directive, or `null` for `Nothing`.
    pub fn cargoDirective(): ([]const u8)? {
        if (lib := _.linkLibName()) {
            if (std.mem.eql(u8, lib, "stdc++")) return "cargo:rustc-link-lib=stdc++";
            if (std.mem.eql(u8, lib, "c++")) return "cargo:rustc-link-lib=c++";
        }
        return null;
    }

    /// Return the POSIX linker flag (`"-lstdc++"` or `"-lc++"`), or `null` for `Nothing`.
    pub fn linkerFlag(): ([]const u8)? {
        if (lib := _.linkLibName()) {
            if (std.mem.eql(u8, lib, "stdc++")) return "-lstdc++";
            if (std.mem.eql(u8, lib, "c++")) return "-lc++";
        }
        return null;
    }
}

/// Resolve the feature combination `(libstdcxx, libcxx, nothing)` identically to upstream `build.rs`.
pub fn resolveSelection(libstdcxx: bool, libcxx: bool, nothing: bool): CppStdlib {
    if (nothing) return CppStdlib.Nothing;
    if (libstdcxx and !libcxx) return CppStdlib.LibStdCpp;
    if (!libstdcxx and libcxx) return CppStdlib.LibCpp;
    return CppStdlib.PlatformDefault;
}

/// Return true if both `libstdc++` and `libc++` were requested simultaneously (triggers upstream warning).
pub fn isConflictingRequest(libstdcxx: bool, libcxx: bool, nothing: bool): bool {
    return !nothing and libstdcxx and libcxx;
}

/// Return the host platform's default C++ standard library name (`"c++"` on Apple/FreeBSD, `"stdc++"` on Linux).
pub fn defaultForHost(): []const u8 {
    return switch (@import("builtin").os.tag) {
        .macos, .ios, .freebsd, .openbsd => "c++",
        else => "stdc++",
    };
}
