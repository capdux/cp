// Defines the ASCII control characters and space constants (crates.io/ascii_utils/src/table.rs).

/// Null char
pub const NUL: u8 = 0x00;
pub const NUL_AS_CHAR: u32 = 0x00;

/// Start of Heading
pub const SOH: u8 = 0x01;
pub const SOH_AS_CHAR: u32 = 0x01;

/// Start of Text
pub const STX: u8 = 0x02;
pub const STX_AS_CHAR: u32 = 0x02;

/// End of Text
pub const ETX: u8 = 0x03;
pub const ETX_AS_CHAR: u32 = 0x03;

/// End of Transmission
pub const EOT: u8 = 0x04;
pub const EOT_AS_CHAR: u32 = 0x04;

/// Enquiry
pub const ENQ: u8 = 0x05;
pub const ENQ_AS_CHAR: u32 = 0x05;

/// Acknowledgment
pub const ACK: u8 = 0x06;
pub const ACK_AS_CHAR: u32 = 0x06;

/// Bell
pub const BEL: u8 = 0x07;
pub const BEL_AS_CHAR: u32 = 0x07;

/// Back Space
pub const BS: u8 = 0x08;
pub const BS_AS_CHAR: u32 = 0x08;

/// Horizontal Tab
pub const HT: u8 = 0x09;
pub const HT_AS_CHAR: u32 = 0x09;

/// Line Feed
pub const LF: u8 = 0x0A;
pub const LF_AS_CHAR: u32 = 0x0A;

/// Vertical Tab
pub const VT: u8 = 0x0B;
pub const VT_AS_CHAR: u32 = 0x0B;

/// Form Feed
pub const FF: u8 = 0x0C;
pub const FF_AS_CHAR: u32 = 0x0C;

/// Carriage Return
pub const CR: u8 = 0x0D;
pub const CR_AS_CHAR: u32 = 0x0D;

/// Shift Out / X-On
pub const SO: u8 = 0x0E;
pub const SO_AS_CHAR: u32 = 0x0E;

/// Shift In / X-Off
pub const SI: u8 = 0x0F;
pub const SI_AS_CHAR: u32 = 0x0F;

/// Data Line Escape
pub const DLE: u8 = 0x10;
pub const DLE_AS_CHAR: u32 = 0x10;

/// Device Control 1 (oft. XON)
pub const DC1: u8 = 0x11;
pub const DC1_AS_CHAR: u32 = 0x11;

/// Device Control 2
pub const DC2: u8 = 0x12;
pub const DC2_AS_CHAR: u32 = 0x12;

/// Device Control 3 (oft. XOFF)
pub const DC3: u8 = 0x13;
pub const DC3_AS_CHAR: u32 = 0x13;

/// Device Control 4
pub const DC4: u8 = 0x14;
pub const DC4_AS_CHAR: u32 = 0x14;

/// Negative Acknowledgement
pub const NAK: u8 = 0x15;
pub const NAK_AS_CHAR: u32 = 0x15;

/// Synchronous Idle
pub const SYN: u8 = 0x16;
pub const SYN_AS_CHAR: u32 = 0x16;

/// End of Transmit Block
pub const ETB: u8 = 0x17;
pub const ETB_AS_CHAR: u32 = 0x17;

/// Cancel
pub const CAN: u8 = 0x18;
pub const CAN_AS_CHAR: u32 = 0x18;

/// End of Medium
pub const EM: u8 = 0x19;
pub const EM_AS_CHAR: u32 = 0x19;

/// Substitute
pub const SUB: u8 = 0x1A;
pub const SUB_AS_CHAR: u32 = 0x1A;

/// Escape
pub const ESC: u8 = 0x1B;
pub const ESC_AS_CHAR: u32 = 0x1B;

/// File Separator
pub const FS: u8 = 0x1C;
pub const FS_AS_CHAR: u32 = 0x1C;

/// Group Separator
pub const GS: u8 = 0x1D;
pub const GS_AS_CHAR: u32 = 0x1D;

/// Record Separator
pub const RS: u8 = 0x1E;
pub const RS_AS_CHAR: u32 = 0x1E;

/// Unit Separator
pub const US: u8 = 0x1F;
pub const US_AS_CHAR: u32 = 0x1F;

/// Delete
pub const DELETE: u8 = 0x7F;
pub const DELETE_AS_CHAR: u32 = 0x7F;

/// Space
pub const SPACE: u8 = 0x20;
pub const SPACE_AS_CHAR: u32 = 0x20;
