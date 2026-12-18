// Severity levels (`Level`, `LevelInner`), diagnostic `Title`, `Id`, and `DiagnosticMessage`.

const std = @import("std");
import { SgrStyle } from "cap:ansi";
import { Stylesheet } from "./stylesheet.cp";

pub const ERROR_TXT: []const u8 = "error";
pub const HELP_TXT: []const u8 = "help";
pub const INFO_TXT: []const u8 = "info";
pub const NOTE_TXT: []const u8 = "note";
pub const WARNING_TXT: []const u8 = "warning";

/// Internal severity discriminant for diagnostic levels.
pub enum LevelInner {
    Error,
    Warning,
    Info,
    Note,
    Help,

    /// Resolve the SGR style for this level from `stylesheet`.
    pub fn style(stylesheet: Stylesheet): SgrStyle {
        switch (_) {
            .Error => return stylesheet.err_style,
            .Warning => return stylesheet.warning,
            .Info => return stylesheet.info,
            .Note => return stylesheet.note,
            .Help => return stylesheet.help,
        }
    }

    /// Default textual label for this severity level.
    pub fn defaultText(): []const u8 {
        switch (_) {
            .Error => return ERROR_TXT,
            .Warning => return WARNING_TXT,
            .Info => return INFO_TXT,
            .Note => return NOTE_TXT,
            .Help => return HELP_TXT,
        }
    }

    /// Numeric ordering rank (Error < Warning < Info < Note < Help).
    pub fn rank(): u8 {
        switch (_) {
            .Error => return 0,
            .Warning => return 1,
            .Info => return 2,
            .Note => return 3,
            .Help => return 4,
        }
    }
}

/// Controls how a `Level`'s textual name is displayed.
pub enum LevelNameMode {
    /// Use the default severity label (e.g. `"error"`, `"warning"`).
    Default,
    /// Use a caller-supplied custom label string.
    Custom,
    /// Hide the level label completely (`Level.noName()`).
    Hidden,
}

/// Diagnostic error/warning identifier with optional documentation URL.
pub struct Id {
    pub id: ([]const u8)?,
    pub url: ([]const u8)?,

    pub static fn empty(): Id {
        return Id {
            id: null,
            url: null,
        };
    }

    pub static fn fromCode(code: []const u8): Id {
        return Id {
            id: code,
            url: null,
        };
    }

    pub fn hasId(): bool {
        return _.id != null;
    }
}

/// A title that introduces a `Group`, describing the main diagnostic point.
/// Created via `Level.primaryTitle(...)` or `Level.secondaryTitle(...)`.
pub struct Title {
    pub level: Level,
    pub id: Id?,
    pub footnote_marker: ([]const u8)?,
    pub text: []const u8,
    pub allows_styling: bool,

    /// Attach a diagnostic code/identifier (e.g. `"E0308"`).
    pub fn withId(code: []const u8): Title {
        let res = _.*;
        if (existing := res.id) {
            res.id = Id { id: code, url: existing.url };
        } else {
            res.id = Id { id: code, url: null };
        }
        return res;
    }

    /// Alias for `withId` matching upstream `Title::id`.
    pub fn setId(code: []const u8): Title {
        return _.withId(code);
    }

    /// Attach a documentation hyperlink URL for the diagnostic ID.
    pub fn withIdUrl(url_str: []const u8): Title {
        let res = _.*;
        if (existing := res.id) {
            res.id = Id { id: existing.id, url: url_str };
        } else {
            res.id = Id { id: null, url: url_str };
        }
        return res;
    }

    /// Attach an optional footnote marker rendered after the level/id.
    pub fn withFootnote(marker: ([]const u8)?): Title {
        let res = _.*;
        res.footnote_marker = marker;
        return res;
    }
}

/// A text message element within a `Group`.
/// Named `DiagnosticMessage` to avoid colliding with CP/Zig reserved/built-in `Message`.
pub struct DiagnosticMessage {
    pub level: Level,
    pub text: []const u8,
}

/// Unified read-only view over either a `Title` or a `DiagnosticMessage`
/// (replaces Rust's `dyn MessageOrTitle` trait object).
pub struct HeaderView {
    pub level: Level,
    pub id: Id?,
    pub footnote_marker: ([]const u8)?,
    pub text: []const u8,
    pub allows_styling: bool,

