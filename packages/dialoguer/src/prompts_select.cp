// Selection and ordering prompts: `Select`, `MultiSelect`, `FuzzySelect`, and `Sort`
// Ported from crates.io/dialoguer@0.12.1 (src/prompts/{select,multi_select,fuzzy_select,sort}.rs)

const std = @import("std");
import { strEq } from "cap:ascii";
import { decodeCodepoint, encodeCodepoint } from "cap:utf8";
import { Key, KeyKind } from "./error.cp";
import { SkimMatcher } from "./fuzzy.cp";
import { NO_SELECTION, Paging } from "./support.cp";
import { Term, measureTextWidth } from "./term.cp";
import { TermThemeRenderer, Theme } from "./theme.cp";

fn collectSplitLineLengths(alloc: std.mem.Allocator, items: []const []const u8): !std.ArrayList(usize) {
    let size_vec = std.ArrayList(usize).empty;
    errdefer size_vec.deinit(alloc);
    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        const s = items[i];
        let start: usize = 0;
        let j: usize = 0;
        while (j < s.len) : (j += 1) {
            if (s[j] == '\n') {
                try size_vec.append(alloc, j - start);
                start = j + 1;
            }
        }
        try size_vec.append(alloc, s.len - start);
    }
    return size_vec;
}

// ============================================================================
// Select Prompt (src/prompts/select.rs)
// ============================================================================

/// Renders a single-choice selection menu with paging and Vim/arrow navigation
/// (mirrors `dialoguer::Select`).
pub struct Select {
    alloc: std.mem.Allocator,
    default_idx: usize = NO_SELECTION,
    items_list: std.ArrayList([]const u8),
    prompt_text: ([]const u8)? = null,
    report_flag: bool = false,
    clear_flag: bool = true,
    theme: Theme = Theme.simple(),
    max_length_val: usize? = null,

    pub static fn new(alloc: std.mem.Allocator): Select {
        return Select.withTheme(alloc, Theme.simple());
    }

    pub static fn withTheme(alloc: std.mem.Allocator, theme: Theme): Select {
        return Select{
            alloc: alloc,
            default_idx: NO_SELECTION,
            items_list: std.ArrayList([]const u8).empty,
            prompt_text: null,
            report_flag: false,
            clear_flag: true,
            theme: theme,
            max_length_val: null,
        };
    }

    pub fn deinit(*_) {
        _.items_list.deinit(_.alloc);
    }

    pub fn clear(*_, val: bool): *Select {
        _.clear_flag = val;
        return _;
    }

    pub fn default(*_, val: usize): *Select {
        _.default_idx = val;
        return _;
    }

    pub fn maxLength(*_, val: usize): *Select {
        // Paging subtracts 2 for prompt/header lines
        _.max_length_val = val + 2;
        return _;
    }

    pub fn item(*_, label: []const u8): !*Select {
        try _.items_list.append(_.alloc, label);
        return _;
    }

    pub fn items(*_, labels: []const []const u8): !*Select {
        try _.items_list.appendSlice(_.alloc, labels);
        return _;
    }

    pub fn withPrompt(*_, prompt: []const u8): *Select {
        _.prompt_text = prompt;
        _.report_flag = true;
        return _;
    }

    pub fn report(*_, val: bool): *Select {
        _.report_flag = val;
        return _;
    }

    pub fn itemCount(): usize {
        return _.items_list.items.len;
    }

    pub fn interact(): !usize {
        let term = Term.stderr(_.alloc);
        defer term.deinit();
        return _.interactOn(&term);
    }

    pub fn interactOpt(): !usize? {
        let term = Term.stderr(_.alloc);
        defer term.deinit();
        return _.interactOnOpt(&term);
    }

    pub fn interactOn(term: *Term): !usize {
        if (idx := try _.interactOnImpl(term, false)) {
            return idx;
        }
        return error.QuitNotAllowed;
    }

    pub fn interactOnOpt(term: *Term): !usize? {
        return _.interactOnImpl(term, true);
    }

