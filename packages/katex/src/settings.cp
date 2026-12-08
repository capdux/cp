// KaTeX Settings
// Ported from src/Settings.ts
const std = @import("std");
import { OutputType, StrictMode, TrustContext } from "./types.cp";

pub struct UserMacro {
    name: []const u8,
    expansion: []const u8,
}

const EMPTY_USER_MACROS: [0]UserMacro = [];

pub struct SettingsOptions {
    displayMode: bool = false,
    output: OutputType = .htmlAndMathml,
    leqno: bool = false,
    fleqn: bool = false,
    throwOnError: bool = true,
    errorColor: []const u8 = "#cc0000",
    macros: []const UserMacro = &EMPTY_USER_MACROS,
    minRuleThickness: f64 = 0.04,
    colorIsTextColor: bool = false,
    maxSize: f64 = 1000000.0,
    maxExpand: usize = 1000,
    strict: StrictMode = .warn,
    trust: bool = false,
    globalGroup: bool = false,
}

pub struct Settings {
    displayMode: bool = false,
    output: OutputType = .htmlAndMathml,
    leqno: bool = false,
    fleqn: bool = false,
    throwOnError: bool = true,
    errorColor: []const u8 = "#cc0000",
    macros: []const UserMacro = &EMPTY_USER_MACROS,
    minRuleThickness: f64 = 0.04,
    colorIsTextColor: bool = false,
    maxSize: f64 = 1000000.0,
    maxExpand: usize = 1000,
    strict: StrictMode = .warn,
    trust: bool = false,
    globalGroup: bool = false,

    pub static fn init(opts: SettingsOptions): Settings {
        const minRule = if (opts.minRuleThickness < 0.0) 0.0 else opts.minRuleThickness;
        const maxSz = if (opts.maxSize < 0.0) 0.0 else opts.maxSize;
        return Settings{
            displayMode: opts.displayMode,
            output: opts.output,
            leqno: opts.leqno,
            fleqn: opts.fleqn,
            throwOnError: opts.throwOnError,
            errorColor: opts.errorColor,
            macros: opts.macros,
            minRuleThickness: minRule,
            colorIsTextColor: opts.colorIsTextColor,
            maxSize: maxSz,
            maxExpand: opts.maxExpand,
            strict: opts.strict,
            trust: opts.trust,
            globalGroup: opts.globalGroup,
        };
    }

    pub static fn defaults(): Settings {
        return Settings{};
    }

    /// Check whether a command/URL is trusted under the current settings.
    pub fn isTrusted(ctx: TrustContext): bool {
        if (!_.trust) return false;
        if (proto := ctx.protocol) {
            if (std.mem.eql(u8, proto, "javascript")) return false;
        }
        return true;
    }

    /// Evaluate strict mode behavior for a given error code.
    pub fn useStrictBehavior(errorCode: []const u8): bool {
        * = errorCode;
        return _.strict == .err;
    }

    /// Report a nonstrict LaTeX usage; returns error if strict == .err.
    pub fn reportNonstrict(errorCode: []const u8, errorMsg: []const u8): !void {
        * = errorCode;
        * = errorMsg;
        if (_.strict == .err) {
            return error.StrictModeError;
        }
    }

    pub fn shouldRenderHtml(): bool {
        return _.output == .html || _.output == .htmlAndMathml;
    }

    pub fn shouldRenderMathML(): bool {
        return _.output == .mathml || _.output == .htmlAndMathml;
    }
}
