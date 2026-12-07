// Source: crates.io/serde-xml-rs@0.8.2 (https://github.com/RReverser/serde-xml-rs, MIT) | Upstream LOC: 2779 -> CP LOC: 2392 (86.1%)
//
// XML serializer and deserializer over structured values:
// `from_str`, `to_string`, `SerdeXml`, `SerdeXmlError`, `EventReader`, `EventWriter`, `XmlValue`.
// Reuses `cap:xml` for XML text/attribute escaping and entity unescaping.

import {
    SerdeXmlError,
    ErrorKind,
    ErrorDetail,
} from "./error";
import {
    TEXT,
    CONTENT,
    ATTR_PREFIX,
    NS_NO_PREFIX,
    EmitterConfig,
    ParserConfig,
    NamespaceEntry,
    Namespaces,
    SerdeXml,
} from "./config";
import {
    XmlAttrPair,
    XmlField,
    XmlElementValue,
    XmlValue,
} from "./value";
import {
    OwnedName,
    Attribute,
    Element,
    Event,
    parse_xml_bool,
    parseXmlBool,
    EventReader,
} from "./event_reader";
import {
    WriteAttribute,
    EventWriter,
} from "./event_writer";
import {
    parseScalar,
    Deserializer,
    from_str,
    fromStr,
    from_str_with_config,
    from_str_value,
    fromStrValue,
    from_str_value_with_config,
} from "./de";
import {
    formatScalar,
    Serializer,
    to_string,
    toString,
    to_string_with_config,
    to_string_value,
    toStringValue,
    to_string_value_with_config,
} from "./ser";

/// Alias matching Rust `serde_xml_rs::Error`.
pub type Error = SerdeXmlError;

export {
    SerdeXmlError,
    Error,
    ErrorKind,
    ErrorDetail,
    TEXT,
    CONTENT,
    ATTR_PREFIX,
    NS_NO_PREFIX,
    EmitterConfig,
    ParserConfig,
    NamespaceEntry,
    Namespaces,
    SerdeXml,
    XmlAttrPair,
    XmlField,
    XmlElementValue,
    XmlValue,
    OwnedName,
    Attribute,
    Element,
    Event,
    parse_xml_bool,
    parseXmlBool,
    EventReader,
    WriteAttribute,
    EventWriter,
    parseScalar,
    Deserializer,
    from_str,
    fromStr,
    from_str_with_config,
    from_str_value,
    fromStrValue,
    from_str_value_with_config,
    formatScalar,
    Serializer,
    to_string,
    toString,
    to_string_with_config,
    to_string_value,
    toStringValue,
    to_string_value_with_config,
};