    fn interactOnImpl(term: *Term, allow_quit: bool): !usize? {
        if (!term.isTerm()) {
            return error.NotATerminal;
        }
        if (_.items_list.items.len == 0) {
            return error.EmptyItems;
        }

        const n = _.items_list.items.len;
        let paging = Paging.new(term, n, _.max_length_val);
        let render = TermThemeRenderer.new(term, _.theme);
        let sel = _.default_idx;

        let size_vec = try collectSplitLineLengths(_.alloc, _.items_list.items);
        defer size_vec.deinit(_.alloc);

        try term.hideCursor();
        paging.updatePage(sel);

        while (true) {
            if (prompt := _.prompt_text) {
                if (paging.shouldRenderPrompt()) {
                    try render.selectPrompt(prompt, paging.pagingInfo());
                    try term.flush();
                }
            }

            const start = paging.pageStart();
            const end = paging.pageEnd();
            let idx: usize = start;
            while (idx < end) : (idx += 1) {
                try render.selectPromptItem(_.items_list.items[idx], sel == idx);
            }
            try term.flush();

            const key = try term.readKey();
            if (key.kind == .arrow_down || key.kind == .tab || key.isChar('j')) {
                if (sel == NO_SELECTION) {
                    sel = 0;
                } else {
                    sel = (sel + 1) % n;
                }
            } else if (key.kind == .escape || key.isChar('q')) {
                if (allow_quit) {
                    if (_.clear_flag) {
                        try render.clear();
                    } else {
                        try term.clearLastLines(paging.capacity);
                    }
                    try term.showCursor();
                    try term.flush();
                    return null;
                }
            } else if (key.kind == .arrow_up || key.kind == .back_tab || key.isChar('k')) {
                if (sel == NO_SELECTION) {
                    sel = n - 1;
                } else {
                    sel = (sel + n - 1) % n;
                }
            } else if (key.kind == .arrow_left || key.isChar('h')) {
                if (paging.active) {
                    sel = paging.previousPage();
                }
            } else if (key.kind == .arrow_right || key.isChar('l')) {
                if (paging.active) {
                    sel = paging.nextPage();
                }
            } else if ((key.kind == .enter || key.isChar(' ')) && sel != NO_SELECTION) {
                if (_.clear_flag) {
                    try render.clear();
                }
                if (prompt := _.prompt_text) {
                    if (_.report_flag) {
                        try render.selectPromptSelection(prompt, _.items_list.items[sel]);
                    }
                }
                try term.showCursor();
                try term.flush();
                return sel;
            }

            try paging.update(sel);
            if (paging.active) {
                try render.clear();
            } else {
                try render.clearPreservePrompt(size_vec.items);
            }
        }
    }
}

// ============================================================================
// MultiSelect Prompt (src/prompts/multi_select.rs)
// ============================================================================

/// Renders a multi-choice checkbox selection menu with toggle (`Space`), toggle-all (`a`),
/// paging, and Vim/arrow navigation (mirrors `dialoguer::MultiSelect`).
pub struct MultiSelect {
    alloc: std.mem.Allocator,
    defaults_list: std.ArrayList(bool),
    items_list: std.ArrayList([]const u8),
    prompt_text: ([]const u8)? = null,
    report_flag: bool = true,
    clear_flag: bool = true,
    max_length_val: usize? = null,
    theme: Theme = Theme.simple(),

    pub static fn new(alloc: std.mem.Allocator): MultiSelect {
        return MultiSelect.withTheme(alloc, Theme.simple());
    }

    pub static fn withTheme(alloc: std.mem.Allocator, theme: Theme): MultiSelect {
        return MultiSelect{
            alloc: alloc,
            defaults_list: std.ArrayList(bool).empty,
            items_list: std.ArrayList([]const u8).empty,
            prompt_text: null,
            report_flag: true,
            clear_flag: true,
            max_length_val: null,
            theme: theme,
        };
    }

    pub fn deinit(*_) {
        _.defaults_list.deinit(_.alloc);
        _.items_list.deinit(_.alloc);
    }

