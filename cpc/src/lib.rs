pub mod ast;
pub mod ast_visitor;
pub mod brief;
pub mod caps;
pub mod codegen;
pub mod daemon;
pub mod dcp;
pub mod deadcode;
pub mod diagnostic;
pub mod formatter;
pub mod incremental;
pub mod lexer;
pub mod limits;
pub mod lsp;
pub mod mcp;
pub mod migrate;
pub mod modular;
pub mod parser;
pub mod resolver;
pub mod scratch;
pub mod sema;
pub mod source_map;
pub mod strict;
pub mod symgraph;

pub use lexer::{Lexer, Token};

#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash, serde::Serialize, serde::Deserialize)]
pub struct Span {
    pub start: usize,
    pub end: usize,
}

impl From<std::ops::Range<usize>> for Span {
    fn from(range: std::ops::Range<usize>) -> Self {
        Self {
            start: range.start,
            end: range.end,
        }
    }
}
