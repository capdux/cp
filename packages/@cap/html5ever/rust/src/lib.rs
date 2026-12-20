use std::cell::RefCell;
use std::default::Default;
use std::ptr;
use std::rc::Rc;
use std::slice;

use html5ever::interface::QualName;
use html5ever::serialize::{serialize, SerializeOpts, TraversalScope};
use html5ever::tendril::{StrTendril, TendrilSink};
use html5ever::{local_name, ns, parse_document, Attribute, ParseOpts};
use markup5ever_rcdom::{Handle, Node, NodeData, RcDom, SerializableHandle};

unsafe fn write_out_string(s: String, out_ptr: *mut *mut u8, out_len: *mut usize) {
    if out_ptr.is_null() || out_len.is_null() {
        return;
    }
    let mut boxed: Box<[u8]> = s.into_bytes().into_boxed_slice();
    let len = boxed.len();
    let ptr = boxed.as_mut_ptr();
    std::mem::forget(boxed);
    *out_ptr = ptr;
    *out_len = len;
}

unsafe fn write_out_empty(out_ptr: *mut *mut u8, out_len: *mut usize) {
    if !out_ptr.is_null() {
        *out_ptr = ptr::null_mut();
    }
    if !out_len.is_null() {
        *out_len = 0;
    }
}

unsafe fn read_utf8<'a>(ptr: *const u8, len: usize) -> Result<&'a str, String> {
    if len == 0 {
        return Ok("");
    }
    if ptr.is_null() {
        return Err("null pointer with non-zero length".to_string());
    }
    let bytes = slice::from_raw_parts(ptr, len);
    std::str::from_utf8(bytes).map_err(|e| format!("invalid utf-8: {}", e))
}

fn parse_html(html: &str) -> RcDom {
    parse_document(RcDom::default(), ParseOpts::default()).one(StrTendril::from(html))
}

fn serialize_dom(dom: &RcDom) -> Result<String, String> {
    let mut bytes: Vec<u8> = Vec::new();
    let document: SerializableHandle = dom.document.clone().into();
    let opts = SerializeOpts {
        traversal_scope: TraversalScope::ChildrenOnly(None),
        ..Default::default()
    };
    serialize(&mut bytes, &document, opts).map_err(|e| format!("serialize error: {}", e))?;
    String::from_utf8(bytes).map_err(|e| format!("utf8 error: {}", e))
}

fn make_attr(name: &str, value: &str) -> Attribute {
    Attribute {
        name: QualName::new(None, ns!(), name.into()),
        value: StrTendril::from(value),
    }
}

fn make_element(tag: &str, attrs: Vec<Attribute>) -> Handle {
    Node::new(NodeData::Element {
        name: QualName::new(None, ns!(html), tag.into()),
        attrs: RefCell::new(attrs),
        template_contents: RefCell::new(None),
        mathml_annotation_xml_integration_point: false,
    })
}

fn make_text(content: &str) -> Handle {
    Node::new(NodeData::Text {
        contents: RefCell::new(StrTendril::from(content)),
    })
}

fn find_element(node: &Handle, tag_name: &str) -> Option<Handle> {
    if let NodeData::Element { ref name, .. } = node.data {
        if (&*name.local).eq_ignore_ascii_case(tag_name) {
            return Some(node.clone());
        }
    }
    for child in node.children.borrow().iter() {
        if let Some(found) = find_element(child, tag_name) {
            return Some(found);
        }
    }
    None
}

fn get_attr(node: &Handle, attr_name: &str) -> Option<String> {
    if let NodeData::Element { ref attrs, .. } = node.data {
        for attr in attrs.borrow().iter() {
            if (&*attr.name.local).eq_ignore_ascii_case(attr_name) {
                return Some(attr.value.to_string());
            }
        }
    }
    None
}

fn set_attr(node: &Handle, attr_name: &str, value: &str) {
    if let NodeData::Element { ref attrs, .. } = node.data {
        let mut attrs_mut = attrs.borrow_mut();
        for attr in attrs_mut.iter_mut() {
            if (&*attr.name.local).eq_ignore_ascii_case(attr_name) {
                attr.value = StrTendril::from(value);
                return;
            }
        }
        attrs_mut.push(make_attr(attr_name, value));
    }
}

fn append_child(parent: &Handle, child: Handle) {
    child.parent.set(Some(Rc::downgrade(parent)));
    parent.children.borrow_mut().push(child);
}

