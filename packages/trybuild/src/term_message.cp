// packages/trybuild/src/term_message.cp — Terminal styling and diagnostic message formatting
// Ported 1:1 from crates.io/trybuild@1.0.127 (src/term.rs & src/message.rs)

import { Vec } from "cap:collections";
import { StrBuf } from "./env_path.cp";
import { TrybuildError } from "./error.cp";
import { LineDiff, DiffOp } from "./diff.cp";

/// Terminal ANSI colors used by trybuild output.
pub enum TermColor {
    Default,
    Red,
    Green,
    Yellow,
    Blue,
    Cyan,
}

/// Output severity level for `fail_output`.
pub enum MessageLevel {
    Failure,
    Warning,
}

/// Terminal styling state and ANSI escape code generator.
pub struct Term {
    pub color_enabled: bool;
    pub is_bold: bool;
    pub current_color: TermColor;

    pub static fn new(color_enabled: bool): Term {
        return Term {
            color_enabled: color_enabled,
            is_bold: false,
            current_color: TermColor.Default,
        };
    }

    pub fn setBold(*_, out: *StrBuf) {
        _.is_bold = true;
        if (_.color_enabled) {
            out.pushStr("\x1b[1m");
        }
    }

    pub fn setColor(*_, color: TermColor, out: *StrBuf) {
        _.current_color = color;
        if (!_.color_enabled) {
            return;
        }
        match (color) {
            TermColor.Default => out.pushStr("\x1b[0m"),
            TermColor.Red => out.pushStr("\x1b[31m"),
            TermColor.Green => out.pushStr("\x1b[32m"),
            TermColor.Yellow => out.pushStr("\x1b[33m"),
            TermColor.Blue => out.pushStr("\x1b[34m"),
            TermColor.Cyan => out.pushStr("\x1b[36m"),
        }
    }

    pub fn setBoldColor(*_, color: TermColor, out: *StrBuf) {
        _.setBold(*out);
        _.setColor(color, *out);
    }

    pub fn reset(*_, out: *StrBuf) {
        _.is_bold = false;
        _.current_color = TermColor.Default;
        if (_.color_enabled) {
            out.pushStr("\x1b[0m");
        }
    }
}

/// Formats trybuild's structured test execution banners, mismatches, and diagnostics.
pub struct MessageWriter {
    pub term: Term;
    pub buf: StrBuf;
    pub warning_count: usize;
    pub failure_count: usize;

    pub static fn new(color_enabled: bool): MessageWriter {
        return MessageWriter {
            term: Term.new(color_enabled),
            buf: StrBuf.new(),
            warning_count: 0,
            failure_count: 0,
        };
    }

    pub fn deinit(*_) {
        _.buf.deinit();
    }

    pub fn asText(): string {
        return _.buf.asSlice();
    }

    pub fn clear(*_) {
        _.buf.clear();
    }

    pub fn prepareFail(*_, err: TrybuildError) {
        _.failure_count += 1;
        _.term.setBoldColor(TermColor.Red, *_.buf);
        _.buf.pushStr("ERROR");
        _.term.reset(*_.buf);
        _.buf.pushStr(": ");
        _.buf.pushStr(err.message);
        if (err.hasDetail()) {
            _.buf.pushStr(" (");
            _.buf.pushStr(err.detail);
            _.buf.pushStr(")");
        }
        _.buf.pushByte(10);
    }

    pub fn testFail(*_, err: TrybuildError) {
        _.failure_count += 1;
        _.term.setBoldColor(TermColor.Red, *_.buf);
        _.buf.pushStr("error");
        _.term.reset(*_.buf);
        _.buf.pushByte(10);
        _.term.setColor(TermColor.Red, *_.buf);
        _.buf.pushStr("ERROR");
        _.term.reset(*_.buf);
        _.buf.pushStr(": ");
        _.buf.pushLine(err.message);
    }

    pub fn noTestsEnabled(*_) {
        _.term.setColor(TermColor.Yellow, *_.buf);
        _.buf.pushLine("There are no trybuild tests enabled yet");
        _.term.reset(*_.buf);
    }

    pub fn ok(*_) {
        _.term.setColor(TermColor.Green, *_.buf);
        _.buf.pushLine("ok");
        _.term.reset(*_.buf);
    }

