// packages/ico/src/restype.cp — ICO / CUR resource type enum

/// The type of resource stored in an ICO or CUR file.
pub enum ResourceType {
    /// Plain icon images (ICO files, type = 1).
    Icon,
    /// Cursor images with (x, y) hotspot coordinates (CUR files, type = 2).
    Cursor,

    /// Decodes a raw 16-bit resource type number from an ICONDIR header.
    pub static fn fromNumber(raw: u16): ResourceType? {
        return switch (raw) {
            1 => ResourceType.Icon,
            2 => ResourceType.Cursor,
            else => null,
        };
    }

    /// Returns the numeric ICONDIR header value (1 for Icon, 2 for Cursor).
    pub fn number(): u16 {
        return switch (_) {
            .Icon => 1,
            .Cursor => 2,
        };
    }
}
