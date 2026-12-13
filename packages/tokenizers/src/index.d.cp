// Type definitions for CP

export error TokErr { InvalidUtf8, InvalidVocab, InvalidMerges, MissingUnkToken, TokenNotFound, InvalidTemplate, InvalidRange, InvalidPadding, InvalidTruncation, InvalidJson, EmptyInput, OutOfBounds, OutOfMemory }

export class Offsets {
    start: usize,
    end: usize,
    fn init(start: usize, end: usize): Offsets;
    fn len(): usize;
    fn isEmpty(): bool;
    fn eql(other: Offsets): bool;
    fn shift(delta: usize): Offsets;
}

export class Token {
    id: u32,
    value: []u8,
    offsets: Offsets,
    fn init(id: u32, value: []u8, offsets: Offsets): Token;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !Token;
}

export class AddedToken {
    content: []u8,
    single_word: bool,
    lstrip: bool,
    rstrip: bool,
    normalized: bool,
    special: bool,
    fn init(alloc: std.mem.Allocator, content: string, special: bool): !AddedToken;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !AddedToken;
    fn withSingleWord(_: auto, v: bool): &mut AddedToken;
    fn withLstrip(_: auto, v: bool): &mut AddedToken;
    fn withRstrip(_: auto, v: bool): &mut AddedToken;
    fn withNormalized(_: auto, v: bool): &mut AddedToken;
}

export enum SplitDelimiterBehavior {
    Removed,
    Isolated,
    MergedWithPrevious,
    MergedWithNext,
    Contiguous
}

export enum OffsetReferential {
    Original,
    Normalized
}

export enum OffsetType {
    Byte,
    Char
}

export class DecodedChar {
    cp: u32,
    byte_len: usize,
}

export fn decodeUtf8Char(bytes: &[]u8): DecodedChar;
export fn encodeUtf8Char(cp: u32, out: &mut [4]u8): usize;
export fn utf8CharCount(s: &[]u8): usize;
export fn isWhitespaceCp(cp: u32): bool;
export fn isControlCp(cp: u32): bool;
export fn isAsciiPunctuation(cp: u32): bool;
export fn isPunctuationCp(cp: u32): bool;
export fn isDigitCp(cp: u32): bool;
export fn isAlnumCp(cp: u32): bool;
export fn isChineseCp(cp: u32): bool;
export fn isCombiningMarkCp(cp: u32): bool;
export fn toLowerCp(cp: u32): u32;
export fn toUpperCp(cp: u32): u32;
export fn stripAccentCp(cp: u32): u32;
export fn fnv1a64(data: &[]u8): u64;
export enum Script {
    Any,
    Adlam,
    Ahom,
    AnatolianHieroglyphs,
    Arabic,
    Armenian,
    Avestan,
    Balinese,
    Bamum,
    BassaVah,
    Batak,
    Bengali,
    Bhaiksuki,
    Bopomofo,
    Brahmi,
    Braille,
    Buginese,
    Buhid,
    CanadianAboriginal,
    Carian,
    CaucasianAlbanian,
    Chakma,
    Cham,
    Cherokee,
    Common,
    Coptic,
    Cuneiform,
    Cypriot,
    Cyrillic,
    Deseret,
    Devanagari,
    Duployan,
    EgyptianHieroglyphs,
    Elbasan,
    Ethiopic,
    Georgian,
    Glagolitic,
    Gothic,
    Grantha,
    Greek,
    Gujarati,
    Gurmukhi,
    Han,
    Hangul,
    Hanunoo,
    Hatran,
    Hebrew,
    Hiragana,
    ImperialAramaic,
    Inherited,
    InscriptionalPahlavi,
    InscriptionalParthian,
    Javanese,
    Kaithi,
    Kannada,
    Katakana,
    KayahLi,
    Kharoshthi,
    Khmer,
    Khojki,
    Khudawadi,
    Lao,
    Latin,
    Lepcha,
    Limbu,
    LinearA,
    LinearB,
    Lisu,
    Lycian,
    Lydian,
    Mahajani,
    Malayalam,
    Mandaic,
    Manichaean,
    Marchen,
    MeeteiMayek,
    MendeKikakui,
    MeroiticCursive,
    MeroiticHieroglyphs,
    Miao,
    Modi,
    Mongolian,
    Mro,
    Multani,
    Myanmar,
    Nabataean,
    NewTaiLue,
    Newa,
    Nko,
    Ogham,
    OlChiki,
    OldHungarian,
    OldItalic,
    OldNorthArabian,
    OldPermic,
    OldPersian,
    OldSouthArabian,
    OldTurkic,
    Oriya,
    Osage,
    Osmanya,
    PahawhHmong,
    Palmyrene,
    PauCinHau,
    PhagsPa,
    Phoenician,
    PsalterPahlavi,
    Rejang,
    Runic,
    Samaritan,
    Saurashtra,
    Sharada,
    Shavian,
    Siddham,
    SignWriting,
    Sinhala,
    SoraSompeng,
    Sundanese,
    SylotiNagri,
    Syriac,
    Tagalog,
    Tagbanwa,
    TaiLe,
    TaiTham,
    TaiViet,
    Takri,
    Tamil,
    Tangut,
    Telugu,
    Thaana,
    Thai,
    Tibetan,
    Tifinagh,
    Tirhuta,
    Ugaritic,
    Vai,
    WarangCiti,
    Yi
}

