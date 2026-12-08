// KaTeX Style (TeX math styles: D, D', T, T', S, S', SS, SS')
// Ported from src/Style.ts
const std = @import("std");
import { StyleStr } from "./types.cp";

pub const D: u8 = 0;
pub const Dc: u8 = 1;
pub const T: u8 = 2;
pub const Tc: u8 = 3;
pub const S: u8 = 4;
pub const Sc: u8 = 5;
pub const SS: u8 = 6;
pub const SSc: u8 = 7;

const SUP_LOOKUP: [8]u8 = [S, Sc, S, Sc, SS, SSc, SS, SSc];
const SUB_LOOKUP: [8]u8 = [Sc, Sc, Sc, Sc, SSc, SSc, SSc, SSc];
const FRAC_NUM_LOOKUP: [8]u8 = [T, Tc, S, Sc, SS, SSc, SS, SSc];
const FRAC_DEN_LOOKUP: [8]u8 = [Tc, Tc, Sc, Sc, SSc, SSc, SSc, SSc];
const CRAMP_LOOKUP: [8]u8 = [Dc, Dc, Tc, Tc, Sc, Sc, SSc, SSc];
const TEXT_LOOKUP: [8]u8 = [D, Dc, T, Tc, T, Tc, T, Tc];

pub struct Style {
    id: u8,
    size: u8,
    cramped: bool,

    pub fn sup(): Style {
        return STYLES[SUP_LOOKUP[_.id]];
    }

    pub fn sub(): Style {
        return STYLES[SUB_LOOKUP[_.id]];
    }

    pub fn fracNum(): Style {
        return STYLES[FRAC_NUM_LOOKUP[_.id]];
    }

    pub fn fracDen(): Style {
        return STYLES[FRAC_DEN_LOOKUP[_.id]];
    }

    pub fn cramp(): Style {
        return STYLES[CRAMP_LOOKUP[_.id]];
    }

    pub fn text(): Style {
        return STYLES[TEXT_LOOKUP[_.id]];
    }

    /// Returns true if this style is tightly spaced (script or scriptscript).
    pub fn isTight(): bool {
        return _.size >= 2;
    }

    /// Returns true if this style is display style (D or D').
    pub fn isDisplay(): bool {
        return _.id == D || _.id == Dc;
    }

    /// Returns true if this style is text style (T or T').
    pub fn isText(): bool {
        return _.id == T || _.id == Tc;
    }

    /// Returns true if this style is script style (S or S').
    pub fn isScript(): bool {
        return _.id == S || _.id == Sc;
    }

    /// Returns true if this style is scriptscript style (SS or SS').
    pub fn isScriptScript(): bool {
        return _.id == SS || _.id == SSc;
    }

    /// HTML class name corresponding to this style's size.
    pub fn cls(): []const u8 {
        return switch (_.size) {
            0 => "textstyle",
            1 => "textstyle",
            2 => "scriptstyle",
            else => "scriptscriptstyle",
        };
    }

    /// Adjusts CSS class for transitioning from `oldStyle` to `this`.
    pub fn adjustTo(oldStyle: Style): []const u8 {
        if (_.size == oldStyle.size) return "";
        return _.cls();
    }

    pub fn eql(other: Style): bool {
        return _.id == other.id;
    }

    pub static fn fromId(id: u8): Style {
        if (id < 8) return STYLES[id];
        return TEXT_STYLE;
    }

    pub static fn fromStyleStr(s: StyleStr): Style {
        return switch (s) {
            .display => DISPLAY_STYLE,
            .text => TEXT_STYLE,
            .script => SCRIPT_STYLE,
            .scriptscript => SCRIPTSCRIPT_STYLE,
        };
    }
}

pub const DISPLAY_STYLE = Style{ id: D, size: 0, cramped: false };
pub const DISPLAY_CRAMPED_STYLE = Style{ id: Dc, size: 0, cramped: true };
pub const TEXT_STYLE = Style{ id: T, size: 1, cramped: false };
pub const TEXT_CRAMPED_STYLE = Style{ id: Tc, size: 1, cramped: true };
pub const SCRIPT_STYLE = Style{ id: S, size: 2, cramped: false };
pub const SCRIPT_CRAMPED_STYLE = Style{ id: Sc, size: 2, cramped: true };
pub const SCRIPTSCRIPT_STYLE = Style{ id: SS, size: 3, cramped: false };
pub const SCRIPTSCRIPT_CRAMPED_STYLE = Style{ id: SSc, size: 3, cramped: true };

pub const STYLES: [8]Style = [
    DISPLAY_STYLE,
    DISPLAY_CRAMPED_STYLE,
    TEXT_STYLE,
    TEXT_CRAMPED_STYLE,
    SCRIPT_STYLE,
    SCRIPT_CRAMPED_STYLE,
    SCRIPTSCRIPT_STYLE,
    SCRIPTSCRIPT_CRAMPED_STYLE,
];