    pub fn clear(*_, val: bool): *MultiSelect {
        _.clear_flag = val;
        return _;
    }

    pub fn defaults(*_, vals: []const bool): !*MultiSelect {
        _.defaults_list.clearRetainingCapacity();
        for (i of 0.._.items_list.items.len) {
            const flag = if (i < vals.len) vals[i] else false;
            try _.defaults_list.append(_.alloc, flag);
        }
        return _;
    }

    pub fn maxLength(*_, val: usize): *MultiSelect {
        _.max_length_val = val + 2;
        return _;
    }

    pub fn item(*_, label: []const u8): !*MultiSelect {
        return _.itemChecked(label, false);
    }

    pub fn itemChecked(*_, label: []const u8, checked: bool): !*MultiSelect {
        try _.items_list.append(_.alloc, label);
        try _.defaults_list.append(_.alloc, checked);
        return _;
    }

    pub fn items(*_, labels: []const []const u8): !*MultiSelect {
        for (i of 0..labels.len) {
            try _.items_list.append(_.alloc, labels[i]);
            try _.defaults_list.append(_.alloc, false);
        }
        return _;
    }

    pub fn itemsChecked(*_, labels: []const []const u8, checked: []const bool): !*MultiSelect {
        for (i of 0..labels.len) {
            try _.items_list.append(_.alloc, labels[i]);
            const flag = if (i < checked.len) checked[i] else false;
            try _.defaults_list.append(_.alloc, flag);
        }
        return _;
    }

    pub fn withPrompt(*_, prompt: []const u8): *MultiSelect {
        _.prompt_text = prompt;
        return _;
    }

    pub fn report(*_, val: bool): *MultiSelect {
        _.report_flag = val;
        return _;
    }

    pub fn interact(): ![]usize {
        let term = Term.stderr(_.alloc);
        defer term.deinit();
        return _.interactOn(&term);
    }

    pub fn interactOpt(): !([]usize)? {
        let term = Term.stderr(_.alloc);
        defer term.deinit();
        return _.interactOnOpt(&term);
    }

    pub fn interactOn(term: *Term): ![]usize {
        if (res := try _.interactOnImpl(term, false)) {
            return res;
        }
        return error.QuitNotAllowed;
    }

    pub fn interactOnOpt(term: *Term): !([]usize)? {
        return _.interactOnImpl(term, true);
    }