export class ScriptRange {
    start: u32,
    end: u32,
    script: Script,
}

export fn getScript(cp: u32): Script;
export fn fixedScript(cp: u32): Script;
export class CpPair {
    src: u32,
    dst: u32,
}

export class CpRange {
    start: u32,
    end: u32,
}

export fn unicodeToLowerFull(cp: u32): u32;
export fn unicodeStripAccentFull(cp: u32): u32;
export fn isUnicodePunctFull(cp: u32): bool;
export fn isUnicodeCombiningMarkFull(cp: u32): bool;
export fn isUnicodeLetter(cp: u32): bool;
export fn isUnicodeNumber(cp: u32): bool;
export fn isUnicodeSymbol(cp: u32): bool;
export fn unicodeToUpperFull(cp: u32): u32;
export fn nfkcMapSingle(cp: u32): u32;
export fn normalizeNfkcString(alloc: std.mem.Allocator, input: string): ![]u8;
export class Nfd2Entry {
    src: u32,
    first: u32,
    second: u32,
}

export fn lookupNfd2(cp: u32): Nfd2Entry?;
export fn decomposeHangul(cp: u32, out: &mut [3]u32): usize;
export fn decomposeNfdString(alloc: std.mem.Allocator, input: string): ![]u8;
export class NfkdMultiEntry {
    src: u32,
    len: u8,
    dst: [4]u32,
}

export fn lookupNfkdMulti(cp: u32): NfkdMultiEntry?;
export fn expandNfkdMultiString(alloc: std.mem.Allocator, input: string): ![]u8;
export class CccEntry {
    cp: u32,
    ccc: u8,
}

export fn canonicalCombiningClass(cp: u32): u8;
export fn isEastAsianWide(cp: u32): bool;
export fn canonicalOrderCodepoints(cps: []u32);
export class NfcPair {
    key: u64,
    composed: u32,
}

export fn lookupNfcCompose(first: u32, second: u32): u32?;
export fn normalizeNfcString(alloc: std.mem.Allocator, input: string): ![]u8;
export fn normalizeCjkCompat(cp: u32): u32;
export fn isSupplementaryLetter(cp: u32): bool;
export fn isSupplementarySymbol(cp: u32): bool;
export class NormalizedString {
    alloc: std.mem.Allocator,
    original: []u8,
    normalized: std.ArrayListUnmanaged(u8),
    alignments: std.ArrayListUnmanaged(Offsets),
    original_shift: usize,
    fn init(alloc: std.mem.Allocator, text: string): !NormalizedString;
    fn deinit(_: auto);
    fn clone(alloc: std.mem.Allocator): !NormalizedString;
    fn get(): string;
    fn getOriginal(): string;
    fn len(): usize;
    fn lenOriginal(): usize;
    fn isEmpty(): bool;
    fn convertOffsets(norm_range: Offsets): Offsets;
    fn originalOffsets(): Offsets;
    fn prepend(_: auto, prefix: string): !void;
    fn append(_: auto, suffix: string): !void;
    fn lowercase(_: auto): !void;
    fn uppercase(_: auto): !void;
    fn strip(_: auto, left: bool, right: bool): !void;
    fn stripAccents(_: auto): !void;
    fn cleanText(_: auto): !void;
    fn handleChineseChars(_: auto): !void;
    fn replaceLiteral(_: auto, pattern: string, replacement: string): !void;
    fn slice(alloc: std.mem.Allocator, start: usize, end: usize): !NormalizedString;
}

export enum PaddingDirection {
    Left,
    Right
}

export enum TruncationDirection {
    Left,
    Right
}

export class SequenceRange {
    seq_id: usize,
    start: usize,
    end: usize,
}