    pub fn beginTest(*_, path: string, expected_label: string, show_expected: bool) {
        _.buf.pushStr("test ");
        _.term.setBold(*_.buf);
        _.buf.pushStr(path);
        _.term.reset(*_.buf);
        if (show_expected) {
            _.buf.pushStr(" [should ");
            _.buf.pushStr(expected_label);
            _.buf.pushStr("]");
        }
        _.buf.pushStr(" ... ");
    }

    pub fn failedToBuild(*_, stderr: string) {
        _.failure_count += 1;
        _.term.setBoldColor(TermColor.Red, *_.buf);
        _.buf.pushLine("error");
        _.term.reset(*_.buf);
        _.snippet(TermColor.Red, stderr);
    }

    pub fn shouldNotHaveCompiled(*_) {
        _.failure_count += 1;
        _.term.setBoldColor(TermColor.Red, *_.buf);
        _.buf.pushLine("error");
        _.term.reset(*_.buf);
        _.term.setColor(TermColor.Red, *_.buf);
        _.buf.pushLine("Expected test case to fail to compile, but it succeeded.");
        _.term.reset(*_.buf);
    }

    pub fn writeStderrWip(*_, wip_path: string, stderr_path: string, stderr: string) {
        _.term.setBoldColor(TermColor.Yellow, *_.buf);
        _.buf.pushLine("wip");
        _.term.reset(*_.buf);
        _.buf.pushStr("NOTE: please write the following output to ");
        _.buf.pushLine(stderr_path);
        _.buf.pushStr("WIP snapshot saved at: ");
        _.buf.pushLine(wip_path);
        _.snippet(TermColor.Yellow, stderr);
    }

    pub fn overwriteStderr(*_, stderr_path: string, stderr: string) {
        _.term.setBoldColor(TermColor.Yellow, *_.buf);
        _.buf.pushLine("updated");
        _.term.reset(*_.buf);
        _.buf.pushStr("Overwrote ");
        _.buf.pushLine(stderr_path);
        _.snippet(TermColor.Yellow, stderr);
    }

    pub fn mismatch(*_, expected: string, actual: string) {
        _.failure_count += 1;
        _.term.setBoldColor(TermColor.Red, *_.buf);
        _.buf.pushLine("mismatch");
        _.term.reset(*_.buf);
        _.buf.pushByte(10);
        _.term.setBoldColor(TermColor.Blue, *_.buf);
        _.buf.pushLine("EXPECTED:");
        _.term.reset(*_.buf);
        _.snippet(TermColor.Blue, expected);
        _.term.setBoldColor(TermColor.Red, *_.buf);
        _.buf.pushLine("ACTUAL OUTPUT:");
        _.term.reset(*_.buf);
        _.snippet(TermColor.Red, actual);

        let d = LineDiff.compute(expected, actual);
        defer d.deinit();
        if (d.hasChanges()) {
            _.term.setBold(*_.buf);
            _.buf.pushLine("DIFF:");
            _.term.reset(*_.buf);
            d.renderUnified(*_.buf);
        }
    }

    pub fn warnings(*_, warning_text: string) {
        if (warning_text.len == 0) {
            return;
        }
        _.warning_count += 1;
        _.term.setBoldColor(TermColor.Yellow, *_.buf);
        _.buf.pushLine("WARNINGS:");
        _.term.reset(*_.buf);
        _.snippet(TermColor.Yellow, warning_text);
    }

    pub fn failOutput(*_, level: MessageLevel, stdout_text: string) {
        if (stdout_text.len == 0) {
            return;
        }
        let col = TermColor.Red;
        if (level == MessageLevel.Warning) {
            col = TermColor.Yellow;
        }
        _.term.setBoldColor(col, *_.buf);
        _.buf.pushLine("STDOUT:");
        _.term.reset(*_.buf);
        _.snippet(col, stdout_text);
    }

    pub fn snippet(*_, color: TermColor, content: string) {
        _.term.setColor(color, *_.buf);
        _.buf.pushLine("┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈");
        _.term.reset(*_.buf);
        _.buf.pushStr(content);
        if (content.len > 0 && content[content.len - 1] != 10) {
            _.buf.pushByte(10);
        }
        _.term.setColor(color, *_.buf);
        _.buf.pushLine("┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈");
        _.term.reset(*_.buf);
    }
}