    fn interactOnImpl(term: *Term, allow_quit: bool): !([]usize)? {
        if (!term.isTerm()) {
            return error.NotATerminal;
        }
        if (_.items_list.items.len == 0) {
            return error.EmptyItems;
        }

        const n = _.items_list.items.len;
        let paging = Paging.new(term, n, _.max_length_val);
        let render = TermThemeRenderer.new(term, _.theme);
        let sel: usize = 0;

        let size_vec = try collectSplitLineLengths(_.alloc, _.items_list.items);
        defer size_vec.deinit(_.alloc);

        let checked = try _.alloc.alloc(bool, n);
        defer _.alloc.free(checked);
        for (i of 0..n) {
            checked[i] = if (i < _.defaults_list.items.len) _.defaults_list.items[i] else false;
        }

        try term.hideCursor();

        while (true) {
            if (prompt := _.prompt_text) {
                if (paging.shouldRenderPrompt()) {
                    try render.multiSelectPrompt(prompt, paging.pagingInfo());
                    try term.flush();
                }
            }

            const start = paging.pageStart();
            const end = paging.pageEnd();
            let idx: usize = start;
            while (idx < end) : (idx += 1) {
                try render.multiSelectPromptItem(_.items_list.items[idx], checked[idx], sel == idx);
            }
            try term.flush();

            const key = try term.readKey();
            if (key.kind == .arrow_down || key.kind == .tab || key.isChar('j')) {
                sel = (sel + 1) % n;
            } else if (key.kind == .arrow_up || key.kind == .back_tab || key.isChar('k')) {
                sel = (sel + n - 1) % n;
            } else if (key.kind == .arrow_left || key.isChar('h')) {
                if (paging.active) {
                    sel = paging.previousPage();
                }
            } else if (key.kind == .arrow_right || key.isChar('l')) {
                if (paging.active) {
                    sel = paging.nextPage();
                }
            } else if (key.isChar(' ')) {
                checked[sel] = !checked[sel];
            } else if (key.isChar('a')) {
                let all_checked = true;
                for (i of 0..n) {
                    if (!checked[i]) {
                        all_checked = false;
                        break;
                    }
                }
                const target_state = !all_checked;
                for (i of 0..n) {
                    checked[i] = target_state;
                }
            } else if (key.kind == .escape || key.isChar('q')) {
                if (allow_quit) {
                    if (_.clear_flag) {
                        try render.clear();
                    } else {
                        try term.clearLastLines(paging.capacity);
                    }
                    try term.showCursor();
                    try term.flush();
                    return null;
                }
            } else if (key.kind == .enter) {
                if (_.clear_flag) {
                    try render.clear();
                }
                if (prompt := _.prompt_text) {
                    if (_.report_flag) {
                        let sel_labels = std.ArrayList([]const u8).empty;
                        defer sel_labels.deinit(_.alloc);
                        for (i of 0..n) {
                            if (checked[i]) {
                                try sel_labels.append(_.alloc, _.items_list.items[i]);
                            }
                        }
                        try render.multiSelectPromptSelection(prompt, sel_labels.items);
                    }
                }
                try term.showCursor();
                try term.flush();

                let result = std.ArrayList(usize).empty;
                errdefer result.deinit(_.alloc);
                let ri: usize = 0;
                while (ri < n) : (ri += 1) {
                    if (checked[ri]) {
                        try result.append(_.alloc, ri);
                    }
                }
                return try result.toOwnedSlice(_.alloc);
            }

            try paging.update(sel);
            if (paging.active) {
                try render.clear();
            } else {
                try render.clearPreservePrompt(size_vec.items);
            }
        }
    }
}

// ============================================================================
// FuzzySelect Prompt (src/prompts/fuzzy_select.rs)
// ============================================================================

struct ScoredItem {
    orig_index: usize,
    text: []const u8,
    score: i64,
}

fn sortScoredItemsDescending(items: []ScoredItem) {
    // Insertion/shell sort descending by score (preserves relative order on ties)
    if (items.len < 2) return;
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key_item = items[i];
        let j = i;
        while (j > 0 && items[j - 1].score < key_item.score) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key_item;
    }
}

fn computeCharByteIndices(alloc: std.mem.Allocator, text: []const u8): !std.ArrayList(usize) {
    let indices = std.ArrayList(usize).empty;
    errdefer indices.deinit(alloc);
    let i: usize = 0;
    while (i < text.len) {
        try indices.append(alloc, i);
        const d = decodeCodepoint(text, i);
        i += if (d.len > 0) d.len else 1;
    }
    try indices.append(alloc, text.len);
    return indices;
}

/// Renders an interactive fuzzy-filtering selection prompt with real-time match scoring,
/// match highlighting, scrolling window, and optional Vim mode (mirrors `dialoguer::FuzzySelect`).
pub struct FuzzySelect {
    alloc: std.mem.Allocator,
    default_idx: usize? = null,
    items_list: std.ArrayList([]const u8),
    prompt_text: []const u8 = "",
    report_flag: bool = true,
    clear_flag: bool = true,
    highlight_matches_flag: bool = true,
    enable_vim_mode: bool = false,
    max_length_val: usize? = null,
    theme: Theme = Theme.simple(),
    initial_text: []const u8 = "",

    pub static fn new(alloc: std.mem.Allocator): FuzzySelect {
        return FuzzySelect.withTheme(alloc, Theme.simple());
    }

