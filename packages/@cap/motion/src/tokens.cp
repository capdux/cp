// Origin: Ported from _ref/blood/pkg/motion/motion_tokens.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Built-in designer spring motion preset tokens shared across `@cap/ui`, `CapSurf`,
// `@cappage/ui`, `CapEDA`, `CapBIM`, and `@cap/opentui`.

const std = @import("std");
import { Spring, Token } from "./spring.cp";

/// Pointer-tied. Barely a spring: takes the edge off a jump without lagging the hand.
pub const INSTANT: Token = Token{ enter: Spring{ duration: 0.1, bounce: 0.0 }, exit: Spring{ duration: 0.1, bounce: 0.0 } };
/// Small controls answering a click: indicators, widths that lead, exits.
pub const SNAP: Token = Token{ enter: Spring{ duration: 0.25, bounce: 0.0 }, exit: Spring{ duration: 0.2, bounce: 0.0 } };
/// The default state change. Arrives and stops, no drama.
pub const SETTLE: Token = Token{ enter: Spring{ duration: 0.3, bounce: 0.0 }, exit: Spring{ duration: 0.24, bounce: 0.0 } };
/// Layout moving out of the way: siblings sliding into a gap, containers resizing.
pub const REFLOW: Token = Token{ enter: Spring{ duration: 0.4, bounce: 0.0 }, exit: Spring{ duration: 0.32, bounce: 0.0 } };
/// Big surfaces travelling: drawers, sheets, pages.
pub const GLIDE: Token = Token{ enter: Spring{ duration: 0.28, bounce: 0.0 }, exit: Spring{ duration: 0.23, bounce: 0.0 } };
/// One shape becoming another: a chip opening into its panel, a menu out of its button.
pub const MORPH: Token = Token{ enter: Spring{ duration: 0.3, bounce: 0.16 }, exit: Spring{ duration: 0.27, bounce: 0.08 } };
/// A release with a little life in it. Keep it to presses and confirmations.
pub const POP: Token = Token{ enter: Spring{ duration: 0.25, bounce: 0.15 }, exit: Spring{ duration: 0.2, bounce: 0.05 } };
/// Slow reveals and wipes the eye should follow, never utility UI.
pub const DRIFT: Token = Token{ enter: Spring{ duration: 0.85, bounce: 0.0 }, exit: Spring{ duration: 0.6, bounce: 0.0 } };
/// Small surfaces and parts answering a click: a dialog scaling in place, a switch's thumb.
pub const SWIFT: Token = Token{ enter: Spring{ duration: 0.2, bounce: 0.0 }, exit: Spring{ duration: 0.15, bounce: 0.0 } };
/// The leading edge of a selected indicator stretching to a new choice.
pub const LEAD: Token = Token{ enter: Spring{ duration: 0.15, bounce: 0.0 }, exit: Spring{ duration: 0.15, bounce: 0.0 } };
/// The trailing edge of a selected indicator stretching to a new choice.
pub const TRAIL: Token = Token{ enter: Spring{ duration: 0.22, bounce: 0.0 }, exit: Spring{ duration: 0.22, bounce: 0.0 } };
/// A cinematic camera move in a film or explainer. An interactive pan or zoom uses glide.
pub const CAMERA: Token = Token{ enter: Spring{ duration: 1.2, bounce: 0.0 }, exit: Spring{ duration: 1.2, bounce: 0.0 } };

/// Lookup any built-in motion token by lowercase or uppercase preset name.
pub fn tokenByName(name: []const u8): Token? {
    if (std.mem.eql(u8, name, "instant") || std.mem.eql(u8, name, "INSTANT")) return INSTANT;
    if (std.mem.eql(u8, name, "snap") || std.mem.eql(u8, name, "SNAP")) return SNAP;
    if (std.mem.eql(u8, name, "settle") || std.mem.eql(u8, name, "SETTLE")) return SETTLE;
    if (std.mem.eql(u8, name, "reflow") || std.mem.eql(u8, name, "REFLOW")) return REFLOW;
    if (std.mem.eql(u8, name, "glide") || std.mem.eql(u8, name, "GLIDE")) return GLIDE;
    if (std.mem.eql(u8, name, "morph") || std.mem.eql(u8, name, "MORPH")) return MORPH;
    if (std.mem.eql(u8, name, "pop") || std.mem.eql(u8, name, "POP")) return POP;
    if (std.mem.eql(u8, name, "drift") || std.mem.eql(u8, name, "DRIFT")) return DRIFT;
    if (std.mem.eql(u8, name, "swift") || std.mem.eql(u8, name, "SWIFT")) return SWIFT;
    if (std.mem.eql(u8, name, "lead") || std.mem.eql(u8, name, "LEAD")) return LEAD;
    if (std.mem.eql(u8, name, "trail") || std.mem.eql(u8, name, "TRAIL")) return TRAIL;
    if (std.mem.eql(u8, name, "camera") || std.mem.eql(u8, name, "CAMERA")) return CAMERA;
    return null;
}
