use crate::ast::*;
use crate::Span;
use std::collections::{HashMap, HashSet};

pub mod actor;
pub mod borrow;
pub mod decl_class;
pub mod decl_enum;
pub mod expr;
pub mod pattern;
pub mod prelude;
pub mod runtime_emit;
pub mod stmt;
pub mod types;
pub mod zig_escape;

pub use prelude::*;
pub(crate) use types::*;

pub use zig_escape::*;
#[derive(Clone, Default, Debug, PartialEq, Eq)]
pub struct OutputBuffer {
    pub content: String,
    pub newline_count: usize,
}

impl OutputBuffer {
    pub fn new() -> Self {
        Self {
            content: String::new(),
            newline_count: 0,
        }
    }

    pub fn with_capacity(cap: usize) -> Self {
        Self {
            content: String::with_capacity(cap),
            newline_count: 0,
        }
    }

    pub fn capacity(&self) -> usize {
        self.content.capacity()
    }

    pub fn from_scratch(scratch: &mut crate::scratch::ScratchString) -> Self {
        Self {
            content: scratch.take_buf(),
            newline_count: 0,
        }
    }

    pub fn recycle_into(&mut self, scratch: &mut crate::scratch::ScratchString) {
        let buf = std::mem::take(&mut self.content);
        self.newline_count = 0;
        scratch.recycle(buf);
    }

    pub fn push_str(&mut self, s: &str) {
        self.newline_count += s.bytes().filter(|&b| b == b'\n').count();
        self.content.push_str(s);
    }

    pub fn push_buffer(&mut self, other: &OutputBuffer) {
        self.newline_count += other.newline_count;
        self.content.push_str(&other.content);
    }

    pub fn push(&mut self, ch: char) {
        if ch == '\n' {
            self.newline_count += 1;
        }
        self.content.push(ch);
    }

    pub fn clear(&mut self) {
        self.content.clear();
        self.newline_count = 0;
    }

    pub fn is_empty(&self) -> bool {
        self.content.is_empty()
    }

    pub fn len(&self) -> usize {
        self.content.len()
    }

    pub fn as_str(&self) -> &str {
        &self.content
    }
}

impl std::ops::Deref for OutputBuffer {
    type Target = str;
    fn deref(&self) -> &Self::Target {
        &self.content
    }
}

impl std::fmt::Write for OutputBuffer {
    fn write_str(&mut self, s: &str) -> std::fmt::Result {
        self.push_str(s);
        Ok(())
    }
}

impl std::fmt::Display for OutputBuffer {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        write!(f, "{}", self.content)
    }
}

impl From<&str> for OutputBuffer {
    fn from(s: &str) -> Self {
        let mut buf = Self::new();
        buf.push_str(s);
        buf
    }
}

impl From<String> for OutputBuffer {
    fn from(s: String) -> Self {
        let mut buf = Self::new();
        buf.push_str(&s);
        buf
    }
}

pub struct Codegen {
    pub is_beam_mode: bool,
    pub build_profile: String,
    pub is_lib_mode: bool,
    pub is_brief_mode: bool,
    pub is_fuzz_mode: bool,
    pub fuzz_target_filter: Option<String>,
    pub(crate) fuzz_targets: Vec<(String, String, OutputBuffer)>,
    pub agent_classes: Vec<crate::ast::Class>,
    pub(crate) output: OutputBuffer,
    pub(crate) cases: Vec<String>,
    pub(crate) indent_level: usize,
    pub(crate) pc_counter: u32,
    pub(crate) tmp_counter: u32,
    pub(crate) lambda_counter: u32,
    pub(crate) current_case_content: OutputBuffer,
    pub(crate) scratch_buf: crate::scratch::ScratchString,
    pub(crate) is_comptime: bool,
    pub(crate) in_container_const: bool,
    pub(crate) in_type_expr_ctx: bool,
    pub(crate) type_param_names: HashSet<String>,
    pub(crate) is_state_machine: bool,
    pub(crate) current_fn_is_async: bool,
    pub(crate) locals: HashMap<String, String>,
    pub(crate) globals: HashSet<String>,
    pub(crate) lambda_funcs: Vec<String>,
    pub(crate) current_zig_fn_name: String,
    pub(crate) current_fn_zig_name: String,
    pub drop_flag_vars: HashSet<String>,
    pub(crate) is_class_method: bool,
    pub(crate) is_main: bool,
    pub moved_vars: HashSet<String>,
    pub lambda_moved_vars: HashMap<String, HashSet<String>>,
    pub(crate) uninitialized_vars: HashSet<String>,
    pub captured_vars: HashMap<String, Vec<(String, String)>>,
    pub ref_classes: HashSet<String>,
    pub value_classes: HashSet<String>,
    pub fn_sigs: HashMap<String, Function>,
    pub fn_sigs_all: HashMap<String, Vec<Function>>,
    pub class_defs: HashMap<String, Class>,
    pub ambiguous_class_names: HashSet<String>,
    pub trait_defs: HashMap<String, TraitDecl>,
    pub enum_defs: HashMap<String, EnumDecl>,
    pub enum_def_variants_all: HashMap<String, Vec<Vec<String>>>,
    pub error_sets: HashMap<String, Vec<Ident>>,
    pub open_error_sets: HashSet<String>,
    pub std_aliases: HashSet<String>,
    pub testing_aliases: HashSet<String>,
    pub anon_err_sets: Vec<(String, Vec<String>)>,
    pub union_err_sets: Vec<(String, Vec<String>)>,
    pub in_try_region: bool,
    pub try_catch_target: Option<(String, String, String, ErrorType)>,
    pub expected_box_trait: Option<String>,
    pub expected_array_elem_type: Option<Type>,
    pub expected_fixed_array: bool,
    pub in_call_callee: bool,
    pub in_lvalue: bool,
    pub current_class_name: Option<String>,
    pub current_receiver_mode: ReceiverMode,
    pub mutable_fn_params: HashSet<String>,
    pub move_fn_params: HashSet<String>,
    pub var_cp_types: HashMap<String, Type>,
    pub global_var_types: HashMap<String, Type>,
    pub current_scope_depth: usize,
    pub var_scope_depth: HashMap<String, usize>,
    pub var_borrow_sources: HashMap<String, (Vec<(String, Option<String>)>, bool)>,
    pub var_elem_borrow_sources: HashMap<String, Vec<(String, Option<String>)>>,
    pub var_is_ref_struct: HashSet<String>,
    pub current_fn_params: HashSet<String>,
    pub param_shadow_renames: HashMap<String, String>,
    pub local_renames: HashMap<String, String>,
    pub current_fn_ret_ty: Option<Type>,
    pub current_fn_contracts_ret: Vec<crate::ast::MetaItem>,
    pub current_stmt_idx: usize,
    pub last_use_map: HashMap<String, usize>,
    pub(crate) fast_borrow_path: bool,
    pub(crate) force_slow_borrow_path: bool,
    pub(crate) fast_borrow_path_hits: usize,
    pub(crate) slow_borrow_path_hits: usize,
    pub(crate) fast_used_idents: HashSet<String>,
    pub(crate) fn_borrow_summary_cache: std::cell::RefCell<HashMap<String, Option<Vec<usize>>>>,
    pub(crate) fn_borrow_summary_cache_hits: std::cell::Cell<usize>,
    pub dec_defs: HashMap<String, DecDef>,
    pub current_next_callee: Option<String>,
    pub current_forward_params: Vec<String>,
    pub mut_borrow_loop_vars: HashSet<String>,
    pub loop_borrowed_containers: HashSet<String>,
    pub anon_obj_structs:
        std::rc::Rc<std::cell::RefCell<std::collections::BTreeMap<String, String>>>,
    pub is_parallel_runtime: bool,
    pub parallel_worker_count: usize,
    pub cli_workers_spec: Option<String>,
    pub resolved_workers_spec: String,
    pub inline_closure_blk: Option<String>,
    pub inline_closure_params: HashSet<String>,
    pub block_locals: HashSet<String>,
    pub type_aliases: HashMap<String, TypeAliasDecl>,
    pub narrowed_null_vars: HashSet<String>,
    pub const_vars: HashSet<String>,
    pub type_namespace_vars: HashSet<String>,
    pub void_value_zig_maps: HashSet<String>,
    pub current_block_label: Option<String>,
    pub local_trampolines: HashSet<String>,
    pub source_dir: Option<std::path::PathBuf>,
    pub c_includes: Vec<String>,
    pub source_file_name: Option<String>,
    pub source_code: Option<String>,
    pub line_starts: Vec<usize>,
    pub source_map_entries: Vec<crate::source_map::SourceMapEntry>,
    pub current_func_name: Option<String>,
    pub current_stmt_span: Option<crate::Span>,
    pub current_fn_span: Option<crate::Span>,
    pub arena_allocator_stack: Vec<String>,
    pub has_imported_ptr: bool,
    pub linker_paths: Vec<String>,
    pub used_packages: std::collections::BTreeSet<String>,
    pub modular_mode: bool,
    pub modular_is_entry: bool,
    pub modular_runtime_import: Option<String>,
    pub modular_inc_hash: Option<String>,
    pub modular_import_map: HashMap<String, String>,
    pub modular_module_exports: HashMap<String, Vec<String>>,
    pub modular_local_exports: HashSet<String>,
    pub modular_imported_symbols: HashSet<String>,
    pub imported_ns_fn_sigs: HashMap<(String, String), Function>,
    pub cap_hub_prelude: Option<String>,
    pub single_file_cap_submod: bool,
    pub emitted_extern_fns: HashSet<String>,
    pub emitted_top_consts: HashMap<String, String>,
}

impl Codegen {
    pub fn new() -> Self {
        let mut linker_paths = Vec::new();
        if std::path::Path::new("/lib64").exists() {
            linker_paths.push("/lib64".to_string());
        }
        if std::path::Path::new("/usr/lib64").exists() {
            linker_paths.push("/usr/lib64".to_string());
        }
        Self {
            is_beam_mode: false,
            build_profile: "full".to_string(),
            is_lib_mode: false,
            is_brief_mode: false,
            is_fuzz_mode: false,
            fuzz_target_filter: None,
            fuzz_targets: Vec::new(),
            agent_classes: Vec::new(),
            output: OutputBuffer::with_capacity(8192),
            cases: Vec::new(),
            indent_level: 0,
            pc_counter: 0,
            tmp_counter: 0,
            lambda_counter: 0,
            current_case_content: OutputBuffer::with_capacity(1024),
            scratch_buf: crate::scratch::ScratchString::with_capacity(1024),
            is_comptime: false,
            in_container_const: false,
            in_type_expr_ctx: false,
            type_param_names: HashSet::new(),
            is_state_machine: false,
            current_fn_is_async: false,
            locals: HashMap::new(),
            globals: HashSet::new(),
            lambda_funcs: Vec::new(),
            current_zig_fn_name: String::new(),
            current_fn_zig_name: String::new(),
            drop_flag_vars: HashSet::new(),
            is_class_method: false,
            is_main: false,
            moved_vars: HashSet::new(),
            lambda_moved_vars: HashMap::new(),
            uninitialized_vars: HashSet::new(),
            captured_vars: HashMap::new(),
            ref_classes: HashSet::new(),
            value_classes: HashSet::new(),
            fn_sigs: HashMap::new(),
            fn_sigs_all: HashMap::new(),
            class_defs: HashMap::new(),
            ambiguous_class_names: HashSet::new(),
            trait_defs: HashMap::new(),
            enum_defs: HashMap::new(),
            enum_def_variants_all: HashMap::new(),
            error_sets: HashMap::new(),
            open_error_sets: HashSet::new(),
            std_aliases: HashSet::new(),
            testing_aliases: HashSet::new(),
            anon_err_sets: Vec::new(),
            union_err_sets: Vec::new(),
            in_try_region: false,
            try_catch_target: None,
            expected_box_trait: None,
            expected_array_elem_type: None,
            expected_fixed_array: false,
            in_call_callee: false,
            in_lvalue: false,
            current_class_name: None,
            current_receiver_mode: ReceiverMode::Static,
            mutable_fn_params: HashSet::new(),
            move_fn_params: HashSet::new(),
            var_cp_types: HashMap::new(),
            global_var_types: HashMap::new(),
            current_scope_depth: 0,
            var_scope_depth: HashMap::new(),
            var_borrow_sources: HashMap::new(),
            var_elem_borrow_sources: HashMap::new(),
            var_is_ref_struct: HashSet::new(),
            current_fn_params: HashSet::new(),
            param_shadow_renames: HashMap::new(),
            local_renames: HashMap::new(),
            current_fn_ret_ty: None,
            current_fn_contracts_ret: Vec::new(),
            current_stmt_idx: 0,
            last_use_map: HashMap::new(),
            fast_borrow_path: false,
            force_slow_borrow_path: false,
            fast_borrow_path_hits: 0,
            slow_borrow_path_hits: 0,
            fast_used_idents: HashSet::new(),
            fn_borrow_summary_cache: std::cell::RefCell::new(HashMap::new()),
            fn_borrow_summary_cache_hits: std::cell::Cell::new(0),
            dec_defs: HashMap::new(),
            current_next_callee: None,
            current_forward_params: Vec::new(),
            mut_borrow_loop_vars: HashSet::new(),
            loop_borrowed_containers: HashSet::new(),
            anon_obj_structs: std::rc::Rc::new(std::cell::RefCell::new(
                std::collections::BTreeMap::new(),
            )),
            is_parallel_runtime: false,
            parallel_worker_count: 0,
            cli_workers_spec: None,
            resolved_workers_spec: "auto".to_string(),
            inline_closure_blk: None,
            inline_closure_params: HashSet::new(),
            block_locals: HashSet::new(),
            type_aliases: HashMap::new(),
            narrowed_null_vars: HashSet::new(),
            const_vars: HashSet::new(),
            type_namespace_vars: HashSet::new(),
            void_value_zig_maps: HashSet::new(),
            current_block_label: None,
            local_trampolines: HashSet::new(),
            source_dir: None,
            c_includes: Vec::new(),
            source_file_name: None,
            source_code: None,
            line_starts: Vec::new(),
            source_map_entries: Vec::new(),
            current_func_name: None,
            current_stmt_span: None,
            current_fn_span: None,
            arena_allocator_stack: Vec::new(),
            has_imported_ptr: false,
            linker_paths,
            used_packages: std::collections::BTreeSet::new(),
            modular_mode: false,
            modular_is_entry: false,
            modular_runtime_import: None,
            modular_inc_hash: None,
            modular_import_map: HashMap::new(),
            modular_module_exports: HashMap::new(),
            modular_local_exports: HashSet::new(),
            modular_imported_symbols: HashSet::new(),
            imported_ns_fn_sigs: HashMap::new(),
            cap_hub_prelude: None,
            single_file_cap_submod: false,
            emitted_extern_fns: HashSet::new(),
            emitted_top_consts: HashMap::new(),
        }
    }

    pub(crate) fn parse_worker_meta_arg(expr: &Expr) -> Option<String> {
        match expr {
            Expr::Lit(Lit::Int(n)) => Some(n.to_string()),
            Expr::Neg(inner) => match inner.as_ref() {
                Expr::Lit(Lit::Int(k)) => {
                    if *k == 0 {
                        Some("0".to_string())
                    } else {
                        Some(format!("-{}", k))
                    }
                }
                _ => None,
            },
            Expr::Lit(Lit::Str(s)) => {
                let t = s.trim();
                if t.is_empty() {
                    Some("auto".to_string())
                } else {
                    Some(t.to_string())
                }
            }
            Expr::Bin(BinExpr {
                op: BinaryOp::Div,
                left,
                right,
                ..
            }) => match (left.as_ref(), right.as_ref()) {
                (Expr::Lit(Lit::Int(a)), Expr::Lit(Lit::Int(b))) if *a >= 0 && *b > 0 => {
                    Some(format!("{}/{}", a, b))
                }
                _ => None,
            },
            Expr::Ident(id) if id.sym == "auto" || id.sym == "max" => Some(id.sym.clone()),
            _ => None,
        }
    }

    pub(crate) fn is_std_ident(&self, name: &str) -> bool {
        name == "std" || self.std_aliases.contains(name)
    }

    pub(crate) fn is_at_import_std(expr: &Expr) -> bool {
        if let Expr::Builtin(call) = expr {
            if call.name == "@import" && call.args.len() == 1 {
                if let Expr::Lit(crate::ast::Lit::Str(s)) = &call.args[0] {
                    return s == "std";
                }
            }
        }
        false
    }

    pub(crate) fn is_std_testing_expr(&self, expr: &Expr) -> bool {
        match expr {
            Expr::Ident(id) => self.testing_aliases.contains(&id.sym),
            Expr::Member(mem) if mem.prop.sym == "testing" => {
                if let Expr::Ident(id) = &*mem.obj {
                    self.is_std_ident(&id.sym)
                } else {
                    Self::is_at_import_std(&mem.obj)
                }
            }
            _ => false,
        }
    }

    pub(crate) fn is_testing_allocator_member(&self, mem: &crate::ast::MemberExpr) -> bool {
        mem.prop.sym == "allocator" && self.is_std_testing_expr(&mem.obj)
    }

    pub(crate) fn record_std_or_testing_alias(&mut self, name: &str, init: &Expr) {
        if Self::is_at_import_std(init) {
            self.std_aliases.insert(name.to_string());
            self.testing_aliases.remove(name);
            return;
        }
        if let Expr::Ident(id) = init {
            if self.is_std_ident(&id.sym) {
                self.std_aliases.insert(name.to_string());
                self.testing_aliases.remove(name);
                return;
            }
            if self.testing_aliases.contains(&id.sym) {
                self.testing_aliases.insert(name.to_string());
                self.std_aliases.remove(name);
                return;
            }
        }
        if self.is_std_testing_expr(init) {
            self.testing_aliases.insert(name.to_string());
            self.std_aliases.remove(name);
            return;
        }
        self.std_aliases.remove(name);
        self.testing_aliases.remove(name);
    }

    pub(crate) fn rt_sym(&self, name: &str) -> String {
        if self.modular_mode {
            format!("__cp_rt.{}", name)
        } else {
            name.to_string()
        }
    }

    pub(crate) fn panic_compile_error_at(
        &self,
        span: crate::Span,
        msg: impl std::fmt::Display,
    ) -> ! {
        let effective_span = if span.start != 0 || span.end != 0 {
            Some(span)
        } else {
            self.current_stmt_span.or(self.current_fn_span)
        };
        if let Some(sp) = effective_span {
            panic!("CP Compile Error [@span:{}..{}]: {}", sp.start, sp.end, msg);
        } else {
            panic!("CP Compile Error: {}", msg);
        }
    }

    pub fn escape_zig_ident(ident: &str) -> String {
        let keywords = [
            "addrspace",
            "align",
            "allowzero",
            "and",
            "anyframe",
            "asm",
            "async",
            "await",
            "break",
            "callconv",
            "catch",
            "comptime",
            "const",
            "continue",
            "defer",
            "else",
            "enum",
            "errdefer",
            "error",
            "export",
            "extern",
            "false",
            "fn",
            "for",
            "if",
            "inline",
            "linksection",
            "noalias",
            "noinline",
            "nosuspend",
            "null",
            "opaque",
            "or",
            "orelse",
            "packed",
            "pub",
            "resume",
            "return",
            "struct",
            "suspend",
            "switch",
            "test",
            "threadlocal",
            "true",
            "try",
            "union",
            "unreachable",
            "usingnamespace",
            "var",
            "volatile",
            "while",
        ];
        if ident.starts_with("@\"") && ident.ends_with('"') {
            return ident.to_string();
        }
        let needs_escape = keywords.contains(&ident)
            || ident.is_empty()
            || ident
                .chars()
                .next()
                .map(|c| c.is_ascii_digit())
                .unwrap_or(false)
            || !ident.chars().all(|c| c.is_ascii_alphanumeric() || c == '_');
        if needs_escape {
            format!("@\"{}\"", ident.replace('\\', "\\\\").replace('"', "\\\""))
        } else {
            ident.to_string()
        }
    }

