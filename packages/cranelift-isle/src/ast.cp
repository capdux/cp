// Abstract syntax tree (AST) created from parsed ISLE.
// Ported from `crates.io/cranelift-isle@0.138.1/src/ast.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";

import { Pos } from "./files.cp";
import { logTrace } from "./log.cp";

/// An identifier -- a variable, term symbol, or type.
pub struct Ident {
    pub name: []u8 = "",
    pub pos: Pos = Pos.defaultPos();

    /// Construct a new owned `Ident`.
    pub static fn init(alloc: std.mem.Allocator, name: []const u8, pos: Pos): !Ident {
        return Ident {
            name: try unsafe { alloc.dupe(u8, name) },
            pos: pos,
        };
    }

    /// Free owned string memory.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) {
            unsafe { alloc.free(_.name); }
            _.name = "";
        }
    }

    /// Clone this `Ident`.
    pub fn clone(alloc: std.mem.Allocator): !Ident {
        return Ident.init(alloc, _.name, _.pos);
    }

    /// Check equality of identifier text and position.
    pub fn eql(other: Ident): bool {
        return std.mem.eql(u8, _.name, other.name) and _.pos.eql(other.pos);
    }

    /// Check equality of identifier text only.
    pub fn eqlName(other: []const u8): bool {
        return std.mem.eql(u8, _.name, other);
    }
}

/// Pragmas parsed with the `(pragma <ident>)` syntax.
pub enum PragmaKind {
    None,
}

pub struct Pragma {
    pub kind: PragmaKind = PragmaKind.None;
}

/// One named field of a struct or enum variant.
pub struct StructField {
    pub name: Ident = Ident {},
    pub ty: Ident = Ident {},
    pub pos: Pos = Pos.defaultPos();

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.name.deinit(alloc);
        _.ty.deinit(alloc);
    }
}

/// A list of named fields of a struct.
pub struct StructFields {
    pub fields: ManagedVec<StructField> = ManagedVec<StructField>.init(std.heap.page_allocator);
    pub pos: Pos = Pos.defaultPos();

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.fields.items.len) {
            _.fields.items[i].deinit(alloc);
            i += 1;
        }
        _.fields.deinit();
    }
}

/// One unnamed field of a tuple.
pub struct TupleField {
    pub index: usize = 0;
    pub ty: Ident = Ident {},
    pub pos: Pos = Pos.defaultPos();

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.ty.deinit(alloc);
    }
}

/// A list of unnamed fields of a tuple.
pub struct TupleFields {
    pub fields: ManagedVec<TupleField> = ManagedVec<TupleField>.init(std.heap.page_allocator);
    pub pos: Pos = Pos.defaultPos();

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.fields.items.len) {
            _.fields.items[i].deinit(alloc);
            i += 1;
        }
        _.fields.deinit();
    }
}

/// Discriminant for `Fields`.
pub enum FieldsKind {
    Unit,
    Struct,
    Tuple,
}

/// The fields of a struct or enum variant, formatted as a unit, struct, or tuple.
pub struct Fields {
    pub kind: FieldsKind = FieldsKind.Unit;
    pub struct_fields: StructFields = StructFields {},
    pub tuple_fields: TupleFields = TupleFields {},

    pub static fn unit(): Fields {
        return Fields { kind: FieldsKind.Unit };
    }

    pub static fn fromStruct(sf: StructFields): Fields {
        return Fields {
            kind: FieldsKind.Struct,
            struct_fields: sf,
        };
    }

    pub static fn fromTuple(tf: TupleFields): Fields {
        return Fields {
            kind: FieldsKind.Tuple,
            tuple_fields: tf,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.kind) {
            .Unit => {},
            .Struct => _.struct_fields.deinit(alloc),
            .Tuple => _.tuple_fields.deinit(alloc),
        }
    }
}

/// One variant of an enum type.
pub struct Variant {
    pub name: Ident = Ident {},
    pub fields: Fields = Fields {},
    pub pos: Pos = Pos.defaultPos();

