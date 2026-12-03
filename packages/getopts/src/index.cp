// Source: crates.io/getopts (https://github.com/rust-lang/getopts)
// packages/getopts/src/index.cp
// 1:1 pure CP port of crates.io:getopts 0.2.24 (src/lib.rs).
// Zero-allocation POSIX/GNU command-line option parser & usage formatter.

/// Simple getopt alternative.
///
/// Construct an instance of `Options` and configure it by using `reqopt()`,
/// `optopt()`, `optflag()`, and other methods that add option configuration.
/// Then call `parse()` and pass into it a slice of actual arguments (not
/// including `argv[0]`).
///
/// Single-character options are expected to appear on the command line with a
/// single preceding dash; multiple-character options are expected to be
/// preceded by two dashes. Options that expect an argument accept their
/// argument following either a space or an equals sign. Single-character
/// options don't require the space. Everything after the double-dash `"--"`
/// argument is considered to be a `'free'` argument, even if it starts with a dash.

// ============================================================================
// Capacity & Status Constants (Backward-Compatible)
// ============================================================================

/// Maximum number of option definitions supported in a zero-allocation `Options` schema.
pub const GOPT_MAX_OPTS: usize = 32;

/// Maximum number of parsed option occurrences stored in a zero-allocation `Matches` result.
pub const GOPT_MAX_VALUES: usize = 64;

/// Maximum number of positional (free) arguments stored in a zero-allocation `Matches` result.
pub const GOPT_MAX_FREE: usize = 64;

/// Parse status code indicating success (no error).
pub const GOPT_OK: i32 = 0;

/// Parse error code: the option requires an argument but none was passed.
pub const GOPT_ERR_ARGUMENT_MISSING: i32 = 1;

/// Parse error code: the passed option is not declared among the possible options.
pub const GOPT_ERR_UNRECOGNIZED_OPTION: i32 = 2;

/// Parse error code: a required option is not present.
pub const GOPT_ERR_OPTION_MISSING: i32 = 3;

/// Parse error code: a single-occurrence option is being used multiple times.
pub const GOPT_ERR_OPTION_DUPLICATED: i32 = 4;

/// Parse error code: an argument was passed to a non-argument option.
pub const GOPT_ERR_UNEXPECTED_ARGUMENT: i32 = 5;

/// Default column width for the left option column in formatted `usage()` output.
pub const GOPT_USAGE_COL_WIDTH: usize = 24;

/// Default maximum line width for wrapped option descriptions in `usage()` output.
pub const GOPT_USAGE_DESC_WIDTH: usize = 54;

/// Feature-gated unicode width marker mirroring `#[cfg(feature = "unicode")]`.
@cfg(feature = "unicode")
pub const GETOPTS_FEATURE_UNICODE: bool = true;

// ============================================================================
// Traits (Display, Error, Default, UnicodeWidthStr)
// ============================================================================

/// Formatting trait mirroring `std::fmt::Display` for zero-allocation buffer output.
pub trait Display {
    /// Format `self` into `out` and return the number of bytes written.
    pub fn fmt_display(out: []u8): usize;
}

/// Error metadata trait mirroring `std::error::Error`.
pub trait Error {
    /// Return a short static description of the error variant.
    pub fn error_description(): string;

    /// Return the numeric `GOPT_ERR_*` status code for this error.
    pub fn error_code(): i32;
}

/// Default-constructible trait mirroring `core::default::Default`.
pub trait Default {
    /// Construct the default instance of `Self`.
    pub static fn default_value(): Self;
}

/// Display-width trait mirroring `unicode_width::UnicodeWidthStr`.
pub trait UnicodeWidthStr {
    /// Return the terminal display column width of this value.
    pub fn display_width(): usize;
}

// ============================================================================
// Core Enums (HasArg, Occur, ParsingStyle, NameKind, OptvalKind, FailKind)
// ============================================================================

/// Describes whether an option has an argument.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum HasArg {
    /// The option takes no argument.
    No,
    /// The option requires an argument.
    Yes,
    /// The option argument is optional.
    Maybe,
}

/// Describes how often an option may occur.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Occur {
    /// The option occurs at most once.
    Optional,
    /// The option occurs once (required).
    Req,
    /// The option occurs zero or more times.
    Multi,
}

/// What parsing style to use when parsing arguments.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ParsingStyle {
    /// Flags and "free" arguments can be freely inter-mixed.
    FloatingFrees,
    /// As soon as a "free" argument (i.e. non-flag) is encountered, stop
    /// considering any remaining arguments as flags.
    StopAtFirstFree,
}

/// Discriminant for `Name` (either a single-character short name or multi-char long name).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum NameKind {
    /// A single ASCII/UTF-8 character representing the short name of an option (e.g. `'h'`).
    Short,
    /// A string representing the long name of an option (e.g. `"help"`).
    Long,
}

/// Discriminant for `Optval` (whether a concrete string argument was provided or only the flag).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum OptvalKind {
    /// Option was provided with a concrete string argument value.
    Val,
    /// Option was provided without an argument value.
    Given,
}

/// Discriminant for `Fail` error variants mirroring `getopts::Fail`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum FailKind {
    /// The option requires an argument but none was passed.
    ArgumentMissing,
    /// The passed option is not declared among the possible options.
    UnrecognizedOption,
    /// A required option is not present.
    OptionMissing,
    /// A single occurrence option is being used multiple times.
    OptionDuplicated,
    /// There's an argument being passed to a non-argument option.
    UnexpectedArgument,
}

// ============================================================================
// Internal String, Buffer & Width Utilities
// ============================================================================

fn goptStrEq(a: string, b: string): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (a[i] != b[i]) {
            return false;
        }
    }
    return true;
}

fn goptFindEq(s: string): usize? {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (s[i] == '=') {
            return i;
        }
    }
    return null;
}

fn goptIsWhitespace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == 0x0B || c == 0x0C;
}

/// Compute the UTF-8 scalar display width of `s` (counts UTF-8 leading bytes).
pub fn strDisplayWidth(s: string): usize {
    let w: usize = 0;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        // Count non-continuation UTF-8 bytes as 1 column each.
        if ((s[i] & (0xC0 as u8)) != (0x80 as u8)) {
            w += 1;
        }
    }
    return w;
}

fn goptBufPushByte(out: []u8, pos: *usize, b: u8) {
    if (pos.* < out.len) {
        out[pos.*] = b;
        pos.* += 1;
    }
}

