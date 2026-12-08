// packages/epaint/src/direction.cp — Cardinal layout direction (epaint::Direction)

/// A cardinal direction, one of LeftToRight, RightToLeft, TopDown, BottomUp.
pub enum Direction {
    LeftToRight,
    RightToLeft,
    TopDown,
    BottomUp,

    /// Returns true if the direction is horizontal (LeftToRight or RightToLeft).
    pub fn isHorizontal(): bool {
        switch (_) {
            .LeftToRight, .RightToLeft => return true,
            .TopDown, .BottomUp => return false,
        }
    }

    /// Returns true if the direction is vertical (TopDown or BottomUp).
    pub fn isVertical(): bool {
        switch (_) {
            .LeftToRight, .RightToLeft => return false,
            .TopDown, .BottomUp => return true,
        }
    }

    /// Returns the opposite cardinal direction.
    pub fn opposite(): Direction {
        switch (_) {
            .LeftToRight => return .RightToLeft,
            .RightToLeft => return .LeftToRight,
            .TopDown => return .BottomUp,
            .BottomUp => return .TopDown,
        }
    }

    /// Equality check.
    pub fn eq(other: Direction): bool {
        return _ == other;
    }
}