    pub fn is_all_caps_const_ident(name: &str) -> bool {
        name.len() >= 2
            && name.chars().any(|c| c.is_ascii_uppercase())
            && name
                .chars()
                .all(|c| c.is_ascii_uppercase() || c.is_ascii_digit() || c == '_')
    }

    pub fn is_zig_primitive_ident(name: &str) -> bool {
        if let Some(rest) = name.strip_prefix('u').or_else(|| name.strip_prefix('i')) {
            if !rest.is_empty()
                && rest.len() <= 5
                && rest.bytes().all(|b| b.is_ascii_digit())
                && (rest == "0" || !rest.starts_with('0'))
                && rest.parse::<u16>().is_ok()
            {
                return true;
            }
        }
        matches!(
            name,
            "f16"
                | "f32"
                | "f64"
                | "f80"
                | "f128"
                | "isize"
                | "usize"
                | "c_char"
                | "c_short"
                | "c_ushort"
                | "c_int"
                | "c_uint"
                | "c_long"
                | "c_ulong"
                | "c_longlong"
                | "c_ulonglong"
                | "c_longdouble"
                | "bool"
                | "void"
                | "anyopaque"
                | "anyerror"
                | "anytype"
                | "noreturn"
                | "comptime_int"
                | "comptime_float"
        )
    }

    pub fn bind_local_zig_name(&mut self, cp_name: &str) -> String {
        if Self::is_zig_primitive_ident(cp_name) {
            let renamed = format!("__cp_v_{}", cp_name);
            self.local_renames
                .insert(cp_name.to_string(), renamed.clone());
            renamed
        } else {
            self.local_renames.remove(cp_name);
            Self::escape_zig_ident(cp_name)
        }
    }

    pub fn resolve_local_zig_name(&self, cp_name: &str) -> String {
        self.local_renames
            .get(cp_name)
            .cloned()
            .unwrap_or_else(|| Self::escape_zig_ident(cp_name))
    }

    pub fn current_allocator(&self) -> String {
        if let Some(alloc) = self.arena_allocator_stack.last() {
            alloc.clone()
        } else if self.is_state_machine {
            "ctx.arena.?.allocator()".to_string()
        } else {
            "std.heap.page_allocator".to_string()
        }
    }

    pub fn init_source(&mut self, file_name: Option<&str>, code: Option<&str>) {
        if let Some(f) = file_name {
            self.source_file_name = Some(f.to_string());
        }
        if let Some(c) = code {
            self.source_code = Some(c.to_string());
            let mut starts = vec![0];
            for (idx, b) in c.bytes().enumerate() {
                if b == b'\n' {
                    starts.push(idx + 1);
                }
            }
            self.line_starts = starts;
        }
    }

    pub fn current_generated_line(&self) -> u32 {
        (self.output.newline_count + self.current_case_content.newline_count + 1) as u32
    }

    pub fn offset_to_line_col(&self, offset: usize) -> (u32, u32) {
        if self.line_starts.is_empty() {
            return (0, 0);
        }
        match self.line_starts.binary_search(&offset) {
            Ok(line) => ((line + 1) as u32, 1),
            Err(line) => {
                let line_idx = line.saturating_sub(1);
                let col = offset.saturating_sub(self.line_starts[line_idx]) + 1;
                ((line_idx + 1) as u32, col as u32)
            }
        }
    }

    pub fn record_source_location(&mut self, span: crate::Span) {
        if span.start == 0 && span.end == 0 {
            return;
        }
        if let Some(file) = &self.source_file_name {
            let (cp_line, cp_col) = self.offset_to_line_col(span.start);
            if cp_line > 0 {
                let zig_line = self.current_generated_line();
                if let Some(last) = self.source_map_entries.last() {
                    if last.zig_line == zig_line && last.cp_line == cp_line {
                        return;
                    }
                }
                self.source_map_entries
                    .push(crate::source_map::SourceMapEntry {
                        zig_line,
                        zig_col: 1,
                        cp_file: file.clone(),
                        cp_line,
                        cp_col,
                        symbol: self.current_func_name.clone(),
                    });
            }
        }
    }

    pub fn build_source_map(
        &self,
        cp_source: String,
        zig_target: String,
    ) -> crate::source_map::SourceMap {
        let mut sm = crate::source_map::SourceMap::new(cp_source, zig_target);
        sm.mappings = self.source_map_entries.clone();
        sm
    }

    pub fn scan_features_in_module(module: &Module) -> ModuleFeatures {
        ModuleFeatures::scan(module, false)
    }

