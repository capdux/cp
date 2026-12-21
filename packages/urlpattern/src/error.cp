// Error types and structured diagnostics for WHATWG URLPattern.
// Mirrors crates.io/urlpattern@0.6.0 src/error.rs.

const std = @import("std");

pub const UrlPatternErr = error {
    BaseUrlRequired,
    BaseUrlWithInit,
    IncompleteEscapeCode,
    InvalidName,
    InvalidRegex,
    ExpectedToken,
    DuplicateName,
    InvalidUrl,
    InvalidProtocol,
    InvalidPort,
    InvalidHostname,
    InvalidPathname,
    InvalidPattern,
    RegExpCompileFailed,
    OutOfMemory,
};

pub enum TokenizerErrorKind: u8 {
    IncompleteEscapeCode = 0,
    InvalidName = 1,
    InvalidRegex = 2,
}

pub enum ParserErrorKind: u8 {
    ExpectedToken = 0,
    DuplicateName = 1,
}

/// Human-readable diagnostic record for URLPattern tokenizer, parser, and URL errors.
pub struct PatternErrorDetail {
    kind: UrlPatternErr;
    position: usize = 0;
    detail: []u8 = &.{};
    owned: bool = false;

    pub static fn baseUrlRequired(): PatternErrorDetail {
        return .{
            .kind = UrlPatternErr.BaseUrlRequired,
            .position = 0,
            .detail = &.{},
            .owned = false,
        };
    }

    pub static fn baseUrlWithInit(): PatternErrorDetail {
        return .{
            .kind = UrlPatternErr.BaseUrlWithInit,
            .position = 0,
            .detail = &.{},
            .owned = false,
        };
    }

    pub static fn tokenizer(
        allocator: std.mem.Allocator,
        tk_err: TokenizerErrorKind,
        pos: usize,
        reason: []const u8,
    ): PatternErrorDetail! {
        const msg = switch (tk_err) {
            TokenizerErrorKind.IncompleteEscapeCode => try std.fmt.allocPrint(
                allocator,
                "tokenizer error: incomplete escape code (at char {d})",
                .{pos},
            ),
            TokenizerErrorKind.InvalidName => try std.fmt.allocPrint(
                allocator,
                "tokenizer error: invalid name; must be at least length 1 (at char {d})",
                .{pos},
            ),
            TokenizerErrorKind.InvalidRegex => try std.fmt.allocPrint(
                allocator,
                "tokenizer error: invalid regex: {s} (at char {d})",
                .{ reason, pos },
            ),
        };
        const kind = switch (tk_err) {
            TokenizerErrorKind.IncompleteEscapeCode => UrlPatternErr.IncompleteEscapeCode,
            TokenizerErrorKind.InvalidName => UrlPatternErr.InvalidName,
            TokenizerErrorKind.InvalidRegex => UrlPatternErr.InvalidRegex,
        };
        return .{
            .kind = kind,
            .position = pos,
            .detail = msg,
            .owned = true,
        };
    }

    pub static fn duplicateName(allocator: std.mem.Allocator, name: []const u8): PatternErrorDetail! {
        const msg = try std.fmt.allocPrint(
            allocator,
            "parser error: pattern contains duplicate name {s}",
            .{name},
        );
        return .{
            .kind = UrlPatternErr.DuplicateName,
            .position = 0,
            .detail = msg,
            .owned = true,
        };
    }

    pub static fn expectedToken(
        allocator: std.mem.Allocator,
        expected: []const u8,
        found_val: []const u8,
    ): PatternErrorDetail! {
        const msg = try std.fmt.allocPrint(
            allocator,
            "parser error: expected token {s}, found '{s}'",
            .{ expected, found_val },
        );
        return .{
            .kind = UrlPatternErr.ExpectedToken,
            .position = 0,
            .detail = msg,
            .owned = true,
        };
    }

    pub fn message(): []const u8 {
        if (_.detail.len > 0) return _.detail;
        switch (_.kind) {
            UrlPatternErr.BaseUrlRequired => return "a relative input without a base URL is not valid",
            UrlPatternErr.BaseUrlWithInit => return "specifying both an init object, and a separate base URL is not valid",
            UrlPatternErr.IncompleteEscapeCode => return "incomplete escape code",
            UrlPatternErr.InvalidName => return "invalid name; must be at least length 1",
            UrlPatternErr.InvalidRegex => return "invalid regex",
            UrlPatternErr.ExpectedToken => return "unexpected token",
            UrlPatternErr.DuplicateName => return "duplicate group name",
            UrlPatternErr.InvalidUrl => return "invalid URL",
            UrlPatternErr.InvalidProtocol => return "invalid protocol",
            UrlPatternErr.InvalidPort => return "invalid port",
            UrlPatternErr.InvalidHostname => return "invalid hostname",
            UrlPatternErr.InvalidPathname => return "invalid pathname",
            UrlPatternErr.InvalidPattern => return "invalid pattern",
            UrlPatternErr.RegExpCompileFailed => return "regexp error",
            UrlPatternErr.OutOfMemory => return "out of memory",
        }
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.owned) {
            unsafe { allocator.free(_.detail); }
            _.detail = &.{};
            _.owned = false;
        }
    }
}
