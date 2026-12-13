// Type definitions for CP

export error XmlBuilderError { InvalidXml, InvalidJson, InvalidYaml, InvalidName, InvalidNodeOperation, InvalidOptions, MissingRoot, WellFormedError, UnsupportedFormat, OutOfMemory }

export class ConvertKeys {
    att: &[]u8,
    ins: &[]u8,
    text: &[]u8,
    cdata: &[]u8,
    comment: &[]u8,
}

export class DefaultNamespace {
    ele: (&[]u8)?,
    att: (&[]u8)?,
}

export class NamespaceAlias {
    alias: &[]u8,
    uri: &[]u8,
}

export class BuilderOptions {
    encoding: &[]u8,
    version: &[]u8,
    standalone: bool?,
    keep_null_nodes: bool,
    keep_null_attributes: bool,
    ignore_converters: bool,
    convert: ConvertKeys,
    default_namespace: DefaultNamespace,
    namespace_alias: &[]NamespaceAlias,
    no_double_encoding: bool,
    invalid_char_replacement: &[]u8,
    parser_well_formed: bool,
}

export class WriterOptions {
    format: SerializeFormat,
    headless: bool,
    pretty_print: bool,
    indent: &[]u8,
    newline: &[]u8,
    offset: usize,
    width: usize,
    allow_empty_tags: bool,
    indent_text_only_nodes: bool,
    space_before_slash: bool,
    no_double_encoding: bool,
    well_formed: bool,
    group: bool,
    verbose: bool,
    convert: ConvertKeys,
}

export class CBWriterOptions {
    format: SerializeFormat,
    pretty_print: bool,
    indent: &[]u8,
    newline: &[]u8,
    offset: usize,
    allow_empty_tags: bool,
    space_before_slash: bool,
    no_double_encoding: bool,
    keep_null_nodes: bool,
    keep_null_attributes: bool,
    convert: ConvertKeys,
}