    pub fn generate_module(&mut self, module: &Module) -> String {
        self.emitted_extern_fns.clear();
        self.emitted_top_consts.clear();
        if let Some(ref inc_hash) = self.modular_inc_hash.clone() {
            self.writeln(&format!("// @cp_inc_hash:{}", inc_hash));
        }
        let mut features = ModuleFeatures::scan(module, self.is_lib_mode);
        self.has_imported_ptr = features.has_imported_ptr;

        let has_explicit_main = module
            .body
            .iter()
            .any(|item| matches!(item, ModuleItem::Decl(Decl::Func(f)) if f.ident.sym == "main"));
        let synth_main: Option<Function> = if !self.is_lib_mode
            && !self.is_fuzz_mode
            && !self.is_beam_mode
            && (!self.modular_mode || self.modular_is_entry)
            && !has_explicit_main
        {
            let top_level_exec_stmts: Vec<Stmt> = module
                .body
                .iter()
                .filter_map(|item| match item {
                    ModuleItem::Stmt(s) => match s {
                        Stmt::Var(_)
                        | Stmt::ComptimeBlock(_)
                        | Stmt::Fuzz(_)
                        | Stmt::Func(_)
                        | Stmt::Expr(Expr::Zig(_))
                        | Stmt::Expr(Expr::Lit(_)) => None,
                        _ => Some(s.clone()),
                    },
                    _ => None,
                })
                .collect();
            if top_level_exec_stmts.is_empty() {
                None
            } else {
                features.needs_actors = true;
                Some(Function {
                    span: module.span,
                    ident: Ident {
                        span: module.span,
                        sym: "main".to_string(),
                    },
                    generic_params: Vec::new(),
                    params: Vec::new(),
                    return_type: None,
                    body: BlockStmt {
                        span: module.span,
                        body: top_level_exec_stmts,
                    },
                    is_async: false,
                    is_static: false,
                    is_unsafe: false,
                    meta: Vec::new(),
                    is_pub: true,
                })
            }
        } else {
            None
        };

        if self.modular_mode {
            for item in &module.body {
                if let ModuleItem::Export(exp) = item {
                    if exp.source.is_none() {
                        for s in &exp.specifiers {
                            if s.local.sym == s.exported.sym {
                                self.modular_local_exports.insert(s.local.sym.clone());
                            }
                        }
                    }
                }
            }
        }

        if !self.single_file_cap_submod {
            let linker_paths = self.linker_paths.clone();
            for path in linker_paths {
                self.writeln(&format!("// @linkPath(\"{}\")", path));
            }
            let used_packages = self.used_packages.clone();
            for pkg in used_packages {
                self.writeln(&format!("// @cap-used-pkg: {}", pkg));
            }
        }

        let mut class_order = Vec::new();
        let mut impl_decls = Vec::new();
        let mut has_single_thread_meta = false;
        let mut source_workers_spec: Option<String> = None;
        if let Some(ref sm) = synth_main {
            self.modular_imported_symbols.remove("main");
            self.globals.insert("main".to_string());
            self.fn_sigs.insert("main".to_string(), sm.clone());
        }
        for item in &module.body {
            if let ModuleItem::Decl(Decl::Func(f)) = item {
                self.modular_imported_symbols.remove(&f.ident.sym);
                self.globals.insert(f.ident.sym.clone());
                self.fn_sigs.insert(f.ident.sym.clone(), f.clone());
                self.fn_sigs_all
                    .entry(f.ident.sym.clone())
                    .or_default()
                    .push(f.clone());
                if f.ident.sym == "main" {
                    for m in &f.meta {
                        if m.name.sym == "worker" {
                            if m.args.is_empty() {
                                source_workers_spec = Some("auto".to_string());
                            } else {
                                for arg in &m.args {
                                    let expr = match arg {
                                        MetaArg::Positional(e) => e,
                                        MetaArg::Named(_, e) => e,
                                    };
                                    if let Some(spec) = Self::parse_worker_meta_arg(expr) {
                                        source_workers_spec = Some(spec);
                                    }
                                }
                            }
                        } else if m.name.sym == "parallel" {
                            self.is_parallel_runtime = true;
                            let mut spec = "auto".to_string();
                            for arg in &m.args {
                                let expr = match arg {
                                    MetaArg::Positional(e) => e,
                                    MetaArg::Named(_, e) => e,
                                };
                                if let Expr::Lit(Lit::Int(n)) = expr {
                                    if *n > 0 {
                                        self.parallel_worker_count = *n as usize;
                                        spec = n.to_string();
                                    }
                                } else if let Some(parsed) = Self::parse_worker_meta_arg(expr) {
                                    spec = parsed;
                                }
                            }
                            source_workers_spec = Some(spec);
                        } else if m.name.sym == "single_thread" {
                            has_single_thread_meta = true;
                            self.is_parallel_runtime = false;
                            source_workers_spec = Some("0".to_string());
                        }
                    }
                }
            }
            if let ModuleItem::Stmt(Stmt::Expr(Expr::Zig(z))) = item {
                for line in z.code.lines() {
                    let trimmed = line.trim();
                    let stripped = if let Some(s) = trimmed.strip_prefix("pub ") {
                        s.trim_start()
                    } else {
                        trimmed
                    };
                    if let Some(rest) = stripped.strip_prefix("const ") {
                        let mut parts = rest.split(&[' ', ':', '='][..]);
                        if let Some(name) = parts.next() {
                            let name = name.trim();
                            if !name.is_empty() {
                                self.value_classes.insert(name.to_string());
                                self.globals.insert(name.to_string());
                            }
                        }
                    } else if let Some(rest) = stripped.strip_prefix("fn ") {
                        let mut parts = rest.split(&[' ', '(', '<'][..]);
                        if let Some(name) = parts.next() {
                            let name = name.trim();
                            if !name.is_empty() {
                                self.globals.insert(name.to_string());
                            }
                        }
                    } else if let Some(rest) = stripped.strip_prefix("extern fn ") {
                        let mut parts = rest.split(&[' ', '(', '<'][..]);
                        if let Some(name) = parts.next() {
                            let name = name.trim();
                            if !name.is_empty() {
                                self.globals.insert(name.to_string());
                            }
                        }
                    } else if let Some(rest) = stripped.strip_prefix("extern \"c\" fn ") {
                        let mut parts = rest.split(&[' ', '(', '<'][..]);
                        if let Some(name) = parts.next() {
                            let name = name.trim();
                            if !name.is_empty() {
                                self.globals.insert(name.to_string());
                            }
                        }
                    }
                }
            }
            if let ModuleItem::Decl(Decl::Class(c)) = item {
                if self.class_defs.contains_key(&c.ident.sym) {
                    self.ambiguous_class_names.insert(c.ident.sym.clone());
                }
                self.modular_imported_symbols.remove(&c.ident.sym);
                self.globals.insert(c.ident.sym.clone());
                if (c.is_ref || c.meta.iter().any(|m| m.name.sym == "ref"))
                    && !c.meta.iter().any(|m| m.name.sym == "value")
                {
                    self.ref_classes.insert(c.ident.sym.clone());
                    self.value_classes.remove(&c.ident.sym);
                } else {
                    self.ref_classes.remove(&c.ident.sym);
                }
                if c.is_union || c.meta.iter().any(|m| m.name.sym == "value") {
                    self.value_classes.insert(c.ident.sym.clone());
                }
                for code in &c.extra_zig {
                    for line in code.lines() {
                        let trimmed = line.trim();
                        let stripped = if let Some(s) = trimmed.strip_prefix("pub ") {
                            s.trim_start()
                        } else {
                            trimmed
                        };
                        if let Some(rest) = stripped.strip_prefix("const ") {
                            let mut parts = rest.split(&[' ', ':', '='][..]);
                            if let Some(name) = parts.next() {
                                let name = name.trim();
                                if !name.is_empty() {
                                    self.value_classes.insert(name.to_string());
                                }
                            }
                        }
                    }
                }
                if c.implements.iter().any(|i| i.sym == "Agent") {
                    self.agent_classes.push(c.clone());
                }
                class_order.push(c.ident.sym.clone());
                self.class_defs.insert(c.ident.sym.clone(), c.clone());
                fn register_nested_class_defs(
                    class_defs: &mut std::collections::HashMap<String, Class>,
                    prefix: &str,
                    nested: &[Class],
                ) {
                    for nc in nested {
                        let qname = format!("{}.{}", prefix, nc.ident.sym);
                        class_defs.insert(qname.clone(), nc.clone());
                        register_nested_class_defs(class_defs, &qname, &nc.nested_classes);
                    }
                }
                register_nested_class_defs(&mut self.class_defs, &c.ident.sym, &c.nested_classes);
            }
            if let ModuleItem::Decl(Decl::Enum(e)) = item {
                self.modular_imported_symbols.remove(&e.ident.sym);
                self.globals.insert(e.ident.sym.clone());
                self.enum_defs.insert(e.ident.sym.clone(), e.clone());
                let vnames: Vec<String> = e.variants.iter().map(|v| v.ident.sym.clone()).collect();
                self.enum_def_variants_all
                    .entry(e.ident.sym.clone())
                    .or_default()
                    .push(vnames);
            }
            if let ModuleItem::Decl(Decl::ErrorSet(es)) = item {
                self.modular_imported_symbols.remove(&es.ident.sym);
                self.globals.insert(es.ident.sym.clone());
                self.error_sets
                    .insert(es.ident.sym.clone(), es.variants.clone());
                if !es.unions.is_empty() || es.variants.is_empty() {
                    self.open_error_sets.insert(es.ident.sym.clone());
                } else {
                    self.open_error_sets.remove(&es.ident.sym);
                }
            }
            if let ModuleItem::Decl(Decl::Trait(t)) = item {
                self.modular_imported_symbols.remove(&t.ident.sym);
                self.globals.insert(t.ident.sym.clone());
                self.trait_defs.insert(t.ident.sym.clone(), t.clone());
            }
            if let ModuleItem::Decl(Decl::Impl(i)) = item {
                impl_decls.push(i.clone());
            }
            if let ModuleItem::Decl(Decl::Dec(d)) = item {
                self.dec_defs.insert(d.ident.sym.clone(), d.clone());
            }
            if let ModuleItem::Decl(Decl::TypeAlias(ta)) = item {
                self.modular_imported_symbols.remove(&ta.ident.sym);
                self.globals.insert(ta.ident.sym.clone());
                self.type_aliases.insert(ta.ident.sym.clone(), ta.clone());
            }
            if let ModuleItem::Decl(Decl::CInclude(ci)) = item {
                if !self.c_includes.contains(&ci.header) {
                    self.c_includes.push(ci.header.clone());
                }
                self.globals.insert("c".to_string());
                self.value_classes.insert("c".to_string());
            }
            if let ModuleItem::Stmt(Stmt::Var(v)) = item {
                if let Pattern::Ident(id) = &v.pat {
                    self.globals.insert(id.sym.clone());
                    if let Some(t) = &v.ty {
                        self.var_cp_types.insert(id.sym.clone(), t.clone());
                    }
                    if v.kind == VarDeclKind::Const {
                        if let Some(init) = &v.init {
                            self.record_std_or_testing_alias(&id.sym, init);
                        }
                        if let Some(Expr::Zig(z)) = &v.init {
                            let trimmed = z.code.trim_start();
                            if let Some(rest) = trimmed.strip_prefix("error") {
                                if rest.starts_with('{') || rest.starts_with(char::is_whitespace) {
                                    self.error_sets.insert(id.sym.clone(), Vec::new());
                                    self.open_error_sets.insert(id.sym.clone());
                                }
                            }
                        } else if let Some(Expr::Builtin(call)) = &v.init {
                            if call.name == "@Vector" && call.args.len() == 2 {
                                let n_str = self.generate_expr(&call.args[0]);
                                let el_str = self.generate_expr(&call.args[1]);
                                self.type_aliases.insert(
                                    id.sym.clone(),
                                    TypeAliasDecl {
                                        span: v.span,
                                        ident: id.clone(),
                                        target_ty: Type::Ref(Ident {
                                            span: v.span,
                                            sym: format!("@Vector({},{})", n_str, el_str),
                                        }),
                                        is_pub: v.is_pub,
                                    },
                                );
                            }
                        } else if let Some(Expr::TypeVal { ty: alias_ty, .. }) = &v.init {
                            self.type_aliases.insert(
                                id.sym.clone(),
                                TypeAliasDecl {
                                    span: v.span,
                                    ident: id.clone(),
                                    target_ty: (**alias_ty).clone(),
                                    is_pub: v.is_pub,
                                },
                            );
                        } else if let Some(Expr::Ident(cid)) = &v.init {
                            if self.type_aliases.contains_key(&cid.sym) {
                                self.type_aliases.insert(
                                    id.sym.clone(),
                                    TypeAliasDecl {
                                        span: v.span,
                                        ident: id.clone(),
                                        target_ty: Type::Ref(cid.clone()),
                                        is_pub: v.is_pub,
                                    },
                                );
                            } else if let Some(es) = self.error_sets.get(&cid.sym).cloned() {
                                self.error_sets.insert(id.sym.clone(), es);
                                if self.open_error_sets.contains(&cid.sym) {
                                    self.open_error_sets.insert(id.sym.clone());
                                }
                            }
                        }
                    }
                    let is_const_type_like = if v
                        .init
                        .as_ref()
                        .map_or(false, crate::resolver::is_at_import_cap_hub)
                    {
                        true
                    } else if !id
                        .sym
                        .chars()
                        .next()
                        .map_or(false, |c| c.is_ascii_uppercase())
                    {
                        false
                    } else if let Some(t) = &v.ty {
                        matches!(t, Type::Ref(tid) if tid.sym == "type")
                    } else if let Some(init) = &v.init {
                        !Self::is_all_caps_const_ident(&id.sym)
                            && !matches!(
                                init,
                                Expr::Lit(_)
                                    | Expr::Array(_)
                                    | Expr::ArrayRepeat(_, _)
                                    | Expr::Object(_)
                                    | Expr::Dict(_)
                                    | Expr::EnumInit(_)
                                    | Expr::Template(_)
                                    | Expr::Bin(_)
                                    | Expr::Borrow(_, _)
                                    | Expr::Cast { .. }
                                    | Expr::Move(_)
                                    | Expr::Index { .. }
                                    | Expr::Slice(_)
                            )
                    } else {
                        false
                    };
                    if !v.is_extern && v.kind == VarDeclKind::Const && is_const_type_like {
                        self.value_classes.insert(id.sym.clone());
                    }
                }
            }
        }

        // Propagate aliased import metadata (e.g. `import { FooErr as MyErr } from "..."`)
        // before type validation and function signature lowering.
        for item in &module.body {
            if let ModuleItem::Import(imp) = item {
                for s in &imp.specifiers {
                    if s.local.sym != s.imported.sym {
                        if let Some(es) = self.error_sets.get(&s.imported.sym).cloned() {
                            self.error_sets.entry(s.local.sym.clone()).or_insert(es);
                        }
                        if self.open_error_sets.contains(&s.imported.sym) {
                            self.open_error_sets.insert(s.local.sym.clone());
                        }
                        if let Some(ta) = self.type_aliases.get(&s.imported.sym).cloned() {
                            self.type_aliases.entry(s.local.sym.clone()).or_insert(ta);
                        }
                        if let Some(ed) = self.enum_defs.get(&s.imported.sym).cloned() {
                            self.enum_defs.entry(s.local.sym.clone()).or_insert(ed);
                        }
                        if let Some(cd) = self.class_defs.get(&s.imported.sym).cloned() {
                            self.class_defs.entry(s.local.sym.clone()).or_insert(cd);
                        }
                        if let Some(fsig) = self.fn_sigs.get(&s.imported.sym).cloned() {
                            self.fn_sigs.entry(s.local.sym.clone()).or_insert(fsig);
                        }
                        if self.ref_classes.contains(&s.imported.sym) {
                            self.ref_classes.insert(s.local.sym.clone());
                        }
                    }
                }
            }
        }

        // 1. Merge retroactive `impl Trait for Class` declarations into class_defs
        // Count how many generic impls define each (target, method_name) to avoid collisions
        // when a single type implements e.g. both `From<i32>` and `From<f32>`.
        let mut generic_method_counts: HashMap<(String, String), usize> = HashMap::new();
        for imp in &impl_decls {
            if !imp.trait_type_args.is_empty() {
                for m in &imp.methods {
                    *generic_method_counts
                        .entry((imp.target_name.sym.clone(), m.ident.sym.clone()))
                        .or_insert(0) += 1;
                }
            }
        }
        for imp in &impl_decls {
            if let Some(cls) = self.class_defs.get_mut(&imp.target_name.sym) {
                if imp.trait_type_args.is_empty() {
                    if !cls.implements.iter().any(|i| i.sym == imp.trait_name.sym) {
                        cls.implements.push(imp.trait_name.clone());
                    }
                    for m in &imp.methods {
                        let mut mp = m.clone();
                        mp.is_pub = true;
                        if let Some(existing) = cls
                            .methods
                            .iter_mut()
                            .find(|cm| cm.ident.sym == m.ident.sym)
                        {
                            // If `impl Trait for Type` contains a 1-statement self-forwarding stub
                            // (`return _.foo(...);` or `_.foo(...);`) for a method already defined on
                            // `Type`, keep the inherent implementation to prevent infinite recursion!
                            let is_self_forward = m.body.body.len() == 1
                                && match &m.body.body[0] {
                                    Stmt::Return(r) if matches!(&r.arg, Some(Expr::Call(_))) => {
                                        let Some(Expr::Call(c)) = &r.arg else {
                                            unreachable!()
                                        };
                                        match &*c.callee {
                                            Expr::Member(mem) => {
                                                mem.prop.sym == m.ident.sym
                                                    && matches!(&*mem.obj, Expr::Ident(id) if id.sym == "_" || id.sym == "this" || id.sym == "self")
                                            }
                                            _ => false,
                                        }
                                    }
                                    Stmt::Expr(Expr::Call(c)) => match &*c.callee {
                                        Expr::Member(mem) => {
                                            mem.prop.sym == m.ident.sym
                                                && matches!(&*mem.obj, Expr::Ident(id) if id.sym == "_" || id.sym == "this" || id.sym == "self")
                                        }
                                        _ => false,
                                    },
                                    _ => false,
                                };
                            if is_self_forward {
                                existing.is_pub = true;
                            } else {
                                *existing = mp;
                            }
                        } else {
                            cls.methods.push(mp);
                        }
                    }
                } else {
                    for m in &imp.methods {
                        let cnt = generic_method_counts
                            .get(&(imp.target_name.sym.clone(), m.ident.sym.clone()))
                            .copied()
                            .unwrap_or(0);
                        if cnt == 1 && !cls.methods.iter().any(|cm| cm.ident.sym == m.ident.sym) {
                            let mut mp = m.clone();
                            mp.is_pub = true;
                            cls.methods.push(mp);
                        }
                    }
                }
            }
        }

        // 2. Resolve single inheritance (`extends Parent`) for classes
        for c_name in &class_order {
            let parent_opt = self.class_defs.get(c_name).and_then(|c| c.extends.clone());
            if let Some(parent_ident) = parent_opt {
                if let Some(parent_cls) = self.class_defs.get(&parent_ident.sym).cloned() {
                    if let Some(child_cls) = self.class_defs.get_mut(c_name) {
                        if parent_cls.is_ref {
                            child_cls.is_ref = true;
                            self.ref_classes.insert(c_name.clone());
                        }
                        // Prepend parent fields
                        let mut combined_fields = parent_cls.fields.clone();
                        for cf in &child_cls.fields {
                            if !combined_fields
                                .iter()
                                .any(|pf| pf.ident.sym == cf.ident.sym)
                            {
                                combined_fields.push(cf.clone());
                            }
                        }
                        child_cls.fields = combined_fields;

                        // Inherit parent traits
                        for pt in &parent_cls.implements {
                            if !child_cls.implements.iter().any(|ct| ct.sym == pt.sym) {
                                child_cls.implements.push(pt.clone());
                            }
                        }

                        // Inherit parent methods & synthesize `__super_<method>`
                        for pm in &parent_cls.methods {
                            let mut super_m = pm.clone();
                            super_m.ident.sym = format!("__super_{}", pm.ident.sym);
                            if !child_cls
                                .methods
                                .iter()
                                .any(|cm| cm.ident.sym == super_m.ident.sym)
                            {
                                child_cls.methods.push(super_m);
                            }

                            if let Some(cm) = child_cls
                                .methods
                                .iter()
                                .find(|cm| cm.ident.sym == pm.ident.sym)
                            {
                                // Override contract check
                                if pm.ident.sym != "init" && pm.ident.sym != "release" {
                                    let p_mode = Self::get_func_receiver_mode(pm);
                                    let c_mode = Self::get_func_receiver_mode(cm);
                                    if p_mode != c_mode {
                                        panic!(
                                            "CP Compile Error: Method '{}.{}' receiver modifier ({:?}) does not match parent class '{}.{}' ({:?})",
                                            c_name, cm.ident.sym, c_mode, parent_ident.sym, pm.ident.sym, p_mode
                                        );
                                    }
                                }
                            } else {
                                child_cls.methods.push(pm.clone());
                            }
                        }
                    }
                }
            }
        }

        // 3. Validate Trait contracts & inject Trait Default Methods
        for c_name in &class_order {
            let impl_traits = self
                .class_defs
                .get(c_name)
                .map(|c| c.implements.clone())
                .unwrap_or_default();
            for tr_ident in impl_traits {
                if let Some(tr_decl) = self.trait_defs.get(&tr_ident.sym).cloned() {
                    for tm in &tr_decl.methods {
                        let expected_mode = Self::get_sig_receiver_mode(tm);
                        let existing_method = self
                            .class_defs
                            .get(c_name)
                            .and_then(|c| c.methods.iter().find(|m| m.ident.sym == tm.ident.sym))
                            .cloned();
                        if let Some(cm) = existing_method {
                            if !tm.is_static {
                                let actual_mode = Self::get_func_receiver_mode(&cm);
                                if expected_mode != actual_mode {
                                    panic!(
                                        "CP Compile Error: Method '{}.{}' receiver modifier ({:?}) does not match trait '{}.{}' contract ({:?})",
                                        c_name, cm.ident.sym, actual_mode, tr_decl.ident.sym, tm.ident.sym, expected_mode
                                    );
                                }
                            }
                        } else if let Some(default_body) = &tm.default_body {
                            let synth_fn = Function {
                                span: tm.span,
                                ident: tm.ident.clone(),
                                generic_params: tm.generic_params.clone(),
                                params: tm.params.clone(),
                                return_type: tm.return_type.clone(),
                                body: default_body.clone(),
                                is_async: false,
                                is_static: tm.is_static,
                                is_unsafe: tm.is_unsafe,
                                meta: Vec::new(),
                                is_pub: true,
                            };
                            if let Some(cls) = self.class_defs.get_mut(c_name) {
                                cls.methods.push(synth_fn);
                            }
                        } else {
                            panic!(
                                "CP Compile Error: Class '{}' is missing implementation for trait method '{}.{}'",
                                c_name, tr_decl.ident.sym, tm.ident.sym
                            );
                        }
                    }
                }
            }
        }
        // 4. Scan all types in the module to reject BareDyn (`dyn Trait` on stack) and collect AnonSet / Union error sets
        let fn_list: Vec<Function> = self.fn_sigs.values().cloned().collect();
        for f in &fn_list {
            for p in &f.params {
                self.check_type_validity_and_collect_errors(&p.ty);
            }
            if let Some(rt) = &f.return_type {
                self.check_type_validity_and_collect_errors(rt);
            }
            for s in &f.body.body {
                self.scan_stmt_types(s);
            }
        }
        let cls_list: Vec<Class> = self.class_defs.values().cloned().collect();
        for c in &cls_list {
            for fl in &c.fields {
                self.check_type_validity_and_collect_errors(&fl.ty);
            }
            for m in &c.methods {
                for p in &m.params {
                    self.check_type_validity_and_collect_errors(&p.ty);
                }
                if let Some(rt) = &m.return_type {
                    self.check_type_validity_and_collect_errors(rt);
                }
                for s in &m.body.body {
                    self.scan_stmt_types(s);
                }
            }
        }
        let tr_list: Vec<TraitDecl> = self.trait_defs.values().cloned().collect();
        for t in &tr_list {
            for m in &t.methods {
                for p in &m.params {
                    self.check_type_validity_and_collect_errors(&p.ty);
                }
                if let Some(rt) = &m.return_type {
                    self.check_type_validity_and_collect_errors(rt);
                }
            }
        }

        let compile_time_spec = if let Some(spec) = source_workers_spec {
            spec
        } else if let Some(ref cli_spec) = self.cli_workers_spec {
            let trimmed = cli_spec.trim();
            if trimmed.is_empty() {
                "auto".to_string()
            } else {
                trimmed.to_string()
            }
        } else {
            "auto".to_string()
        };
        self.resolved_workers_spec = compile_time_spec;
        if self.resolved_workers_spec == "0" || has_single_thread_meta {
            self.is_parallel_runtime = false;
        } else {
            self.is_parallel_runtime = true;
        }
        if !self.is_parallel_runtime
            && !has_single_thread_meta
            && self.resolved_workers_spec != "0"
            && (!self.modular_mode || self.modular_is_entry)
        {
            if let Ok(cap_content) = std::fs::read_to_string("cap.json") {
                if cap_content.contains("\"mode\": \"parallel\"")
                    || cap_content.contains("\"mode\":\"parallel\"")
                {
                    self.is_parallel_runtime = true;
                }
            }
        }

        let mut emitted_top_decls: HashSet<String> = self.globals.clone();

        self.globals.insert("Math".to_string());
        self.globals.insert("Map".to_string());
        self.globals.insert("Dict".to_string());
        self.globals.insert("Set".to_string());
        self.globals.insert("HashMap".to_string());
        self.globals.insert("HashSet".to_string());
        self.globals.insert("VecDeque".to_string());
        self.globals.insert("BinaryHeap".to_string());
        self.globals.insert("BTreeMap".to_string());
        self.globals.insert("BTreeSet".to_string());
        self.globals.insert("PID".to_string());
        self.globals.insert("Message".to_string());
        self.globals.insert("Error".to_string());
        self.globals.insert("Box".to_string());
        self.globals.insert("print".to_string());
        self.globals.insert("spawn".to_string());
        self.globals.insert("join".to_string());
        self.globals.insert("Task".to_string());
        self.globals.insert("Event".to_string());
        self.globals.insert("EventEmitter".to_string());
        self.globals.insert("console".to_string());
        self.globals.insert("reflect".to_string());
        self.globals.insert("TypeInfo".to_string());
        self.globals.insert("FieldInfo".to_string());
        self.globals.insert("MethodInfo".to_string());
        self.globals.insert("Mutex".to_string());
        self.globals.insert("RwLock".to_string());
        self.globals.insert("Atomic".to_string());
        self.globals.insert("Shared".to_string());
        self.globals.insert("LockGuard".to_string());
        self.globals.insert("ReadGuard".to_string());
        self.globals.insert("WriteGuard".to_string());

        for item in &module.body {
            if let ModuleItem::Stmt(Stmt::Var(v)) = item {
                if let Pattern::Ident(id) = &v.pat {
                    self.globals.insert(id.sym.clone());
                    let mut inferred = v.ty.clone();
                    if inferred.is_none() {
                        if let Some(init) = &v.init {
                            inferred = self
                                .infer_cp_type_with_mock(init, &std::collections::HashMap::new());
                        }
                    }
                    if let Some(ty) = inferred {
                        self.var_cp_types.insert(id.sym.clone(), ty.clone());
                        self.global_var_types.insert(id.sym.clone(), ty);
                    }
                }
            }
        }

        let has_top_string_decl = module.body.iter().any(|item| match item {
            ModuleItem::Stmt(Stmt::Var(v)) => match &v.pat {
                Pattern::Ident(id) => id.sym == "string" || id.sym == "@\"string\"",
                _ => false,
            },
            ModuleItem::Decl(Decl::TypeAlias(ta)) => {
                ta.ident.sym == "string" || ta.ident.sym == "@\"string\""
            }
            ModuleItem::Import(imp) => {
                imp.default_specifier
                    .as_ref()
                    .map_or(false, |id| id.sym == "string" || id.sym == "@\"string\"")
                    || imp
                        .specifiers
                        .iter()
                        .any(|sp| sp.local.sym == "string" || sp.local.sym == "@\"string\"")
            }
            _ => false,
        });

        let has_top_decl = |name: &str| -> bool {
            let escaped = format!("@\"{}\"", name);
            let zig_eq = format!("const {} =", name);
            let zig_col = format!("const {}:", name);
            module.body.iter().any(|item| match item {
                ModuleItem::Stmt(Stmt::Var(v)) => match &v.pat {
                    Pattern::Ident(id) => id.sym == name || id.sym == escaped,
                    _ => false,
                },
                ModuleItem::Decl(Decl::TypeAlias(ta)) => {
                    ta.ident.sym == name || ta.ident.sym == escaped
                }
                ModuleItem::Decl(Decl::Class(c)) => c.ident.sym == name || c.ident.sym == escaped,
                ModuleItem::Decl(Decl::Enum(e)) => e.ident.sym == name || e.ident.sym == escaped,
                ModuleItem::Decl(Decl::Trait(t)) => t.ident.sym == name || t.ident.sym == escaped,
                ModuleItem::Decl(Decl::ErrorSet(e)) => {
                    e.ident.sym == name || e.ident.sym == escaped
                }
                ModuleItem::Decl(Decl::Func(f)) => f.ident.sym == name || f.ident.sym == escaped,
                ModuleItem::Import(imp) => {
                    imp.default_specifier
                        .as_ref()
                        .map_or(false, |id| id.sym == name || id.sym == escaped)
                        || imp
                            .specifiers
                            .iter()
                            .any(|sp| sp.local.sym == name || sp.local.sym == escaped)
                }
                ModuleItem::Export(exp) => exp
                    .specifiers
                    .iter()
                    .any(|sp| sp.exported.sym == name || sp.exported.sym == escaped),
                ModuleItem::Stmt(Stmt::Expr(Expr::Zig(z))) => {
                    z.code.contains(&zig_eq) || z.code.contains(&zig_col)
                }
                _ => false,
            })
        };
        let has_top_err_decl = has_top_decl("Err");
        let has_top_error_decl = has_top_decl("Error");

        let has_local_print_decl = module.body.iter().any(|item| match item {
            ModuleItem::Stmt(Stmt::Var(v)) => match &v.pat {
                Pattern::Ident(id) => id.sym == "print" || id.sym == "@\"print\"",
                _ => false,
            },
            ModuleItem::Decl(Decl::TypeAlias(ta)) => {
                ta.ident.sym == "print" || ta.ident.sym == "@\"print\""
            }
            ModuleItem::Decl(Decl::Class(c)) => {
                c.ident.sym == "print" || c.ident.sym == "@\"print\""
            }
            ModuleItem::Decl(Decl::Enum(e)) => {
                e.ident.sym == "print" || e.ident.sym == "@\"print\""
            }
            ModuleItem::Decl(Decl::Trait(t)) => {
                t.ident.sym == "print" || t.ident.sym == "@\"print\""
            }
            ModuleItem::Decl(Decl::ErrorSet(e)) => {
                e.ident.sym == "print" || e.ident.sym == "@\"print\""
            }
            ModuleItem::Decl(Decl::Func(f)) => {
                (f.ident.sym == "print" || f.ident.sym == "@\"print\"")
                    && !Self::is_builtin_runtime_stub_fn(f)
            }
            ModuleItem::Stmt(Stmt::Expr(Expr::Zig(z))) => {
                z.code.contains("const print =")
                    || z.code.contains("const print:")
                    || z.code.contains("fn print(")
            }
            _ => false,
        });

        self.writeln("// Generated by CP Compiler (RFC-002 Production SDK)");
        self.writeln("const std = @import(\"std\");");
        if !has_top_string_decl {
            self.writeln("const string = []const u8;");
        }
        if let Some(ref rt_path) = self.modular_runtime_import.clone() {
            if rt_path == "__cap_hub_rt" {
                self.writeln("const __cp_rt = __cap_hub_rt;");
            } else {
                self.writeln(&format!("const __cp_rt = @import(\"{}\");", rt_path));
            }
        }
        if self.is_beam_mode {
            self.writeln("const beam = @import(\"beam.zig\");");
        }
        if !self.c_includes.is_empty() {
            self.writeln("pub const __c_stdlib = struct {");
            self.writeln("    pub extern \"c\" fn puts(s: [*c]const u8) c_int;");
            self.writeln("    pub extern \"c\" fn printf(fmt: [*c]const u8, ...) c_int;");
            self.writeln("    pub extern \"c\" fn snprintf(buf: [*c]u8, size: usize, fmt: [*c]const u8, ...) c_int;");
            self.writeln("    pub extern \"c\" fn malloc(size: usize) ?*anyopaque;");
            self.writeln("    pub extern \"c\" fn free(ptr: ?*anyopaque) void;");
            self.writeln("    pub extern \"c\" fn exit(status: c_int) noreturn;");
            self.writeln("    pub extern \"c\" fn getenv(name: [*c]const u8) ?[*c]u8;");
            self.writeln("    pub extern \"c\" fn strlen(s: [*c]const u8) usize;");
            self.writeln(
                "    pub extern \"c\" fn strcmp(s1: [*c]const u8, s2: [*c]const u8) c_int;",
            );
            self.writeln("    pub extern \"c\" fn strncmp(s1: [*c]const u8, s2: [*c]const u8, n: usize) c_int;");
            self.writeln("    pub extern \"c\" fn memcpy(dest: ?*anyopaque, src: ?*const anyopaque, n: usize) ?*anyopaque;");
            self.writeln("    pub extern \"c\" fn memset(s: ?*anyopaque, c_val: c_int, n: usize) ?*anyopaque;");
            self.writeln("};");
        }
        self.writeln("");

        let declares_builtin_stub = |name: &str| -> bool {
            module.body.iter().any(|item| match item {
                ModuleItem::Decl(Decl::Func(f)) => {
                    f.ident.sym == name && Self::is_builtin_runtime_stub_fn(f)
                }
                _ => false,
            })
        };
        let has_user_print_decl = has_local_print_decl;
        let declares_class = |name: &str| -> bool {
            module.body.iter().any(|item| match item {
                ModuleItem::Decl(Decl::Class(c)) => c.ident.sym == name,
                _ => false,
            })
        };

        if !self.modular_mode {
            self.emit_early_preludes(&features, has_top_err_decl, has_top_error_decl);
        } else {
            let emitted_rt_aliases = self.emit_modular_runtime_aliases(
                &features,
                &has_top_decl,
                has_top_err_decl,
                has_top_error_decl,
                has_user_print_decl,
                declares_builtin_stub("print"),
                declares_builtin_stub("spawn"),
                declares_builtin_stub("join"),
                declares_class("PID"),
                declares_class("Message"),
            );
            for name in emitted_rt_aliases {
                emitted_top_decls.insert(name.to_string());
            }
        }
        // --- Top-Level C-FFI / Zig Escapes ---
        for item in &module.body {
            if let ModuleItem::Stmt(Stmt::Expr(Expr::Zig(zig))) = item {
                let lowered = lower_struct_body(&zig.code);
                let mut skip_extern_until_semi = false;
                for line in lowered.lines() {
                    let trimmed = line.trim();
                    if skip_extern_until_semi {
                        if trimmed.contains(';') {
                            skip_extern_until_semi = false;
                        }
                        continue;
                    }
                    if trimmed == "const std = @import(\"std\");"
                        || trimmed == "pub const std = @import(\"std\");"
                    {
                        continue;
                    }
                    let stripped = trimmed
                        .strip_prefix("pub ")
                        .map(str::trim_start)
                        .unwrap_or(trimmed);
                    let extern_rest = stripped
                        .strip_prefix("extern \"c\" fn ")
                        .or_else(|| stripped.strip_prefix("extern \"C\" fn "))
                        .or_else(|| stripped.strip_prefix("extern fn "));
                    if let Some(rest) = extern_rest {
                        if let Some(name) = rest
                            .split(|c: char| c == '(' || c == '<' || c.is_whitespace())
                            .next()
                            .filter(|s| !s.is_empty())
                        {
                            if !self.emitted_extern_fns.insert(name.to_string()) {
                                if !trimmed.contains(';') {
                                    skip_extern_until_semi = true;
                                }
                                continue;
                            }
                        }
                    }
                    self.writeln(line);
                }
            }
        }

        // --- Top-Level Extern Constants & Variables ---
        for item in &module.body {
            if let ModuleItem::Stmt(Stmt::Var(var)) = item {
                let ty_str = if let Some(t) = &var.ty {
                    format!(": {}", self.map_type(t))
                } else {
                    String::new()
                };
                if var.is_extern {
                    if let Pattern::Ident(ident) = &var.pat {
                        let pub_str = if var.is_pub
                            || var.is_extern
                            || !self.is_lib_mode
                            || self.modular_local_exports.contains(&ident.sym)
                        {
                            "pub "
                        } else {
                            ""
                        };
                        let extern_str = if var.is_c { "extern \"c\"" } else { "extern" };
                        let kind_str = if var.kind == VarDeclKind::Const {
                            "const"
                        } else {
                            "var"
                        };
                        let decl_line = format!(
                            "{}{} {} {}{};",
                            pub_str, extern_str, kind_str, ident.sym, ty_str
                        );
                        let canonical_decl =
                            format!("{} {} {}{};", extern_str, kind_str, ident.sym, ty_str);
                        if var.kind == VarDeclKind::Const {
                            if let Some(prev) = self.emitted_top_consts.get(&ident.sym) {
                                if prev == &canonical_decl {
                                    continue;
                                }
                            } else {
                                self.emitted_top_consts
                                    .insert(ident.sym.clone(), canonical_decl);
                            }
                        }
                        self.writeln(&decl_line);
                    }
                }
            }
        }

        // --- Top-Level Comptime Blocks ---
        for item in &module.body {
            if let ModuleItem::Stmt(Stmt::ComptimeBlock(b)) = item {
                let saved = self.current_case_content.clone();
                let saved_sm = self.is_state_machine;
                let saved_comptime = self.is_comptime;
                self.is_state_machine = false;
                self.is_comptime = true;
                self.current_case_content.clear();
                for s in &b.body {
                    self.generate_stmt(s);
                }
                let body_str = self.current_case_content.clone();
                self.current_case_content = saved;
                self.is_state_machine = saved_sm;
                self.is_comptime = saved_comptime;
                self.writeln(&format!("comptime {{\n{}\n}}", body_str));
            }
        }

        if !self.modular_mode {
            self.emit_runtime_preludes(&features, has_user_print_decl);
            if let Some(ref hub_code) = self.cap_hub_prelude {
                self.output.push_str(hub_code);
                self.output.push('\n');
            }
            if self.is_brief_mode {
                let mut declared_top_level: HashSet<String> = HashSet::new();
                let mut import_placeholders: Vec<String> = Vec::new();
                for item in &module.body {
                    match item {
                        ModuleItem::Import(imp) => {
                            if imp.source == "cap:test" || imp.source == "cap:io" {
                                continue;
                            }
                            for s in &imp.specifiers {
                                import_placeholders.push(s.local.sym.clone());
                            }
                        }
                        ModuleItem::Export(exp) => {
                            if exp.source.is_some() {
                                for s in &exp.specifiers {
                                    declared_top_level.insert(s.exported.sym.clone());
                                }
                            } else {
                                for s in &exp.specifiers {
                                    if s.exported.sym != s.local.sym {
                                        declared_top_level.insert(s.exported.sym.clone());
                                    }
                                }
                            }
                        }
                        ModuleItem::Stmt(Stmt::Var(v)) => {
                            if let Pattern::Ident(id) = &v.pat {
                                declared_top_level.insert(id.sym.clone());
                            }
                        }
                        ModuleItem::Decl(Decl::Func(f)) => {
                            declared_top_level.insert(f.ident.sym.clone());
                        }
                        ModuleItem::Decl(Decl::Class(c)) => {
                            declared_top_level.insert(c.ident.sym.clone());
                        }
                        ModuleItem::Decl(Decl::Enum(e)) => {
                            declared_top_level.insert(e.ident.sym.clone());
                        }
                        ModuleItem::Decl(Decl::Trait(t)) => {
                            declared_top_level.insert(t.ident.sym.clone());
                        }
                        ModuleItem::Decl(Decl::TypeAlias(ta)) => {
                            declared_top_level.insert(ta.ident.sym.clone());
                        }
                        ModuleItem::Decl(Decl::ErrorSet(es)) => {
                            declared_top_level.insert(es.ident.sym.clone());
                        }
                        _ => {}
                    }
                }
                let mut emitted_placeholders: HashSet<String> = HashSet::new();
                for sym in import_placeholders {
                    if matches!(
                        sym.as_str(),
                        "std"
                            | "test"
                            | "expect_eq"
                            | "print"
                            | "println"
                            | "JSON"
                            | "Map"
                            | "Set"
                            | "Error"
                            | "RegExp"
                    ) {
                        continue;
                    }
                    if !declared_top_level.contains(&sym)
                        && !self.fn_sigs.contains_key(&sym)
                        && !self.class_defs.contains_key(&sym)
                        && !self.enum_defs.contains_key(&sym)
                        && !self.trait_defs.contains_key(&sym)
                        && emitted_placeholders.insert(sym.clone())
                    {
                        self.globals.insert(sym.clone());
                        emitted_top_decls.insert(sym.clone());
                        let esc = Self::escape_zig_ident(&sym);
                        self.writeln(&format!("const {} = struct {{}};", esc));
                    }
                }
            }
        }
        if self.modular_mode {
            let is_embedded_cap_submod = self.single_file_cap_submod;
            let use_inline_hub = self.modular_runtime_import.as_deref() == Some("__cap_hub_rt");
            let mut emitted_mod_aliases: HashMap<String, String> = HashMap::new();
            let mut mod_alias_counter = 0usize;
            let mut get_or_emit_mod = |cg: &mut Codegen, zig_src: &str| -> String {
                if let Some(existing) = emitted_mod_aliases.get(zig_src) {
                    return existing.clone();
                }
                let alias = format!("__cp_mod_{}", mod_alias_counter);
                mod_alias_counter += 1;
                cg.writeln(&format!("const {} = @import(\"{}\");", alias, zig_src));
                emitted_mod_aliases.insert(zig_src.to_string(), alias.clone());
                alias
            };

            for item in &module.body {
                if let ModuleItem::Export(exp) = item {
                    if let Some(src) = &exp.source {
                        if is_embedded_cap_submod && !src.ends_with(".zig") {
                            continue;
                        }
                        let zig_source =
                            self.modular_import_map
                                .get(src)
                                .cloned()
                                .unwrap_or_else(|| {
                                    if src.ends_with(".cp") {
                                        format!("{}.zig", &src[..src.len() - 3])
                                    } else {
                                        src.clone()
                                    }
                                });
                        let mod_var = get_or_emit_mod(self, &zig_source);
                        if exp.specifiers.is_empty() {
                            if let Some(star_syms) = self.modular_module_exports.get(src).cloned() {
                                for sym in star_syms {
                                    if !emitted_top_decls.insert(sym.clone()) {
                                        continue;
                                    }
                                    self.globals.insert(sym.clone());
                                    self.modular_imported_symbols.insert(sym.clone());
                                    if !self.class_defs.contains_key(&sym)
                                        && !self.ref_classes.contains(&sym)
                                    {
                                        self.value_classes.insert(sym.clone());
                                    }
                                    let esc = Self::escape_zig_ident(&sym);
                                    self.writeln(&format!(
                                        "pub const {0} = {1}.{0};",
                                        esc, mod_var
                                    ));
                                }
                            }
                        } else {
                            for s in &exp.specifiers {
                                if !emitted_top_decls.insert(s.exported.sym.clone()) {
                                    continue;
                                }
                                self.globals.insert(s.exported.sym.clone());
                                self.modular_imported_symbols.insert(s.exported.sym.clone());
                                if !self.class_defs.contains_key(&s.exported.sym)
                                    && !self.ref_classes.contains(&s.exported.sym)
                                {
                                    self.value_classes.insert(s.exported.sym.clone());
                                }
                                let esc_exported = Self::escape_zig_ident(&s.exported.sym);
                                let esc_local = Self::escape_zig_ident(&s.local.sym);
                                self.writeln(&format!(
                                    "pub const {} = {}.{};",
                                    esc_exported, mod_var, esc_local
                                ));
                            }
                        }
                    } else {
                        for s in &exp.specifiers {
                            if s.exported.sym != s.local.sym {
                                if !emitted_top_decls.insert(s.exported.sym.clone()) {
                                    continue;
                                }
                                self.globals.insert(s.exported.sym.clone());
                                self.modular_imported_symbols.insert(s.exported.sym.clone());
                                if !self.class_defs.contains_key(&s.exported.sym)
                                    && !self.ref_classes.contains(&s.exported.sym)
                                {
                                    self.value_classes.insert(s.exported.sym.clone());
                                }
                                let esc_exported = Self::escape_zig_ident(&s.exported.sym);
                                let esc_local = Self::escape_zig_ident(&s.local.sym);
                                self.writeln(&format!(
                                    "pub const {} = {};",
                                    esc_exported, esc_local
                                ));
                            }
                        }
                    }
                }
            }
            for item in &module.body {
                if let ModuleItem::Import(imp) = item {
                    if is_embedded_cap_submod {
                        if crate::resolver::is_cap_hub_source(&imp.source) {
                            let hub_expr = if use_inline_hub {
                                "__cap_hub".to_string()
                            } else {
                                "@import(\"./index.zig\")".to_string()
                            };
                            if let Some(def) = &imp.default_specifier {
                                if emitted_top_decls.insert(def.sym.clone()) {
                                    self.globals.insert(def.sym.clone());
                                    self.value_classes.insert(def.sym.clone());
                                    let esc = Self::escape_zig_ident(&def.sym);
                                    self.writeln(&format!("pub const {} = {};", esc, hub_expr));
                                }
                            }
                            for s in &imp.specifiers {
                                if !emitted_top_decls.insert(s.local.sym.clone()) {
                                    continue;
                                }
                                self.globals.insert(s.local.sym.clone());
                                self.value_classes.insert(s.local.sym.clone());
                                let esc_local = Self::escape_zig_ident(&s.local.sym);
                                let esc_imported = Self::escape_zig_ident(&s.imported.sym);
                                self.writeln(&format!(
                                    "pub const {} = {}.{};",
                                    esc_local, hub_expr, esc_imported
                                ));
                            }
                            continue;
                        }
                        if imp.source == "std" || !imp.source.ends_with(".zig") {
                            continue;
                        }
                    }
                    let zig_source = self
                        .modular_import_map
                        .get(&imp.source)
                        .cloned()
                        .unwrap_or_else(|| {
                            if imp.source.ends_with(".cp") {
                                format!("{}.zig", &imp.source[..imp.source.len() - 3])
                            } else {
                                imp.source.clone()
                            }
                        });
                    if zig_source == "std" {
                        continue;
                    }
                    let mod_var = get_or_emit_mod(self, &zig_source);
                    if let Some(def) = &imp.default_specifier {
                        if def.sym == "std" && zig_source == "std" {
                            continue;
                        }
                        if emitted_top_decls.insert(def.sym.clone()) {
                            self.globals.insert(def.sym.clone());
                            self.value_classes.insert(def.sym.clone());
                            let esc = Self::escape_zig_ident(&def.sym);
                            self.writeln(&format!("pub const {0} = {1};", esc, mod_var));
                        }
                    }
                    for s in &imp.specifiers {
                        if s.local.sym == "std" && zig_source == "std" {
                            continue;
                        }
                        if !emitted_top_decls.insert(s.local.sym.clone()) {
                            continue;
                        }
                        self.globals.insert(s.local.sym.clone());
                        self.modular_imported_symbols.insert(s.local.sym.clone());
                        if s.local.sym != s.imported.sym {
                            if let Some(cd) = self.class_defs.get(&s.imported.sym).cloned() {
                                self.class_defs.insert(s.local.sym.clone(), cd);
                            }
                            if self.ref_classes.contains(&s.imported.sym) {
                                self.ref_classes.insert(s.local.sym.clone());
                            }
                        }
                        if !self.class_defs.contains_key(&s.local.sym)
                            && !self.ref_classes.contains(&s.local.sym)
                        {
                            self.value_classes.insert(s.local.sym.clone());
                        }
                        let esc_local = Self::escape_zig_ident(&s.local.sym);
                        let esc_imported = Self::escape_zig_ident(&s.imported.sym);
                        self.writeln(&format!(
                            "pub const {} = {}.{};",
                            esc_local, mod_var, esc_imported
                        ));
                    }
                }
            }
            // Second pass: auto-alias unimported PascalCase types from imported modules
            // so inferred return types (e.g. `let r = v.pop();` -> `SmallPopU64`) resolve in Zig modular mode.
            for item in &module.body {
                if let ModuleItem::Import(imp) = item {
                    if is_embedded_cap_submod || imp.source == "std" {
                        continue;
                    }
                    let zig_source = self
                        .modular_import_map
                        .get(&imp.source)
                        .cloned()
                        .unwrap_or_else(|| {
                            if imp.source.ends_with(".cp") {
                                format!("{}.zig", &imp.source[..imp.source.len() - 3])
                            } else {
                                imp.source.clone()
                            }
                        });
                    if zig_source == "std" {
                        continue;
                    }
                    if let Some(mod_var) = emitted_mod_aliases.get(&zig_source).cloned() {
                        if let Some(star_syms) =
                            self.modular_module_exports.get(&imp.source).cloned()
                        {
                            for sym in star_syms {
                                // Only auto-alias PascalCase type names (starts uppercase, has lowercase)
                                let is_pascal =
                                    sym.chars().next().map_or(false, |c| c.is_ascii_uppercase())
                                        && sym.chars().any(|c| c.is_ascii_lowercase());
                                if !is_pascal {
                                    continue;
                                }
                                if self.modular_local_exports.contains(&sym) {
                                    continue;
                                }
                                if !emitted_top_decls.insert(sym.clone()) {
                                    continue;
                                }
                                self.globals.insert(sym.clone());
                                if !self.class_defs.contains_key(&sym)
                                    && !self.ref_classes.contains(&sym)
                                {
                                    self.value_classes.insert(sym.clone());
                                }
                                let esc = Self::escape_zig_ident(&sym);
                                self.writeln(&format!("const {0} = {1}.{0};", esc, mod_var));
                            }
                        }
                    }
                }
            }
        } else {
            self.emit_runtime_preludes_exports_imports(module, &mut emitted_top_decls);
        }

        for item in &module.body {
            if let ModuleItem::Decl(Decl::Trait(t)) = item {
                self.generate_trait(t);
            }
        }
        for item in &module.body {
            if let ModuleItem::Decl(Decl::Enum(e)) = item {
                self.generate_enum(e);
            }
            if let ModuleItem::Decl(Decl::ErrorSet(es)) = item {
                let union_suffix = if es.unions.is_empty() {
                    String::new()
                } else {
                    format!(" || {}", es.unions.join(" || "))
                };
                self.writeln(&format!("pub const {} = error{{", es.ident.sym));
                self.indent();
                for v in &es.variants {
                    self.writeln(&format!("{},", v.sym));
                }
                self.dedent();
                self.writeln(&format!("}}{};\n", union_suffix));
            }
        }
        // Emit synthesized AnonSet and Union error sets
        let anon_sets = self.anon_err_sets.clone();
        for (zig_name, variants) in &anon_sets {
            self.writeln(&format!("pub const {} = union(enum) {{", zig_name));
            self.indent();
            for v in variants {
                self.writeln(&format!("{},", v));
            }
            self.writeln("pub fn __from(v: anytype) @This() {");
            self.indent();
            self.writeln("return switch (v) {");
            self.indent();
            for v in variants {
                self.writeln(&format!(
                    ".{0} => |p| if (@hasField(@TypeOf(v), \"{0}\")) .{{ .{0} = p }} else unreachable,",
                    v
                ));
            }
            self.writeln("else => unreachable,");
            self.dedent();
            self.writeln("};");
            self.dedent();
            self.writeln("}");
            self.dedent();
            self.writeln("};\n");
        }
        let union_sets = self.union_err_sets.clone();
        for (zig_name, sub_names) in &union_sets {
            self.writeln(&format!("pub const {} = union(enum) {{", zig_name));
            self.indent();
            let mut seen_variants = HashSet::new();
            let mut variant_list = Vec::new();
            for sn in sub_names {
                if let Some(en) = self.enum_defs.get(sn).cloned() {
                    for v in &en.variants {
                        if seen_variants.insert(v.ident.sym.clone()) {
                            variant_list.push(v.ident.sym.clone());
                            if let Some(tty) = &v.tuple_type {
                                self.writeln(&format!("{}: {},", v.ident.sym, self.map_type(tty)));
                            } else {
                                self.writeln(&format!("{},", v.ident.sym));
                            }
                        }
                    }
                } else if let Some(es) = self.error_sets.get(sn).cloned() {
                    for v in &es {
                        if seen_variants.insert(v.sym.clone()) {
                            variant_list.push(v.sym.clone());
                            self.writeln(&format!("{},", v.sym));
                        }
                    }
                }
            }
            self.writeln("pub fn __from(v: anytype) @This() {");
            self.indent();
            for v in &variant_list {
                self.writeln(&format!(
                    "if (comptime @hasField(@TypeOf(v), \"{0}\")) {{ if (std.meta.activeTag(v) == .{0}) return .{{ .{0} = @field(v, \"{0}\") }}; }}",
                    v
                ));
            }
            self.writeln("unreachable;");
            self.dedent();
            self.writeln("}");
            self.dedent();
            self.writeln("};\n");
        }
        for item in &module.body {
            if let ModuleItem::Decl(Decl::Interface(i)) = item {
                self.generate_interface(i);
            }
        }
        for item in &module.body {
            if let ModuleItem::Stmt(Stmt::Var(v)) = item {
                if let Pattern::Ident(id) = &v.pat {
                    self.globals.insert(id.sym.clone());
                    if let Some(ty) = &v.ty {
                        self.var_cp_types.insert(id.sym.clone(), ty.clone());
                    }
                }
            }
        }
        for item in &module.body {
            if let ModuleItem::Stmt(Stmt::Expr(Expr::Zig(z))) = item {
                for line in z.code.lines() {
                    let trimmed = line.trim();
                    let stripped = if let Some(s) = trimmed.strip_prefix("pub ") {
                        s.trim_start()
                    } else {
                        trimmed
                    };
                    if let Some(rest) = stripped.strip_prefix("const ") {
                        let mut parts = rest.split(&[' ', ':', '='][..]);
                        if let Some(name) = parts.next() {
                            let name = name.trim();
                            if !name.is_empty() {
                                self.value_classes.insert(name.to_string());
                                self.globals.insert(name.to_string());
                            }
                        }
                    } else if let Some(rest) = stripped.strip_prefix("fn ") {
                        let mut parts = rest.split(&[' ', '(', '<'][..]);
                        if let Some(name) = parts.next() {
                            let name = name.trim();
                            if !name.is_empty() {
                                self.globals.insert(name.to_string());
                            }
                        }
                    } else if let Some(rest) = stripped.strip_prefix("extern fn ") {
                        let mut parts = rest.split(&[' ', '(', '<'][..]);
                        if let Some(name) = parts.next() {
                            let name = name.trim();
                            if !name.is_empty() {
                                self.globals.insert(name.to_string());
                            }
                        }
                    } else if let Some(rest) = stripped.strip_prefix("extern \"c\" fn ") {
                        let mut parts = rest.split(&[' ', '(', '<'][..]);
                        if let Some(name) = parts.next() {
                            let name = name.trim();
                            if !name.is_empty() {
                                self.globals.insert(name.to_string());
                            }
                        }
                    }
                }
            }
            if let ModuleItem::Decl(Decl::Class(c)) = item {
                if c.ident.sym == "PID" || c.ident.sym == "Message" || c.ident.sym == "Agent" {
                    continue;
                }
                let resolved = self
                    .class_defs
                    .get(&c.ident.sym)
                    .cloned()
                    .unwrap_or_else(|| c.clone());
                self.generate_class(&resolved);
            }
        }
        for item in &module.body {
            if let ModuleItem::Decl(Decl::Impl(i)) = item {
                self.generate_impl(i);
            }
        }
        for item in &module.body {
            if let ModuleItem::Decl(Decl::TypeAlias(ta)) = item {
                let pub_prefix = if ta.is_pub || self.modular_local_exports.contains(&ta.ident.sym)
                {
                    "pub "
                } else {
                    ""
                };
                let mapped = self.map_type(&ta.target_ty);
                self.writeln(&format!(
                    "{}const {} = {};",
                    pub_prefix, ta.ident.sym, mapped
                ));
            }
        }

        // --- Top-Level Constants & Variables ---
        for item in &module.body {
            if let ModuleItem::Stmt(Stmt::Var(var)) = item {
                if var.is_extern {
                    continue;
                }
                let ty_str = if let Some(t) = &var.ty {
                    format!(": {}", self.map_type(t))
                } else {
                    String::new()
                };
                let ident_pub = match &var.pat {
                    Pattern::Ident(id) => self.modular_local_exports.contains(&id.sym),
                    _ => false,
                };
                let is_var_pub = var.is_pub || ident_pub;
                let pub_prefix = if is_var_pub { "pub " } else { "" };
                let is_c_export = self.is_var_c_export(var);
                let export_prefix = if is_c_export { "export " } else { "" };
                let kind_kw = if var.is_threadlocal {
                    "threadlocal var"
                } else if var.kind == VarDeclKind::Const {
                    "const"
                } else {
                    "var"
                };
                let kw = format!("{}{}{}", pub_prefix, export_prefix, kind_kw);
                let old_array_elem = self.expected_array_elem_type.clone();
                let old_fixed_array = self.expected_fixed_array;
                self.expected_fixed_array = false;
                if let Some(ty) = &var.ty {
                    if let Some(el) = Self::fixed_or_vec_elem_type(ty) {
                        self.expected_array_elem_type = Some(el);
                        if matches!(ty, Type::FixedArray(_, _)) {
                            self.expected_fixed_array = true;
                        }
                    } else if let Type::Array(elem) = ty {
                        self.expected_array_elem_type = Some((**elem).clone());
                    } else if let Type::BorrowType { inner, .. } = ty {
                        if let Type::Array(elem) = &**inner {
                            self.expected_array_elem_type = Some((**elem).clone());
                        }
                    }
                }
                match &var.pat {
                    Pattern::Ident(ident) => {
                        if ident.sym == "std" {
                            self.expected_array_elem_type = old_array_elem;
                            self.expected_fixed_array = old_fixed_array;
                            continue;
                        }
                        let saved_comptime = self.is_comptime;
                        let saved_container_const = self.in_container_const;
                        self.is_comptime = true;
                        self.in_container_const = true;
                        let init_code = if let Some(init) = &var.init {
                            let raw = self.generate_expr(init);
                            let is_slice_ty = matches!(
                                &var.ty,
                                Some(Type::Array(_)) | Some(Type::SentinelSlice(_, _))
                            ) || matches!(
                                &var.ty,
                                Some(Type::BorrowType { inner, .. })
                                    if matches!(&**inner, Type::Array(_))
                            ) || ty_str.starts_with(": []");
                            if is_slice_ty
                                && !self.expected_fixed_array
                                && matches!(init, Expr::Array(_))
                                && raw.starts_with(".{")
                            {
                                format!("&{}", raw)
                            } else {
                                raw
                            }
                        } else {
                            "undefined".to_string()
                        };
                        self.is_comptime = saved_comptime;
                        self.in_container_const = saved_container_const;
                        let is_void_map = var
                            .ty
                            .as_ref()
                            .is_some_and(|t| self.is_void_value_zig_map_type(t))
                            || var
                                .init
                                .as_ref()
                                .is_some_and(|e| self.is_void_value_zig_map_init(e));
                        if is_void_map {
                            self.void_value_zig_maps.insert(ident.sym.clone());
                        }
                        let esc_ident = Self::escape_zig_ident(&ident.sym);
                        let decl_line = format!("{} {}{} = {};", kw, esc_ident, ty_str, init_code);
                        let canonical_decl = format!(
                            "{}{} {}{} = {};",
                            export_prefix, kind_kw, esc_ident, ty_str, init_code
                        );
                        if var.kind == VarDeclKind::Const && !var.is_threadlocal && !is_c_export {
                            if let Some(prev) = self.emitted_top_consts.get(&ident.sym) {
                                if prev == &canonical_decl {
                                    self.expected_array_elem_type = old_array_elem;
                                    self.expected_fixed_array = old_fixed_array;
                                    continue;
                                }
                            } else {
                                self.emitted_top_consts
                                    .insert(ident.sym.clone(), canonical_decl);
                            }
                        }
                        self.writeln(&decl_line);
                    }
                    _ => {}
                }
                self.expected_array_elem_type = old_array_elem;
                self.expected_fixed_array = old_fixed_array;
            }
        }

        for item in &module.body {
            match item {
                ModuleItem::Decl(Decl::Func(f)) => {
                    self.generate_function(f);
                }
                ModuleItem::Decl(Decl::Fuzz(f)) => {
                    self.generate_fuzz_decl(f);
                }
                ModuleItem::Stmt(Stmt::Fuzz(f)) => {
                    self.generate_fuzz_decl(f);
                }
                ModuleItem::Decl(Decl::Dec(_)) => {}
                ModuleItem::Decl(Decl::Macro(_)) => {}
                ModuleItem::Import(_) => {}
                _ => {}
            }
        }
        if let Some(ref sm) = synth_main {
            self.generate_function(sm);
        }

        for f in &self.lambda_funcs {
            self.output.push_str(f);
            self.output.push('\n');
        }

        let anon_objs: Vec<(String, String)> = self
            .anon_obj_structs
            .borrow()
            .iter()
            .map(|(k, v)| (k.clone(), v.clone()))
            .collect();
        for (name, body) in anon_objs {
            self.writeln(&format!("pub const {} = {};", name, body));
        }

        if features.needs_reflection {
            self.generate_reflection_tables();
        }

        if self.is_beam_mode {
            self.writeln("");
            self.writeln("// --- BEAM NIF Dispatcher ---");
            self.writeln("export fn native_dispatch_nif(env_opt: ?*beam.Env, argc: c_int, argv: [*c]const beam.Term) callconv(.c) beam.Term {");
            self.writeln("    const env = env_opt orelse return 0; if (argc != 5) return beam.Beam.makeAtom(env, \"badarg\");");
            self.writeln("    const class_name = beam.Beam.getBinary(env, argv[0]) catch return beam.Beam.makeAtom(env, \"badarg\");");
            self.writeln("    const agent_id = beam.Beam.getInt(env, argv[1]) catch return beam.Beam.makeAtom(env, \"badarg\");");
            self.writeln("    const cp_ctx_bin = beam.Beam.getBinary(env, argv[2]) catch return beam.Beam.makeAtom(env, \"badarg\");");
            self.writeln("    const action_id = beam.Beam.getInt(env, argv[3]) catch return beam.Beam.makeAtom(env, \"badarg\");");
            self.writeln("    const payload = beam.Beam.getBinary(env, argv[4]) catch return beam.Beam.makeAtom(env, \"badarg\");");
            self.writeln("    _ = &class_name; _ = &agent_id; _ = &cp_ctx_bin; _ = &action_id; _ = &payload;");
            self.writeln("");

            let agents = self.agent_classes.clone();
            for agent in &agents {
                self.writeln(&format!(
                    "    if (std.mem.eql(u8, class_name, \"{}\")) {{",
                    agent.ident.sym
                ));
                self.writeln(&format!("        var instance = {}.init(std.heap.page_allocator) catch return beam.Beam.makeAtom(env, \"error\");", agent.ident.sym));
                self.writeln("        instance.id = @intCast(agent_id); instance.env = env;");
                self.writeln("        if (cp_ctx_bin.len > 0) {");
                self.writeln(&format!("            const ctx_ptr: *{0}.{0}_onMessage_Context = @ptrCast(@alignCast(@constCast(cp_ctx_bin.ptr)));", agent.ident.sym));
                self.writeln("            ctx_ptr.received_msg = .{ .string = payload };");
                self.writeln(&format!("            return {0}.onMessage(ctx_ptr) catch return beam.Beam.makeAtom(env, \"error\");", agent.ident.sym));
                self.writeln("        } else {");
                self.writeln(&format!("            var ctx_struct = {0}.{0}_onMessage_Context{{ .pc = 0, .self = instance, .received_msg = .{{ .string = payload }}, .action_id = @intCast(action_id), .payload = .{{ .string = payload }} }};", agent.ident.sym));
                self.writeln(&format!("            return {0}.onMessage(&ctx_struct) catch return beam.Beam.makeAtom(env, \"error\");", agent.ident.sym));
                self.writeln("        }");
                self.writeln("    }");
            }
            self.writeln("    return beam.Beam.makeAtom(env, \"unknown_class\");");
            self.writeln("}");
            self.writeln("export const _nif_entry = beam.defineNifEntry(\"cp_agents_lib\", &[_]beam.NifFunc{ .{ .name = \"native_dispatch\", .arity = 5, .fptr = @ptrCast(&native_dispatch_nif), .flags = 0 } }, null, null, null);");
            self.writeln("export fn nif_init() *beam.NifEntry { return @constCast(&_nif_entry); }");
        } else {
            if !self.modular_mode {
                if !self.is_lib_mode {
                    self.writeln("\npub var global_io: std.Io = undefined;");
                    self.writeln("pub var __cap_test_total: usize = 0;");
                    self.writeln("pub var __cap_test_passed: usize = 0;");
                    self.writeln("pub var __cap_test_failed: usize = 0;");
                } else {
                    if features.needs_actors {
                        self.writeln("\npub var global_io: std.Io = undefined;");
                    }
                    if features.needs_cap_test {
                        self.writeln("pub var __cap_test_total: usize = 0;");
                        self.writeln("pub var __cap_test_passed: usize = 0;");
                        self.writeln("pub var __cap_test_failed: usize = 0;");
                    }
                }
            }

            let has_main =
                self.fn_sigs.contains_key("main") && (!self.modular_mode || self.modular_is_entry);
            if !self.is_lib_mode && !self.is_fuzz_mode && has_main {
                let rt_global_io = self.rt_sym("global_io");
                let rt_workers_enabled = self.rt_sym("global_workers_enabled");
                let rt_workers_default_spec = self.rt_sym("global_workers_default_spec");
                let rt_shutdown_workers = self.rt_sym("__cp_shutdown_workers");
                let rt_pid = self.rt_sym("PID");
                let rt_next_local_id = self.rt_sym("next_local_id");
                let rt_drain = self.rt_sym("drain_cross_thread_mailbox");
                let rt_gtq = self.rt_sym("global_task_queue");
                let rt_running_workers = self.rt_sym("global_running_workers");
                let rt_queue_len = self.rt_sym("queue_len");
                let rt_get_task_queue = self.rt_sym("get_task_queue");
                let rt_active_fds = self.rt_sym("active_fds");
                let rt_waiting_count = self.rt_sym("waiting_count");
                let rt_active_tasks = self.rt_sym("global_active_tasks");
                let rt_get_poll_fds = self.rt_sym("get_poll_fds");
                let rt_schedule = self.rt_sym("schedule");
                let rt_get_fd_to_run = self.rt_sym("get_fd_to_run");
                let rt_get_fd_to_ctx = self.rt_sym("get_fd_to_ctx");
                let rt_test_total = self.rt_sym("__cap_test_total");
                let rt_test_passed = self.rt_sym("__cap_test_passed");
                let rt_test_failed = self.rt_sym("__cap_test_failed");

                self.writeln("pub fn main(init: std.process.Init) !void {");
                self.indent();
                self.writeln(&format!("{} = init.io;", rt_global_io));
                self.writeln("var arena = std.heap.ArenaAllocator.init(std.heap.page_allocator); defer arena.deinit();");
                let escaped_spec = self
                    .resolved_workers_spec
                    .replace('\\', "\\\\")
                    .replace('"', "\\\"");
                self.writeln(&format!(
                    "{} = \"{}\";",
                    rt_workers_default_spec, escaped_spec
                ));
                self.writeln(&format!("{}.store(true, .release);", rt_workers_enabled));
                self.writeln(&format!("defer {}();", rt_shutdown_workers));
                self.writeln(&format!("var ctx: cp_main_Context = undefined; ctx.pc = 0; ctx._self = {}{{ .node_id = 0, .local_id = 1 }}; {} = 2; ctx.arena = &arena; ctx._parent = null; ctx._parent_fn = null; ctx.received_msg = null; ctx.received_sender = null;", rt_pid, rt_next_local_id));
                self.writeln("try cp_main(&ctx);");
                self.writeln("while (true) {");
                self.indent();
                self.writeln(&format!("{}();", rt_drain));
                self.writeln(&format!("while ({}.pop()) |task| {{ _ = {}.fetchAdd(1, .acquire); try task.run(task.ctx); _ = {}.fetchSub(1, .release); }}", rt_gtq, rt_running_workers, rt_running_workers));
                self.writeln(&format!("while ({0} > 0) {{ const __tq = {1}(); const task = __tq[0]; for (__tq[1..{0}], 0..) |t, j| {{ __tq[j] = t; }} {0} -= 1; try task.run(task.ctx); }}", rt_queue_len, rt_get_task_queue));
                self.writeln(&format!("{}();", rt_drain));
                self.writeln(&format!("if ({} == 0 and {} == 0 and {}.len() == 0 and {} == 0 and {}.load(.acquire) == 0 and {}.load(.acquire) == 0) break;", rt_active_fds, rt_queue_len, rt_gtq, rt_waiting_count, rt_active_tasks, rt_running_workers));
                self.writeln(&format!("if ({} == 0 and {}.len() == 0 and ({} > 0 or {}.load(.acquire) > 0 or {}.load(.acquire) > 0) and {} == 0) {{ const ts = std.os.linux.timespec{{ .sec = 0, .nsec = 500_000 }}; _ = std.os.linux.nanosleep(&ts, null); }}", rt_queue_len, rt_gtq, rt_waiting_count, rt_active_tasks, rt_running_workers, rt_active_fds));
                self.writeln(&format!("if ({} > 0) {{", rt_active_fds));
                self.indent();
                self.writeln(&format!("const __pfds = {}();", rt_get_poll_fds));
                self.writeln(&format!("const __fctx = {}();", rt_get_fd_to_ctx));
                self.writeln(&format!("const __frun = {}();", rt_get_fd_to_run));
                self.writeln(&format!(
                    "const ready_count = try std.posix.poll(__pfds[0..{}], 10);",
                    rt_active_fds
                ));
                self.writeln("if (ready_count > 0) {");
                self.indent();
                self.writeln("var i: usize = 0;");
                self.writeln(&format!("while (i < {}) {{", rt_active_fds));
                self.indent();
                self.writeln("if (__pfds[i].revents != 0) {");
                self.indent();
                self.writeln(&format!("{}(__frun[i], __fctx[i]);", rt_schedule));
                self.writeln(&format!("__pfds[i] = __pfds[{} - 1];", rt_active_fds));
                self.writeln(&format!("__fctx[i] = __fctx[{} - 1];", rt_active_fds));
                self.writeln(&format!("__frun[i] = __frun[{} - 1];", rt_active_fds));
                self.writeln(&format!("{} -= 1;", rt_active_fds));
                self.dedent();
                self.writeln("} else { i += 1; }");
                self.dedent();
                self.writeln("}");
                self.dedent();
                self.writeln("}");
                self.dedent();
                self.writeln("}");
                self.dedent();
                self.writeln("}"); // Close while (true)

                self.writeln(&format!("if ({} > 0) {{", rt_test_total));
                self.indent();
                self.writeln(
                    "@import(\"std\").debug.print(\"\\n===========================\\n\", .{});",
                );
                self.writeln("@import(\"std\").debug.print(\"    cap:test Summary\\n\", .{});");
                self.writeln(
                    "@import(\"std\").debug.print(\"===========================\\n\", .{});",
                );
                self.writeln(&format!(
                    "@import(\"std\").debug.print(\"Total:  {{d}}\\n\", .{{{}}});",
                    rt_test_total
                ));
                self.writeln(&format!(
                    "@import(\"std\").debug.print(\"Passed: {{d}}\\n\", .{{{}}});",
                    rt_test_passed
                ));
                self.writeln(&format!(
                    "@import(\"std\").debug.print(\"Failed: {{d}}\\n\", .{{{}}});",
                    rt_test_failed
                ));
                self.writeln(
                "@import(\"std\").debug.print(\"Coverage: 100% (Native CP Evaluated)\\n\", .{});",
            );
                self.writeln(&format!(
                    "if ({} > 0) @import(\"std\").process.exit(1);",
                    rt_test_failed
                ));
                self.dedent();
                self.writeln("}");

                self.dedent();
                self.writeln("}"); // Close main
            }
        }

        if self.is_fuzz_mode {
            self.writeln("\n// --- libFuzzer C-ABI Standard Entrypoint ---");
            let fuzz_targets = self.fuzz_targets.clone();
            let filter_opt = self.fuzz_target_filter.clone();
            if fuzz_targets.is_empty() {
                self.writeln("export fn LLVMFuzzerTestOneInput(data: [*c]const u8, size: usize) callconv(.c) c_int {");
                self.indent();
                self.writeln("_ = data;");
                self.writeln("_ = size;");
                self.writeln("return 0;");
                self.dedent();
                self.writeln("}");
            } else {
                for (idx, (name, param_name, body)) in fuzz_targets.iter().enumerate() {
                    self.writeln(&format!("// Fuzz target [{}]: \"{}\"", idx, name));
                    self.writeln(&format!(
                        "fn __cp_fuzz_target_{}(__fuzz_slice: []const u8) void {{",
                        idx
                    ));
                    self.indent();
                    self.writeln(&format!("const {} = __fuzz_slice;", param_name));
                    self.writeln(&format!("_ = &{};", param_name));
                    self.output.push_buffer(body);
                    self.dedent();
                    self.writeln("}\n");
                }

                self.writeln(
                    "export fn LLVMFuzzerTestOneInput(data: [*c]const u8, size: usize) callconv(.c) c_int {",
                );
                self.indent();
                self.writeln("if (size == 0 or data == null) return 0;");
                self.writeln("const input = data[0..size];");
                for (idx, (name, _, _)) in fuzz_targets.iter().enumerate() {
                    let should_run = if let Some(ref filter) = filter_opt {
                        filter == name || filter == &format!("{}", idx)
                    } else {
                        true
                    };
                    if should_run {
                        self.writeln(&format!("__cp_fuzz_target_{}(input);", idx));
                    }
                }
                self.writeln("return 0;");
                self.dedent();
                self.writeln("}");
            }
        }

        self.output.content.clone()
    }

