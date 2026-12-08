// packages/rpassword/src/config.cp — Config, ConfigBuilder, PasswordFeedback, InputTarget, OutputTarget

const std = @import("std");
const builtin = @import("builtin");
import { SafeBuffer } from "./utf8.cp";

pub const DEFAULT_UNIX_INPUT_PATH: []const u8 = "/dev/tty";
pub const DEFAULT_UNIX_OUTPUT_PATH: []const u8 = "/dev/tty";
pub const DEFAULT_WINDOWS_INPUT_PATH: []const u8 = "CONIN$";
pub const DEFAULT_WINDOWS_OUTPUT_PATH: []const u8 = "CONOUT$";

pub const DEFAULT_INPUT_PATH: []const u8 = if (builtin.os.tag == .windows) DEFAULT_WINDOWS_INPUT_PATH else DEFAULT_UNIX_INPUT_PATH;
pub const DEFAULT_OUTPUT_PATH: []const u8 = if (builtin.os.tag == .windows) DEFAULT_WINDOWS_OUTPUT_PATH else DEFAULT_UNIX_OUTPUT_PATH;

/// Visual feedback mode when typing a password.
pub enum PasswordFeedbackKind {
    /// Show nothing while typing (default).
    Hide,
    /// Show a single mask character for every character typed (e.g. `'*'`).
    Mask,
    /// Show the first `visible_count` characters in plaintext, then `mask_char` for the rest.
    PartialMask,
}

/// Visual feedback configuration for password input.
pub struct PasswordFeedback {
    pub kind: PasswordFeedbackKind = PasswordFeedbackKind.Hide;
    pub mask_char: u21 = '*';
    pub visible_count: usize = 0;

    /// Default hidden feedback (show nothing while typing).
    pub static fn hide(): PasswordFeedback {
        return PasswordFeedback {
            kind: PasswordFeedbackKind.Hide,
            mask_char: '*',
            visible_count: 0,
        };
    }

    /// Mask every typed character with `mask`.
    pub static fn mask(mask_ch: u21): PasswordFeedback {
        return PasswordFeedback {
            kind: PasswordFeedbackKind.Mask,
            mask_char: mask_ch,
            visible_count: 0,
        };
    }

    /// Show the first `length` characters in plaintext, then mask subsequent characters with `mask_ch`.
    pub static fn partialMask(mask_ch: u21, length: usize): PasswordFeedback {
        return PasswordFeedback {
            kind: PasswordFeedbackKind.PartialMask,
            mask_char: mask_ch,
            visible_count: length,
        };
    }

    pub fn isHidden(): bool {
        return _.kind == PasswordFeedbackKind.Hide;
    }

    pub fn eql(other: PasswordFeedback): bool {
        return _.kind == other.kind and _.mask_char == other.mask_char and _.visible_count == other.visible_count;
    }
}

/// Input source type for password reading.
pub enum InputTargetKind {
    FilePath,
    Data,
    Fd,
}

/// Specifies where password input is read from.
pub struct InputTarget {
    pub kind: InputTargetKind = InputTargetKind.FilePath;
    pub file_path: []const u8 = DEFAULT_INPUT_PATH;
    pub data: []const u8 = "";
    pub fd: c_int = -1;

    pub static fn fromFilePath(path: []const u8): InputTarget {
        return InputTarget {
            kind: InputTargetKind.FilePath,
            file_path: path,
            data: "",
            fd: -1,
        };
    }

    pub static fn fromData(bytes: []const u8): InputTarget {
        return InputTarget {
            kind: InputTargetKind.Data,
            file_path: "",
            data: bytes,
            fd: -1,
        };
    }

    pub static fn fromFd(fd: c_int): InputTarget {
        return InputTarget {
            kind: InputTargetKind.Fd,
            file_path: "",
            data: "",
            fd: fd,
        };
    }
}

/// Output destination type for prompts and masking feedback.
pub enum OutputTargetKind {
    FilePath,
    Buffer,
    Fd,
    Void,
}