    /// Format the qualified variant name `EnumName.VariantName`.
    pub static fn fullName(alloc: std.mem.Allocator, enum_name: Ident, variant_name: Ident): !Ident {
        const full = try std.fmt.allocPrint(alloc, "{s}.{s}", .{ enum_name.name, variant_name.name });
        return Ident {
            name: full,
            pos: variant_name.pos,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.name.deinit(alloc);
        _.fields.deinit(alloc);
    }
}

/// Discriminant for `TypeValue`.
pub enum TypeValueKind {
    Primitive,
    Enum,
    Struct,
}

/// The actual type-value: a primitive, an enum with variants, or a struct.
pub struct TypeValue {
    pub kind: TypeValueKind = TypeValueKind.Primitive;
    pub primitive_ident: Ident = Ident {},
    pub variants: ManagedVec<Variant> = ManagedVec<Variant>.init(std.heap.page_allocator);
    pub struct_fields: Fields = Fields {},
    pub pos: Pos = Pos.defaultPos();

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.kind) {
            .Primitive => _.primitive_ident.deinit(alloc),
            .Enum => {
                let i: usize = 0;
                while (i < _.variants.items.len) {
                    _.variants.items[i].deinit(alloc);
                    i += 1;
                }
                _.variants.deinit();
            },
            .Struct => _.struct_fields.deinit(alloc),
        }
    }
}

/// A declaration of a type.
pub struct Type {
    pub name: Ident = Ident {},
    pub is_extern: bool = false;
    pub is_nodebug: bool = false;
    pub ty: TypeValue = TypeValue {},
    pub pos: Pos = Pos.defaultPos();

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.name.deinit(alloc);
        _.ty.deinit(alloc);
    }
}

/// A declaration of a term with its argument and return types.
pub struct Decl {
    pub term: Ident = Ident {},
    pub arg_tys: ManagedVec<Ident> = ManagedVec<Ident>.init(std.heap.page_allocator);
    pub ret_ty: Ident = Ident {},
    /// Whether this term's constructor is pure.
    pub pure: bool = false;
    /// Whether this term can exist with multiplicity (returns multiple values / matches multiple times).
    pub multi: bool = false;
    /// Whether this term's constructor can fail to match.
    pub partial: bool = false;
    /// Whether this term is permitted to be recursive.
    pub rec: bool = false;
    pub pos: Pos = Pos.defaultPos();

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.term.deinit(alloc);
        let i: usize = 0;
        while (i < _.arg_tys.items.len) {
            _.arg_tys.items[i].deinit(alloc);
            i += 1;
        }
        _.arg_tys.deinit();
        _.ret_ty.deinit(alloc);
    }
}

/// Object an attribute applies to.
pub enum AttrTargetKind {
    Term,
    Rule,
}

pub struct AttrTarget {
    pub kind: AttrTargetKind = AttrTargetKind.Term;
    pub ident: Ident = Ident {},

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.ident.deinit(alloc);
    }
}

/// A kind of attribute that can be applied to a term declaration or rule.
pub enum AttrKindTag {
    Chain,
    Priority,
    Tag,
}

pub struct AttrKind {
    pub tag: AttrKindTag = AttrKindTag.Chain;
    pub tag_ident: Ident = Ident {},

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.tag == .Tag) {
            _.tag_ident.deinit(alloc);
        }
    }
}

/// An attribute applied to a declaration.
pub struct Attr {
    pub target: AttrTarget = AttrTarget {},
    pub kinds: ManagedVec<AttrKind> = ManagedVec<AttrKind>.init(std.heap.page_allocator);
    pub pos: Pos = Pos.defaultPos();

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.target.deinit(alloc);
        let i: usize = 0;
        while (i < _.kinds.items.len) {
            _.kinds.items[i].deinit(alloc);
            i += 1;
        }
        _.kinds.deinit();
    }
}

/// How a lane map combines the body's results over the lanes.
pub enum Lanes {
    /// `lanemap`: concatenate, lane 0 in the low bits.
    Map,
    /// `all_lanes`: conjoin booleans.
    All,
    /// `any_lanes`: disjoin booleans.
    Any,
}

/// An operation used to specify term semantics, similar to SMT-LIB syntax.
pub enum SpecOp {
    // Boolean operations
    Eq,
    And,
    Or,
    Not,
    Imp,
    // Integer arithmetic operations
    Add,
    Sub,
    Mul,
    // Integer comparisons
    Lt,
    Lte,
    Gt,
    Gte,
    // Bitwise bitvector operations
    BVNot,
    BVAnd,
    BVOr,
    BVXor,
    // Bitvector arithmetic operations
    BVNeg,
    BVAdd,
    BVSub,
    BVMul,
    BVUdiv,
    BVUrem,
    BVSdiv,
    BVSrem,
    BVShl,
    BVLshr,
    BVAshr,
    // Bitvector comparison operations
    BVUle,
    BVUlt,
    BVUgt,
    BVUge,
    BVSlt,
    BVSle,
    BVSgt,
    BVSge,
    // Bitvector overflow checks
    BVSaddo,
    // Desugared bitvector arithmetic operations
    Rotr,
    Rotl,
    Extract,
    ZeroExt,
    SignExt,
    Concat,
    Replicate,
    // Floating point (IEEE 754-2008)
    FPEq,
    FPNe,
    FPLt,
    FPGt,
    FPLe,
    FPGe,
    FPPositiveInfinity,
    FPNegativeInfinity,
    FPPositiveZero,
    FPNegativeZero,
    FPNaN,
    FPAdd,
    FPSub,
    FPMul,
    FPDiv,
    FPMin,
    FPMax,
    FPNeg,
    FPCeil,
    FPFloor,
    FPSqrt,
    FPTrunc,
    FPNearest,
    FPIsZero,
    FPIsInfinite,
    FPIsNaN,
    FPIsNegative,
    FPIsPositive,
    // Custom encodings
    Popcnt,
    Clz,
    Cls,
    Rev,
    // Conversion operations
    ConvTo,
    Int2BV,
    BV2Nat,
    ToFP,
    ToFPUnsigned,
    ToFPFromFP,
    FPToUBV,
    FPToSBV,
    WidthOf,
    LanesOf,
    // Control operations
    If,
    Switch,
}