export class Encoding {
    alloc: std.mem.Allocator,
    ids: std.ArrayListUnmanaged(u32),
    type_ids: std.ArrayListUnmanaged(u32),
    tokens: std.ArrayListUnmanaged([]u8),
    words: std.ArrayListUnmanaged(u32?),
    offsets: std.ArrayListUnmanaged(Offsets),
    special_tokens_mask: std.ArrayListUnmanaged(u32),
    attention_mask: std.ArrayListUnmanaged(u32),
    overflowing: std.ArrayListUnmanaged(Encoding),
    sequence_ranges: std.ArrayListUnmanaged(SequenceRange),
    fn init(alloc: std.mem.Allocator): Encoding;
    fn withCapacity(alloc: std.mem.Allocator, cap: usize): !Encoding;
    fn deinit(_: auto);
    fn clone(alloc: std.mem.Allocator): !Encoding;
    fn len(): usize;
    fn isEmpty(): bool;
    fn getIds(): &[]u32;
    fn getTypeIds(): &[]u32;
    fn getTokens(): &[][]u8;
    fn getWordIds(): &[]u32?;
    fn getOffsets(): &[]Offsets;
    fn getSpecialTokensMask(): &[]u32;
    fn getAttentionMask(): &[]u32;
    fn push(_: auto, id: u32, token: string, offsets: Offsets, type_id: u32, word_id: u32?, is_special: bool, attention: u32): !void;
    fn setTypeIds(_: auto, type_id: u32);
    fn setSequenceId(_: auto, seq_id: usize): !void;
    fn nSequences(): usize;
    fn mergeWith(_: auto, other: &Encoding, growing_offsets: bool): !void;
    fn pad(_: auto, target_length: usize, pad_id: u32, pad_type_id: u32, pad_token: string, direction: PaddingDirection): !void;
    fn truncate(_: auto, max_len: usize, stride: usize, direction: TruncationDirection): !void;
    fn sliceEncoding(alloc: std.mem.Allocator, start: usize, end: usize): !Encoding;
    fn charToToken(pos: usize): usize?;
    fn tokenToChars(token_idx: usize): Offsets?;
    fn tokenToWord(token_idx: usize): u32?;
    fn wordToTokens(word_idx: u32): Offsets?;
    fn tokenToSequence(token_idx: usize): usize?;
}

export class BertNormalizer {
    clean_text: bool,
    handle_chinese_chars: bool,
    strip_accents: bool?,
    lowercase: bool,
    fn init(clean_text: bool, handle_chinese_chars: bool, strip_accents: bool?, lowercase: bool): BertNormalizer;
    fn default(): BertNormalizer;
    fn normalize(ns: &mut NormalizedString): !void;
}

export class LowercaseNormalizer {
    dummy: u8,
    fn normalize(ns: &mut NormalizedString): !void;
}

export class StripNormalizer {
    strip_left: bool,
    strip_right: bool,
    fn init(left: bool, right: bool): StripNormalizer;
    fn normalize(ns: &mut NormalizedString): !void;
}

export class StripAccentsNormalizer {
    dummy: u8,
    fn normalize(ns: &mut NormalizedString): !void;
}

export class ReplaceNormalizer {
    pattern: string,
    content: string,
    fn init(pattern: string, content: string): ReplaceNormalizer;
    fn normalize(ns: &mut NormalizedString): !void;
}

export class PrependNormalizer {
    prepend: string,
    fn init(prepend: string): PrependNormalizer;
    fn normalize(ns: &mut NormalizedString): !void;
}

export class NmtNormalizer {
    dummy: u8,
    fn normalize(ns: &mut NormalizedString): !void;
}

export enum UnicodeForm {
    NFC,
    NFD,
    NFKC,
    NFKD
}

export class UnicodeNormalizer {
    form: UnicodeForm,
    fn init(form: UnicodeForm): UnicodeNormalizer;
    fn normalize(ns: &mut NormalizedString): !void;
}

export enum NormalizerKind {
    None,
    Bert,
    Lowercase,
    Strip,
    StripAccents,
    Replace,
    Prepend,
    Nmt,
    Unicode
}

export class NormalizerStep {
    kind: NormalizerKind,
    bert: BertNormalizer,
    strip_cfg: StripNormalizer,
    replace_cfg: ReplaceNormalizer,
    prepend_cfg: PrependNormalizer,
    unicode_cfg: UnicodeNormalizer,
    fn fromBert(b: BertNormalizer): NormalizerStep;
    fn lowercase(): NormalizerStep;
    fn strip(left: bool, right: bool): NormalizerStep;
    fn stripAccents(): NormalizerStep;
    fn replace(pattern: string, content: string): NormalizerStep;
    fn prepend(prefix: string): NormalizerStep;
    fn nmt(): NormalizerStep;
    fn unicode(form: UnicodeForm): NormalizerStep;
    fn normalize(ns: &mut NormalizedString): !void;
}

export class SequenceNormalizer {
    alloc: std.mem.Allocator,
    steps: std.ArrayListUnmanaged(NormalizerStep),
    fn init(alloc: std.mem.Allocator): SequenceNormalizer;
    fn deinit(_: auto);
    fn add(_: auto, step: NormalizerStep): !void;
    fn normalize(ns: &mut NormalizedString): !void;
}

