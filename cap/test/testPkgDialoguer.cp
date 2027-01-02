// Comprehensive test suite for crates.io/dialoguer@0.12.1 pure CP port
const std = @import("std");
import { OwnedBytes } from "cap:col";
import {
    BasicHistory,
    ColorfulTheme,
    Confirm,
    Editor,
    FuzzySelect,
    Input,
    Key,
    MultiSelect,
    Paging,
    Password,
    PasswordValidator,
    PrefixCompletion,
    Select,
    SimpleTheme,
    SkimMatcher,
    Sort,
    Term,
    TermThemeRenderer,
    Theme,
    Validator,
    measureTextWidth,
    overflowLines,
    parseKeyBytes,
    splitShellWords,
    trimTrailingNewlines,
} from "dialoguer";

fn emailValidator(_ctx: (*anyopaque)?, input: []const u8): ([]const u8)? {
    for (i of 0..input.len) {
        if (input[i] == '@') return null;
    }
    return "This is not a mail address";
}

fn minPasswordLenValidator(_ctx: (*anyopaque)?, input: []const u8): ([]const u8)? {
    if (input.len >= 6) return null;
    return "Password must be at least 6 characters";
}

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // -------------------------------------------------------------------------
    // 1. Key & ANSI escape sequence parsing
    // -------------------------------------------------------------------------
    {
        const p_up = parseKeyBytes("\x1b[A");
        try std.testing.expect(p_up.key.equals(Key.arrowUp()));
        try std.testing.expectEqual(usize(3), p_up.consumed);

        const p_down = parseKeyBytes("\x1b[B");
        try std.testing.expect(p_down.key.equals(Key.arrowDown()));

        const p_btab = parseKeyBytes("\x1b[Z");
        try std.testing.expect(p_btab.key.equals(Key.backTab()));

        const p_del = parseKeyBytes("\x1b[3~");
        try std.testing.expect(p_del.key.equals(Key.del()));
        try std.testing.expectEqual(usize(4), p_del.consumed);

        const p_alt_b = parseKeyBytes("\x1bb");
        try std.testing.expect(p_alt_b.key.isUnknownEscChar('b'));
        try std.testing.expectEqual(usize(2), p_alt_b.consumed);

        const p_esc = parseKeyBytes("\x1b");
        try std.testing.expect(p_esc.key.equals(Key.escape()));

        const p_utf8 = parseKeyBytes("界");
        try std.testing.expect(p_utf8.key.isChar(0x754C));
        try std.testing.expectEqual(usize(3), p_utf8.consumed);
    }

    // -------------------------------------------------------------------------
    // 2. measureTextWidth, overflowLines, SimpleTheme, ColorfulTheme, Renderer
    // -------------------------------------------------------------------------
    {
        const w38: [1]usize = [38];
        const w39: [1]usize = [39];
        const w100: [1]usize = [100];
        const w200: [2]usize = [100, 100];
        try std.testing.expectEqual(usize(0), overflowLines(&w38, 40, 2));
        try std.testing.expectEqual(usize(1), overflowLines(&w39, 40, 2));
        try std.testing.expectEqual(usize(2), overflowLines(&w100, 40, 2));
        try std.testing.expectEqual(usize(4), overflowLines(&w200, 40, 2));
        try std.testing.expectEqual(usize(0), overflowLines(&w100, 0, 2));

        // Upstream TermThemeRenderer::input_prompt_width_uses_last_line test cases
        let term = Term.bufferedStderr(alloc);
        defer term.deinit();
        let render = TermThemeRenderer.new(&term, Theme.simple());

        try std.testing.expectEqual(usize(8), try render.inputPrompt("prompt", null));
        try std.testing.expectEqual(usize(3), try render.inputPrompt("first\nx", null));
        try std.testing.expectEqual(usize(2), try render.inputPrompt("first\n", null));
        try std.testing.expectEqual(usize(4), try render.inputPrompt("first\n\x1b[31m界\x1b[0m", null));
        try std.testing.expectEqual(usize(7), try render.inputPrompt("prompt", "first\nlast"));

        // SimpleTheme formatting checks
        const st = SimpleTheme.new();
        let buf = OwnedBytes.init(alloc);
        try st.formatConfirmPrompt(alloc, *buf, "Continue?", true);
        try std.testing.expectEqualStrings("Continue? [Y/n] ", buf.asSlice());

        buf.clearRetainingCapacity();
        try st.formatMultiSelectPromptItem(alloc, *buf, "Alpha", true, true);
        try std.testing.expectEqualStrings("> [x] Alpha", buf.asSlice());

        buf.clearRetainingCapacity();
        try st.formatFuzzySelectPrompt(alloc, *buf, "Pick", "hello", 2);
        try std.testing.expectEqualStrings("Pick he|llo", buf.asSlice());

        // ColorfulTheme formatting checks (contains ANSI SGR codes and icons)
        const ct = ColorfulTheme.default();
        buf.clearRetainingCapacity();
        try ct.formatConfirmPromptSelection(alloc, *buf, "Proceed?", true);
        try std.testing.expect(std.mem.indexOf(u8, buf.asSlice(), "Proceed?") != null);
        try std.testing.expect(std.mem.indexOf(u8, buf.asSlice(), "yes") != null);
        try std.testing.expect(std.mem.indexOf(u8, buf.asSlice(), "\x1b[") != null);

        buf.clearRetainingCapacity();
        try ct.formatPasswordPromptSelection(alloc, *buf, "Secret");
        try std.testing.expect(std.mem.indexOf(u8, buf.asSlice(), "********") != null);
    }

    // -------------------------------------------------------------------------
    // 3. BasicHistory, Paging, SkimMatcher, Editor
    // -------------------------------------------------------------------------
    {
        let hist = BasicHistory.new(alloc).maxEntries(3).noDuplicates(true);
        defer hist.deinit();
        try hist.write("first");
        try hist.write("second");
        try hist.write("third");
        try hist.write("second"); // deduplicated and moved to front
        try std.testing.expectEqual(usize(3), hist.len());
        try std.testing.expectEqualStrings("second", hist.read(0).?);
        try std.testing.expectEqualStrings("third", hist.read(1).?);
        try std.testing.expectEqualStrings("first", hist.read(2).?);
        try std.testing.expect(hist.read(3) == null);

        try hist.write("fourth"); // evicts "first"
        try std.testing.expectEqual(usize(3), hist.len());
        try std.testing.expectEqualStrings("fourth", hist.read(0).?);
        try std.testing.expectEqualStrings("third", hist.read(2).?);

        // Paging
        let pterm = Term.mock(alloc, 5, 80); // rows=5 => capacity=3
        defer pterm.deinit();
        let paging = Paging.new(&pterm, 8, null);
        try std.testing.expect(paging.active);
        try std.testing.expectEqual(usize(3), paging.capacity);
        try std.testing.expectEqual(usize(3), paging.pages);
        try std.testing.expectEqual(usize(3), paging.nextPage());
        try std.testing.expectEqual(usize(6), paging.nextPage());
        try std.testing.expectEqual(usize(0), paging.nextPage()); // wrap
        try std.testing.expectEqual(usize(6), paging.previousPage()); // wrap back

        // SkimMatcher
        const matcher = SkimMatcher.default();
        const score_good = (try matcher.fuzzyMatch(alloc, "fuzzy_select_prompt", "fsp")).?;
        const score_none = try matcher.fuzzyMatch(alloc, "hello", "xyz");
        try std.testing.expect(score_good > 0);
        try std.testing.expect(score_none == null);

        // Editor helpers
        try std.testing.expectEqualStrings("hello", trimTrailingNewlines("hello\r\n\n"));
        let words = try splitShellWords(alloc, "code --wait 'my file.txt'");
        defer {
            for (i of 0..words.items.len) alloc.free(words.items[i]);
            words.deinit();
        }
        try std.testing.expectEqual(usize(3), words.items.len);
        try std.testing.expectEqualStrings("code", words.items[0]);
        try std.testing.expectEqualStrings("--wait", words.items[1]);
        try std.testing.expectEqualStrings("my file.txt", words.items[2]);

        let ed = Editor.default();
        * = ed.requireSave(true).trimNewlines(true);
        const unsaved = try ed.editSimulated(alloc, "init", "changed\n", false);
        try std.testing.expect(unsaved == null);
        const saved = (try ed.editSimulated(alloc, "init", "changed\n\r", true)).?;
        defer alloc.free(saved);
        try std.testing.expectEqualStrings("changed", saved);
    }

    // -------------------------------------------------------------------------
    // 4. Confirm prompt
    // -------------------------------------------------------------------------
    {
        // Immediate 'y'
        let term = Term.mock(alloc, 24, 80);
        defer term.deinit();
        try term.pushChar('y');
        const ans = try Confirm.new().withPrompt("Continue?").interactOn(&term);
        try std.testing.expect(ans);
        try std.testing.expect(std.mem.indexOf(u8, term.output(), "Continue? yes") != null);

        // Default false + Enter
        let term2 = Term.mock(alloc, 24, 80);
        defer term2.deinit();
        try term2.pushKey(Key.enter());
        const ans2 = try Confirm.new().withPrompt("Delete?").default(false).interactOn(&term2);
        try std.testing.expect(!ans2);

        // waitForNewline + change mind y -> n -> Enter
        let term3 = Term.mock(alloc, 24, 80);
        defer term3.deinit();
        try term3.pushChar('y');
        try term3.pushChar('n');
        try term3.pushKey(Key.enter());
        const ans3 = try Confirm.new().withPrompt("Sure?").waitForNewline(true).interactOn(&term3);
        try std.testing.expect(!ans3);

        // interactOnOpt quit with Escape
        let term4 = Term.mock(alloc, 24, 80);
        defer term4.deinit();
        try term4.pushKey(Key.escape());
        const ans4 = try Confirm.new().withPrompt("Maybe?").interactOnOpt(&term4);
        try std.testing.expect(ans4 == null);
    }

    // -------------------------------------------------------------------------
    // 5. Input prompt (editing, completion, history, validator)
    // -------------------------------------------------------------------------
    {
        // Basic editing with Backspace + ArrowLeft + insert
        let term = Term.mock(alloc, 24, 80);
        defer term.deinit();
        try term.pushText("abx");
        try term.pushKey(Key.backspace()); // "ab"
        try term.pushKey(Key.arrowLeft()); // cursor between 'a' and 'b'
        try term.pushChar('Z'); // "aZb"
        try term.pushKey(Key.enter());
        const res = try Input.new()
            .withPrompt("Name")
            .withPostCompletionText("User")
            .interactTextOn(alloc, &term);
        defer alloc.free(res);
        try std.testing.expectEqualStrings("aZb", res);
        try std.testing.expect(std.mem.indexOf(u8, term.output(), "User: aZb") != null);

        // Tab completion + history + validator
        const candidates: [2][]const u8 = ["alice@example.com", "bob@example.com"];
        let comp = PrefixCompletion.new(&candidates);
        let hist = BasicHistory.new(alloc);
        defer hist.deinit();
        try hist.write("prev@example.com");

        let term2 = Term.mock(alloc, 24, 80);
        defer term2.deinit();
        // First try invalid email "bad", then hit Tab after typing "ali"
        try term2.pushText("bad");
        try term2.pushKey(Key.enter());
        try term2.pushText("ali");
        try term2.pushKey(Key.tab());
        try term2.pushKey(Key.enter());

        const email = try Input.new()
            .withPrompt("Email")
            .completionWithPrefix(&comp)
            .historyWithBasic(&hist)
            .validateWith(Validator.fromFn(emailValidator))
            .interactTextOn(alloc, &term2);
        defer alloc.free(email);
        try std.testing.expectEqualStrings("alice@example.com", email);
        try std.testing.expectEqualStrings("alice@example.com", hist.read(0).?);
        try std.testing.expect(std.mem.indexOf(u8, term2.output(), "This is not a mail address") != null);

        // History navigation with ArrowUp
        let term3 = Term.mock(alloc, 24, 80);
        defer term3.deinit();
        try term3.pushKey(Key.arrowUp());
        try term3.pushKey(Key.arrowUp());
        try term3.pushKey(Key.enter());
        const recalled = try Input.new()
            .withPrompt("Email")
            .historyWithBasic(&hist)
            .interactTextOn(alloc, &term3);
        defer alloc.free(recalled);
        try std.testing.expectEqualStrings("prev@example.com", recalled);
    }

    // -------------------------------------------------------------------------
    // 6. Password prompt (masked, validator, confirmation)
    // -------------------------------------------------------------------------
    {
        let term = Term.mock(alloc, 24, 80);
        defer term.deinit();
        // First attempt too short ("abc") -> rejected by validator
        try term.pushText("abc");
        try term.pushKey(Key.enter());
        // Second attempt valid ("secret1") + mismatching confirm ("wrong99") -> rejected
        try term.pushText("secret1");
        try term.pushKey(Key.enter());
        try term.pushText("wrong99");
        try term.pushKey(Key.enter());
        // Third attempt valid ("secret1") with backspace fix + matching confirm
        try term.pushText("secretX");
        try term.pushKey(Key.backspace());
        try term.pushChar('1');
        try term.pushKey(Key.enter());
        try term.pushText("secret1");
        try term.pushKey(Key.enter());

        const pw = try Password.withTheme(Theme.defaultColorful())
            .withPrompt("New Password")
            .withMask('*')
            .withConfirmation("Confirm", "Passwords mismatch")
            .validateWith(PasswordValidator.fromFn(minPasswordLenValidator))
            .interactOn(alloc, &term);
        defer alloc.free(pw);
        try std.testing.expectEqualStrings("secret1", pw);
        try std.testing.expect(std.mem.indexOf(u8, term.output(), "Passwords mismatch") != null);
        try std.testing.expect(std.mem.indexOf(u8, term.output(), "********") != null);
    }

    // -------------------------------------------------------------------------
    // 7. Select prompt (with paging & Vim navigation)
    // -------------------------------------------------------------------------
    {
        const opts: [5][]const u8 = ["Zero", "One", "Two", "Three", "Four"];
        let term = Term.mock(alloc, 24, 80);
        defer term.deinit();
        // Page capacity = 2 -> page 0: [0,1], page 1: [2,3], page 2: [4]
        try term.pushChar('l'); // next page -> sel = 2 ("Two")
        try term.pushChar('j'); // down -> sel = 3 ("Three")
        try term.pushKey(Key.enter());

        let sel_prompt = Select.withTheme(alloc, Theme.defaultColorful());
        defer sel_prompt.deinit();
        * = try sel_prompt.withPrompt("Pick one").maxLength(2).default(0).items(&opts);
        const chosen = try sel_prompt.interactOn(&term);
        try std.testing.expectEqual(usize(3), chosen);
        try std.testing.expect(std.mem.indexOf(u8, term.output(), "[Page 1/3]") != null);

        // interactOnOpt quit with 'q'
        let term_q = Term.mock(alloc, 24, 80);
        defer term_q.deinit();
        try term_q.pushChar('q');
        const quit_res = try sel_prompt.interactOnOpt(&term_q);
        try std.testing.expect(quit_res == null);
    }

    // -------------------------------------------------------------------------
    // 8. MultiSelect prompt (toggle, toggle-all 'a', defaults)
    // -------------------------------------------------------------------------
    {
        const opts: [4][]const u8 = ["Alpha", "Beta", "Gamma", "Delta"];
        const defs: [4]bool = [true, false, false, false];
        let term = Term.mock(alloc, 24, 80);
        defer term.deinit();
        try term.pushKey(Key.arrowDown()); // sel = 1 ("Beta")
        try term.pushChar(' '); // check Beta
        try term.pushChar('j'); // sel = 2 ("Gamma")
        try term.pushChar('j'); // sel = 3 ("Delta")
        try term.pushChar(' '); // check Delta
        try term.pushKey(Key.enter());

        let ms = MultiSelect.new(alloc);
        defer ms.deinit();
        * = try ms.withPrompt("Features").itemsChecked(&opts, &defs);
        const picked = try ms.interactOn(&term);
        defer alloc.free(picked);
        try std.testing.expectEqual(usize(3), picked.len);
        try std.testing.expectEqual(usize(0), picked[0]);
        try std.testing.expectEqual(usize(1), picked[1]);
        try std.testing.expectEqual(usize(3), picked[2]);

        // Toggle all with 'a'
        let term_a = Term.mock(alloc, 24, 80);
        defer term_a.deinit();
        try term_a.pushChar('a');
        try term_a.pushKey(Key.enter());
        const all_picked = try ms.interactOn(&term_a);
        defer alloc.free(all_picked);
        try std.testing.expectEqual(usize(4), all_picked.len);
    }

    // -------------------------------------------------------------------------
    // 9. FuzzySelect prompt (filtering, ranking, vim mode)
    // -------------------------------------------------------------------------
    {
        const opts: [4][]const u8 = ["banana", "apple pie", "apricot", "pineapple"];
        let term = Term.mock(alloc, 24, 80);
        defer term.deinit();
        try term.pushText("app");
        try term.pushKey(Key.enter());

        let fs = FuzzySelect.withTheme(alloc, Theme.defaultColorful());
        defer fs.deinit();
        const fs_ref = try fs.withPrompt("Fruit").items(&opts);
        * = fs_ref.default(0);
        const chosen = try fs.interactOn(&term);
        // "apple pie" starts with "app" (highest bonus) -> index 1
        try std.testing.expectEqual(usize(1), chosen);

        // Vim mode cancel: Esc enters vim mode, 'q' quits
        let term_vim = Term.mock(alloc, 24, 80);
        defer term_vim.deinit();
        try term_vim.pushKey(Key.escape());
        try term_vim.pushChar('q');
        let fs_vim = FuzzySelect.new(alloc);
        defer fs_vim.deinit();
        * = try fs_vim.withPrompt("VimFruit").vimMode(true).items(&opts);
        const vim_res = try fs_vim.interactOnOpt(&term_vim);
        try std.testing.expect(vim_res == null);
    }

    // -------------------------------------------------------------------------
    // 10. Sort prompt (pick with Space, reorder with j/k, submit with Enter)
    // -------------------------------------------------------------------------
    {
        const opts: [3][]const u8 = ["First", "Second", "Third"];
        let term = Term.mock(alloc, 24, 80);
        defer term.deinit();
        // Start at 0 ("First"), pick it, move down twice -> [1, 2, 0]
        try term.pushChar(' ');
        try term.pushChar('j');
        try term.pushChar('j');
        try term.pushChar(' ');
        try term.pushKey(Key.enter());

        let sp = Sort.new(alloc);
        defer sp.deinit();
        * = try sp.withPrompt("Order").items(&opts);
        const ordered = try sp.interactOn(&term);
        defer alloc.free(ordered);
        try std.testing.expectEqual(usize(3), ordered.len);
        try std.testing.expectEqual(usize(1), ordered[0]);
        try std.testing.expectEqual(usize(2), ordered[1]);
        try std.testing.expectEqual(usize(0), ordered[2]);
    }
}