/// Discriminant for `ModelType`.
pub enum ModelTypeKind {
    Unspecified,
    Auto,
    Int,
    Bool,
    Unit,
    BitVec,
    BitVecOneOf,
    BitVecLanes,
    Struct,
    Named,
}

/// A field in a structured `ModelType`.
pub struct ModelField {
    pub name: Ident = Ident {},
    pub ty: (*ModelType)? = null;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.name.deinit(alloc);
        if (t := _.ty) {
            t.deinit(alloc);
            unsafe { alloc.destroy(t); }
            _.ty = null;
        }
    }
}

/// A model of an SMT-LIB type.
pub struct ModelType {
    pub kind: ModelTypeKind = ModelTypeKind.Unspecified;
    pub bv_width: usize? = null;
    pub bv_widths: ManagedVec<usize> = ManagedVec<usize>.init(std.heap.page_allocator);
    pub lane_bits: usize = 0;
    pub lanes: usize = 0;
    pub struct_fields: ManagedVec<ModelField> = ManagedVec<ModelField>.init(std.heap.page_allocator);
    pub named: Ident = Ident {},

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.kind) {
            .BitVecOneOf => _.bv_widths.deinit(),
            .Struct => {
                let i: usize = 0;
                while (i < _.struct_fields.items.len) {
                    _.struct_fields.items[i].deinit(alloc);
                    i += 1;
                }
                _.struct_fields.deinit();
            },
            .Named => _.named.deinit(alloc),
            else => {},
        }
    }
}

/// Discriminant for `SpecExpr`.
pub enum SpecExprKind {
    ConstInt,
    ConstBitVec,
    ConstBool,
    Var,
    As,
    Field,
    Discriminator,
    Op,
    Match,
    Let,
    With,
    LaneMap,
    Macro,
    Expand,
    Pair,
    Enum,
    Struct,
}

/// Name-expression binding pair used in `SpecExpr::Let` and `SpecExpr::LaneMap`.
pub struct SpecBinding {
    pub name: Ident = Ident {},
    pub expr: (*SpecExpr)? = null;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.name.deinit(alloc);
        if (e := _.expr) {
            e.deinit(alloc);
            unsafe { alloc.destroy(e); }
            _.expr = null;
        }
    }
}

/// Arm of a spec match expression.
pub struct Arm {
    pub variant: Ident = Ident {},
    pub args: ManagedVec<Ident> = ManagedVec<Ident>.init(std.heap.page_allocator);
    pub body: (*SpecExpr)? = null;
    pub pos: Pos = Pos.defaultPos();

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.variant.deinit(alloc);
        let i: usize = 0;
        while (i < _.args.items.len) {
            _.args.items[i].deinit(alloc);
            i += 1;
        }
        _.args.deinit();
        if (b := _.body) {
            b.deinit(alloc);
            unsafe { alloc.destroy(b); }
            _.body = null;
        }
    }
}

/// Field initializer in a struct constructor.
pub struct FieldInit {
    pub name: Ident = Ident {},
    pub value: (*SpecExpr)? = null;
    pub pos: Pos = Pos.defaultPos();

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.name.deinit(alloc);
        if (v := _.value) {
            v.deinit(alloc);
            unsafe { alloc.destroy(v); }
            _.value = null;
        }
    }
}

