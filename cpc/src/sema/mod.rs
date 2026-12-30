mod coerce;
mod decl;
mod macros;
mod safety;
mod stmt_expr;
mod type_infer;

use crate::ast::*;
use crate::diagnostic::{find_closest_match, Diagnostic, STANDARD_BUILTIN_IMPORTS};
use crate::Span;
use std::collections::HashMap;
use thiserror::Error;

#[derive(Error, Debug, Clone)]
pub enum SemaError {
    #[error("Diagnostic: {0:?}")]
    Diagnostic(Diagnostic),
    #[error("Undefined symbol: {0} at {1:?}")]
    UndefinedSymbol(String, Span),
    #[error("Type mismatch: expected {0:?}, found {1:?} at {2:?}")]
    TypeMismatch(Type, Type, Span),
    #[error("Not a function at {0:?}")]
    NotAFunction(Span),
    #[error("Const assignment to {0} at {1:?}")]
    ConstAssignment(String, Span),
    #[error("Invalid await at {0:?}")]
    InvalidAwait(Span),
    #[error("Await can only be used in async functions at {0:?}")]
    AwaitOutsideAsync(Span),
    #[error("Use of moved value '{0}' at {1:?}")]
    UseOfMovedValue(String, Span),
    #[error("Cannot mutate a read-only borrow '{0}' at {1:?}")]
    CannotMutateReadOnlyBorrow(String, Span),
    #[error("Cannot reassign to read-only parameter '{0}' at {1:?}")]
    ParameterReassignment(String, Span),
    #[error("Reserved identifier '{0}' at {1:?}")]
    ReservedIdentifier(String, Span, bool),
    #[error("Cannot borrow '{0}' as mutable because it is also borrowed as immutable in the current scope at {1:?}")]
    MutableBorrowConflict(String, Span),
    #[error("Cannot return pointer/reference to value receiver '_' at {0:?}")]
    DanglingValueReceiverReturn(Span),
    #[error("Value-position 'if' expression is missing an 'else' branch at {0:?}")]
    MissingElseInValueIf(Span),
    #[error(
        "Half-open character range '{0}'..'{1}' in switch excludes upper bound '{1}' at {2:?}"
    )]
    HalfOpenCharSwitchRange(char, char, Span),
    #[error(
        "Compile Error: Meta '@{0}' can only be applied to {1}, but was applied to {2} at {3:?}"
    )]
    MetaInvalidTarget(String, String, String, Span),
    #[error("Compile Error: Meta '@{0}' is marked with '@once' and cannot be applied multiple times at {1:?}")]
    MetaDuplicateOnce(String, Span),
    #[error("Compile Error: Argument to meta '@{0}' must be a compile-time constant at {1:?}")]
    MetaArgNotConstant(String, Span),
    #[error("Compile Error: Type '{0}' cannot be reflected at runtime. Add '@reflect' to the class definition to enable runtime reflection at {1:?}")]
    ReflectNotEnabled(String, Span),
    #[error("Compile Error: Decorator '@{0}' can only be applied to {1}, but was applied to {2} at {3:?}")]
    DecInvalidTarget(String, String, String, Span),
    #[error(
        "Compile Error: Macro cycle detected: '@{0}' recursively invoked on class '{1}' at {2:?}"
    )]
    MacroCycleDetected(String, String, Span),
    #[error("Compile Error: Macro recursion limit (128) exceeded in '@{0}' at {1:?}")]
    MacroRecursionLimitExceeded(String, Span),
    #[error(
        "Compile Error: Macro '@{0}' can only be applied to {1}, but was applied to {2} at {3:?}"
    )]
    MacroInvalidTarget(String, String, String, Span),
    #[error("Compile Error: Type-directed macro '{0}' cannot create new top-level types (classes or structs) at {1:?}")]
    MacroProhibitedTypeCreation(String, Span),
    #[error("Compile Error: Macro hygiene violation: generated code from '@{0}' cannot carry macro annotations at {1:?}")]
    MacroHygieneViolation(String, Span),
    #[error("Compile Error: Pipeline placeholder '.' can only be used on the right-hand side of a pipeline ('|>') operator at {0:?}")]
    PipePlaceholderOutsidePipeline(Span),
    #[error(
        "Compile Error: Cannot mutate '{0}' while it is borrowed in 'for ... of' loop at {1:?}"
    )]
    MutateWhileBorrowedInFor(String, Span),
    #[error("Compile Error: {0} at {1:?}")]
    UnsafeRequired(String, Span),
    #[error("Compile Error: {0} at {1:?}")]
    InvalidCast(String, Span),
    #[error("Compile Error: Cannot redeclare block-scoped variable '{0}' at {1:?}")]
    DuplicateVarDecl(String, Span),
    #[error(
        "Compile Error: Destructuring pattern cannot contain multiple '...' rest elements at {0:?}"
    )]
    MultipleRestInPattern(Span),
    #[error("Compile Error: {0} at {1:?}")]
    PrivateAccess(String, Span),
    #[error("Compile Error: Cannot instantiate static class or struct '{0}' at {1:?}")]
    CannotInstantiateStatic(String, Span),
    #[error("Compile Error: {0} at {1:?}")]
    InvalidPointerArithmetic(String, Span),
    #[error(
        "Compile Error: Index {index} is out of bounds for buffer of length {len} at {span:?}"
    )]
    CompileTimeIndexOutOfBounds { index: i64, len: usize, span: Span },
    #[error("Compile Error: Negative index {index} at {span:?}")]
    NegativeIndex { index: i64, span: Span },
    #[error(
        "Compile Error: Cannot call instance method '{type_name}.{method_name}' on type without a receiver at {span:?}"
    )]
    InstanceMethodCalledOnType {
        type_name: String,
        method_name: String,
        uses_instance_state: bool,
        span: Span,
    },
    #[error("Compile Error: Mutation via unbounded raw pointer or cstr '{0}' requires 'unsafe' block at {1:?}")]
    UnboundedRawPointerMutation(String, Span),
    #[error(
        "Compile Error: Type '{type_name}' does not satisfy trait bound '{trait_name}' at {span:?}"
    )]
    TraitBoundNotSatisfied {
        type_name: String,
        trait_name: String,
        missing_method: Option<String>,
        span: Span,
    },
    #[error(
        "Compile Error: Class '{class_name}' does not satisfy trait '{trait_name}' at {span:?}"
    )]
    TraitMissingMethod {
        class_name: String,
        trait_name: String,
        missing_method: String,
        span: Span,
    },
    #[error(
        "Compile Error: borrowed reference cannot cross async/coroutine boundary without 'move' or 'own' at {span:?}"
    )]
    AsyncIsolationViolation { name: String, span: Span },
    #[error(
        "Compile Error: cannot discard RAII value of type '{type_name}' ({dtor_kind}) via '* =' at {span:?}"
    )]
    DiscardedRaiiValue {
        type_name: String,
        dtor_kind: String,
        span: Span,
    },
    #[error(
        "Compile Error: manual heap allocation/free ('{receiver}.{method}()') is forbidden in safe CP at {span:?}"
    )]
    ManualHeapAllocation {
        receiver: String,
        method: String,
        span: Span,
    },
    #[error(
        "Compile Error: unmanaged Zig container '{container}' is forbidden in safe CP at {span:?}"
    )]
    UnmanagedZigContainer { container: String, span: Span },
}