fn goptBufPushStr(out: []u8, pos: *usize, s: string) {
    let i: usize = 0;
    while (i < s.len && pos.* < out.len) : (i += 1) {
        out[pos.*] = s[i];
        pos.* += 1;
    }
}

fn goptBufPushSpaces(out: []u8, pos: *usize, count: usize) {
    let i: usize = 0;
    while (i < count && pos.* < out.len) : (i += 1) {
        out[pos.*] = ' ';
        pos.* += 1;
    }
}

fn goptParseI64(s: string): i64? {
    if (s.len == 0) {
        return null;
    }
    let i: usize = 0;
    let neg: bool = false;
    if (s[0] == '-') {
        neg = true;
        i = 1;
    } else if (s[0] == '+') {
        i = 1;
    }
    if (i >= s.len) {
        return null;
    }
    let acc: i64 = 0;
    while (i < s.len) : (i += 1) {
        const ch = s[i];
        if (ch < '0' || ch > '9') {
            return null;
        }
        const digit: i64 = (ch - '0') as i64;
        acc = (acc * (10 as i64)) + digit;
    }
    return if (neg) (0 as i64) - acc else acc;
}

fn goptParseU64(s: string): u64? {
    if (s.len == 0) {
        return null;
    }
    let i: usize = 0;
    if (s[0] == '+') {
        i = 1;
    }
    if (i >= s.len) {
        return null;
    }
    let acc: u64 = 0;
    while (i < s.len) : (i += 1) {
        const ch = s[i];
        if (ch < '0' || ch > '9') {
            return null;
        }
        const digit: u64 = (ch - '0') as u64;
        acc = (acc * (10 as u64)) + digit;
    }
    return acc;
}

fn goptParseBool(s: string): bool? {
    if (goptStrEq(s, "true")) {
        return true;
    }
    if (goptStrEq(s, "false")) {
        return false;
    }
    return null;
}

// ============================================================================
// Data Structures (Name, Optval, Opt, OptGroup, Fail, OptDef, OptVal)
// ============================================================================

/// Name of an option. Either a multi-character long string or a single short character.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Name {
    pub kind: NameKind,
    pub text: string,

    /// Construct a `Name` from a string slice: length 1 becomes `Short`, otherwise `Long`.
    pub static fn from_str(nm: string): Name {
        if (nm.len == 1) {
            return Name{ kind: NameKind.Short, text: nm };
        }
        return Name{ kind: NameKind.Long, text: nm };
    }

    /// Construct an explicit short option `Name`.
    pub static fn short(ch: string): Name {
        return Name{ kind: NameKind.Short, text: ch };
    }

    /// Construct an explicit long option `Name`.
    pub static fn long(s: string): Name {
        return Name{ kind: NameKind.Long, text: s };
    }

    /// Return `true` if this is a short option name.
    pub fn is_short(): bool {
        return _.kind == NameKind.Short;
    }

    /// Return `true` if this is a long option name.
    pub fn is_long(): bool {
        return _.kind == NameKind.Long;
    }

    /// Return the underlying string slice of this option name.
    pub fn as_str(): string {
        return _.text;
    }

    /// Compare two `Name` instances for equality.
    pub fn eq(other: Name): bool {
        return _.kind == other.kind && goptStrEq(_.text, other.text);
    }
}

impl Display for Name {
    pub fn fmt_display(out: []u8): usize {
        let pos: usize = 0;
        goptBufPushStr(out, &pos, _.text);
        return pos;
    }
}

/// Describes whether an option is given at all (`Given`) or has a value (`Val(string)`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Optval {
    pub kind: OptvalKind,
    pub value: string,

    /// Construct an `Optval` carrying a concrete string argument.
    pub static fn val(s: string): Optval {
        return Optval{ kind: OptvalKind.Val, value: s };
    }

    /// Construct an `Optval` representing a bare flag occurrence without a value.
    pub static fn given(): Optval {
        return Optval{ kind: OptvalKind.Given, value: "" };
    }

    /// Return `true` if this `Optval` carries a string value.
    pub fn is_val(): bool {
        return _.kind == OptvalKind.Val;
    }

    /// Return `true` if this `Optval` is `Given` (no argument value).
    pub fn is_given(): bool {
        return _.kind == OptvalKind.Given;
    }
}

/// A description of a possible option and its aliases (mirrors `getopts::Opt`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Opt {
    /// Primary name of the option.
    pub name: Name,
    /// Whether it has an argument.
    pub hasarg: HasArg,
    /// How often it can occur.
    pub occur: Occur,
    /// Number of aliases stored in `aliases`.
    pub alias_count: usize,
    /// Aliased option names (e.g. short alias of a long option).
    pub aliases: [2]Name,

    /// Construct an empty placeholder `Opt`.
    pub static fn empty(): Opt {
        const empty_name = Name{ kind: NameKind.Long, text: "" };
        return Opt{
            name: empty_name,
            hasarg: HasArg.No,
            occur: Occur.Optional,
            alias_count: 0,
            aliases: [empty_name, empty_name],
        };
    }

    /// Return `true` if `nm` matches either the primary name or any alias of this `Opt`.
    pub fn matches_name(nm: Name): bool {
        if (_.name.eq(nm)) {
            return true;
        }
        let i: usize = 0;
        while (i < _.alias_count) : (i += 1) {
            if (_.aliases[i].eq(nm)) {
                return true;
            }
        }
        return false;
    }
}

/// One group of options, e.g., both `-h` and `--help`, along with
/// their shared description, argument hint, and properties (mirrors `getopts::OptGroup`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct OptGroup {
    /// Short name of the option, e.g. `"h"` for a `-h` option.
    pub short_name: string,
    /// Long name of the option, e.g. `"help"` for a `--help` option.
    pub long_name: string,
    /// Hint for argument, e.g. `"FILE"` for a `-o FILE` option.
    pub hint: string,
    /// Description for usage help text.
    pub desc: string,
    /// Whether the option has an argument.
    pub hasarg: HasArg,
    /// How often the option can occur.
    pub occur: Occur,

    /// Construct an empty `OptGroup`.
    pub static fn empty(): OptGroup {
        return OptGroup{
            short_name: "",
            long_name: "",
            hint: "",
            desc: "",
            hasarg: HasArg.No,
            occur: Occur.Optional,
        };
    }

    /// Translate this `OptGroup` into a normalized `Opt` with short-name alias if both exist.
    pub fn long_to_short(): Opt {
        const empty_name = Name{ kind: NameKind.Long, text: "" };
        const s_len = _.short_name.len;
        const l_len = _.long_name.len;

        if (s_len == 0 && l_len > 0) {
            return Opt{
                name: Name.long(_.long_name),
                hasarg: _.hasarg,
                occur: _.occur,
                alias_count: 0,
                aliases: [empty_name, empty_name],
            };
        }
        if (s_len == 1 && l_len == 0) {
            return Opt{
                name: Name.short(_.short_name),
                hasarg: _.hasarg,
                occur: _.occur,
                alias_count: 0,
                aliases: [empty_name, empty_name],
            };
        }
        if (s_len == 1 && l_len > 0) {
            return Opt{
                name: Name.long(_.long_name),
                hasarg: _.hasarg,
                occur: _.occur,
                alias_count: 1,
                aliases: [Name.short(_.short_name), empty_name],
            };
        }
        return Opt.empty();
    }
}