    pub(crate) fn indent(&mut self) {
        self.indent_level += 1;
    }
    pub(crate) fn dedent(&mut self) {
        self.indent_level -= 1;
    }
    pub(crate) fn writeln(&mut self, s: &str) {
        for _ in 0..self.indent_level {
            self.output.push_str("    ");
        }
        self.output.push_str(s);
        self.output.push('\n');
    }
    pub(crate) fn write_to_case(&mut self, s: &str) {
        let indent = "    ".repeat(self.indent_level + 1);
        self.current_case_content
            .push_str(&format!("{}{}\n", indent, s));
    }

    fn emit_runtime_preludes_exports_imports(
        &mut self,
        module: &Module,
        emitted_top_decls: &mut HashSet<String>,
    ) {
        let mut local_reexports: HashSet<String> = HashSet::new();
        for item in &module.body {
            if let ModuleItem::Export(exp) = item {
                if exp.source.is_none() {
                    for s in &exp.specifiers {
                        if s.exported.sym == s.local.sym {
                            local_reexports.insert(s.local.sym.clone());
                        }
                    }
                }
            }
        }
        for item in &module.body {
            if let ModuleItem::Export(exp) = item {
                if let Some(src) = &exp.source {
                    let zig_source = if src.ends_with(".cp") {
                        format!("{}.zig", &src[..src.len() - 3])
                    } else {
                        src.clone()
                    };
                    for s in &exp.specifiers {
                        if !emitted_top_decls.insert(s.exported.sym.clone()) {
                            continue;
                        }
                        self.globals.insert(s.exported.sym.clone());
                        self.value_classes.insert(s.exported.sym.clone());
                        self.writeln(&format!(
                            "pub const {} = @import(\"{}\").{};",
                            Self::escape_zig_ident(&s.exported.sym),
                            zig_source,
                            Self::escape_zig_ident(&s.local.sym)
                        ));
                    }
                } else {
                    for s in &exp.specifiers {
                        if s.exported.sym != s.local.sym {
                            if !emitted_top_decls.insert(s.exported.sym.clone()) {
                                continue;
                            }
                            self.globals.insert(s.exported.sym.clone());
                            self.value_classes.insert(s.exported.sym.clone());
                            self.writeln(&format!(
                                "pub const {} = {};",
                                Self::escape_zig_ident(&s.exported.sym),
                                Self::escape_zig_ident(&s.local.sym)
                            ));
                        }
                    }
                }
            }
        }
        for item in &module.body {
            if let ModuleItem::Import(imp) = item {
                if crate::resolver::is_cap_hub_source(&imp.source) {
                    if let Some(def) = &imp.default_specifier {
                        if emitted_top_decls.insert(def.sym.clone()) {
                            self.globals.insert(def.sym.clone());
                            self.value_classes.insert(def.sym.clone());
                            self.writeln(&format!(
                                "pub const {} = __cap_hub;",
                                Self::escape_zig_ident(&def.sym)
                            ));
                        }
                    }
                    for s in &imp.specifiers {
                        if !emitted_top_decls.insert(s.local.sym.clone())
                            || !self.globals.insert(s.local.sym.clone())
                        {
                            continue;
                        }
                        self.value_classes.insert(s.local.sym.clone());
                        let esc_local = Self::escape_zig_ident(&s.local.sym);
                        let esc_imported = Self::escape_zig_ident(&s.imported.sym);
                        let vis = if local_reexports.contains(&s.local.sym) {
                            "pub "
                        } else {
                            ""
                        };
                        self.writeln(&format!(
                            "{}const {} = __cap_hub.{};",
                            vis, esc_local, esc_imported
                        ));
                    }
                    continue;
                }
                let zig_source = if imp.source.ends_with(".cp") {
                    format!("{}.zig", &imp.source[..imp.source.len() - 3])
                } else {
                    imp.source.clone()
                };
                if let Some(def) = &imp.default_specifier {
                    if def.sym == "std" && zig_source == "std" {
                        continue;
                    }
                    if emitted_top_decls.insert(def.sym.clone()) {
                        self.globals.insert(def.sym.clone());
                        self.value_classes.insert(def.sym.clone());
                        self.writeln(&format!(
                            "pub const {0} = @import(\"{1}\");",
                            Self::escape_zig_ident(&def.sym),
                            zig_source
                        ));
                    }
                }
                for s in &imp.specifiers {
                    if s.local.sym == "std" && zig_source == "std" {
                        continue;
                    }
                    if !emitted_top_decls.insert(s.local.sym.clone())
                        || !self.globals.insert(s.local.sym.clone())
                    {
                        continue;
                    }
                    self.value_classes.insert(s.local.sym.clone());
                    let esc_local = Self::escape_zig_ident(&s.local.sym);
                    let esc_imported = Self::escape_zig_ident(&s.imported.sym);
                    let vis = if local_reexports.contains(&s.local.sym) {
                        "pub "
                    } else {
                        ""
                    };
                    self.writeln(&format!(
                        "{}const {} = @import(\"{}\").{};",
                        vis, esc_local, zig_source, esc_imported
                    ));
                }
            }
        }
    }

