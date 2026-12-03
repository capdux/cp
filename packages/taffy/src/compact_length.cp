// Source: 1:1 port from vendor/taffy/src/style/compact_length.rs
// A 64-bit tagged representation of CSS lengths, percentages, keywords, fr units, and calc() handles.
//
// A tagged-pointer abstraction that allows size styles in Taffy to be represented
// in just 64 bits. Wrapped by types in the `super::dimension` and `super::grid` modules.

import { Dimension, LengthPercentage, LengthPercentageAuto } from "./style.cp";

pub type CalcResolverFn = *const fn (u64, f32): f32;

/// A representation of a CSS sizing value as a compact 64-bit tagged word.
///
/// Layout on 64-bit targets:
/// - Non-pointer variants: high 32 bits store `f32` bit pattern; low 8 bits store tag.
/// - Pointer (`calc()`) variants: 8-byte aligned address with low 3 bits storing calc tag.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct CompactLength {
    data: u64 = 0b0000_0011;

    /// The low byte (8 bits) mask for general tags.
    static const TAG_MASK: u64 = 0b1111_1111;
    /// The low 3 bits mask for pointer (`calc()`) tags.
    static const CALC_TAG_MASK: u64 = 0b0000_0111;

    /// Bit 0: set for every variant that is not a `calc()` pointer.
    static const NON_POINTER_BIT: u64 = 0b0000_0001;
    /// Bit 1: set for every variant that is not a plain length, percentage, or plain `calc()`.
    static const KEYWORD_BIT: u64 = 0b0000_0010;
    /// Bit 2: set for every variant whose resolved value depends on a percentage basis (including `calc()`).
    static const PERCENTAGE_BIT: u64 = 0b0000_0100;
    /// Bit 3: set (with KEYWORD_BIT) for CSS sizing keywords (`min-content`, `max-content`, `fit-content`, `stretch`).
    static const SIZING_KEYWORD_BIT: u64 = 0b0000_1000;

    /// Tag indicating a plain `calc()` pointer value.
    static const CALC_TAG: u64 = 0b0000_0100;
    /// Tag indicating a `fit-content(calc())` pointer value.
    static const FIT_CONTENT_CALC_TAG: u64 = 0b0000_0110;
    /// Tag indicating an absolute length value (px).
    static const LENGTH_TAG: u64 = 0b0000_0001;
    /// Tag indicating a percentage value in [0.0, 1.0].
    static const PERCENT_TAG: u64 = 0b0000_0101;
    /// Tag indicating `auto`.
    static const AUTO_TAG: u64 = 0b0000_0011;
    /// Tag indicating a CSS Grid `fr` fraction value.
    static const FR_TAG: u64 = 0b0001_0011;
    /// Tag indicating the `content` keyword (`flex-basis: content`).
    static const CONTENT_TAG: u64 = 0b0010_0011;
    /// Tag indicating `min-content`.
    static const MIN_CONTENT_TAG: u64 = 0b0000_1011;
    /// Tag indicating `max-content`.
    static const MAX_CONTENT_TAG: u64 = 0b0001_1011;
    /// Tag indicating `fit-content(<length>)`.
    static const FIT_CONTENT_PX_TAG: u64 = 0b0010_1011;
    /// Tag indicating plain `fit-content` keyword (no limit).
    static const FIT_CONTENT_KEYWORD_TAG: u64 = 0b0011_1011;
    /// Tag indicating `stretch` keyword.
    static const STRETCH_TAG: u64 = 0b0100_1011;
    /// Tag indicating `fit-content(<percentage>)`.
    static const FIT_CONTENT_PERCENT_TAG: u64 = 0b0000_1111;

    static fn fromVal(val: f32, tag_bits: u64): CompactLength {
        const bits = @as(u32, @bitCast(val));
        const packed_word: u64 = ((bits as u64) << 32) | (tag_bits & CompactLength.TAG_MASK);
        return CompactLength{ data: packed_word };
    }

    static fn fromTag(tag_bits: u64): CompactLength {
        return CompactLength{ data: tag_bits & CompactLength.TAG_MASK };
    }

    static fn fromPtr(ptr_addr: u64, tag_bits: u64): CompactLength {
        const aligned = ptr_addr - (ptr_addr & CompactLength.CALC_TAG_MASK);
        return CompactLength{ data: aligned | (tag_bits & CompactLength.CALC_TAG_MASK) };
    }

    // ========================================================================
    // Constructors
    // ========================================================================

    /// Zero length (`0px`).
    static fn zero(): CompactLength {
        return CompactLength.fromVal(0.0, CompactLength.LENGTH_TAG);
    }

    /// Absolute length in abstract units (e.g. px).
    static fn length(val: f32): CompactLength {
        return CompactLength.fromVal(val, CompactLength.LENGTH_TAG);
    }

    /// Percentage relative to containing block size in range [0.0, 1.0].
    static fn percent(val: f32): CompactLength {
        return CompactLength.fromVal(val, CompactLength.PERCENT_TAG);
    }

    /// Automatic size (`auto`).
    static fn auto(): CompactLength {
        return CompactLength.fromTag(CompactLength.AUTO_TAG);
    }

    /// Intrinsic `min-content` size.
    static fn minContent(): CompactLength {
        return CompactLength.fromTag(CompactLength.MIN_CONTENT_TAG);
    }

    /// Intrinsic `max-content` size.
    static fn maxContent(): CompactLength {
        return CompactLength.fromTag(CompactLength.MAX_CONTENT_TAG);
    }

    /// `fit-content(<length>)` size.
    static fn fitContentPx(limit: f32): CompactLength {
        return CompactLength.fromVal(limit, CompactLength.FIT_CONTENT_PX_TAG);
    }

    /// `fit-content(<percentage>)` size.
    static fn fitContentPercent(limit: f32): CompactLength {
        return CompactLength.fromVal(limit, CompactLength.FIT_CONTENT_PERCENT_TAG);
    }

    /// Plain `fit-content` keyword (no explicit limit).
    static fn fitContentKeyword(): CompactLength {
        return CompactLength.fromTag(CompactLength.FIT_CONTENT_KEYWORD_TAG);
    }

    /// `fit-content(calc(...))` handle (requires 8-byte aligned non-zero address).
    static fn fitContentCalc(ptr_addr: u64): CompactLength {
        return CompactLength.fromPtr(ptr_addr, CompactLength.FIT_CONTENT_CALC_TAG);
    }

    /// Construct `fit-content(...)` from a `LengthPercentage`.
    static fn fitContent(lp: LengthPercentage): CompactLength {
        if (lp.kind == .Percent) {
            return CompactLength.fitContentPercent(lp.value);
        }
        return CompactLength.fitContentPx(lp.value);
    }

    /// `stretch` sizing keyword.
    static fn stretch(): CompactLength {
        return CompactLength.fromTag(CompactLength.STRETCH_TAG);
    }

    /// `content` sizing keyword (`flex-basis: content`).
    static fn content(): CompactLength {
        return CompactLength.fromTag(CompactLength.CONTENT_TAG);
    }

    /// CSS Grid fractional unit (`fr`).
    static fn fr(val: f32): CompactLength {
        return CompactLength.fromVal(val, CompactLength.FR_TAG);
    }

    /// Plain `calc()` opaque pointer/handle (requires 8-byte aligned non-zero address).
    static fn calc(ptr_addr: u64): CompactLength {
        return CompactLength.fromPtr(ptr_addr, CompactLength.CALC_TAG);
    }

    /// Deserialize from rotated 64-bit representation (returns null if invalid/calc tag).
    static fn fromSerialized(bits: u64): CompactLength? {
        const unrotated: u64 = (bits >> 32) | (bits << 32);
        const out = CompactLength{ data: unrotated };
        const t = out.tag();
        if (
            t == CompactLength.LENGTH_TAG ||
            t == CompactLength.PERCENT_TAG ||
            t == CompactLength.AUTO_TAG ||
            t == CompactLength.MIN_CONTENT_TAG ||
            t == CompactLength.MAX_CONTENT_TAG ||
            t == CompactLength.FIT_CONTENT_KEYWORD_TAG ||
            t == CompactLength.FIT_CONTENT_PX_TAG ||
            t == CompactLength.FIT_CONTENT_PERCENT_TAG ||
            t == CompactLength.STRETCH_TAG ||
            t == CompactLength.CONTENT_TAG ||
            t == CompactLength.FR_TAG
        ) {
            return out;
        }
        return null;
    }

    // ========================================================================
    // Accessors
    // ========================================================================

    /// Get the primary 8-bit tag.
    fn tag(): u64 {
        return _.data & CompactLength.TAG_MASK;
    }

    /// Get the low 3-bit calc tag.
    fn calcTag(): u64 {
        return _.data & CompactLength.CALC_TAG_MASK;
    }

    /// Get the numeric `f32` payload (valid for length, percent, fr, fit-content px/percent).
    fn value(): f32 {
        const bits: u32 = ((_.data >> 32) & 0xFFFF_FFFF) as u32;
        return @as(f32, @bitCast(bits));
    }

    /// Get the 8-byte aligned `calc()` pointer/handle with tag bits cleared.
    fn calcValue(): u64 {
        return _.data - (_.data & CompactLength.CALC_TAG_MASK);
    }

    /// Get the serialized 64-bit representation (32-bit rotated, matching upstream Taffy).
    fn serialized(): u64 {
        return (_.data << 32) | (_.data >> 32);
    }

    /// Exact bitwise equality.
    fn eql(other: CompactLength): bool {
        return _.data == other.data;
    }

    // ========================================================================
    // Predicates
    // ========================================================================

    /// Returns true if the value is `0px`.
    fn isZero(): bool {
        return _.data == CompactLength.zero().data;
    }

    /// Returns true if the value is `auto`.
    fn isAuto(): bool {
        return _.tag() == CompactLength.AUTO_TAG;
    }

    /// Returns true if the value is an absolute length.
    fn isLength(): bool {
        return _.tag() == CompactLength.LENGTH_TAG;
    }

    /// Returns true if the value is a percentage.
    fn isPercent(): bool {
        return _.tag() == CompactLength.PERCENT_TAG;
    }

    /// Returns true if the value is the `content` keyword.
    fn isContent(): bool {
        return _.tag() == CompactLength.CONTENT_TAG;
    }

    /// Returns true if the value is `min-content`.
    fn isMinContent(): bool {
        return _.tag() == CompactLength.MIN_CONTENT_TAG;
    }

    /// Returns true if the value is `max-content`.
    fn isMaxContent(): bool {
        return _.tag() == CompactLength.MAX_CONTENT_TAG;
    }

    /// Returns true if the value is `fit-content(<length>)`.
    fn isFitContentPx(): bool {
        return _.tag() == CompactLength.FIT_CONTENT_PX_TAG;
    }

    /// Returns true if the value is `fit-content(<percentage>)`.
    fn isFitContentPercent(): bool {
        return _.tag() == CompactLength.FIT_CONTENT_PERCENT_TAG;
    }

    /// Returns true if the value is plain `fit-content` keyword.
    fn isFitContentKeyword(): bool {
        return _.tag() == CompactLength.FIT_CONTENT_KEYWORD_TAG;
    }

    /// Returns true if the value is `fit-content(calc(...))`.
    fn isFitContentCalc(): bool {
        return (_.tag() & (CompactLength.NON_POINTER_BIT | CompactLength.KEYWORD_BIT)) == CompactLength.KEYWORD_BIT;
    }

    /// Returns true if the value is a `fit-content(...)` function with px, percent, or calc limit.
    fn isFitContent(): bool {
        const t = _.tag();
        return t == CompactLength.FIT_CONTENT_PX_TAG || t == CompactLength.FIT_CONTENT_PERCENT_TAG || _.isFitContentCalc();
    }

    /// Returns true if the value is `stretch`.
    fn isStretch(): bool {
        return _.tag() == CompactLength.STRETCH_TAG;
    }

    /// Returns true if the value is an `fr` unit.
    fn isFr(): bool {
        return _.tag() == CompactLength.FR_TAG;
    }

    /// Returns true if the value is a plain `calc()` (not `fit-content(calc())`).
    fn isPlainCalc(): bool {
        return (_.calcTag() & (CompactLength.NON_POINTER_BIT | CompactLength.KEYWORD_BIT)) == 0;
    }

    /// Returns true if the value holds any `calc()` pointer (plain or `fit-content(calc())`).
    fn hasCalc(): bool {
        return (_.tag() & CompactLength.NON_POINTER_BIT) == 0;
    }

    /// Alias for `hasCalc()` checking whether this compact value is a `calc()` pointer variant.
    fn isCalc(): bool {
        return _.hasCalc();
    }

    /// Returns true if the value is a plain length or percentage.
    fn isLengthOrPercentage(): bool {
        const mask = CompactLength.NON_POINTER_BIT | CompactLength.KEYWORD_BIT;
        return (_.tag() & mask) == CompactLength.NON_POINTER_BIT;
    }

    /// Returns true if the value is a length, percentage, or plain `calc()`.
    fn isLengthPercentageOrCalc(): bool {
        return (_.tag() & CompactLength.KEYWORD_BIT) == 0;
    }

    /// Returns true if the value is `min-content`, `max-content`, `fit-content`, `fit-content(...)`, or `stretch`.
    fn isSizingKeyword(): bool {
        const mask = CompactLength.NON_POINTER_BIT | CompactLength.KEYWORD_BIT | CompactLength.SIZING_KEYWORD_BIT;
        return (_.tag() & mask) == mask || _.isFitContentCalc();
    }

    /// Returns true if the value is `max-content` or `fit-content(...)`.
    fn isMaxOrFitContent(): bool {
        const t = _.tag();
        return t == CompactLength.MAX_CONTENT_TAG ||
            t == CompactLength.FIT_CONTENT_PX_TAG ||
            t == CompactLength.FIT_CONTENT_PERCENT_TAG ||
            _.isFitContentCalc();
    }

    /// Returns true if the value behaves like `max-content` (`auto`, `max-content`, `fit-content(...)`).
    fn isMaxContentAlike(): bool {
        const t = _.tag();
        return t == CompactLength.AUTO_TAG ||
            t == CompactLength.MAX_CONTENT_TAG ||
            t == CompactLength.FIT_CONTENT_PX_TAG ||
            t == CompactLength.FIT_CONTENT_PERCENT_TAG ||
            _.isFitContentCalc();
    }

    /// Returns true if the value is `min-content` or `max-content`.
    fn isMinOrMaxContent(): bool {
        const t = _.tag();
        return t == CompactLength.MIN_CONTENT_TAG || t == CompactLength.MAX_CONTENT_TAG;
    }

    /// Returns true if the value is `auto`, `min-content`, `max-content`, or `fit-content(...)`.
    fn isIntrinsic(): bool {
        const t = _.tag();
        return t == CompactLength.AUTO_TAG ||
            t == CompactLength.MIN_CONTENT_TAG ||
            t == CompactLength.MAX_CONTENT_TAG ||
            t == CompactLength.FIT_CONTENT_PX_TAG ||
            t == CompactLength.FIT_CONTENT_PERCENT_TAG ||
            _.isFitContentCalc();
    }

    /// Returns true if resolving the value depends on the parent's percentage basis.
    fn usesPercentage(): bool {
        return (_.tag() & CompactLength.PERCENTAGE_BIT) != 0;
    }

    /// Resolve percentage (or plain `calc()` if resolver provided) against `parent_size`.
    fn resolvedPercentageSize(parent_size: f32, calc_resolver: CalcResolverFn?): f32? {
        if (_.tag() == CompactLength.PERCENT_TAG) {
            return _.value() * parent_size;
        }
        if (_.isPlainCalc()) {
            if (resolver := calc_resolver) {
                return resolver(_.calcValue(), parent_size);
            }
        }
        return null;
    }

    // ========================================================================
    // Conversions with style.cp Dimension / LengthPercentage / LengthPercentageAuto
    // ========================================================================

    /// Convert into `Dimension` (non-length/percent variants map to `Dimension.auto()`).
    fn toDimension(): Dimension {
        const t = _.tag();
        if (t == CompactLength.LENGTH_TAG) {
            return Dimension.length(_.value());
        }
        if (t == CompactLength.PERCENT_TAG) {
            return Dimension.percent(_.value());
        }
        return Dimension.auto();
    }

    /// Convert into `LengthPercentage` (non-percent variants map to length value or `0.0`).
    fn toLengthPercentage(): LengthPercentage {
        const t = _.tag();
        if (t == CompactLength.PERCENT_TAG) {
            return LengthPercentage.percent(_.value());
        }
        if (t == CompactLength.LENGTH_TAG) {
            return LengthPercentage.length(_.value());
        }
        return LengthPercentage.zero();
    }

    /// Convert into `LengthPercentageAuto` (non-length/percent variants map to `auto()`).
    fn toLengthPercentageAuto(): LengthPercentageAuto {
        const t = _.tag();
        if (t == CompactLength.LENGTH_TAG) {
            return LengthPercentageAuto.length(_.value());
        }
        if (t == CompactLength.PERCENT_TAG) {
            return LengthPercentageAuto.percent(_.value());
        }
        return LengthPercentageAuto.auto();
    }

    /// Construct from `Dimension`.
    static fn fromDimension(d: Dimension): CompactLength {
        switch (d.kind) {
            .Length => return CompactLength.length(d.value),
            .Percent => return CompactLength.percent(d.value),
            .Auto => return CompactLength.auto(),
        }
    }

    /// Construct from `LengthPercentage`.
    static fn fromLengthPercentage(lp: LengthPercentage): CompactLength {
        switch (lp.kind) {
            .Length => return CompactLength.length(lp.value),
            .Percent => return CompactLength.percent(lp.value),
        }
    }

    /// Construct from `LengthPercentageAuto`.
    static fn fromLengthPercentageAuto(lpa: LengthPercentageAuto): CompactLength {
        switch (lpa.kind) {
            .Length => return CompactLength.length(lpa.value),
            .Percent => return CompactLength.percent(lpa.value),
            .Auto => return CompactLength.auto(),
        }
    }
}