export class SplitPiece {
    normalized: NormalizedString,
    tokens: std.ArrayListUnmanaged(Token),
    is_special: bool,
    fn init(ns: NormalizedString): SplitPiece;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class PreTokenizedString {
    alloc: std.mem.Allocator,
    original: []u8,
    splits: std.ArrayListUnmanaged(SplitPiece),
    fn init(alloc: std.mem.Allocator, text: string): !PreTokenizedString;
    fn fromNormalized(alloc: std.mem.Allocator, ns: NormalizedString): !PreTokenizedString;
    fn deinit(_: auto);
    fn splitCount(): usize;
    fn getSplitText(idx: usize): string;
    fn getSplitOffsets(idx: usize): Offsets;
}

export fn byteToUnicodeCp(b: u8): u32;
export fn unicodeCpToByte(cp: u32): u8?;
export fn byteLevelEncode(alloc: std.mem.Allocator, raw: &[]u8): ![]u8;
export fn byteLevelDecode(alloc: std.mem.Allocator, text: string): ![]u8;
export fn preTokenizeWhitespaceSplit(pts: &mut PreTokenizedString): !void;
export fn preTokenizeWhitespace(pts: &mut PreTokenizedString): !void;
export fn preTokenizeBert(pts: &mut PreTokenizedString): !void;
export fn preTokenizePunctuation(pts: &mut PreTokenizedString): !void;
export fn preTokenizeDigits(pts: &mut PreTokenizedString, individual_digits: bool): !void;
export fn preTokenizeMetaspace(pts: &mut PreTokenizedString, add_prefix_space: bool): !void;
export fn preTokenizeByteLevel(pts: &mut PreTokenizedString, add_prefix_space: bool): !void;
export fn preTokenizeUnicodeScripts(pts: &mut PreTokenizedString): !void;
export fn preTokenizeFixedLength(pts: &mut PreTokenizedString, chunk_len: usize): !void;
export enum PreTokenizerKind {
    None,
    Whitespace,
    WhitespaceSplit,
    Bert,
    Punctuation,
    Digits,
    Metaspace,
    ByteLevel,
    UnicodeScripts,
    FixedLength
}

export class PreTokenizer {
    kind: PreTokenizerKind,
    add_prefix_space: bool,
    individual_digits: bool,
    fixed_length: usize,
    fn whitespace(): PreTokenizer;
    fn whitespaceSplit(): PreTokenizer;
    fn bert(): PreTokenizer;
    fn punctuation(): PreTokenizer;
    fn digits(individual: bool): PreTokenizer;
    fn metaspace(add_prefix_space: bool): PreTokenizer;
    fn byteLevel(add_prefix_space: bool): PreTokenizer;
    fn unicodeScripts(): PreTokenizer;
    fn fixedLength(len: usize): PreTokenizer;
    fn preTokenize(pts: &mut PreTokenizedString): !void;
}

export fn matchContractionLen(s: string): usize;
export class Gpt2RegexSplitter {
    max_digit_group: usize,
    case_insensitive_contractions: bool,
    fn gpt2(): Gpt2RegexSplitter;
    fn cl100k(): Gpt2RegexSplitter;
    fn splitText(alloc: std.mem.Allocator, text: string): ![]Offsets;
    fn preTokenize(pts: &mut PreTokenizedString): !void;
}

export class SplitPreTokenizer {
    pattern: string,
    behavior: SplitDelimiterBehavior,
    invert: bool,
    fn init(pattern: string, behavior: SplitDelimiterBehavior, invert: bool): SplitPreTokenizer;
    fn preTokenize(pts: &mut PreTokenizedString): !void;
}

export class CharDelimiterSplit {
    delimiter: u8,
    fn init(delimiter: u8): CharDelimiterSplit;
    fn preTokenize(pts: &mut PreTokenizedString): !void;
}

export class SequencePreTokenizer {
    alloc: std.mem.Allocator,
    steps: std.ArrayListUnmanaged(PreTokenizer),
    fn init(alloc: std.mem.Allocator): SequencePreTokenizer;
    fn deinit(_: auto);
    fn add(_: auto, pt: PreTokenizer): !void;
    fn preTokenize(pts: &mut PreTokenizedString): !void;
}

export class Symbol {
    c: u32,
    prev: i32,
    next: i32,
    len: usize,
    fn mergeWith(_: auto, other: &Symbol, new_c: u32);
}

export class MergeKey {
    a: u32,
    b: u32,
    fn pack(): u64;
}

export class MergeVal {
    rank: u32,
    new_id: u32,
}

export class BpeWord {
    alloc: std.mem.Allocator,
    symbols: std.ArrayListUnmanaged(Symbol),
    fn init(alloc: std.mem.Allocator): BpeWord;
    fn deinit(_: auto);
    fn add(_: auto, c: u32, byte_len: usize): !void;
    fn mergeAll(_: auto, merges: &std.AutoHashMapUnmanaged(u64, MergeVal));
}

export class BPE {
    alloc: std.mem.Allocator,
    vocab: std.StringHashMapUnmanaged(u32),
    vocab_r: std.AutoHashMapUnmanaged(u32, []u8),
    merges: std.AutoHashMapUnmanaged(u64, MergeVal),
    unk_token: ([]u8)?,
    continuing_subword_prefix: ([]u8)?,
    end_of_word_suffix: ([]u8)?,
    fuse_unk: bool,
    byte_fallback: bool,
    ignore_merges: bool,
    fn init(alloc: std.mem.Allocator): BPE;
    fn deinit(_: auto);
    fn addVocabToken(_: auto, token: string, id: u32): !void;
    fn addMerge(_: auto, a: string, b: string, rank: u32): !void;
    fn setUnkToken(_: auto, unk: string): !void;
    fn setEndOfWordSuffix(_: auto, suffix: string): !void;
    fn tokenToId(token: string): u32?;
    fn idToToken(id: u32): string?;
    fn getVocabSize(): usize;
    fn tokenize(alloc: std.mem.Allocator, sequence: string): ![]Token;
}

export class BpeTrainer {
    vocab_size: usize,
    min_frequency: u64,
    special_tokens: &[]string,
    end_of_word_suffix: string?,
    fn init(vocab_size: usize, min_frequency: u64): BpeTrainer;
    fn train(alloc: std.mem.Allocator, words: &[]string): !BPE;
}

export class WordPiece {
    alloc: std.mem.Allocator,
    vocab: std.StringHashMapUnmanaged(u32),
    vocab_r: std.AutoHashMapUnmanaged(u32, []u8),
    unk_token: []u8,
    continuing_subword_prefix: []u8,
    max_input_chars_per_word: usize,
    fn init(alloc: std.mem.Allocator): !WordPiece;
    fn deinit(_: auto);
    fn addVocabToken(_: auto, token: string, id: u32): !void;
    fn setUnkToken(_: auto, unk: string): !void;
    fn setContinuingSubwordPrefix(_: auto, prefix: string): !void;
    fn tokenToId(token: string): u32?;
    fn idToToken(id: u32): string?;
    fn getVocabSize(): usize;
    fn tokenize(alloc: std.mem.Allocator, sequence: string): ![]Token;
}

export class WordLevel {
    alloc: std.mem.Allocator,
    vocab: std.StringHashMapUnmanaged(u32),
    vocab_r: std.AutoHashMapUnmanaged(u32, []u8),
    unk_token: []u8,
    fn init(alloc: std.mem.Allocator): !WordLevel;
    fn deinit(_: auto);
    fn addVocabToken(_: auto, token: string, id: u32): !void;
    fn setUnkToken(_: auto, unk: string): !void;
    fn tokenToId(token: string): u32?;
    fn idToToken(id: u32): string?;
    fn getVocabSize(): usize;
    fn tokenize(alloc: std.mem.Allocator, sequence: string): ![]Token;
}

export class WordLevelTrainer {
    vocab_size: usize,
    min_frequency: u64,
    special_tokens: &[]string,
    fn init(vocab_size: usize, min_frequency: u64): WordLevelTrainer;
    fn train(alloc: std.mem.Allocator, words: &[]string): !WordLevel;
}

export class UnigramPiece {
    token: []u8,
    score: f64,
    id: u32,
}

export class LatticeNode {
    id: u32,
    node_id: usize,
    pos: usize,
    length: usize,
    score: f64,
    backtrace_score: f64,
    prev_node: usize?,
}

export class Lattice {
    alloc: std.mem.Allocator,
    sentence: &[]u8,
    nodes: std.ArrayListUnmanaged(LatticeNode),
    begin_nodes: std.ArrayListUnmanaged(std.ArrayListUnmanaged(usize)),
    end_nodes: std.ArrayListUnmanaged(std.ArrayListUnmanaged(usize)),
    bos_node_id: usize,
    eos_node_id: usize,
    fn init(alloc: std.mem.Allocator, sentence: &[]u8, bos_id: u32, eos_id: u32): !Lattice;
    fn deinit(_: auto);
    fn insert(_: auto, pos: usize, length: usize, score: f64, id: u32): !void;
    fn viterbi(_: auto, alloc: std.mem.Allocator): ![]LatticeNode;
    fn logSumExp(a: f64, b: f64): f64;
    fn forwardLogLikelihood(_: auto, alloc: std.mem.Allocator): !f64;
}

export class Unigram {
    alloc: std.mem.Allocator,
    pieces: std.ArrayListUnmanaged(UnigramPiece),
    token_to_ids: std.StringHashMapUnmanaged(u32),
    unk_id: u32?,
    min_score: f64,
    max_piece_len: usize,
    byte_fallback: bool,
    fn init(alloc: std.mem.Allocator): Unigram;
    fn deinit(_: auto);
    fn addPiece(_: auto, token: string, score: f64): !u32;
    fn setUnkId(_: auto, id: u32);
    fn tokenToId(token: string): u32?;
    fn idToToken(id: u32): string?;
    fn getVocabSize(): usize;
    fn populateLattice(lattice: &mut Lattice): !void;
    fn tokenize(alloc: std.mem.Allocator, sequence: string): ![]Token;
}

export class WordPieceTrainer {
    vocab_size: usize,
    min_frequency: u64,
    continuing_subword_prefix: string,
    special_tokens: &[]string,
    fn init(vocab_size: usize, min_frequency: u64): WordPieceTrainer;
    fn train(alloc: std.mem.Allocator, words: &[]string): !WordPiece;
}

export class UnigramTrainer {
    vocab_size: usize,
    shrinking_factor: f64,
    n_sub_iterations: usize,
    max_piece_length: usize,
    unk_token: string,
    fn init(vocab_size: usize): UnigramTrainer;
    fn train(alloc: std.mem.Allocator, sentences: &[]string): !Unigram;
}

export fn loadWordPieceVocabTxt(alloc: std.mem.Allocator, content: string): !WordPiece;
export fn saveWordPieceVocabTxt(alloc: std.mem.Allocator, wp: &WordPiece): ![]u8;
export fn loadBpeMergesTxt(bpe: &mut BPE, content: string): !usize;
export class AddedTokenEntry {
    id: u32,
    token: AddedToken,
}

export class AddedVocabulary {
    alloc: std.mem.Allocator,
    entries: std.ArrayListUnmanaged(AddedTokenEntry),
    content_to_id: std.StringHashMapUnmanaged(u32),
    id_to_idx: std.AutoHashMapUnmanaged(u32, usize),
    special_ids: std.AutoHashMapUnmanaged(u32, bool),
    fn init(alloc: std.mem.Allocator): AddedVocabulary;
    fn deinit(_: auto);
    fn len(): usize;
    fn addToken(_: auto, tok: AddedToken, assigned_id: u32): !bool;
    fn tokenToId(content: string): u32?;
    fn idToToken(id: u32): string?;
    fn isSpecialToken(id: u32): bool;
    fn extractAndSplit(alloc: std.mem.Allocator, text: string): !PreTokenizedString;
}

export class SpecialTokenRef {
    token: string,
    id: u32,
}

export class BertProcessing {
    sep: SpecialTokenRef,
    cls: SpecialTokenRef,
    fn init(sep: SpecialTokenRef, cls: SpecialTokenRef): BertProcessing;
    fn addedTokens(is_pair: bool): usize;
    fn process(alloc: std.mem.Allocator, encoding: &Encoding, pair_encoding: &Encoding?, add_special_tokens: bool): !Encoding;
}

export class RobertaProcessing {
    sep: SpecialTokenRef,
    cls: SpecialTokenRef,
    trim_offsets: bool,
    add_prefix_space: bool,
    fn init(sep: SpecialTokenRef, cls: SpecialTokenRef): RobertaProcessing;
    fn addedTokens(is_pair: bool): usize;
    fn process(alloc: std.mem.Allocator, encoding: &Encoding, pair_encoding: &Encoding?, add_special_tokens: bool): !Encoding;
}

export enum TemplatePieceKind {
    SequenceA,
    SequenceB,
    SpecialToken
}

export class TemplatePiece {
    kind: TemplatePieceKind,
    token_name: string,
    type_id: u32,
}

export class TemplateProcessing {
    alloc: std.mem.Allocator,
    single: std.ArrayListUnmanaged(TemplatePiece),
    pair: std.ArrayListUnmanaged(TemplatePiece),
    special_ids: std.StringHashMapUnmanaged(u32),
    fn init(alloc: std.mem.Allocator): TemplateProcessing;
    fn deinit(_: auto);
    fn addSpecialToken(_: auto, name: string, id: u32): !void;
    fn parseTemplate(alloc: std.mem.Allocator, tmpl: string, out: &mut std.ArrayListUnmanaged(TemplatePiece)): !void;
    fn setSingleTemplate(_: auto, tmpl: string): !void;
    fn setPairTemplate(_: auto, tmpl: string): !void;
    fn process(alloc: std.mem.Allocator, encoding: &Encoding, pair_encoding: &Encoding?, add_special_tokens: bool): !Encoding;
}

export fn decodeBpe(alloc: std.mem.Allocator, tokens: &[]&[]u8, suffix: string): ![]u8;
export fn decodeWordPiece(alloc: std.mem.Allocator, tokens: &[]&[]u8, prefix: string, cleanup: bool): ![]u8;
export fn cleanUpTokenization(alloc: std.mem.Allocator, text: string): ![]u8;
export fn decodeMetaspace(alloc: std.mem.Allocator, tokens: &[]&[]u8, add_prefix_space: bool): ![]u8;
export fn decodeByteLevel(alloc: std.mem.Allocator, tokens: &[]&[]u8): ![]u8;
export fn decodeByteFallback(alloc: std.mem.Allocator, tokens: &[]&[]u8): ![]u8;
export fn decodeCtc(alloc: std.mem.Allocator, tokens: &[]&[]u8, pad_token: string, word_delimiter_token: string, cleanup: bool): ![]u8;
export fn decodeFuse(alloc: std.mem.Allocator, tokens: &[]&[]u8): ![]u8;
export enum DecoderKind {
    None,
    Bpe,
    WordPiece,
    Metaspace,
    ByteLevel,
    ByteFallback,
    Ctc,
    Fuse
}

export class Decoder {
    kind: DecoderKind,
    suffix: string,
    prefix: string,
    add_prefix_space: bool,
    cleanup: bool,
    pad_token: string,
    word_delimiter_token: string,
    fn bpe(suffix: string): Decoder;
    fn wordPiece(prefix: string, cleanup: bool): Decoder;
    fn metaspace(add_prefix_space: bool): Decoder;
    fn byteLevel(): Decoder;
    fn byteFallback(): Decoder;
    fn ctc(pad_token: string, word_delim: string): Decoder;
    fn fuse(): Decoder;
    fn decode(alloc: std.mem.Allocator, tokens: &[]&[]u8): ![]u8;
}

export enum PaddingStrategyKind {
    BatchLongest,
    Fixed
}

export class PaddingParams {
    strategy: PaddingStrategyKind,
    fixed_length: usize,
    direction: PaddingDirection,
    pad_to_multiple_of: usize?,
    pad_id: u32,
    pad_type_id: u32,
    pad_token: string,
    fn default(): PaddingParams;
    fn fixed(len: usize, pad_id: u32, pad_token: string): PaddingParams;
}

export fn padEncodings(encodings: []Encoding, params: PaddingParams): !void;
export enum TruncationStrategy {
    LongestFirst,
    OnlyFirst,
    OnlySecond
}

export class TruncationParams {
    max_length: usize,
    strategy: TruncationStrategy,
    stride: usize,
    direction: TruncationDirection,
    fn init(max_length: usize): TruncationParams;
}

export fn truncateEncodings(encoding: &mut Encoding, pair_encoding: &mut Encoding?, params: TruncationParams): !void;
export enum ModelKind {
    Bpe,
    WordPiece,
    WordLevel,
    Unigram
}

export enum PostProcessorKind {
    None,
    Bert,
    Roberta,
    Template
}

export class Tokenizer {
    alloc: std.mem.Allocator,
    model_kind: ModelKind,
    bpe: BPE?,
    wordpiece: WordPiece?,
    wordlevel: WordLevel?,
    unigram: Unigram?,
    normalizer: SequenceNormalizer,
    pre_tokenizer: PreTokenizer,
    added_vocab: AddedVocabulary,
    post_processor_kind: PostProcessorKind,
    bert_proc: BertProcessing?,
    roberta_proc: RobertaProcessing?,
    template_proc: TemplateProcessing?,
    decoder: Decoder,
    padding: PaddingParams?,
    truncation: TruncationParams?,
    fn fromBpe(alloc: std.mem.Allocator, model: BPE): Tokenizer;
    fn fromWordPiece(alloc: std.mem.Allocator, model: WordPiece): Tokenizer;
    fn fromWordLevel(alloc: std.mem.Allocator, model: WordLevel): Tokenizer;
    fn fromUnigram(alloc: std.mem.Allocator, model: Unigram): Tokenizer;
    fn deinit(_: auto);
    fn addNormalizer(_: auto, step: NormalizerStep): !void;
    fn setPreTokenizer(_: auto, pt: PreTokenizer);
    fn setBertPostProcessor(_: auto, bp: BertProcessing);
    fn setRobertaPostProcessor(_: auto, rp: RobertaProcessing);
    fn setTemplatePostProcessor(_: auto, tp: TemplateProcessing);
    fn setDecoder(_: auto, dec_cfg: Decoder);
    fn withPadding(_: auto, params: PaddingParams?);
    fn withTruncation(_: auto, params: TruncationParams?);
    fn getBaseVocabSize(): usize;
    fn getVocabSize(with_added_tokens: bool): usize;
    fn tokenToId(token: string): u32?;
    fn idToToken(id: u32): string?;
    fn addSpecialTokens(_: auto, tokens: &[]string): !usize;
    fn tokenizePiece(alloc: std.mem.Allocator, piece: string): ![]Token;
    fn encodeSingleRaw(alloc: std.mem.Allocator, text: string, type_id: u32): !Encoding;
    fn encode(alloc: std.mem.Allocator, text: string, add_special_tokens: bool): !Encoding;
    fn encodePair(alloc: std.mem.Allocator, text_a: string, text_b: string?, add_special_tokens: bool): !Encoding;
    fn encodeBatch(alloc: std.mem.Allocator, texts: &[]string, add_special_tokens: bool): ![]Encoding;
    fn decode(alloc: std.mem.Allocator, ids: &[]u32, skip_special_tokens: bool): ![]u8;
}

export fn appendJsonString(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), s: string): !void;
export fn tokenizerToJson(alloc: std.mem.Allocator, tok: &Tokenizer): ![]u8;
export class StreamingDecoder {
    alloc: std.mem.Allocator,
    pending_bytes: std.ArrayListUnmanaged(u8),
    emitted_tokens: usize,
    fn init(alloc: std.mem.Allocator): StreamingDecoder;
    fn deinit(_: auto);
    fn step(_: auto, alloc: std.mem.Allocator, token_bytes: &[]u8): ![]u8;
    fn flush(_: auto, alloc: std.mem.Allocator): ![]u8;
}

