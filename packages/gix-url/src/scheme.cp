// Git URL scheme representation and error definitions.
//
// Ported 1:1 from `gix_url::scheme` (crates.io/gix-url@0.41.0).

const std = @import("std");

/// Error set for URL parsing, path expansion, and serialization in `gix-url`.
pub err UrlError {
    RelativeUrlWithoutBase,
    InvalidPort,
    InvalidDomainCharacter,
    SchemeRequiresHost,
    MissingRepositoryPath,
    EmptyLocalPath,
    HostTooLong,
    InvalidUtf8,
    InvalidRemoteHelperName,
    InvalidUrlStructure,
    UserWithoutHost,
    HomeDirNotFound,
    UnsupportedAlternativeForm,
    OutOfMemory,
}

/// Discriminant for `Scheme`.
pub enum SchemeKind {
    /// A local resource that is accessible on the current host.
    File,
    /// A git daemon, like `File` over TCP/IP.
    Git,
    /// Launch `git-upload-pack` through an `ssh` tunnel.
    Ssh,
    /// Use the HTTP protocol to talk to git servers.
    Http,
    /// Use the HTTPS protocol to talk to git servers.
    Https,
    /// Run the command in `Url.path` through Git's built-in `ext` remote helper.
    Ext,
    /// A remote-helper transport in `<helper>::<address>` form.
    Helper,
    /// A remote-helper transport written as a URL in `<helper>://<address>` form.
    HelperUrl,
}

/// A scheme or protocol for use in a `Url`.
///
/// It defines how to talk to a given repository.
pub struct Scheme {
    pub kind: SchemeKind;
    pub customName: ([]const u8)?;

    /// Local filesystem scheme (`file`).
    pub static fn file(): Scheme {
        return Scheme { kind: SchemeKind.File, customName: null };
    }

    /// Git daemon scheme (`git`).
    pub static fn git(): Scheme {
        return Scheme { kind: SchemeKind.Git, customName: null };
    }

    /// SSH transport scheme (`ssh`).
    pub static fn ssh(): Scheme {
        return Scheme { kind: SchemeKind.Ssh, customName: null };
    }

    /// HTTP transport scheme (`http`).
    pub static fn http(): Scheme {
        return Scheme { kind: SchemeKind.Http, customName: null };
    }

    /// HTTPS transport scheme (`https`).
    pub static fn https(): Scheme {
        return Scheme { kind: SchemeKind.Https, customName: null };
    }

    /// Git's built-in `ext` remote helper (`ext::...`).
    pub static fn ext(): Scheme {
        return Scheme { kind: SchemeKind.Ext, customName: null };
    }

    /// Remote-helper transport `<helper>::<address>`.
    pub static fn helper(name: []const u8): Scheme {
        return Scheme { kind: SchemeKind.Helper, customName: name };
    }

    /// Remote-helper URL transport `<helper>://<address>`.
    pub static fn helperUrl(name: []const u8): Scheme {
        return Scheme { kind: SchemeKind.HelperUrl, customName: name };
    }

    /// Parse a scheme from a URL protocol string.
    ///
    /// Legacy `ssh+git` and `git+ssh` inputs are normalized to `Scheme.ssh()`.
    /// Unknown protocol strings become `Scheme.helperUrl(value)`.
    pub static fn fromStr(value: []const u8): Scheme {
        if (std.mem.eql(u8, value, "ssh") ||
            std.mem.eql(u8, value, "ssh+git") ||
            std.mem.eql(u8, value, "git+ssh"))
        {
            return Scheme.ssh();
        }
        if (std.mem.eql(u8, value, "file")) return Scheme.file();
        if (std.mem.eql(u8, value, "git")) return Scheme.git();
        if (std.mem.eql(u8, value, "http")) return Scheme.http();
        if (std.mem.eql(u8, value, "https")) return Scheme.https();
        if (std.mem.eql(u8, value, "ext")) return Scheme.ext();
        return Scheme.helperUrl(value);
    }

    /// Return the canonical textual name of this scheme.
    ///
    /// Legacy `ssh+git` and `git+ssh` inputs are represented as `SchemeKind.Ssh`
    /// and therefore return `"ssh"`.
    pub fn asStr(): []const u8 {
        if (_.kind == SchemeKind.File) return "file";
        if (_.kind == SchemeKind.Git) return "git";
        if (_.kind == SchemeKind.Ssh) return "ssh";
        if (_.kind == SchemeKind.Http) return "http";
        if (_.kind == SchemeKind.Https) return "https";
        if (_.kind == SchemeKind.Ext) return "ext";
        if (name := _.customName) {
            return name;
        }
        return "";
    }

    /// Return the default port for this scheme, or `null` if it is not known.
    pub fn defaultPort(): u16? {
        if (_.kind == SchemeKind.Http) return 80;
        if (_.kind == SchemeKind.Https) return 443;
        if (_.kind == SchemeKind.Ssh) return 22;
        if (_.kind == SchemeKind.Git) return 9418;
        return null;
    }

    /// Return true if this scheme is HTTP or HTTPS.
    pub fn isHttp(): bool {
        return _.kind == SchemeKind.Http || _.kind == SchemeKind.Https;
    }

    /// Return true if this scheme is SSH or Git.
    pub fn isSshOrGit(): bool {
        return _.kind == SchemeKind.Ssh || _.kind == SchemeKind.Git;
    }

    /// Return true if this scheme is `Ext` or `Helper` (`<helper>::<address>`).
    pub fn isRemoteHelperForm(): bool {
        return _.kind == SchemeKind.Ext || _.kind == SchemeKind.Helper;
    }

    /// Compare two `Scheme` values for equality.
    pub fn eql(other: Scheme): bool {
        if (_.kind != other.kind) return false;
        if (a := _.customName) {
            if (b := other.customName) {
                return std.mem.eql(u8, a, b);
            }
            return false;
        }
        return other.customName == null;
    }
}
