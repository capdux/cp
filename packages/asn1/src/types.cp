// ASN.1 BER universal tag constants
// Mirror of npm/asn1@0.2.6 lib/ber/types.js

pub const BerType = struct {
    pub const EOC: u8 = 0;
    pub const Boolean: u8 = 1;
    pub const Integer: u8 = 2;
    pub const BitString: u8 = 3;
    pub const OctetString: u8 = 4;
    pub const Null: u8 = 5;
    pub const OID: u8 = 6;
    pub const ObjectDescriptor: u8 = 7;
    pub const External: u8 = 8;
    pub const Real: u8 = 9;
    pub const Enumeration: u8 = 10;
    pub const PDV: u8 = 11;
    pub const Utf8String: u8 = 12;
    pub const RelativeOID: u8 = 13;
    pub const Sequence: u8 = 16;
    pub const Set: u8 = 17;
    pub const NumericString: u8 = 18;
    pub const PrintableString: u8 = 19;
    pub const T61String: u8 = 20;
    pub const VideotexString: u8 = 21;
    pub const IA5String: u8 = 22;
    pub const UTCTime: u8 = 23;
    pub const GeneralizedTime: u8 = 24;
    pub const GraphicString: u8 = 25;
    pub const VisibleString: u8 = 26;
    pub const GeneralString: u8 = 28;
    pub const UniversalString: u8 = 29;
    pub const CharacterString: u8 = 30;
    pub const BMPString: u8 = 31;
    pub const Constructor: u8 = 32;
    pub const Context: u8 = 128;
};