export fn convertByteOffsetsToCharOffsets(alloc: std.mem.Allocator, original: string, byte_offsets: &[]Offsets): ![]Offsets;
export class TokenCacheEntry {
    occupied: bool,
    key_hash: u64,
    key: []u8,
    ids: []u32,
}

export class TokenCache {
    alloc: std.mem.Allocator,
    entries: []TokenCacheEntry,
    mask: usize,
    hits: u64,
    misses: u64,
    fn init(alloc: std.mem.Allocator, capacity_pow2: usize): !TokenCache;
    fn deinit(_: auto);
    fn get(_: auto, key: string): (&[]u32)?;
    fn put(_: auto, key: string, ids: &[]u32): !void;
}

export class TrieEdge {
    byte: u8,
    child: usize,
}

export class TrieNode {
    edges: std.ArrayListUnmanaged(TrieEdge),
    value: u32?,
    score: f64,
    fn init(): TrieNode;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn findChild(b: u8): usize?;
}

export class PrefixMatch {
    length: usize,
    value: u32,
    score: f64,
}

export class PrefixTrie {
    alloc: std.mem.Allocator,
    nodes: std.ArrayListUnmanaged(TrieNode),
    entry_count: usize,
    fn init(alloc: std.mem.Allocator): !PrefixTrie;
    fn deinit(_: auto);
    fn len(): usize;
    fn insert(_: auto, key: &[]u8, value: u32, score: f64): !void;
    fn exactMatch(key: &[]u8): u32?;
    fn commonPrefixSearch(alloc: std.mem.Allocator, input: &[]u8): ![]PrefixMatch;
    fn longestPrefixMatch(input: &[]u8): PrefixMatch?;
}

