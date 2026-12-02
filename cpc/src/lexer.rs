use logos::Logos;

#[derive(Logos, Debug, PartialEq, Clone)]
#[logos(skip r"[ \t\n\f]+|//[^\n]*|/\*([^*]|\*[^/])*\*/")] // Skip whitespace and comments
pub enum Token {
    // --- Keywords ---
    #[token("let")]
    Let,
    #[token("var")]
    Var,
    #[token("threadlocal")]
    ThreadLocal,
    #[token("const")]
    Const,
    #[token("match")]
    Match,
    #[token("switch")]
    Switch,
    #[token("try")]
    Try,
    #[token("catch")]
    Catch,
    #[token("null")]
    Null,
    #[token("dyn")]
    Dyn,
    #[token("if")]
    If,
    #[token("else")]
    Else,
    #[token("while")]
    While,
    #[token("return")]
    Return,
    #[token("break")]
    Break,
    #[token("continue")]
    Continue,
    #[token("mut")]
    Mut,
    #[token("move")]
    Move,
    #[token("own")]
    Own,
    #[token("ref")]
    Ref,
    #[token("struct")]
    Struct,
    #[token("static")]
    Static,
    #[token("unsafe")]
    Unsafe,
    #[token("super")]
    Super,
    #[token("meta")]
    Meta,
    #[token("dec")]
    Dec,
    #[token("macro")]
    Macro,

    #[token("export")]
    Export,
    #[token("pub")]
    Pub,
    #[token("priv")]
    #[token("private")]
    Private,
    #[token("undefined")]
    Undefined,
    #[token("import")]
    Import,
    #[token("from")]
    From,
    #[token("type")]
    TypeKw,
    #[token("as")]
    As,
    #[token("async")]
    Async,
    #[token("await")]
    Await,
    #[token("fn")]
    Fn,
    #[token("class")]
    Class,
    #[token("union")]
    Union,
    #[token("trait")]
    Trait,
    #[token("impl")]
    Impl,
    #[token("for")]
    For,
    #[token("of")]
    Of,
    #[token("in")]
    In,
    #[token("enum")]
    Enum,
    #[token("interface")]
    Interface,
    #[token("extends")]
    Extends,
    #[token("implements")]
    Implements,
    #[token("new")]
    New,
    #[token("error")]
    #[token("err")]
    #[token("Error")]
    #[token("Err")]
    ErrorKw,
    #[token("defer")]
    Defer,
    #[token("errdefer")]
    ErrDefer,
    #[token("arena")]
    Arena,
    #[token("fuzz")]
    Fuzz,
    #[token("void")]
    Void,
    #[token("any")]
    Any,
    #[token("auto")]
    #[token("anytype")]
    Auto,

    // --- Types (RFC-001 4.1) ---
    #[token("u8")]
    U8,
    #[token("i8")]
    I8,
    #[token("u16")]
    U16,
    #[token("i16")]
    I16,
    #[token("i32")]
    I32,
    #[token("u32")]
    U32,
    #[token("i64")]
    I64,
    #[token("u64")]
    U64,
    #[token("i128")]
    I128,
    #[token("u128")]
    U128,
    #[token("f32")]
    F32,
    #[token("f64")]
    F64,
    #[token("isize")]
    ISize,
    #[token("usize")]
    USize,
    #[token("bool")]
    Bool,
    #[token("string")]
    String,
    #[token("cstr")]
    CStr,