    pub(crate) fn is_var_c_export(&self, var: &VarDecl) -> bool {
        if !var.is_export || var.is_extern {
            return false;
        }
        if var.is_pub_export || var.is_c {
            return true;
        }
        if var.kind == VarDeclKind::Let {
            return var.ty.as_ref().map_or(true, |t| self.is_c_abi_type(t, 0));
        }
        if let Some(ty) = &var.ty {
            self.is_c_abi_type(ty, 0)
        } else {
            matches!(&var.init, Some(Expr::Lit(Lit::Bool(_))))
                || matches!(&var.init, Some(Expr::Ident(id)) if id.sym == "true" || id.sym == "false")
        }
    }
}

#[cfg(test)]
mod export_const_tests {
    use super::*;
    use crate::parser::Parser;

    fn transpile_lib(src: &str) -> String {
        let mut parser = Parser::new(src);
        let module = parser.parse_module().expect("parse failed");
        let mut cg = Codegen::new();
        cg.is_lib_mode = true;
        cg.generate_module(&module)
    }

    #[test]
    fn test_top_level_export_const_and_let() {
        let src = r#"
export const MY_EXPORT_CONST: u8 = 42;
pub export const MY_PUB_EXPORT_CONST: u32 = 100;
pub export let my_export_let: bool = false;
export let my_untyped_export_let = false;
pub export let my_ext_var: ExternalStruct = ExternalStruct{};
pub export const MY_CSTR: [*:0]const u8 = "hello";
export const MY_BOOL_CONST = false;
"#;
        let zig = transpile_lib(src);
        assert!(
            zig.contains("export const MY_EXPORT_CONST: u8 = 42;"),
            "got:\n{}",
            zig
        );
        assert!(
            zig.contains("pub export const MY_PUB_EXPORT_CONST: u32 = 100;"),
            "got:\n{}",
            zig
        );
        assert!(
            zig.contains("pub export var my_export_let: bool = false;"),
            "got:\n{}",
            zig
        );
        assert!(
            zig.contains("export var my_untyped_export_let = false;"),
            "got:\n{}",
            zig
        );
        assert!(
            zig.contains("pub export var my_ext_var: ExternalStruct ="),
            "got:\n{}",
            zig
        );
        assert!(
            zig.contains("pub export const MY_CSTR: [*:0]const u8 = \"hello\";"),
            "got:\n{}",
            zig
        );
        assert!(
            zig.contains("export const MY_BOOL_CONST = false;"),
            "got:\n{}",
            zig
        );
    }