export class XmlDeclInfo {
    present: bool,
    version: []u8,
    encoding: []u8,
    standalone: bool?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class DocTypeInfo {
    name: []u8,
    pub_id: []u8,
    sys_id: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn validateBuilderOptions(opts: BuilderOptions): void ! XmlBuilderError;
export fn encodeTextValue(alloc: std.mem.Allocator, input: &[]u8, no_double_encoding: bool): []u8 ! XmlBuilderError;
export fn encodeAttributeValue(alloc: std.mem.Allocator, input: &[]u8, no_double_encoding: bool): []u8 ! XmlBuilderError;
export fn decodeXmlEntities(alloc: std.mem.Allocator, input: &[]u8): []u8 ! XmlBuilderError;
export fn isValidXmlName(name: &[]u8): bool;
export fn appendJsonEscaped(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), s: &[]u8): void ! XmlBuilderError;
export class DomAttr {
    name: []u8,
    value: []u8,
    namespace_uri: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class DomNode {
    id: NodeId,
    kind: NodeKind,
    name: []u8,
    local_name: []u8,
    prefix: []u8,
    namespace_uri: []u8,
    data: []u8,
    doctype: DocTypeInfo,
    parent: NodeId,
    children: std.ArrayList(NodeId),
    attrs: std.ArrayList(DomAttr),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getAttr(attr_name: &[]u8): (&[]u8)?;
    fn hasTextOnlyChildren(dom: &XmlDom): bool;
}

export class XmlDom {
    alloc: std.mem.Allocator,
    nodes: std.ArrayList(DomNode),
    root_id: NodeId,
    is_fragment: bool,
    decl: XmlDeclInfo,
    options: BuilderOptions,
    fn init(alloc: std.mem.Allocator, is_fragment: bool, opts: BuilderOptions): XmlDom ! XmlBuilderError;
    fn deinit(_: auto);
    fn getNode(id: NodeId): &DomNode;
    fn setDeclaration(_: auto, version: &[]u8, encoding: (&[]u8)?, standalone: bool?): void ! XmlBuilderError;
    fn documentElement(): NodeId?;
    fn createElement(_: auto, parent_id: NodeId, qname: &[]u8, ns_uri: (&[]u8)?): NodeId ! XmlBuilderError;
    fn setAttribute(_: auto, elem_id: NodeId, name: &[]u8, value: &[]u8, ns_uri: &[]u8): void ! XmlBuilderError;
    fn removeAttribute(_: auto, elem_id: NodeId, name: &[]u8): bool;
    fn createText(_: auto, parent_id: NodeId, content: &[]u8): NodeId ! XmlBuilderError;
    fn createCData(_: auto, parent_id: NodeId, content: &[]u8): NodeId ! XmlBuilderError;
    fn createComment(_: auto, parent_id: NodeId, content: &[]u8): NodeId ! XmlBuilderError;
    fn createPI(_: auto, parent_id: NodeId, target: &[]u8, content: &[]u8): NodeId ! XmlBuilderError;
    fn createDocType(_: auto, name: &[]u8, pub_id: &[]u8, sys_id: &[]u8): NodeId ! XmlBuilderError;
    fn removeChild(_: auto, parent_id: NodeId, child_id: NodeId): bool;
    fn lookupNamespaceURI(start_id: NodeId, prefix: &[]u8): (&[]u8)?;
    fn firstChild(node_id: NodeId): NodeId?;
    fn lastChild(node_id: NodeId): NodeId?;
    fn prevSibling(node_id: NodeId): NodeId?;
    fn nextSibling(node_id: NodeId): NodeId?;
    fn importSubtree(_: auto, src_dom: &XmlDom, src_node_id: NodeId, target_parent: NodeId): NodeId ! XmlBuilderError;
    fn nodeCount(): usize;
}

export class XMLReader {
    dom: &mut XmlDom,
    src: &[]u8,
    pos: usize,
    fn parseInto(dom: &mut XmlDom, parent_id: NodeId, xml: &[]u8): void ! XmlBuilderError;
    fn parseViaCapXml(dom: &mut XmlDom, parent_id: NodeId, xml: &[]u8): void ! XmlBuilderError;
    fn skipWs(_: auto);
    fn matchPrefix(lit: &[]u8): bool;
    fn parseNodes(_: auto, parent_id: NodeId, closing_tag: (&[]u8)?): void ! XmlBuilderError;
    fn handlePI(_: auto, parent_id: NodeId, inner: &[]u8): void ! XmlBuilderError;
    fn parseDocType(_: auto): void ! XmlBuilderError;
    fn readQuoted(_: auto): &[]u8 ! XmlBuilderError;
    fn parseElement(_: auto, parent_id: NodeId): void ! XmlBuilderError;
}

export class ObjEntry {
    key: []u8,
    val: ObjValue,
}

export class ObjValue {
    kind: ObjKind,
    flag: bool,
    num: f64,
    str: []u8,
    items: std.ArrayList(ObjValue),
    entries: std.ArrayList(ObjEntry),
    fn makeNull(): ObjValue;
    fn makeBool(b: bool): ObjValue;
    fn makeNumber(n: f64): ObjValue;
    fn makeString(alloc: std.mem.Allocator, s: &[]u8): ObjValue ! XmlBuilderError;
    fn makeArray(): ObjValue;
    fn makeObject(): ObjValue;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn put(_: auto, alloc: std.mem.Allocator, key: &[]u8, val: ObjValue): void ! XmlBuilderError;
    fn push(_: auto, alloc: std.mem.Allocator, val: ObjValue): void ! XmlBuilderError;
    fn get(key: &[]u8): (&ObjValue)?;
    fn formatScalar(alloc: std.mem.Allocator): []u8 ! XmlBuilderError;
}

export class ObjectReader {
    fn readInto(dom: &mut XmlDom, parent_id: NodeId, obj: &ObjValue): void ! XmlBuilderError;
}

export class JSONReader {
    alloc: std.mem.Allocator,
    src: &[]u8,
    pos: usize,
    fn parseInto(dom: &mut XmlDom, parent_id: NodeId, json_str: &[]u8): void ! XmlBuilderError;
    fn parseObj(alloc: std.mem.Allocator, json_str: &[]u8): ObjValue ! XmlBuilderError;
    fn skipWs(_: auto);
    fn parseValue(_: auto): ObjValue ! XmlBuilderError;
    fn parseObject(_: auto): ObjValue ! XmlBuilderError;
    fn parseArray(_: auto): ObjValue ! XmlBuilderError;
    fn parseString(_: auto): []u8 ! XmlBuilderError;
    fn parseNumber(_: auto): ObjValue ! XmlBuilderError;
}

export class YAMLReader {
    fn parseInto(dom: &mut XmlDom, parent_id: NodeId, yaml_str: &[]u8): void ! XmlBuilderError;
}

export fn validateWellFormed(dom: &XmlDom): void ! XmlBuilderError;
export class XMLWriter {
    alloc: std.mem.Allocator,
    opts: WriterOptions,
    out: std.ArrayList(u8),
    line_len: usize,
    fn serialize(alloc: std.mem.Allocator, dom: &XmlDom, opts: WriterOptions): []u8 ! XmlBuilderError;
    fn serializeNode(alloc: std.mem.Allocator, dom: &XmlDom, node_id: NodeId, opts: WriterOptions): []u8 ! XmlBuilderError;
    fn appendStr(_: auto, s: &[]u8): void ! XmlBuilderError;
    fn appendByte(_: auto, b: u8): void ! XmlBuilderError;
    fn appendNewline(_: auto): void ! XmlBuilderError;
    fn appendIndent(_: auto, level: usize): void ! XmlBuilderError;
    fn writeDocument(_: auto, dom: &XmlDom): void ! XmlBuilderError;
    fn writeNode(_: auto, dom: &XmlDom, node_id: NodeId, level: usize): void ! XmlBuilderError;
    fn writeElement(_: auto, dom: &XmlDom, n: &DomNode, level: usize): void ! XmlBuilderError;
}

export class CanonicalXmlWriter {
    alloc: std.mem.Allocator,
    with_comments: bool,
    out: std.ArrayList(u8),
    fn serialize(alloc: std.mem.Allocator, dom: &XmlDom, with_comments: bool): []u8 ! XmlBuilderError;
    fn writeNode(_: auto, dom: &XmlDom, node_id: NodeId): void ! XmlBuilderError;
}

export class ObjectWriter {
    alloc: std.mem.Allocator,
    opts: WriterOptions,
    fn serialize(alloc: std.mem.Allocator, dom: &XmlDom, opts: WriterOptions): ObjValue ! XmlBuilderError;
    fn serializeNode(alloc: std.mem.Allocator, dom: &XmlDom, node_id: NodeId, opts: WriterOptions): ObjValue ! XmlBuilderError;
    fn convertDocument(_: auto, dom: &XmlDom): ObjValue ! XmlBuilderError;
    fn convertNodeValue(_: auto, dom: &XmlDom, node_id: NodeId): ObjValue ! XmlBuilderError;
    fn convertElement(_: auto, dom: &XmlDom, n: &DomNode): ObjValue ! XmlBuilderError;
}

export class MapEntry {
    path: []u8,
    value: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class XmlMap {
    alloc: std.mem.Allocator,
    entries: std.ArrayList(MapEntry),
    fn init(alloc: std.mem.Allocator): XmlMap;
    fn deinit(_: auto);
    fn get(path: &[]u8): (&[]u8)?;
    fn len(): usize;
}

export class MapWriter {
    fn serialize(alloc: std.mem.Allocator, dom: &XmlDom, opts: WriterOptions): XmlMap ! XmlBuilderError;
}

export class JSONWriter {
    alloc: std.mem.Allocator,
    opts: WriterOptions,
    out: std.ArrayList(u8),
    fn serialize(alloc: std.mem.Allocator, dom: &XmlDom, opts: WriterOptions): []u8 ! XmlBuilderError;
    fn serializeNode(alloc: std.mem.Allocator, dom: &XmlDom, node_id: NodeId, opts: WriterOptions): []u8 ! XmlBuilderError;
    fn serializeObj(alloc: std.mem.Allocator, obj: &ObjValue, opts: WriterOptions): []u8 ! XmlBuilderError;
    fn appendIndent(_: auto, level: usize): void ! XmlBuilderError;
    fn writeValue(_: auto, val: &ObjValue, level: usize): void ! XmlBuilderError;
}

export class YAMLWriter {
    alloc: std.mem.Allocator,
    opts: WriterOptions,
    out: std.ArrayList(u8),
    fn serialize(alloc: std.mem.Allocator, dom: &XmlDom, opts: WriterOptions): []u8 ! XmlBuilderError;
    fn serializeNode(alloc: std.mem.Allocator, dom: &XmlDom, node_id: NodeId, opts: WriterOptions): []u8 ! XmlBuilderError;
    fn serializeObj(alloc: std.mem.Allocator, obj: &ObjValue, opts: WriterOptions): []u8 ! XmlBuilderError;
    fn appendIndent(_: auto, level: usize): void ! XmlBuilderError;
    fn writeYamlScalar(_: auto, s: &[]u8): void ! XmlBuilderError;
    fn writeValue(_: auto, val: &ObjValue, level: usize, inline_first: bool): void ! XmlBuilderError;
}

export class XMLBuilderCB {
    alloc: std.mem.Allocator,
    opts: CBWriterOptions,
    is_fragment: bool,
    started: bool,
    ended: bool,
    stack: std.ArrayList(OpenFrame),
    buffer: std.ArrayList(u8),
    data_cb: DataChunkCallback?,
    end_cb: EndStreamCallback?,
    user_ctx: (&mut anyopaque)?,
    fn init(alloc: std.mem.Allocator, is_fragment: bool, opts: CBWriterOptions): XMLBuilderCB;
    fn deinit(_: auto);
    fn onData(_: auto, cb: DataChunkCallback, user_ctx: (&mut anyopaque)?): &mut XMLBuilderCB;
    fn onEnd(_: auto, cb: EndStreamCallback): &mut XMLBuilderCB;
    fn emit(_: auto, chunk: &[]u8): void ! XmlBuilderError;
    fn emitIndent(_: auto, level: usize): void ! XmlBuilderError;
    fn ensureParentClosed(_: auto): void ! XmlBuilderError;
    fn dec(_: auto, version: &[]u8, encoding: (&[]u8)?, standalone: bool?): &mut XMLBuilderCB ! XmlBuilderError;
    fn dtd(_: auto, name: &[]u8, pub_id: &[]u8, sys_id: &[]u8): &mut XMLBuilderCB ! XmlBuilderError;
    fn ele(_: auto, name: &[]u8): &mut XMLBuilderCB ! XmlBuilderError;
    fn eleJson(_: auto, name: &[]u8): &mut XMLBuilderCB ! XmlBuilderError;
    fn eleYaml(_: auto, name: &[]u8): &mut XMLBuilderCB ! XmlBuilderError;
    fn att(_: auto, name: &[]u8, value: &[]u8): &mut XMLBuilderCB ! XmlBuilderError;
    fn txt(_: auto, content: &[]u8): &mut XMLBuilderCB ! XmlBuilderError;
    fn dat(_: auto, content: &[]u8): &mut XMLBuilderCB ! XmlBuilderError;
    fn com(_: auto, content: &[]u8): &mut XMLBuilderCB ! XmlBuilderError;
    fn ins(_: auto, target: &[]u8, content: &[]u8): &mut XMLBuilderCB ! XmlBuilderError;
    fn up(_: auto): &mut XMLBuilderCB ! XmlBuilderError;
    fn end(_: auto): void ! XmlBuilderError;
    fn output(): &[]u8;
    fn toOwnedOutput(_: auto): []u8 ! XmlBuilderError;
}

export fn createCB(alloc: std.mem.Allocator, opts: CBWriterOptions): XMLBuilderCB;
export fn fragmentCB(alloc: std.mem.Allocator, opts: CBWriterOptions): XMLBuilderCB;
export class XMLBuilder {
    dom: XmlDom,
    current: NodeId,
    fn create(alloc: std.mem.Allocator, opts: BuilderOptions): XMLBuilder ! XmlBuilderError;
    fn createFromXml(alloc: std.mem.Allocator, xml: &[]u8, opts: BuilderOptions): XMLBuilder ! XmlBuilderError;
    fn createFromJson(alloc: std.mem.Allocator, json_str: &[]u8, opts: BuilderOptions): XMLBuilder ! XmlBuilderError;
    fn createFromYaml(alloc: std.mem.Allocator, yaml_str: &[]u8, opts: BuilderOptions): XMLBuilder ! XmlBuilderError;
    fn createFromObject(alloc: std.mem.Allocator, obj: &ObjValue, opts: BuilderOptions): XMLBuilder ! XmlBuilderError;
    fn fragment(alloc: std.mem.Allocator, opts: BuilderOptions): XMLBuilder ! XmlBuilderError;
    fn fragmentFromXml(alloc: std.mem.Allocator, xml: &[]u8, opts: BuilderOptions): XMLBuilder ! XmlBuilderError;
    fn deinit(_: auto);
    fn ele(_: auto, name: &[]u8): &mut XMLBuilder ! XmlBuilderError;
    fn eleNS(_: auto, ns_uri: &[]u8, name: &[]u8): &mut XMLBuilder ! XmlBuilderError;
    fn att(_: auto, name: &[]u8, value: &[]u8): &mut XMLBuilder ! XmlBuilderError;
    fn attNS(_: auto, ns_uri: &[]u8, name: &[]u8, value: &[]u8): &mut XMLBuilder ! XmlBuilderError;
    fn removeAtt(_: auto, name: &[]u8): &mut XMLBuilder;
    fn txt(_: auto, content: &[]u8): &mut XMLBuilder ! XmlBuilderError;
    fn dat(_: auto, content: &[]u8): &mut XMLBuilder ! XmlBuilderError;
    fn com(_: auto, content: &[]u8): &mut XMLBuilder ! XmlBuilderError;
    fn ins(_: auto, target: &[]u8, content: &[]u8): &mut XMLBuilder ! XmlBuilderError;
    fn dec(_: auto, version: &[]u8, encoding: (&[]u8)?, standalone: bool?): &mut XMLBuilder ! XmlBuilderError;
    fn dtd(_: auto, name: &[]u8, pub_id: &[]u8, sys_id: &[]u8): &mut XMLBuilder ! XmlBuilderError;
    fn importDoc(_: auto, other: &XMLBuilder): &mut XMLBuilder ! XmlBuilderError;
    fn remove(_: auto): &mut XMLBuilder;
    fn up(_: auto): &mut XMLBuilder;
    fn doc(_: auto): &mut XMLBuilder;
    fn root(_: auto): &mut XMLBuilder;
    fn first(_: auto): &mut XMLBuilder;
    fn last(_: auto): &mut XMLBuilder;
    fn prev(_: auto): &mut XMLBuilder;
    fn next(_: auto): &mut XMLBuilder;
    fn currentNode(): &DomNode;
    fn currentId(): NodeId;
    fn find(_: auto, pred: NodePredicateFn, recursive: bool): NodeId?;
    fn filter(_: auto, alloc: std.mem.Allocator, pred: NodePredicateFn, recursive: bool): []NodeId ! XmlBuilderError;
    fn each(_: auto, visitor: NodeVisitorFn, recursive: bool);
    fn toArray(alloc: std.mem.Allocator): []NodeId ! XmlBuilderError;
    fn end(_: auto, opts: WriterOptions): []u8 ! XmlBuilderError;
    fn toString(_: auto, opts: WriterOptions): []u8 ! XmlBuilderError;
    fn toCanonicalXml(_: auto, with_comments: bool): []u8 ! XmlBuilderError;
    fn toObject(_: auto, opts: WriterOptions): ObjValue ! XmlBuilderError;
    fn toMap(_: auto, opts: WriterOptions): XmlMap ! XmlBuilderError;
    fn toJson(_: auto, opts: WriterOptions): []u8 ! XmlBuilderError;
    fn toYaml(_: auto, opts: WriterOptions): []u8 ! XmlBuilderError;
    fn nodeCount(): usize;
}

export fn create(alloc: std.mem.Allocator, opts: BuilderOptions): XMLBuilder ! XmlBuilderError;
export fn fragment(alloc: std.mem.Allocator, opts: BuilderOptions): XMLBuilder ! XmlBuilderError;
export fn convert(alloc: std.mem.Allocator, input: &[]u8, builder_opts: BuilderOptions, writer_opts: WriterOptions): []u8 ! XmlBuilderError;
export class NsEntry {
    prefix: []u8,
    uri: []u8,
    depth: usize,
}

export class NamespacePrefixMap {
    alloc: std.mem.Allocator,
    entries: std.ArrayList(NsEntry),
    generated_counter: usize,
    fn init(alloc: std.mem.Allocator): NamespacePrefixMap ! XmlBuilderError;
    fn deinit(_: auto);
    fn bind(_: auto, prefix: &[]u8, uri: &[]u8, depth: usize): void ! XmlBuilderError;
    fn popDepth(_: auto, depth: usize);
    fn lookupUri(prefix: &[]u8): (&[]u8)?;
    fn preferredPrefix(uri: &[]u8): (&[]u8)?;
    fn isAlreadyBound(prefix: &[]u8, uri: &[]u8): bool;
    fn generatePrefix(_: auto, alloc: std.mem.Allocator): []u8 ! XmlBuilderError;
}

export fn resolveNamespaceAlias(aliases: &[]NamespaceAlias, input: &[]u8): &[]u8;
export class NamespaceAwareXmlWriter {
    alloc: std.mem.Allocator,
    opts: WriterOptions,
    ns_map: NamespacePrefixMap,
    out: std.ArrayList(u8),
    fn serialize(alloc: std.mem.Allocator, dom: &XmlDom, opts: WriterOptions): []u8 ! XmlBuilderError;
    fn appendIndent(_: auto, level: usize): void ! XmlBuilderError;
    fn writeDoc(_: auto, dom: &XmlDom): void ! XmlBuilderError;
    fn writeNode(_: auto, dom: &XmlDom, node_id: NodeId, level: usize, ns_depth: usize): void ! XmlBuilderError;
    fn writeElementNS(_: auto, dom: &XmlDom, n: &DomNode, level: usize, ns_depth: usize): void ! XmlBuilderError;
}

export class XmlDiffEntry {
    kind: DiffKind,
    path: []u8,
    before: []u8,
    after: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class XmlDiffResult {
    alloc: std.mem.Allocator,
    entries: std.ArrayList(XmlDiffEntry),
    fn init(alloc: std.mem.Allocator): XmlDiffResult;
    fn deinit(_: auto);
    fn isEqual(): bool;
    fn count(): usize;
}

export fn diffDocuments(alloc: std.mem.Allocator, dom_a: &XmlDom, dom_b: &XmlDom): XmlDiffResult ! XmlBuilderError;
export fn collectTextContent(alloc: std.mem.Allocator, dom: &XmlDom, node_id: NodeId): []u8 ! XmlBuilderError;
export fn selectByPath(alloc: std.mem.Allocator, dom: &XmlDom, path: &[]u8): []NodeId ! XmlBuilderError;
export fn selectByAttr(alloc: std.mem.Allocator, dom: &XmlDom, root_id: NodeId, attr_name: &[]u8, attr_value: &[]u8): []NodeId ! XmlBuilderError;
export fn pruneDom(dom: &mut XmlDom, strip_comments: bool, strip_pis: bool, strip_empty_text: bool);
export fn prettyFormatXml(alloc: std.mem.Allocator, raw_xml: &[]u8, indent: &[]u8, headless: bool): []u8 ! XmlBuilderError;
export fn minifyXml(alloc: std.mem.Allocator, raw_xml: &[]u8, strip_comments: bool): []u8 ! XmlBuilderError;
export class ElementRule {
    tag: &[]u8,
    required_attrs: &[]&[]u8,
    allowed_children: &[]&[]u8,
}

export fn validateAgainstRules(dom: &XmlDom, rules: &[]ElementRule): bool;
export class EventAttr {
    name: &[]u8,
    value: &[]u8,
}

export class XmlEvent {
    kind: XmlEventKind,
    name: &[]u8,
    data: &[]u8,
    self_closing: bool,
    attrs: std.ArrayList(EventAttr),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getAttr(attr_name: &[]u8): (&[]u8)?;
}

export class XmlStreamScanner {
    alloc: std.mem.Allocator,
    src: &[]u8,
    pos: usize,
    pending_close: (&[]u8)?,
    fn init(alloc: std.mem.Allocator, src: &[]u8): XmlStreamScanner;
    fn matchPrefix(lit: &[]u8): bool;
    fn skipWs(_: auto);
    fn next(_: auto): XmlEvent ! XmlBuilderError;
}

export class StreamSummary {
    element_count: usize,
    attribute_count: usize,
    text_count: usize,
    comment_count: usize,
    cdata_count: usize,
    pi_count: usize,
    max_depth: usize,
}

export fn summarizeXmlStream(alloc: std.mem.Allocator, xml: &[]u8): StreamSummary ! XmlBuilderError;
export fn mergeXmlFragments(alloc: std.mem.Allocator, wrapper_tag: &[]u8, fragments: &[]&[]u8, writer_opts: WriterOptions): []u8 ! XmlBuilderError;
export fn splitXmlByTag(alloc: std.mem.Allocator, xml: &[]u8, item_tag: &[]u8, writer_opts: WriterOptions): [][]u8 ! XmlBuilderError;
export fn extractTagTextsStreaming(alloc: std.mem.Allocator, xml: &[]u8, tag_name: &[]u8): [][]u8 ! XmlBuilderError;
