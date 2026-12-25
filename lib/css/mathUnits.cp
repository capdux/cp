// lib/css/mathAst.cp
// Pure Safe CP Strict-RAII CSS Values & Units Level 4/5 Typed Math AST & `calc-size()` Engine.
//
// Features:
//   1. Typed Unit-Algebra Linear-Combination & Nested Function AST (`CssMathAst`):
//      - Full CSS dimensions & units: Number, Percent, Length (px/em/rem/vw/vh/vmin/vmax/cm/mm/q/in/pt/pc/
//        ch/ex/cap/ic/lh/rlh/rex/rcap/rch/ric/vi/vb/svw/svh/lvw/lvh/dvw/dvh/cqw/cqh/cqi/cqb/cqmin/cqmax),
//        Angle (deg/rad/grad/turn), Time (s/ms), Frequency (Hz/kHz), Resolution (dppx/dpi/dpcm/x),
//        Flex (fr), and CalcSizeKeyword (size).
//      - Canonical normalization: merges like units, converts absolute lengths -> px, angles -> deg,
//        times -> s, frequencies -> Hz, resolutions -> dppx, distributes scalar */÷, folds constant
//        math functions (min/max/clamp/round/mod/rem/abs/sign/trig/exp), enforces dimensional safety
//        and division-by-zero checks.
//      - Canonical CSS Values 4 §10.8 serialization (Number < Percent < alphabetical units < size < fn).
//   2. CSS Values 4 `calc()` Interpolation (`interpolateCalcExpr` / `interpolateCalcString`):
//      - Constructs `(1 - p) * from + p * to` (supports `p < 0` and `p > 1` elastic easing).
//      - Preserves mixed `length + %` and relative units (`em`/`rem`/`vw`), omits redundant `calc()`.
//   3. CSS Values 5 `calc-size(<basis>, <expr>)` Nested AST, Flattening, Interpolation & Evaluation:
//      - Parses 1-arg `calc-size(<basis>)` and 2-arg `calc-size(<basis>, <expr>)` with arbitrary nesting.
//      - Flattens `calc-size(calc-size(B, E1), E2)` by substituting `size := E1` into `E2`.
//      - Full WPT `css-values/calc-size/animation/` interpolation (keyword + keyword, `any` + basis,
//        concrete length/percentage basis reduction, discrete fallback for incompatible keywords or
//        excessive expansion depth).
//      - Pixel evaluation `evaluateCalcSizePx` with `basis_px` & `percent_base_px` (plus full context).

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

/// 数学表达式递归最大深度上限
pub const CSS_MATH_AST_MAX_DEPTH: usize = 32;
/// `calc-size()` 最大嵌套层数上限（对齐 WPT #10369 展开保护）
pub const CSS_MATH_AST_MAX_CALC_SIZE_DEPTH: usize = 16;
/// 单棵 AST 展开允许的最大节点总数（防指数级 `size` 替换爆炸）
pub const CSS_MATH_AST_MAX_NODES: usize = 2048;

pub const CSS_MATH_AST_PI: f64 = 3.14159265358979323846;
pub const CSS_MATH_AST_E: f64 = 2.71828182845904523536;
pub const CSS_MATH_AST_EPS: f64 = 1.0e-12;

/// Typed CSS Math AST 错误集
pub err CssMathAstError {
    EmptyExpression,
    UnexpectedToken,
    UnknownUnit,
    UnknownFunction,
    UnknownConstant,
    InvalidArity,
    InvalidRoundingStrategy,
    UnclosedParen,
    TrailingTokens,
    DivisionByZero,
    IncompatibleDimensions,
    InvalidCalcSizeBasis,
    SizeKeywordNotAllowed,
    NestedCalcSizeInExpr,
    MaxDepthExceeded,
    ExpansionLimitExceeded,
    DomainError,
    NotEvaluatable,
    OutOfMemory,
}

// ============================================================================
// 1. Typed Dimension & Unit Algebra
// ============================================================================