impl SemaError {
    pub fn to_diagnostic(&self, known_symbols: &[String]) -> Diagnostic {
        match self {
            SemaError::Diagnostic(d) => d.clone(),
            SemaError::TraitBoundNotSatisfied {
                type_name,
                trait_name,
                missing_method,
                span,
            } => {
                let (cause, help, suggestion) = if let Some(method) = missing_method {
                    (
                        format!(
                            "type '{}' is missing required method '{}' from trait '{}'.",
                            type_name, method, trait_name
                        ),
                        format!(
                            "trait '{}' requires method '{}'. Ensure '{}' implements it.",
                            trait_name, method, type_name
                        ),
                        format!(
                            "implement method '{}' on '{}':\n  fn {}(...): void {{ ... }}",
                            method, type_name, method
                        ),
                    )
                } else {
                    (
                        format!(
                            "type '{}' does not satisfy trait bound '{}'.",
                            type_name, trait_name
                        ),
                        format!(
                            "generic parameter requires a type satisfying trait '{}'.",
                            trait_name
                        ),
                        format!(
                            "pass an argument whose type satisfies trait '{}'.",
                            trait_name
                        ),
                    )
                };
                Diagnostic::new(
                    "E0301",
                    format!(
                        "type '{}' does not satisfy trait bound '{}'",
                        type_name, trait_name
                    ),
                )
                .with_span(*span)
                .with_cause(cause)
                .with_help(help)
                .with_suggestion(suggestion)
            }
            SemaError::TraitMissingMethod {
                class_name,
                trait_name,
                missing_method,
                span,
            } => Diagnostic::new(
                "E0301",
                format!("class '{}' does not satisfy trait '{}'", class_name, trait_name),
            )
            .with_span(*span)
            .with_cause(format!(
                "class '{}' declares 'implements {}' but is missing required method '{}'.",
                class_name, trait_name, missing_method
            ))
            .with_help(format!(
                "all methods declared in trait '{}' without default implementations must be implemented.",
                trait_name
            ))
            .with_suggestion(format!(
                "implement method '{}' in class '{}':\n  fn {}(...) {{ ... }}",
                missing_method, class_name, missing_method
            )),
            SemaError::CannotMutateReadOnlyBorrow(name, span) => {
                let code = if name == "_" || name == "this" || name == "self" {
                    "E0130"
                } else {
                    "E0201"
                };
                Diagnostic::new(
                    code,
                    if code == "E0130" {
                        "cannot perform mutable operation in a read-only method".to_string()
                    } else {
                        format!("cannot mutate read-only borrow '{}'", name)
                    },
                )
                .with_span(*span)
                .with_cause(if code == "E0130" {
                    "method receiver is read-only by default in CP.".to_string()
                } else {
                    format!(
                        "parameter '{}' is a read-only borrow (immutable by default in CP).",
                        name
                    )
                })
                .with_help(if code == "E0130" {
                    "methods that modify instance fields must declare a mutable receiver parameter '*_'."
                } else {
                    "in CP, function parameters are read-only by default. Use '*_' for mutable method receivers or 'v: *T' for mutable parameters."
                })
                .with_suggestion(if code == "E0130" {
                    "add '*_' as the first parameter of the method: fn method(*_) { ... }".to_string()
                } else {
                    format!(
                        "parameter '{}' is a read-only borrow. Add '*' to declare it as mutable: '{}: *<Type>'",
                        name, name
                    )
                })
            }
            SemaError::ParameterReassignment(name, span) => Diagnostic::new(
                "E0133",
                format!("cannot reassign to read-only parameter '{}'", name),
            )
            .with_span(*span)
            .with_cause(format!(
                "function parameter '{}' is a read-only borrow (immutable by default in CP).",
                name
            ))
            .with_help("in CP, function parameters are immutable by default.")
            .with_suggestion(format!(
                "- 需修改调用者数据，请将形参改为可变借用: '{}: *<Type>'\n- 函数内局部游标，请在首行显式声明: 'let {}_local = {};'",
                name, name, name
            )),
            SemaError::ReservedIdentifier(name, span, is_catch_err) => {
                if *is_catch_err {
                    Diagnostic::new(
                        "E0134",
                        format!("reserved identifier '{}' used as catch payload", name),
                    )
                    .with_span(*span)
                    .with_cause(format!("'{}' is a reserved identifier in CP/Zig.", name))
                    .with_help("error catch payload should use 'e' or a descriptive non-reserved identifier.")
                    .with_suggestion("replace 'err' with 'e'")
                } else {
                    Diagnostic::new(
                        "E0134",
                        format!("reserved keyword '{}' used as identifier", name),
                    )
                    .with_span(*span)
                    .with_cause(format!("'{}' is a reserved language keyword in CP/Zig.", name))
                    .with_help("escape the identifier with @\"...\" or rename it.")
                    .with_suggestion(format!("replace with @\"{}\"", name))
                }
            }

            SemaError::MutableBorrowConflict(name, span) => Diagnostic::new(
                "E0202",
                format!("cannot borrow '{}' as mutable because it is already borrowed as immutable", name),
            )
            .with_span(*span)
            .with_cause(format!(
                "variable '{}' is already borrowed as immutable in the current scope.",
                name
            ))
            .with_help("CP enforces aliasing XOR mutability at compile time (single writer OR multiple readers).")
            .with_suggestion(format!(
                "ensure immutable borrows of '{}' end before taking a mutable borrow, or clone the value.",
                name
            )),

            SemaError::DanglingValueReceiverReturn(span) => Diagnostic::new(
                "E0228",
                "cannot return pointer/reference to value receiver '_' (dangling stack pointer)",
            )
            .with_span(*span)
            .with_cause("methods omitting '*_' receive '_' by value (stack copy); taking '&_.field' returns a pointer to the temporary stack copy that becomes dangling on return.")
            .with_help("pass the receiver by pointer using '*_' so returned references point to the caller's instance.")
            .with_suggestion("add '*_' as the first method parameter (e.g. 'pub fn iterator(*_): Iter')"),

            SemaError::MissingElseInValueIf(span) => Diagnostic::new(
                "E0133",
                "value-position 'if' expression is missing an 'else' branch",
            )
            .with_span(*span)
            .with_cause("in CP/Zig, an 'if' used as a value (e.g. struct field initializer or assignment RHS) must have an explicit 'else' branch.")
            .with_help("add an 'else' branch (for void fields, use 'else @as(void, undefined)' or 'else {}').")
            .with_suggestion("append ' else @as(void, undefined)' to the 'if' expression"),

            SemaError::HalfOpenCharSwitchRange(lo, hi, span) => Diagnostic::new(
                "W0134",
                format!("half-open character range '{}'..'{}' in switch excludes '{}'", lo, hi, hi),
            )
            .with_span(*span)
            .with_cause(format!("'..' is half-open and does not include the upper bound character '{}'.", hi))
            .with_help("use inclusive range '..=' in switch/match arms for character ranges.")
            .with_suggestion(format!("replace '{}'..'{}' with '{}'..='{}'", lo, hi, lo, hi)),

            SemaError::UseOfMovedValue(name, span) => Diagnostic::new(
                "E0203",
                format!("use of moved value '{}'", name),
            )
            .with_span(*span)
            .with_cause(format!(
                "value of '{}' was moved and its ownership was transferred.",
                name
            ))
            .with_help("variables moved via 'move' or 'own' transfer ownership and cannot be accessed afterwards.")
            .with_suggestion(format!(
                "omit 'move'/'own' if you only need read-only access to '{}' (unqualified assignment/passing is already a read-only borrow), or use '*{}' for mutable borrow",
                name, name
            )),

            SemaError::ConstAssignment(name, span) => Diagnostic::new(
                "E0204",
                format!("cannot assign to const variable '{}'", name),
            )
            .with_span(*span)
            .with_cause(format!(
                "variable '{}' is declared with 'const' and cannot be reassigned.",
                name
            ))
            .with_help("variables declared with 'const' are immutable bindings.")
            .with_suggestion(format!(
                "change 'const {}' to 'let {}' to allow reassignment",
                name, name
            )),

            SemaError::AwaitOutsideAsync(span) => Diagnostic::new(
                "E0205",
                "'await' can only be used in async functions",
            )
            .with_span(*span)
            .with_cause("'await' pauses execution and requires state-machine CPS transformation.")
            .with_help("in CP, 'await' can only be used inside functions marked with 'async fn'.")
            .with_suggestion("declare the enclosing function as async: 'async fn ...'"),

            SemaError::UndefinedSymbol(sym, span) => {
                let mut diag = Diagnostic::new("E0206", format!("undefined symbol '{}'", sym))
                    .with_span(*span)
                    .with_cause(format!("identifier '{}' is not declared in current scope or imported modules.", sym));

                if let Some(&(_, mod_path)) = STANDARD_BUILTIN_IMPORTS.iter().find(|(name, _)| *name == sym.as_str()) {
                    diag.help = Some(format!("'{}' is a standard library symbol in '{}'.", sym, mod_path));
                    diag.suggestion = Some(format!("import {{ {} }} from \"{}\";", sym, mod_path));
                } else {
                    let cand_refs: Vec<&str> = known_symbols.iter().map(|s| s.as_str()).collect();
                    if let Some(closest) = find_closest_match(sym, &cand_refs, 3) {
                        diag.help = Some(format!("a symbol with a similar name '{}' exists in scope.", closest));
                        diag.suggestion = Some(format!("did you mean '{}'?", closest));
                    } else {
                        diag.help = Some("declare the identifier before use with 'let' / 'const' or import it from a module.".to_string());
                        diag.suggestion = Some(format!("let {} = ...;", sym));
                    }
                }
                diag
            }

            SemaError::TypeMismatch(expected, found, span) => {
                let mut diag = Diagnostic::new(
                    "E0207",
                    format!("type mismatch: expected '{:?}', found '{:?}'", expected, found),
                )
                .with_span(*span)
                .with_cause(format!(
                    "expression has type '{:?}', but the target requires '{:?}'.",
                    found, expected
                ));

                match (expected, found) {
                    (target, Type::Optional(inner)) if target == inner.as_ref() => {
                        diag.help = Some("the value is an Optional ('T?'). It may be null.".to_string());
                        diag.suggestion = Some("unwrap the optional using '?? <default_value>' or Walrus binding 'if (v := opt) { ... }'".to_string());
                    }
                    (Type::Object(_), Type::ErrorUnion(_)) => {
                        diag.help = Some("cannot destructure an Error Union directly; unwrap it first.".to_string());
                        diag.suggestion = Some("propagate the error using '?' (e.g. 'const { ... } = expr?;') or handle it using 'catch'".to_string());
                    }
                    (target, Type::ErrorUnion(inner)) if target == inner.as_ref() => {
                        diag.help = Some("the value is an Error Union ('T ! Error'). It may contain an error.".to_string());
                        diag.suggestion = Some("propagate the error using '?' (e.g. 'expr ?') or handle it using 'catch'".to_string());
                    }
                    (Type::USize, Type::I32) => {
                        diag.help = Some("CP requires explicit numeric conversions between signed and unsigned types.".to_string());
                        diag.suggestion = Some("convert explicitly using 'usize(val)'".to_string());
                    }
                    (target, Type::Optional(inner)) if matches!(inner.as_ref(), Type::Unknown | Type::Any) => {
                        diag.help = Some(format!("'null' cannot be assigned to non-optional type '{:?}'.", target));
                        diag.suggestion = Some(format!("change the type annotation to '{:?}?' to allow null", target));
                    }
                    _ => {
                        diag.help = Some("types must match exactly in CP's strong static type system.".to_string());
                        diag.suggestion = Some(format!("ensure the expression evaluates to '{:?}'", expected));
                    }
                }
                diag
            }

            SemaError::ReflectNotEnabled(type_name, span) => Diagnostic::new(
                "E0208",
                format!("type '{}' cannot be reflected at runtime", type_name),
            )
            .with_span(*span)
            .with_cause(format!("reflection metadata for '{}' was omitted during compilation.", type_name))
            .with_help("CP strips runtime metadata by default for zero memory overhead. Runtime reflection requires the '@reflect' attribute.")
            .with_suggestion(format!("add '@reflect' decorator before the definition: '@reflect class {} {{ ... }}'", type_name)),

            SemaError::UnsafeRequired(msg, span) => Diagnostic::new(
                "E0209",
                msg.clone(),
            )
            .with_span(*span)
            .with_cause("memory-unsafe operation (e.g. raw pointer dereference or C-FFI call) detected outside unsafe block.")
            .with_help("all operations that may violate memory safety must be enclosed in 'unsafe { ... }' blocks or 'unsafe fn'.")
            .with_suggestion("wrap the operation in 'unsafe { ... }'"),

            SemaError::MutateWhileBorrowedInFor(name, span) => Diagnostic::new(
                "E0210",
                format!("cannot mutate '{}' while it is borrowed in 'for ... of' loop", name),
            )
            .with_span(*span)
            .with_cause(format!("collection '{}' is actively borrowed by the iterator.", name))
            .with_help("mutating a container during iteration causes iterator invalidation undefined behavior.")
            .with_suggestion("iterate over a cloned collection or use an index-based 'while' loop"),

            SemaError::PrivateAccess(msg, span) => Diagnostic::new(
                "E0211",
                msg.clone(),
            )
            .with_span(*span)
            .with_cause("attempted to access a private member outside of its defining class.")
            .with_help("class members are private by default in CP (struct/enum members are pub by default). Only class members with 'pub' are accessible externally.")
            .with_suggestion("add 'pub' modifier to the member declaration, or provide a public getter/method"),

            SemaError::CannotInstantiateStatic(cls_name, span) => Diagnostic::new(
                "E0212",
                format!("cannot instantiate static class '{}'", cls_name),
            )
            .with_span(*span)
            .with_cause(format!("class '{}' is marked with 'static' and cannot be instantiated with 'new'.", cls_name))
            .with_help("static classes only act as namespaces for static functions and constants.")
            .with_suggestion(format!("call static methods directly via '{}.method(...)' without 'new'", cls_name)),

            SemaError::InvalidCast(msg, span) => Diagnostic::new(
                "E0213",
                msg.clone(),
            )
            .with_span(*span)
            .with_cause("semantic type conversions are prohibited via raw 'as' cast.")
            .with_help("use dedicated parser methods for string-to-number parsing.")
            .with_suggestion("use '<Type>.parse(str) ?' instead of 'as'"),

            SemaError::DuplicateVarDecl(name, span) => Diagnostic::new(
                "E0214",
                format!("cannot redeclare variable '{}'", name),
            )
            .with_span(*span)
            .with_cause(format!("identifier '{}' is already bound in the current block scope.", name))
            .with_help("block-scoped variables cannot be redeclared with 'let' in the same scope.")
            .with_suggestion(format!("remove 'let' to reassign to '{}', or rename the new variable", name)),

            SemaError::MultipleRestInPattern(span) => Diagnostic::new(
                "E0215",
                "destructuring pattern cannot contain multiple '...' rest elements",
            )
            .with_span(*span)
            .with_cause("a pattern can only have at most one rest element '...' to avoid ambiguity in slice length.")
            .with_help("ensure only one rest element exists in array or object pattern.")
            .with_suggestion("remove additional '...' rest elements from the pattern"),

            SemaError::NotAFunction(span) => Diagnostic::new(
                "E0216",
                "expression is not a callable function",
            )
            .with_span(*span)
            .with_cause("attempted to invoke a non-function value with '(...)' call syntax.")
            .with_help("verify that the callee is a function, method, or callable object."),

            SemaError::CompileTimeIndexOutOfBounds { index, len, span } => Diagnostic::new(
                "E0217",
                format!("index out of bounds: index {} is out of bounds for buffer of length {}", index, len),
            )
            .with_span(*span)
            .with_cause(format!("index {} exceeds compile-time known length {} of the buffer.", index, len))
            .with_help("accessing a fixed-size array or known-length buffer beyond its bound is a compile-time fatal error.")
            .with_suggestion(format!("ensure index is within 0..{}, or use safe slicing: 'slice = s[0..max_len]'", len)),

            SemaError::NegativeIndex { index, span } => Diagnostic::new(
                "E0218",
                format!("negative index {} is invalid for array indexing", index),
            )
            .with_span(*span)
            .with_cause(format!("array index {} is negative.", index))
            .with_help("array and buffer indices must be non-negative unsigned integers.")
            .with_suggestion("use a non-negative index value: e.g. 0"),

            SemaError::InstanceMethodCalledOnType {
                type_name,
                method_name,
                uses_instance_state,
                span,
            } => {
                let mut diag = Diagnostic::new(
                    "E0219",
                    format!(
                        "cannot call instance method '{}.{}' on type without a receiver",
                        type_name, method_name
                    ),
                )
                .with_span(*span)
                .with_cause(format!(
                    "'{}.{}' is an instance method expecting a receiver as its first argument, but it was invoked on type '{}' without an instance.",
                    type_name, method_name, type_name
                ))
                .with_help(format!(
                    "either call it on an instance ('instance.{}(...)') / pass an instance as the first argument ('{}.{}(instance, ...)'), or mark '{}.{}' as 'static' (or move it into a 'static {{ ... }}' block) if it does not need an instance.",
                    method_name, type_name, method_name, type_name, method_name
                ));
                if !*uses_instance_state {
                    diag = diag.with_suggestion(format!(
                        "note: '{}' does not reference '_' or any instance member; if intended as static, add 'static' or move into 'static {{ ... }}'",
                        method_name
                    ));
                } else {
                    diag = diag.with_suggestion(format!(
                        "call on an instance: 'instance.{}(...)' or '{}.{}(instance, ...)'",
                        method_name, type_name, method_name
                    ));
                }
                diag
            }

            SemaError::DiscardedRaiiValue {
                type_name,
                dtor_kind,
                span,
            } => Diagnostic::new(
                "E0220",
                format!(
                    "cannot discard RAII value of type '{}' ({}) via '* ='",
                    type_name, dtor_kind
                ),
            )
            .with_span(*span)
            .with_cause(format!(
                "type '{}' defines {} and owns resources that must be released deterministically; discarding an owned RAII value via '* =' bypasses automatic destructor injection and causes a resource leak.",
                type_name, dtor_kind
            ))
            .with_help(
                "bind the RAII guard/resource to a named local variable so its destructor runs automatically on scope exit, or explicitly release it before discarding.",
            )
            .with_suggestion(format!(
                "bind to a named variable: 'const guard = ...;' (the compiler will automatically run '{}' at scope exit)",
                dtor_kind
            )),

            SemaError::UnboundedRawPointerMutation(name, span) => Diagnostic::new(
                "E0209",
                format!("mutation via unbounded raw pointer or cstr '{}' requires 'unsafe' block", name),
            )
            .with_span(*span)
            .with_cause(format!("modifying memory via unbounded pointer/cstr '{}' without statically known length is unsafe.", name))
            .with_help("raw pointers and unbounded cstr buffers do not carry runtime length metadata. Modifying memory through them can lead to buffer overflows.")
            .with_suggestion(format!("wrap the mutation in 'unsafe {{ {}[...] = ...; }}' or slice it first: 'let slice = {}[0..len]; slice[...] = ...;'", name, name)),

            SemaError::AsyncIsolationViolation { name, span } => {
                let mut diag = Diagnostic::new(
                    "E0305",
                    "borrowed reference cannot cross async/coroutine boundary without 'move' or 'own'",
                )
                .with_span(*span)
                .with_help("cross-coroutine boundary transfer requires owned data (move/own) or concurrency-safe types (Shared<T>, Atomic<T>).");
                if !name.is_empty() {
                    diag = diag
                        .with_cause(format!(
                            "variable '{}' is a borrowed reference or slice and cannot safely cross async/coroutine boundary.",
                            name
                        ))
                        .with_suggestion(format!(
                            "transfer ownership with 'move {}' or wrap in thread-safe container 'Shared.new({})'",
                            name, name
                        ));
                } else {
                    diag = diag
                        .with_cause("borrowed reference or slice cannot safely cross async/coroutine boundary.")
                        .with_suggestion("transfer ownership with 'move' or wrap in thread-safe container 'Shared<T>'");
                }
                diag
            }

            SemaError::ManualHeapAllocation {
                receiver,
                method,
                span,
            } => Diagnostic::new(
                "E0230",
                format!(
                    "manual heap allocation/free is forbidden in safe CP: '{}.{}()'",
                    receiver, method
                ),
            )
            .with_span(*span)
            .with_cause("manual alloc/free + errdefer is prone to memory leaks and OOM double-free.")
            .with_help("use CP RAII containers (OwnedBytes, OwnedStr, ManagedVec<T>, CpVec<T>, Map, Set), structs with ~init()/~errinit(), or @arena.")
            .with_suggestion("replace manual memory management with a RAII container, or isolate low-level allocator internals inside 'unsafe { ... }'."),

            SemaError::UnmanagedZigContainer { container, span } => Diagnostic::new(
                "E0231",
                format!(
                    "unmanaged Zig container '{}' is forbidden in safe CP",
                    container
                ),
            )
            .with_span(*span)
            .with_cause(format!(
                "'{}' requires manual allocator threading and deinit(), bypassing CP automatic RAII cleanup.",
                container
            ))
            .with_help("use CP RAII containers instead: ManagedVec<T> / CpVec<T> (for dynamic arrays), Map<K, V> (for hash maps), or Set<T> (for sets).")
            .with_suggestion(format!(
                "replace '{}' with ManagedVec<T> / CpVec<T> / Map / Set, or isolate low-level container internals inside 'unsafe {{ ... }}'.",
                container
            )),

            _ => Diagnostic::new("E0290", format!("semantic error: {}", self))
                .with_help("check semantic rules and types according to CP specification."),
        }
    }
}