/// The type returned when the command line does not conform to the
/// expected format (mirrors `getopts::Fail`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Fail {
    /// Variant discriminant of the parse failure.
    pub kind: FailKind,
    /// Name of the offending or missing option.
    pub name: string,

    /// Construct `Fail::ArgumentMissing(name)`.
    pub static fn argument_missing(name: string): Fail {
        return Fail{ kind: FailKind.ArgumentMissing, name: name };
    }

    /// Construct `Fail::UnrecognizedOption(name)`.
    pub static fn unrecognized_option(name: string): Fail {
        return Fail{ kind: FailKind.UnrecognizedOption, name: name };
    }

    /// Construct `Fail::OptionMissing(name)`.
    pub static fn option_missing(name: string): Fail {
        return Fail{ kind: FailKind.OptionMissing, name: name };
    }

    /// Construct `Fail::OptionDuplicated(name)`.
    pub static fn option_duplicated(name: string): Fail {
        return Fail{ kind: FailKind.OptionDuplicated, name: name };
    }

    /// Construct `Fail::UnexpectedArgument(name)`.
    pub static fn unexpected_argument(name: string): Fail {
        return Fail{ kind: FailKind.UnexpectedArgument, name: name };
    }

    /// Reconstruct a `Fail` from a `GOPT_ERR_*` status code and option name.
    pub static fn from_code(code: i32, name: string): Fail? {
        if (code == GOPT_ERR_ARGUMENT_MISSING) {
            return Fail.argument_missing(name);
        }
        if (code == GOPT_ERR_UNRECOGNIZED_OPTION) {
            return Fail.unrecognized_option(name);
        }
        if (code == GOPT_ERR_OPTION_MISSING) {
            return Fail.option_missing(name);
        }
        if (code == GOPT_ERR_OPTION_DUPLICATED) {
            return Fail.option_duplicated(name);
        }
        if (code == GOPT_ERR_UNEXPECTED_ARGUMENT) {
            return Fail.unexpected_argument(name);
        }
        return null;
    }
}

impl Display for Fail {
    pub fn fmt_display(out: []u8): usize {
        let pos: usize = 0;
        if (_.kind == FailKind.ArgumentMissing) {
            goptBufPushStr(out, &pos, "Argument to option '");
            goptBufPushStr(out, &pos, _.name);
            goptBufPushStr(out, &pos, "' missing");
        } else if (_.kind == FailKind.UnrecognizedOption) {
            goptBufPushStr(out, &pos, "Unrecognized option: '");
            goptBufPushStr(out, &pos, _.name);
            goptBufPushStr(out, &pos, "'");
        } else if (_.kind == FailKind.OptionMissing) {
            goptBufPushStr(out, &pos, "Required option '");
            goptBufPushStr(out, &pos, _.name);
            goptBufPushStr(out, &pos, "' missing");
        } else if (_.kind == FailKind.OptionDuplicated) {
            goptBufPushStr(out, &pos, "Option '");
            goptBufPushStr(out, &pos, _.name);
            goptBufPushStr(out, &pos, "' given more than once");
        } else {
            goptBufPushStr(out, &pos, "Option '");
            goptBufPushStr(out, &pos, _.name);
            goptBufPushStr(out, &pos, "' does not take an argument");
        }
        return pos;
    }
}

impl Error for Fail {
    pub fn error_description(): string {
        if (_.kind == FailKind.ArgumentMissing) {
            return "argument missing";
        }
        if (_.kind == FailKind.UnrecognizedOption) {
            return "unrecognized option";
        }
        if (_.kind == FailKind.OptionMissing) {
            return "required option missing";
        }
        if (_.kind == FailKind.OptionDuplicated) {
            return "option duplicated";
        }
        return "unexpected argument";
    }

    pub fn error_code(): i32 {
        if (_.kind == FailKind.ArgumentMissing) {
            return GOPT_ERR_ARGUMENT_MISSING;
        }
        if (_.kind == FailKind.UnrecognizedOption) {
            return GOPT_ERR_UNRECOGNIZED_OPTION;
        }
        if (_.kind == FailKind.OptionMissing) {
            return GOPT_ERR_OPTION_MISSING;
        }
        if (_.kind == FailKind.OptionDuplicated) {
            return GOPT_ERR_OPTION_DUPLICATED;
        }
        return GOPT_ERR_UNEXPECTED_ARGUMENT;
    }
}

/// Option definition record stored in `Options` (backward-compatible with `OptGroup` parity).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct OptDef {
    pub short_name: string,
    pub long_name: string,
    pub desc: string,
    pub hint: string,
    pub has_arg: HasArg,
    pub occur: Occur,

    /// Create an empty `OptDef` placeholder.
    pub static fn empty(): OptDef {
        return OptDef{
            short_name: "",
            long_name: "",
            desc: "",
            hint: "",
            has_arg: HasArg.No,
            occur: Occur.Optional,
        };
    }

    /// Convert this `OptDef` into an `OptGroup`.
    pub fn toOptGroup(): OptGroup {
        return OptGroup{
            short_name: _.short_name,
            long_name: _.long_name,
            hint: _.hint,
            desc: _.desc,
            hasarg: _.has_arg,
            occur: _.occur,
        };
    }
}

/// Parsed option occurrence record stored in `Matches` (with positional index).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct OptVal {
    pub opt_idx: usize,
    pub arg_pos: usize,
    pub has_val: bool,
    pub val: string,

    /// Create an empty `OptVal` placeholder.
    pub static fn empty(): OptVal {
        return OptVal{
            opt_idx: 0,
            arg_pos: 0,
            has_val: false,
            val: "",
        };
    }

    /// Convert this `OptVal` into a Rust-style `Optval`.
    pub fn toOptval(): Optval {
        if (_.has_val) {
            return Optval.val(_.val);
        }
        return Optval.given();
    }
}