/// CSS Values 4/5 数学表达式维度类别
pub enum CssMathDimension: u8 {
    Number = 0,
    Percent = 1,
    Length = 2,
    LengthPercentage = 3,
    Angle = 4,
    Time = 5,
    Frequency = 6,
    Resolution = 7,
    Flex = 8,
    CalcSizeKeyword = 9,

    /// 是否属于 `<length-percentage>` / `size` 可兼容尺寸维度族
    pub fn isLengthLike(): bool {
        return switch (_) {
            .Length, .Percent, .LengthPercentage, .CalcSizeKeyword => true,
            else => false,
        };
    }

    /// 两个维度是否允许进行加减运算或比较函数（`min`/`max`/`clamp`）组合
    pub fn canAdd(other: CssMathDimension): bool {
        if (_ == other) return true;
        if (_.isLengthLike() && other.isLengthLike()) return true;
        return false;
    }

    /// 返回两个维度相加后的联合维度；不兼容时返回 `null`
    pub fn addResult(other: CssMathDimension): CssMathDimension? {
        if (_ == other) return _;
        if (_.isLengthLike() && other.isLengthLike()) return .LengthPercentage;
        return null;
    }
}

/// CSS Values 4/5 全量数值单位标签
pub enum CssMathUnit: u8 {
    Number = 0,
    Percent = 1,
    // 绝对长度（规范化折算至 px）
    Px = 2,
    Cm = 3,
    Mm = 4,
    Q = 5,
    In = 6,
    Pt = 7,
    Pc = 8,
    // 字体相对长度
    Em = 9,
    Rem = 10,
    Ex = 11,
    Rex = 12,
    Cap = 13,
    Rcap = 14,
    Ch = 15,
    Rch = 16,
    Ic = 17,
    Ric = 18,
    Lh = 19,
    Rlh = 20,
    // 视口相对长度
    Vw = 21,
    Vh = 22,
    Vi = 23,
    Vb = 24,
    Vmin = 25,
    Vmax = 26,
    Svw = 27,
    Svh = 28,
    Lvw = 29,
    Lvh = 30,
    Dvw = 31,
    Dvh = 32,
    // 容器查询长度
    Cqw = 33,
    Cqh = 34,
    Cqi = 35,
    Cqb = 36,
    Cqmin = 37,
    Cqmax = 38,
    // 角度（规范化折算至 deg）
    Deg = 39,
    Rad = 40,
    Grad = 41,
    Turn = 42,
    // 时间（规范化折算至 s）
    S = 43,
    Ms = 44,
    // 频率（规范化折算至 Hz）
    Hz = 45,
    Khz = 46,
    // 分辨率（规范化折算至 dppx）
    Dppx = 47,
    Dpi = 48,
    Dpcm = 49,
    X = 50,
    // 弹性网格单位
    Fr = 51,
    // `calc-size()` 关键字 `size`
    Size = 52,

