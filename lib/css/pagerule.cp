// Source: Absorbed from /data/dev/bun/src/css/rules/page.cp | Synced: 2026-11-23T21:35:39Z

/// CSS Paged Media 与定位属性解析错误集
pub err CssPageError {
    InvalidPageSelector,
    InvalidPseudoClass,
    InvalidMarginBox,
    InvalidPosition,
    TooManyPseudoClasses,
    BufferTooSmall,
}

/// `@page` 选择器页伪类（`:left` / `:right` / `:first` / `:last` / `:blank`）
pub enum PagePseudoClass: u8 {
    left = 0,
    right = 1,
    first = 2,
    last = 3,
    blank = 4,

    /// 解析页伪类（兼容带或不带前导 `:`，ASCII 大小写无关）
    static fn parse(input: string): PagePseudoClass? {
        let s = input;
        if (s.len > 0 && s[0] == ':') {
            s = s[1..];
        }
        if (std.ascii.eqlIgnoreCase(s, "left")) { return .left; }
        if (std.ascii.eqlIgnoreCase(s, "right")) { return .right; }
        if (std.ascii.eqlIgnoreCase(s, "first")) { return .first; }
        if (std.ascii.eqlIgnoreCase(s, "last")) { return .last; }
        if (std.ascii.eqlIgnoreCase(s, "blank")) { return .blank; }
        return null;
    }

    fn toCss(): string {
        return switch (_) {
            .left => "left",
            .right => "right",
            .first => "first",
            .last => "last",
            .blank => "blank",
        };
    }

    fn toSelectorCss(): string {
        return switch (_) {
            .left => ":left",
            .right => ":right",
            .first => ":first",
            .last => ":last",
            .blank => ":blank",
        };
    }
}

/// 页边盒方位大类
pub enum PageMarginEdge: u8 {
    top = 0,
    bottom = 1,
    left = 2,
    right = 3,
    corner = 4,
}

/// CSS Paged Media Level 3 全部 16 种页边盒（`@top-left-corner` .. `@bottom-right-corner`）
pub enum PageMarginBox: u8 {
    top_left_corner = 0,
    top_left = 1,
    top_center = 2,
    top_right = 3,
    top_right_corner = 4,
    left_top = 5,
    left_middle = 6,
    left_bottom = 7,
    right_top = 8,
    right_middle = 9,
    right_bottom = 10,
    bottom_left_corner = 11,
    bottom_left = 12,
    bottom_center = 13,
    bottom_right = 14,
    bottom_right_corner = 15,

    /// 解析页边盒名称（兼容带或不带前导 `@`，ASCII 大小写无关）
    static fn parse(input: string): PageMarginBox? {
        let s = input;
        if (s.len > 0 && s[0] == '@') {
            s = s[1..];
        }
        if (std.ascii.eqlIgnoreCase(s, "top-left-corner")) { return .top_left_corner; }
        if (std.ascii.eqlIgnoreCase(s, "top-left")) { return .top_left; }
        if (std.ascii.eqlIgnoreCase(s, "top-center")) { return .top_center; }
        if (std.ascii.eqlIgnoreCase(s, "top-right")) { return .top_right; }
        if (std.ascii.eqlIgnoreCase(s, "top-right-corner")) { return .top_right_corner; }
        if (std.ascii.eqlIgnoreCase(s, "left-top")) { return .left_top; }
        if (std.ascii.eqlIgnoreCase(s, "left-middle")) { return .left_middle; }
        if (std.ascii.eqlIgnoreCase(s, "left-bottom")) { return .left_bottom; }
        if (std.ascii.eqlIgnoreCase(s, "right-top")) { return .right_top; }
        if (std.ascii.eqlIgnoreCase(s, "right-middle")) { return .right_middle; }
        if (std.ascii.eqlIgnoreCase(s, "right-bottom")) { return .right_bottom; }
        if (std.ascii.eqlIgnoreCase(s, "bottom-left-corner")) { return .bottom_left_corner; }
        if (std.ascii.eqlIgnoreCase(s, "bottom-left")) { return .bottom_left; }
        if (std.ascii.eqlIgnoreCase(s, "bottom-center")) { return .bottom_center; }
        if (std.ascii.eqlIgnoreCase(s, "bottom-right")) { return .bottom_right; }
        if (std.ascii.eqlIgnoreCase(s, "bottom-right-corner")) { return .bottom_right_corner; }
        return null;
    }

    fn toCss(): string {
        return switch (_) {
            .top_left_corner => "top-left-corner",
            .top_left => "top-left",
            .top_center => "top-center",
            .top_right => "top-right",
            .top_right_corner => "top-right-corner",
            .left_top => "left-top",
            .left_middle => "left-middle",
            .left_bottom => "left-bottom",
            .right_top => "right-top",
            .right_middle => "right-middle",
            .right_bottom => "right-bottom",
            .bottom_left_corner => "bottom-left-corner",
            .bottom_left => "bottom-left",
            .bottom_center => "bottom-center",
            .bottom_right => "bottom-right",
            .bottom_right_corner => "bottom-right-corner",
        };
    }