/// An expression used to specify term semantics, similar to SMT-LIB syntax.
pub struct SpecExpr {
    pub kind: SpecExprKind = SpecExprKind.ConstInt;
    pub pos: Pos = Pos.defaultPos();
    pub int_val: i128 = 0;
    pub bv_val: u128 = 0;
    pub bv_width: usize = 0;
    pub bool_val: bool = false;
    pub ident: Ident = Ident {},
    pub ident2: Ident = Ident {},
    pub op: SpecOp = SpecOp.Eq;
    pub reduce: Lanes = Lanes.Map;
    pub sub_a: (*SpecExpr)? = null;
    pub sub_b: (*SpecExpr)? = null;
    pub model_ty: (*ModelType)? = null;
    pub args: ManagedVec<SpecExpr> = ManagedVec<SpecExpr>.init(std.heap.page_allocator);
    pub arms: ManagedVec<Arm> = ManagedVec<Arm>.init(std.heap.page_allocator);
    pub bindings: ManagedVec<SpecBinding> = ManagedVec<SpecBinding>.init(std.heap.page_allocator);
    pub idents: ManagedVec<Ident> = ManagedVec<Ident>.init(std.heap.page_allocator);
    pub fields: ManagedVec<FieldInit> = ManagedVec<FieldInit>.init(std.heap.page_allocator);

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.ident.deinit(alloc);
        _.ident2.deinit(alloc);
        if (a := _.sub_a) {
            a.deinit(alloc);
            unsafe { alloc.destroy(a); }
            _.sub_a = null;
        }
        if (b := _.sub_b) {
            b.deinit(alloc);
            unsafe { alloc.destroy(b); }
            _.sub_b = null;
        }
        if (mt := _.model_ty) {
            mt.deinit(alloc);
            unsafe { alloc.destroy(mt); }
            _.model_ty = null;
        }
        let i: usize = 0;
        while (i < _.args.items.len) {
            _.args.items[i].deinit(alloc);
            i += 1;
        }
        _.args.deinit();
        i = 0;
        while (i < _.arms.items.len) {
            _.arms.items[i].deinit(alloc);
            i += 1;
        }
        _.arms.deinit();
        i = 0;
        while (i < _.bindings.items.len) {
            _.bindings.items[i].deinit(alloc);
            i += 1;
        }
        _.bindings.deinit();
        i = 0;
        while (i < _.idents.items.len) {
            _.idents.items[i].deinit(alloc);
            i += 1;
        }
        _.idents.deinit();
        i = 0;
        while (i < _.fields.items.len) {
            _.fields.items[i].deinit(alloc);
            i += 1;
        }
        _.fields.deinit();
    }
}

/// Top-level specification macro definition.
pub struct SpecMacro {
    pub name: Ident = Ident {},
    pub params: ManagedVec<Ident> = ManagedVec<Ident>.init(std.heap.page_allocator);
    pub body: SpecExpr = SpecExpr {},
    pub pos: Pos = Pos.defaultPos();

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.name.deinit(alloc);
        let i: usize = 0;
        while (i < _.params.items.len) {
            _.params.items[i].deinit(alloc);
            i += 1;
        }
        _.params.deinit();
        _.body.deinit(alloc);
    }
}

/// State modification clause.
pub struct Modifies {
    pub state: Ident = Ident {},
    pub cond: Ident? = null;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.state.deinit(alloc);
        if (_.cond != null) {
            _.cond.?.deinit(alloc);
            _.cond = null;
        }
    }
}

/// A specification of the semantics of a term.
pub struct Spec {
    pub term: Ident = Ident {},
    pub args: ManagedVec<Ident> = ManagedVec<Ident>.init(std.heap.page_allocator);
    pub provides: ManagedVec<SpecExpr> = ManagedVec<SpecExpr>.init(std.heap.page_allocator);
    pub requires: ManagedVec<SpecExpr> = ManagedVec<SpecExpr>.init(std.heap.page_allocator);
    pub matches: ManagedVec<SpecExpr> = ManagedVec<SpecExpr>.init(std.heap.page_allocator);
    pub modifies: ManagedVec<Modifies> = ManagedVec<Modifies>.init(std.heap.page_allocator);
    pub pos: Pos = Pos.defaultPos();

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.term.deinit(alloc);
        let i: usize = 0;
        while (i < _.args.items.len) {
            _.args.items[i].deinit(alloc);
            i += 1;
        }
        _.args.deinit();
        i = 0;
        while (i < _.provides.items.len) {
            _.provides.items[i].deinit(alloc);
            i += 1;
        }
        _.provides.deinit();
        i = 0;
        while (i < _.requires.items.len) {
            _.requires.items[i].deinit(alloc);
            i += 1;
        }
        _.requires.deinit();
        i = 0;
        while (i < _.matches.items.len) {
            _.matches.items[i].deinit(alloc);
            i += 1;
        }
        _.matches.deinit();
        i = 0;
        while (i < _.modifies.items.len) {
            _.modifies.items[i].deinit(alloc);
            i += 1;
        }
        _.modifies.deinit();
    }
}

