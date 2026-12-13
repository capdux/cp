// Type definitions for CP

export enum DialoguerErrorKind {
    io_error,
    not_a_terminal,
    empty_items,
    quit_not_allowed,
    unexpected_eof,
    invalid_input,
    editor_failed,
    validation_failed,
    format_error,
    out_of_memory
}

export class DialoguerError {
    kind: DialoguerErrorKind,
    detail: &[]u8,
    fn io(detail: &[]u8): DialoguerError;
    fn notATerminal(): DialoguerError;
    fn emptyItems(prompt_name: &[]u8): DialoguerError;
    fn quitNotAllowed(): DialoguerError;
    fn unexpectedEof(): DialoguerError;
    fn invalidInput(detail: &[]u8): DialoguerError;
    fn editorFailed(detail: &[]u8): DialoguerError;
    fn validationFailed(detail: &[]u8): DialoguerError;
    fn formatErr(detail: &[]u8): DialoguerError;
    fn display(alloc: std.mem.Allocator): ![]u8;
}

export fn DialoguerResult(comptime T: type): type;
export enum KeyKind {
    unknown,
    unknown_esc_seq,
    arrow_left,
    arrow_right,
    arrow_up,
    arrow_down,
    enter,
    escape,
    backspace,
    home,
    end,
    tab,
    back_tab,
    alt,
    del,
    shift,
    insert,
    page_up,
    page_down,
    char_key,
    eof
}

export class Key {
    kind: KeyKind,
    codepoint: u32,
    esc_buf: [8]u8,
    esc_len: u8,
    fn char(cp: u32): Key;
    fn ascii(b: u8): Key;
    fn enter(): Key;
    fn escape(): Key;
    fn backspace(): Key;
    fn tab(): Key;
    fn backTab(): Key;
    fn arrowUp(): Key;
    fn arrowDown(): Key;
    fn arrowLeft(): Key;
    fn arrowRight(): Key;
    fn home(): Key;
    fn end(): Key;
    fn del(): Key;
    fn insert(): Key;
    fn pageUp(): Key;
    fn pageDown(): Key;
    fn eof(): Key;
    fn unknown(): Key;
    fn unknownEscSeq(seq: &[]u8): Key;
    fn isChar(cp: u32): bool;
    fn isPrintableChar(): bool;
    fn escSeqSlice(): &[]u8;
    fn isUnknownEscChar(ch: u8): bool;
    fn equals(other: Key): bool;
    fn encodeChar(out: []u8): usize;
}

export class ParsedKey {
    key: Key,
    consumed: usize,
}

export fn parseKeyBytes(bytes: &[]u8): ParsedKey;
export enum AnsiColor {
    black,
    red,
    green,
    yellow,
    blue,
    magenta,
    cyan,
    white,
    bright_black,
    bright_red,
    bright_green,
    bright_yellow,
    bright_blue,
    bright_magenta,
    bright_cyan,
    bright_white
}

export class AnsiStyle {
    fg: AnsiColor?,
    bg: AnsiColor?,
    bold: bool,
    dim: bool,
    italic: bool,
    underline: bool,
    strikethrough: bool,
    fn isEmpty(): bool;
    fn writeTo(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), text: &[]u8): !void;
}

export fn hasAnsi(src: &[]u8): bool;
export fn stripAnsi(src: &[]u8, out: []u8): (&[]u8)?;
export class StyledText {
    text: &[]u8,
    style: AnsiStyle,
    force_styling: bool,
    fn plain(text: &[]u8): StyledText;
    fn styled(text: &[]u8, s: AnsiStyle): StyledText;
    fn fg(color: AnsiColor): StyledText;
    fn bg(color: AnsiColor): StyledText;
    fn bold(): StyledText;
    fn dim(): StyledText;
    fn italic(): StyledText;
    fn underline(): StyledText;
    fn withForceStyling(val: bool): StyledText;
    fn writeTo(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
    fn formatAlloc(alloc: std.mem.Allocator): ![]u8;
}

export fn writeStyledSlice(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), style: AnsiStyle, text: &[]u8): !void;
export fn writeStyledChar(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), style: AnsiStyle, cp: u32): !void;
export fn charDisplayWidth(cp: u32): usize;
export fn measureTextWidth(text: &[]u8): usize;
export class TermSize {
    rows: u16,
    cols: u16,
    fn equals(other: TermSize): bool;
}