    fn toAtRuleCss(): string {
        return switch (_) {
            .top_left_corner => "@top-left-corner",
            .top_left => "@top-left",
            .top_center => "@top-center",
            .top_right => "@top-right",
            .top_right_corner => "@top-right-corner",
            .left_top => "@left-top",
            .left_middle => "@left-middle",
            .left_bottom => "@left-bottom",
            .right_top => "@right-top",
            .right_middle => "@right-middle",
            .right_bottom => "@right-bottom",
            .bottom_left_corner => "@bottom-left-corner",
            .bottom_left => "@bottom-left",
            .bottom_center => "@bottom-center",
            .bottom_right => "@bottom-right",
            .bottom_right_corner => "@bottom-right-corner",
        };
    }

    fn isCorner(): bool {
        return switch (_) {
            .top_left_corner, .top_right_corner, .bottom_left_corner, .bottom_right_corner => true,
            else => false,
        };
    }

    fn isTop(): bool {
        return switch (_) {
            .top_left_corner, .top_left, .top_center, .top_right, .top_right_corner => true,
            else => false,
        };
    }

    fn isBottom(): bool {
        return switch (_) {
            .bottom_left_corner, .bottom_left, .bottom_center, .bottom_right, .bottom_right_corner => true,
            else => false,
        };
    }

    fn isLeft(): bool {
        return switch (_) {
            .top_left_corner, .left_top, .left_middle, .left_bottom, .bottom_left_corner => true,
            else => false,
        };
    }

    fn isRight(): bool {
        return switch (_) {
            .top_right_corner, .right_top, .right_middle, .right_bottom, .bottom_right_corner => true,
            else => false,
        };
    }

    fn edge(): PageMarginEdge {
        if (_.isCorner()) {
            return PageMarginEdge.corner;
        }
        if (_.isTop()) {
            return PageMarginEdge.top;
        }
        if (_.isBottom()) {
            return PageMarginEdge.bottom;
        }
        if (_.isLeft()) {
            return PageMarginEdge.left;
        }
        return PageMarginEdge.right;
    }
}

fn isIdentStart(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '-';
}

fn isIdentChar(c: u8): bool {
    return isIdentStart(c) || (c >= '0' && c <= '9');
}

/// `@page` 页选择器（可选命名页 + 零个或多个页伪类，零堆分配内联存储）
pub struct PageSelector {
    name: string? = null,
    pseudo_classes: [8]PagePseudoClass = [
        PagePseudoClass.left,
        PagePseudoClass.left,
        PagePseudoClass.left,
        PagePseudoClass.left,
        PagePseudoClass.left,
        PagePseudoClass.left,
        PagePseudoClass.left,
        PagePseudoClass.left,
    ],
    pseudo_count: usize = 0,

    /// 解析单个 `@page` 选择器（如 `"toc:first:left"`、`":blank"`、`"landscape"`）；禁止内部空白与非法伪类。
    static fn parse(input: string): PageSelector ! CssPageError {
        if (input.len == 0) {
            return err.InvalidPageSelector;
        }
        let sel = PageSelector{};
        let pos: usize = 0;

        // 可选命名页标识符（首个 ':' 之前）
        if (input[0] != ':') {
            if (!isIdentStart(input[0])) {
                return err.InvalidPageSelector;
            }
            while (pos < input.len && input[pos] != ':') {
                if (!isIdentChar(input[pos])) {
                    return err.InvalidPageSelector;
                }
                pos += 1;
            }
            sel.name = input[0..pos];
        }

        // 解析连续页伪类（不允许空白）
        while (pos < input.len) {
            if (input[pos] != ':') {
                return err.InvalidPageSelector;
            }
            pos += 1;
            const start = pos;
            while (pos < input.len && input[pos] != ':') {
                pos += 1;
            }
            if (pos == start) {
                return err.InvalidPseudoClass;
            }
            const pseudo = PagePseudoClass.parse(input[start..pos]) ?? return err.InvalidPseudoClass;
            if (sel.pseudo_count >= 8) {
                return err.TooManyPseudoClasses;
            }
            sel.pseudo_classes[sel.pseudo_count] = pseudo;
            sel.pseudo_count += 1;
        }

        if (sel.name == null && sel.pseudo_count == 0) {
            return err.InvalidPageSelector;
        }
        return sel;
    }

    fn isAnonymous(): bool {
        return _.name == null;
    }