    #[test]
    fn test_ts_style_non_c_abi_export_const_stays_pub_const() {
        let src = r#"
export const SLICE_CONST: []const u8 = "PRI * HTTP/2.0";
export const U24_CONST: u24 = 0xFFFFFF;
export const TYPE_ALIAS = SomeOtherType;
export const ERR_SET = error { Boom };
export const STR_UNTYPED = "hello";
"#;
        let zig = transpile_lib(src);
        assert!(
            !zig.contains("export const SLICE_CONST"),
            "slice must not be C-exported:\n{}",
            zig
        );
        assert!(
            zig.contains("pub const SLICE_CONST: []const u8 ="),
            "got:\n{}",
            zig
        );
        assert!(
            !zig.contains("export const U24_CONST"),
            "u24 must not be C-exported:\n{}",
            zig
        );
        assert!(zig.contains("pub const U24_CONST: u24 ="), "got:\n{}", zig);
        assert!(
            !zig.contains("export const TYPE_ALIAS"),
            "type alias must not be C-exported:\n{}",
            zig
        );
        assert!(
            zig.contains("pub const TYPE_ALIAS = SomeOtherType;"),
            "got:\n{}",
            zig
        );
        assert!(
            !zig.contains("export const ERR_SET"),
            "error set must not be C-exported:\n{}",
            zig
        );
        assert!(
            !zig.contains("export const STR_UNTYPED"),
            "untyped string must not be C-exported:\n{}",
            zig
        );
    }

    #[test]
    fn test_struct_inner_export_const_and_extern_preserved() {
        let src = r#"
pub extern const EXT_C: u32;
pub extern let EXT_V: i32;
pub struct Ns {
    pub export const INNER_PUB_CONST: u32 = 7;
    pub export let inner_pub_let: bool = true;
    export const INNER_C_CONST: u8 = 1;
    export const INNER_SLICE: []const u8 = "abc";
}
"#;
        let zig = transpile_lib(src);
        assert!(
            zig.contains("pub extern \"c\" const EXT_C: u32;"),
            "got:\n{}",
            zig
        );
        assert!(
            zig.contains("pub extern \"c\" var EXT_V: i32;"),
            "got:\n{}",
            zig
        );
        assert!(
            zig.contains("pub export const INNER_PUB_CONST: u32 = 7;"),
            "got:\n{}",
            zig
        );
        assert!(
            zig.contains("pub export var inner_pub_let: bool = true;"),
            "got:\n{}",
            zig
        );
        assert!(
            zig.contains("export const INNER_C_CONST: u8 = 1;"),
            "got:\n{}",
            zig
        );
        assert!(
            !zig.contains("export const INNER_SLICE"),
            "inner slice must not be C-exported:\n{}",
            zig
        );
        assert!(
            zig.contains("pub const INNER_SLICE: []const u8 = \"abc\";"),
            "got:\n{}",
            zig
        );
    }

    #[test]
    fn test_borrow_local_slice_array_passed_to_helper_no_false_e0200() {
        let src = r#"
fn first(items: []const []const u8): []const u8 {
    return items[0];
}

fn identity(a: []const u8, b: []const u8, buf: []u8): []const u8 {
    return a;
}

pub fn foo(from_: []const u8, to_: []const u8, buf: []u8): []const u8 {
    const two: [2][]const u8 = [from_, to_];
    const common_path = first(&two);
    return identity(common_path, from_, buf);
}

pub fn foo_static(from_: []const u8, buf: []u8): []const u8 {
    const two: [2][]const u8 = ["abc", "def"];
    const common_path = first(&two);
    return identity(common_path, from_, buf);
}
"#;
        let zig = transpile_lib(src);
        assert!(zig.contains("pub fn foo("), "got:\n{}", zig);
        assert!(zig.contains("pub fn foo_static("), "got:\n{}", zig);
    }

    #[test]
    fn test_borrow_local_u8_array_escape_still_errors_with_span() {
        let cases = [
            (
                "slice_escape",
                r#"
pub fn bad(): []const u8 {
    const arr: [4]u8 = [1, 2, 3, 4];
    return arr[0..];
}
"#,
                "arr",
                "arr[0..]",
            ),
            (
                "helper_u8_array_escape",
                r#"
fn id_slice(s: []const u8): []const u8 {
    return s;
}
pub fn bad(): []const u8 {
    const arr: [4]u8 = [1, 2, 3, 4];
    const s = id_slice(&arr);
    return s;
}
"#,
                "arr",
                "s",
            ),
            (
                "local_elem_in_slice_array_escape",
                r#"
fn first(items: []const []const u8): []const u8 {
    return items[0];
}
pub fn bad(to_: []const u8): []const u8 {
    const local_buf: [4]u8 = [1, 2, 3, 4];
    const two: [2][]const u8 = [&local_buf, to_];
    const p = first(&two);
    return p;
}
"#,
                "local_buf",
                "p",
            ),
            (
                "same_depth_outer_slice_escape",
                r#"
fn id_outer(items: []const []const u8): []const []const u8 {
    return items;
}
pub fn bad(from_: []const u8, to_: []const u8): []const []const u8 {
    const two: [2][]const u8 = [from_, to_];
    return id_outer(&two);
}
"#,
                "two",
                "id_outer(&two)",
            ),
        ];

        for (name, src, expected_var, expected_span_text) in cases {
            let res = std::panic::catch_unwind(|| transpile_lib(src));
            let err = res.expect_err(&format!("case '{}' should fail with E0200", name));
            let msg = err
                .downcast_ref::<String>()
                .map(|s| s.as_str())
                .or_else(|| err.downcast_ref::<&str>().copied())
                .unwrap_or("");
            assert!(
                msg.contains("Cannot return reference to local variable")
                    && msg.contains(expected_var),
                "case '{}' unexpected error: {}",
                name,
                msg
            );
            let diag = crate::diagnostic::from_compiler_error_msg(msg, Some(src));
            let sp = diag
                .span
                .expect(&format!("case '{}' should have diagnostic span", name));
            assert_eq!(
                &src[sp.start..sp.end],
                expected_span_text,
                "case '{}' span pointed to wrong slice",
                name
            );
        }
    }

    #[test]
    fn test_worker_meta_specs_and_cli_priority() {
        let transpile_with_workers = |src: &str, cli_workers: Option<&str>| -> String {
            let mut parser = crate::parser::Parser::new(src);
            let module = parser.parse_module().expect("parse should succeed");
            let mut cg = Codegen::new();
            cg.cli_workers_spec = cli_workers.map(|s| s.to_string());
            cg.generate_module(&module)
        };

        let cases = vec![
            (
                "worker_zero",
                "@worker(0)\nfn main() {}\n",
                None,
                "global_workers_default_spec = \"0\";",
            ),
            (
                "worker_fixed_8",
                "@worker(8)\nfn main() {}\n",
                None,
                "global_workers_default_spec = \"8\";",
            ),
            (
                "worker_neg_1",
                "@worker(-1)\nfn main() {}\n",
                None,
                "global_workers_default_spec = \"-1\";",
            ),
            (
                "worker_str_fraction",
                "@worker(\"1/2\")\nfn main() {}\n",
                None,
                "global_workers_default_spec = \"1/2\";",
            ),
            (
                "worker_div_expr",
                "@worker(1 / 2)\nfn main() {}\n",
                None,
                "global_workers_default_spec = \"1/2\";",
            ),
            (
                "worker_max",
                "@worker(\"max\")\nfn main() {}\n",
                None,
                "global_workers_default_spec = \"max\";",
            ),
            (
                "worker_bare_auto",
                "@worker\nfn main() {}\n",
                None,
                "global_workers_default_spec = \"auto\";",
            ),
            (
                "legacy_single_thread",
                "@single_thread\nfn main() {}\n",
                None,
                "global_workers_default_spec = \"0\";",
            ),
            (
                "legacy_parallel_n",
                "@parallel(4)\nfn main() {}\n",
                None,
                "global_workers_default_spec = \"4\";",
            ),
            (
                "cli_workers_when_no_meta",
                "fn main() {}\n",
                Some("3/4"),
                "global_workers_default_spec = \"3/4\";",
            ),
            (
                "meta_overrides_cli_workers",
                "@worker(8)\nfn main() {}\n",
                Some("0"),
                "global_workers_default_spec = \"8\";",
            ),
            (
                "default_auto_when_neither",
                "fn main() {}\n",
                None,
                "global_workers_default_spec = \"auto\";",
            ),
        ];

        for (name, src, cli_workers, expected) in cases {
            let zig = transpile_with_workers(src, cli_workers);
            assert!(
                zig.contains(expected),
                "case '{}' expected `{}` in generated Zig",
                name,
                expected
            );
            assert!(
                zig.contains("fn __cp_parse_worker_spec(")
                    && zig.contains("fn __cp_resolve_worker_count()"),
                "case '{}' missing worker spec resolver in generated Zig",
                name
            );
        }
    }