    pub static fn withTheme(alloc: std.mem.Allocator, theme: Theme): FuzzySelect {
        return FuzzySelect{
            alloc: alloc,
            default_idx: null,
            items_list: std.ArrayList([]const u8).empty,
            prompt_text: "",
            report_flag: true,
            clear_flag: true,
            highlight_matches_flag: true,
            enable_vim_mode: false,
            max_length_val: null,
            theme: theme,
            initial_text: "",
        };
    }

    pub fn deinit(*_) {
        _.items_list.deinit(_.alloc);
    }

    pub fn clear(*_, val: bool): *FuzzySelect {
        _.clear_flag = val;
        return _;
    }

    pub fn default(*_, val: usize): *FuzzySelect {
        _.default_idx = val;
        return _;
    }

    pub fn item(*_, label: []const u8): !*FuzzySelect {
        try _.items_list.append(_.alloc, label);
        return _;
    }

    pub fn items(*_, labels: []const []const u8): !*FuzzySelect {
        try _.items_list.appendSlice(_.alloc, labels);
        return _;
    }

    pub fn withInitialText(*_, text: []const u8): *FuzzySelect {
        _.initial_text = text;
        return _;
    }

    pub fn withPrompt(*_, prompt: []const u8): *FuzzySelect {
        _.prompt_text = prompt;
        return _;
    }

    pub fn report(*_, val: bool): *FuzzySelect {
        _.report_flag = val;
        return _;
    }

    pub fn highlightMatches(*_, val: bool): *FuzzySelect {
        _.highlight_matches_flag = val;
        return _;
    }

    pub fn vimMode(*_, val: bool): *FuzzySelect {
        _.enable_vim_mode = val;
        return _;
    }

    pub fn maxLength(*_, rows: usize): *FuzzySelect {
        _.max_length_val = rows;
        return _;
    }

    pub fn interact(): !usize {
        let term = Term.stderr(_.alloc);
        defer term.deinit();
        return _.interactOn(&term);
    }

    pub fn interactOpt(): !usize? {
        let term = Term.stderr(_.alloc);
        defer term.deinit();
        return _.interactOnOpt(&term);
    }

    pub fn interactOn(term: *Term): !usize {
        if (idx := try _.interactOnImpl(term, false)) {
            return idx;
        }
        return error.QuitNotAllowed;
    }

    pub fn interactOnOpt(term: *Term): !usize? {
        return _.interactOnImpl(term, true);
    }