fn prepend_child(parent: &Handle, child: Handle) {
    child.parent.set(Some(Rc::downgrade(parent)));
    parent.children.borrow_mut().insert(0, child);
}

fn rewrite_index_html_impl(
    html: &str,
    base_href: &str,
    importmap_json: &str,
    css_href: &str,
    entry_script: &str,
) -> Result<String, String> {
    let dom = parse_html(html);

    let html_el = match find_element(&dom.document, "html") {
        Some(el) => el,
        None => {
            let el = make_element("html", Vec::new());
            append_child(&dom.document, el.clone());
            el
        }
    };

    let head_el = match find_element(&html_el, "head") {
        Some(el) => el,
        None => {
            let el = make_element("head", Vec::new());
            prepend_child(&html_el, el.clone());
            el
        }
    };

    let body_el = match find_element(&html_el, "body") {
        Some(el) => el,
        None => {
            let el = make_element("body", Vec::new());
            append_child(&html_el, el.clone());
            el
        }
    };

    // 1. <base href="...">
    if !base_href.is_empty() {
        if let Some(base_el) = find_element(&head_el, "base") {
            set_attr(&base_el, "href", base_href);
        } else {
            let base_el = make_element("base", vec![make_attr("href", base_href)]);
            prepend_child(&head_el, base_el);
        }
    }

    // 2. <script type="importmap">...</script>
    if !importmap_json.is_empty() {
        let mut updated = false;
        for child in head_el.children.borrow().iter() {
            if let NodeData::Element { ref name, .. } = child.data {
                if name.local == local_name!("script") {
                    if let Some(t) = get_attr(child, "type") {
                        if t.eq_ignore_ascii_case("importmap") {
                            child.children.borrow_mut().clear();
                            let txt = make_text(importmap_json);
                            append_child(child, txt);
                            updated = true;
                            break;
                        }
                    }
                }
            }
        }
        if !updated {
            let script_el = make_element("script", vec![make_attr("type", "importmap")]);
            append_child(&script_el, make_text(importmap_json));
            append_child(&head_el, script_el);
        }
    }

    // 3. <link rel="stylesheet" href="...">
    if !css_href.is_empty() {
        let mut exists = false;
        for child in head_el.children.borrow().iter() {
            if let NodeData::Element { ref name, .. } = child.data {
                if name.local == local_name!("link") {
                    let rel = get_attr(child, "rel").unwrap_or_default();
                    let href = get_attr(child, "href").unwrap_or_default();
                    if rel.eq_ignore_ascii_case("stylesheet") && href == css_href {
                        exists = true;
                        break;
                    }
                }
            }
        }
        if !exists {
            let link_el = make_element(
                "link",
                vec![make_attr("rel", "stylesheet"), make_attr("href", css_href)],
            );
            append_child(&head_el, link_el);
        }
    }

    // 4. <script type="module" src="..."></script>
    if !entry_script.is_empty() {
        let mut exists = false;
        fn has_module_script(node: &Handle, target_src: &str) -> bool {
            if let NodeData::Element { ref name, .. } = node.data {
                if name.local == local_name!("script") {
                    let t = get_attr(node, "type").unwrap_or_default();
                    let src = get_attr(node, "src").unwrap_or_default();
                    if t.eq_ignore_ascii_case("module") && src == target_src {
                        return true;
                    }
                }
            }
            for child in node.children.borrow().iter() {
                if has_module_script(child, target_src) {
                    return true;
                }
            }
            false
        }
        if has_module_script(&dom.document, entry_script) {
            exists = true;
        }
        if !exists {
            let script_el = make_element(
                "script",
                vec![make_attr("type", "module"), make_attr("src", entry_script)],
            );
            append_child(&body_el, script_el);
        }
    }

    serialize_dom(&dom)
}

fn json_escape(s: &str, out: &mut String) {
    out.push('"');
    for ch in s.chars() {
        match ch {
            '"' => out.push_str("\\\""),
            '\\' => out.push_str("\\\\"),
            '\n' => out.push_str("\\n"),
            '\r' => out.push_str("\\r"),
            '\t' => out.push_str("\\t"),
            c if (c as u32) < 0x20 => {
                use std::fmt::Write;
                let _ = write!(out, "\\u{:04x}", c as u32);
            }
            c => out.push(c),
        }
    }
    out.push('"');
}