// ============================================================================
// Standalone Validation, Lookup & Formatting Helpers
// ============================================================================

/// Validate that `short_name` is either empty or 1 byte, and `long_name` is either empty or >1 byte
/// (mirrors `getopts::validate_names`).
pub fn validate_names(short_name: string, long_name: string): bool {
    const short_ok: bool = short_name.len == 0 || short_name.len == 1;
    const long_ok: bool = long_name.len == 0 || long_name.len > 1;
    return short_ok && long_ok;
}

/// Return `true` if `arg` looks like a command-line option (starts with `'-'` and has length > 1).
pub fn is_arg(arg: string): bool {
    return arg.len > 1 && arg[0] == '-';
}

/// Find the index of an `Opt` matching `nm` (checks primary names first, then aliases).
pub fn find_opt(opts: []const Opt, nm: Name): usize? {
    let i: usize = 0;
    while (i < opts.len) : (i += 1) {
        if (opts[i].name.eq(nm)) {
            return i;
        }
    }
    let j: usize = 0;
    while (j < opts.len) : (j += 1) {
        let a: usize = 0;
        while (a < opts[j].alias_count) : (a += 1) {
            if (opts[j].aliases[a].eq(nm)) {
                return j;
            }
        }
    }
    return null;
}

fn goptFindByName(defs: []const OptDef, count: usize, name: string): usize? {
    if (name.len == 0) {
        return null;
    }
    let i: usize = 0;
    while (i < count) : (i += 1) {
        if (defs[i].short_name.len > 0 && goptStrEq(defs[i].short_name, name)) {
            return i;
        }
        if (defs[i].long_name.len > 0 && goptStrEq(defs[i].long_name, name)) {
            return i;
        }
    }
    return null;
}

fn goptFindShort(defs: []const OptDef, count: usize, ch: string): usize? {
    let i: usize = 0;
    while (i < count) : (i += 1) {
        if (defs[i].short_name.len > 0 && goptStrEq(defs[i].short_name, ch)) {
            return i;
        }
    }
    return null;
}

fn goptFindLong(defs: []const OptDef, count: usize, name: string): usize? {
    let i: usize = 0;
    while (i < count) : (i += 1) {
        if (defs[i].long_name.len > 0 && goptStrEq(defs[i].long_name, name)) {
            return i;
        }
    }
    return null;
}

fn goptCountForIdx(vals: []const OptVal, val_count: usize, idx: usize): usize {
    let c: usize = 0;
    let i: usize = 0;
    while (i < val_count) : (i += 1) {
        if (vals[i].opt_idx == idx) {
            c += 1;
        }
    }
    return c;
}

/// Format a single `OptGroup` for `short_usage()` (e.g. `[-h]`, `-o FILE`, `[-I DIR]..`).
pub fn format_option(opt: OptGroup, out: []u8): usize {
    let pos: usize = 0;

    if (opt.occur != Occur.Req) {
        goptBufPushByte(out, &pos, '[');
    }

    // Use short_name if possible, but fall back to long_name.
    if (opt.short_name.len > 0) {
        goptBufPushByte(out, &pos, '-');
        goptBufPushStr(out, &pos, opt.short_name);
    } else {
        goptBufPushStr(out, &pos, "--");
        goptBufPushStr(out, &pos, opt.long_name);
    }

    if (opt.hasarg != HasArg.No) {
        goptBufPushByte(out, &pos, ' ');
        if (opt.hasarg == HasArg.Maybe) {
            goptBufPushByte(out, &pos, '[');
        }
        goptBufPushStr(out, &pos, opt.hint);
        if (opt.hasarg == HasArg.Maybe) {
            goptBufPushByte(out, &pos, ']');
        }
    }

    if (opt.occur != Occur.Req) {
        goptBufPushByte(out, &pos, ']');
    }
    if (opt.occur == Occur.Multi) {
        goptBufPushStr(out, &pos, "..");
    }

    return pos;
}

/// Splits `desc` into substrings with leading/trailing whitespace trimmed,
/// wrapping at whitespace boundaries so each line is at most `lim` columns wide
/// (mirrors `getopts::each_split_within`). Returns the number of lines written to `out_lines`.
pub fn each_split_within(desc: string, lim: usize, out_lines: []string): usize {
    // Trim leading/trailing whitespace
    let start: usize = 0;
    let end: usize = desc.len;
    while (start < end && goptIsWhitespace(desc[start])) {
        start += 1;
    }
    while (end > start && goptIsWhitespace(desc[end - 1])) {
        end -= 1;
    }
    if (start >= end || out_lines.len == 0) {
        return 0;
    }

    let written: usize = 0;
    let line_start: usize = start;

    while (line_start < end && written < out_lines.len) {
        // Find next explicit newline
        let line_end: usize = line_start;
        while (line_end < end && desc[line_end] != '\n') {
            line_end += 1;
        }
        let seg_end: usize = line_end;
        if (seg_end > line_start && desc[seg_end - 1] == '\r') {
            seg_end -= 1;
        }

        // Wrap words within desc[line_start..seg_end] at `lim` columns
        let cur: usize = line_start;
        while (cur < seg_end && written < out_lines.len) {
            // Skip leading spaces on wrapped continuation
            while (cur < seg_end && goptIsWhitespace(desc[cur])) {
                cur += 1;
            }
            if (cur >= seg_end) {
                break;
            }
            const chunk_start: usize = cur;
            let last_fit_end: usize = chunk_start;
            let w: usize = 0;
            let p: usize = chunk_start;
            while (p < seg_end) {
                // Scan one word
                const word_start: usize = p;
                while (p < seg_end && !goptIsWhitespace(desc[p])) {
                    p += 1;
                }
                const word_end: usize = p;
                const word_w: usize = strDisplayWidth(desc[word_start..word_end]);
                const sep_w: usize = if (last_fit_end > chunk_start) (1 as usize) else (0 as usize);

                if (last_fit_end == chunk_start || (w + sep_w + word_w) <= lim) {
                    w = w + sep_w + word_w;
                    last_fit_end = word_end;
                    // Skip spaces between words
                    while (p < seg_end && goptIsWhitespace(desc[p])) {
                        p += 1;
                    }
                    if (w > lim) {
                        break;
                    }
                } else {
                    break;
                }
            }
            out_lines[written] = desc[chunk_start..last_fit_end];
            written += 1;
            cur = last_fit_end;
        }

        line_start = if (line_end < end) (line_end + 1) else end;
    }

    return written;
}