    /// 按 ASCII 大小写无关解析 CSS 单位标识符
    pub static fn parse(raw: []const u8): CssMathUnit? {
        if (raw.len == 0) return .Number;
        if (raw.len == 1 && raw[0] == '%') return .Percent;
        if (cssMathAstEqlCI(raw, "px")) return .Px;
        if (cssMathAstEqlCI(raw, "em")) return .Em;
        if (cssMathAstEqlCI(raw, "rem")) return .Rem;
        if (cssMathAstEqlCI(raw, "vw")) return .Vw;
        if (cssMathAstEqlCI(raw, "vh")) return .Vh;
        if (cssMathAstEqlCI(raw, "vmin")) return .Vmin;
        if (cssMathAstEqlCI(raw, "vmax")) return .Vmax;
        if (cssMathAstEqlCI(raw, "cm")) return .Cm;
        if (cssMathAstEqlCI(raw, "mm")) return .Mm;
        if (cssMathAstEqlCI(raw, "q")) return .Q;
        if (cssMathAstEqlCI(raw, "in")) return .In;
        if (cssMathAstEqlCI(raw, "pt")) return .Pt;
        if (cssMathAstEqlCI(raw, "pc")) return .Pc;
        if (cssMathAstEqlCI(raw, "ch")) return .Ch;
        if (cssMathAstEqlCI(raw, "rch")) return .Rch;
        if (cssMathAstEqlCI(raw, "ex")) return .Ex;
        if (cssMathAstEqlCI(raw, "rex")) return .Rex;
        if (cssMathAstEqlCI(raw, "cap")) return .Cap;
        if (cssMathAstEqlCI(raw, "rcap")) return .Rcap;
        if (cssMathAstEqlCI(raw, "ic")) return .Ic;
        if (cssMathAstEqlCI(raw, "ric")) return .Ric;
        if (cssMathAstEqlCI(raw, "lh")) return .Lh;
        if (cssMathAstEqlCI(raw, "rlh")) return .Rlh;
        if (cssMathAstEqlCI(raw, "vi")) return .Vi;
        if (cssMathAstEqlCI(raw, "vb")) return .Vb;
        if (cssMathAstEqlCI(raw, "svw")) return .Svw;
        if (cssMathAstEqlCI(raw, "svh")) return .Svh;
        if (cssMathAstEqlCI(raw, "lvw")) return .Lvw;
        if (cssMathAstEqlCI(raw, "lvh")) return .Lvh;
        if (cssMathAstEqlCI(raw, "dvw")) return .Dvw;
        if (cssMathAstEqlCI(raw, "dvh")) return .Dvh;
        if (cssMathAstEqlCI(raw, "cqw")) return .Cqw;
        if (cssMathAstEqlCI(raw, "cqh")) return .Cqh;
        if (cssMathAstEqlCI(raw, "cqi")) return .Cqi;
        if (cssMathAstEqlCI(raw, "cqb")) return .Cqb;
        if (cssMathAstEqlCI(raw, "cqmin")) return .Cqmin;
        if (cssMathAstEqlCI(raw, "cqmax")) return .Cqmax;
        if (cssMathAstEqlCI(raw, "deg")) return .Deg;
        if (cssMathAstEqlCI(raw, "rad")) return .Rad;
        if (cssMathAstEqlCI(raw, "grad")) return .Grad;
        if (cssMathAstEqlCI(raw, "turn")) return .Turn;
        if (cssMathAstEqlCI(raw, "s")) return .S;
        if (cssMathAstEqlCI(raw, "ms")) return .Ms;
        if (cssMathAstEqlCI(raw, "hz")) return .Hz;
        if (cssMathAstEqlCI(raw, "khz")) return .Khz;
        if (cssMathAstEqlCI(raw, "dppx")) return .Dppx;
        if (cssMathAstEqlCI(raw, "dpi")) return .Dpi;
        if (cssMathAstEqlCI(raw, "dpcm")) return .Dpcm;
        if (cssMathAstEqlCI(raw, "x")) return .X;
        if (cssMathAstEqlCI(raw, "fr")) return .Fr;
        if (cssMathAstEqlCI(raw, "size")) return .Size;
        return null;
    }

    /// 返回规范 CSS 单位字符串
    pub fn asStr(): []const u8 {
        return switch (_) {
            .Number => "",
            .Percent => "%",
            .Px => "px",
            .Cm => "cm",
            .Mm => "mm",
            .Q => "q",
            .In => "in",
            .Pt => "pt",
            .Pc => "pc",
            .Em => "em",
            .Rem => "rem",
            .Ex => "ex",
            .Rex => "rex",
            .Cap => "cap",
            .Rcap => "rcap",
            .Ch => "ch",
            .Rch => "rch",
            .Ic => "ic",
            .Ric => "ric",
            .Lh => "lh",
            .Rlh => "rlh",
            .Vw => "vw",
            .Vh => "vh",
            .Vi => "vi",
            .Vb => "vb",
            .Vmin => "vmin",
            .Vmax => "vmax",
            .Svw => "svw",
            .Svh => "svh",
            .Lvw => "lvw",
            .Lvh => "lvh",
            .Dvw => "dvw",
            .Dvh => "dvh",
            .Cqw => "cqw",
            .Cqh => "cqh",
            .Cqi => "cqi",
            .Cqb => "cqb",
            .Cqmin => "cqmin",
            .Cqmax => "cqmax",
            .Deg => "deg",
            .Rad => "rad",
            .Grad => "grad",
            .Turn => "turn",
            .S => "s",
            .Ms => "ms",
            .Hz => "Hz",
            .Khz => "kHz",
            .Dppx => "dppx",
            .Dpi => "dpi",
            .Dpcm => "dpcm",
            .X => "x",
            .Fr => "fr",
            .Size => "size",
        };
    }

