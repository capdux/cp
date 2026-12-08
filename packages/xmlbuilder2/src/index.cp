// Source: npm/xmlbuilder2@4.1.0 (https://github.com/oozcitak/xmlbuilder2, MIT) | Upstream LOC: 5394 -> CP LOC: 4378 (81.2%)
// Pure CP migration of oozcitak/xmlbuilder2@4.1.0 — XML/JSON/YAML builder, parser, and streaming serializer.
// Reuses cap:xml (`XmlParser`) for XML 1.0 fast-path parsing.

export {
    XmlBuilderError,
    SerializeFormat,
    ConvertKeys,
    DefaultNamespace,
    NamespaceAlias,
    BuilderOptions,
    WriterOptions,
    CBWriterOptions,
    XmlDeclInfo,
    DocTypeInfo,
    validateBuilderOptions,
    encodeTextValue,
    encodeAttributeValue,
    decodeXmlEntities,
    isValidXmlName,
    appendJsonEscaped,
} from "./constants.cp";

export {
    NodeId,
    NULL_NODE,
    NodeKind,
    DomAttr,
    DomNode,
    XmlDom,
} from "./dom.cp";

export {
    XMLReader,
} from "./xml_reader.cp";

export {
    ObjKind,
    ObjEntry,
    ObjValue,
    ObjectReader,
    JSONReader,
    YAMLReader,
} from "./json_yaml_reader.cp";

export {
    validateWellFormed,
    XMLWriter,
    CanonicalXmlWriter,
} from "./xml_writer.cp";

export {
    ObjectWriter,
    MapEntry,
    XmlMap,
    MapWriter,
} from "./object_writer.cp";

export {
    JSONWriter,
    YAMLWriter,
} from "./json_yaml_writer.cp";

export {
    DataChunkCallback,
    EndStreamCallback,
    XMLBuilderCB,
    createCB,
    fragmentCB,
} from "./cb_writer.cp";

export {
    NodePredicateFn,
    NodeVisitorFn,
    XMLBuilder,
    create,
    fragment,
    convert,
} from "./builder.cp";

export {
    XML_NAMESPACE,
    XMLNS_NAMESPACE,
    HTML_NAMESPACE,
    SVG_NAMESPACE,
    MATHML_NAMESPACE,
    XLINK_NAMESPACE,
    NsEntry,
    NamespacePrefixMap,
    resolveNamespaceAlias,
    NamespaceAwareXmlWriter,
} from "./namespace_serializer.cp";

export {
    DiffKind,
    XmlDiffEntry,
    XmlDiffResult,
    diffDocuments,
    collectTextContent,
    selectByPath,
    selectByAttr,
    pruneDom,
    prettyFormatXml,
    minifyXml,
    ElementRule,
    validateAgainstRules,
} from "./diff_and_query.cp";

export {
    XmlEventKind,
    EventAttr,
    XmlEvent,
    XmlStreamScanner,
    StreamSummary,
    summarizeXmlStream,
    mergeXmlFragments,
    splitXmlByTag,
    extractTagTextsStreaming,
} from "./streaming_parser.cp";
