// packages/wezterm-bidi/src/bidi_class.cp
// Unicode UAX #9 BidiClass enum and classification helpers

pub enum BidiClass {
    ArabicLetter,
    ArabicNumber,
    BoundaryNeutral,
    CommonSeparator,
    EuropeanNumber,
    EuropeanSeparator,
    EuropeanTerminator,
    FirstStrongIsolate,
    LeftToRight,
    LeftToRightEmbedding,
    LeftToRightIsolate,
    LeftToRightOverride,
    NonspacingMark,
    OtherNeutral,
    ParagraphSeparator,
    PopDirectionalFormat,
    PopDirectionalIsolate,
    RightToLeft,
    RightToLeftEmbedding,
    RightToLeftIsolate,
    RightToLeftOverride,
    SegmentSeparator,
    WhiteSpace,

    fn eql(other: BidiClass): bool {
        return @intFromEnum(_) == @intFromEnum(other);
    }

    /// Returns true if this class is an isolate initiator (LRI, RLI, FSI).
    fn isIsolateInitiator(): bool {
        return switch (_) {
            BidiClass.LeftToRightIsolate, BidiClass.RightToLeftIsolate, BidiClass.FirstStrongIsolate => true,
            else => false,
        };
    }

    /// Returns true if this class is removed by UAX #9 Rule X9.
    fn isRemovedByX9(): bool {
        return switch (_) {
            BidiClass.LeftToRightEmbedding,
            BidiClass.RightToLeftEmbedding,
            BidiClass.LeftToRightOverride,
            BidiClass.RightToLeftOverride,
            BidiClass.PopDirectionalFormat,
            BidiClass.BoundaryNeutral => true,
            else => false,
        };
    }

    /// Returns true if this class is reset to paragraph level by UAX #9 Rule L1.
    fn isResetOnL1(): bool {
        return switch (_) {
            BidiClass.WhiteSpace,
            BidiClass.FirstStrongIsolate,
            BidiClass.LeftToRightIsolate,
            BidiClass.RightToLeftIsolate,
            BidiClass.PopDirectionalIsolate => true,
            else => false,
        };
    }

    /// Returns true if this class is a strong type (L, R, AL).
    fn isStrong(): bool {
        return switch (_) {
            BidiClass.LeftToRight, BidiClass.RightToLeft, BidiClass.ArabicLetter => true,
            else => false,
        };
    }

    /// Returns true if this class is a neutral or isolate type (B, S, WS, ON, FSI, LRI, RLI, PDI).
    fn isNeutralOrIsolate(): bool {
        return switch (_) {
            BidiClass.ParagraphSeparator,
            BidiClass.SegmentSeparator,
            BidiClass.WhiteSpace,
            BidiClass.OtherNeutral,
            BidiClass.FirstStrongIsolate,
            BidiClass.LeftToRightIsolate,
            BidiClass.RightToLeftIsolate,
            BidiClass.PopDirectionalIsolate => true,
            else => false,
        };
    }

    /// Returns true if this class is treated as strong R in N0/N1/N2 (R, AL, EN, AN).
    fn isStrongForN0(): bool {
        return switch (_) {
            BidiClass.LeftToRight,
            BidiClass.RightToLeft,
            BidiClass.ArabicLetter,
            BidiClass.EuropeanNumber,
            BidiClass.ArabicNumber => true,
            else => false,
        };
    }

    /// Maps a BidiClass to its short UAX #9 two/three-letter abbreviation.
    fn shortName(): string {
        return switch (_) {
            BidiClass.ArabicLetter => "AL",
            BidiClass.ArabicNumber => "AN",
            BidiClass.BoundaryNeutral => "BN",
            BidiClass.CommonSeparator => "CS",
            BidiClass.EuropeanNumber => "EN",
            BidiClass.EuropeanSeparator => "ES",
            BidiClass.EuropeanTerminator => "ET",
            BidiClass.FirstStrongIsolate => "FSI",
            BidiClass.LeftToRight => "L",
            BidiClass.LeftToRightEmbedding => "LRE",
            BidiClass.LeftToRightIsolate => "LRI",
            BidiClass.LeftToRightOverride => "LRO",
            BidiClass.NonspacingMark => "NSM",
            BidiClass.OtherNeutral => "ON",
            BidiClass.ParagraphSeparator => "B",
            BidiClass.PopDirectionalFormat => "PDF",
            BidiClass.PopDirectionalIsolate => "PDI",
            BidiClass.RightToLeft => "R",
            BidiClass.RightToLeftEmbedding => "RLE",
            BidiClass.RightToLeftIsolate => "RLI",
            BidiClass.RightToLeftOverride => "RLO",
            BidiClass.SegmentSeparator => "S",
            BidiClass.WhiteSpace => "WS",
        };
    }
}

pub struct BidiClassRange {
    start: u32,
    end: u32,
    class: BidiClass,
}
