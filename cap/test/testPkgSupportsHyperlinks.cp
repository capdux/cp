// Tests for supports-hyperlinks (crates.io/supports-hyperlinks@3.2.0)
import { test, expect } from "cap:test";
import {
    Stream,
    HyperlinkEnv,
    supportsHyperlinksWithEnv,
    onWithEnv,
    supports_hyperlinks,
    on,
} from "supports-hyperlinks";

test("supports-hyperlinks: FORCE_HYPERLINK overrides", () => {
    expect(supportsHyperlinksWithEnv(HyperlinkEnv { force_hyperlink: "1" })).toBe(true);
    expect(supportsHyperlinksWithEnv(HyperlinkEnv { force_hyperlink: " 1 \n" })).toBe(true);
    expect(supportsHyperlinksWithEnv(HyperlinkEnv { force_hyperlink: "0", term_program: "WezTerm" })).toBe(false);
    expect(supportsHyperlinksWithEnv(HyperlinkEnv { force_hyperlink: " 0 " })).toBe(false);
    // FORCE_HYPERLINK=1 works even when not a TTY
    expect(onWithEnv(HyperlinkEnv { force_hyperlink: "1" }, false)).toBe(true);
    expect(onWithEnv(HyperlinkEnv { force_hyperlink: "0" }, true)).toBe(false);
});

test("supports-hyperlinks: terminal detection rules", () => {
    expect(supportsHyperlinksWithEnv(HyperlinkEnv {})).toBe(false);
    expect(supportsHyperlinksWithEnv(HyperlinkEnv { domterm: "1" })).toBe(true);
    expect(supportsHyperlinksWithEnv(HyperlinkEnv { vte_version: "5000" })).toBe(true);
    expect(supportsHyperlinksWithEnv(HyperlinkEnv { vte_version: "4999" })).toBe(false);
    expect(supportsHyperlinksWithEnv(HyperlinkEnv { term_program: "WezTerm" })).toBe(true);
    expect(supportsHyperlinksWithEnv(HyperlinkEnv { term_program: "ghostty" })).toBe(true);
    expect(supportsHyperlinksWithEnv(HyperlinkEnv { term_program: "zed" })).toBe(true);
    expect(supportsHyperlinksWithEnv(HyperlinkEnv { term_program: "Apple_Terminal" })).toBe(false);
    expect(supportsHyperlinksWithEnv(HyperlinkEnv { term: "xterm-kitty" })).toBe(true);
    expect(supportsHyperlinksWithEnv(HyperlinkEnv { term: "alacritty-direct" })).toBe(true);
    expect(supportsHyperlinksWithEnv(HyperlinkEnv { colorterm: "xfce4-terminal" })).toBe(true);
    expect(supportsHyperlinksWithEnv(HyperlinkEnv { wt_session: "abc" })).toBe(true);
    expect(supportsHyperlinksWithEnv(HyperlinkEnv { konsole_version: "220400" })).toBe(true);
    expect(onWithEnv(HyperlinkEnv { term_program: "vscode" }, true)).toBe(true);
    expect(onWithEnv(HyperlinkEnv { term_program: "vscode" }, false)).toBe(false);
    * = supports_hyperlinks();
    * = on(Stream.Stdout);
    * = on(Stream.Stderr);
});