// ============================================================================
// Matches — Parsed Command-Line Results
// ============================================================================

/// The result of checking command line arguments. Contains parsed option values,
/// their argument positions, and positional free string fragments.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Matches {
    pub ok: bool,
    pub err_kind: i32,
    pub err_opt: string,
    pub defs: [32]OptDef,
    pub def_count: usize,
    pub vals: [64]OptVal,
    pub val_count: usize,
    pub free: [64]string,
    pub free_count: usize,
    pub args_end: usize?,

    /// Return the structured `Fail` error if parsing failed, or `null` on success.
    pub fn fail(): Fail? {
        if (_.ok) {
            return null;
        }
        return Fail.from_code(_.err_kind, _.err_opt);
    }

    /// Returns `true` if an option was defined in the schema (mirrors `Matches::opt_defined`).
    pub fn opt_defined(name: string): bool {
        return goptFindByName(_.defs[0.._.def_count], _.def_count, name) != null;
    }

    /// Returns `true` if an option was matched (backward-compatible camelCase).
    pub fn optPresent(name: string): bool {
        return _.optCount(name) > 0;
    }

    /// Returns `true` if an option was matched (mirrors `Matches::opt_present`).
    pub fn opt_present(name: string): bool {
        return _.optCount(name) > 0;
    }

    /// Returns the number of times an option was matched (backward-compatible camelCase).
    pub fn optCount(name: string): usize {
        if (idx := goptFindByName(_.defs[0.._.def_count], _.def_count, name)) {
            return goptCountForIdx(_.vals[0.._.val_count], _.val_count, idx);
        }
        return 0;
    }

    /// Returns the number of times an option was matched (mirrors `Matches::opt_count`).
    pub fn opt_count(name: string): usize {
        return _.optCount(name);
    }

    /// Writes all argument positions where `name` was matched into `out` and returns the count
    /// (mirrors `Matches::opt_positions`).
    pub fn opt_positions(name: string, out: []usize): usize {
        let written: usize = 0;
        if (idx := goptFindByName(_.defs[0.._.def_count], _.def_count, name)) {
            let i: usize = 0;
            while (i < _.val_count && written < out.len) : (i += 1) {
                if (_.vals[i].opt_idx == idx) {
                    out[written] = _.vals[i].arg_pos;
                    written += 1;
                }
            }
        }
        return written;
    }

    /// Returns `true` if any of several options were matched (mirrors `Matches::opts_present`).
    pub fn opts_present(names: []const string): bool {
        let i: usize = 0;
        while (i < names.len) : (i += 1) {
            if (_.optCount(names[i]) > 0) {
                return true;
            }
        }
        return false;
    }

    /// Returns `true` if any of several options were matched (mirrors `Matches::opts_present_any`).
    pub fn opts_present_any(names: []const string): bool {
        return _.opts_present(names);
    }

    /// Returns the string argument supplied to one of several matching options or `null`
    /// (mirrors `Matches::opts_str`).
    pub fn opts_str(names: []const string): string? {
        let i: usize = 0;
        while (i < names.len) : (i += 1) {
            if (val := _.optStr(names[i])) {
                return val;
            }
        }
        return null;
    }

    /// Returns the string argument supplied to the first matching option of several options
    /// or `null` (mirrors `Matches::opts_str_first`).
    pub fn opts_str_first(names: []const string): string? {
        return _.opts_str(names);
    }

    /// Returns the string argument supplied to a matching option or `null` (backward-compatible).
    pub fn optStr(name: string): string? {
        if (idx := goptFindByName(_.defs[0.._.def_count], _.def_count, name)) {
            let i: usize = 0;
            while (i < _.val_count) : (i += 1) {
                if (_.vals[i].opt_idx == idx && _.vals[i].has_val) {
                    return _.vals[i].val;
                }
            }
        }
        return null;
    }

    /// Returns the string argument supplied to a matching option or `null` (mirrors `Matches::opt_str`).
    pub fn opt_str(name: string): string? {
        return _.optStr(name);
    }

    /// Collects all string arguments provided to `name` into `out` and returns the count
    /// (backward-compatible camelCase).
    pub fn optStrs(name: string, out: []string): usize {
        let written: usize = 0;
        if (idx := goptFindByName(_.defs[0.._.def_count], _.def_count, name)) {
            let i: usize = 0;
            while (i < _.val_count && written < out.len) : (i += 1) {
                if (_.vals[i].opt_idx == idx && _.vals[i].has_val) {
                    out[written] = _.vals[i].val;
                    written += 1;
                }
            }
        }
        return written;
    }

    /// Collects all string arguments provided to `name` into `out` (mirrors `Matches::opt_strs`).
    pub fn opt_strs(name: string, out: []string): usize {
        return _.optStrs(name, out);
    }

    /// Collects all `(position, value)` pairs provided to `name` into `out_pos` and `out_vals`
    /// and returns the count written (mirrors `Matches::opt_strs_pos`).
    pub fn opt_strs_pos(name: string, out_pos: []usize, out_vals: []string): usize {
        let written: usize = 0;
        const cap: usize = if (out_pos.len < out_vals.len) out_pos.len else out_vals.len;
        if (idx := goptFindByName(_.defs[0.._.def_count], _.def_count, name)) {
            let i: usize = 0;
            while (i < _.val_count && written < cap) : (i += 1) {
                if (_.vals[i].opt_idx == idx && _.vals[i].has_val) {
                    out_pos[written] = _.vals[i].arg_pos;
                    out_vals[written] = _.vals[i].val;
                    written += 1;
                }
            }
        }
        return written;
    }

    /// Returns the matching string, a default `def` if the option was present without a value,
    /// or `null` if the option was not present (mirrors `Matches::opt_default`).
    pub fn opt_default(name: string, def: string): string? {
        if (idx := goptFindByName(_.defs[0.._.def_count], _.def_count, name)) {
            let i: usize = 0;
            while (i < _.val_count) : (i += 1) {
                if (_.vals[i].opt_idx == idx) {
                    if (_.vals[i].has_val) {
                        return _.vals[i].val;
                    }
                    return def;
                }
            }
        }
        return null;
    }

    /// Parse the matching option value as `i64`, or return `null` if absent or invalid.
    pub fn opt_get_i64(name: string): i64? {
        if (s := _.optStr(name)) {
            return goptParseI64(s);
        }
        return null;
    }

    /// Parse the matching option value as `u64`, or return `null` if absent or invalid.
    pub fn opt_get_u64(name: string): u64? {
        if (s := _.optStr(name)) {
            return goptParseU64(s);
        }
        return null;
    }

    /// Parse the matching option value as `bool` (`"true"`/`"false"`), or return `null`.
    pub fn opt_get_bool(name: string): bool? {
        if (s := _.optStr(name)) {
            return goptParseBool(s);
        }
        return null;
    }

    /// Parse the matching option value as `i64`, returning `def` if absent or invalid.
    pub fn opt_get_default_i64(name: string, def: i64): i64 {
        if (v := _.opt_get_i64(name)) {
            return v;
        }
        return def;
    }

    /// Parse the matching option value as `u64`, returning `def` if absent or invalid.
    pub fn opt_get_default_u64(name: string, def: u64): u64 {
        if (v := _.opt_get_u64(name)) {
            return v;
        }
        return def;
    }

    /// Parse the matching option value as `bool`, returning `def` if absent or invalid.
    pub fn opt_get_default_bool(name: string, def: bool): bool {
        if (v := _.opt_get_bool(name)) {
            return v;
        }
        return def;
    }

    /// Returns the number of positional (free) arguments.
    pub fn freeCount(): usize {
        return _.free_count;
    }

    /// Returns the positional (free) argument at `idx`, or `null` if out of bounds.
    pub fn freeAt(idx: usize): string? {
        if (idx >= _.free_count) {
            return null;
        }
        return _.free[idx];
    }

    /// Returns the index of the first free argument after `"--"`, or `null` if `"--"`
    /// was absent or had no trailing arguments (mirrors `Matches::free_trailing_start`).
    pub fn free_trailing_start(): usize? {
        return _.args_end;
    }
}

