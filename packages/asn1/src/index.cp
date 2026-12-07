// Source: npm/asn1@0.2.6 (https://github.com/joyent/node-asn1, MIT) | Upstream LOC: 675 -> CP LOC: 661 (97.9%)

export { BerType } from "./types.cp";
export { Asn1Error, InvalidAsn1Detail, newInvalidAsn1Error } from "./errors.cp";
export { BerReader } from "./reader.cp";
export { BerWriter, BerWriterOptions } from "./writer.cp";

import { BerType } from "./types.cp";
import { Asn1Error, InvalidAsn1Detail as _InvalidAsn1Detail, newInvalidAsn1Error as _newInvalidAsn1Error } from "./errors.cp";
import { BerReader } from "./reader.cp";
import { BerWriter, BerWriterOptions } from "./writer.cp";

pub const Ber = struct {
    pub const Reader = BerReader;
    pub const Writer = BerWriter;
    pub const WriterOptions = BerWriterOptions;
    pub const Types = BerType;
    pub const Error = Asn1Error;
    pub const newInvalidAsn1Error = _newInvalidAsn1Error;
    pub const InvalidAsn1Detail = _InvalidAsn1Detail;
};
