// Type definitions for CP

import { SerdeXmlError, ErrorKind, ErrorDetail } from "./error";
import { TEXT, CONTENT, ATTR_PREFIX, NS_NO_PREFIX, EmitterConfig, ParserConfig, NamespaceEntry, Namespaces, SerdeXml } from "./config";
import { XmlAttrPair, XmlField, XmlElementValue, XmlValue } from "./value";
import { OwnedName, Attribute, Element, Event, parse_xml_bool, parseXmlBool, EventReader } from "./event_reader";
import { WriteAttribute, EventWriter } from "./event_writer";
import { parseScalar, Deserializer, from_str, fromStr, from_str_with_config, from_str_value, fromStrValue, from_str_value_with_config } from "./de";
import { formatScalar, Serializer, to_string, toString, to_string_with_config, to_string_value, toStringValue, to_string_value_with_config } from "./ser";