// ============================================================================
// Options — Schema Builder, Parser & Usage Formatter
// ============================================================================

/// A description of the options that a program can handle (up to 32 option definitions).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Options {
    pub defs: [32]OptDef,
    pub def_count: usize,
    pub style: ParsingStyle,
    pub is_long_only: bool,

    /// Create a blank set of options.
    pub static fn new(): Options {
        return Options{
            defs: [OptDef.empty(); 32],
            def_count: 0,
            style: ParsingStyle.FloatingFrees,
            is_long_only: false,
        };
    }

    /// Set the parsing style (`FloatingFrees` or `StopAtFirstFree`).
    pub fn parsing_style(*_, style: ParsingStyle) {
        _.style = style;
    }

    /// Set or clear "long options only" mode.
    ///
    /// In "long options only" mode, short options cannot be clustered together,
    /// and long options can be given with either a single `"-"` or the customary `"--"`.
    /// This mode also changes the meaning of `"-a=b"` so that the argument is `"b"`.
    pub fn long_only(*_, enabled: bool) {
        _.is_long_only = enabled;
    }

    /// Create a generic option group with an explicit argument hint (mirrors `Options::opt`).
    pub fn opt_with_hint(*_, short: string, long: string, desc: string, hint: string, has_arg: HasArg, occur: Occur) {
        if (_.def_count >= GOPT_MAX_OPTS) {
            return;
        }
        _.defs[_.def_count] = OptDef{
            short_name: short,
            long_name: long,
            desc: desc,
            hint: hint,
            has_arg: has_arg,
            occur: occur,
        };
        _.def_count += 1;
    }

    /// Create a generic option group without hint (backward-compatible 5-arg signature).
    pub fn opt(*_, short: string, long: string, desc: string, has_arg: HasArg, occur: Occur) {
        _.opt_with_hint(short, long, desc, "", has_arg, occur);
    }

    /// Create a long option that is optional and does not take an argument.
    pub fn optflag(*_, short: string, long: string, desc: string) {
        _.opt_with_hint(short, long, desc, "", HasArg.No, Occur.Optional);
    }

    /// Create a long option that can occur more than once and does not take an argument.
    pub fn optflagmulti(*_, short: string, long: string, desc: string) {
        _.opt_with_hint(short, long, desc, "", HasArg.No, Occur.Multi);
    }

    /// Create a long option that is optional and takes an optional argument
    /// (mirrors `Options::optflagopt`).
    pub fn optflagopt(*_, short: string, long: string, desc: string, hint: string) {
        _.opt_with_hint(short, long, desc, hint, HasArg.Maybe, Occur.Optional);
    }

    /// Create a long option that is optional and takes an argument (backward-compatible 3-arg).
    pub fn optopt(*_, short: string, long: string, desc: string) {
        _.opt_with_hint(short, long, desc, "ARG", HasArg.Yes, Occur.Optional);
    }

    /// Create a long option that is optional and takes an argument with a custom usage hint.
    pub fn optopt_with_hint(*_, short: string, long: string, desc: string, hint: string) {
        _.opt_with_hint(short, long, desc, hint, HasArg.Yes, Occur.Optional);
    }

    /// Create a long option that is optional, takes an argument, and may occur multiple times
    /// (backward-compatible 3-arg).
    pub fn optmulti(*_, short: string, long: string, desc: string) {
        _.opt_with_hint(short, long, desc, "ARG", HasArg.Yes, Occur.Multi);
    }

    /// Create a multi-occurrence option with a custom usage hint.
    pub fn optmulti_with_hint(*_, short: string, long: string, desc: string, hint: string) {
        _.opt_with_hint(short, long, desc, hint, HasArg.Yes, Occur.Multi);
    }

    /// Create a long option that is required and takes an argument (backward-compatible 3-arg).
    pub fn reqopt(*_, short: string, long: string, desc: string) {
        _.opt_with_hint(short, long, desc, "ARG", HasArg.Yes, Occur.Req);
    }

    /// Create a required option with a custom usage hint.
    pub fn reqopt_with_hint(*_, short: string, long: string, desc: string, hint: string) {
        _.opt_with_hint(short, long, desc, hint, HasArg.Yes, Occur.Req);
    }

    /// Retrieve the `idx`-th registered option as an `OptGroup`, or `null` if out of range.
    pub fn opt_group(idx: usize): OptGroup? {
        if (idx >= _.def_count) {
            return null;
        }
        return _.defs[idx].toOptGroup();
    }

    /// Parse command line arguments according to the provided options.
    ///
    /// Supports POSIX/GNU short option clustering (`-abc`), attached short arguments (`-oval`),
    /// long options (`--name`, `--name=val`), `ParsingStyle.StopAtFirstFree`, `long_only` mode,
    /// GNU `HasArg.Maybe` handling, and `"--"` trailing-argument tracking.
    pub fn parse(args: []const string): Matches {
        let m: Matches = Matches{
            ok: true,
            err_kind: GOPT_OK,
            err_opt: "",
            defs: _.defs,
            def_count: _.def_count,
            vals: [OptVal.empty(); 64],
            val_count: 0,
            free: [""; 64],
            free_count: 0,
            args_end: null,
        };

        let seen_double_dash: bool = false;
        let stopped_at_free: bool = false;
        let i: usize = 0;

        while (i < args.len) : (i += 1) {
            const arg_pos: usize = i;
            const arg: string = args[i];

            if (seen_double_dash || stopped_at_free) {
                if (m.free_count < GOPT_MAX_FREE) {
                    m.free[m.free_count] = arg;
                    m.free_count += 1;
                }
                continue;
            }

            if (goptStrEq(arg, "--")) {
                seen_double_dash = true;
                m.args_end = m.free_count;
                continue;
            }

            // Long option: --name, --name=value, or -name / -name=value when long_only is set
            if ((arg.len > 2 && arg[0] == '-' && arg[1] == '-') || (_.is_long_only && arg.len >= 2 && arg[0] == '-')) {
                const prefix_len: usize = if (arg.len > 2 && arg[1] == '-') (2 as usize) else (1 as usize);
                const body: string = arg[prefix_len..arg.len];
                let name: string = body;
                let has_inline: bool = false;
                let inline_val: string = "";

                if (eq_pos := goptFindEq(body)) {
                    name = body[0..eq_pos];
                    has_inline = true;
                    inline_val = body[eq_pos + 1..body.len];
                }

                let opt_idx_opt: usize? = goptFindLong(m.defs[0..m.def_count], m.def_count, name);
                if (opt_idx_opt == null && _.is_long_only && name.len == 1) {
                    opt_idx_opt = goptFindShort(m.defs[0..m.def_count], m.def_count, name);
                }
                if (opt_idx_opt == null) {
                    m.ok = false;
                    m.err_kind = GOPT_ERR_UNRECOGNIZED_OPTION;
                    m.err_opt = name;
                    return m;
                }
                const idx: usize = opt_idx_opt.?;
                const def: OptDef = m.defs[idx];

                if (def.occur != Occur.Multi && goptCountForIdx(m.vals[0..m.val_count], m.val_count, idx) > 0) {
                    m.ok = false;
                    m.err_kind = GOPT_ERR_OPTION_DUPLICATED;
                    m.err_opt = name;
                    return m;
                }

                if (def.has_arg == HasArg.No) {
                    if (has_inline) {
                        m.ok = false;
                        m.err_kind = GOPT_ERR_UNEXPECTED_ARGUMENT;
                        m.err_opt = name;
                        return m;
                    }
                    if (m.val_count < GOPT_MAX_VALUES) {
                        m.vals[m.val_count] = OptVal{ opt_idx: idx, arg_pos: arg_pos, has_val: false, val: "" };
                        m.val_count += 1;
                    }
                } else if (def.has_arg == HasArg.Yes) {
                    let val_str: string = "";
                    if (has_inline) {
                        val_str = inline_val;
                    } else if (i + 1 < args.len) {
                        i += 1;
                        val_str = args[i];
                    } else {
                        m.ok = false;
                        m.err_kind = GOPT_ERR_ARGUMENT_MISSING;
                        m.err_opt = name;
                        return m;
                    }
                    if (m.val_count < GOPT_MAX_VALUES) {
                        m.vals[m.val_count] = OptVal{ opt_idx: idx, arg_pos: arg_pos, has_val: true, val: val_str };
                        m.val_count += 1;
                    }
                } else {
                    // HasArg.Maybe: long options only accept inline `=val` (GNU getopt behavior)
                    if (m.val_count < GOPT_MAX_VALUES) {
                        m.vals[m.val_count] = OptVal{ opt_idx: idx, arg_pos: arg_pos, has_val: has_inline, val: inline_val };
                        m.val_count += 1;
                    }
                }
                continue;
            }

            // Short option(s): -a, -abc, -o val, -oval
            if (arg.len >= 2 && arg[0] == '-') {
                let j: usize = 1;
                while (j < arg.len) : (j += 1) {
                    const ch: string = arg[j..j + 1];
                    const opt_idx_opt: usize? = goptFindShort(m.defs[0..m.def_count], m.def_count, ch);
                    if (opt_idx_opt == null) {
                        m.ok = false;
                        m.err_kind = GOPT_ERR_UNRECOGNIZED_OPTION;
                        m.err_opt = ch;
                        return m;
                    }
                    const idx: usize = opt_idx_opt.?;
                    const def: OptDef = m.defs[idx];

                    if (def.occur != Occur.Multi && goptCountForIdx(m.vals[0..m.val_count], m.val_count, idx) > 0) {
                        m.ok = false;
                        m.err_kind = GOPT_ERR_OPTION_DUPLICATED;
                        m.err_opt = ch;
                        return m;
                    }

                    if (def.has_arg == HasArg.No) {
                        if (m.val_count < GOPT_MAX_VALUES) {
                            m.vals[m.val_count] = OptVal{ opt_idx: idx, arg_pos: arg_pos, has_val: false, val: "" };
                            m.val_count += 1;
                        }
                    } else if (def.has_arg == HasArg.Yes) {
                        let val_str: string = "";
                        if (j + 1 < arg.len) {
                            val_str = arg[j + 1..arg.len];
                        } else if (i + 1 < args.len) {
                            i += 1;
                            val_str = args[i];
                        } else {
                            m.ok = false;
                            m.err_kind = GOPT_ERR_ARGUMENT_MISSING;
                            m.err_opt = ch;
                            return m;
                        }
                        if (m.val_count < GOPT_MAX_VALUES) {
                            m.vals[m.val_count] = OptVal{ opt_idx: idx, arg_pos: arg_pos, has_val: true, val: val_str };
                            m.val_count += 1;
                        }
                        break;
                    } else {
                        // HasArg.Maybe: attached suffix, else next arg if not an option, else Given
                        if (j + 1 < arg.len) {
                            if (m.val_count < GOPT_MAX_VALUES) {
                                m.vals[m.val_count] = OptVal{ opt_idx: idx, arg_pos: arg_pos, has_val: true, val: arg[j + 1..arg.len] };
                                m.val_count += 1;
                            }
                            break;
                        } else if (i + 1 < args.len && !is_arg(args[i + 1])) {
                            i += 1;
                            if (m.val_count < GOPT_MAX_VALUES) {
                                m.vals[m.val_count] = OptVal{ opt_idx: idx, arg_pos: arg_pos, has_val: true, val: args[i] };
                                m.val_count += 1;
                            }
                            break;
                        } else {
                            if (m.val_count < GOPT_MAX_VALUES) {
                                m.vals[m.val_count] = OptVal{ opt_idx: idx, arg_pos: arg_pos, has_val: false, val: "" };
                                m.val_count += 1;
                            }
                        }
                    }
                }
                continue;
            }

            // Positional free argument (including bare "-")
            if (m.free_count < GOPT_MAX_FREE) {
                m.free[m.free_count] = arg;
                m.free_count += 1;
            }
            if (_.style == ParsingStyle.StopAtFirstFree) {
                stopped_at_free = true;
            }
        }

        // Verify all required options were provided
        let k: usize = 0;
        while (k < m.def_count) : (k += 1) {
            if (m.defs[k].occur == Occur.Req) {
                if (goptCountForIdx(m.vals[0..m.val_count], m.val_count, k) == 0) {
                    m.ok = false;
                    m.err_kind = GOPT_ERR_OPTION_MISSING;
                    m.err_opt = if (m.defs[k].long_name.len > 0) m.defs[k].long_name else m.defs[k].short_name;
                    return m;
                }
            }
        }

        // If "--" was the last argument on the command line, args_end == free_count -> clear to null
        if (end_idx := m.args_end) {
            if (end_idx == m.free_count) {
                m.args_end = null;
            }
        }

        return m;
    }

    /// Derive a short one-line usage summary into `out` and return bytes written
    /// (mirrors `Options::short_usage`).
    pub fn short_usage(program_name: string, out: []u8): usize {
        let pos: usize = 0;
        goptBufPushStr(out, &pos, "Usage: ");
        goptBufPushStr(out, &pos, program_name);
        goptBufPushByte(out, &pos, ' ');

        let i: usize = 0;
        while (i < _.def_count) : (i += 1) {
            if (i > 0) {
                goptBufPushByte(out, &pos, ' ');
            }
            let tmp: [128]u8 = [0 as u8; 128];
            const n = format_option(_.defs[i].toOptGroup(), tmp[0..128]);
            let j: usize = 0;
            while (j < n && pos < out.len) : (j += 1) {
                out[pos] = tmp[j];
                pos += 1;
            }
        }
        return pos;
    }

    /// Format a single option usage row (`idx`) into `out` and return bytes written
    /// (mirrors `Options::usage_items`).
    pub fn usage_item(idx: usize, any_short: bool, out: []u8): usize {
        if (idx >= _.def_count) {
            return 0;
        }
        const def = _.defs[idx];
        let pos: usize = 0;
        let col: usize = 0;

        goptBufPushStr(out, &pos, "    ");
        col += 4;

        // Short option
        const short_w = strDisplayWidth(def.short_name);
        if (short_w == 0) {
            if (any_short) {
                goptBufPushStr(out, &pos, "    ");
                col += 4;
            }
        } else {
            goptBufPushByte(out, &pos, '-');
            goptBufPushStr(out, &pos, def.short_name);
            col += 1 + short_w;
            if (def.long_name.len > 0) {
                goptBufPushStr(out, &pos, ", ");
                col += 2;
            } else {
                goptBufPushByte(out, &pos, ' ');
                col += 1;
            }
        }

        // Long option
        if (def.long_name.len > 0) {
            if (_.is_long_only) {
                goptBufPushByte(out, &pos, '-');
                col += 1;
            } else {
                goptBufPushStr(out, &pos, "--");
                col += 2;
            }
            goptBufPushStr(out, &pos, def.long_name);
            goptBufPushByte(out, &pos, ' ');
            col += strDisplayWidth(def.long_name) + 1;
        }

        // Argument hint
        if (def.has_arg == HasArg.Yes) {
            goptBufPushStr(out, &pos, def.hint);
            col += strDisplayWidth(def.hint);
        } else if (def.has_arg == HasArg.Maybe) {
            goptBufPushByte(out, &pos, '[');
            goptBufPushStr(out, &pos, def.hint);
            goptBufPushByte(out, &pos, ']');
            col += strDisplayWidth(def.hint) + 2;
        }

        // Pad to column 24 or wrap to next line
        if (col < GOPT_USAGE_COL_WIDTH) {
            goptBufPushSpaces(out, &pos, GOPT_USAGE_COL_WIDTH - col);
        } else {
            goptBufPushByte(out, &pos, '\n');
            goptBufPushSpaces(out, &pos, GOPT_USAGE_COL_WIDTH);
        }

        // Word-wrapped description at 54 columns
        let desc_lines: [16]string = [""; 16];
        const n_lines = each_split_within(def.desc, GOPT_USAGE_DESC_WIDTH, desc_lines[0..16]);
        let li: usize = 0;
        while (li < n_lines) : (li += 1) {
            if (li > 0) {
                goptBufPushByte(out, &pos, '\n');
                goptBufPushSpaces(out, &pos, GOPT_USAGE_COL_WIDTH);
            }
            goptBufPushStr(out, &pos, desc_lines[li]);
        }

        return pos;
    }

    /// Derive a custom formatted usage message with custom `header` and `footer`
    /// into `out` and return bytes written (mirrors `Options::usage_with_format`).
    pub fn usage_with_format(brief: string, header: string, footer: string, out: []u8): usize {
        let pos: usize = 0;
        goptBufPushStr(out, &pos, brief);
        goptBufPushStr(out, &pos, header);

        let any_short: bool = false;
        let si: usize = 0;
        while (si < _.def_count) : (si += 1) {
            if (_.defs[si].short_name.len > 0) {
                any_short = true;
                break;
            }
        }

        let i: usize = 0;
        while (i < _.def_count) : (i += 1) {
            if (i > 0) {
                goptBufPushByte(out, &pos, '\n');
            }
            let row_buf: [512]u8 = [0 as u8; 512];
            const n = _.usage_item(i, any_short, row_buf[0..512]);
            let j: usize = 0;
            while (j < n && pos < out.len) : (j += 1) {
                out[pos] = row_buf[j];
                pos += 1;
            }
        }

        goptBufPushStr(out, &pos, footer);
        return pos;
    }

    /// Derive a formatted usage message from this set of options into `out`
    /// and return bytes written (mirrors `Options::usage`).
    pub fn usage(brief: string, out: []u8): usize {
        return _.usage_with_format(brief, "\n\nOptions:\n", "\n", out);
    }
}

impl Default for Options {
    pub static fn default_value(): Options {
        return Options.new();
    }
}
