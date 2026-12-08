// cap/test/testPkgWeztermBidi.cp — Tests for wezterm-bidi package (UAX #9)
import {
    BidiClass,
    bidiClassForChar,
    BracketType,
    lookupBracket,
    Direction,
    Level,
    NO_LEVEL,
    MAX_DEPTH,
    ParagraphDirectionHint,
    BidiContext,
} from "wezterm-bidi";

const std = @import("std");

fn assertTrue(cond: bool) {
    if (!cond) @panic("assertion failed");
}

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Unicode DerivedBidiClass lookup
    {
        assertTrue(bidiClassForChar('A').eql(BidiClass.LeftToRight));
        assertTrue(bidiClassForChar('0').eql(BidiClass.EuropeanNumber));
        assertTrue(bidiClassForChar(' ').eql(BidiClass.WhiteSpace));
        assertTrue(bidiClassForChar(0x05D0).eql(BidiClass.RightToLeft)); // Hebrew Alef
        assertTrue(bidiClassForChar(0x0627).eql(BidiClass.ArabicLetter)); // Arabic Alef
        assertTrue(bidiClassForChar(0x0660).eql(BidiClass.ArabicNumber)); // Arabic-Indic Digit Zero
        assertTrue(bidiClassForChar(0x2066).eql(BidiClass.LeftToRightIsolate));
        assertTrue(bidiClassForChar(0x2067).eql(BidiClass.RightToLeftIsolate));
        assertTrue(bidiClassForChar(0x2069).eql(BidiClass.PopDirectionalIsolate));
    }

    // 2. BidiBrackets lookup
    {
        const open_paren = lookupBracket('(').?;
        assertTrue(open_paren.paired == ')' && open_paren.kind.eql(BracketType.Open));
        const close_bracket = lookupBracket(']').?;
        assertTrue(close_bracket.paired == '[' && close_bracket.kind.eql(BracketType.Close));
        assertTrue(lookupBracket('A') == null);
    }

    // 3. Level & Direction helpers
    {
        assertTrue(MAX_DEPTH == 125);
        assertTrue(NO_LEVEL == -1);
        const l0 = Level.init(0);
        assertTrue(l0.isLtr() && l0.leastGreaterOdd().?.val == 1 && l0.leastGreaterEven().?.val == 2);
        const l1 = Level.init(1);
        assertTrue(l1.isRtl() && l1.leastGreaterOdd().?.val == 3 && l1.leastGreaterEven().?.val == 2);
        assertTrue(Direction.LeftToRight.opposite().isRtl());
    }

    // 4. Pure LTR paragraph
    {
        let bidi = BidiContext.init(alloc);
        defer bidi.deinit();
        try bidi.resolveParagraphStr("Hello World 123", ParagraphDirectionHint.AutoLeftToRight);
        assertTrue(bidi.paragraphDirection().isLtr());
        const vis = try bidi.reorderToVisualString(alloc);
        defer alloc.free(vis);
        assertTrue(std.mem.eql(u8, vis, "Hello World 123"));
    }

    // 5. Pure Hebrew RTL paragraph (Alef Bet Gimel: U+05D0 U+05D1 U+05D2 -> visual Gimel Bet Alef)
    {
        let bidi = BidiContext.init(alloc);
        defer bidi.deinit();
        const cps: [3]u32 = [0x05D0, 0x05D1, 0x05D2];
        try bidi.resolveParagraph(&cps, ParagraphDirectionHint.AutoLeftToRight);
        assertTrue(bidi.paragraphDirection().isRtl());
        let runs = try bidi.reorderedRuns(alloc, 0, 3);
        defer runs.deinit(alloc);
        assertTrue(runs.items.len == 1);
        assertTrue(runs.items[0].isRtl());
        assertTrue(runs.items[0].start == 0 && runs.items[0].end == 3);
    }

    // 6. Mixed LTR + Hebrew RTL with numbers (UAX #9 I1/I2/L2)
    {
        let bidi = BidiContext.init(alloc);
        defer bidi.deinit();
        // "abc " + Hebrew(Alef, Bet) + " 123"
        const cps: [10]u32 = ['a', 'b', 'c', ' ', 0x05D0, 0x05D1, ' ', '1', '2', '3'];
        try bidi.resolveParagraph(&cps, ParagraphDirectionHint.LeftToRight);
        assertTrue(bidi.paragraphDirection().isLtr());
        {
            const lvls = bidi.resolvedLevels();
            // 'a','b','c',' ' -> level 0; Hebrew Alef,Bet -> level 1; '1','2','3' -> level 0 or 2
            assertTrue(lvls[0].val == 0);
            assertTrue(lvls[4].val == 1);
            assertTrue(lvls[5].val == 1);
        }
        let runs = try bidi.reorderedRuns(alloc, 0, cps.len);
        defer runs.deinit(alloc);
        assertTrue(runs.items.len >= 3);
    }

    // 7. Explicit Right-to-Left Override (RLO U+202E ... PDF U+202C)
    {
        let bidi = BidiContext.init(alloc);
        defer bidi.deinit();
        const cps: [5]u32 = [0x202E, 'a', 'b', 'c', 0x202C];
        try bidi.resolveParagraph(&cps, ParagraphDirectionHint.LeftToRight);
        const vis = try bidi.reorderToVisualString(alloc);
        defer alloc.free(vis);
        // RLO reverses "abc" to "cba" (and RLO/PDF are removed by X9)
        assertTrue(std.mem.eql(u8, vis, "cba"));
    }

    // 8. Isolate sequence (RLI U+2067 ... PDI U+2069) + paired brackets N0
    {
        let bidi = BidiContext.init(alloc);
        defer bidi.deinit();
        const cps: [7]u32 = ['A', ' ', 0x2067, '(', 0x05D0, ')', 0x2069];
        try bidi.resolveParagraph(&cps, ParagraphDirectionHint.AutoLeftToRight);
        assertTrue(bidi.paragraphDirection().isLtr());
        // Inside RLI, '(' + Alef + ')' resolve at odd level 1
        assertTrue(bidi.resolvedLevels()[3].val == 1);
        assertTrue(bidi.resolvedLevels()[4].val == 1);
        assertTrue(bidi.resolvedLevels()[5].val == 1);
    }

    std.debug.print("PASS testPkgWeztermBidi\n", .{});
}