/// Specifies where prompts and visual feedback are written.
pub struct OutputTarget {
    pub kind: OutputTargetKind = OutputTargetKind.FilePath;
    pub file_path: []const u8 = DEFAULT_OUTPUT_PATH;
    pub buffer: (*SafeBuffer)? = null;
    pub fd: c_int = -1;

    pub static fn fromFilePath(path: []const u8): OutputTarget {
        return OutputTarget {
            kind: OutputTargetKind.FilePath,
            file_path: path,
            buffer: null,
            fd: -1,
        };
    }

    pub static fn fromBuffer(buf: *SafeBuffer): OutputTarget {
        return OutputTarget {
            kind: OutputTargetKind.Buffer,
            file_path: "",
            buffer: buf,
            fd: -1,
        };
    }

    pub static fn fromFd(fd: c_int): OutputTarget {
        return OutputTarget {
            kind: OutputTargetKind.Fd,
            file_path: "",
            buffer: null,
            fd: fd,
        };
    }

    pub static fn discard(): OutputTarget {
        return OutputTarget {
            kind: OutputTargetKind.Void,
            file_path: "",
            buffer: null,
            fd: -1,
        };
    }
}

/// Configuration for prompting and reading a password (built via `ConfigBuilder`).
pub struct Config {
    pub password_feedback: PasswordFeedback = PasswordFeedback.hide();
    pub input: InputTarget = InputTarget.fromFilePath(DEFAULT_INPUT_PATH);
    pub output: OutputTarget = OutputTarget.fromFilePath(DEFAULT_OUTPUT_PATH);
    pub force_terminal_feedback: bool = false;
    pub emit_sigint_on_ctrl_c: bool = true;

    pub static fn default(): Config {
        return ConfigBuilder.new().build();
    }
}

/// Fluent builder for constructing a `Config`.
pub struct ConfigBuilder {
    pub feedback: PasswordFeedback = PasswordFeedback.hide();
    pub input: InputTarget = InputTarget.fromFilePath(DEFAULT_INPUT_PATH);
    pub output: OutputTarget = OutputTarget.fromFilePath(DEFAULT_OUTPUT_PATH);
    pub force_terminal_feedback: bool = false;
    pub emit_sigint_on_ctrl_c: bool = true;

    pub static fn new(): ConfigBuilder {
        return ConfigBuilder {
            feedback: PasswordFeedback.hide(),
            input: InputTarget.fromFilePath(DEFAULT_INPUT_PATH),
            output: OutputTarget.fromFilePath(DEFAULT_OUTPUT_PATH),
            force_terminal_feedback: false,
            emit_sigint_on_ctrl_c: true,
        };
    }

    pub static fn default(): ConfigBuilder {
        return ConfigBuilder.new();
    }

    /// Set visual feedback to mask every typed character with `mask_ch`.
    pub fn passwordFeedbackMask(mask_ch: u21): ConfigBuilder {
        return ConfigBuilder {
            feedback: PasswordFeedback.mask(mask_ch),
            input: _.input,
            output: _.output,
            force_terminal_feedback: _.force_terminal_feedback,
            emit_sigint_on_ctrl_c: _.emit_sigint_on_ctrl_c,
        };
    }

    /// Show first `length` characters in plaintext, then mask with `mask_ch`.
    pub fn passwordFeedbackPartialMask(mask_ch: u21, length: usize): ConfigBuilder {
        return ConfigBuilder {
            feedback: PasswordFeedback.partialMask(mask_ch, length),
            input: _.input,
            output: _.output,
            force_terminal_feedback: _.force_terminal_feedback,
            emit_sigint_on_ctrl_c: _.emit_sigint_on_ctrl_c,
        };
    }

    /// Hide password completely while typing (default).
    pub fn passwordFeedbackHide(): ConfigBuilder {
        return ConfigBuilder {
            feedback: PasswordFeedback.hide(),
            input: _.input,
            output: _.output,
            force_terminal_feedback: _.force_terminal_feedback,
            emit_sigint_on_ctrl_c: _.emit_sigint_on_ctrl_c,
        };
    }

