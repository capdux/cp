use std::cell::RefCell;
use std::fmt::Write;
use std::ptr;
use std::slice;

use markup5ever::buffer_queue::BufferQueue;
use xml5ever::tendril::StrTendril;
use xml5ever::tokenizer::{ProcessResult, TagKind, Token, TokenSink, XmlTokenizer, XmlTokenizerOpts};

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

#[no_mangle]
pub unsafe extern "C" fn cp_xml5ever_free(ptr: *mut u8, len: usize) {
    if ptr.is_null() || len == 0 {
        return;
    }
    let slice_ptr = ptr::slice_from_raw_parts_mut(ptr, len);
    drop(Box::from_raw(slice_ptr));
}

#[no_mangle]
pub extern "C" fn cp_xml5ever_version(out_ptr: *mut *const u8, out_len: *mut usize) {
    const VER: &str = "xml5ever-0.40.0";
    unsafe {
        if !out_ptr.is_null() {
            *out_ptr = VER.as_ptr();
        }
        if !out_len.is_null() {
            *out_len = VER.len();
        }
    }
}

struct TokenCollector {
    out: RefCell<String>,
    text_only: bool,
}

impl TokenSink for TokenCollector {
    type Handle = ();

    fn process_token(&self, token: Token) -> ProcessResult<Self::Handle> {
        let mut out = self.out.borrow_mut();
        if self.text_only {
            if let Token::Characters(text) = token {
                out.push_str(&text);
            }
            return ProcessResult::Continue;
        }

        match token {
            Token::Tag(tag) => {
                let kind = match tag.kind {
                    TagKind::StartTag => "START",
                    TagKind::EndTag => "END",
                    TagKind::EmptyTag => "EMPTY",
                    TagKind::ShortTag => "SHORT",
                };
                let _ = write!(out, "{} {}", kind, tag.name.local);
                for attr in &tag.attrs {
                    let _ = write!(out, " {}=\"{}\"", attr.name.local, attr.value);
                }
                out.push('\n');
            }
            Token::Characters(text) => {
                let trimmed = text.trim();
                if !trimmed.is_empty() {
                    let _ = writeln!(out, "TEXT {}", trimmed);
                }
            }
            Token::Comment(c) => {
                let _ = writeln!(out, "COMMENT {}", c);
            }
            Token::ProcessingInstruction(pi) => {
                let _ = writeln!(out, "PI {} {}", pi.target, pi.data);
            }
            Token::Doctype(dt) => {
                let name = dt.name.as_deref().unwrap_or("");
                let _ = writeln!(out, "DOCTYPE {}", name);
            }
            Token::ParseError(err) => {
                let _ = writeln!(out, "ERROR {}", err);
            }
            Token::EndOfFile | Token::NullCharacter => {}
        }
        ProcessResult::Continue
    }
}

fn run_tokenizer(xml: &str, text_only: bool) -> String {
    let sink = TokenCollector {
        out: RefCell::new(String::new()),
        text_only,
    };
    let tok = XmlTokenizer::new(sink, XmlTokenizerOpts::default());
    let input = BufferQueue::default();
    input.push_back(StrTendril::from(xml));
    let _ = tok.feed(&input);
    tok.end();
    tok.sink.out.into_inner()
}

/// Tokenize XML5 input using Servo's xml5ever and return newline-delimited token events.
#[no_mangle]
pub unsafe extern "C" fn cp_xml5ever_tokenize(
    xml_ptr: *const u8,
    xml_len: usize,
    out_tokens_ptr: *mut *mut u8,
    out_tokens_len: *mut usize,
    out_err_ptr: *mut *mut u8,
    out_err_len: *mut usize,
) -> i32 {
    write_out_empty(out_tokens_ptr, out_tokens_len);
    write_out_empty(out_err_ptr, out_err_len);

    let result = std::panic::catch_unwind(|| -> Result<String, String> {
        let xml = read_utf8(xml_ptr, xml_len)?;
        Ok(run_tokenizer(xml, false))
    });

    match result {
        Ok(Ok(tokens)) => {
            write_out_string(tokens, out_tokens_ptr, out_tokens_len);
            0
        }
        Ok(Err(e)) => {
            write_out_string(e, out_err_ptr, out_err_len);
            1
        }
        Err(_) => {
            write_out_string("xml5ever panic during tokenize".to_string(), out_err_ptr, out_err_len);
            2
        }
    }
}

/// Extract concatenated text content from an XML5 document using xml5ever.
#[no_mangle]
pub unsafe extern "C" fn cp_xml5ever_extract_text(
    xml_ptr: *const u8,
    xml_len: usize,
    out_text_ptr: *mut *mut u8,
    out_text_len: *mut usize,
    out_err_ptr: *mut *mut u8,
    out_err_len: *mut usize,
) -> i32 {
    write_out_empty(out_text_ptr, out_text_len);
    write_out_empty(out_err_ptr, out_err_len);

    let result = std::panic::catch_unwind(|| -> Result<String, String> {
        let xml = read_utf8(xml_ptr, xml_len)?;
        Ok(run_tokenizer(xml, true))
    });

    match result {
        Ok(Ok(text)) => {
            write_out_string(text, out_text_ptr, out_text_len);
            0
        }
        Ok(Err(e)) => {
            write_out_string(e, out_err_ptr, out_err_len);
            1
        }
        Err(_) => {
            write_out_string("xml5ever panic during extract_text".to_string(), out_err_ptr, out_err_len);
            2
        }
    }
}
