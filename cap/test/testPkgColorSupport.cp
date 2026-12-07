// Tests for color-support (npm/color-support@1.1.3)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    ColorSupportResult,
    ColorSupportEnv,
    ColorSupportOptions,
    colorSupport,
    browserColorSupport,
    hasNone,
    hasBasic,
    has256,
    has16m,
} from "color-support";

test("color-support: explicit level and TTY/dumb/win32 checks", () => {
    const r0 = colorSupport(ColorSupportOptions { level: 0 });
    expect(r0 == null).toBe(true);

    const r0a = colorSupport(ColorSupportOptions { level: 0, alwaysReturn: true }).?;
    expect(r0a.level == 0 and !r0a.hasBasic).toBe(true);

    const r3 = colorSupport(ColorSupportOptions { level: 3 }).?;
    expect(r3.level == 3 and r3.hasBasic and r3.has256 and r3.has16m).toBe(true);

    // Non-TTY returns null
    const no_tty = colorSupport(ColorSupportOptions {
        isTTY: false,
        term: "xterm-256color",
    });
    expect(no_tty == null).toBe(true);

    // Dumb terminal returns null unless COLORTERM or ignoreDumb
    const dumb = colorSupport(ColorSupportOptions {
        isTTY: true,
        term: "dumb",
    });
    expect(dumb == null).toBe(true);

    const dumb_colorterm = colorSupport(ColorSupportOptions {
        isTTY: true,
        term: "dumb",
        env: ColorSupportEnv { COLORTERM: "1" },
    }).?;
    expect(dumb_colorterm.level == 1).toBe(true);

    // win32 returns basic
    const win = colorSupport(ColorSupportOptions {
        isTTY: true,
        platform: "win32",
    }).?;
    expect(win.level == 1 and win.hasBasic and !win.has256).toBe(true);
});

test("color-support: TMUX, CI, TERM_PROGRAM, and TERM patterns", () => {
    const tmux = colorSupport(ColorSupportOptions {
        isTTY: true,
        env: ColorSupportEnv { TMUX: "/tmp/tmux-1000/default,123,0" },
    }).?;
    expect(tmux.level == 2 and tmux.has256 and !tmux.has16m).toBe(true);

    const ci_none = colorSupport(ColorSupportOptions {
        isTTY: true,
        env: ColorSupportEnv { CI: "true", TERM: "xterm-256color" },
    });
    expect(ci_none == null).toBe(true);

    const ci_travis = colorSupport(ColorSupportOptions {
        isTTY: true,
        env: ColorSupportEnv { CI: "true", TRAVIS: "true" },
    }).?;
    expect(ci_travis.level == 2).toBe(true);

    const iterm2 = colorSupport(ColorSupportOptions {
        isTTY: true,
        env: ColorSupportEnv { TERM_PROGRAM: "iTerm.app", TERM_PROGRAM_VERSION: "2.9.0" },
    }).?;
    expect(iterm2.level == 2).toBe(true);

    const iterm3 = colorSupport(ColorSupportOptions {
        isTTY: true,
        env: ColorSupportEnv { TERM_PROGRAM: "iTerm.app", TERM_PROGRAM_VERSION: "3.4.0" },
    }).?;
    expect(iterm3.level == 3 and iterm3.has16m).toBe(true);

    const hyper = colorSupport(ColorSupportOptions {
        isTTY: true,
        env: ColorSupportEnv { TERM_PROGRAM: "Hyper" },
    }).?;
    expect(hyper.level == 3).toBe(true);

    const xterm256 = colorSupport(ColorSupportOptions {
        isTTY: true,
        term: "xterm-256color",
    }).?;
    expect(xterm256.level == 2).toBe(true);

    const screen = colorSupport(ColorSupportOptions {
        isTTY: true,
        term: "SCREEN",
    }).?;
    expect(screen.level == 1).toBe(true);

    const br = browserColorSupport(ColorSupportOptions { alwaysReturn: true }).?;
    expect(br.level == 0).toBe(true);
    expect(hasNone(ColorSupportOptions {}) == null).toBe(true);
    expect(hasBasic().level == 1).toBe(true);
    expect(has256().level == 2).toBe(true);
    expect(has16m().level == 3).toBe(true);
});