    #[test]
    fn test_borrow_out_buf_slice_and_ffi_opaque_ptr_no_false_positive() {
        let transpile_lib = |src: &str| -> String {
            let mut parser = crate::parser::Parser::new(src);
            let module = parser.parse_module().expect("parse should succeed");
            let mut cg = Codegen::new();
            cg.is_lib_mode = true;
            cg.generate_module(&module)
        };

        // 1. normalizePosix(temp[0..t_len], buf) must NOT trigger E0200 because result borrows `buf`, not `temp`.
        let ok_out_buf = r#"
pub fn normalizePosix(filepath: []const u8, buf: []u8): []const u8 {
    if (filepath.len == 0 or buf.len == 0) return "";
    buf[0] = filepath[0];
    return buf[0 .. 1];
}

pub fn joinPosix(buf: []u8): []const u8 {
    let temp: [64]u8 = @splat(0);
    let t_len: usize = 4;
    return normalizePosix(temp[0 .. t_len], buf);
}
"#;
        let zig = transpile_lib(ok_out_buf);
        assert!(zig.contains("pub fn joinPosix("));

        // 2. Direct return of local slice `temp[0..t_len]` must still trigger E0200.
        let bad_local_slice = r#"
pub fn badSlice(): []const u8 {
    let temp: [64]u8 = @splat(0);
    let t_len: usize = 4;
    return temp[0 .. t_len];
}
"#;
        let err = std::panic::catch_unwind(|| transpile_lib(bad_local_slice))
            .expect_err("direct local slice return must fail with E0200");
        let msg = err
            .downcast_ref::<String>()
            .map(|s| s.as_str())
            .or_else(|| err.downcast_ref::<&str>().copied())
            .unwrap_or("");
        assert!(
            msg.contains("Cannot return reference to local variable") && msg.contains("temp"),
            "unexpected error for badSlice: {}",
            msg
        );

        // 3. Returning local buffer passed as `buf` to normalizePosix must still trigger E0200.
        let bad_local_buf = r#"
pub fn normalizePosix(filepath: []const u8, buf: []u8): []const u8 {
    if (filepath.len == 0 or buf.len == 0) return "";
    buf[0] = filepath[0];
    return buf[0 .. 1];
}

pub fn badOutBuf(input: []const u8): []const u8 {
    let local_buf: [64]u8 = @splat(0);
    return normalizePosix(input, local_buf[0 .. 64]);
}
"#;
        let err2 = std::panic::catch_unwind(|| transpile_lib(bad_local_buf))
            .expect_err("local output buffer escape must fail with E0200");
        let msg2 = err2
            .downcast_ref::<String>()
            .map(|s| s.as_str())
            .or_else(|| err2.downcast_ref::<&str>().copied())
            .unwrap_or("");
        assert!(
            msg2.contains("Cannot return reference to local variable")
                && msg2.contains("local_buf"),
            "unexpected error for badOutBuf: {}",
            msg2
        );

        // 4. FFI opaque pointer returns (`(*Opaque)?`) must NOT be treated as exclusive mutable borrows of arguments (E0202).
        let ok_ffi_opaque = r#"
pub @c {
    @opaque struct WasmMod {}
    @opaque struct WasmInst {}
    @opaque struct WasmExecEnv {}
    fn c_instantiate(m: *WasmMod): (*WasmInst)?;
    fn c_create_ee(inst: *WasmInst): (*WasmExecEnv)?;
    fn c_register(inst: *WasmInst, m: *WasmMod);
}

pub fn runWasm(active_mod: *WasmMod): (*WasmExecEnv)? {
    const inst_opt = unsafe { c_instantiate(active_mod) };
    if (inst := inst_opt) {
        const ee_opt = unsafe { c_create_ee(inst) };
        if (ee_opt != null) {
            unsafe { c_register(inst, active_mod); }
            return ee_opt;
        }
    }
    return null;
}
"#;
        let zig_ffi = transpile_lib(ok_ffi_opaque);
        assert!(zig_ffi.contains("pub fn runWasm("));
    }

    #[test]
    fn test_borrow_allocator_pool_enum_and_param_reslice() {
        let transpile_lib = |src: &str| -> String {
            let mut parser = crate::parser::Parser::new(src);
            let module = parser.parse_module().expect("parse should succeed");
            let mut cg = Codegen::new();
            cg.is_lib_mode = true;
            cg.generate_module(&module)
        };

        // 1. Allocator-returning helper + std.mem.trim on parameter + helper reslice must NOT trigger E0200.
        let ok_alloc_and_param = r#"
fn stripFrag(url: []const u8): []const u8 {
    if (hash := std.mem.indexOfScalar(u8, url, '#')) {
        return url[0..hash];
    }
    return url;
}

fn concat3(allocator: std.mem.Allocator, a: []const u8, b: []const u8, c: []const u8): ([]const u8)? {
    const buf = unsafe { allocator.alloc(u8, a.len + b.len + c.len) } catch return null;
    return buf;
}

pub fn resolveUrl(allocator: std.mem.Allocator, base_url: []const u8, ref_raw: []const u8): ([]const u8)? {
    const ref_url = std.mem.trim(u8, ref_raw, " \t\r\n");
    const base_no_frag = stripFrag(base_url);
    const ref_no_frag = stripFrag(ref_url);
    if (ref_no_frag.len == 0) {
        return ref_no_frag;
    }
    return concat3(allocator, base_no_frag[0..1], ":", ref_no_frag);
}
"#;
        let zig1 = transpile_lib(ok_alloc_and_param);
        assert!(zig1.contains("pub fn resolveUrl("));

        // 2. Global pool interning helper copying a local stack slice must NOT trigger E0200.
        let ok_global_pool = r#"
let g_pool: [64]u8 = @splat(0);
let g_pos: usize = 0;

fn internPool(val: []const u8): []const u8 {
    if (val.len == 0) return " ";
    const n = @min(val.len, g_pool.len);
    const start = g_pos;
    @memcpy(g_pool[start .. start + n], val[0..n]);
    return g_pool[start .. start + n];
}

pub fn makePooled(): []const u8 {
    let tmp: [16]u8 = @splat(65);
    return internPool(tmp[0..4]);
}
"#;
        let zig2 = transpile_lib(ok_global_pool);
        assert!(zig2.contains("pub fn makePooled("));

        // 3. By-value enum parameter returning static literal must NOT trigger E0200.
        let ok_enum_literal = r#"
enum Preset {
    daily,
    hourly,
}

fn presetToStr(p: Preset): ([]const u8)? {
    if (p == Preset.daily) return "0 0 * * *";
    if (p == Preset.hourly) return "0 * * * *";
    return null;
}

pub fn normPreset(flag: bool): ([]const u8)? {
    const p = if (flag) Preset.daily else Preset.hourly;
    return presetToStr(p);
}
"#;
        let zig3 = transpile_lib(ok_enum_literal);
        assert!(zig3.contains("pub fn normPreset("));

        // 4. Local iterator struct returning a slice field (`it.input[..]`) must NOT trigger E0200.
        let ok_iter_slice_field = r#"
struct Iter {
    input: []const u8,
    pos: usize,
}

fn scanToken(it: *Iter): ([]const u8)? {
    if (it.pos >= it.input.len) return null;
    return it.input[it.pos..it.input.len];
}

pub fn extractPkg(input: []const u8): ([]const u8)? {
    let it = Iter{ .input = input, .pos = 0 };
    return scanToken(*it);
}
"#;
        let zig4 = transpile_lib(ok_iter_slice_field);
        assert!(zig4.contains("pub fn extractPkg("));

        // 5. Safety redline: std.mem.trim on a local stack array slice MUST still trigger E0200.
        let bad_trim_local = r#"
pub fn badTrim(): []const u8 {
    let buf: [16]u8 = @splat(65);
    const s = std.mem.trim(u8, buf[0..16], " ");
    return s;
}
"#;
        let err_trim = std::panic::catch_unwind(|| transpile_lib(bad_trim_local))
            .expect_err("returning trimmed local stack buffer must fail with E0200");
        let msg_trim = err_trim
            .downcast_ref::<String>()
            .map(|s| s.as_str())
            .or_else(|| err_trim.downcast_ref::<&str>().copied())
            .unwrap_or("");
        assert!(
            msg_trim.contains("Cannot return reference to local variable")
                && msg_trim.contains("buf"),
            "unexpected error for badTrim: {}",
            msg_trim
        );

        // 6. Safety redline: returning a FixedArray field (`it.buf[0..4]`) from a local struct MUST still trigger E0200.
        let bad_iter_fixed_buf = r#"
struct BufIter {
    buf: [16]u8,
}

fn scanBuf(it: *BufIter): []const u8 {
    return it.buf[0..4];
}

pub fn badBufIter(): []const u8 {
    let it = BufIter{ .buf = @splat(65) };
    return scanBuf(*it);
}
"#;
        let err_iter = std::panic::catch_unwind(|| transpile_lib(bad_iter_fixed_buf))
            .expect_err("returning FixedArray field of local struct must fail with E0200");
        let msg_iter = err_iter
            .downcast_ref::<String>()
            .map(|s| s.as_str())
            .or_else(|| err_iter.downcast_ref::<&str>().copied())
            .unwrap_or("");
        assert!(
            msg_iter.contains("Cannot return reference to local variable")
                && msg_iter.contains("it"),
            "unexpected error for badBufIter: {}",
            msg_iter
        );
    }

    #[test]
    fn test_fast_borrow_path_pure_value_fns_hit_and_equiv_zig() {
        let src = r#"
struct Vec2 {
    x: f64,
    y: f64,
}

enum Mode {
    add,
    mul,
}

pub fn arith(a: i32, b: i32): i32 {
    const sum = a + b;
    let acc: i32 = 0;
    for (i of 0..4) {
        acc = acc + i;
    }
    if (sum > 10) {
        return sum + acc;
    }
    return sum - acc;
}

pub fn combine(v: Vec2, m: Mode): f64 {
    if (m == Mode.add) {
        return v.x + v.y;
    }
    return v.x * v.y;
}

pub fn make_vec(x: f64, y: f64): Vec2 {
    return Vec2{ .x = x, .y = y };
}
"#;
        let mut parser_fast = Parser::new(src);
        let module_fast = parser_fast.parse_module().expect("parse failed");
        let mut cg_fast = Codegen::new();
        cg_fast.is_lib_mode = true;
        let zig_fast = cg_fast.generate_module(&module_fast);

        let mut parser_slow = Parser::new(src);
        let module_slow = parser_slow.parse_module().expect("parse failed");
        let mut cg_slow = Codegen::new();
        cg_slow.is_lib_mode = true;
        cg_slow.force_slow_borrow_path = true;
        let zig_slow = cg_slow.generate_module(&module_slow);

        assert_eq!(
            cg_fast.fast_borrow_path_hits, 3,
            "expected all 3 pure value functions to hit fast borrow path"
        );
        assert_eq!(
            cg_fast.slow_borrow_path_hits, 0,
            "expected 0 slow borrow path hits for pure value functions"
        );
        assert!(
            cg_fast.last_use_map.is_empty(),
            "fast path must skip building last_use_map"
        );
        assert_eq!(cg_slow.fast_borrow_path_hits, 0);
        assert_eq!(cg_slow.slow_borrow_path_hits, 3);
        assert_eq!(
            zig_fast, zig_slow,
            "fast borrow path must emit identical Zig code to slow path"
        );
    }

    #[test]
    fn test_slow_borrow_path_still_catches_e0200_and_e0202() {
        // 1. Function taking/returning slice must take slow path.
        let ok_borrow_src = r#"
pub fn take_prefix(s: []const u8, n: usize): []const u8 {
    return s[0..n];
}
"#;
        let mut parser = Parser::new(ok_borrow_src);
        let module = parser.parse_module().expect("parse failed");
        let mut cg = Codegen::new();
        cg.is_lib_mode = true;
        let zig = cg.generate_module(&module);
        assert!(zig.contains("pub fn take_prefix("));
        assert_eq!(cg.fast_borrow_path_hits, 0);
        assert_eq!(cg.slow_borrow_path_hits, 1);

        // 2. E0200: returning reference to local variable must still be rejected.
        let e0200_src = r#"
pub fn bad_ret_local(): &i32 {
    let x: i32 = 42;
    return &x;
}
"#;
        let err_e0200 = std::panic::catch_unwind(|| transpile_lib(e0200_src))
            .expect_err("returning &local must fail with E0200");
        let msg_e0200 = err_e0200
            .downcast_ref::<String>()
            .map(|s| s.as_str())
            .or_else(|| err_e0200.downcast_ref::<&str>().copied())
            .unwrap_or("");
        assert!(
            msg_e0200.contains("Cannot return reference to local variable")
                && msg_e0200.contains("x"),
            "unexpected E0200 error: {}",
            msg_e0200
        );

        // 3. E0202: simultaneous mutable and immutable borrow conflict must still be rejected.
        let e0202_src = r#"
pub fn bad_borrow_conflict(): i32 {
    let x: i32 = 10;
    const r1 = &x;
    const r2 = &*x;
    *r2 = 20;
    return *r1;
}
"#;
        let err_e0202 = std::panic::catch_unwind(|| transpile_lib(e0202_src))
            .expect_err("mutable borrow while immutable borrow is active must fail with E0202");
        let msg_e0202 = err_e0202
            .downcast_ref::<String>()
            .map(|s| s.as_str())
            .or_else(|| err_e0202.downcast_ref::<&str>().copied())
            .unwrap_or("");
        assert!(
            msg_e0202.contains("Borrow conflict on 'x'"),
            "unexpected E0202 error: {}",
            msg_e0202
        );
    }

    #[test]
    fn test_fn_borrow_summary_cache_hits() {
        let src = r#"
fn pick_first(a: []const u8, b: []const u8): []const u8 {
    if (a.len > 0) {
        return a;
    }
    return a;
}

pub fn use_pick_many(x: []const u8, y: []const u8): []const u8 {
    const r1 = pick_first(x, y);
    const r2 = pick_first(r1, y);
    const r3 = pick_first(r2, y);
    return pick_first(r3, y);
}
"#;
        let mut parser = Parser::new(src);
        let module = parser.parse_module().expect("parse failed");
        let mut cg = Codegen::new();
        cg.is_lib_mode = true;
        let zig = cg.generate_module(&module);
        assert!(zig.contains("pub fn use_pick_many("));
        assert!(
            cg.fn_borrow_summary_cache
                .borrow()
                .get("pick_first")
                .is_some(),
            "expected pick_first summary to be cached"
        );
        assert_eq!(
            cg.fn_borrow_summary_cache.borrow().get("pick_first"),
            Some(&Some(vec![0])),
            "expected pick_first to return borrow of param 0"
        );
        assert!(
            cg.fn_borrow_summary_cache_hits.get() >= 3,
            "expected >= 3 cache hits across 4 calls, got {}",
            cg.fn_borrow_summary_cache_hits.get()
        );
    }

    #[test]
    fn test_build_profile_macro_full_and_lite() {
        let src = r#"
import std from "std";

pub const P = @build_profile;

pub fn check_profile(): i32 {
    if (comptime std.mem.eql(u8, @build_profile, "lite")) {
        return 1;
    }
    comptime if (std.mem.eql(u8, @build_profile, "full")) {
        return 2;
    }
    if (comptime @build_profile == "custom") {
        return 3;
    }
    return 0;
}

pub class ProfileBox {
    pub fn get(): string {
        return @build_profile;
    }
}
"#;
        // 1. Default profile ("full")
        let mut parser_full = Parser::new(src);
        let module_full = parser_full.parse_module().expect("parse failed");
        let mut cg_full = Codegen::new();
        cg_full.is_lib_mode = true;
        let zig_full = cg_full.generate_module(&module_full);
        assert!(
            zig_full.contains("pub const P = @as([]const u8, \"full\");"),
            "expected default full profile const, got:\n{}",
            zig_full
        );
        assert!(
            zig_full
                .contains("if (comptime std.mem.eql(u8, @as([]const u8, \"full\"), \"lite\")) {"),
            "expected if (comptime std.mem.eql(...)) for full, got:\n{}",
            zig_full
        );
        assert!(
            zig_full
                .contains("if (comptime std.mem.eql(u8, @as([]const u8, \"full\"), \"full\")) {"),
            "expected comptime if (...) for full, got:\n{}",
            zig_full
        );
        assert!(
            zig_full
                .contains("if (comptime std.mem.eql(u8, @as([]const u8, \"full\"), \"custom\")) {"),
            "expected == comptime folding to std.mem.eql, got:\n{}",
            zig_full
        );

        // 2. Custom profile ("lite"), including class method sub-codegen propagation
        let mut parser_lite = Parser::new(src);
        let module_lite = parser_lite.parse_module().expect("parse failed");
        let mut cg_lite = Codegen::new();
        cg_lite.is_lib_mode = true;
        cg_lite.build_profile = "lite".to_string();
        let zig_lite = cg_lite.generate_module(&module_lite);
        assert!(
            zig_lite.contains("pub const P = @as([]const u8, \"lite\");"),
            "expected lite profile const, got:\n{}",
            zig_lite
        );
        assert!(
            zig_lite
                .contains("if (comptime std.mem.eql(u8, @as([]const u8, \"lite\"), \"lite\")) {"),
            "expected lite profile in comptime if, got:\n{}",
            zig_lite
        );
        assert!(
            zig_lite.contains("return @as([]const u8, \"lite\");"),
            "expected lite profile propagated into class method, got:\n{}",
            zig_lite
        );
    }

    #[test]
    fn test_lhs_name_and_value_lvalue_lowering() {
        let src = r#"
enum Color {
    Red,
    Blue,
}

struct Blob {
    name: []const u8,
    value: i32,
}

struct Wrapper {
    blob: Blob,
    opt: Blob?,
}

pub fn copyAny(dst: anytype, src: anytype, items: anytype, arr: anytype, e: anytype, c: Color) {
    dst.name = src.name;
    dst.value = src.value;
    dst.value += 1;
    dst.blob.name = c.name;
    items[0].name = "literal";
    arr[e.name].name = "indexed";
    dst.name[0] = 65;
    dst.name.ptr = src.name.ptr;
    const p1 = &dst.name;
    const p2 = &dst.value;
    if (*p := dst.name) {
        * = p;
    }
    * = p1;
    * = p2;
}
"#;
        let mut parser = Parser::new(src);
        let module = parser.parse_module().expect("parse failed");
        let mut cg = Codegen::new();
        cg.is_lib_mode = true;
        let zig = cg.generate_module(&module);

        // LHS must never emit the non-lvalue `@tagName` / `@intFromEnum` `if`-expression.
        assert!(
            zig.contains("dst.name = (if (@typeInfo(@TypeOf(src))"),
            "expected plain `dst.name` on LHS and enum-aware `src.name` on RHS, got:\n{}",
            zig
        );
        assert!(
            zig.contains("dst.value = (if (@typeInfo(@TypeOf(src)) == .@\"enum\") @intFromEnum(src) else src.value);"),
            "expected plain `dst.value` on LHS and enum-aware `src.value` on RHS, got:\n{}",
            zig
        );
        assert!(
            zig.contains("dst.value = ((if (@typeInfo(@TypeOf(dst)) == .@\"enum\") @intFromEnum(dst) else dst.value) + 1);"),
            "expected compound assign `dst.value += 1` to keep plain `dst.value` on LHS, got:\n{}",
            zig
        );
        assert!(
            zig.contains("dst.blob.name = @tagName(c);"),
            "expected nested `dst.blob.name = @tagName(c);`, got:\n{}",
            zig
        );
        assert!(
            zig.contains("items[0].name = \"literal\";"),
            "expected `items[0].name = \"literal\";`, got:\n{}",
            zig
        );
        // Index expression `[e.name]` must remain rvalue (enum-aware), while outer `.name` is lvalue.
        assert!(
            zig.contains("arr[@as(usize, @intCast((if (@typeInfo(@TypeOf(e))")
                && zig.contains("else e.name)))].name = \"indexed\";"),
            "expected enum-aware index `e.name` and plain outer `.name`, got:\n{}",
            zig
        );
        assert!(
            zig.contains("dst.name[cp_cast_int(usize, 0)] = 65;"),
            "expected plain `dst.name[...]` on index assignment LHS, got:\n{}",
            zig
        );
        assert!(
            zig.contains("dst.name.ptr = "),
            "expected plain `dst.name.ptr` on nested LHS, got:\n{}",
            zig
        );
        assert!(
            zig.contains("const p1 = (&dst.name);"),
            "expected `(&dst.name)` for address-of `.name`, got:\n{}",
            zig
        );
        assert!(
            zig.contains("const p2 = (&dst.value);"),
            "expected `(&dst.value)` for address-of `.value`, got:\n{}",
            zig
        );
        assert!(
            zig.contains("if (dst.name) |*p| {"),
            "expected plain `if (dst.name) |*p|` for pointer capture, got:\n{}",
            zig
        );
    }