    /// 返回单位所属维度
    pub fn dimension(): CssMathDimension {
        return switch (_) {
            .Number => .Number,
            .Percent => .Percent,
            .Px, .Cm, .Mm, .Q, .In, .Pt, .Pc,
            .Em, .Rem, .Ex, .Rex, .Cap, .Rcap, .Ch, .Rch, .Ic, .Ric, .Lh, .Rlh,
            .Vw, .Vh, .Vi, .Vb, .Vmin, .Vmax, .Svw, .Svh, .Lvw, .Lvh, .Dvw, .Dvh,
            .Cqw, .Cqh, .Cqi, .Cqb, .Cqmin, .Cqmax => .Length,
            .Deg, .Rad, .Grad, .Turn => .Angle,
            .S, .Ms => .Time,
            .Hz, .Khz => .Frequency,
            .Dppx, .Dpi, .Dpcm, .X => .Resolution,
            .Fr => .Flex,
            .Size => .CalcSizeKeyword,
        };
    }

    /// 返回规范化目标单位（绝对长度 -> px，角度 -> deg，时间 -> s，频率 -> Hz，分辨率 -> dppx）
    pub fn canonicalUnit(): CssMathUnit {
        return switch (_) {
            .Px, .Cm, .Mm, .Q, .In, .Pt, .Pc => .Px,
            .Deg, .Rad, .Grad, .Turn => .Deg,
            .S, .Ms => .S,
            .Hz, .Khz => .Hz,
            .Dppx, .Dpi, .Dpcm, .X => .Dppx,
            else => _,
        };
    }

    /// 返回折算到 `canonicalUnit()` 的乘数系数
    pub fn canonicalFactor(): f64 {
        return switch (_) {
            .Px => 1.0,
            .In => 96.0,
            .Cm => 96.0 / 2.54,
            .Mm => 96.0 / 25.4,
            .Q => 96.0 / 101.6,
            .Pt => 96.0 / 72.0,
            .Pc => 16.0,
            .Deg => 1.0,
            .Rad => 180.0 / CSS_MATH_AST_PI,
            .Grad => 0.9,
            .Turn => 360.0,
            .S => 1.0,
            .Ms => 0.001,
            .Hz => 1.0,
            .Khz => 1000.0,
            .Dppx, .X => 1.0,
            .Dpi => 1.0 / 96.0,
            .Dpcm => 2.54 / 96.0,
            else => 1.0,
        };
    }

    /// 是否为绝对物理长度单位
    pub fn isAbsoluteLength(): bool {
        return switch (_) {
            .Px, .Cm, .Mm, .Q, .In, .Pt, .Pc => true,
            else => false,
        };
    }

    /// 是否为相对长度单位（字体/视口/容器）
    pub fn isRelativeLength(): bool {
        return _.dimension() == .Length && !_.isAbsoluteLength();
    }

    /// CSS Values 4 §10.8.1 求和子项规范排序优先级
    pub fn sortRank(): u8 {
        return switch (_) {
            .Number => 0,
            .Percent => 1,
            .Size => 3,
            else => 2,
        };
    }
}

/// 线性组合中的单个带类型项（如 `50%`、`-25px`、`2em`、`0.5 * size`）
pub struct CssMathTerm {
    pub value: f64,
    pub unit: CssMathUnit,
}

/// AST 数学函数操作码
pub enum CssMathOpFunc: u8 {
    Calc = 0,
    Min = 1,
    Max = 2,
    Clamp = 3,
    Round = 4,
    Mod = 5,
    Rem = 6,
    Abs = 7,
    Sign = 8,
    Sin = 9,
    Cos = 10,
    Tan = 11,
    Asin = 12,
    Acos = 13,
    Atan = 14,
    Atan2 = 15,
    Pow = 16,
    Sqrt = 17,
    Hypot = 18,
    Log = 19,
    Exp = 20,

