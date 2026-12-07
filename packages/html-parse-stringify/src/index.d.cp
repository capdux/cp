// Type definitions for CP

export fn isVoidElement(name: &[]u8): bool;
export enum NodeType {
    tag,
    text,
    comment,
    component
}

export class Attr {
    key: &[]u8,
    value: (&[]u8)?,
}

export class ASTNode {
    node_type: NodeType,
    name: &[]u8,
    void_element: bool,
    attrs: std.ArrayListUnmanaged(Attr),
    children: std.ArrayListUnmanaged(*ASTNode),
    content: &[]u8,
    comment: &[]u8,
    fn createTag(allocator: std.mem.Allocator, name: &[]u8, void_el: bool): !&mut ASTNode;
    fn createText(allocator: std.mem.Allocator, text_content: &[]u8): !&mut ASTNode;
    fn createComment(allocator: std.mem.Allocator, comment_text: &[]u8): !&mut ASTNode;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn setAttr(_: auto, allocator: std.mem.Allocator, key: &[]u8, value: (&[]u8)?): !bool;
    fn hasAttr(key: &[]u8): bool;
    fn getAttr(key: &[]u8): (&[]u8)?;
}

export class Document {
    allocator: std.mem.Allocator,
    nodes: std.ArrayListUnmanaged(*ASTNode),
    fn init(allocator: std.mem.Allocator): Document;
    fn deinit(_: auto);
    fn count(): usize;
    fn slice(): &[]&mut ASTNode;
}

export class ParseOptions {
    components: (&[]&[]u8)?,
    allowed_tags: (&[]&[]u8)?,
    allowed_tags_fn: (&(&[]u8) => bool)?,
}

export fn isWhitespace(c: u8): bool;
export fn isWhitespaceOnly(s: &[]u8): bool;
export fn isTagStartChar(c: u8): bool;
export fn isRawTextTag(name: &[]u8): bool;
export fn sliceContainsName(list: &[]&[]u8, name: &[]u8): bool;
export fn extractTagName(tag: &[]u8): (&[]u8)?;
export fn isUnquotedAttrChar(c: u8): bool;
export fn parseTag(allocator: std.mem.Allocator, tag: &[]u8): !&mut ASTNode;
export class TagMatch {
    index: usize,
    len: usize,
}

export fn findNextTagMatch(html: &[]u8, start_pos: usize): TagMatch?;
export fn replaceSentinelInPlace(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export fn restoreSentinels(allocator: std.mem.Allocator, nodes: &[]&mut ASTNode): !bool;
export fn countChar(s: &[]u8, ch: u8): usize;
export fn isTagAllowed(name: &[]u8, options: ParseOptions): bool;
export fn parse(allocator: std.mem.Allocator, html_input: &[]u8, options: ParseOptions): !Document;
export fn appendAttrString(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), attrs: &[]Attr): !bool;
export fn appendStringifyNode(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), node: &ASTNode): !bool;
export fn stringify(allocator: std.mem.Allocator, nodes: &[]&mut ASTNode): ![]u8;
export class HTML {
    fn parseHtml(allocator: std.mem.Allocator, html: &[]u8, options: ParseOptions): !Document;
    fn stringifyHtml(allocator: std.mem.Allocator, nodes: &[]&mut ASTNode): ![]u8;
}