    // --- Literals ---
    #[regex(r#"@"([^"\\]|\\.)*""#, |lex| lex.slice().to_string())]
    #[regex(r"(\$\{?[a-zA-Z0-9_]+\}?|#?[a-zA-Z_])(\$\{?[a-zA-Z0-9_]+\}?|[a-zA-Z0-9_])*", |lex| lex.slice().to_string())]
    Ident(String),
    #[regex(r"0[xX][0-9a-fA-F][0-9a-fA-F_]*n?", |lex| {
        let raw = lex.slice().trim_end_matches('n');
        let s: String = raw[2..].chars().filter(|&c| c != '_').collect();
        i128::from_str_radix(&s, 16).ok()
    })]
    #[regex(r"0[bB][01][01_]*n?", |lex| {
        let raw = lex.slice().trim_end_matches('n');
        let s: String = raw[2..].chars().filter(|&c| c != '_').collect();
        i128::from_str_radix(&s, 2).ok()
    })]
    #[regex(r"0[oO][0-7][0-7_]*n?", |lex| {
        let raw = lex.slice().trim_end_matches('n');
        let s: String = raw[2..].chars().filter(|&c| c != '_').collect();
        i128::from_str_radix(&s, 8).ok()
    })]
    #[regex(r"[0-9][0-9_]*n?", |lex| {
        let raw = lex.slice().trim_end_matches('n');
        let s: String = raw.chars().filter(|&c| c != '_').collect();
        s.parse::<i128>().ok()
    })]
    #[regex(r"'([^'\\]|\\x[0-9a-fA-F]{2}|\\u\{[0-9a-fA-F]+\}|\\.)'", |lex| {
        let s = lex.slice();
        let content = &s[1..s.len()-1];
        if content.starts_with("\\x") && content.len() == 4 {
            u8::from_str_radix(&content[2..], 16).ok().map(|b| b as i128)
        } else if content.starts_with("\\u{") && content.ends_with('}') {
            u32::from_str_radix(&content[3..content.len()-1], 16).ok().map(|c| c as i128)
        } else if content.starts_with('\\') {
            match content {
                "\\n" => Some(b'\n' as i128),
                "\\r" => Some(b'\r' as i128),
                "\\t" => Some(b'\t' as i128),
                "\\0" => Some(0),
                "\\\\" => Some(b'\\' as i128),
                "\\'" => Some(b'\'' as i128),
                _ if content.len() == 2 => Some(content.as_bytes()[1] as i128),
                _ => None,
            }
        } else {
            content.chars().next().map(|c| c as i128)
        }
    })]
    IntLiteral(i128),
    #[regex(r"([0-9][0-9_]*)?\.[0-9][0-9_]*([eE][+-]?[0-9][0-9_]*)?", |lex| {
        let s: String = lex.slice().chars().filter(|&c| c != '_').collect();
        s.parse::<f64>().ok()
    })]
    #[regex(r"[0-9][0-9_]*[eE][+-]?[0-9][0-9_]*", |lex| {
        let s: String = lex.slice().chars().filter(|&c| c != '_').collect();
        s.parse::<f64>().ok()
    })]
    FloatLiteral(f64),
    #[regex(r#""([^"\\]|\\.)*""#, |lex| {
        let s = lex.slice();
        s[1..s.len()-1].to_string()
    })]
    #[regex(r"\\\\[^\n]*", |lex| {
        let mut out = lex.slice()[2..]
            .trim_end_matches('\r')
            .replace('\\', "\\\\")
            .replace('"', "\\\"");
        loop {
            let rem = lex.remainder();
            let bytes = rem.as_bytes();
            let mut i = 0;
            if i < bytes.len() && bytes[i] == b'\r' {
                i += 1;
            }
            if i < bytes.len() && bytes[i] == b'\n' {
                i += 1;
            } else {
                break;
            }
            while i < bytes.len() && (bytes[i] == b' ' || bytes[i] == b'\t') {
                i += 1;
            }
            if i + 1 < bytes.len() && bytes[i] == b'\\' && bytes[i + 1] == b'\\' {
                let content_start = i + 2;
                let mut line_end = content_start;
                while line_end < bytes.len() && bytes[line_end] != b'\n' {
                    line_end += 1;
                }
                let line = rem[content_start..line_end]
                    .trim_end_matches('\r')
                    .replace('\\', "\\\\")
                    .replace('"', "\\\"");
                out.push_str("\\n");
                out.push_str(&line);
                lex.bump(line_end);
            } else {
                break;
            }
        }
        out
    })]
    StringLiteral(String),
    #[regex(r#"`([^`\\]|\\.)*`"#, |lex| {
        let s = lex.slice();
        s[1..s.len()-1].to_string()
    })]
    TemplateStringRaw(String),

    // --- Operators & Punctuation ---
    #[token("=")]
    Assign,
    #[token("+=")]
    PlusAssign,
    #[token("-=")]
    MinusAssign,
    #[token("*=")]
    StarAssign,
    #[token("/=")]
    SlashAssign,
    #[token("%=")]
    PercentAssign,
    #[token("&=")]
    AmpAssign,
    #[token("|=")]
    PipeAssign,
    #[token("^=")]
    CaretAssign,
    #[token("<<=")]
    ShlAssign,
    #[token(">>=")]
    ShrAssign,
    #[token("??=")]
    QuestionQuestionAssign,
    #[token("<<")]
    Shl,
    #[token(">>")]
    Shr,
    #[token("&&")]
    AmpAmp,
    #[token("||")]
    PipePipe,
    #[token("%")]
    Percent,
    #[token("^")]
    Caret,
    #[token("~")]
    Tilde,
    #[token("+%=")]
    WrappingAddAssign,
    #[token("-%=")]
    WrappingSubAssign,
    #[token("*%=")]
    WrappingMulAssign,
    #[token("+|=")]
    SaturatingAddAssign,
    #[token("-|=")]
    SaturatingSubAssign,
    #[token("*|=")]
    SaturatingMulAssign,
    #[token("<<|=")]
    SaturatingShlAssign,
    #[token("+%")]
    WrappingAdd,
    #[token("-%")]
    WrappingSub,
    #[token("*%")]
    WrappingMul,
    #[token("+|")]
    SaturatingAdd,
    #[token("-|")]
    SaturatingSub,
    #[token("*|")]
    SaturatingMul,
    #[token("<<|")]
    SaturatingShl,
    #[token("++")]
    PlusPlus,
    #[token("+")]
    Plus,
    #[token("-")]
    Minus,
    #[token("*")]
    Star,
    #[token("/")]
    Slash,
    #[token("==")]
    Eq,
    #[token("!=")]
    NotEq,
    #[token("<")]
    Less,
    #[token(">")]
    Greater,
    #[token("<=")]
    LessEq,
    #[token(">=")]
    GreaterEq,
    #[token("??")]
    QuestionQuestion,
    #[token("?.")]
    QuestionDot,
    #[token(".?")]
    DotQuestion,
    #[token("?")]
    Question, // Error bubbling / fallback
    #[token("!")]
    Bang,
    #[token("...")]
    DotDotDot,
    #[token("..=")]
    DotDotEq,
    #[token("..")]
    DotDot, // Slices / Ranges
    #[token("=>")]
    FatArrow,
    #[token("->")]
    Arrow,
    #[token("(")]
    LParen,
    #[token(")")]
    RParen,
    #[token("#{")]
    HashLBrace,
    #[token("{")]
    LBrace,
    #[token("}")]
    RBrace,
    #[token("[")]
    LBracket,
    #[token("]")]
    RBracket,
    #[token(",")]
    Comma,
    #[token(":")]
    Colon,
    #[token(":=")]
    ColonAssign,
    #[token(";")]
    Semicolon,
    #[token(".")]
    Dot,
    #[token("@")]
    At,
    #[token("&")]
    Ampersand,
    #[token("$")]
    Dollar,
    #[token("#")]
    Hash,
    #[token("|>")]
    Pipeline,
    #[token("|")]
    Pipe,

    // --- Zig Escape Hatch ---
    #[token("__zig__")]
    #[token("zig")]
    ZigEscape,

    // Error handling
    Error,
}

