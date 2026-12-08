const std = @import("std");

pub const MAX_OTP_LENGTH: usize = 64;
pub const MAX_ANCESTOR_BOXES: usize = 16;

pub const TextAlign = enum {
    left,
    center,
    right,

    pub fn toCss(): []const u8 {
        return switch (_) {
            .left => "left",
            .center => "center",
            .right => "right",
        };
    }
};

pub const SelectionDirection = enum {
    none,
    forward,
    backward,

    pub fn toStr(): []const u8 {
        return switch (_) {
            .none => "none",
            .forward => "forward",
            .backward => "backward",
        };
    }
};

pub const InputMode = enum {
    numeric,
    text,
    decimal,
    tel,
    search,
    email,
    url,
    none,

    pub fn toStr(): []const u8 {
        return switch (_) {
            .numeric => "numeric",
            .text => "text",
            .decimal => "decimal",
            .tel => "tel",
            .search => "search",
            .email => "email",
            .url => "url",
            .none => "none",
        };
    }
};

pub const PushPasswordManagerStrategy = enum {
    increase_width,
    experimental_no_flickering,
    none,
};

pub const SlotProps = struct {
    pub isActive: bool,
    pub char: u8?,
    pub placeholderChar: u8?,
    pub hasFakeCaret: bool,
};

pub const RenderProps = struct {
    pub slots: [MAX_OTP_LENGTH]SlotProps,
    pub slotCount: usize,
    pub isFocused: bool,
    pub isHovering: bool,

    pub fn activeSlots(): []const SlotProps {
        return _.slots[0.._.slotCount];
    }
};

pub const RootStyleSnapshot = struct {
    pub position: []const u8,
    pub cursor: []const u8,
    pub userSelect: []const u8,
    pub webkitUserSelect: []const u8,
    pub pointerEvents: []const u8,
};

pub const InputStyleSnapshot = struct {
    pub position: []const u8,
    pub inset: []const u8,
    pub width: []const u8,
    pub clipPath: ([]const u8)?,
    pub height: []const u8,
    pub display: []const u8,
    pub textAlign: []const u8,
    pub opacity: []const u8,
    pub color: []const u8,
    pub pointerEvents: []const u8,
    pub background: []const u8,
    pub caretColor: []const u8,
    pub lineHeight: []const u8,
    pub letterSpacing: []const u8,
    pub fontSize: []const u8,
    pub fontFamily: []const u8,
    pub fontVariantNumeric: []const u8,
};

pub const SYNC_TIMEOUT_DELAYS_MS: [3]u32 = [0, 10, 50];

pub const AUTOFILL_STYLES: []const u8 = "background: transparent !important; color: transparent !important; border-color: transparent !important; opacity: 0 !important; box-shadow: none !important; -webkit-box-shadow: none !important; -webkit-text-fill-color: transparent !important;";

pub const NOSCRIPT_CSS_FALLBACK: []const u8 =
    "\n[data-input-otp] {\n" ++
    "  --nojs-bg: white !important;\n" ++
    "  --nojs-fg: black !important;\n" ++
    "  background-color: var(--nojs-bg) !important;\n" ++
    "  color: var(--nojs-fg) !important;\n" ++
    "  caret-color: var(--nojs-fg) !important;\n" ++
    "  letter-spacing: .25em !important;\n" ++
    "  text-align: center !important;\n" ++
    "  border: 1px solid var(--nojs-fg) !important;\n" ++
    "  border-radius: 4px !important;\n" ++
    "  width: 100% !important;\n" ++
    "}\n" ++
    "@media (prefers-color-scheme: dark) {\n" ++
    "  [data-input-otp] {\n" ++
    "    --nojs-bg: black !important;\n" ++
    "    --nojs-fg: white !important;\n" ++
    "  }\n" ++
    "}";
