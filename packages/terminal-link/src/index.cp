// Source: npm/terminal-link@5.0.0 (https://github.com/sindresorhus/terminal-link, MIT) | Upstream LOC: 27 -> CP LOC: 31 (114.8%)
const std = @import("std");
import { Stream, on } from "../../supports-hyperlinks/src/index.cp";
pub enum Target { stdout, stderr }
pub type FallbackFn = *const fn (std.mem.Allocator, []const u8, []const u8): anyerror![]u8;
pub union(enum) Fallback { default_space, disabled, custom: FallbackFn }
pub struct Options {
    target: Target = Target.stdout,
    fallback: Fallback = Fallback.default_space,
    supported_override: bool? = null,
}
pub fn ansiLink(allocator: std.mem.Allocator, text: []const u8, url: []const u8): anyerror![]u8 {
    return std.fmt.allocPrint(allocator, "\x1b]8;;{s}\x07{s}\x1b]8;;\x07", .{ url, text });
}
pub fn isSupported(): bool { return on(Stream.Stdout); }
pub fn isStderrSupported(): bool { return on(Stream.Stderr); }
pub fn terminalLink(allocator: std.mem.Allocator, text: []const u8, url: []const u8, options: Options): anyerror![]u8 {
    const supported = options.supported_override ?? switch (options.target) {
        Target.stdout => isSupported(),
        Target.stderr => isStderrSupported(),
    };
    if (!supported) return switch (options.fallback) {
        Fallback.disabled => unsafe { allocator.dupe(u8, text) },
        Fallback.custom(cb) => cb(allocator, text, url),
        Fallback.default_space => std.fmt.allocPrint(allocator, "{s} {s}", .{ text, url }),
    };
    return ansiLink(allocator, text, url);
}
pub fn terminalLinkStderr(allocator: std.mem.Allocator, text: []const u8, url: []const u8, options: Options): anyerror![]u8 {
    return terminalLink(allocator, text, url, Options{ target: Target.stderr, fallback: options.fallback, supported_override: options.supported_override });
}
