// ASN.1 BER error types
// Mirror of npm/asn1@0.2.6 lib/ber/errors.js

pub const Asn1Error = error{
    InvalidAsn1Error,
    IndefiniteLengthNotSupported,
    EncodingTooLong,
    UnexpectedTag,
    IntegerTooLong,
    UnendedSequence,
    InvalidOid,
    LengthTooLong,
    SequenceTooLong,
    OutOfMemory,
};

pub struct InvalidAsn1Detail {
    pub name: []const u8 = "InvalidAsn1Error",
    pub message: []const u8 = "",

    pub static fn init(msg: []const u8): InvalidAsn1Detail {
        return InvalidAsn1Detail {
            name: "InvalidAsn1Error",
            message: msg,
        };
    }
}

pub fn newInvalidAsn1Error(msg: []const u8): InvalidAsn1Detail {
    return InvalidAsn1Detail.init(msg);
}