export class PrecompiledCharsmap {
    alloc: std.mem.Allocator,
    trie: PrefixTrie,
    replacements: std.ArrayListUnmanaged([]u8),
    fn init(alloc: std.mem.Allocator): !PrecompiledCharsmap;
    fn deinit(_: auto);
    fn addRule(_: auto, src: string, dst: string): !void;
    fn transform(alloc: std.mem.Allocator, input: string): ![]u8;
}

export class HeapPairItem {
    count: u64,
    pair_key: u64,
}

export class PairMaxHeap {
    alloc: std.mem.Allocator,
    items: std.ArrayListUnmanaged(HeapPairItem),
    fn init(alloc: std.mem.Allocator): PairMaxHeap;
    fn deinit(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn greater(a: HeapPairItem, b: HeapPairItem): bool;
    fn push(_: auto, item: HeapPairItem): !void;
    fn pop(_: auto): HeapPairItem?;
}

export class BpeParityTrainer {
    vocab_size: usize,
    min_frequency: u64,
    limit_alphabet: usize?,
    special_tokens: &[]string,
    initial_alphabet: &[]string,
    fn init(vocab_size: usize, min_frequency: u64): BpeParityTrainer;
    fn train(alloc: std.mem.Allocator, words: &[]string): !BPE;
}

export fn formatChatMlTurn(alloc: std.mem.Allocator, role: string, content: string): ![]u8;
export fn clipToTokenBudget(alloc: std.mem.Allocator, tok: &Tokenizer, text: string, max_tokens: usize): ![]u8;
export fn isUnicodeFormatChar(cp: u32): bool;
export fn isUnicodeSeparator(cp: u32): bool;
export fn lookupCompatSingle(cp: u32): u32;