    fn interactOnImpl(term: *Term, allow_quit: bool): !usize? {
        let search_buf = std.ArrayList(u8).empty;
        defer search_buf.deinit(_.alloc);
        try search_buf.appendSlice(_.alloc, _.initial_text);

        let init_indices = try computeCharByteIndices(_.alloc, search_buf.items);
        let cursor: usize = init_indices.items.len - 1;
        init_indices.deinit(_.alloc);

        let render = TermThemeRenderer.new(term, _.theme);
        let sel: usize? = _.default_idx;
        const matcher = SkimMatcher.default();

        const raw_rows = usize(term.size().rows);
        const term_avail: usize = (if (raw_rows < 3) 3 else raw_rows) - 2;
        let visible_term_rows: usize = term_avail;
        if (ml := _.max_length_val) {
            if (ml < term_avail) {
                visible_term_rows = ml;
            }
        }
        let starting_row: usize = 0;

        try term.hideCursor();
        let vim_mode = false;

        while (true) {
            let byte_indices = try computeCharByteIndices(_.alloc, search_buf.items);
            defer byte_indices.deinit(_.alloc);
            const char_count = byte_indices.items.len - 1;
            if (cursor > char_count) cursor = char_count;

            try render.clear();
            try render.fuzzySelectPrompt(_.prompt_text, search_buf.items, byte_indices.items[cursor]);

            let filtered = std.ArrayList(ScoredItem).empty;
            defer filtered.deinit(_.alloc);
            let fi: usize = 0;
            while (fi < _.items_list.items.len) : (fi += 1) {
                const text = _.items_list.items[fi];
                if (score := try matcher.fuzzyMatch(_.alloc, text, search_buf.items)) {
                    try filtered.append(_.alloc, ScoredItem{
                        orig_index: fi,
                        text: text,
                        score: score,
                    });
                }
            }
            sortScoredItemsDescending(filtered.items);

            let size_vec = std.ArrayList(usize).empty;
            defer size_vec.deinit(_.alloc);

            const vis_end = if (starting_row + visible_term_rows < filtered.items.len)
                starting_row + visible_term_rows
            else
                filtered.items.len;

            if (starting_row < vis_end) {
                let idx: usize = starting_row;
                while (idx < vis_end) : (idx += 1) {
                    const item_text = filtered.items[idx].text;
                    try size_vec.append(_.alloc, measureTextWidth(item_text));
                    let is_active = false;
                    if (s := sel) {
                        is_active = (s == idx);
                    }
                    try render.fuzzySelectPromptItem(
                        item_text,
                        is_active,
                        _.highlight_matches_flag,
                        matcher,
                        search_buf.items,
                    );
                }
            }
            try term.flush();

            const key = try term.readKey();

            if (key.kind == .escape && !vim_mode && _.enable_vim_mode) {
                vim_mode = true;
            } else if (allow_quit && ((key.kind == .escape && !vim_mode) || (key.isChar('q') && vim_mode))) {
                if (_.clear_flag) {
                    try render.clear();
                    try term.flush();
                }
                try term.showCursor();
                return null;
            } else if (vim_mode && (key.isChar('i') || key.isChar('a'))) {
                vim_mode = false;
            } else if (filtered.items.len > 0 && (key.kind == .arrow_up || key.kind == .back_tab || (vim_mode && key.isChar('k')))) {
                if (s := sel) {
                    if (s == 0) {
                        const max_len = if (filtered.items.len > visible_term_rows) filtered.items.len else visible_term_rows;
                        starting_row = max_len - visible_term_rows;
                    } else if (s == starting_row && starting_row > 0) {
                        starting_row -= 1;
                    }
                    sel = (s + filtered.items.len - 1) % filtered.items.len;
                } else {
                    sel = filtered.items.len - 1;
                }
                try term.flush();
            } else if (filtered.items.len > 0 && (key.kind == .arrow_down || key.kind == .tab || (vim_mode && key.isChar('j')))) {
                if (s := sel) {
                    sel = (s + 1) % filtered.items.len;
                } else {
                    sel = 0;
                }
                if (s := sel) {
                    if (s == visible_term_rows + starting_row) {
                        starting_row += 1;
                    } else if (s == 0) {
                        starting_row = 0;
                    }
                }
                try term.flush();
            } else if (cursor > 0 && (key.kind == .arrow_left || (vim_mode && key.isChar('h')))) {
                cursor -= 1;
                try term.flush();
            } else if (cursor < char_count && (key.kind == .arrow_right || (vim_mode && key.isChar('l')))) {
                cursor += 1;
                try term.flush();
            } else if (key.kind == .enter && filtered.items.len > 0) {
                if (s := sel) {
                    if (s < filtered.items.len) {
                        if (_.clear_flag) {
                            try render.clear();
                        }
                        if (_.report_flag) {
                            try render.inputPromptSelection(_.prompt_text, filtered.items[s].text);
                        }
                        try term.showCursor();
                        try term.flush();
                        return filtered.items[s].orig_index;
                    }
                }
            } else if (key.kind == .backspace && cursor > 0) {
                cursor -= 1;
                const b_start = byte_indices.items[cursor];
                const b_end = byte_indices.items[cursor + 1];
                for (_del of 0..(b_end - b_start)) {
                    * = search_buf.orderedRemove(b_start);
                }
                try term.flush();
            } else if (key.kind == .del && cursor < char_count) {
                const b_start = byte_indices.items[cursor];
                const b_end = byte_indices.items[cursor + 1];
                for (_del of 0..(b_end - b_start)) {
                    * = search_buf.orderedRemove(b_start);
                }
                try term.flush();
            } else if (key.kind == .char_key && key.isPrintableChar() && !vim_mode) {
                let enc: [4]u8 = undefined;
                const enc_len = encodeCodepoint(key.codepoint, &enc);
                if (enc_len > 0) {
                    const insert_pos = byte_indices.items[cursor];
                    try search_buf.insertSlice(_.alloc, insert_pos, enc[0..enc_len]);
                    cursor += 1;
                    sel = 0;
                    starting_row = 0;
                    try term.flush();
                }
            }

            try render.clearPreservePrompt(size_vec.items);
        }
    }
}