#[derive(Clone)]
pub struct Lexer<'a> {
    inner: logos::Lexer<'a, Token>,
    base_offset: usize,
    err_count: usize,
}

pub static QUIET_LEXER: std::sync::atomic::AtomicBool = std::sync::atomic::AtomicBool::new(false);

impl<'a> Lexer<'a> {
    pub fn new(input: &'a str) -> Self {
        Self {
            inner: Token::lexer(input),
            base_offset: 0,
            err_count: 0,
        }
    }

    pub fn reset_at(&mut self, full_input: &'a str, offset: usize) {
        self.inner = Token::lexer(&full_input[offset..]);
        self.base_offset = offset;
    }
}

impl<'a> Iterator for Lexer<'a> {
    type Item = (Token, std::ops::Range<usize>);

    fn next(&mut self) -> Option<Self::Item> {
        let token_result = self.inner.next()?;
        let token = match token_result {
            Ok(t) => t,
            Err(_) => {
                if !QUIET_LEXER.load(std::sync::atomic::Ordering::Relaxed) {
                    self.err_count += 1;
                    if self.err_count <= 5 {
                        eprintln!(
                            "Lexer Error: Unknown slice '{s}' at {span:?}",
                            s = self.inner.slice(),
                            span = self.inner.span()
                        );
                    } else if self.err_count == 6 {
                        eprintln!("Lexer Error: (further lexer errors suppressed)");
                    }
                }
                Token::Error
            }
        };
        let mut span = self.inner.span();
        span.start += self.base_offset;
        span.end += self.base_offset;
        Some((token, span))
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_basic_lexing() {
        let input = "let x: i32 = 42;";
        let mut lexer = Lexer::new(input);

        assert_eq!(lexer.next().unwrap().0, Token::Let);
        assert_eq!(lexer.next().unwrap().0, Token::Ident("x".to_string()));
        assert_eq!(lexer.next().unwrap().0, Token::Colon);
        assert_eq!(lexer.next().unwrap().0, Token::I32);
        assert_eq!(lexer.next().unwrap().0, Token::Assign);
        assert_eq!(lexer.next().unwrap().0, Token::IntLiteral(42));
        assert_eq!(lexer.next().unwrap().0, Token::Semicolon);
    }

    #[test]
    fn test_rfc_features() {
        let input = "spawn aiWorker(); match result { Ok(v) => reply(v), Err(_) => ? }";
        let lexer = Lexer::new(input);

        // Simplified check
        let tokens: Vec<Token> = lexer.map(|(t, _)| t).collect();

        assert!(tokens.contains(&Token::Match));
        assert!(tokens.contains(&Token::FatArrow));
        assert!(tokens.contains(&Token::Question));
    }
}