pub type SemaResult<T> = Result<T, SemaError>;

#[derive(Clone, Debug)]
pub struct MetaDefInfo {
    pub allowed_targets: std::collections::HashSet<String>,
    pub is_once: bool,
}

#[derive(Clone)]
pub enum SymbolKind {
    Var {
        ty: Type,
        kind: VarDeclKind,
    },
    Func {
        params: Vec<Type>,
        ret: Option<Type>,
        is_async: bool,
        is_unsafe: bool,
    },
    Class(Class),
    Trait(TraitDecl),
    Enum(EnumDecl),
}

pub struct Analyzer {
    scopes: Vec<HashMap<String, SymbolKind>>,
    classes: HashMap<String, Class>,
    pub traits: HashMap<String, TraitDecl>,
    pub impls: Vec<ImplDecl>,
    pub functions: HashMap<String, Function>,
    pub active_generic_bounds: HashMap<String, Vec<String>>,
    current_fn_is_async: bool,
    current_fn_is_unsafe: bool,
    unsafe_depth: usize,
    pub symbol_map: HashMap<Span, SymbolKind>,
    pub meta_defs: HashMap<String, MetaDefInfo>,
    pub dec_defs: HashMap<String, DecDef>,
    pub macro_defs: HashMap<String, MacroDef>,
    pub macro_call_stack: Vec<(String, String)>,
    pub loop_borrowed_vars: std::collections::HashSet<String>,
    pub moved_vars: std::collections::HashSet<String>,
    pub current_class: Option<String>,
    pub type_aliases: HashMap<String, Type>,
    pub known_lengths_stack: Vec<HashMap<String, usize>>,
    pub const_int_vars_stack: Vec<HashMap<String, i64>>,
    pub fn_param_vars: Vec<std::collections::HashSet<String>>,
    pub local_borrow_vars: std::collections::HashSet<String>,
    pub current_method_is_mut: bool,
    pub current_method_is_value_receiver: bool,
    pub uninit_vars: std::collections::HashSet<String>,
    pub current_fn_return_type: Option<Type>,
    pub try_depth: usize,
    pub strict_raii: bool,
    pub errors: Vec<SemaError>,
}

