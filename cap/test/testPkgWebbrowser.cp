// cap/test/testPkgWebbrowser.cp — Tests for webbrowser package
const std = @import("std");
import { expect } from "cap:test";
import {
    Browser,
    BrowserOptions,
    WebbrowserErrorKind,
    TargetType,
    tokenizeWindowsCommand,
    freeTokenList,
    expandFieldCodes,
    browserEnvCmdArr,
    isTextBrowser,
    isWslReleaseString,
    classifyDesktopEnv,
    base64Encode,
    wslPsEncodedStart,
    parseRegQueryValue,
    parseDesktopExec,
    parseMimeappsDefaultBrowser,
    buildFlatpakPortalArgs,
    bundleIdForBrowser,
    mapLaunchOsStatus,
    buildMacosOpenCmd,
    uncAwareUrlArg,
    getBrowserCmd,
    buildAndroidIntent,
    buildWasmOpenPlan,
    openBrowserWithOptions,
} from "webbrowser";

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Browser parsing & display
    {
        expect(Browser.fromStr("firefox").? == Browser.Firefox);
        expect(Browser.fromStr("chrome").? == Browser.Chrome);
        expect(Browser.fromStr("ie").? == Browser.InternetExplorer);
        expect(Browser.fromStr("internet explorer").? == Browser.InternetExplorer);
        expect(Browser.fromStr("safari").? == Browser.Safari);
        expect(Browser.fromStr("webpositive").? == Browser.WebPositive);
        expect(Browser.fromStr("unknown") == null);
        expect(std.mem.eql(u8, Browser.Default.displayName(), "Default"));
        expect(std.mem.eql(u8, Browser.InternetExplorer.displayName(), "Internet Explorer"));
    }

    // 2. TargetType parsing (HTTP, local file, Windows drive, UNC path, hardened mode)
    {
        let r1 = TargetType.parse(alloc, "https://github.com/amodm/webbrowser-rs");
        expect(r1.ok);
        defer r1.target.deinit();
        expect(r1.target.isHttp());
        expect(std.mem.eql(u8, r1.target.scheme(), "https"));
        expect(std.mem.eql(u8, r1.target.hostStr().?, "github.com"));

        let r2 = TargetType.parse(alloc, "\\\\server\\share\\index.html");
        expect(r2.ok);
        defer r2.target.deinit();
        expect(!r2.target.isHttp());
        const unc = try uncAwareUrlArg(alloc, &r2.target);
        defer alloc.free(unc);
        expect(std.mem.eql(u8, unc, "file://///server/share/index.html"));

        // Hardened mode rejects non-http(s) URLs
        const err = openBrowserWithOptions(alloc, Browser.Default, "file:///tmp/test.html", BrowserOptions.new().withHardened(true).withDryRun(true));
        expect(err.kind == WebbrowserErrorKind.InvalidInput);
    }

    // 3. Windows UCRT command-line tokenizer (including UTF-8 & escaped quotes)
    {
        let toks = try tokenizeWindowsCommand(alloc, "\"C:\\Program Files\\浏览器.exe\" 用户 \"%1\"");
        defer freeTokenList(alloc, &toks);
        expect(toks.items.len == 3);
        expect(std.mem.eql(u8, toks.items[0], "C:\\Program Files\\浏览器.exe"));
        expect(std.mem.eql(u8, toks.items[1], "用户"));
        expect(std.mem.eql(u8, toks.items[2], "%1"));

        let r = TargetType.parse(alloc, "https://example.com");
        defer r.target.deinit();
        let cmd = (try getBrowserCmd(alloc, "\"C:\\browser.exe\" --new-tab \"%1\"", &r.target)).?;
        defer cmd.deinit();
        expect(cmd.argCount() == 3);
        expect(std.mem.eql(u8, cmd.argv.items[2], "https://example.com"));
    }

    // 4. Unix helpers: $BROWSER expansion, text browsers, WSL, Base64, .desktop, mimeapps.list
    {
        const fc = try expandFieldCodes(alloc, "open=%s%%", "https://cp-lang.org");
        defer alloc.free(fc.text);
        expect(fc.substituted);
        expect(std.mem.eql(u8, fc.text, "open=https://cp-lang.org%"));

        let arr = try browserEnvCmdArr(alloc, "firefox --new-tab", "https://cp-lang.org");
        defer freeTokenList(alloc, &arr);
        expect(arr.items.len == 3);
        expect(std.mem.eql(u8, arr.items[2], "https://cp-lang.org"));

        expect(isTextBrowser("/usr/bin/lynx"));
        expect(isTextBrowser("w3m"));
        expect(!isTextBrowser("/usr/bin/firefox"));
        expect(isWslReleaseString("5.15.90.1-microsoft-standard-WSL2"));
        expect(!isWslReleaseString("6.8.0-generic"));
        expect(std.mem.eql(u8, classifyDesktopEnv("ubuntu:GNOME", null, false), "gnome"));
        expect(std.mem.eql(u8, classifyDesktopEnv(null, "plasma", true), "kde"));

        const b64 = try base64Encode(alloc, "hello");
        defer alloc.free(b64);
        expect(std.mem.eql(u8, b64, "aGVsbG8="));

        const ps = try wslPsEncodedStart(alloc, "https://example.com/a'b");
        defer alloc.free(ps);
        expect(ps.len > 20);

        const reg_val = parseRegQueryValue("    (Default)    REG_SZ    \"C:\\chrome.exe\" \"%1\"\r\n").?;
        expect(std.mem.eql(u8, reg_val, "\"C:\\chrome.exe\" \"%1\""));

        const desktop_src = "[Desktop Entry]\nName=Firefox\nExec=/usr/bin/firefox --new-window %u\n";
        let dargs = (try parseDesktopExec(alloc, desktop_src, "https://example.com")).?;
        defer freeTokenList(alloc, &dargs);
        expect(dargs.items.len == 3);
        expect(std.mem.eql(u8, dargs.items[0], "/usr/bin/firefox"));
        expect(std.mem.eql(u8, dargs.items[2], "https://example.com"));

        const mime_src = "[Default Applications]\nx-scheme-handler/https=firefox.desktop;chromium.desktop;\n";
        expect(std.mem.eql(u8, parseMimeappsDefaultBrowser(mime_src).?, "firefox.desktop"));

        let fp = try buildFlatpakPortalArgs(alloc, "https://example.com");
        defer fp.deinit();
        expect(std.mem.eql(u8, fp.program(), "gdbus"));
    }

    // 5. macOS, Android, iOS, Wasm helpers
    {
        expect(std.mem.eql(u8, bundleIdForBrowser(Browser.Safari).?, "com.apple.Safari"));
        expect(bundleIdForBrowser(Browser.InternetExplorer) == null);
        expect(mapLaunchOsStatus(-10814) == WebbrowserErrorKind.NotFound);
        expect(mapLaunchOsStatus(-10826) == WebbrowserErrorKind.PermissionDenied);

        let mcmd = (try buildMacosOpenCmd(alloc, Browser.Firefox, "https://example.com", BrowserOptions.new().withDontSwitch(true))).?;
        defer mcmd.deinit();
        expect(std.mem.eql(u8, mcmd.argv.items[1], "-g"));
        expect(std.mem.eql(u8, mcmd.argv.items[2], "-b"));

        let r = TargetType.parse(alloc, "https://example.com");
        defer r.target.deinit();
        const intent = buildAndroidIntent(&r.target).?;
        expect(std.mem.eql(u8, intent.uri, "https://example.com"));
        const wp = buildWasmOpenPlan(&r.target, BrowserOptions.new().withTargetHint("_self")).?;
        expect(std.mem.eql(u8, wp.target, "_self"));
    }
}