    pub static fn fromTitle(t: Title): HeaderView {
        return HeaderView {
            level: t.level,
            id: t.id,
            footnote_marker: t.footnote_marker,
            text: t.text,
            allows_styling: t.allows_styling,
        };
    }

    pub static fn fromMessage(m: DiagnosticMessage): HeaderView {
        return HeaderView {
            level: m.level,
            id: null,
            footnote_marker: null,
            text: m.text,
            allows_styling: true,
        };
    }
}

/// Severity level for `Title`s and `DiagnosticMessage`s.
pub struct Level {
    pub name_mode: LevelNameMode,
    pub custom_name: []const u8,
    pub level: LevelInner,

    /// Default `error:` level.
    pub static fn err(): Level {
        return ERROR;
    }

    /// Default `warning:` level.
    pub static fn warning(): Level {
        return WARNING;
    }

    /// Default `info:` level.
    pub static fn info(): Level {
        return INFO;
    }

    /// Default `note:` level.
    pub static fn note(): Level {
        return NOTE;
    }

    /// Default `help:` level.
    pub static fn help(): Level {
        return HELP;
    }

    /// Create a primary (root cause) `Title` for the first `Group` in a `Report`.
    /// Untrusted text is normalized during rendering.
    pub fn primaryTitle(text: []const u8): Title {
        return Title {
            level: _.*,
            id: null,
            footnote_marker: null,
            text: text,
            allows_styling: false,
        };
    }

    /// Create a secondary (context) `Title` for subsequent `Group`s in a `Report`.
    /// Pre-styled text is allowed and passed through without normalization.
    pub fn secondaryTitle(text: []const u8): Title {
        return Title {
            level: _.*,
            id: null,
            footnote_marker: null,
            text: text,
            allows_styling: true,
        };
    }

    /// Create a text `DiagnosticMessage` element for a `Group`.
    pub fn message(text: []const u8): DiagnosticMessage {
        return DiagnosticMessage {
            level: _.*,
            text: text,
        };
    }

    /// Replace the textual name describing this `Level`.
    /// Passing `null` hides the level name (equivalent to `noName()`).
    pub fn withName(name: ([]const u8)?): Level {
        if (n := name) {
            return Level {
                name_mode: LevelNameMode.Custom,
                custom_name: n,
                level: _.level,
            };
        }
        return Level {
            name_mode: LevelNameMode.Hidden,
            custom_name: "",
            level: _.level,
        };
    }

    /// Do not display the `Level`'s textual name.
    pub fn noName(): Level {
        return Level {
            name_mode: LevelNameMode.Hidden,
            custom_name: "",
            level: _.level,
        };
    }

    /// Return whether this level's name should be shown in output.
    pub fn isNameVisible(): bool {
        return _.name_mode != LevelNameMode.Hidden;
    }

    /// Return the textual string representation of this level.
    pub fn asStr(): []const u8 {
        switch (_.name_mode) {
            .Custom => return _.custom_name,
            .Hidden => return "",
            .Default => return _.level.defaultText(),
        }
    }

    /// Resolve the SGR style for this level from `stylesheet`.
    pub fn style(stylesheet: Stylesheet): SgrStyle {
        return _.level.style(stylesheet);
    }

    /// Structural equality check between two `Level` values.
    pub fn equals(other: Level): bool {
        if (_.level != other.level) return false;
        if (_.name_mode != other.name_mode) return false;
        if (_.name_mode == LevelNameMode.Custom) {
            return std.mem.eql(u8, _.custom_name, other.custom_name);
        }
        return true;
    }
}

/// Default `error:` `Level` constant.
pub const ERROR: Level = Level {
    name_mode: LevelNameMode.Default,
    custom_name: "",
    level: LevelInner.Error,
};

/// Default `warning:` `Level` constant.
pub const WARNING: Level = Level {
    name_mode: LevelNameMode.Default,
    custom_name: "",
    level: LevelInner.Warning,
};

/// Default `info:` `Level` constant.
pub const INFO: Level = Level {
    name_mode: LevelNameMode.Default,
    custom_name: "",
    level: LevelInner.Info,
};

/// Default `note:` `Level` constant.
pub const NOTE: Level = Level {
    name_mode: LevelNameMode.Default,
    custom_name: "",
    level: LevelInner.Note,
};

/// Default `help:` `Level` constant.
pub const HELP: Level = Level {
    name_mode: LevelNameMode.Default,
    custom_name: "",
    level: LevelInner.Help,
};