/// Discriminant for `ModelValue`.
pub enum ModelValueKind {
    TypeValue,
    ConstValue,
}

/// A construct's value in SMT-LIB.
pub struct ModelValue {
    pub kind: ModelValueKind = ModelValueKind.TypeValue;
    pub ty: ModelType = ModelType {},
    pub const_expr: SpecExpr = SpecExpr {},

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.kind) {
            .TypeValue => _.ty.deinit(alloc),
            .ConstValue => _.const_expr.deinit(alloc),
        }
    }
}

/// A model of a construct into SMT-LIB (types or external constants).
pub struct Model {
    pub name: Ident = Ident {},
    pub val: ModelValue = ModelValue {},

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.name.deinit(alloc);
        _.val.deinit(alloc);
    }
}

/// Declare an element of global state accessible by verification specs.
pub struct State {
    pub name: Ident = Ident {},
    pub ty: ModelType = ModelType {},
    pub default_expr: SpecExpr = SpecExpr {},
    pub pos: Pos = Pos.defaultPos();

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.name.deinit(alloc);
        _.ty.deinit(alloc);
        _.default_expr.deinit(alloc);
    }
}

/// A verification signature with argument model types and return model type.
pub struct Signature {
    pub args: ManagedVec<ModelType> = ManagedVec<ModelType>.init(std.heap.page_allocator);
    pub ret: ModelType = ModelType {},
    pub pos: Pos = Pos.defaultPos();

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.args.items.len) {
            _.args.items[i].deinit(alloc);
            i += 1;
        }
        _.args.deinit();
        _.ret.deinit(alloc);
    }
}

/// A named form containing verification signatures.
pub struct Form {
    pub name: Ident = Ident {},
    pub signatures: ManagedVec<Signature> = ManagedVec<Signature>.init(std.heap.page_allocator);
    pub pos: Pos = Pos.defaultPos();

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.name.deinit(alloc);
        let i: usize = 0;
        while (i < _.signatures.items.len) {
            _.signatures.items[i].deinit(alloc);
            i += 1;
        }
        _.signatures.deinit();
    }
}

/// An instantiation of a term with explicit signatures or a named form.
pub struct Instantiation {
    pub term: Ident = Ident {},
    pub form: Ident? = null;
    pub signatures: ManagedVec<Signature> = ManagedVec<Signature>.init(std.heap.page_allocator);
    pub tags: ManagedVec<Ident> = ManagedVec<Ident>.init(std.heap.page_allocator);
    pub pos: Pos = Pos.defaultPos();

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.term.deinit(alloc);
        if (_.form != null) {
            _.form.?.deinit(alloc);
            _.form = null;
        }
        let i: usize = 0;
        while (i < _.signatures.items.len) {
            _.signatures.items[i].deinit(alloc);
            i += 1;
        }
        _.signatures.deinit();
        i = 0;
        while (i < _.tags.items.len) {
            _.tags.items[i].deinit(alloc);
            i += 1;
        }
        _.tags.deinit();
    }
}

/// Discriminant for `Pattern`.
pub enum PatternKind {
    Var,
    BindPattern,
    ConstBool,
    ConstInt,
    ConstPrim,
    Term,
    Wildcard,
    And,
    MacroArg,
}

