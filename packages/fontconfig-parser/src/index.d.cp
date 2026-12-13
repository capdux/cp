// Type definitions for CP

export enum ParseErrorKind {
    None,
    Xml,
    NoFontconfig,
    InvalidFormat,
    IoError,
    ParseEnumError,
    ParseIntError,
    ParseFloatError,
    ParseBoolError,
    OutOfMemory
}

export class ParseError {
    kind: ParseErrorKind,
    type_name: &[]u8,
    detail: &[]u8,
    fn ok(): ParseError;
    fn xml(detail: &[]u8): ParseError;
    fn noFontconfig(): ParseError;
    fn invalidFormat(msg: &[]u8): ParseError;
    fn ioError(msg: &[]u8): ParseError;
    fn parseEnum(ty: &[]u8, val: &[]u8): ParseError;
    fn parseInt(val: &[]u8): ParseError;
    fn parseFloat(val: &[]u8): ParseError;
    fn parseBool(val: &[]u8): ParseError;
    fn outOfMemory(): ParseError;
    fn isOk(): bool;
    fn formatMessage(out: []u8): &[]u8;
}

export enum Constant {
    Thin,
    Extralight,
    Ultralight,
    Light,
    Demilight,
    Semilight,
    Book,
    Regular,
    Normal,
    Medium,
    Demibold,
    Semibold,
    Bold,
    Extrabold,
    Black,
    Heavy,
    Roman,
    Italic,
    Oblique,
    Ultracondensed,
    Extracondensed,
    Condensed,
    Semicondensed,
    Semiexpanded,
    Expanded,
    Extraexpanded,
    Ultraexpanded,
    Proportional,
    Dual,
    Mono,
    Charcell,
    Unknown,
    Rgb,
    Bgr,
    Vrgb,
    Vbgr,
    None,
    Lcdnone,
    Lcddefault,
    Lcdlight,
    Lcdlegacy,
    Hintnone,
    Hintslight,
    Hintmedium,
    Hintfull
}

export enum PropertyKindTag {
    Family,
    FamilyLang,
    Style,
    StyleLang,
    FullName,
    FullNameLang,
    Slant,
    Weight,
    Size,
    Width,
    Aspect,
    PixelSize,
    Spacing,
    Foundry,
    Antialias,
    Hinting,
    HintStyle,
    VerticalLayout,
    AutoHint,
    GlobalAdvance,
    File,
    Index,
    Rasterizer,
    Outline,
    Scalable,
    Color,
    Scale,
    Dpi,
    Rgba,
    Lcdfilter,
    Minspace,
    Charset,
    Lang,
    Fontversion,
    Capability,
    Fontformat,
    Embolden,
    Embeddedbitmap,
    Decorative,
    Fontfeatures,
    Namelang,
    Prgname,
    Postscriptname,
    Fonthashint,
    Order,
    Matrix,
    PixelSizeFixupFactor,
    ScalingNotNeeded,
    Dynamic
}

export class PropertyKind {
    tag: PropertyKindTag,
    dynamic_name: &[]u8,
    fn default(): PropertyKind;
    fn fromTag(t: PropertyKindTag): PropertyKind;
    fn dynamic(name: &[]u8): PropertyKind;
    fn fromStr(s: &[]u8): PropertyKind;
    fn asStr(): &[]u8;
    fn eq(other: PropertyKind): bool;
}

export enum IntOrRangeKind {
    Int,
    Range
}

export class IntOrRange {
    kind: IntOrRangeKind,
    start: u32,
    end: u32,
    fn single(v: u32): IntOrRange;
    fn range(lo: u32, hi: u32): IntOrRange;
    fn eq(other: IntOrRange): bool;
}

export enum ListOp {
    Times,
    Divide,
    Or,
    And,
    Plus,
    Minus
}

export enum UnaryOp {
    Not,
    Cecil,
    Floor,
    Round,
    Trunc
}

export enum BinaryOp {
    Eq,
    NotEq,
    Less,
    LessEq,
    More,
    MoreEq,
    Contains,
    NotContains
}

export enum TernaryOp {
    If
}

export enum PropertyTarget {
    Default,
    Font,
    Pattern
}

export enum ValueKind {
    Int,
    Double,
    String,
    Constant,
    Bool,
    Range,
    LangSet,
    CharSet,
    Property
}

export class Value {
    kind: ValueKind,
    int_val: u32,
    double_val: f64,
    str_val: &[]u8,
    const_val: Constant,
    bool_val: bool,
    range_start: u32,
    range_end: u32,
    charset_val: &[]IntOrRange,
    prop_target: PropertyTarget,
    prop_kind: PropertyKind,
    fn fromInt(v: u32): Value;
    fn fromDouble(v: f64): Value;
    fn fromString(s: &[]u8): Value;
    fn fromConstant(c: Constant): Value;
    fn fromBool(b: bool): Value;
    fn fromRange(lo: u32, hi: u32): Value;
    fn fromLangSet(s: &[]u8): Value;
    fn fromCharSet(cs: &[]IntOrRange): Value;
    fn fromProperty(target: PropertyTarget, pk: PropertyKind): Value;
}

export enum ExpressionKind {
    Simple,
    Unary,
    Binary,
    Ternary,
    List,
    Matrix
}