export enum TermTarget {
    stdout,
    stderr,
    buffered_stdout,
    buffered_stderr,
    mock
}

export class Term {
    alloc: std.mem.Allocator,
    target: TermTarget,
    size_val: TermSize,
    is_tty: bool,
    cursor_hidden: bool,
    flushed_count: usize,
    clear_line_count: usize,
    clear_last_lines_total: usize,
    out_buf: std.ArrayList(u8),
    key_queue: std.ArrayList(Key),
    key_index: usize,
    line_queue: std.ArrayList([]u8),
    line_index: usize,
    fn initWith(alloc: std.mem.Allocator, target: TermTarget, rows: u16, cols: u16, is_tty: bool): Term;
    fn stderr(alloc: std.mem.Allocator): Term;
    fn stdout(alloc: std.mem.Allocator): Term;
    fn bufferedStderr(alloc: std.mem.Allocator): Term;
    fn bufferedStdout(alloc: std.mem.Allocator): Term;
    fn mock(alloc: std.mem.Allocator, rows: u16, cols: u16): Term;
    fn deinit(_: auto);
    fn allocator(): std.mem.Allocator;
    fn isTerm(): bool;
    fn setIsTerm(_: auto, val: bool);
    fn size(): TermSize;
    fn setSize(_: auto, rows: u16, cols: u16);
    fn isCursorHidden(): bool;
    fn output(): &[]u8;
    fn clearOutput(_: auto);
    fn flushCount(): usize;
    fn pushKey(_: auto, key: Key): !void;
    fn pushKeys(_: auto, keys: &[]Key): !void;
    fn pushChar(_: auto, cp: u32): !void;
    fn pushText(_: auto, text: &[]u8): !void;
    fn pushRawBytes(_: auto, raw: &[]u8): !void;
    fn pushLine(_: auto, line: &[]u8): !void;
    fn remainingKeys(): usize;
    fn writeStr(_: auto, s: &[]u8): !void;
    fn writeLine(_: auto, s: &[]u8): !void;
    fn flush(_: auto): !void;
    fn hideCursor(_: auto): !void;
    fn showCursor(_: auto): !void;
    fn clearLine(_: auto): !void;
    fn clearLastLines(_: auto, n: usize): !void;
    fn clearChars(_: auto, n: usize): !void;
    fn moveCursorUp(_: auto, n: usize): !void;
    fn moveCursorDown(_: auto, n: usize): !void;
    fn moveCursorRight(_: auto, n: usize): !void;
    fn moveCursorLeft(_: auto, n: usize): !void;
    fn readKey(_: auto): !Key;
    fn readLine(_: auto, alloc: std.mem.Allocator): ![]u8;
    fn readLineInitialText(_: auto, alloc: std.mem.Allocator, initial_text: &[]u8): ![]u8;
    fn readSecureLine(_: auto, alloc: std.mem.Allocator): ![]u8;
    fn readLineFromKeys(_: auto, alloc: std.mem.Allocator, initial_text: &[]u8): ![]u8;
}

export class SkimScoreConfig {
    score_match: i64,
    gap_start: i64,
    gap_extension: i64,
    bonus_first_char_multiplier: i64,
    bonus_head: i64,
    bonus_boundary: i64,
    bonus_boundary_white: i64,
    bonus_boundary_delimiter: i64,
    bonus_camel: i64,
    bonus_consecutive: i64,
    penalty_case_mismatch: i64,
    fn default(): SkimScoreConfig;
}

export enum CaseMatching {
    smart,
    ignore,
    respect
}

export class FuzzyMatchResult {
    score: i64,
    indices: std.ArrayList(usize),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn containsIndex(idx: usize): bool;
}