/// A pattern: the left-hand side of a rule.
pub struct Pattern {
    pub kind: PatternKind = PatternKind.Wildcard;
    pub pos: Pos = Pos.defaultPos();
    pub ident: Ident = Ident {},
    pub bool_val: bool = false;
    pub int_val: i128 = 0;
    pub macro_index: usize = 0;
    pub subpat: (*Pattern)? = null;
    pub args: ManagedVec<Pattern> = ManagedVec<Pattern>.init(std.heap.page_allocator);

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.ident.deinit(alloc);
        if (sp := _.subpat) {
            sp.deinit(alloc);
            unsafe { alloc.destroy(sp); }
            _.subpat = null;
        }
        let i: usize = 0;
        while (i < _.args.items.len) {
            _.args.items[i].deinit(alloc);
            i += 1;
        }
        _.args.deinit();
    }

    /// Deep-clone this `Pattern`.
    pub fn clone(alloc: std.mem.Allocator): !Pattern {
        let out = Pattern {
            kind: _.kind,
            pos: _.pos,
            ident: if (_.ident.name.len > 0) try _.ident.clone(alloc) else Ident { pos: _.ident.pos },
            bool_val: _.bool_val,
            int_val: _.int_val,
            macro_index: _.macro_index,
        };
        errdefer out.deinit(alloc);

        if (sp := _.subpat) {
            let dup_sp = try unsafe { alloc.create(Pattern) };
            dup_sp.* = try sp.clone(alloc);
            out.subpat = dup_sp;
        }

        for (a of _.args.items) {
            if (out.args.capacity() == 0) out.args.alloc = alloc;
            try out.args.push(try a.clone(alloc));
        }

        return out;
    }

    /// Return the root term identifier if this pattern is a `Term`.
    pub fn rootTerm(*_): (*const Ident)? {
        if (_.kind == .Term) {
            return &_.ident;
        }
        return null;
    }

    /// Convert a pattern into a macro template by replacing occurrences of `macro_args` with `MacroArg`.
    pub fn makeMacroTemplate(alloc: std.mem.Allocator, macro_args: []const Ident): !Pattern {
        logTrace("make_macro_template");
        switch (_.kind) {
            .BindPattern => {
                if (sp := _.subpat) {
                    if (sp.kind == .Wildcard) {
                        let i: usize = 0;
                        while (i < macro_args.len) {
                            if (std.mem.eql(u8, macro_args[i].name, _.ident.name)) {
                                return Pattern {
                                    kind: PatternKind.MacroArg,
                                    macro_index: i,
                                    pos: _.pos,
                                };
                            }
                            i += 1;
                        }
                        return _.clone(alloc);
                    }
                    let new_sp = try unsafe { alloc.create(Pattern) };
                    errdefer { unsafe { alloc.destroy(new_sp); } }
                    new_sp.* = try sp.makeMacroTemplate(alloc, macro_args);
                    return Pattern {
                        kind: PatternKind.BindPattern,
                        ident: try _.ident.clone(alloc),
                        subpat: new_sp,
                        pos: _.pos,
                    };
                }
                return _.clone(alloc);
            },
            .Var => {
                let i: usize = 0;
                while (i < macro_args.len) {
                    if (std.mem.eql(u8, macro_args[i].name, _.ident.name)) {
                        return Pattern {
                            kind: PatternKind.MacroArg,
                            macro_index: i,
                            pos: _.pos,
                        };
                    }
                    i += 1;
                }
                return _.clone(alloc);
            },
            .And => {
                let subpats = ManagedVec<Pattern>.init(alloc);
                errdefer {
                    let j: usize = 0;
                    while (j < subpats.items.len) {
                        subpats.items[j].deinit(alloc);
                        j += 1;
                    }
                    subpats.deinit();
                }
                for (sub of _.args.items) {
                    try subpats.push(try sub.makeMacroTemplate(alloc, macro_args));
                }
                return Pattern {
                    kind: PatternKind.And,
                    args: subpats,
                    pos: _.pos,
                };
            },
            .Term => {
                let new_args = ManagedVec<Pattern>.init(alloc);
                errdefer {
                    let j: usize = 0;
                    while (j < new_args.items.len) {
                        new_args.items[j].deinit(alloc);
                        j += 1;
                    }
                    new_args.deinit();
                }
                for (arg of _.args.items) {
                    try new_args.push(try arg.makeMacroTemplate(alloc, macro_args));
                }
                return Pattern {
                    kind: PatternKind.Term,
                    ident: try _.ident.clone(alloc),
                    args: new_args,
                    pos: _.pos,
                };
            },
            .Wildcard, .ConstBool, .ConstInt, .ConstPrim => {
                return _.clone(alloc);
            },
            .MacroArg => {
                return _.clone(alloc);
            },
        }
    }

    /// Substitute `MacroArg` placeholders with concrete `macro_args` patterns.
    pub fn substMacroArgs(alloc: std.mem.Allocator, macro_args: []const Pattern): !Pattern? {
        logTrace("subst_macro_args");
        switch (_.kind) {
            .BindPattern => {
                const sp = _.subpat orelse return null;
                const sub_opt = try sp.substMacroArgs(alloc, macro_args);
                const sub_val = sub_opt orelse return null;
                let boxed = try unsafe { alloc.create(Pattern) };
                boxed.* = sub_val;
                return Pattern {
                    kind: PatternKind.BindPattern,
                    ident: try _.ident.clone(alloc),
                    subpat: boxed,
                    pos: _.pos,
                };
            },
            .And => {
                let subpats = ManagedVec<Pattern>.init(alloc);
                errdefer {
                    let j: usize = 0;
                    while (j < subpats.items.len) {
                        subpats.items[j].deinit(alloc);
                        j += 1;
                    }
                    subpats.deinit();
                }
                for (sub of _.args.items) {
                    const sub_opt = try sub.substMacroArgs(alloc, macro_args);
                    if (s := sub_opt) {
                        try subpats.push(s);
                    } else {
                        let j: usize = 0;
                        while (j < subpats.items.len) {
                            subpats.items[j].deinit(alloc);
                            j += 1;
                        }
                        subpats.deinit();
                        return null;
                    }
                }
                return Pattern {
                    kind: PatternKind.And,
                    args: subpats,
                    pos: _.pos,
                };
            },
            .Term => {
                let new_args = ManagedVec<Pattern>.init(alloc);
                errdefer {
                    let j: usize = 0;
                    while (j < new_args.items.len) {
                        new_args.items[j].deinit(alloc);
                        j += 1;
                    }
                    new_args.deinit();
                }
                for (arg of _.args.items) {
                    const arg_opt = try arg.substMacroArgs(alloc, macro_args);
                    if (a := arg_opt) {
                        try new_args.push(a);
                    } else {
                        let j: usize = 0;
                        while (j < new_args.items.len) {
                            new_args.items[j].deinit(alloc);
                            j += 1;
                        }
                        new_args.deinit();
                        return null;
                    }
                }
                return Pattern {
                    kind: PatternKind.Term,
                    ident: try _.ident.clone(alloc),
                    args: new_args,
                    pos: _.pos,
                };
            },
            .Var, .Wildcard, .ConstBool, .ConstInt, .ConstPrim => {
                return try _.clone(alloc);
            },
            .MacroArg => {
                if (_.macro_index < macro_args.len) {
                    return try macro_args[_.macro_index].clone(alloc);
                }
                return null;
            },
        }
    }
}