fn collect_links(node: &Handle, links: &mut Vec<(&'static str, &'static str, String)>) {
    if let NodeData::Element { ref name, .. } = node.data {
        let tag: &str = &*name.local;
        if tag.eq_ignore_ascii_case("script") {
            if let Some(src) = get_attr(node, "src") {
                links.push(("script", "src", src));
            }
        } else if tag.eq_ignore_ascii_case("link") {
            if let Some(href) = get_attr(node, "href") {
                links.push(("link", "href", href));
            }
        } else if tag.eq_ignore_ascii_case("img") {
            if let Some(src) = get_attr(node, "src") {
                links.push(("img", "src", src));
            }
        }
    }
    for child in node.children.borrow().iter() {
        collect_links(child, links);
    }
}

fn extract_links_json(html: &str) -> String {
    let dom = parse_html(html);
    let mut links = Vec::new();
    collect_links(&dom.document, &mut links);

    let mut out = String::from("[");
    for (idx, (tag, attr, url)) in links.iter().enumerate() {
        if idx > 0 {
            out.push(',');
        }
        out.push_str("{\"tag\":");
        json_escape(tag, &mut out);
        out.push_str(",\"attr\":");
        json_escape(attr, &mut out);
        out.push_str(",\"url\":");
        json_escape(url, &mut out);
        out.push('}');
    }
    out.push(']');
    out
}

#[no_mangle]
pub unsafe extern "C" fn cp_html5ever_free_str(ptr: *mut u8, len: usize) {
    if ptr.is_null() || len == 0 {
        return;
    }
    let slice_ptr = ptr::slice_from_raw_parts_mut(ptr, len);
    drop(Box::from_raw(slice_ptr));
}

#[no_mangle]
pub extern "C" fn cp_html5ever_version(out_ptr: *mut *const u8, out_len: *mut usize) {
    const VER: &str = "html5ever-0.40.1";
    unsafe {
        if !out_ptr.is_null() {
            *out_ptr = VER.as_ptr();
        }
        if !out_len.is_null() {
            *out_len = VER.len();
        }
    }
}

#[no_mangle]
pub unsafe extern "C" fn cp_html5ever_parse_serialize(
    html_ptr: *const u8,
    html_len: usize,
    out_ptr: *mut *mut u8,
    out_len: *mut usize,
) -> i32 {
    write_out_empty(out_ptr, out_len);

    let result = std::panic::catch_unwind(|| -> Result<String, String> {
        let html = read_utf8(html_ptr, html_len)?;
        let dom = parse_html(html);
        serialize_dom(&dom)
    });

    match result {
        Ok(Ok(serialized)) => {
            write_out_string(serialized, out_ptr, out_len);
            0
        }
        Ok(Err(_)) => 1,
        Err(_) => 2,
    }
}

#[no_mangle]
pub unsafe extern "C" fn cp_html5ever_rewrite_index_html(
    html_ptr: *const u8,
    html_len: usize,
    base_href_ptr: *const u8,
    base_href_len: usize,
    importmap_json_ptr: *const u8,
    importmap_json_len: usize,
    css_href_ptr: *const u8,
    css_href_len: usize,
    entry_script_ptr: *const u8,
    entry_script_len: usize,
    out_ptr: *mut *mut u8,
    out_len: *mut usize,
) -> i32 {
    write_out_empty(out_ptr, out_len);

    let result = std::panic::catch_unwind(|| -> Result<String, String> {
        let html = read_utf8(html_ptr, html_len)?;
        let base_href = read_utf8(base_href_ptr, base_href_len)?;
        let importmap_json = read_utf8(importmap_json_ptr, importmap_json_len)?;
        let css_href = read_utf8(css_href_ptr, css_href_len)?;
        let entry_script = read_utf8(entry_script_ptr, entry_script_len)?;
        rewrite_index_html_impl(html, base_href, importmap_json, css_href, entry_script)
    });

    match result {
        Ok(Ok(rewritten)) => {
            write_out_string(rewritten, out_ptr, out_len);
            0
        }
        Ok(Err(_)) => 1,
        Err(_) => 2,
    }
}

#[no_mangle]
pub unsafe extern "C" fn cp_html5ever_extract_links(
    html_ptr: *const u8,
    html_len: usize,
    out_ptr: *mut *mut u8,
    out_len: *mut usize,
) -> i32 {
    write_out_empty(out_ptr, out_len);

    let result = std::panic::catch_unwind(|| -> Result<String, String> {
        let html = read_utf8(html_ptr, html_len)?;
        Ok(extract_links_json(html))
    });

    match result {
        Ok(Ok(json)) => {
            write_out_string(json, out_ptr, out_len);
            0
        }
        Ok(Err(_)) => 1,
        Err(_) => 2,
    }
}