pub fn env_strict_raii() -> bool {
    matches!(
        std::env::var("CPC_STRICT_RAII").ok().as_deref(),
        Some("1") | Some("true") | Some("TRUE") | Some("yes") | Some("on")
    )
}

pub const RESERVED_WORDS: &[&str] = &["in", "as", "type", "macro"];

impl Analyzer {
    pub fn get_diagnostics(&self) -> Vec<Diagnostic> {
        let known = self.get_known_symbols();
        self.errors
            .iter()
            .map(|e| e.to_diagnostic(&known))
            .collect()
    }

    pub fn get_known_symbols(&self) -> Vec<String> {
        let mut symbols = std::collections::HashSet::new();
        for scope in &self.scopes {
            for key in scope.keys() {
                symbols.insert(key.clone());
            }
        }
        for key in self.classes.keys() {
            symbols.insert(key.clone());
        }
        symbols.into_iter().collect()
    }

    pub fn new() -> Self {
        let mut meta_defs = HashMap::new();
        let mut target_targets = std::collections::HashSet::new();
        target_targets.insert("meta".to_string());
        meta_defs.insert(
            "target".to_string(),
            MetaDefInfo {
                allowed_targets: target_targets,
                is_once: true,
            },
        );
        let mut once_targets = std::collections::HashSet::new();
        once_targets.insert("meta".to_string());
        meta_defs.insert(
            "once".to_string(),
            MetaDefInfo {
                allowed_targets: once_targets,
                is_once: true,
            },
        );
        let mut reflect_targets = std::collections::HashSet::new();
        reflect_targets.insert("class".to_string());
        reflect_targets.insert("struct".to_string());
        meta_defs.insert(
            "reflect".to_string(),
            MetaDefInfo {
                allowed_targets: reflect_targets,
                is_once: true,
            },
        );
        let mut meta_targets = std::collections::HashSet::new();
        meta_targets.insert("class".to_string());
        meta_targets.insert("struct".to_string());
        meta_targets.insert("function".to_string());
        meta_targets.insert("method".to_string());
        meta_targets.insert("field".to_string());
        meta_targets.insert("param".to_string());
        meta_targets.insert("trait".to_string());
        meta_targets.insert("enum".to_string());
        meta_defs.insert(
            "meta".to_string(),
            MetaDefInfo {
                allowed_targets: meta_targets,
                is_once: false,
            },
        );

        let mut macro_defs = HashMap::new();
        let mock_span = Span { start: 0, end: 0 };
        for name in [
            "Json",
            "Table",
            "Copy",
            "Clone",
            "ToString",
            "PartialEq",
            "Eq",
            "Comparable",
            "Hash",
            "Debug",
            "Default",
        ] {
            macro_defs.insert(
                name.to_string(),
                MacroDef {
                    span: mock_span.clone(),
                    ident: Ident {
                        span: mock_span.clone(),
                        sym: name.to_string(),
                    },
                    params: vec![],
                    return_type: None,
                    body: BlockStmt {
                        span: mock_span.clone(),
                        body: vec![],
                    },
                    methods: vec![],
                    meta: vec![],
                },
            );
        }

        Self {
            scopes: vec![HashMap::new()],
            classes: HashMap::new(),
            traits: HashMap::new(),
            impls: Vec::new(),
            functions: HashMap::new(),
            active_generic_bounds: HashMap::new(),
            current_fn_is_async: false,
            current_fn_is_unsafe: false,
            unsafe_depth: 0,
            symbol_map: HashMap::new(),
            meta_defs,
            dec_defs: HashMap::new(),
            macro_defs,
            macro_call_stack: Vec::new(),
            loop_borrowed_vars: std::collections::HashSet::new(),
            moved_vars: std::collections::HashSet::new(),
            current_class: None,
            type_aliases: HashMap::new(),
            known_lengths_stack: vec![HashMap::new()],
            const_int_vars_stack: vec![HashMap::new()],
            fn_param_vars: Vec::new(),
            local_borrow_vars: std::collections::HashSet::new(),
            current_method_is_mut: false,
            current_method_is_value_receiver: false,
            uninit_vars: std::collections::HashSet::new(),
            current_fn_return_type: None,
            try_depth: 0,
            strict_raii: env_strict_raii(),
            errors: Vec::new(),
        }
    }