export class SkimMatcher {
    case_mode: CaseMatching,
    score_config: SkimScoreConfig,
    use_cache: bool,
    fn default(): SkimMatcher;
    fn ignoreCase(): SkimMatcher;
    fn respectCase(): SkimMatcher;
    fn smartCase(): SkimMatcher;
    fn withScoreConfig(cfg: SkimScoreConfig): SkimMatcher;
    fn effectiveIgnoreCase(pattern_cps: &[]u32): bool;
    fn fuzzyMatch(alloc: std.mem.Allocator, choice: &[]u8, pattern: &[]u8): !i64?;
    fn fuzzyIndices(alloc: std.mem.Allocator, choice: &[]u8, pattern: &[]u8): !FuzzyMatchResult?;
    fn dpMatch(alloc: std.mem.Allocator, choice_cps: &[]u32, pat_cps: &[]u32, bonuses: &[]i64, ignore_case: bool): !FuzzyMatchResult?;
    fn greedyMatch(alloc: std.mem.Allocator, choice_cps: &[]u32, pat_cps: &[]u32, bonuses: &[]i64, ignore_case: bool, start_idx: usize): !FuzzyMatchResult?;
}

export class PagingInfo {
    current_page: usize,
    total_pages: usize,
}

export class SimpleTheme {
    fn new(): SimpleTheme;
    fn formatPrompt(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), prompt: &[]u8): !void;
    fn formatError(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), err: &[]u8): !void;
    fn formatConfirmPrompt(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), prompt: &[]u8, default_val: bool?): !void;
    fn formatConfirmPromptNoHint(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), prompt: &[]u8): !void;
    fn formatConfirmPromptSelection(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), prompt: &[]u8, selection: bool?): !void;
    fn formatInputPrompt(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), prompt: &[]u8, default_val: (&[]u8)?): !void;
    fn formatInputPromptSelection(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), prompt: &[]u8, sel: &[]u8): !void;
    fn formatPasswordPrompt(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), prompt: &[]u8): !void;
    fn formatPasswordPromptSelection(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), prompt: &[]u8): !void;
    fn formatSelectPrompt(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), prompt: &[]u8): !void;
    fn formatSelectPromptSelection(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), prompt: &[]u8, sel: &[]u8): !void;
    fn formatMultiSelectPrompt(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), prompt: &[]u8): !void;
    fn formatSortPrompt(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), prompt: &[]u8): !void;
    fn formatMultiSelectPromptSelection(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), prompt: &[]u8, selections: &[]&[]u8): !void;
    fn formatSortPromptSelection(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), prompt: &[]u8, selections: &[]&[]u8): !void;
    fn formatSelectPromptItem(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), text: &[]u8, active: bool): !void;
    fn formatMultiSelectPromptItem(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), text: &[]u8, checked: bool, active: bool): !void;
    fn formatSortPromptItem(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), text: &[]u8, picked: bool, active: bool): !void;
    fn formatFuzzySelectPromptItem(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), text: &[]u8, active: bool, highlight_matches: bool, matcher: SkimMatcher, search_term: &[]u8): !void;
    fn formatFuzzySelectPrompt(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), prompt: &[]u8, search_term: &[]u8, bytes_pos: usize): !void;
}