    /// Read password input from a filesystem path (e.g. `"/dev/tty"` or a temp file).
    pub fn inputFilePath(file_path: []const u8): ConfigBuilder {
        return ConfigBuilder {
            feedback: _.feedback,
            input: InputTarget.fromFilePath(file_path),
            output: _.output,
            force_terminal_feedback: _.force_terminal_feedback,
            emit_sigint_on_ctrl_c: _.emit_sigint_on_ctrl_c,
        };
    }

    /// Read password input from an in-memory byte slice.
    pub fn inputData(data: []const u8): ConfigBuilder {
        return ConfigBuilder {
            feedback: _.feedback,
            input: InputTarget.fromData(data),
            output: _.output,
            force_terminal_feedback: _.force_terminal_feedback,
            emit_sigint_on_ctrl_c: _.emit_sigint_on_ctrl_c,
        };
    }

    /// Read password input from an existing POSIX file descriptor.
    pub fn inputFd(fd: c_int): ConfigBuilder {
        return ConfigBuilder {
            feedback: _.feedback,
            input: InputTarget.fromFd(fd),
            output: _.output,
            force_terminal_feedback: _.force_terminal_feedback,
            emit_sigint_on_ctrl_c: _.emit_sigint_on_ctrl_c,
        };
    }

    /// Write prompts and visual feedback to a filesystem path.
    pub fn outputFilePath(file_path: []const u8): ConfigBuilder {
        return ConfigBuilder {
            feedback: _.feedback,
            input: _.input,
            output: OutputTarget.fromFilePath(file_path),
            force_terminal_feedback: _.force_terminal_feedback,
            emit_sigint_on_ctrl_c: _.emit_sigint_on_ctrl_c,
        };
    }

    /// Write prompts and visual feedback to an in-memory `SafeBuffer`.
    pub fn outputBuffer(buf: *SafeBuffer): ConfigBuilder {
        return ConfigBuilder {
            feedback: _.feedback,
            input: _.input,
            output: OutputTarget.fromBuffer(buf),
            force_terminal_feedback: _.force_terminal_feedback,
            emit_sigint_on_ctrl_c: _.emit_sigint_on_ctrl_c,
        };
    }

    /// Write prompts and visual feedback to an existing POSIX file descriptor.
    pub fn outputFd(fd: c_int): ConfigBuilder {
        return ConfigBuilder {
            feedback: _.feedback,
            input: _.input,
            output: OutputTarget.fromFd(fd),
            force_terminal_feedback: _.force_terminal_feedback,
            emit_sigint_on_ctrl_c: _.emit_sigint_on_ctrl_c,
        };
    }

    /// Discard all prompt and feedback output.
    pub fn outputDiscard(): ConfigBuilder {
        return ConfigBuilder {
            feedback: _.feedback,
            input: _.input,
            output: OutputTarget.discard(),
            force_terminal_feedback: _.force_terminal_feedback,
            emit_sigint_on_ctrl_c: _.emit_sigint_on_ctrl_c,
        };
    }

    /// Force terminal visual feedback output even when reading from non-TTY data (useful for testing).
    pub fn withForceTerminalFeedback(enable: bool): ConfigBuilder {
        return ConfigBuilder {
            feedback: _.feedback,
            input: _.input,
            output: _.output,
            force_terminal_feedback: enable,
            emit_sigint_on_ctrl_c: _.emit_sigint_on_ctrl_c,
        };
    }

    /// Control whether Ctrl-C raises SIGINT on the current process (default true; set false in unit tests).
    pub fn withEmitSigint(enable: bool): ConfigBuilder {
        return ConfigBuilder {
            feedback: _.feedback,
            input: _.input,
            output: _.output,
            force_terminal_feedback: _.force_terminal_feedback,
            emit_sigint_on_ctrl_c: enable,
        };
    }

    /// Build the final `Config`.
    pub fn build(): Config {
        return Config {
            password_feedback: _.feedback,
            input: _.input,
            output: _.output,
            force_terminal_feedback: _.force_terminal_feedback,
            emit_sigint_on_ctrl_c: _.emit_sigint_on_ctrl_c,
        };
    }
}