    pub fn is_in_unsafe(&self) -> bool {
        self.current_fn_is_unsafe || self.unsafe_depth > 0
    }

    fn eval_cfg_expr(expr: &Expr, bool_consts: &HashMap<String, bool>) -> bool {
        match expr {
            Expr::Lit(Lit::Bool(b)) => *b,
            Expr::Ident(id) => {
                if id.sym == "true" {
                    return true;
                }
                if id.sym == "false" {
                    return false;
                }
                if let Some(v) = bool_consts.get(&id.sym) {
                    return *v;
                }
                let env_key = format!("CP_CFG_{}", id.sym.to_uppercase());
                if let Ok(val) = std::env::var(&env_key) {
                    return val == "1" || val.eq_ignore_ascii_case("true");
                }
                false
            }
            Expr::Builtin(b) if b.name == "@not" && b.args.len() == 1 => {
                !Self::eval_cfg_expr(&b.args[0], bool_consts)
            }
            Expr::Bin(bin) => match bin.op {
                BinaryOp::LogicalAnd => {
                    Self::eval_cfg_expr(&bin.left, bool_consts)
                        && Self::eval_cfg_expr(&bin.right, bool_consts)
                }
                BinaryOp::LogicalOr => {
                    Self::eval_cfg_expr(&bin.left, bool_consts)
                        || Self::eval_cfg_expr(&bin.right, bool_consts)
                }
                BinaryOp::Eq => {
                    Self::eval_cfg_expr(&bin.left, bool_consts)
                        == Self::eval_cfg_expr(&bin.right, bool_consts)
                }
                BinaryOp::NotEq => {
                    Self::eval_cfg_expr(&bin.left, bool_consts)
                        != Self::eval_cfg_expr(&bin.right, bool_consts)
                }
                _ => true,
            },
            Expr::Call(call) => {
                if let Expr::Ident(callee) = &*call.callee {
                    match callee.sym.as_str() {
                        "not" if call.args.len() == 1 => {
                            return !Self::eval_cfg_expr(&call.args[0], bool_consts);
                        }
                        "all" => {
                            return call
                                .args
                                .iter()
                                .all(|a| Self::eval_cfg_expr(a, bool_consts));
                        }
                        "any" => {
                            return call
                                .args
                                .iter()
                                .any(|a| Self::eval_cfg_expr(a, bool_consts));
                        }
                        "feature" if call.args.len() == 1 => {
                            if let Expr::Lit(Lit::Str(feat)) = &call.args[0] {
                                let feat_const =
                                    format!("FEATURE_{}", feat.replace('-', "_").to_uppercase());
                                if let Some(v) = bool_consts.get(&feat_const) {
                                    return *v;
                                }
                                let env_key =
                                    format!("CP_FEATURE_{}", feat.replace('-', "_").to_uppercase());
                                if let Ok(val) = std::env::var(&env_key) {
                                    return val == "1" || val.eq_ignore_ascii_case("true");
                                }
                                return false;
                            }
                        }
                        "os" if call.args.len() == 1 => {
                            if let Expr::Lit(Lit::Str(target_os)) = &call.args[0] {
                                return target_os.eq_ignore_ascii_case(std::env::consts::OS);
                            }
                        }
                        _ => {}
                    }
                }
                true
            }
            _ => true,
        }
    }

    fn meta_cfg_enabled(meta: &[MetaItem], bool_consts: &HashMap<String, bool>) -> bool {
        for m in meta {
            if m.name.sym == "cfg" {
                for arg in &m.args {
                    let enabled = match arg {
                        MetaArg::Positional(e) => Self::eval_cfg_expr(e, bool_consts),
                        MetaArg::Named(k, e) if k.sym == "feature" => {
                            if let Expr::Lit(Lit::Str(feat)) = e {
                                let feat_const =
                                    format!("FEATURE_{}", feat.replace('-', "_").to_uppercase());
                                bool_consts.get(&feat_const).copied().unwrap_or(false)
                            } else {
                                Self::eval_cfg_expr(e, bool_consts)
                            }
                        }
                        MetaArg::Named(k, e) if k.sym == "os" => {
                            if let Expr::Lit(Lit::Str(target_os)) = e {
                                target_os.eq_ignore_ascii_case(std::env::consts::OS)
                            } else {
                                true
                            }
                        }
                        MetaArg::Named(_, e) => Self::eval_cfg_expr(e, bool_consts),
                    };
                    if !enabled {
                        return false;
                    }
                }
            }
        }
        true
    }

    fn collect_bool_consts_from_items(
        items: &[ModuleItem],
        bool_consts: &mut HashMap<String, bool>,
    ) {
        for item in items {
            if let ModuleItem::Stmt(Stmt::Var(v)) = item {
                if v.kind == VarDeclKind::Const {
                    if let (Pattern::Ident(id), Some(init)) = (&v.pat, &v.init) {
                        let is_bool_annotated = matches!(v.ty, Some(Type::Bool));
                        let is_bool_lit = match init {
                            Expr::Lit(Lit::Bool(_)) => true,
                            Expr::Ident(id_lit) => id_lit.sym == "true" || id_lit.sym == "false",
                            _ => false,
                        };
                        if is_bool_annotated || is_bool_lit {
                            let val = Self::eval_cfg_expr(init, bool_consts);
                            bool_consts.insert(id.sym.clone(), val);
                        }
                    }
                }
            }
        }
    }

    fn filter_cfg_items(
        items: Vec<ModuleItem>,
        bool_consts: &HashMap<String, bool>,
    ) -> Vec<ModuleItem> {
        let mut out = Vec::with_capacity(items.len());
        for item in items {
            match item {
                ModuleItem::Decl(Decl::CfgIf {
                    cond,
                    then_items,
                    else_items,
                    ..
                }) => {
                    let branch = if Self::eval_cfg_expr(&cond, bool_consts) {
                        then_items
                    } else {
                        else_items
                    };
                    out.extend(Self::filter_cfg_items(branch, bool_consts));
                }
                ModuleItem::Decl(Decl::Class(mut c)) => {
                    if !Self::meta_cfg_enabled(&c.meta, bool_consts) {
                        continue;
                    }
                    c.fields
                        .retain(|f| Self::meta_cfg_enabled(&f.meta, bool_consts));
                    c.methods
                        .retain(|m| Self::meta_cfg_enabled(&m.meta, bool_consts));
                    out.push(ModuleItem::Decl(Decl::Class(c)));
                }
                ModuleItem::Decl(Decl::Enum(mut e)) => {
                    if !Self::meta_cfg_enabled(&e.meta, bool_consts) {
                        continue;
                    }
                    e.variants
                        .retain(|v| Self::meta_cfg_enabled(&v.meta, bool_consts));
                    e.methods
                        .retain(|m| Self::meta_cfg_enabled(&m.meta, bool_consts));
                    out.push(ModuleItem::Decl(Decl::Enum(e)));
                }
                ModuleItem::Decl(Decl::Func(f)) => {
                    if !Self::meta_cfg_enabled(&f.meta, bool_consts) {
                        continue;
                    }
                    out.push(ModuleItem::Decl(Decl::Func(f)));
                }
                ModuleItem::Decl(Decl::Trait(t)) => {
                    if !Self::meta_cfg_enabled(&t.meta, bool_consts) {
                        continue;
                    }
                    out.push(ModuleItem::Decl(Decl::Trait(t)));
                }
                ModuleItem::Decl(Decl::Impl(mut imp)) => {
                    if !Self::meta_cfg_enabled(&imp.meta, bool_consts) {
                        continue;
                    }
                    imp.methods
                        .retain(|m| Self::meta_cfg_enabled(&m.meta, bool_consts));
                    out.push(ModuleItem::Decl(Decl::Impl(imp)));
                }
                other => out.push(other),
            }
        }
        out
    }

    pub(super) fn evaluate_cfg_items(&mut self, module: &mut Module) {
        let mut bool_consts = HashMap::new();
        Self::collect_bool_consts_from_items(&module.body, &mut bool_consts);
        let taken = std::mem::take(&mut module.body);
        module.body = Self::filter_cfg_items(taken, &bool_consts);
    }