// ============================================================================
// Sort Prompt (src/prompts/sort.rs)
// ============================================================================

fn swapUsize(slice: []usize, a: usize, b: usize) {
    const tmp = slice[a];
    slice[a] = slice[b];
    slice[b] = tmp;
}

/// Renders an interactive reordering prompt returning indices in the user's chosen order
/// (mirrors `dialoguer::Sort`).
pub struct Sort {
    alloc: std.mem.Allocator,
    items_list: std.ArrayList([]const u8),
    prompt_text: ([]const u8)? = null,
    report_flag: bool = true,
    clear_flag: bool = true,
    max_length_val: usize? = null,
    theme: Theme = Theme.simple(),

    pub static fn new(alloc: std.mem.Allocator): Sort {
        return Sort.withTheme(alloc, Theme.simple());
    }

    pub static fn withTheme(alloc: std.mem.Allocator, theme: Theme): Sort {
        return Sort{
            alloc: alloc,
            items_list: std.ArrayList([]const u8).empty,
            prompt_text: null,
            report_flag: true,
            clear_flag: true,
            max_length_val: null,
            theme: theme,
        };
    }

    pub fn deinit(*_) {
        _.items_list.deinit(_.alloc);
    }

    pub fn clear(*_, val: bool): *Sort {
        _.clear_flag = val;
        return _;
    }

    pub fn maxLength(*_, val: usize): *Sort {
        _.max_length_val = val + 2;
        return _;
    }

    pub fn item(*_, label: []const u8): !*Sort {
        try _.items_list.append(_.alloc, label);
        return _;
    }

    pub fn items(*_, labels: []const []const u8): !*Sort {
        try _.items_list.appendSlice(_.alloc, labels);
        return _;
    }

    pub fn withPrompt(*_, prompt: []const u8): *Sort {
        _.prompt_text = prompt;
        return _;
    }

    pub fn report(*_, val: bool): *Sort {
        _.report_flag = val;
        return _;
    }

    pub fn interact(): ![]usize {
        let term = Term.stderr(_.alloc);
        defer term.deinit();
        return _.interactOn(&term);
    }

    pub fn interactOpt(): !([]usize)? {
        let term = Term.stderr(_.alloc);
        defer term.deinit();
        return _.interactOnOpt(&term);
    }

    pub fn interactOn(term: *Term): ![]usize {
        if (res := try _.interactOnImpl(term, false)) {
            return res;
        }
        return error.QuitNotAllowed;
    }

    pub fn interactOnOpt(term: *Term): !([]usize)? {
        return _.interactOnImpl(term, true);
    }

