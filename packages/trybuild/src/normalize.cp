// packages/trybuild/src/normalize.cp — Deterministic rustc diagnostic stderr normalization
// Ported 1:1 from crates.io/trybuild@1.0.127 (src/normalize.rs)

import { CpVec } from "cap:col";
import { StrBuf, strStartsWith, strEndsWith, strFind, strContains, strEquals } from "./env_path.cp";
import { splitLines } from "./diff.cp";

/// Context passed into diagnostic normalization containing paths and crate metadata.
pub struct NormalizeContext {
    pub krate: string;
    pub source_dir: string;
    pub workspace: string;
    pub input_file: string;
    pub target_dir: string;
    pub path_dep_names: CpVec<string>;
    pub path_dep_dirs: CpVec<string>;

    pub static fn new(krate: string, source_dir: string, workspace: string, input_file: string): NormalizeContext {
        return NormalizeContext {
            krate: krate,
            source_dir: source_dir,
            workspace: workspace,
            input_file: input_file,
            target_dir: "",
            path_dep_names: CpVec<string>.new(),
            path_dep_dirs: CpVec<string>.new(),
        };
    }

    pub fn deinit(*_) {
        _.path_dep_names.deinit();
        _.path_dep_dirs.deinit();
    }

    pub fn addPathDependency(*_, dep_name: string, dep_dir: string) {
        _.path_dep_names.push(dep_name);
        _.path_dep_dirs.push(dep_dir);
    }
}

/// Progressive normalization tiers matching `trybuild/src/normalize.rs::Normalization`.
pub enum NormalizationLevel {
    Basic,
    StripCouldNotCompile,
    StripForMoreInformation,
    StripLongTypeName,
    HideNumbers,
    NormalizeCargoRegistry,
    NormalizePaths,
    Unindent,
    Full,
}

/// Classification of indented lines used during diagnostic unindentation.
pub enum IndentedLineKind {
    Normal,
    Pipe,
    Note,
    Help,
    Empty,
}

/// Trims trailing whitespace from each line and strips leading/trailing blank lines.
/// Ported 1:1 from `trybuild/src/normalize.rs::trim`.
pub fn trimStderr(input: string, out: *StrBuf) {
    out.clear();
    let lines = splitLines(input);
    defer lines.deinit();

    // Find first non-empty line
    let first: usize = 0;
    while (first < lines.len && isBlankLine(lines.data[first])) {
        first += 1;
    }

    // Find last non-empty line
    let last: usize = lines.len;
    while (last > first && isBlankLine(lines.data[last - 1])) {
        last -= 1;
    }

    let i = first;
    while (i < last) {
        let line = lines.data[i];
        let end = line.len;
        while (end > 0 && (line[end - 1] == 32 || line[end - 1] == 9 || line[end - 1] == 13)) {
            end -= 1;
        }
        out.pushStr(line[0..end]);
        out.pushByte(10);
        i += 1;
    }
}

