// Type definitions for CP

export fn lookupCatPage(hi: usize): usize;
export fn lookupCatValue(cp: u32): u8;
export fn lookupGpPage(hi: usize): usize;
export fn lookupGpValue(cp: u32): u8;
export enum MajorCategory {
    L,
    M,
    N,
    P,
    S,
    Z,
    C
}

export enum MinorCategory {
    Lu,
    Ll,
    Lt,
    Lm,
    Lo,
    Mn,
    Mc,
    Me,
    Nd,
    Nl,
    No,
    Pc,
    Pd,
    Ps,
    Pe,
    Pi,
    Pf,
    Po,
    Sm,
    Sc,
    Sk,
    So,
    Zs,
    Zl,
    Zp,
    Cc,
    Cf,
    Co,
    Cn
}

export fn getCategoryCode(cp: u32): u8;
export fn getMajorCategory(cp: u32): MajorCategory;
export fn getMinorCategory(cp: u32): MinorCategory;
export fn isLetter(cp: u32): bool;
export fn isLetterCased(cp: u32): bool;
export fn isLetterUppercase(cp: u32): bool;
export fn isLetterLowercase(cp: u32): bool;
export fn isLetterTitlecase(cp: u32): bool;
export fn isLetterModifier(cp: u32): bool;
export fn isLetterOther(cp: u32): bool;
export fn isMark(cp: u32): bool;
export fn isMarkNonspacing(cp: u32): bool;
export fn isMarkSpacing(cp: u32): bool;
export fn isMarkEnclosing(cp: u32): bool;
export fn isLetterOrMark(cp: u32): bool;
export fn isNumber(cp: u32): bool;
export fn isNumberDecimal(cp: u32): bool;
export fn isNumberLetter(cp: u32): bool;
export fn isNumberOther(cp: u32): bool;
export fn isPunctuation(cp: u32): bool;
export fn isPunctuationConnector(cp: u32): bool;
export fn isPunctuationDash(cp: u32): bool;
export fn isPunctuationOpen(cp: u32): bool;
export fn isPunctuationClose(cp: u32): bool;
export fn isPunctuationInitialQuote(cp: u32): bool;
export fn isPunctuationFinalQuote(cp: u32): bool;
export fn isPunctuationOther(cp: u32): bool;
export fn isSymbol(cp: u32): bool;
export fn isSymbolMath(cp: u32): bool;
export fn isSymbolCurrency(cp: u32): bool;
export fn isSymbolModifier(cp: u32): bool;
export fn isSymbolOther(cp: u32): bool;
export fn isSeparator(cp: u32): bool;
export fn isSeparatorSpace(cp: u32): bool;
export fn isSeparatorLine(cp: u32): bool;
export fn isSeparatorParagraph(cp: u32): bool;
export fn isOther(cp: u32): bool;
export fn isOtherControl(cp: u32): bool;
export fn isOtherFormat(cp: u32): bool;
export fn isOtherPrivateUse(cp: u32): bool;
export fn isOtherNotAssigned(cp: u32): bool;
export fn getGraphemeProperty(cp: u32): u8;
export enum ClusterMachineState {
    Start,
    Precore,
    CcsBase,
    CrLf,
    HangulSyllableL,
    HangulSyllableV,
    HangulSyllableT,
    CcsExtend,
    Flag,
    Emoji,
    EmojiZWJ,
    IndicClusterStart,
    EmojiIndic,
    EmojiZWJIndic,
    Other
}

export enum ClusterBreak {
    None,
    Before,
    After
}

export class ClusterMachine {
    state: ClusterMachineState,
    fn new(): ClusterMachine;
    fn findCluster(_: auto, c: u32): ClusterBreak;
    fn continueEmojiOrIndic(_: auto, prop: u8, base: u8): ClusterBreak;
    fn handleLinker(_: auto, prop: u8): ClusterBreak;
    fn firstCharacter(_: auto, c: u32): ClusterBreak;
}

export class DecodedUtf8 {
    cp: u32,
    byte_len: usize,
}

export fn decodeUtf8At(s: &[]u8, pos: usize): DecodedUtf8?;
export class Graphemes {
    input: &[]u8,
    pos: usize,
    fn new(input: &[]u8): Graphemes;
    fn isEmpty(): bool;
    fn remaining(): &[]u8;
    fn next(_: auto): (&[]u8)?;
}

export fn countGraphemes(input: &[]u8): usize;
export fn collectGraphemes(input: &[]u8): []&[]u8;