    pub static fn parse(raw: []const u8): CssMathOpFunc? {
        if (cssMathAstEqlCI(raw, "calc")) return .Calc;
        if (cssMathAstEqlCI(raw, "min")) return .Min;
        if (cssMathAstEqlCI(raw, "max")) return .Max;
        if (cssMathAstEqlCI(raw, "clamp")) return .Clamp;
        if (cssMathAstEqlCI(raw, "round")) return .Round;
        if (cssMathAstEqlCI(raw, "mod")) return .Mod;
        if (cssMathAstEqlCI(raw, "rem")) return .Rem;
        if (cssMathAstEqlCI(raw, "abs")) return .Abs;
        if (cssMathAstEqlCI(raw, "sign")) return .Sign;
        if (cssMathAstEqlCI(raw, "sin")) return .Sin;
        if (cssMathAstEqlCI(raw, "cos")) return .Cos;
        if (cssMathAstEqlCI(raw, "tan")) return .Tan;
        if (cssMathAstEqlCI(raw, "asin")) return .Asin;
        if (cssMathAstEqlCI(raw, "acos")) return .Acos;
        if (cssMathAstEqlCI(raw, "atan")) return .Atan;
        if (cssMathAstEqlCI(raw, "atan2")) return .Atan2;
        if (cssMathAstEqlCI(raw, "pow")) return .Pow;
        if (cssMathAstEqlCI(raw, "sqrt")) return .Sqrt;
        if (cssMathAstEqlCI(raw, "hypot")) return .Hypot;
        if (cssMathAstEqlCI(raw, "log")) return .Log;
        if (cssMathAstEqlCI(raw, "exp")) return .Exp;
        return null;
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Calc => "calc",
            .Min => "min",
            .Max => "max",
            .Clamp => "clamp",
            .Round => "round",
            .Mod => "mod",
            .Rem => "rem",
            .Abs => "abs",
            .Sign => "sign",
            .Sin => "sin",
            .Cos => "cos",
            .Tan => "tan",
            .Asin => "asin",
            .Acos => "acos",
            .Atan => "atan",
            .Atan2 => "atan2",
            .Pow => "pow",
            .Sqrt => "sqrt",
            .Hypot => "hypot",
            .Log => "log",
            .Exp => "exp",
        };
    }
}

/// AST `round()` 取整策略
pub enum CssMathAstRounding: u8 {
    Nearest = 0,
    Up = 1,
    Down = 2,
    ToZero = 3,

    pub static fn parse(s: []const u8): CssMathAstRounding? {
        if (cssMathAstEqlCI(s, "nearest")) return .Nearest;
        if (cssMathAstEqlCI(s, "up")) return .Up;
        if (cssMathAstEqlCI(s, "down")) return .Down;
        if (cssMathAstEqlCI(s, "to-zero")) return .ToZero;
        return null;
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Nearest => "nearest",
            .Up => "up",
            .Down => "down",
            .ToZero => "to-zero",
        };
    }
}

/// AST 节点类型
pub enum CssMathNodeKind: u8 {
    Term = 0,
    Sum = 1,
    Product = 2,
    Quotient = 3,
    Negate = 4,
    Func = 5,
}

/// 扁平化 Arena AST 节点（零裸指针，POD Copy 值类型）
pub struct CssMathNode {
    pub kind: CssMathNodeKind,
    pub dim: CssMathDimension,
    pub unit: CssMathUnit = .Number,
    pub value: f64 = 0.0,
    pub func_kind: CssMathOpFunc = .Calc,
    pub rounding: CssMathAstRounding = .Nearest,
    pub child_start: u32 = 0,
    pub child_len: u32 = 0,
}