export class Expression {
    kind: ExpressionKind,
    value: Value,
    unary_op: UnaryOp,
    binary_op: BinaryOp,
    ternary_op: TernaryOp,
    list_op: ListOp,
    children: &[]Expression,
    fn simple(v: Value): Expression;
    fn unary(op: UnaryOp, args: &[]Expression): Expression;
    fn binary(op: BinaryOp, args: &[]Expression): Expression;
    fn ternary(op: TernaryOp, args: &[]Expression): Expression;
    fn list(op: ListOp, args: &[]Expression): Expression;
    fn matrix(args: &[]Expression): Expression;
}

export class Property {
    kind: PropertyKind,
    expr: Expression,
    fn default(): Property;
    fn make(kind: PropertyKind, expr: Expression): Property;
}

export class Alias {
    alias: &[]u8,
    prefer: &[]&[]u8,
    accept: &[]&[]u8,
    default_families: &[]&[]u8,
}

export class Config {
    rescans: &[]u32,
    blanks: &[]IntOrRange,
}

export enum DirPrefix {
    Default,
    Cwd,
    Xdg,
    Relative
}

export enum PrefixBehavior {
    Config,
    Cwd,
    Xdg,
    Relative
}

export class Dir {
    prefix: DirPrefix,
    salt: &[]u8,
    path: &[]u8,
    fn calculatePath(alloc: std.mem.Allocator, config_file_path: &[]u8): !&[]u8;
}

export class CacheDir {
    prefix: DirPrefix,
    path: &[]u8,
    fn calculatePath(alloc: std.mem.Allocator, config_file_path: &[]u8): !&[]u8;
}

export class Include {
    prefix: DirPrefix,
    ignore_missing: bool,
    path: &[]u8,
    fn calculatePath(alloc: std.mem.Allocator, config_file_path: &[]u8): !&[]u8;
}

export class RemapDir {
    prefix: DirPrefix,
    as_path: &[]u8,
    salt: &[]u8,
    path: &[]u8,
    fn calculatePath(alloc: std.mem.Allocator, config_file_path: &[]u8): !&[]u8;
}

export class DirData {
    path: &[]u8,
    salt: &[]u8,
}

export class RemapDirData {
    path: &[]u8,
    salt: &[]u8,
    as_path: &[]u8,
}

export enum FontMatchKind {
    Pattern,
    Glob
}

export class FontMatch {
    kind: FontMatchKind,
    pattern: &[]Property,
    glob: &[]u8,
}

export class SelectFont {
    accepts: &[]FontMatch,
    rejects: &[]FontMatch,
}

export enum MatchTarget {
    Pattern,
    Font,
    Scan
}

export enum TestTarget {
    Default,
    Pattern,
    Font,
    Scan
}

export enum TestCompare {
    Eq,
    NotEq,
    Less,
    LessEq,
    More,
    MoreEq,
    Contains,
    NotContains
}

export enum TestQual {
    Any,
    All
}

export class TestRule {
    qual: TestQual,
    target: TestTarget,
    compare: TestCompare,
    value: Property,
}

export enum EditBinding {
    Strong,
    Weak,
    Same
}

export enum EditMode {
    Assign,
    AssignReplace,
    Prepend,
    PrependFirst,
    Append,
    AppendLast,
    Delete,
    DeleteAll
}

export class EditRule {
    mode: EditMode,
    binding: EditBinding,
    value: Property,
}

export class MatchRule {
    target: MatchTarget,
    tests: &[]TestRule,
    edits: &[]EditRule,
}

export enum ConfigPartKind {
    Description,
    SelectFont,
    Dir,
    CacheDir,
    Include,
    Match,
    Config,
    Alias,
    RemapDir,
    ResetDirs
}

export class ConfigPart {
    kind: ConfigPartKind,
    description: &[]u8,
    select_font: SelectFont,
    dir: Dir,
    cache_dir: CacheDir,
    include: Include,
    match_rule: MatchRule,
    config: Config,
    alias: Alias,
    remap_dir: RemapDir,
}

export class ParsePartsResult {
    ok: bool,
    err: ParseError,
    parts: &[]ConfigPart,
    arena: (&mut std.heap.ArenaAllocator)?,
    parent_alloc: std.mem.Allocator?,
    fn deinit(_: auto);
}

export fn parseConfigParts(parent_alloc: std.mem.Allocator, xml_str: &[]u8): ParsePartsResult;
export class FontConfig {
    select_fonts: std.ArrayList(SelectFont),
    dirs: std.ArrayList(DirData),
    cache_dirs: std.ArrayList([]const u8),
    remap_dirs: std.ArrayList(RemapDirData),
    matches: std.ArrayList(MatchRule),
    rescans: std.ArrayList(u32),
    blanks: std.ArrayList(IntOrRange),
    aliases: std.ArrayList(Alias),
    arena: (&mut std.heap.ArenaAllocator)?,
    parent_alloc: std.mem.Allocator?,
    fn init(parent_alloc: std.mem.Allocator): !FontConfig;
    fn deinit(_: auto);
    fn mergeXmlString(_: auto, xml_str: &[]u8, config_path: &[]u8): ParseError;
    fn applyPart(_: auto, alloc: std.mem.Allocator, part: ConfigPart, config_path: &[]u8): !void;
}