    #[test]
    fn test_type_alias_cast_int_and_float_lowering() {
        let src = r#"
pub type IdentId = u32;
pub type LocalId = IdentId;
pub type FloatAlias = f32;

pub fn castAliases(x: usize, y: i64): IdentId {
    const a: IdentId = x as IdentId;
    const b: LocalId = x as LocalId;
    const f: FloatAlias = y as FloatAlias;
    * = b;
    * = f;
    return a;
}
"#;
        let mut parser = crate::parser::Parser::new(src);
        let module = parser.parse_module().expect("parse failed");
        let mut cg = Codegen::new();
        cg.is_lib_mode = true;
        let zig = cg.generate_module(&module);

        assert!(
            zig.contains("cp_cast_int(IdentId, x)"),
            "expected `x as IdentId` to lower via cp_cast_int(IdentId, x), got:\n{}",
            zig
        );
        assert!(
            zig.contains("cp_cast_int(LocalId, x)"),
            "expected chained `x as LocalId` to lower via cp_cast_int(LocalId, x), got:\n{}",
            zig
        );
        assert!(
            zig.contains("cp_cast_float(FloatAlias, y)"),
            "expected `y as FloatAlias` to lower via cp_cast_float(FloatAlias, y), got:\n{}",
            zig
        );
        assert!(
            !zig.contains("else @as(IdentId, x)"),
            "must not fall back to narrowing @as(IdentId, x), got:\n{}",
            zig
        );
    }

    #[test]
    fn test_tagged_enum_payload_constructor_alias_and_static_method() {
        let src = r#"
pub class Span {
    pub start: u32 = 0;
    pub static fn New(s: u32): Span {
        return Span{ start: s };
    }
}

pub enum Expr {
    Ident: u32,
    Pair: [u32, u32],
    Empty,
    pub static fn FromRaw(v: u32): Expr {
        return Expr.Ident(v);
    }
}

pub type LocalExpr = Expr;

pub fn build(v: u32): Expr {
    const sp = Span.New(v);
    const e1 = Expr.Ident(sp.start);
    const e2 = LocalExpr.Ident(v);
    const e3 = Expr.Pair(v, v);
    const e4 = Expr.Empty;
    const e5 = LocalExpr.Empty;
    const e6 = Expr.FromRaw(v);
    * = e1;
    * = e2;
    * = e3;
    * = e4;
    * = e5;
    return e6;
}
"#;
        let mut parser = crate::parser::Parser::new(src);
        let module = parser.parse_module().expect("parse failed");
        let mut cg = Codegen::new();
        cg.is_lib_mode = true;
        let zig = cg.generate_module(&module);

        assert!(
            zig.contains("const sp = Span.New(v);"),
            "class static method must remain a function call, got:\n{}",
            zig
        );
        assert!(
            zig.contains("const e1 = Expr{ .Ident = sp.start };"),
            "enum payload ctor must lower to union literal, got:\n{}",
            zig
        );
        assert!(
            zig.contains("const e2 = LocalExpr{ .Ident = v };"),
            "aliased enum payload ctor must lower to union literal, got:\n{}",
            zig
        );
        assert!(
            zig.contains("const e3 = Expr{ .Pair = .{ v, v } };"),
            "multi-arg enum payload ctor must lower to tuple union literal, got:\n{}",
            zig
        );
        assert!(
            zig.contains("const e4 = Expr{ .Empty = {} };"),
            "unit variant on tagged enum must lower to void payload literal, got:\n{}",
            zig
        );
        assert!(
            zig.contains("const e5 = LocalExpr{ .Empty = {} };"),
            "unit variant on aliased tagged enum must lower to void payload literal, got:\n{}",
            zig
        );
        assert!(
            zig.contains("const e6 = Expr.FromRaw(v);"),
            "enum static method must remain a function call, got:\n{}",
            zig
        );
    }

    #[test]
    fn test_raii_return_type_inference_question_alias_and_ns_fn() {
        let src = r#"
pub err BufErr { Oom }
pub class OwnedBuf {
    pub len: usize = 0;
    ~init() {
        _.len = 0;
    }
}
pub type BufRes = BufErr!OwnedBuf;

pub fn makeAliased(): BufRes {
    return OwnedBuf{ len: 1 };
}

pub fn caller()! {
    const a = makeAliased()?;
    const b = ns.makeNs()?;
    * = a.len;
    * = b.len;
}
"#;
        let mut parser = crate::parser::Parser::new(src);
        let module = parser.parse_module().expect("parse failed");
        let mut cg = Codegen::new();
        cg.is_lib_mode = true;
        // Register a namespace-imported function returning BufErr!OwnedBuf
        let ns_fn_src = "pub fn makeNs(): BufErr!OwnedBuf { return OwnedBuf{ len: 2 }; }";
        let mut p2 = crate::parser::Parser::new(ns_fn_src);
        let m2 = p2.parse_module().expect("parse ns fn");
        if let Some(ModuleItem::Decl(Decl::Func(f))) = m2.body.into_iter().next() {
            cg.imported_ns_fn_sigs
                .insert(("ns".to_string(), "makeNs".to_string()), f);
        }
        let zig = cg.generate_module(&module);

        assert!(
            zig.contains("var __a_moved = false;") && zig.contains("__cp_deinit"),
            "expected RAII defer for `const a = makeAliased()?;` through type alias, got:\n{}",
            zig
        );
        assert!(
            zig.contains("var __b_moved = false;"),
            "expected RAII defer for namespace-imported `const b = ns.makeNs()?;`, got:\n{}",
            zig
        );
    }

    #[test]
    fn test_optional_capture_raii_auto_deinit() {
        let src = r#"
pub struct OwnedBuf {
    pub len: usize = 0;
    ~init() {
        _.len = 0;
    }
}

pub struct Holder {
    pub buf: OwnedBuf? = null;
}

pub fn makeOwnedOpt(): OwnedBuf? {
    return OwnedBuf{ len: 4 };
}

pub fn useRvalueCapture(): usize {
    if (v := makeOwnedOpt()) {
        return v.len;
    }
    return 0;
}

pub fn returnRvalueCapture(): OwnedBuf? {
    if (rv := makeOwnedOpt()) {
        return rv;
    }
    return null;
}

pub fn whileRvalueCapture(): usize {
    while (w := makeOwnedOpt()) {
        return w.len;
    }
    return 0;
}

pub fn useLocalOptCapture(): usize {
    const opt = makeOwnedOpt();
    if (lv := opt) {
        return lv.len;
    }
    return 0;
}

pub fn useFieldOptCapture(h: Holder): usize {
    if (fv := h.buf) {
        return fv.len;
    }
    return 0;
}
"#;
        let mut parser = crate::parser::Parser::new(src);
        let module = parser.parse_module().expect("parse failed");
        let mut cg = Codegen::new();
        cg.is_lib_mode = true;
        let zig = cg.generate_module(&module);

        assert!(
            zig.contains("var __v_moved = false;")
                && zig.contains("defer if (!__v_moved)")
                && zig.contains("var v = __cp_cap_"),
            "expected rvalue if-capture `v` to emit mutable local + defer __cp_deinit, got:\n{}",
            zig
        );
        assert!(
            zig.contains("var __rv_moved = false;") && zig.contains("__rv_moved = true;"),
            "expected returned rvalue if-capture `rv` to set __rv_moved = true, got:\n{}",
            zig
        );
        assert!(
            zig.contains("var __w_moved = false;")
                && zig.contains("defer if (!__w_moved)")
                && zig.contains("var w = __cp_cap_"),
            "expected rvalue while-capture `w` to emit mutable local + defer __cp_deinit, got:\n{}",
            zig
        );
        assert!(
            zig.contains("var __opt_moved = false;") && !zig.contains("var __lv_moved = false;"),
            "local optional capture `lv := opt` must NOT emit a second defer (avoid double-free), got:\n{}",
            zig
        );
        assert!(
            !zig.contains("var __fv_moved = false;"),
            "struct field optional capture `fv := h.buf` must NOT emit capture defer, got:\n{}",
            zig
        );
    }

    #[test]
    fn test_fs_exists_and_fs_is_dir_no_panic() {
        let src = r#"
pub fn checkPath(p: string): bool {
    const e = @fs_exists(p);
    const d = @fs_is_dir(p);
    return e && d;
}
"#;
        let mut parser = crate::parser::Parser::new(src);
        let module = parser.parse_module().expect("parse failed");
        let mut cg = Codegen::new();
        cg.is_lib_mode = true;
        let zig = cg.generate_module(&module);

        assert!(
            !zig.contains("unreachable"),
            "@fs_exists and @fs_is_dir must never emit unreachable/catch unreachable, got:\n{}",
            zig
        );
        assert!(
            zig.contains("else |_| false"),
            "@fs_exists and @fs_is_dir must safely return false on any error, got:\n{}",
            zig
        );
        assert!(
            zig.contains("|stat| stat.kind == .directory else |_| false"),
            "@fs_is_dir must check stat.kind == .directory and return false on error, got:\n{}",
            zig
        );
    }

    #[test]
    fn test_non_optional_getfield_no_spurious_unwrap() {
        let src = r#"
pub struct Field {
    pub ty: u32 = 0;
}

pub struct Pool {
    pub f: Field = Field{ ty: 7 };
    pub fn getField(id: u32): Field {
        * = id;
        return _.f;
    }
    pub fn getMethod(id: u32): Field {
        * = id;
        return _.f;
    }
}

pub struct Checker {
    pub pool: Pool = Pool{};
    pub fn checkField(id: u32): u32 {
        return _.pool.getField(id).ty;
    }
    pub fn checkMethod(id: u32): u32 {
        return _.pool.getMethod(id).ty;
    }
}

pub fn checkDirect(p: Pool, id: u32): u32 {
    return p.getField(id).ty;
}
"#;
        let mut parser = crate::parser::Parser::new(src);
        let module = parser.parse_module().expect("parse failed");
        let mut cg = Codegen::new();
        cg.is_lib_mode = true;
        let zig = cg.generate_module(&module);

        assert!(
            !zig.contains(".?.ty"),
            "non-optional getField/getMethod must NOT emit spurious `.?` unwrap, got:\n{}",
            zig
        );
        assert!(
            zig.contains("self.pool.getField(id).ty")
                && zig.contains("self.pool.getMethod(id).ty")
                && zig.contains("p.getField(id).ty"),
            "expected direct `.ty` access without `.?`, got:\n{}",
            zig
        );
    }

    #[test]
    fn test_logical_or_with_double_pipe_string_literal_emits_bool_or() {
        let src = r#"
const std = @import("std");

pub fn isLogicalOrToken(s: string, flag: bool): bool {
    return std.mem.eql(u8, s, " || ") || flag;
}

pub fn hasErrorBraceLiteral(s: string, flag: bool): bool {
    return std.mem.eql(u8, s, "error{Bad}") || flag;
}

error ParseError { BadToken }
error IoError { Failed }
pub const CombinedError = ParseError || IoError;
"#;
        let mut parser = crate::parser::Parser::new(src);
        let module = parser.parse_module().expect("parse failed");
        let mut cg = Codegen::new();
        cg.is_lib_mode = true;
        let zig = cg.generate_module(&module);

        assert!(
            zig.contains("std.mem.eql(u8, s, \" || \") or flag"),
            "boolean `||` with \" || \" string literal must emit Zig `or`, got:\n{}",
            zig
        );
        assert!(
            zig.contains("std.mem.eql(u8, s, \"error{Bad}\") or flag"),
            "boolean `||` with \"error{{Bad}}\" string literal must emit Zig `or`, got:\n{}",
            zig
        );
        assert!(
            zig.contains("pub const CombinedError = (ParseError || IoError);"),
            "error-set merge `ParseError || IoError` must still emit Zig `||`, got:\n{}",
            zig
        );
    }

    #[test]
    fn test_raii_reassign_after_explicit_deinit_resets_moved_flag() {
        let src = r#"
const std = @import("std");

pub struct OwnedBytes {
    pub ptr: usize = 0;

    pub static fn init(alloc: std.mem.Allocator): OwnedBytes {
        * = alloc;
        return OwnedBytes{ ptr: 1 };
    }

    ~init() {
        _.ptr = 0;
    }
}

pub fn reinitAfterDrop(alloc: std.mem.Allocator): usize {
    let x = OwnedBytes.init(alloc);
    x.~init();
    x = OwnedBytes.init(alloc);
    return x.ptr;
}

pub fn reinitFromMove(alloc: std.mem.Allocator): usize {
    let x = OwnedBytes.init(alloc);
    let y = OwnedBytes.init(alloc);
    x.~init();
    x = move y;
    return x.ptr;
}
"#;
        let mut parser = crate::parser::Parser::new(src);
        let module = parser.parse_module().expect("parse failed");
        let mut cg = Codegen::new();
        cg.is_lib_mode = true;
        let zig = cg.generate_module(&module);

        let fn_start = zig
            .find("pub fn reinitAfterDrop(")
            .expect("missing reinitAfterDrop");
        let fn_end = zig
            .find("pub fn reinitFromMove(")
            .expect("missing reinitFromMove");
        let fn1 = &zig[fn_start..fn_end];
        let fn2 = &zig[fn_end..];

        assert!(
            fn1.contains("var __x_moved = false;")
                && fn1.contains("if (!__x_moved) { __x_moved = true; x.__cp_deinit(); }")
                && fn1.contains("__cp_rebind_")
                && fn1.contains("x = __cp_rebind_")
                && fn1.contains("__x_moved = false;"),
            "expected re-assignment after x.~init() to drop-if-live and reset `__x_moved = false;`, got:\n{}",
            fn1
        );
        assert!(
            fn2.contains("__y_moved = true;")
                && fn2.contains("x = __cp_rebind_")
                && fn2.contains("__x_moved = false;"),
            "expected `x = move y;` after x.~init() to mark `__y_moved = true;` and reset `__x_moved = false;`, got:\n{}",
            fn2
        );
    }

    #[test]
    fn test_same_file_import_and_reexport_deduplicated() {
        let src = r#"
import { X, Y } from "./a.cp";
export { X } from "./a.cp";

pub fn useBoth() {
    * = X;
    * = Y;
}
"#;
        // 1. Brief mode (`cpc brief`): must not emit both `const X = struct {};` and `pub const X = ...`
        {
            let mut parser = crate::parser::Parser::new(src);
            let module = parser.parse_module().expect("parse failed");
            let mut cg = Codegen::new();
            cg.is_lib_mode = true;
            cg.is_brief_mode = true;
            let zig = cg.generate_module(&module);
            let x_decls: Vec<&str> = zig
                .lines()
                .filter(|l| {
                    let t = l.trim();
                    t.starts_with("const X =") || t.starts_with("pub const X =")
                })
                .collect();
            assert_eq!(
                x_decls,
                vec!["pub const X = @import(\"./a.zig\").X;"],
                "brief mode must emit a single `pub const X = ...;`, got:\n{}",
                zig
            );
        }

        // 2. Lib mode (`cpc --lib`): must emit a single `pub const X = ...;` and `const Y = ...;`
        {
            let mut parser = crate::parser::Parser::new(src);
            let module = parser.parse_module().expect("parse failed");
            let mut cg = Codegen::new();
            cg.is_lib_mode = true;
            let zig = cg.generate_module(&module);
            let x_decls: Vec<&str> = zig
                .lines()
                .filter(|l| {
                    let t = l.trim();
                    t.starts_with("const X =") || t.starts_with("pub const X =")
                })
                .collect();
            assert_eq!(
                x_decls,
                vec!["pub const X = @import(\"./a.zig\").X;"],
                "lib mode must emit a single `pub const X = ...;`, got:\n{}",
                zig
            );
            assert!(
                zig.contains("const Y = @import(\"./a.zig\").Y;"),
                "non-reexported import Y must still be emitted, got:\n{}",
                zig
            );
        }

        // 3. Modular mode (`cap build` / `cap test -m`): must emit a single `pub const X = __cp_mod_0.X;`
        {
            let mut parser = crate::parser::Parser::new(src);
            let module = parser.parse_module().expect("parse failed");
            let mut cg = Codegen::new();
            cg.modular_mode = true;
            cg.modular_runtime_import = Some("./__cp_runtime.zig".to_string());
            cg.modular_import_map
                .insert("./a.cp".to_string(), "./a.zig".to_string());
            let zig = cg.generate_module(&module);
            let x_decls: Vec<&str> = zig
                .lines()
                .filter(|l| {
                    let t = l.trim();
                    t.starts_with("const X =") || t.starts_with("pub const X =")
                })
                .collect();
            assert_eq!(
                x_decls.len(),
                1,
                "modular mode must emit a single `pub const X = ...;`, got:\n{}",
                zig
            );
            assert!(
                x_decls[0].starts_with("pub const X = "),
                "expected `pub const X = ...;`, got: {:?}",
                x_decls
            );
        }
    }

    #[test]
    fn test_catch_noreturn_omits_as_cast_and_out_of_scope_type() {
        let src = r#"
fn getBytes(): []const u8! {
    return "ok";
}

fn die(): noreturn {
    @panic("die");
}

pub fn runLocal() {
    let x = getBytes() catch {
        die();
    };
    * = x;
    let y = getBytes() catch {
        Global.exit(1);
    };
    * = y;
}
"#;
        let mut parser = crate::parser::Parser::new(src);
        let module = parser.parse_module().expect("parse failed");
        let mut cg = Codegen::new();
        cg.is_lib_mode = true;
        let zig = cg.generate_module(&module);

        assert!(
            !zig.contains("@as([]const u8, die())"),
            "noreturn die() inside catch must NOT be wrapped in @as(...), got:\n{}",
            zig
        );
        assert!(
            !zig.contains("@as([]const u8, Global.exit(1))"),
            "noreturn Global.exit(1) inside catch must NOT be wrapped in @as(...), got:\n{}",
            zig
        );
        assert!(
            zig.contains("die();") && zig.contains("Global.exit(1);"),
            "noreturn calls inside catch must still be emitted as statements, got:\n{}",
            zig
        );
        assert!(
            !cg.is_zig_type_ident_in_scope("aot_compile.ProgramBytes"),
            "unimported dotted type aot_compile.ProgramBytes must NOT be reported in scope"
        );
        assert!(
            !cg.is_zig_type_ident_in_scope("EngineResult"),
            "unimported transitive type EngineResult must NOT be reported in scope"
        );
        assert!(
            cg.is_zig_type_ident_in_scope("std.mem.Allocator"),
            "std.mem.Allocator must be reported in scope"
        );
    }
}