    pub fn analyze_module(&mut self, module: &mut Module) -> SemaResult<()> {
        let mock_span = Span { start: 0, end: 0 };
        let regex_class = crate::ast::Class {
            span: mock_span.clone(),
            ident: crate::ast::Ident {
                span: mock_span.clone(),
                sym: "RegExp".to_string(),
            },
            fields: vec![],
            methods: vec![],
            implements: vec![],
            extends: None,
            is_ref: false,
            meta: Vec::new(),
            extra_zig: vec![],
            is_pub: true,
            is_static: false,
            is_union: false,
            nested_classes: vec![],
            generic_params: vec![],
            test_blocks: vec![],
        };
        self.classes
            .insert("RegExp".to_string(), regex_class.clone());
        self.scopes[0].insert("RegExp".to_string(), SymbolKind::Class(regex_class));
        let set_class = crate::ast::Class {
            span: mock_span.clone(),
            ident: crate::ast::Ident {
                span: mock_span.clone(),
                sym: "Set".to_string(),
            },
            fields: vec![],
            methods: vec![],
            implements: vec![],
            extends: None,
            is_ref: false,
            meta: Vec::new(),
            extra_zig: vec![],
            is_pub: true,
            is_static: false,
            is_union: false,
            nested_classes: vec![],
            generic_params: vec![],
            test_blocks: vec![],
        };
        self.classes.insert("Set".to_string(), set_class.clone());
        self.scopes[0].insert("Set".to_string(), SymbolKind::Class(set_class));

        let map_class = crate::ast::Class {
            span: mock_span.clone(),
            ident: crate::ast::Ident {
                span: mock_span.clone(),
                sym: "Map".to_string(),
            },
            fields: vec![],
            methods: vec![],
            implements: vec![],
            extends: None,
            is_ref: false,
            meta: Vec::new(),
            extra_zig: vec![],
            is_pub: true,
            is_static: false,
            is_union: false,
            nested_classes: vec![],
            generic_params: vec![],
            test_blocks: vec![],
        };
        self.classes.insert("Map".to_string(), map_class.clone());
        self.scopes[0].insert("Map".to_string(), SymbolKind::Class(map_class));

        let dict_class = crate::ast::Class {
            span: mock_span.clone(),
            ident: crate::ast::Ident {
                span: mock_span.clone(),
                sym: "Dict".to_string(),
            },
            fields: vec![],
            methods: vec![],
            implements: vec![],
            extends: None,
            is_ref: false,
            meta: Vec::new(),
            extra_zig: vec![],
            is_pub: true,
            is_static: false,
            is_union: false,
            nested_classes: vec![],
            generic_params: vec![],
            test_blocks: vec![],
        };
        self.classes.insert("Dict".to_string(), dict_class.clone());
        self.scopes[0].insert("Dict".to_string(), SymbolKind::Class(dict_class));

        let error_class = crate::ast::Class {
            span: mock_span.clone(),
            ident: crate::ast::Ident {
                span: mock_span.clone(),
                sym: "Error".to_string(),
            },
            fields: vec![
                crate::ast::Field {
                    span: mock_span.clone(),
                    ident: crate::ast::Ident {
                        span: mock_span.clone(),
                        sym: "code".to_string(),
                    },
                    ty: Type::I32,
                    meta: Vec::new(),
                    default: None,
                    is_pub: true,
                    is_static: false,
                },
                crate::ast::Field {
                    span: mock_span.clone(),
                    ident: crate::ast::Ident {
                        span: mock_span.clone(),
                        sym: "msg".to_string(),
                    },
                    ty: Type::String,
                    meta: Vec::new(),
                    default: None,
                    is_pub: true,
                    is_static: false,
                },
            ],
            methods: vec![],
            implements: vec![],
            extends: None,
            is_ref: false,
            meta: Vec::new(),
            extra_zig: vec![],
            is_pub: true,
            is_static: false,
            is_union: false,
            nested_classes: vec![],
            generic_params: vec![],
            test_blocks: vec![],
        };
        self.classes
            .insert("Error".to_string(), error_class.clone());
        self.scopes[0].insert("Error".to_string(), SymbolKind::Class(error_class.clone()));
        self.classes.insert("Err".to_string(), error_class.clone());
        self.scopes[0].insert("Err".to_string(), SymbolKind::Class(error_class));

        let box_class = crate::ast::Class {
            span: mock_span.clone(),
            ident: crate::ast::Ident {
                span: mock_span.clone(),
                sym: "Box".to_string(),
            },
            fields: vec![],
            methods: vec![],
            implements: vec![],
            extends: None,
            is_ref: false,
            meta: Vec::new(),
            extra_zig: vec![],
            is_pub: true,
            is_static: false,
            is_union: false,
            nested_classes: vec![],
            generic_params: vec![],
            test_blocks: vec![],
        };
        self.classes.insert("Box".to_string(), box_class.clone());
        self.scopes[0].insert("Box".to_string(), SymbolKind::Class(box_class));

        let json_class = crate::ast::Class {
            span: mock_span.clone(),
            ident: crate::ast::Ident {
                span: mock_span.clone(),
                sym: "JSON".to_string(),
            },
            fields: vec![],
            methods: vec![],
            implements: vec![],
            extends: None,
            is_ref: true,
            meta: Vec::new(),
            extra_zig: vec![],
            is_pub: true,
            is_static: true,
            is_union: false,
            nested_classes: vec![],
            generic_params: vec![],
            test_blocks: vec![],
        };
        self.classes.insert("JSON".to_string(), json_class.clone());
        self.scopes[0].insert("JSON".to_string(), SymbolKind::Class(json_class));
        self.scopes[0].insert(
            "std".to_string(),
            SymbolKind::Var {
                ty: Type::Any,
                kind: VarDeclKind::Const,
            },
        );
        self.scopes[0].insert(
            "builtin".to_string(),
            SymbolKind::Var {
                ty: Type::Any,
                kind: VarDeclKind::Const,
            },
        );

        for reflect_name in &["TypeInfo", "FieldInfo", "MethodInfo"] {
            let cls = crate::ast::Class {
                span: mock_span.clone(),
                ident: crate::ast::Ident {
                    span: mock_span.clone(),
                    sym: reflect_name.to_string(),
                },
                fields: vec![],
                methods: vec![],
                implements: vec![],
                extends: None,
                is_ref: false,
                extra_zig: vec![],
                meta: vec![crate::ast::MetaItem {
                    span: mock_span.clone(),
                    name: crate::ast::Ident {
                        span: mock_span.clone(),
                        sym: "reflect".to_string(),
                    },
                    args: vec![],
                }],
                is_pub: true,
                is_static: false,
                is_union: false,
                nested_classes: vec![],
                generic_params: vec![],
                test_blocks: vec![],
            };
            self.classes.insert(reflect_name.to_string(), cls.clone());
            self.scopes[0].insert(reflect_name.to_string(), SymbolKind::Class(cls));
        }

        for name in &[
            "Task",
            "Event",
            "EventEmitter",
            "Set",
            "VecDeque",
            "BinaryHeap",
            "BTreeMap",
            "BTreeSet",
            "HashMap",
            "HashSet",
        ] {
            let cls = crate::ast::Class {
                span: mock_span.clone(),
                ident: crate::ast::Ident {
                    span: mock_span.clone(),
                    sym: name.to_string(),
                },
                fields: vec![],
                methods: vec![],
                implements: vec![],
                extends: None,
                is_ref: false,
                extra_zig: vec![],
                meta: Vec::new(),
                is_pub: true,
                is_static: false,
                is_union: false,
                nested_classes: vec![],
                generic_params: vec![],
                test_blocks: vec![],
            };
            self.classes.insert(name.to_string(), cls.clone());
            self.scopes[0].insert(name.to_string(), SymbolKind::Class(cls));
        }

        for (fn_name, is_async, ret_ty) in &[
            (
                "spawn",
                false,
                Some(Type::Ref(Ident {
                    span: mock_span.clone(),
                    sym: "Task".to_string(),
                })),
            ),
            (
                "@task_spawn",
                false,
                Some(Type::Ref(Ident {
                    span: mock_span.clone(),
                    sym: "Task".to_string(),
                })),
            ),
            (
                "@task_spawn_cpu",
                false,
                Some(Type::Ref(Ident {
                    span: mock_span.clone(),
                    sym: "Task".to_string(),
                })),
            ),
            ("join", true, Some(Type::Any)),
            ("@task_join", true, Some(Type::Any)),
            (
                "@create_pending_task",
                false,
                Some(Type::Ref(Ident {
                    span: mock_span.clone(),
                    sym: "Task".to_string(),
                })),
            ),
            ("@complete_task", false, Some(Type::Void)),
            ("drop", false, Some(Type::Void)),
        ] {
            self.scopes[0].insert(
                fn_name.to_string(),
                SymbolKind::Func {
                    params: vec![],
                    ret: ret_ty.clone(),
                    is_async: *is_async,
                    is_unsafe: false,
                },
            );
        }

        // Pass 0: Evaluate top-level `@if (COND) { ... }` and `@cfg(COND)` conditional compilation
        self.evaluate_cfg_items(module);

        for item in &module.body {
            if let ModuleItem::Stmt(stmt) = item {
                self.extract_zig_code_symbols(stmt);
            }
        }

        for item in &module.body {
            match item {
                ModuleItem::Decl(Decl::Meta(m)) => {
                    self.register_meta_def(m)?;
                }
                ModuleItem::Decl(Decl::Dec(d)) => {
                    self.dec_defs.insert(d.ident.sym.clone(), d.clone());
                    self.define(
                        d.ident.sym.clone(),
                        SymbolKind::Func {
                            params: d.params.iter().map(|p| p.ty.clone()).collect(),
                            ret: d.return_type.clone(),
                            is_async: false,
                            is_unsafe: false,
                        },
                        d.ident.span,
                    )?;
                }
                ModuleItem::Decl(Decl::Macro(m)) => {
                    self.macro_defs.insert(m.ident.sym.clone(), m.clone());
                    self.define(
                        m.ident.sym.clone(),
                        SymbolKind::Func {
                            params: m.params.iter().map(|p| p.ty.clone()).collect(),
                            ret: Some(crate::ast::Type::Void),
                            is_async: false,
                            is_unsafe: false,
                        },
                        m.ident.span,
                    )?;
                }
                ModuleItem::Decl(Decl::Class(c)) => {
                    self.classes.insert(c.ident.sym.clone(), c.clone());
                    self.define(
                        c.ident.sym.clone(),
                        SymbolKind::Class(c.clone()),
                        c.ident.span,
                    )?;
                    self.symbol_map
                        .insert(c.ident.span, SymbolKind::Class(c.clone()));
                }
                ModuleItem::Decl(Decl::Trait(t)) => {
                    self.traits.insert(t.ident.sym.clone(), t.clone());
                    self.define(
                        t.ident.sym.clone(),
                        SymbolKind::Trait(t.clone()),
                        t.ident.span,
                    )?;
                    self.symbol_map
                        .insert(t.ident.span, SymbolKind::Trait(t.clone()));
                }
                ModuleItem::Decl(Decl::Impl(i)) => {
                    self.impls.push(i.clone());
                }
                ModuleItem::Decl(Decl::Enum(e)) => {
                    self.define(
                        e.ident.sym.clone(),
                        SymbolKind::Enum(e.clone()),
                        e.ident.span,
                    )?;
                    self.symbol_map
                        .insert(e.ident.span, SymbolKind::Enum(e.clone()));
                }
                ModuleItem::Decl(Decl::Func(f)) => {
                    self.functions.insert(f.ident.sym.clone(), f.clone());
                    let params = f.params.iter().map(|p| p.ty.clone()).collect();
                    let kind = SymbolKind::Func {
                        params,
                        ret: f.return_type.clone(),
                        is_async: f.is_async,
                        is_unsafe: f.is_unsafe,
                    };
                    self.define(f.ident.sym.clone(), kind.clone(), f.ident.span)?;
                    self.symbol_map.insert(f.ident.span, kind);
                }
                ModuleItem::Decl(Decl::TypeAlias(ta)) => {
                    self.type_aliases
                        .insert(ta.ident.sym.clone(), ta.target_ty.clone());
                    let _ = self.define(
                        ta.ident.sym.clone(),
                        SymbolKind::Var {
                            ty: Type::Any,
                            kind: VarDeclKind::Const,
                        },
                        ta.ident.span,
                    );
                }
                ModuleItem::Decl(Decl::CInclude(ci)) => {
                    let _ = self.define(
                        "c".to_string(),
                        SymbolKind::Var {
                            ty: Type::Any,
                            kind: VarDeclKind::Const,
                        },
                        ci.span,
                    );
                }
                ModuleItem::Import(imp) => {
                    if let Some(def_spec) = &imp.default_specifier {
                        if !self.scopes[0].contains_key(&def_spec.sym) {
                            let _ = self.define(
                                def_spec.sym.clone(),
                                SymbolKind::Var {
                                    ty: Type::Any,
                                    kind: VarDeclKind::Const,
                                },
                                def_spec.span,
                            );
                        }
                    }
                    for spec in &imp.specifiers {
                        if !self.scopes[0].contains_key(&spec.local.sym) {
                            let _ = self.define(
                                spec.local.sym.clone(),
                                SymbolKind::Var {
                                    ty: Type::Any,
                                    kind: VarDeclKind::Const,
                                },
                                spec.local.span,
                            );
                        }
                    }
                }
                ModuleItem::Export(exp) => {
                    for spec in &exp.specifiers {
                        if !self.scopes[0].contains_key(&spec.exported.sym) {
                            let _ = self.define(
                                spec.exported.sym.clone(),
                                SymbolKind::Var {
                                    ty: Type::Any,
                                    kind: VarDeclKind::Const,
                                },
                                spec.exported.span,
                            );
                        }
                    }
                }
                ModuleItem::Stmt(Stmt::Var(v)) => {
                    if let Pattern::Ident(id) = &v.pat {
                        let _ = self.define(
                            id.sym.clone(),
                            SymbolKind::Var {
                                ty: v.ty.clone().unwrap_or(Type::Any),
                                kind: v.kind.clone(),
                            },
                            id.span,
                        );
                        if v.kind == VarDeclKind::Const {
                            if let Some(init) = &v.init {
                                if let Some(val) = self.eval_int_expr(init) {
                                    self.set_const_int(id.sym.clone(), val);
                                }
                            }
                        }
                    }
                }
                _ => {}
            }
        }

        // Pass 2: Phase 2 Type-Directed Macro Expansion
        self.expand_macros(module)?;

        // Update self.classes, symbol_map, and scopes with classes/enums that had methods added by macros
        for item in &module.body {
            if let ModuleItem::Decl(Decl::Class(c)) = item {
                self.classes.insert(c.ident.sym.clone(), c.clone());
                self.symbol_map
                    .insert(c.ident.span, SymbolKind::Class(c.clone()));
                if let Some(scope_entry) = self.scopes[0].get_mut(&c.ident.sym) {
                    *scope_entry = SymbolKind::Class(c.clone());
                }
            } else if let ModuleItem::Decl(Decl::Enum(e)) = item {
                self.symbol_map
                    .insert(e.ident.span, SymbolKind::Enum(e.clone()));
                if let Some(scope_entry) = self.scopes[0].get_mut(&e.ident.sym) {
                    *scope_entry = SymbolKind::Enum(e.clone());
                }
            }
        }

        // Pass 3: Full Semantic Analysis & Type Checking
        for item in &module.body {
            match item {
                ModuleItem::Decl(Decl::TypeAlias(ta)) => {
                    self.type_aliases
                        .insert(ta.ident.sym.clone(), ta.target_ty.clone());
                }
                ModuleItem::Stmt(Stmt::Var(var))
                    if var.kind == VarDeclKind::Const && var.ty.is_none() =>
                {
                    if let (Pattern::Ident(ident), Some(init)) = (&var.pat, &var.init) {
                        if let Some(alias_ty) = self.extract_const_type_alias(init) {
                            self.type_aliases.insert(ident.sym.clone(), alias_ty);
                        }
                    }
                }
                _ => {}
            }
        }
        // Pass 0: Evaluate top-level `@if (COND) { ... }` and `@cfg(COND)` conditional compilation
        self.evaluate_cfg_items(module);

        for item in &module.body {
            if let ModuleItem::Stmt(stmt) = item {
                self.extract_zig_code_symbols(stmt);
            }
        }

        for item in &module.body {
            let res = match item {
                ModuleItem::Decl(decl) => self.analyze_decl(decl),
                ModuleItem::Stmt(stmt) => self.analyze_stmt(stmt),
                ModuleItem::Import(_) => Ok(()),
                ModuleItem::Export(_) => Ok(()),
            };
            if let Err(e) = res {
                self.errors.push(e);
            }
        }
        if let Some(first) = self.errors.first().cloned() {
            return Err(first);
        }
        Ok(())
    }