    fn hasPseudo(target: PagePseudoClass): bool {
        let i: usize = 0;
        while (i < _.pseudo_count) {
            if (_.pseudo_classes[i] == target) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    /// 序列化选择器到目标缓冲区（如 `"toc:first:left"`），返回写入字节数。
    fn toCss(buf: []u8): usize ! CssPageError {
        let pos: usize = 0;
        if (n := _.name) {
            if (pos + n.len > buf.len) {
                return err.BufferTooSmall;
            }
            @memcpy(buf[pos .. pos + n.len], n);
            pos += n.len;
        }
        let i: usize = 0;
        while (i < _.pseudo_count) {
            const pstr = _.pseudo_classes[i].toSelectorCss();
            if (pos + pstr.len > buf.len) {
                return err.BufferTooSmall;
            }
            @memcpy(buf[pos .. pos + pstr.len], pstr);
            pos += pstr.len;
            i += 1;
        }
        return pos;
    }

    /// 序列化完整 `@page` 规则头（如 `"@page toc:first"` 或 `"@page :left"`）。
    fn formatAtPageRule(buf: []u8): usize ! CssPageError {
        const prefix = "@page ";
        if (prefix.len > buf.len) {
            return err.BufferTooSmall;
        }
        @memcpy(buf[0..prefix.len], prefix);
        const written = _.toCss(buf[prefix.len..])?;
        return prefix.len + written;
    }
}

/// CSS `position` 定位属性枚举（`static` / `relative` / `absolute` / `fixed` / `sticky` / `-webkit-sticky`）
pub enum Position: u8 {
    static_pos = 0,
    relative = 1,
    absolute = 2,
    fixed = 3,
    sticky = 4,
    webkit_sticky = 5,

    static fn default(): Position {
        return .static_pos;
    }

    static fn parse(input: string): Position? {
        if (std.ascii.eqlIgnoreCase(input, "static")) { return .static_pos; }
        if (std.ascii.eqlIgnoreCase(input, "relative")) { return .relative; }
        if (std.ascii.eqlIgnoreCase(input, "absolute")) { return .absolute; }
        if (std.ascii.eqlIgnoreCase(input, "fixed")) { return .fixed; }
        if (std.ascii.eqlIgnoreCase(input, "sticky")) { return .sticky; }
        if (std.ascii.eqlIgnoreCase(input, "-webkit-sticky")) { return .webkit_sticky; }
        return null;
    }

    fn toCss(): string {
        return switch (_) {
            .static_pos => "static",
            .relative => "relative",
            .absolute => "absolute",
            .fixed => "fixed",
            .sticky => "sticky",
            .webkit_sticky => "-webkit-sticky",
        };
    }

    /// 是否脱离正常文档流（`absolute` / `fixed`）
    fn isOutOfFlow(): bool {
        return _ == .absolute || _ == .fixed;
    }

    /// 是否为已定位元素（非 `static`）
    fn isPositioned(): bool {
        return _ != .static_pos;
    }

    /// 是否为粘性定位（`sticky` 或 `-webkit-sticky`）
    fn isSticky(): bool {
        return _ == .sticky || _ == .webkit_sticky;
    }

    /// 是否携带 `-webkit-` 厂商前缀
    fn isWebKitPrefixed(): bool {
        return _ == .webkit_sticky;
    }

    /// 是否独立创建层叠上下文（`fixed` / `sticky` / `-webkit-sticky`）
    fn createsStackingContext(): bool {
        return _ == .fixed || _ == .sticky || _ == .webkit_sticky;
    }
}

// ============================================================================
// `@page` Box Geometry Parser (CSS Paged Media Level 3)
// ============================================================================

/// `@page` 盒几何计算结果（96 DPI CSS 像素单位，纯栈 POD 结构体）
pub struct CssPageBoxGeometry {
    width_px: f32 = 0.0,
    height_px: f32 = 0.0,
    margin_top_px: f32 = 0.0,
    margin_right_px: f32 = 0.0,
    margin_bottom_px: f32 = 0.0,
    margin_left_px: f32 = 0.0,
    landscape: bool = false,
    has_explicit_size: bool = false,

    /// 返回扣除左右页边距后的可用内容区宽度（下限 0.0）
    fn contentWidthPx(): f32 {
        const w = _.width_px - _.margin_left_px - _.margin_right_px;
        return if (w > 0.0) w else 0.0;
    }

    /// 返回扣除上下页边距后的可用内容区高度（下限 0.0）
    fn contentHeightPx(): f32 {
        const h = _.height_px - _.margin_top_px - _.margin_bottom_px;
        return if (h > 0.0) h else 0.0;
    }
}

struct PageMarginEdgeSpec {
    has_value: bool = false,
    is_percent: bool = false,
    value: f32 = 0.0,
}

struct PageGeoState {
    width_px: f32,
    height_px: f32,
    default_w_px: f32,
    default_h_px: f32,
    landscape: bool = false,
    has_explicit_size: bool = false,
    margin_top: PageMarginEdgeSpec = PageMarginEdgeSpec{},
    margin_right: PageMarginEdgeSpec = PageMarginEdgeSpec{},
    margin_bottom: PageMarginEdgeSpec = PageMarginEdgeSpec{},
    margin_left: PageMarginEdgeSpec = PageMarginEdgeSpec{},
}

struct PaperSizePx {
    w_px: f32,
    h_px: f32,
}

fn isPageWs(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == 0x0C;
}

fn skipCssComment(css: []const u8, start: usize): usize {
    if (start + 1 < css.len && css[start] == '/' && css[start + 1] == '*') {
        let i = start + 2;
        while (i + 1 < css.len) {
            if (css[i] == '*' && css[i + 1] == '/') {
                return i + 2;
            }
            i += 1;
        }
        return css.len;
    }
    return start;
}

fn skipCssString(css: []const u8, start: usize): usize {
    if (start >= css.len) return start;
    const quote = css[start];
    if (quote != '"' && quote != '\'') return start;
    let i = start + 1;
    while (i < css.len) {
        if (css[i] == '\\' && i + 1 < css.len) {
            i += 2;
            continue;
        }
        if (css[i] == quote) {
            return i + 1;
        }
        i += 1;
    }
    return css.len;
}

fn skipWsAndComments(css: []const u8, start: usize): usize {
    let i = start;
    while (i < css.len) {
        if (isPageWs(css[i])) {
            i += 1;
            continue;
        }
        if (i + 1 < css.len && css[i] == '/' && css[i + 1] == '*') {
            i = skipCssComment(css, i);
            continue;
        }
        break;
    }
    return i;
}

/// 从 `{` 位置开始跳过平衡的 `{ ... }` 块（安全忽略注释与字符串），返回闭合 `}` 之后的索引
fn skipBalancedBraceBlock(css: []const u8, open_brace: usize): usize {
    if (open_brace >= css.len || css[open_brace] != '{') return open_brace;
    let depth: usize = 1;
    let i = open_brace + 1;
    while (i < css.len && depth > 0) {
        const c = css[i];
        if (c == '/' && i + 1 < css.len && css[i + 1] == '*') {
            i = skipCssComment(css, i);
            continue;
        }
        if (c == '"' || c == '\'') {
            i = skipCssString(css, i);
            continue;
        }
        if (c == '{') {
            depth += 1;
        } else if (c == '}') {
            depth -= 1;
        }
        i += 1;
    }
    return i;
}

/// 去除片段中的 `/* ... */` 注释并折叠首尾空白到栈缓冲
fn stripCommentsInto(src: []const u8, buf: []u8): []const u8 {
    let out_len: usize = 0;
    let i: usize = 0;
    while (i < src.len) {
        if (i + 1 < src.len && src[i] == '/' && src[i + 1] == '*') {
            i = skipCssComment(src, i);
            if (out_len > 0 && out_len < buf.len && buf[out_len - 1] != ' ') {
                buf[out_len] = ' ';
                out_len += 1;
            }
            continue;
        }
        if (out_len < buf.len) {
            buf[out_len] = src[i];
            out_len += 1;
        }
        i += 1;
    }
    return std.mem.trim(u8, buf[0..out_len], " \t\r\n");
}

/// 剥离声明值尾部可选的 `!important` 标记
fn stripImportantFlag(raw: []const u8): []const u8 {
    let s = std.mem.trim(u8, raw, " \t\r\n");
    if (s.len >= 9) {
        // 检查尾部是否为 important（可能与 '!' 之间有空白）
        let end = s.len;
        if (std.ascii.eqlIgnoreCase(s[end - 9 .. end], "important")) {
            let bang = end - 9;
            while (bang > 0 && isPageWs(s[bang - 1])) {
                bang -= 1;
            }
            if (bang > 0 && s[bang - 1] == '!') {
                s = std.mem.trim(u8, s[0 .. bang - 1], " \t\r\n");
            }
        }
    }
    return s;
}

/// 将 CSS 物理长度折算为 96 DPI px（支持 `px`/`in`/`cm`/`mm`/`pt`/`pc`/`Q` 及无单位 `0`）
fn parsePageLengthPx(raw: []const u8): f32? {
    const s = std.mem.trim(u8, raw, " \t\r\n");
    if (s.len == 0) return null;
    if (std.mem.eql(u8, s, "0")) return 0.0;

    let num_end: usize = 0;
    if (num_end < s.len && (s[num_end] == '+' || s[num_end] == '-')) {
        num_end += 1;
    }
    let has_digit = false;
    let has_dot = false;
    while (num_end < s.len) {
        const c = s[num_end];
        if (c >= '0' && c <= '9') {
            has_digit = true;
            num_end += 1;
        } else if (c == '.' && !has_dot) {
            has_dot = true;
            num_end += 1;
        } else if ((c == 'e' || c == 'E') && has_digit && num_end + 1 < s.len) {
            const nxt = s[num_end + 1];
            if ((nxt >= '0' && nxt <= '9') || nxt == '+' || nxt == '-') {
                num_end += 2;
                while (num_end < s.len && s[num_end] >= '0' && s[num_end] <= '9') {
                    num_end += 1;
                }
            }
            break;
        } else {
            break;
        }
    }
    if (!has_digit) return null;
    const val64 = std.fmt.parseFloat(f64, s[0..num_end]) catch return null;
    if (!std.math.isFinite(val64)) return null;

    const unit = std.mem.trim(u8, s[num_end..], " \t\r\n");
    if (unit.len == 0) {
        if (val64 == 0.0) return 0.0;
        return null;
    }
    if (std.ascii.eqlIgnoreCase(unit, "px")) return @floatCast(val64);
    if (std.ascii.eqlIgnoreCase(unit, "in")) return @floatCast(val64 * 96.0);
    if (std.ascii.eqlIgnoreCase(unit, "cm")) return @floatCast(val64 * (96.0 / 2.54));
    if (std.ascii.eqlIgnoreCase(unit, "mm")) return @floatCast(val64 * (96.0 / 25.4));
    if (std.ascii.eqlIgnoreCase(unit, "pt")) return @floatCast(val64 * (96.0 / 72.0));
    if (std.ascii.eqlIgnoreCase(unit, "pc")) return @floatCast(val64 * 16.0);
    if (std.ascii.eqlIgnoreCase(unit, "q")) return @floatCast(val64 * (96.0 / 101.6));
    return null;
}

/// 解析页边距分量（支持长度单位或百分比，非法或 `auto` 返回 null）
fn parsePageMarginComp(raw: []const u8): PageMarginEdgeSpec? {
    const s = std.mem.trim(u8, raw, " \t\r\n");
    if (s.len == 0) return null;
    if (s[s.len - 1] == '%') {
        const pct64 = std.fmt.parseFloat(f64, s[0 .. s.len - 1]) catch return null;
        if (!std.math.isFinite(pct64)) return null;
        return PageMarginEdgeSpec{
            has_value: true,
            is_percent: true,
            value: @floatCast(pct64),
        };
    }
    const px = parsePageLengthPx(s) ?? return null;
    return PageMarginEdgeSpec{
        has_value: true,
        is_percent: false,
        value: px,
    };
}

/// CSS Paged Media Level 3 全部标准纸张尺寸（96 DPI 精确折算，portrait 宽高）
fn lookupNamedPaperSizePx(name: []const u8): PaperSizePx? {
    const mm_to_px: f64 = 96.0 / 25.4;
    if (std.ascii.eqlIgnoreCase(name, "a3")) {
        return PaperSizePx{ w_px: @floatCast(297.0 * mm_to_px), h_px: @floatCast(420.0 * mm_to_px) };
    }
    if (std.ascii.eqlIgnoreCase(name, "a4")) {
        return PaperSizePx{ w_px: @floatCast(210.0 * mm_to_px), h_px: @floatCast(297.0 * mm_to_px) };
    }
    if (std.ascii.eqlIgnoreCase(name, "a5")) {
        return PaperSizePx{ w_px: @floatCast(148.0 * mm_to_px), h_px: @floatCast(210.0 * mm_to_px) };
    }
    if (std.ascii.eqlIgnoreCase(name, "b4")) {
        return PaperSizePx{ w_px: @floatCast(250.0 * mm_to_px), h_px: @floatCast(353.0 * mm_to_px) };
    }
    if (std.ascii.eqlIgnoreCase(name, "b5")) {
        return PaperSizePx{ w_px: @floatCast(176.0 * mm_to_px), h_px: @floatCast(250.0 * mm_to_px) };
    }
    if (std.ascii.eqlIgnoreCase(name, "jis-b4")) {
        return PaperSizePx{ w_px: @floatCast(257.0 * mm_to_px), h_px: @floatCast(364.0 * mm_to_px) };
    }
    if (std.ascii.eqlIgnoreCase(name, "jis-b5")) {
        return PaperSizePx{ w_px: @floatCast(182.0 * mm_to_px), h_px: @floatCast(257.0 * mm_to_px) };
    }
    if (std.ascii.eqlIgnoreCase(name, "letter")) {
        return PaperSizePx{ w_px: 816.0, h_px: 1056.0 };
    }
    if (std.ascii.eqlIgnoreCase(name, "legal")) {
        return PaperSizePx{ w_px: 816.0, h_px: 1344.0 };
    }
    if (std.ascii.eqlIgnoreCase(name, "ledger")) {
        return PaperSizePx{ w_px: 1056.0, h_px: 1632.0 };
    }
    return null;
}

fn applyPageSizeDecl(val_raw: []const u8, state: *PageGeoState) {
    const val = stripImportantFlag(val_raw);
    if (val.len == 0) return;

    let toks: [4][]const u8 = ["", "", "", ""];
    let cnt: usize = 0;
    let it = std.mem.tokenizeAny(u8, val, " \t\r\n");
    while (tok := it.next()) {
        if (cnt >= 4) return;
        toks[cnt] = tok;
        cnt += 1;
    }

    if (cnt == 1) {
        const t0 = toks[0];
        if (std.ascii.eqlIgnoreCase(t0, "auto")) {
            state.width_px = state.default_w_px;
            state.height_px = state.default_h_px;
            state.landscape = false;
            state.has_explicit_size = false;
            return;
        }
        if (std.ascii.eqlIgnoreCase(t0, "portrait")) {
            const min_d = if (state.default_w_px <= state.default_h_px) state.default_w_px else state.default_h_px;
            const max_d = if (state.default_w_px >= state.default_h_px) state.default_w_px else state.default_h_px;
            state.width_px = min_d;
            state.height_px = max_d;
            state.landscape = false;
            state.has_explicit_size = true;
            return;
        }
        if (std.ascii.eqlIgnoreCase(t0, "landscape")) {
            const min_d = if (state.default_w_px <= state.default_h_px) state.default_w_px else state.default_h_px;
            const max_d = if (state.default_w_px >= state.default_h_px) state.default_w_px else state.default_h_px;
            state.width_px = max_d;
            state.height_px = min_d;
            state.landscape = true;
            state.has_explicit_size = true;
            return;
        }
        if (paper := lookupNamedPaperSizePx(t0)) {
            state.width_px = paper.w_px;
            state.height_px = paper.h_px;
            state.landscape = false;
            state.has_explicit_size = true;
            return;
        }
        if (len_px := parsePageLengthPx(t0)) {
            if (len_px >= 0.0) {
                state.width_px = len_px;
                state.height_px = len_px;
                state.landscape = false;
                state.has_explicit_size = true;
            }
        }
        return;
    }

    if (cnt == 2) {
        const t0 = toks[0];
        const t1 = toks[1];

        // `<page-size> portrait|landscape`
        if (paper0 := lookupNamedPaperSizePx(t0)) {
            if (std.ascii.eqlIgnoreCase(t1, "landscape")) {
                state.width_px = paper0.h_px;
                state.height_px = paper0.w_px;
                state.landscape = true;
                state.has_explicit_size = true;
                return;
            }
            if (std.ascii.eqlIgnoreCase(t1, "portrait")) {
                state.width_px = paper0.w_px;
                state.height_px = paper0.h_px;
                state.landscape = false;
                state.has_explicit_size = true;
                return;
            }
            return;
        }

        // `portrait|landscape <page-size>`
        if (paper1 := lookupNamedPaperSizePx(t1)) {
            if (std.ascii.eqlIgnoreCase(t0, "landscape")) {
                state.width_px = paper1.h_px;
                state.height_px = paper1.w_px;
                state.landscape = true;
                state.has_explicit_size = true;
                return;
            }
            if (std.ascii.eqlIgnoreCase(t0, "portrait")) {
                state.width_px = paper1.w_px;
                state.height_px = paper1.h_px;
                state.landscape = false;
                state.has_explicit_size = true;
                return;
            }
            return;
        }

        // `<length> <length>`
        if (w_px := parsePageLengthPx(t0)) {
            if (h_px := parsePageLengthPx(t1)) {
                if (w_px >= 0.0 && h_px >= 0.0) {
                    state.width_px = w_px;
                    state.height_px = h_px;
                    state.landscape = w_px > h_px;
                    state.has_explicit_size = true;
                }
            }
        }
    }
}

fn applyPageMarginDecl(prop: []const u8, val_raw: []const u8, state: *PageGeoState) {
    const val = stripImportantFlag(val_raw);
    if (val.len == 0) return;

    if (std.ascii.eqlIgnoreCase(prop, "margin")) {
        let comps: [4]PageMarginEdgeSpec = [
            PageMarginEdgeSpec{},
            PageMarginEdgeSpec{},
            PageMarginEdgeSpec{},
            PageMarginEdgeSpec{},
        ];
        let cnt: usize = 0;
        let it = std.mem.tokenizeAny(u8, val, " \t\r\n");
        while (tok := it.next()) {
            if (cnt >= 4) return;
            const comp = parsePageMarginComp(tok) ?? return;
            comps[cnt] = comp;
            cnt += 1;
        }
        if (cnt == 1) {
            state.margin_top = comps[0];
            state.margin_right = comps[0];
            state.margin_bottom = comps[0];
            state.margin_left = comps[0];
        } else if (cnt == 2) {
            state.margin_top = comps[0];
            state.margin_bottom = comps[0];
            state.margin_right = comps[1];
            state.margin_left = comps[1];
        } else if (cnt == 3) {
            state.margin_top = comps[0];
            state.margin_right = comps[1];
            state.margin_left = comps[1];
            state.margin_bottom = comps[2];
        } else if (cnt == 4) {
            state.margin_top = comps[0];
            state.margin_right = comps[1];
            state.margin_bottom = comps[2];
            state.margin_left = comps[3];
        }
        return;
    }

    if (std.ascii.eqlIgnoreCase(prop, "margin-top")) {
        if (comp := parsePageMarginComp(val)) state.margin_top = comp;
        return;
    }
    if (std.ascii.eqlIgnoreCase(prop, "margin-right")) {
        if (comp := parsePageMarginComp(val)) state.margin_right = comp;
        return;
    }
    if (std.ascii.eqlIgnoreCase(prop, "margin-bottom")) {
        if (comp := parsePageMarginComp(val)) state.margin_bottom = comp;
        return;
    }
    if (std.ascii.eqlIgnoreCase(prop, "margin-left")) {
        if (comp := parsePageMarginComp(val)) state.margin_left = comp;
        return;
    }
}

fn applyPageDeclaration(raw_decl: []const u8, state: *PageGeoState) {
    let clean_buf: [256]u8 = undefined;
    const decl = stripCommentsInto(raw_decl, &clean_buf);
    if (decl.len == 0) return;
    const colon = std.mem.indexOfScalar(u8, decl, ':') ?? return;
    const prop = std.mem.trim(u8, decl[0..colon], " \t\r\n");
    const val = std.mem.trim(u8, decl[colon + 1 ..], " \t\r\n");
    if (prop.len == 0 || val.len == 0) return;

    if (std.ascii.eqlIgnoreCase(prop, "size")) {
        applyPageSizeDecl(val, state);
    } else if (std.ascii.eqlIgnoreCase(prop, "margin") ||
        std.ascii.eqlIgnoreCase(prop, "margin-top") ||
        std.ascii.eqlIgnoreCase(prop, "margin-right") ||
        std.ascii.eqlIgnoreCase(prop, "margin-bottom") ||
        std.ascii.eqlIgnoreCase(prop, "margin-left")) {
        applyPageMarginDecl(prop, val, state);
    }
}

/// 解析单个 `@page { ... }` 规则体，安全跳过嵌套 margin-box（如 `@top-center { ... }`）
fn parsePageRuleBody(body: []const u8, state: *PageGeoState) {
    let i: usize = 0;
    let decl_start: usize = 0;
    let paren_depth: usize = 0;

    while (i < body.len) {
        const c = body[i];
        if (c == '/' && i + 1 < body.len && body[i + 1] == '*') {
            i = skipCssComment(body, i);
            continue;
        }
        if (c == '"' || c == '\'') {
            i = skipCssString(body, i);
            continue;
        }
        if (c == '(') {
            paren_depth += 1;
            i += 1;
            continue;
        }
        if (c == ')') {
            if (paren_depth > 0) paren_depth -= 1;
            i += 1;
            continue;
        }
        if (c == '{' && paren_depth == 0) {
            // 嵌套子块（如 `@top-center { margin: ... }`）：丢弃其前导 at-rule 头并跳过整个块
            i = skipBalancedBraceBlock(body, i);
            decl_start = i;
            continue;
        }
        if (c == ';' && paren_depth == 0) {
            applyPageDeclaration(body[decl_start..i], state);
            i += 1;
            decl_start = i;
            continue;
        }
        i += 1;
    }

    if (decl_start < body.len) {
        applyPageDeclaration(body[decl_start..], state);
    }
}

/// 判断 `@media <prelude>` 是否适用于 print 媒体
fn mediaQueryAllowsPrint(prelude_raw: []const u8): bool {
    let clean_buf: [512]u8 = undefined;
    const prelude = stripCommentsInto(prelude_raw, &clean_buf);
    if (prelude.len == 0) return true;

    let pos: usize = 0;
    while (pos <= prelude.len) {
        // 按顶层逗号切分 media query list
        let comma_pos = pos;
        let depth: usize = 0;
        while (comma_pos < prelude.len) {
            const ch = prelude[comma_pos];
            if (ch == '(') {
                depth += 1;
            } else if (ch == ')') {
                if (depth > 0) depth -= 1;
            } else if (ch == ',' && depth == 0) {
                break;
            }
            comma_pos += 1;
        }

        const item = std.mem.trim(u8, prelude[pos..comma_pos], " \t\r\n");
        if (item.len == 0 || item[0] == '(') {
            return true;
        }

        let tit = std.mem.tokenizeAny(u8, item, " \t\r\n(");
        const first = tit.next() ?? return true;
        if (std.ascii.eqlIgnoreCase(first, "not")) {
            const media_ty = tit.next() ?? "";
            if (!std.ascii.eqlIgnoreCase(media_ty, "print") && !std.ascii.eqlIgnoreCase(media_ty, "all")) {
                return true;
            }
        } else if (std.ascii.eqlIgnoreCase(first, "only")) {
            const media_ty = tit.next() ?? "";
            if (std.ascii.eqlIgnoreCase(media_ty, "print") || std.ascii.eqlIgnoreCase(media_ty, "all")) {
                return true;
            }
        } else {
            if (std.ascii.eqlIgnoreCase(first, "print") || std.ascii.eqlIgnoreCase(first, "all")) {
                return true;
            }
        }

        if (comma_pos >= prelude.len) break;
        pos = comma_pos + 1;
    }
    return false;
}

fn scanAtPageRules(css: []const u8, state: *PageGeoState, depth: usize) {
    if (depth >= 16) return;
    let i: usize = 0;

    while (i < css.len) {
        i = skipWsAndComments(css, i);
        if (i >= css.len) break;

        if (css[i] == '@') {
            const name_start = i + 1;
            let name_end = name_start;
            while (name_end < css.len && isIdentChar(css[name_end])) {
                name_end += 1;
            }
            const at_name = css[name_start..name_end];
            const prelude_start = name_end;

            // 查找 prelude 结束位置（`{` 或 `;`）
            let p = prelude_start;
            while (p < css.len) {
                const ch = css[p];
                if (ch == '/' && p + 1 < css.len && css[p + 1] == '*') {
                    p = skipCssComment(css, p);
                    continue;
                }
                if (ch == '"' || ch == '\'') {
                    p = skipCssString(css, p);
                    continue;
                }
                if (ch == '{' || ch == ';') {
                    break;
                }
                p += 1;
            }

            if (p >= css.len) break;
            if (css[p] == ';') {
                i = p + 1;
                continue;
            }

            // css[p] == '{'
            const prelude = css[prelude_start..p];
            const block_end = skipBalancedBraceBlock(css, p);
            const inner_end = if (block_end > p + 1 && css[block_end - 1] == '}') (block_end - 1) else block_end;
            const body = css[p + 1 .. inner_end];

            if (std.ascii.eqlIgnoreCase(at_name, "page")) {
                // 仅合并通用 `@page { ... }` 规则（prelude 去掉注释后为空），命名页/伪类页不覆盖默认盒
                let hdr_buf: [128]u8 = undefined;
                const hdr = stripCommentsInto(prelude, &hdr_buf);
                if (hdr.len == 0) {
                    parsePageRuleBody(body, state);
                }
            } else if (std.ascii.eqlIgnoreCase(at_name, "media")) {
                if (mediaQueryAllowsPrint(prelude)) {
                    scanAtPageRules(body, state, depth + 1);
                }
            } else if (std.ascii.eqlIgnoreCase(at_name, "layer")) {
                scanAtPageRules(body, state, depth + 1);
            }

            i = block_end;
            continue;
        }

        // 常规样式规则（如 `body { margin: 10px; }`）：跳至其 `{ ... }` 块末尾或 `;`
        while (i < css.len) {
            const ch = css[i];
            if (ch == '/' && i + 1 < css.len && css[i + 1] == '*') {
                i = skipCssComment(css, i);
                continue;
            }
            if (ch == '"' || ch == '\'') {
                i = skipCssString(css, i);
                continue;
            }
            if (ch == '{') {
                i = skipBalancedBraceBlock(css, i);
                break;
            }
            if (ch == ';') {
                i += 1;
                break;
            }
            i += 1;
        }
    }
}

fn resolvePageMarginEdge(spec: PageMarginEdgeSpec, ref_dim: f32): f32 {
    if (!spec.has_value) return 0.0;
    if (spec.is_percent) return (spec.value / 100.0) * ref_dim;
    return spec.value;
}

/// 扫描 CSS 文本中的 `@page { ... }` 规则并计算最终页盒几何（96 DPI 像素）。
///
/// - 按层叠顺序合并多条 `@page` 规则（并递归支持 `@media print` / `@media all` 与 `@layer`）；
/// - 自动跳过注释 `/* ... */`、字符串、普通规则块、非 print `@media` 块，以及嵌套 margin-box 子块（如 `@top-center { ... }`）；
/// - 支持 `size:` 全部标准值（`auto`/`portrait`/`landscape`/标准纸张名/纸张名+方向/`<length>{1,2}`）；
/// - 支持 `margin` 1–4 值简写与 `margin-top`/`right`/`bottom`/`left` 单边覆盖（含长度单位与相对页盒宽/高的百分比）。
pub fn parseAtPageGeometry(css: []const u8, default_w_px: f32, default_h_px: f32): CssPageBoxGeometry {
    let state = PageGeoState{
        width_px: default_w_px,
        height_px: default_h_px,
        default_w_px: default_w_px,
        default_h_px: default_h_px,
    };

    scanAtPageRules(css, *state, 0);

    return CssPageBoxGeometry{
        width_px: state.width_px,
        height_px: state.height_px,
        margin_top_px: resolvePageMarginEdge(state.margin_top, state.height_px),
        margin_right_px: resolvePageMarginEdge(state.margin_right, state.width_px),
        margin_bottom_px: resolvePageMarginEdge(state.margin_bottom, state.height_px),
        margin_left_px: resolvePageMarginEdge(state.margin_left, state.width_px),
        landscape: state.landscape,
        has_explicit_size: state.has_explicit_size,
    };
}