/// Discriminant for `Expr`.
pub enum ExprKind {
    Term,
    Var,
    ConstBool,
    ConstInt,
    ConstPrim,
    Let,
}

/// One variable locally bound in a `(let ...)` expression.
pub struct LetDef {
    pub var_ident: Ident = Ident {},
    pub ty: Ident = Ident {},
    pub val: (*Expr)? = null;
    pub pos: Pos = Pos.defaultPos();

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.var_ident.deinit(alloc);
        _.ty.deinit(alloc);
        if (v := _.val) {
            v.deinit(alloc);
            unsafe { alloc.destroy(v); }
            _.val = null;
        }
    }

    pub fn clone(alloc: std.mem.Allocator): !LetDef {
        let out = LetDef {
            var_ident: try _.var_ident.clone(alloc),
            ty: try _.ty.clone(alloc),
            pos: _.pos,
        };
        errdefer out.deinit(alloc);
        if (v := _.val) {
            let dup_v = try unsafe { alloc.create(Expr) };
            dup_v.* = try v.clone(alloc);
            out.val = dup_v;
        }
        return out;
    }
}

/// An expression: the right-hand side of a rule.
pub struct Expr {
    pub kind: ExprKind = ExprKind.Var;
    pub pos: Pos = Pos.defaultPos();
    pub ident: Ident = Ident {},
    pub bool_val: bool = false;
    pub int_val: i128 = 0;
    pub args: ManagedVec<Expr> = ManagedVec<Expr>.init(std.heap.page_allocator);
    pub defs: ManagedVec<LetDef> = ManagedVec<LetDef>.init(std.heap.page_allocator);
    pub body: (*Expr)? = null;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.ident.deinit(alloc);
        let i: usize = 0;
        while (i < _.args.items.len) {
            _.args.items[i].deinit(alloc);
            i += 1;
        }
        _.args.deinit();
        i = 0;
        while (i < _.defs.items.len) {
            _.defs.items[i].deinit(alloc);
            i += 1;
        }
        _.defs.deinit();
        if (b := _.body) {
            b.deinit(alloc);
            unsafe { alloc.destroy(b); }
            _.body = null;
        }
    }

    /// Deep-clone this `Expr`.
    pub fn clone(alloc: std.mem.Allocator): !Expr {
        let out = Expr {
            kind: _.kind,
            pos: _.pos,
            ident: if (_.ident.name.len > 0) try _.ident.clone(alloc) else Ident { pos: _.ident.pos },
            bool_val: _.bool_val,
            int_val: _.int_val,
        };
        errdefer out.deinit(alloc);
        for (a of _.args.items) {
            if (out.args.capacity() == 0) out.args.alloc = alloc;
            try out.args.push(try a.clone(alloc));
        }
        for (d of _.defs.items) {
            if (out.defs.capacity() == 0) out.defs.alloc = alloc;
            try out.defs.push(try d.clone(alloc));
        }
        if (b := _.body) {
            let dup_b = try unsafe { alloc.create(Expr) };
            dup_b.* = try b.clone(alloc);
            out.body = dup_b;
        }
        return out;
    }
}