    fn interactOnImpl(term: *Term, allow_quit: bool): !([]usize)? {
        if (!term.isTerm()) {
            return error.NotATerminal;
        }
        if (_.items_list.items.len == 0) {
            return error.EmptyItems;
        }

        const n = _.items_list.items.len;
        let paging = Paging.new(term, n, _.max_length_val);
        let render = TermThemeRenderer.new(term, _.theme);
        let sel: usize = 0;

        let size_vec = try std.ArrayList(usize).initCapacity(_.alloc, n);
        defer size_vec.deinit(_.alloc);
        for (i of 0..n) {
            try size_vec.append(_.alloc, _.items_list.items[i].len);
        }

        let order = try _.alloc.alloc(usize, n);
        errdefer _.alloc.free(order);
        let oi: usize = 0;
        while (oi < n) : (oi += 1) {
            order[oi] = oi;
        }
        let checked = false;

        try term.hideCursor();

        while (true) {
            if (prompt := _.prompt_text) {
                if (paging.shouldRenderPrompt()) {
                    try render.sortPrompt(prompt, paging.pagingInfo());
                    try term.flush();
                }
            }

            const start = paging.pageStart();
            const end = paging.pageEnd();
            let idx: usize = start;
            while (idx < end) : (idx += 1) {
                try render.sortPromptItem(_.items_list.items[order[idx]], checked, sel == idx);
            }
            try term.flush();

            const key = try term.readKey();
            if (key.kind == .arrow_down || key.kind == .tab || key.isChar('j')) {
                const old_sel = sel;
                sel = (sel + 1) % n;
                if (checked && old_sel != sel) {
                    swapUsize(order, old_sel, sel);
                }
            } else if (key.kind == .arrow_up || key.kind == .back_tab || key.isChar('k')) {
                const old_sel = sel;
                sel = (sel + n - 1) % n;
                if (checked && old_sel != sel) {
                    swapUsize(order, old_sel, sel);
                }
            } else if (key.kind == .arrow_left || key.isChar('h')) {
                if (paging.active) {
                    const old_sel = sel;
                    const old_page = paging.current_page;
                    sel = paging.previousPage();

                    if (checked) {
                        let indexes = std.ArrayList(usize).empty;
                        defer indexes.deinit(_.alloc);
                        if (old_page == 0) {
                            let a = old_sel + 1;
                            while (a > 0) {
                                a -= 1;
                                try indexes.append(_.alloc, a);
                            }
                            let b = n;
                            while (b > sel) {
                                b -= 1;
                                try indexes.append(_.alloc, b);
                            }
                        } else {
                            let a = old_sel + 1;
                            while (a > sel) {
                                a -= 1;
                                try indexes.append(_.alloc, a);
                            }
                        }
                        if (indexes.items.len > 1) {
                            for (k of 0..(indexes.items.len - 1)) {
                                swapUsize(order, indexes.items[k], indexes.items[k + 1]);
                            }
                        }
                    }
                }
            } else if (key.kind == .arrow_right || key.isChar('l')) {
                if (paging.active) {
                    const old_sel = sel;
                    const old_page = paging.current_page;
                    sel = paging.nextPage();

                    if (checked) {
                        let indexes = std.ArrayList(usize).empty;
                        defer indexes.deinit(_.alloc);
                        if (old_page == paging.pages - 1) {
                            let a: usize = old_sel;
                            while (a < n) : (a += 1) {
                                try indexes.append(_.alloc, a);
                            }
                            try indexes.append(_.alloc, 0);
                        } else {
                            let a: usize = old_sel;
                            while (a <= sel) : (a += 1) {
                                try indexes.append(_.alloc, a);
                            }
                        }
                        if (indexes.items.len > 1) {
                            for (k of 0..(indexes.items.len - 1)) {
                                swapUsize(order, indexes.items[k], indexes.items[k + 1]);
                            }
                        }
                    }
                }
            } else if (key.isChar(' ')) {
                checked = !checked;
            } else if (key.kind == .escape || key.isChar('q')) {
                if (allow_quit) {
                    if (_.clear_flag) {
                        try render.clear();
                    } else {
                        try term.clearLastLines(paging.capacity);
                    }
                    try term.showCursor();
                    try term.flush();
                    _.alloc.free(order);
                    return null;
                }
            } else if (key.kind == .enter) {
                if (_.clear_flag) {
                    try render.clear();
                }
                if (prompt := _.prompt_text) {
                    if (_.report_flag) {
                        let list = try std.ArrayList([]const u8).initCapacity(_.alloc, n);
                        defer list.deinit(_.alloc);
                        for (i of 0..n) {
                            try list.append(_.alloc, _.items_list.items[order[i]]);
                        }
                        try render.sortPromptSelection(prompt, list.items);
                    }
                }
                try term.showCursor();
                try term.flush();
                return order;
            }

            try paging.update(sel);
            if (paging.active) {
                try render.clear();
            } else {
                try render.clearPreservePrompt(size_vec.items);
            }
        }
    }
}