/// 求值上下文（用于像素解析与相对单位折算）
pub struct CssMathEvalContext {
    pub basis_px: f64 = 0.0,
    pub percent_base_px: f64 = 0.0,
    pub font_size_px: f64 = 16.0,
    pub root_font_size_px: f64 = 16.0,
    pub viewport_width_px: f64 = 0.0,
    pub viewport_height_px: f64 = 0.0,
    pub container_width_px: f64 = 0.0,
    pub container_height_px: f64 = 0.0,
    pub has_percent_base: bool = true,
}

/// AST 解析选项
pub struct CssMathParseOptions {
    pub allow_size_keyword: bool = false,
    pub resolve_em_px: f64? = null,
    pub resolve_rem_px: f64? = null,
    pub max_depth: usize = CSS_MATH_AST_MAX_DEPTH,
}

/// AST 序列化选项
pub struct CssMathSerializeOptions {
    /// 非单项结果是否包裹外层 `calc(...)`（属性值为 `true`，`calc-size()` 第二参数为 `false`）
    pub wrap_calc: bool = true,
    /// 多项求和时是否保留显式零系数项（如 `calc(0% + 50px)`、`calc-size(auto, 0px + (0.25 * size))`）
    pub preserve_zero_terms: bool = false,
    /// 独立小系数 `size` 乘积是否加括号（如 Typed OM `(0.5 * size)`）
    pub paren_frac_size: bool = false,
}

/// `calc()` 与 `calc-size()` 插值选项
pub struct CssMathInterpOptions {
    /// 混合单位插值时保留显式零系数项（默认 `true`，对齐 WPT `calc-interpolation.html` / `calc-size-interpolation-expansion.html`）
    pub preserve_zero_terms: bool = true,
    /// 是否启用 `interpolate-size: allow-keywords`（允许裸 `auto`/`fit-content` 与长度插值）
    pub allow_keywords: bool = false,
    /// 可选：将 `em` 单位按当前字号折算为 `px`
    pub font_size_px: f64? = null,
    /// 可选：将非负属性的单项负结果钳制为 0
    pub clamp_non_negative: bool = false,
}

// ============================================================================
// 2. Internal ASCII & Number Formatting Helpers (Zero-Allocation)
// ============================================================================

pub fn cssMathAstToLowerByte(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') return c + 32;
    return c;
}

pub fn cssMathAstEqlCI(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    for (i of 0..a.len) {
        if (cssMathAstToLowerByte(a[i]) != cssMathAstToLowerByte(b[i])) return false;
    }
    return true;
}

pub fn cssMathAstStartsWithCI(s: []const u8, prefix: []const u8): bool {
    if (s.len < prefix.len) return false;
    return cssMathAstEqlCI(s[0..prefix.len], prefix);
}

pub fn cssMathAstIsWs(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == 0x0c;
}

pub fn cssMathAstTrimWs(s: []const u8): []const u8 {
    let start: usize = 0;
    let end: usize = s.len;
    while (start < end && cssMathAstIsWs(s[start])) {
        start += 1;
    }
    while (end > start && cssMathAstIsWs(s[end - 1])) {
        end -= 1;
    }
    return s[start..end];
}

pub fn cssMathAstIsDigit(c: u8): bool {
    return c >= '0' && c <= '9';
}