export class ColorfulTheme {
    defaults_style: AnsiStyle,
    prompt_style: AnsiStyle,
    prompt_prefix: StyledText,
    prompt_suffix: StyledText,
    success_prefix: StyledText,
    success_suffix: StyledText,
    error_prefix: StyledText,
    error_style: AnsiStyle,
    hint_style: AnsiStyle,
    values_style: AnsiStyle,
    active_item_style: AnsiStyle,
    inactive_item_style: AnsiStyle,
    active_item_prefix: StyledText,
    inactive_item_prefix: StyledText,
    checked_item_prefix: StyledText,
    unchecked_item_prefix: StyledText,
    picked_item_prefix: StyledText,
    unpicked_item_prefix: StyledText,
    fuzzy_cursor_style: AnsiStyle,
    fuzzy_match_highlight_style: AnsiStyle,
    fn default(): ColorfulTheme;
    fn formatPrompt(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), prompt: &[]u8): !void;
    fn formatError(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), err: &[]u8): !void;
    fn formatInputPrompt(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), prompt: &[]u8, default_val: (&[]u8)?): !void;
    fn formatConfirmPrompt(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), prompt: &[]u8, default_val: bool?): !void;
    fn formatConfirmPromptNoHint(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), prompt: &[]u8): !void;
    fn formatConfirmPromptSelection(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), prompt: &[]u8, selection: bool?): !void;
    fn formatInputPromptSelection(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), prompt: &[]u8, sel: &[]u8): !void;
    fn formatPasswordPrompt(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), prompt: &[]u8): !void;
    fn formatPasswordPromptSelection(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), prompt: &[]u8): !void;
    fn formatSelectPrompt(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), prompt: &[]u8): !void;
    fn formatSelectPromptSelection(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), prompt: &[]u8, sel: &[]u8): !void;
    fn formatMultiSelectPrompt(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), prompt: &[]u8): !void;
    fn formatSortPrompt(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), prompt: &[]u8): !void;
    fn formatMultiSelectPromptSelection(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), prompt: &[]u8, selections: &[]&[]u8): !void;
    fn formatSortPromptSelection(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), prompt: &[]u8, selections: &[]&[]u8): !void;
    fn formatSelectPromptItem(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), text: &[]u8, active: bool): !void;
    fn formatMultiSelectPromptItem(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), text: &[]u8, checked: bool, active: bool): !void;
    fn formatSortPromptItem(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), text: &[]u8, picked: bool, active: bool): !void;
    fn formatFuzzySelectPromptItem(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), text: &[]u8, active: bool, highlight_matches: bool, matcher: SkimMatcher, search_term: &[]u8): !void;
    fn formatFuzzySelectPrompt(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), prompt: &[]u8, search_term: &[]u8, bytes_pos: usize): !void;
}

export enum ThemeKind {
    simple,
    colorful
}

export class Theme {
    kind: ThemeKind,
    simple_theme: SimpleTheme,
    colorful_theme: ColorfulTheme,
    fn simple(): Theme;
    fn colorful(ct: ColorfulTheme): Theme;
    fn defaultColorful(): Theme;
    fn formatPrompt(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), prompt: &[]u8): !void;
    fn formatError(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), err: &[]u8): !void;
    fn formatConfirmPrompt(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), prompt: &[]u8, default_val: bool?): !void;
    fn formatConfirmPromptNoHint(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), prompt: &[]u8): !void;
    fn formatConfirmPromptSelection(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), prompt: &[]u8, selection: bool?): !void;
    fn formatInputPrompt(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), prompt: &[]u8, default_val: (&[]u8)?): !void;
    fn formatInputPromptSelection(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), prompt: &[]u8, sel: &[]u8): !void;
    fn formatPasswordPrompt(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), prompt: &[]u8): !void;
    fn formatPasswordPromptSelection(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), prompt: &[]u8): !void;
    fn formatSelectPrompt(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), prompt: &[]u8): !void;
    fn formatSelectPromptSelection(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), prompt: &[]u8, sel: &[]u8): !void;
    fn formatMultiSelectPrompt(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), prompt: &[]u8): !void;
    fn formatSortPrompt(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), prompt: &[]u8): !void;
    fn formatMultiSelectPromptSelection(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), prompt: &[]u8, selections: &[]&[]u8): !void;
    fn formatSortPromptSelection(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), prompt: &[]u8, selections: &[]&[]u8): !void;
    fn formatSelectPromptItem(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), text: &[]u8, active: bool): !void;
    fn formatMultiSelectPromptItem(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), text: &[]u8, checked: bool, active: bool): !void;
    fn formatSortPromptItem(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), text: &[]u8, picked: bool, active: bool): !void;
    fn formatFuzzySelectPromptItem(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), text: &[]u8, active: bool, highlight_matches: bool, matcher: SkimMatcher, search_term: &[]u8): !void;
    fn formatFuzzySelectPrompt(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), prompt: &[]u8, search_term: &[]u8, bytes_pos: usize): !void;
}