/// An `(if-let pattern expr)` clause inside a rule.
pub struct IfLet {
    pub pattern: Pattern = Pattern {},
    pub expr: Expr = Expr {},
    pub pos: Pos = Pos.defaultPos();

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.pattern.deinit(alloc);
        _.expr.deinit(alloc);
    }
}

/// A rewrite rule `(rule [name] [prio] pattern (if-let ...)* expr)`.
pub struct Rule {
    pub pattern: Pattern = Pattern {},
    pub iflets: ManagedVec<IfLet> = ManagedVec<IfLet>.init(std.heap.page_allocator);
    pub expr: Expr = Expr {},
    pub pos: Pos = Pos.defaultPos();
    pub prio: i64? = null;
    pub name: Ident? = null;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.pattern.deinit(alloc);
        let i: usize = 0;
        while (i < _.iflets.items.len) {
            _.iflets.items[i].deinit(alloc);
            i += 1;
        }
        _.iflets.deinit();
        _.expr.deinit(alloc);
        if (_.name != null) {
            _.name.?.deinit(alloc);
            _.name = null;
        }
    }
}

/// An extractor macro: `(extractor (A x y) (B x _ y ...))`.
pub struct Extractor {
    pub term: Ident = Ident {},
    pub args: ManagedVec<Ident> = ManagedVec<Ident>.init(std.heap.page_allocator);
    pub template: Pattern = Pattern {},
    pub pos: Pos = Pos.defaultPos();

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.term.deinit(alloc);
        let i: usize = 0;
        while (i < _.args.items.len) {
            _.args.items[i].deinit(alloc);
            i += 1;
        }
        _.args.deinit();
        _.template.deinit(alloc);
    }
}

/// Discriminant for `Extern`.
pub enum ExternKind {
    Extractor,
    Constructor,
    Const,
}

/// An external binding: an extractor, constructor, or constant attached to a term or type.
pub struct Extern {
    pub kind: ExternKind = ExternKind.Constructor;
    pub term: Ident = Ident {},
    pub func: Ident = Ident {},
    pub pos: Pos = Pos.defaultPos();
    pub infallible: bool = false;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.term.deinit(alloc);
        _.func.deinit(alloc);
    }
}

/// An implicit converter `(convert inner_ty outer_ty term)`.
pub struct Converter {
    pub term: Ident = Ident {},
    pub inner_ty: Ident = Ident {},
    pub outer_ty: Ident = Ident {},
    pub pos: Pos = Pos.defaultPos();

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.term.deinit(alloc);
        _.inner_ty.deinit(alloc);
        _.outer_ty.deinit(alloc);
    }
}

/// Discriminant for top-level ISLE `Def`.
pub enum DefKind {
    Pragma,
    Type,
    Rule,
    Extractor,
    Decl,
    Attr,
    Spec,
    SpecMacro,
    Model,
    State,
    Form,
    Instantiation,
    Extern,
    Converter,
}

/// One top-level form in an ISLE file.
pub struct Def {
    pub kind: DefKind = DefKind.Pragma;
    pub pragma: Pragma = Pragma {},
    pub ty: Type = Type {},
    pub rule: Rule = Rule {},
    pub extractor: Extractor = Extractor {},
    pub decl: Decl = Decl {},
    pub attr: Attr = Attr {},
    pub spec: Spec = Spec {},
    pub spec_macro: SpecMacro = SpecMacro {},
    pub model: Model = Model {},
    pub state: State = State {},
    pub form: Form = Form {},
    pub instantiation: Instantiation = Instantiation {},
    pub ext: Extern = Extern {},
    pub converter: Converter = Converter {},

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.kind) {
            .Pragma => {},
            .Type => _.ty.deinit(alloc),
            .Rule => _.rule.deinit(alloc),
            .Extractor => _.extractor.deinit(alloc),
            .Decl => _.decl.deinit(alloc),
            .Attr => _.attr.deinit(alloc),
            .Spec => _.spec.deinit(alloc),
            .SpecMacro => _.spec_macro.deinit(alloc),
            .Model => _.model.deinit(alloc),
            .State => _.state.deinit(alloc),
            .Form => _.form.deinit(alloc),
            .Instantiation => _.instantiation.deinit(alloc),
            .Extern => _.ext.deinit(alloc),
            .Converter => _.converter.deinit(alloc),
        }
    }
}

/// Free a list of top-level AST definitions.
pub fn deinitDefs(alloc: std.mem.Allocator, defs: *ManagedVec<Def>) {
    let i: usize = 0;
    while (i < defs.items.len) {
        defs.items[i].deinit(alloc);
        i += 1;
    }
    defs.deinit();
}