pub fn cssMathAstIsIdentStart(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

pub fn cssMathAstIsIdentChar(c: u8): bool {
    return cssMathAstIsIdentStart(c) || cssMathAstIsDigit(c) || c == '-';
}

pub fn cssMathAstCmpAsciiLower(a: []const u8, b: []const u8): i32 {
    const n = if (a.len < b.len) a.len else b.len;
    for (i of 0..n) {
        const ca = cssMathAstToLowerByte(a[i]);
        const cb = cssMathAstToLowerByte(b[i]);
        if (ca < cb) return -1;
        if (ca > cb) return 1;
    }
    if (a.len < b.len) return -1;
    if (a.len > b.len) return 1;
    return 0;
}

pub fn cssMathAstParseConstant(ident: []const u8): f64? {
    if (cssMathAstEqlCI(ident, "e")) return CSS_MATH_AST_E;
    if (cssMathAstEqlCI(ident, "pi")) return CSS_MATH_AST_PI;
    if (cssMathAstEqlCI(ident, "infinity")) return std.math.inf(f64);
    if (cssMathAstEqlCI(ident, "-infinity")) return -std.math.inf(f64);
    if (cssMathAstEqlCI(ident, "nan")) return std.math.nan(f64);
    return null;
}

pub fn cssMathAstCleanFloat(v: f64): f64 {
    if (std.math.isNan(v) || std.math.isInf(v)) return v;
    if (@abs(v) < CSS_MATH_AST_EPS) return 0.0;
    if (@abs(v) < 1.0e12) {
        const r = @round(v * 1000000.0) / 1000000.0;
        if (@abs(r) < CSS_MATH_AST_EPS) return 0.0;
        return r;
    }
    return v;
}

pub fn cssMathAstAppendCanonicalFloat(out: *OwnedBytes, raw_v: f64): void ! CssMathAstError {
    if (std.math.isNan(raw_v)) {
        out.appendSlice("NaN") catch return err.OutOfMemory;
        return;
    }
    if (std.math.isPositiveInf(raw_v)) {
        out.appendSlice("infinity") catch return err.OutOfMemory;
        return;
    }
    if (std.math.isNegativeInf(raw_v)) {
        out.appendSlice("-infinity") catch return err.OutOfMemory;
        return;
    }
    const v = cssMathAstCleanFloat(raw_v);
    let buf: [64]u8 = [0; 64];
    if (@abs(v - @round(v)) < 1.0e-9 && @abs(v) < 9.0e15) {
        const iv: i64 = @intFromFloat(@round(v));
        const s = std.fmt.bufPrint(buf[0..], "{d}", .{iv}) catch return err.OutOfMemory;
        out.appendSlice(s) catch return err.OutOfMemory;
        return;
    }
    const formatted = std.fmt.bufPrint(buf[0..], "{d:.6}", .{v}) catch return err.OutOfMemory;
    let end = formatted.len;
    if (std.mem.indexOfScalar(u8, formatted, '.') != null) {
        while (end > 0 && formatted[end - 1] == '0') {
            end -= 1;
        }
        if (end > 0 && formatted[end - 1] == '.') {
            end -= 1;
        }
    }
    if (end == 2 && formatted[0] == '-' && formatted[1] == '0') {
        out.appendByte('0') catch return err.OutOfMemory;
        return;
    }
    out.appendSlice(formatted[0..end]) catch return err.OutOfMemory;
}

pub fn cssMathAstEvalRound(strategy: CssMathAstRounding, value: f64, step: f64): f64 ! CssMathAstError {
    if (step == 0.0) return err.DivisionByZero;
    const q = value / step;
    const rounded = switch (strategy) {
        .Nearest => std.math.round(q),
        .Up => std.math.ceil(q),
        .Down => std.math.floor(q),
        .ToZero => std.math.trunc(q),
    };
    return rounded * step;
}

pub fn cssMathAstEvalMod(dividend: f64, divisor: f64): f64 ! CssMathAstError {
    if (divisor == 0.0) return err.DivisionByZero;
    const r = dividend - std.math.floor(dividend / divisor) * divisor;
    return if (r == 0.0) 0.0 else r;
}

pub fn cssMathAstEvalRem(dividend: f64, divisor: f64): f64 ! CssMathAstError {
    if (divisor == 0.0) return err.DivisionByZero;
    const r = dividend - std.math.trunc(dividend / divisor) * divisor;
    return if (r == 0.0) 0.0 else r;
}

pub fn cssMathAstEvalSign(x: f64): f64 {
    if (std.math.isNan(x)) return x;
    if (x > 0.0) return 1.0;
    if (x < 0.0) return -1.0;
    return x;
}

pub fn cssMathAstEvalClamp(min_v: f64, val: f64, max_v: f64): f64 {
    if (std.math.isNan(min_v) || std.math.isNan(val) || std.math.isNan(max_v)) {
        return std.math.nan(f64);
    }
    const inner = if (val < max_v) val else max_v;
    return if (min_v > inner) min_v else inner;
}