export fn overflowLines(size_vec: &[]usize, term_width: usize, prefix_width: usize): usize;
export class TermThemeRenderer {
    term: &mut Term,
    theme: Theme,
    height: usize,
    prompt_height: usize,
    prompts_reset_height: bool,
    fn new(term: &mut Term, theme: Theme): TermThemeRenderer;
    fn setPromptsResetHeight(_: auto, val: bool);
    fn addLine(_: auto);
    fn currentHeight(): usize;
    fn currentPromptHeight(): usize;
    fn emitFormattedStr(_: auto, buf: &[]u8): !usize;
    fn emitFormattedLine(_: auto, buf: &[]u8): !void;
    fn emitFormattedPrompt(_: auto, buf: &[]u8): !void;
    fn renderError(_: auto, err: &[]u8): !void;
    fn confirmPrompt(_: auto, prompt: &[]u8, default_val: bool?): !usize;
    fn confirmPromptNoHint(_: auto, prompt: &[]u8): !usize;
    fn confirmPromptSelection(_: auto, prompt: &[]u8, sel: bool?): !void;
    fn fuzzySelectPrompt(_: auto, prompt: &[]u8, search_term: &[]u8, cursor_pos: usize): !void;
    fn inputPrompt(_: auto, prompt: &[]u8, default_val: (&[]u8)?): !usize;
    fn inputPromptSelection(_: auto, prompt: &[]u8, sel: &[]u8): !void;
    fn passwordPrompt(_: auto, prompt: &[]u8): !usize;
    fn passwordPromptSelection(_: auto, prompt: &[]u8): !void;
    fn selectPrompt(_: auto, prompt: &[]u8, paging_info: PagingInfo?): !void;
    fn selectPromptSelection(_: auto, prompt: &[]u8, sel: &[]u8): !void;
    fn selectPromptItem(_: auto, text: &[]u8, active: bool): !void;
    fn fuzzySelectPromptItem(_: auto, text: &[]u8, active: bool, highlight: bool, matcher: SkimMatcher, search_term: &[]u8): !void;
    fn multiSelectPrompt(_: auto, prompt: &[]u8, paging_info: PagingInfo?): !void;
    fn multiSelectPromptSelection(_: auto, prompt: &[]u8, sel: &[]&[]u8): !void;
    fn multiSelectPromptItem(_: auto, text: &[]u8, checked: bool, active: bool): !void;
    fn sortPrompt(_: auto, prompt: &[]u8, paging_info: PagingInfo?): !void;
    fn sortPromptSelection(_: auto, prompt: &[]u8, sel: &[]&[]u8): !void;
    fn sortPromptItem(_: auto, text: &[]u8, picked: bool, active: bool): !void;
    fn clear(_: auto): !void;
    fn clearPreservePrompt(_: auto, size_vec: &[]usize): !void;
}

export class BasicHistory {
    alloc: std.mem.Allocator,
    max_entries: usize?,
    entries: std.ArrayList([]u8),
    no_duplicates: bool,
    fn new(alloc: std.mem.Allocator): BasicHistory;
    fn deinit(_: auto);
    fn maxEntries(val: usize): BasicHistory;
    fn noDuplicates(val: bool): BasicHistory;
    fn read(pos: usize): (&[]u8)?;
    fn write(_: auto, val: &[]u8): !void;
    fn len(): usize;
    fn isEmpty(): bool;
    fn clear(_: auto);
}

export class History {
    basic: (&mut BasicHistory)?,
    ctx: (&mut anyopaque)?,
    read_fn: HistoryReadFn?,
    write_fn: HistoryWriteFn?,
    fn fromBasic(basic: &mut BasicHistory): History;
    fn custom(ctx: (&mut anyopaque)?, read_fn: HistoryReadFn, write_fn: HistoryWriteFn): History;
    fn read(pos: usize): (&[]u8)?;
    fn write(val: &[]u8): !void;
}