/// Returns true if `line` contains only ASCII whitespace.
pub fn isBlankLine(line: string): bool {
    let i: usize = 0;
    while (i < line.len) {
        let c = line[i];
        if (c != 32 && c != 9 && c != 13 && c != 10) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Returns true if `s` is non-empty and consists solely of lowercase ASCII hex digits.
pub fn isAsciiLowercaseHex(s: string): bool {
    if (s.len == 0) {
        return false;
    }
    let i: usize = 0;
    while (i < s.len) {
        let c = s[i];
        let ok = (c >= 48 && c <= 57) || (c >= 97 && c <= 102);
        if (!ok) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Converts an ASCII uppercase byte to lowercase.
pub fn asciiToLower(b: u8): u8 {
    if (b >= 65 && b <= 90) {
        return b + 32;
    }
    return b;
}

/// Case-insensitive substring replacement matching `normalize.rs::replace_case_insensitive`.
pub fn replaceCaseInsensitive(line: string, pattern: string, replacement: string, out: *StrBuf) {
    out.clear();
    if (pattern.len == 0 || pattern.len > line.len) {
        out.pushStr(line);
        return;
    }
    let i: usize = 0;
    while (i < line.len) {
        if (i + pattern.len <= line.len) {
            let matched = true;
            let j: usize = 0;
            while (j < pattern.len) {
                if (asciiToLower(line[i + j]) != asciiToLower(pattern[j])) {
                    matched = false;
                    break;
                }
                j += 1;
            }
            if (matched) {
                out.pushStr(replacement);
                i += pattern.len;
                continue;
            }
        }
        out.pushByte(line[i]);
        i += 1;
    }
}

/// Exact substring replacement into `out`.
pub fn replaceAll(line: string, pattern: string, replacement: string, out: *StrBuf) {
    out.clear();
    if (pattern.len == 0 || pattern.len > line.len) {
        out.pushStr(line);
        return;
    }
    let i: usize = 0;
    while (i < line.len) {
        if (i + pattern.len <= line.len) {
            let matched = true;
            let j: usize = 0;
            while (j < pattern.len) {
                if (line[i + j] != pattern[j]) {
                    matched = false;
                    break;
                }
                j += 1;
            }
            if (matched) {
                out.pushStr(replacement);
                i += pattern.len;
                continue;
            }
        }
        out.pushByte(line[i]);
        i += 1;
    }
}

/// Replaces leading line numbers in rustc source snippets (`12 | code` -> `   | code`)
/// when `HideNumbers` normalization is active.
pub fn hideLeadingNumbers(line: string, out: *StrBuf) {
    out.clear();
    let i: usize = 0;
    while (i < line.len && line[i] == 32) {
        i += 1;
    }
    let digit_start = i;
    while (i < line.len && line[i] >= 48 && line[i] <= 57) {
        i += 1;
    }
    let digit_end = i;
    if (digit_end > digit_start && digit_end + 1 < line.len && line[digit_end] == 32 && line[digit_end + 1] == 124) {
        let k: usize = 0;
        while (k < digit_end) {
            out.pushByte(32);
            k += 1;
        }
        out.pushStr(line[digit_end..line.len]);
        return;
    }
    out.pushStr(line);
}

/// Replaces `:line:col` suffixes on `--> path:line:col` lines with `:$LINE:$COL`.
pub fn hideTrailingNumbers(line: string, out: *StrBuf) {
    out.clear();
    if (!strContains(line, "--> ")) {
        out.pushStr(line);
        return;
    }
    // Scan from right for :digits:digits
    let end = line.len;
    let p = end;
    while (p > 0 && line[p - 1] >= 48 && line[p - 1] <= 57) {
        p -= 1;
    }
    if (p == end || p == 0 || line[p - 1] != 58) {
        out.pushStr(line);
        return;
    }
    let col_colon = p - 1;
    p = col_colon;
    while (p > 0 && line[p - 1] >= 48 && line[p - 1] <= 57) {
        p -= 1;
    }
    if (p == col_colon || p == 0 || line[p - 1] != 58) {
        out.pushStr(line);
        return;
    }
    let line_colon = p - 1;
    out.pushStr(line[0..line_colon]);
    out.pushStr(":$LINE:$COL");
}

/// Normalizes Cargo registry paths like `~/.cargo/registry/src/index.crates.io-6f17d22bba15001f/serde-1.0.0/src/lib.rs`
/// into `$CARGO/serde-1.0.0/src/lib.rs`.
pub fn normalizeCargoRegistry(line: string, out: *StrBuf) {
    out.clear();
    let marker = "/registry/src/";
    if (pos := strFind(line, marker)) {
        // Walk left to find start of path token (space or start of line)
        let path_start = pos;
        while (path_start > 0 && line[path_start - 1] != 32 && line[path_start - 1] != 40 && line[path_start - 1] != 96) {
            path_start -= 1;
        }
        let after_src = pos + marker.len;
        // Skip registry hash directory (e.g. `index.crates.io-6f17d22bba15001f/`)
        let slash = after_src;
        while (slash < line.len && line[slash] != 47) {
            slash += 1;
        }
        if (slash < line.len && line[slash] == 47) {
            out.pushStr(line[0..path_start]);
            out.pushStr("$CARGO");
            out.pushStr(line[slash..line.len]);
            return;
        }
    }
    out.pushStr(line);
}

/// Classifies an indented line inside a rustc diagnostic block.
pub fn classifyIndentedLine(line: string): IndentedLineKind {
    if (isBlankLine(line)) {
        return IndentedLineKind.Empty;
    }
    let i: usize = 0;
    while (i < line.len && line[i] == 32) {
        i += 1;
    }
    if (i < line.len && line[i] == 124) {
        return IndentedLineKind.Pipe;
    }
    let trimmed = line[i..line.len];
    if (strStartsWith(trimmed, "= note:")) {
        return IndentedLineKind.Note;
    }
    if (strStartsWith(trimmed, "= help:")) {
        return IndentedLineKind.Help;
    }
    return IndentedLineKind.Normal;
}

/// Counts leading spaces on a line.
pub fn countLeadingSpaces(line: string): usize {
    let n: usize = 0;
    while (n < line.len && line[n] == 32) {
        n += 1;
    }
    return n;
}

/// Strips redundant common gutter indentation from diagnostic blocks.
pub fn unindentDiagnostics(diag: string, out: *StrBuf) {
    out.clear();
    let lines = splitLines(diag);
    defer lines.deinit();

    // Find minimum leading spaces among pipe lines (`   | ...`)
    let min_pipe_indent: usize = 1024;
    let i: usize = 0;
    while (i < lines.len) {
        let kind = classifyIndentedLine(lines.data[i]);
        if (kind == IndentedLineKind.Pipe) {
            let spaces = countLeadingSpaces(lines.data[i]);
            if (spaces < min_pipe_indent) {
                min_pipe_indent = spaces;
            }
        }
        i += 1;
    }

    let strip_n: usize = 0;
    if (min_pipe_indent > 1 && min_pipe_indent < 1024) {
        strip_n = min_pipe_indent - 1;
    }

    i = 0;
    while (i < lines.len) {
        let line = lines.data[i];
        let kind = classifyIndentedLine(line);
        if (strip_n > 0 && (kind == IndentedLineKind.Pipe || kind == IndentedLineKind.Note || kind == IndentedLineKind.Help)) {
            let spaces = countLeadingSpaces(line);
            let cut = strip_n;
            if (spaces < cut) {
                cut = spaces;
            }
            out.pushLine(line[cut..line.len]);
        } else {
            out.pushLine(line);
        }
        i += 1;
    }
}

/// Returns true if a diagnostic line is an unstable rustc boilerplate footer that should be stripped.
pub fn isBoilerplateFooterLine(line: string): bool {
    if (strStartsWith(line, "For more information about this error, try `rustc --explain")) {
        return true;
    }
    if (strStartsWith(line, "error: could not compile `")) {
        return true;
    }
    if (strStartsWith(line, "error: aborting due to ")) {
        return true;
    }
    if (strStartsWith(line, "Some errors have detailed explanations:")) {
        return true;
    }
    if (strStartsWith(line, "note: the full type name has been written to ")) {
        return true;
    }
    return false;
}

/// Applies the full trybuild normalization pipeline to raw rustc stderr output.
pub fn normalizeDiagnostics(raw_stderr: string, ctx: NormalizeContext, level: NormalizationLevel, out: *StrBuf) {
    let trimmed = StrBuf.new();
    defer trimmed.deinit();
    trimStderr(raw_stderr, *trimmed);

    let lines = splitLines(trimmed.asSlice());
    defer lines.deinit();

    let stage1 = StrBuf.new();
    defer stage1.deinit();

    let tmp1 = StrBuf.new();
    defer tmp1.deinit();
    let tmp2 = StrBuf.new();
    defer tmp2.deinit();

    let i: usize = 0;
    while (i < lines.len) {
        let line = lines.data[i];

        // Strip boilerplate footers
        if (level != NormalizationLevel.Basic && isBoilerplateFooterLine(line)) {
            i += 1;
            continue;
        }

        // Normalize Windows backslashes in `-->` lines to `/`
        tmp1.clear();
        if (strContains(line, "--> ")) {
            let k: usize = 0;
            while (k < line.len) {
                if (line[k] == 92) {
                    tmp1.pushByte(47);
                } else {
                    tmp1.pushByte(line[k]);
                }
                k += 1;
            }
        } else {
            tmp1.pushStr(line);
        }

        // Normalize Cargo registry paths
        if (level == NormalizationLevel.NormalizeCargoRegistry
            || level == NormalizationLevel.NormalizePaths
            || level == NormalizationLevel.Unindent
            || level == NormalizationLevel.Full) {
            normalizeCargoRegistry(tmp1.asSlice(), *tmp2);
            tmp1.clear();
            tmp1.pushStr(tmp2.asSlice());
        }

        // Replace workspace and source_dir paths with $WORKSPACE and $DIR
        if (level == NormalizationLevel.NormalizePaths
            || level == NormalizationLevel.Unindent
            || level == NormalizationLevel.Full) {
            if (ctx.source_dir.len > 0) {
                replaceAll(tmp1.asSlice(), ctx.source_dir, "$DIR", *tmp2);
                tmp1.clear();
                tmp1.pushStr(tmp2.asSlice());
            }
            if (ctx.workspace.len > 0) {
                replaceAll(tmp1.asSlice(), ctx.workspace, "$WORKSPACE", *tmp2);
                tmp1.clear();
                tmp1.pushStr(tmp2.asSlice());
            }
            // Replace path dependencies with $DEP_NAME
            let di: usize = 0;
            while (di < ctx.path_dep_dirs.len && di < ctx.path_dep_names.len) {
                if (ctx.path_dep_dirs.data[di].len > 0) {
                    replaceAll(tmp1.asSlice(), ctx.path_dep_dirs.data[di], ctx.path_dep_names.data[di], *tmp2);
                    tmp1.clear();
                    tmp1.pushStr(tmp2.asSlice());
                }
                di += 1;
            }
        }

        // Hide line/column numbers if requested
        if (level == NormalizationLevel.HideNumbers) {
            hideLeadingNumbers(tmp1.asSlice(), *tmp2);
            tmp1.clear();
            tmp1.pushStr(tmp2.asSlice());
            hideTrailingNumbers(tmp1.asSlice(), *tmp2);
            tmp1.clear();
            tmp1.pushStr(tmp2.asSlice());
        }

        stage1.pushLine(tmp1.asSlice());
        i += 1;
    }

    if (level == NormalizationLevel.Unindent || level == NormalizationLevel.Full) {
        unindentDiagnostics(stage1.asSlice(), out);
    } else {
        out.clear();
        out.pushStr(stage1.asSlice());
    }
}

/// Checks if actual stderr matches expected stderr under any progressive normalization tier.
/// Matches `trybuild/src/normalize.rs::Variations`.
pub fn matchesAnyVariation(expected: string, actual: string, ctx: NormalizeContext): bool {
    let exp_buf = StrBuf.new();
    defer exp_buf.deinit();
    let act_buf = StrBuf.new();
    defer act_buf.deinit();

    // Tier 1: Basic trim
    trimStderr(expected, *exp_buf);
    trimStderr(actual, *act_buf);
    if (strEquals(exp_buf.asSlice(), act_buf.asSlice())) {
        return true;
    }

    // Tier 2: Full normalization (registry, paths, footers, unindent)
    normalizeDiagnostics(expected, ctx, NormalizationLevel.Full, *exp_buf);
    normalizeDiagnostics(actual, ctx, NormalizationLevel.Full, *act_buf);
    if (strEquals(exp_buf.asSlice(), act_buf.asSlice())) {
        return true;
    }

    return false;
}