    pub(super) fn extract_const_type_alias(&self, init: &Expr) -> Option<Type> {
        match init {
            Expr::TypeVal { ty, .. } => Some((**ty).clone()),
            Expr::Zig(z) => {
                let trimmed = z.code.trim();
                let fn_part = trimmed
                    .strip_prefix("*const")
                    .or_else(|| trimmed.strip_prefix('*'))
                    .map(str::trim_start)
                    .unwrap_or(trimmed);
                if fn_part.starts_with("fn ") || fn_part.starts_with("fn(") {
                    let mut sub_parser = crate::parser::Parser::new(fn_part);
                    if let Ok(target_ty) = sub_parser.parse_fn_type_sig(false) {
                        if sub_parser.peek().is_none() {
                            return Some(target_ty);
                        }
                    }
                }
                None
            }
            Expr::Ident(id) => match id.sym.as_str() {
                "u8" => Some(Type::U8),
                "i8" => Some(Type::I8),
                "u16" => Some(Type::U16),
                "i16" => Some(Type::I16),
                "u32" => Some(Type::U32),
                "i32" => Some(Type::I32),
                "u64" => Some(Type::U64),
                "i64" => Some(Type::I64),
                "u128" => Some(Type::U128),
                "i128" => Some(Type::I128),
                "usize" => Some(Type::USize),
                "isize" => Some(Type::ISize),
                "f32" => Some(Type::F32),
                "f64" => Some(Type::F64),
                "bool" => Some(Type::Bool),
                "string" => Some(Type::String),
                "void" => Some(Type::Void),
                "cstr" => Some(Type::CStr),
                _ => {
                    if let Some(existing) = self.type_aliases.get(&id.sym) {
                        Some(existing.clone())
                    } else if self.classes.contains_key(&id.sym) {
                        Some(Type::Ref(id.clone()))
                    } else {
                        None
                    }
                }
            },
            _ => None,
        }
    }