export class Paging {
    pages: usize,
    current_page: usize,
    capacity: usize,
    active: bool,
    max_capacity: usize?,
    term: &mut Term,
    current_term_size: TermSize,
    items_len: usize,
    activity_transition: bool,
    fn new(term: &mut Term, items_len: usize, max_capacity: usize?): Paging;
    fn updatePage(_: auto, cursor_pos: usize);
    fn update(_: auto, cursor_pos: usize): !void;
    fn shouldRenderPrompt(): bool;
    fn pagingInfo(): PagingInfo?;
    fn nextPage(_: auto): usize;
    fn previousPage(_: auto): usize;
    fn pageStart(): usize;
    fn pageEnd(): usize;
}

export class Completion {
    prefix: (&mut PrefixCompletion)?,
    ctx: (&mut anyopaque)?,
    get_fn: CompletionFn?,
    fn custom(ctx: (&mut anyopaque)?, get_fn: CompletionFn): Completion;
    fn fromPrefix(provider: &mut PrefixCompletion): Completion;
    fn get(input: &[]u8): (&[]u8)?;
}

export class PrefixCompletion {
    candidates: &[]&[]u8,
    fn new(candidates: &[]&[]u8): PrefixCompletion;
    fn get(input: &[]u8): (&[]u8)?;
}

export class Validator {
    ctx: (&mut anyopaque)?,
    validate_fn: InputValidatorFn,
    fn fromFn(validate_fn: InputValidatorFn): Validator;
    fn withCtx(ctx: (&mut anyopaque)?, validate_fn: InputValidatorFn): Validator;
    fn validate(input: &[]u8): (&[]u8)?;
}

export class PasswordValidator {
    ctx: (&mut anyopaque)?,
    validate_fn: PasswordValidatorFn,
    fn fromFn(validate_fn: PasswordValidatorFn): PasswordValidator;
    fn withCtx(ctx: (&mut anyopaque)?, validate_fn: PasswordValidatorFn): PasswordValidator;
    fn validate(input: &[]u8): (&[]u8)?;
}

export class Editor {
    editor_cmd: &[]u8,
    file_extension: &[]u8,
    require_save_flag: bool,
    trim_newlines_flag: bool,
    fn new(): Editor;
    fn default(): Editor;
    fn executable(_: auto, val: &[]u8): &mut Editor;
    fn extension(_: auto, val: &[]u8): &mut Editor;
    fn requireSave(_: auto, val: bool): &mut Editor;
    fn trimNewlines(_: auto, val: bool): &mut Editor;
    fn editorCommand(): &[]u8;
    fn fileExtension(): &[]u8;
    fn edit(alloc: std.mem.Allocator, initial: &[]u8): !([]u8)?;
    fn editSimulated(alloc: std.mem.Allocator, initial: &[]u8, replacement: (&[]u8)?, was_saved: bool): !([]u8)?;
}

export fn trimTrailingNewlines(s: &[]u8): &[]u8;
export fn splitShellWords(alloc: std.mem.Allocator, input: &[]u8): !std.ArrayList([]u8);
export class Confirm {
    prompt_text: &[]u8,
    report_flag: bool,
    default_val: bool?,
    show_default_flag: bool,
    wait_for_newline_flag: bool,
    theme: Theme,
    show_hint_flag: bool,
    fn new(): Confirm;
    fn withTheme(theme: Theme): Confirm;
    fn withPrompt(prompt: &[]u8): Confirm;
    fn report(val: bool): Confirm;
    fn waitForNewline(wait: bool): Confirm;
    fn default(val: bool): Confirm;
    fn showDefault(val: bool): Confirm;
    fn showHint(val: bool): Confirm;
    fn interact(alloc: std.mem.Allocator): !bool;
    fn interactOpt(alloc: std.mem.Allocator): !bool?;
    fn interactOn(term: &mut Term): !bool;
    fn interactOnOpt(term: &mut Term): !bool?;
    fn interactOnImpl(term: &mut Term, allow_quit: bool): !bool?;
}

export class Input {
    prompt_text: &[]u8,
    post_completion_text: (&[]u8)?,
    report_flag: bool,
    default_val: (&[]u8)?,
    show_default_flag: bool,
    initial_text: (&[]u8)?,
    theme: Theme,
    permit_empty: bool,
    validators: [8]Validator,
    validator_count: usize,
    history: History?,
    completion: Completion?,
    fn new(): Input;
    fn withTheme(theme: Theme): Input;
    fn withPrompt(prompt: &[]u8): Input;
    fn withPostCompletionText(text: &[]u8): Input;
    fn completionPrompt(): &[]u8;
    fn report(val: bool): Input;
    fn withInitialText(val: &[]u8): Input;
    fn default(val: &[]u8): Input;
    fn allowEmpty(val: bool): Input;
    fn showDefault(val: bool): Input;
    fn historyWith(history: History): Input;
    fn historyWithBasic(basic: &mut BasicHistory): Input;
    fn completionWith(completion: Completion): Input;
    fn completionWithPrefix(provider: &mut PrefixCompletion): Input;
    fn validateWith(validator: Validator): Input;
    fn runValidators(value: &[]u8): (&[]u8)?;
    fn interactText(alloc: std.mem.Allocator): ![]u8;
    fn interactTextOn(alloc: std.mem.Allocator, term: &mut Term): ![]u8;
    fn interact(alloc: std.mem.Allocator): ![]u8;
    fn interactOn(alloc: std.mem.Allocator, term: &mut Term): ![]u8;
    fn interactIntOn(alloc: std.mem.Allocator, term: &mut Term): !i64;
}

export class Password {
    prompt_text: &[]u8,
    report_flag: bool,
    theme: Theme,
    allow_empty_flag: bool,
    confirm_prompt: (&[]u8)?,
    confirm_mismatch_err: (&[]u8)?,
    validators: [8]PasswordValidator,
    validator_count: usize,
    mask_char: u32?,
    fn new(): Password;
    fn withTheme(theme: Theme): Password;
    fn withPrompt(prompt: &[]u8): Password;
    fn report(val: bool): Password;
    fn withConfirmation(prompt: &[]u8, mismatch_err: &[]u8): Password;
    fn allowEmptyPassword(val: bool): Password;
    fn withMask(mask: u32): Password;
    fn validateWith(validator: PasswordValidator): Password;
    fn runValidators(value: &[]u8): (&[]u8)?;
    fn interact(alloc: std.mem.Allocator): ![]u8;
    fn interactOn(alloc: std.mem.Allocator, term: &mut Term): ![]u8;
    fn promptPassword(alloc: std.mem.Allocator, render: &mut TermThemeRenderer, prompt: &[]u8): ![]u8;
}

export class Select {
    alloc: std.mem.Allocator,
    default_idx: usize,
    items_list: std.ArrayList([]const u8),
    prompt_text: (&[]u8)?,
    report_flag: bool,
    clear_flag: bool,
    theme: Theme,
    max_length_val: usize?,
    fn new(alloc: std.mem.Allocator): Select;
    fn withTheme(alloc: std.mem.Allocator, theme: Theme): Select;
    fn deinit(_: auto);
    fn clear(_: auto, val: bool): &mut Select;
    fn default(_: auto, val: usize): &mut Select;
    fn maxLength(_: auto, val: usize): &mut Select;
    fn item(_: auto, label: &[]u8): !&mut Select;
    fn items(_: auto, labels: &[]&[]u8): !&mut Select;
    fn withPrompt(_: auto, prompt: &[]u8): &mut Select;
    fn report(_: auto, val: bool): &mut Select;
    fn itemCount(): usize;
    fn interact(): !usize;
    fn interactOpt(): !usize?;
    fn interactOn(term: &mut Term): !usize;
    fn interactOnOpt(term: &mut Term): !usize?;
    fn interactOnImpl(term: &mut Term, allow_quit: bool): !usize?;
}