    pub fn register_imported_decl(&mut self, decl: &Decl) {
        match decl {
            Decl::Class(c) => {
                self.classes.insert(c.ident.sym.clone(), c.clone());
                self.scopes[0].insert(c.ident.sym.clone(), SymbolKind::Class(c.clone()));
            }
            Decl::Trait(t) => {
                self.traits.insert(t.ident.sym.clone(), t.clone());
                self.scopes[0].insert(t.ident.sym.clone(), SymbolKind::Trait(t.clone()));
            }
            Decl::Enum(e) => {
                self.scopes[0].insert(e.ident.sym.clone(), SymbolKind::Enum(e.clone()));
            }
            Decl::Func(f) => {
                self.functions.insert(f.ident.sym.clone(), f.clone());
                let params = f.params.iter().map(|p| p.ty.clone()).collect();
                self.scopes[0].insert(
                    f.ident.sym.clone(),
                    SymbolKind::Func {
                        params,
                        ret: f.return_type.clone(),
                        is_async: f.is_async,
                        is_unsafe: f.is_unsafe,
                    },
                );
            }
            Decl::TypeAlias(ta) => {
                self.type_aliases
                    .insert(ta.ident.sym.clone(), ta.target_ty.clone());
                self.scopes[0]
                    .entry(ta.ident.sym.clone())
                    .or_insert(SymbolKind::Var {
                        ty: Type::Any,
                        kind: VarDeclKind::Const,
                    });
            }
            Decl::Dec(d) => {
                self.dec_defs.insert(d.ident.sym.clone(), d.clone());
                self.scopes[0].insert(
                    d.ident.sym.clone(),
                    SymbolKind::Func {
                        params: d.params.iter().map(|p| p.ty.clone()).collect(),
                        ret: d.return_type.clone(),
                        is_async: false,
                        is_unsafe: false,
                    },
                );
            }
            Decl::Macro(m) => {
                self.macro_defs.insert(m.ident.sym.clone(), m.clone());
            }
            Decl::Meta(m) => {
                let _ = self.register_meta_def(m);
            }
            _ => {}
        }
    }

    pub fn register_imported_var(&mut self, v: &VarDecl) {
        if let Pattern::Ident(id) = &v.pat {
            self.scopes[0].insert(
                id.sym.clone(),
                SymbolKind::Var {
                    ty: v.ty.clone().unwrap_or(Type::Any),
                    kind: v.kind.clone(),
                },
            );
        }
    }
}

pub(super) fn inner_span(expr: &Expr) -> Span {
    match expr {
        Expr::Ident(i) => i.span,
        Expr::Lit(_) => Span { start: 0, end: 0 },
        Expr::Bin(b) => b.span,
        Expr::ReflectType { span, .. } | Expr::ReflectOf { span, .. } => *span,
        Expr::PipePlaceholder(span) => *span,
        Expr::Range { span, .. } => *span,
        Expr::Template(t) => t.span,
        _ => Span { start: 0, end: 0 },
    }
}

#[cfg(test)]
mod strict_raii_tests {
    use super::*;
    use crate::parser::Parser as CPParser;

    fn analyze_with_strict_raii(code: &str, strict_raii: bool) -> Vec<Diagnostic> {
        let mut parser = CPParser::new(code);
        let (mut module, mut diags) = parser.parse_module_with_recovery();
        let mut analyzer = Analyzer::new();
        analyzer.strict_raii = strict_raii;
        let _ = analyzer.analyze_module(&mut module);
        diags.extend(analyzer.get_diagnostics());
        diags
    }

    #[test]
    fn safe_manual_alloc_free_triggers_e0230() {
        let code = r#"
fn leak_prone(alloc: Allocator, s: string) {
    const dup = alloc.dupe(u8, s);
    alloc.free(dup);
    const buf = std.heap.page_allocator.alloc(u8, 16);
    std.heap.page_allocator.free(buf);
}
"#;
        let diags = analyze_with_strict_raii(code, true);
        let e0230: Vec<_> = diags.iter().filter(|d| d.code == "E0230").collect();
        assert_eq!(
            e0230.len(),
            4,
            "expected 4 E0230 diagnostics, got: {:?}",
            diags
        );
        assert!(e0230[0]
            .cause
            .as_deref()
            .unwrap_or("")
            .contains("memory leaks"));
        assert!(e0230[0]
            .help
            .as_deref()
            .unwrap_or("")
            .contains("OwnedBytes"));
        assert!(e0230[0]
            .suggestion
            .as_deref()
            .unwrap_or("")
            .contains("unsafe { ... }"));
    }

    #[test]
    fn safe_unmanaged_zig_container_triggers_e0231() {
        let code = r#"
fn bad_containers() {
    let a = std.ArrayListUnmanaged(u8);
    let b: std.ArrayList(u8) = a;
    let c = std.StringHashMapUnmanaged(i32);
    let d = std.AutoHashMapUnmanaged(i32, i32);
    let e = std.ArrayHashMapUnmanaged(i32, i32);
}
"#;
        let diags = analyze_with_strict_raii(code, true);
        let e0231: Vec<_> = diags.iter().filter(|d| d.code == "E0231").collect();
        assert_eq!(
            e0231.len(),
            5,
            "expected 5 E0231 diagnostics, got: {:?}",
            diags
        );
        assert!(e0231[0]
            .help
            .as_deref()
            .unwrap_or("")
            .contains("ManagedVec<T>"));
        assert!(e0231[0]
            .suggestion
            .as_deref()
            .unwrap_or("")
            .contains("unsafe { ... }"));
    }

    #[test]
    fn unsafe_block_and_unsafe_fn_bypass_e0230_and_e0231() {
        let code = r#"
fn wrapped(alloc: Allocator, s: string) {
    unsafe {
        const dup = alloc.dupe(u8, s);
        alloc.free(dup);
        let a = std.ArrayListUnmanaged(u8);
    }
}

unsafe fn low_level(gpa: Allocator) {
    const p = gpa.create(i32);
    gpa.destroy(p);
    let m = std.AutoHashMapUnmanaged(i32, i32);
}
"#;
        let diags = analyze_with_strict_raii(code, true);
        let raii_errs: Vec<_> = diags
            .iter()
            .filter(|d| d.code == "E0230" || d.code == "E0231")
            .collect();
        assert!(
            raii_errs.is_empty(),
            "expected 0 E0230/E0231 errors inside unsafe, got: {:?}",
            raii_errs
        );
    }

    #[test]
    fn default_mode_backward_compatible() {
        let code = r#"
fn legacy(alloc: Allocator, s: string) {
    const dup = alloc.dupe(u8, s);
    alloc.free(dup);
    let a = std.ArrayListUnmanaged(u8);
}
"#;
        let diags = analyze_with_strict_raii(code, false);
        let raii_errs: Vec<_> = diags
            .iter()
            .filter(|d| d.code == "E0230" || d.code == "E0231")
            .collect();
        assert!(
            raii_errs.is_empty(),
            "expected 0 E0230/E0231 errors when strict_raii=false, got: {:?}",
            raii_errs
        );
    }

    #[test]
    fn typed_allocator_and_struct_field_container_detected() {
        let code = r#"
struct Holder {
    items: std.ArrayListUnmanaged(u8),
}

fn custom_alloc(my_mem: Allocator, s: string) {
    const z = my_mem.dupeZ(u8, s);
    const p = my_mem.create(i32);
    my_mem.destroy(p);
    const r = my_mem.realloc(z, 32);
}
"#;
        let diags = analyze_with_strict_raii(code, true);
        let e0230: Vec<_> = diags.iter().filter(|d| d.code == "E0230").collect();
        let e0231: Vec<_> = diags.iter().filter(|d| d.code == "E0231").collect();
        assert_eq!(
            e0230.len(),
            4,
            "expected 4 E0230 diagnostics, got: {:?}",
            diags
        );
        assert_eq!(
            e0231.len(),
            1,
            "expected 1 E0231 diagnostic, got: {:?}",
            diags
        );
    }

    #[test]
    fn empty_slice_literal_coerces_to_const_and_mut_slices() {
        let code = r#"
fn empty_slices() {
    let s: []const u8 = &.{};
    const c: []const u8 = &.{};
    let m: []u8 = &.{};
    let ints: []const i32 = &.{};
    let str_empty: string = &.{};
    * = s;
    * = c;
    * = m;
    * = ints;
    * = str_empty;
}
"#;
        let diags = analyze_with_strict_raii(code, false);
        assert!(
            diags.is_empty(),
            "expected 0 diagnostics for empty slice literal `&.{{}}` coercion, got: {:?}",
            diags
        );
    }
}