export class MultiSelect {
    alloc: std.mem.Allocator,
    defaults_list: std.ArrayList(bool),
    items_list: std.ArrayList([]const u8),
    prompt_text: (&[]u8)?,
    report_flag: bool,
    clear_flag: bool,
    max_length_val: usize?,
    theme: Theme,
    fn new(alloc: std.mem.Allocator): MultiSelect;
    fn withTheme(alloc: std.mem.Allocator, theme: Theme): MultiSelect;
    fn deinit(_: auto);
    fn clear(_: auto, val: bool): &mut MultiSelect;
    fn defaults(_: auto, vals: &[]bool): !&mut MultiSelect;
    fn maxLength(_: auto, val: usize): &mut MultiSelect;
    fn item(_: auto, label: &[]u8): !&mut MultiSelect;
    fn itemChecked(_: auto, label: &[]u8, checked: bool): !&mut MultiSelect;
    fn items(_: auto, labels: &[]&[]u8): !&mut MultiSelect;
    fn itemsChecked(_: auto, labels: &[]&[]u8, checked: &[]bool): !&mut MultiSelect;
    fn withPrompt(_: auto, prompt: &[]u8): &mut MultiSelect;
    fn report(_: auto, val: bool): &mut MultiSelect;
    fn interact(): ![]usize;
    fn interactOpt(): !([]usize)?;
    fn interactOn(term: &mut Term): ![]usize;
    fn interactOnOpt(term: &mut Term): !([]usize)?;
    fn interactOnImpl(term: &mut Term, allow_quit: bool): !([]usize)?;
}

export class FuzzySelect {
    alloc: std.mem.Allocator,
    default_idx: usize?,
    items_list: std.ArrayList([]const u8),
    prompt_text: &[]u8,
    report_flag: bool,
    clear_flag: bool,
    highlight_matches_flag: bool,
    enable_vim_mode: bool,
    max_length_val: usize?,
    theme: Theme,
    initial_text: &[]u8,
    fn new(alloc: std.mem.Allocator): FuzzySelect;
    fn withTheme(alloc: std.mem.Allocator, theme: Theme): FuzzySelect;
    fn deinit(_: auto);
    fn clear(_: auto, val: bool): &mut FuzzySelect;
    fn default(_: auto, val: usize): &mut FuzzySelect;
    fn item(_: auto, label: &[]u8): !&mut FuzzySelect;
    fn items(_: auto, labels: &[]&[]u8): !&mut FuzzySelect;
    fn withInitialText(_: auto, text: &[]u8): &mut FuzzySelect;
    fn withPrompt(_: auto, prompt: &[]u8): &mut FuzzySelect;
    fn report(_: auto, val: bool): &mut FuzzySelect;
    fn highlightMatches(_: auto, val: bool): &mut FuzzySelect;
    fn vimMode(_: auto, val: bool): &mut FuzzySelect;
    fn maxLength(_: auto, rows: usize): &mut FuzzySelect;
    fn interact(): !usize;
    fn interactOpt(): !usize?;
    fn interactOn(term: &mut Term): !usize;
    fn interactOnOpt(term: &mut Term): !usize?;
    fn interactOnImpl(term: &mut Term, allow_quit: bool): !usize?;
}

export class Sort {
    alloc: std.mem.Allocator,
    items_list: std.ArrayList([]const u8),
    prompt_text: (&[]u8)?,
    report_flag: bool,
    clear_flag: bool,
    max_length_val: usize?,
    theme: Theme,
    fn new(alloc: std.mem.Allocator): Sort;
    fn withTheme(alloc: std.mem.Allocator, theme: Theme): Sort;
    fn deinit(_: auto);
    fn clear(_: auto, val: bool): &mut Sort;
    fn maxLength(_: auto, val: usize): &mut Sort;
    fn item(_: auto, label: &[]u8): !&mut Sort;
    fn items(_: auto, labels: &[]&[]u8): !&mut Sort;
    fn withPrompt(_: auto, prompt: &[]u8): &mut Sort;
    fn report(_: auto, val: bool): &mut Sort;
    fn interact(): ![]usize;
    fn interactOpt(): !([]usize)?;
    fn interactOn(term: &mut Term): ![]usize;
    fn interactOnOpt(term: &mut Term): !([]usize)?;
    fn interactOnImpl(term: &mut Term, allow_quit: bool): !([]usize)?;
}

