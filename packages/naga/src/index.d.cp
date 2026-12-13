// Type definitions for CP

export class NonMaxU32 {
    raw_value: u32,
    fn new(value: u32): NonMaxU32?;
    fn newUnchecked(value: u32): NonMaxU32;
    fn fromUsize(value: usize): NonMaxU32?;
    fn get(): u32;
    fn asUsize(): usize;
    fn checkedAdd(rhs: u32): NonMaxU32?;
    fn checkedSub(rhs: u32): NonMaxU32?;
    fn eql(other: NonMaxU32): bool;
    fn lessThan(other: NonMaxU32): bool;
    fn order(other: NonMaxU32): std.math.Order;
}

export class ByteRange {
    start: usize,
    end: usize,
    fn new(start: usize, end: usize): ByteRange;
    fn len(): usize;
    fn isEmpty(): bool;
    fn contains(pos: usize): bool;
    fn eql(other: ByteRange): bool;
}

export class SourceLocation {
    line_number: u32,
    line_position: u32,
    offset: u32,
    length: u32,
    fn zero(): SourceLocation;
    fn eql(other: SourceLocation): bool;
    fn formatBuf(buf: []u8): string;
}

export class Span {
    start: u32,
    end: u32,
    fn new(start: u32, end: u32): Span;
    fn fromRange(start: usize, end: usize): Span;
    fn fromByteRange(r: ByteRange): Span;
    fn until(other: Span): Span;
    fn isDefined(): bool;
    fn len(): u32;
    fn subsume(_: auto, other: Span);
    fn merged(other: Span): Span;
    fn totalSpan(spans: &[]Span): Span;
    fn toRange(): ByteRange?;
    fn slice(source: string): string;
    fn location(source: string): SourceLocation;
    fn eql(other: Span): bool;
}

export class SpanContext {
    span: Span,
    description: string,
    fn new(span: Span, description: string): SpanContext;
    fn eql(other: SpanContext): bool;
}

export fn WithSpan(comptime E: type): type;
export fn ShaderError(comptime E: type): type;
export fn replaceControlChars(allocator: std.mem.Allocator, input: string): ![]u8;
export fn getSourceLine(source: string, target_line: u32): string;
export fn formatSpannedError(allocator: std.mem.Allocator, source: string, message: string, spans: &[]SpanContext): ![]u8;
export class BadHandle {
    kind: string,
    index: usize,
    fn new(kind: string, index: usize): BadHandle;
    fn eql(other: BadHandle): bool;
    fn formatBuf(buf: []u8): string;
}

export class BadRangeError {
    kind: string,
    start: u32,
    end: u32,
    fn new(kind: string, start: u32, end: u32): BadRangeError;
    fn eql(other: BadRangeError): bool;
    fn formatBuf(buf: []u8): string;
}

export fn Handle(comptime T: type): type;
export fn Range(comptime T: type): type;
export fn RangeIter(comptime T: type): type;
export fn Arena(comptime T: type): type;
export fn UniqueArena(comptime T: type): type;
export fn HandleSet(comptime T: type): type;
export fn HandleVec(comptime T: type, comptime U: type): type;
export class OverrideRef {
    index_val: u32,
    fn fromU32(idx: u32): OverrideRef;
    fn fromUsize(idx: usize): OverrideRef;
    fn index(): usize;
    fn raw(): u32;
    fn eql(other: OverrideRef): bool;
}

export class StorageAccess {
    bits: u32,
    fn fromBits(bits: u32): StorageAccess;
    fn isEmpty(): bool;
    fn contains(other: StorageAccess): bool;
    fn intersects(other: StorageAccess): bool;
    fn unionWith(other: StorageAccess): StorageAccess;
    fn intersection(other: StorageAccess): StorageAccess;
    fn difference(other: StorageAccess): StorageAccess;
    fn eql(other: StorageAccess): bool;
}

export class MemoryDecorations {
    bits: u8,
    fn fromBits(bits: u8): MemoryDecorations;
    fn isEmpty(): bool;
    fn contains(other: MemoryDecorations): bool;
    fn unionWith(other: MemoryDecorations): MemoryDecorations;
    fn eql(other: MemoryDecorations): bool;
}

export class ResourceBinding {
    group: u32,
    binding: u32,
    fn new(group: u32, binding: u32): ResourceBinding;
    fn eql(other: ResourceBinding): bool;
    fn order(other: ResourceBinding): std.math.Order;
}

export enum AddressSpace {
    Function,
    Private,
    WorkGroup,
    Uniform,
    Storage { access: StorageAccess },
    Handle,
    Immediate,
    TaskPayload,
    RayPayload,
    IncomingRayPayload
}

export enum BuiltIn {
    PrimitiveIndex,
    Position { invariant: bool },
    ViewIndex,
    BaseInstance,
    BaseVertex,
    ClipDistances,
    CullDistance,
    InstanceIndex,
    PointSize,
    VertexIndex,
    DrawIndex,
    FragDepth,
    PointCoord,
    FrontFacing,
    Barycentric { perspective: bool },
    SampleIndex,
    SampleMask,
    GlobalInvocationId,
    LocalInvocationId,
    LocalInvocationIndex,
    WorkGroupId,
    WorkGroupSize,
    NumWorkGroups,
    NumSubgroups,
    SubgroupId,
    SubgroupSize,
    SubgroupInvocationId,
    MeshTaskSize,
    CullPrimitive,
    PointIndex,
    LineIndices,
    TriangleIndices,
    VertexCount,
    Vertices,
    PrimitiveCount,
    Primitives,
    RayInvocationId,
    NumRayInvocations,
    InstanceCustomData,
    GeometryIndex,
    WorldRayOrigin,
    WorldRayDirection,
    ObjectRayOrigin,
    ObjectRayDirection,
    RayTmin,
    RayTCurrentMax,
    ObjectToWorld,
    WorldToObject,
    HitKind,
    HitBarycentrics
}

export enum VectorSize {
    Bi = 2,
    Tri = 3,
    Quad = 4
}

export enum CooperativeSize {
    Eight = 8,
    Sixteen = 16
}

export enum CooperativeRole {
    A = 0,
    B = 1,
    C = 2
}

export enum ScalarKind {
    Sint = 0,
    Uint = 1,
    Float = 2,
    Bool = 3,
    AbstractInt = 4,
    AbstractFloat = 5
}

export class Scalar {
    kind: ScalarKind,
    width: Bytes,
    fn new(kind: ScalarKind, width: Bytes): Scalar;
    fn sint(width: Bytes): Scalar;
    fn uint(width: Bytes): Scalar;
    fn float(width: Bytes): Scalar;
    fn isAbstract(): bool;
    fn isNumeric(): bool;
    fn isInt(): bool;
    fn isFloat(): bool;
    fn bitWidth(): u32;
    fn isValidConcrete(): bool;
    fn automaticallyConvertsTo(target: Scalar): bool;
    fn eql(other: Scalar): bool;
}

export enum ArraySize {
    Constant,
    Pending,
    Dynamic
}

export enum Interpolation {
    Perspective = 0,
    Linear = 1,
    Flat = 2,
    PerVertex = 3
}

export enum Sampling {
    Center = 0,
    Centroid = 1,
    Sample = 2,
    First = 3,
    Either = 4
}

export enum Binding {
    BuiltIn,
    Location { location: u32, interpolation: Interpolation?, sampling: Sampling?, blend_src: u32?, per_primitive: bool }
}

export class StructMember {
    name: string?,
    ty: Handle(Type),
    binding: Binding?,
    offset: u32,
    fn eql(other: StructMember): bool;
}

export enum ImageDimension {
    D1 = 0,
    D2 = 1,
    D3 = 2,
    Cube = 3
}

export enum StorageFormat {
    R8Unorm = 0,
    R8Snorm = 1,
    R8Uint = 2,
    R8Sint = 3,
    R16Uint = 4,
    R16Sint = 5,
    R16Float = 6,
    Rg8Unorm = 7,
    Rg8Snorm = 8,
    Rg8Uint = 9,
    Rg8Sint = 10,
    R32Uint = 11,
    R32Sint = 12,
    R32Float = 13,
    Rg16Uint = 14,
    Rg16Sint = 15,
    Rg16Float = 16,
    Rgba8Unorm = 17,
    Rgba8Snorm = 18,
    Rgba8Uint = 19,
    Rgba8Sint = 20,
    Bgra8Unorm = 21,
    Rgb10a2Uint = 22,
    Rgb10a2Unorm = 23,
    Rg11b10Ufloat = 24,
    R64Uint = 25,
    Rg32Uint = 26,
    Rg32Sint = 27,
    Rg32Float = 28,
    Rgba16Uint = 29,
    Rgba16Sint = 30,
    Rgba16Float = 31,
    Rgba32Uint = 32,
    Rgba32Sint = 33,
    Rgba32Float = 34,
    R16Unorm = 35,
    R16Snorm = 36,
    Rg16Unorm = 37,
    Rg16Snorm = 38,
    Rgba16Unorm = 39,
    Rgba16Snorm = 40
}

export enum ImageClass {
    Sampled { kind: ScalarKind, multi: bool },
    Depth { multi: bool },
    External,
    Storage { format: StorageFormat, access: StorageAccess }
}

export enum TypeInner {
    Scalar,
    Vector { size: VectorSize, scalar: Scalar },
    Matrix { columns: VectorSize, rows: VectorSize, scalar: Scalar },
    CooperativeMatrix { columns: CooperativeSize, rows: CooperativeSize, scalar: Scalar, role: CooperativeRole },
    Atomic,
    Pointer { base: Handle(Type), space: AddressSpace },
    ValuePointer { size: VectorSize?, scalar: Scalar, space: AddressSpace },
    Array { base: Handle(Type), size: ArraySize, stride: u32 },
    Struct { members: &[]StructMember, span: u32 },
    Image { dim: ImageDimension, arrayed: bool, class: ImageClass },
    Sampler { comparison: bool },
    AccelerationStructure { vertex_return: bool },
    RayQuery { vertex_return: bool },
    HitObject,
    BindingArray { base: Handle(Type), size: ArraySize }
}

export class Type {
    name: string?,
    inner: TypeInner,
    fn unnamed(inner: TypeInner): Type;
    fn named(name: string, inner: TypeInner): Type;
    fn eql(other: Type): bool;
}

export class FunctionRef {
    index_val: u32,
    fn fromU32(idx: u32): FunctionRef;
    fn fromUsize(idx: usize): FunctionRef;
    fn index(): usize;
    fn raw(): u32;
    fn eql(other: FunctionRef): bool;
}

export enum Literal {
    F64,
    F32,
    F16,
    U16,
    I16,
    U32,
    I32,
    U64,
    I64,
    Bool,
    AbstractInt,
    AbstractFloat
}

export class Constant {
    name: string?,
    ty: Handle(Type),
    init: Handle(Expression),
    fn eql(other: Constant): bool;
}

export class Override {
    name: string?,
    id: u16?,
    ty: Handle(Type),
    init: Handle(Expression)?,
    fn toRef(handle: Handle(Override)): OverrideRef;
    fn fromRef(ov_ref: OverrideRef): Handle(Override);
}

export class GlobalVariable {
    name: string?,
    space: AddressSpace,
    binding: ResourceBinding?,
    ty: Handle(Type),
    init: Handle(Expression)?,
    memory_decorations: MemoryDecorations,
}

export class LocalVariable {
    name: string?,
    ty: Handle(Type),
    init: Handle(Expression)?,
}

export enum UnaryOperator {
    Negate = 0,
    LogicalNot = 1,
    BitwiseNot = 2
}

export enum BinaryOperator {
    Add = 0,
    Subtract = 1,
    Multiply = 2,
    Divide = 3,
    Modulo = 4,
    Equal = 5,
    NotEqual = 6,
    Less = 7,
    LessEqual = 8,
    Greater = 9,
    GreaterEqual = 10,
    And = 11,
    ExclusiveOr = 12,
    InclusiveOr = 13,
    LogicalAnd = 14,
    LogicalOr = 15,
    ShiftLeft = 16,
    ShiftRight = 17
}

export enum AtomicFunction {
    Add,
    Subtract,
    And,
    ExclusiveOr,
    InclusiveOr,
    Min,
    Max,
    Exchange { compare: Handle(Expression)? }
}

export enum DerivativeControl {
    Coarse = 0,
    Fine = 1,
    None = 2
}

export enum DerivativeAxis {
    X = 0,
    Y = 1,
    Width = 2
}

export enum RelationalFunction {
    All = 0,
    Any = 1,
    IsNan = 2,
    IsInf = 3
}

export enum MathFunction {
    Abs,
    Min,
    Max,
    Clamp,
    Saturate,
    Cos,
    Cosh,
    Sin,
    Sinh,
    Tan,
    Tanh,
    Acos,
    Asin,
    Atan,
    Atan2,
    Asinh,
    Acosh,
    Atanh,
    Radians,
    Degrees,
    Ceil,
    Floor,
    Round,
    Fract,
    Trunc,
    Modf,
    Frexp,
    Ldexp,
    Exp,
    Exp2,
    Log,
    Log2,
    Pow,
    Dot,
    Dot4I8Packed,
    Dot4U8Packed,
    Outer,
    Cross,
    Distance,
    Length,
    Normalize,
    FaceForward,
    Reflect,
    Refract,
    Sign,
    Fma,
    Mix,
    Step,
    SmoothStep,
    Sqrt,
    InverseSqrt,
    Inverse,
    Transpose,
    Determinant,
    QuantizeToF16,
    CountTrailingZeros,
    CountLeadingZeros,
    CountOneBits,
    ReverseBits,
    ExtractBits,
    InsertBits,
    FirstTrailingBit,
    FirstLeadingBit,
    Pack4x8snorm,
    Pack4x8unorm,
    Pack2x16snorm,
    Pack2x16unorm,
    Pack2x16float,
    Pack4xI8,
    Pack4xU8,
    Pack4xI8Clamp,
    Pack4xU8Clamp,
    Unpack4x8snorm,
    Unpack4x8unorm,
    Unpack2x16snorm,
    Unpack2x16unorm,
    Unpack2x16float,
    Unpack4xI8,
    Unpack4xU8
}

export enum SampleLevel {
    Auto,
    Zero,
    Exact,
    Bias,
    Gradient { x: Handle(Expression), y: Handle(Expression) }
}

export enum ImageQuery {
    Size { level: Handle(Expression)? },
    NumLevels,
    NumLayers,
    NumSamples
}

export enum SwizzleComponent {
    X = 0,
    Y = 1,
    Z = 2,
    W = 3
}

export enum Direction {
    X = 0,
    Y = 1,
    Diagonal = 2
}

export enum GatherMode {
    BroadcastFirst,
    Broadcast,
    Shuffle,
    ShuffleDown,
    ShuffleUp,
    ShuffleXor,
    QuadBroadcast,
    QuadSwap
}

export enum SubgroupOperation {
    All = 0,
    Any = 1,
    Add = 2,
    Mul = 3,
    Min = 4,
    Max = 5,
    And = 6,
    Or = 7,
    Xor = 8
}

export enum CollectiveOperation {
    Reduce = 0,
    InclusiveScan = 1,
    ExclusiveScan = 2
}

export enum BallotFindBitOrder {
    Lsb = 0,
    Msb = 1
}

export class CooperativeData {
    pointer: Handle(Expression),
    stride: Handle(Expression),
    row_major: bool,
}

export enum HitObjectQuery {
    IsEmpty = 0,
    IsHit = 1,
    IsMiss = 2,
    Intersection = 3
}

export enum Expression {
    Literal,
    Constant,
    Override,
    ZeroValue,
    Compose { ty: Handle(Type), components: &[]Handle(Expression) },
    Access { base: Handle(Expression), index: Handle(Expression) },
    AccessIndex { base: Handle(Expression), index: u32 },
    Splat { size: VectorSize, value: Handle(Expression) },
    Swizzle { size: VectorSize, vector: Handle(Expression), pattern: [4]SwizzleComponent },
    FunctionArgument,
    GlobalVariable,
    LocalVariable,
    Load { pointer: Handle(Expression) },
    ImageSample { image: Handle(Expression), sampler: Handle(Expression), gather: SwizzleComponent?, coordinate: Handle(Expression), array_index: Handle(Expression)?, offset: Handle(Expression)?, level: SampleLevel, depth_ref: Handle(Expression)?, clamp_to_edge: bool },
    ImageLoad { image: Handle(Expression), coordinate: Handle(Expression), array_index: Handle(Expression)?, sample: Handle(Expression)?, level: Handle(Expression)? },
    ImageQuery { image: Handle(Expression), query: ImageQuery },
    Unary { op: UnaryOperator, expr: Handle(Expression) },
    Binary { op: BinaryOperator, left: Handle(Expression), right: Handle(Expression) },
    Select { condition: Handle(Expression), accept: Handle(Expression), reject: Handle(Expression) },
    Derivative { axis: DerivativeAxis, ctrl: DerivativeControl, expr: Handle(Expression) },
    Relational { fun: RelationalFunction, argument: Handle(Expression) },
    Math { fun: MathFunction, arg: Handle(Expression), arg1: Handle(Expression)?, arg2: Handle(Expression)?, arg3: Handle(Expression)? },
    As { expr: Handle(Expression), target: Scalar },
    Bitcast { expr: Handle(Expression), ty: Handle(Type) },
    CallResult,
    AtomicResult { ty: Handle(Type), comparison: bool },
    WorkGroupUniformLoadResult { ty: Handle(Type) },
    ArrayLength,
    RayQueryVertexPositions { query: Handle(Expression), committed: bool },
    RayQueryProceedResult,
    RayQueryGetIntersection { query: Handle(Expression), committed: bool },
    HitObjectQuery { hit_object: Handle(Expression), query: HitObjectQuery },
    SubgroupBallotResult,
    SubgroupOperationResult { ty: Handle(Type) },
    CooperativeLoad { columns: CooperativeSize, rows: CooperativeSize, role: CooperativeRole, data: CooperativeData },
    CooperativeMultiplyAdd { a: Handle(Expression), b: Handle(Expression), c: Handle(Expression) }
}

export enum ShaderStage {
    Vertex = 0,
    Fragment = 1,
    Compute = 2,
    Task = 3,
    Mesh = 4,
    RayGeneration = 5,
    AnyHit = 6,
    ClosestHit = 7,
    Miss = 8
}

export enum ConservativeDepth {
    GreaterEqual = 0,
    LessEqual = 1,
    Unchanged = 2
}

export enum EarlyDepthTest {
    Force,
    Allow { conservative: ConservativeDepth }
}

export class Barrier {
    bits: u32,
    fn fromBits(bits: u32): Barrier;
    fn isEmpty(): bool;
    fn contains(other: Barrier): bool;
    fn unionWith(other: Barrier): Barrier;
    fn eql(other: Barrier): bool;
}

export class GlobalUse {
    bits: u8,
    fn isEmpty(): bool;
    fn contains(other: GlobalUse): bool;
    fn intersects(other: GlobalUse): bool;
    fn unionWith(other: GlobalUse): GlobalUse;
    fn insert(_: auto, other: GlobalUse);
    fn eql(other: GlobalUse): bool;
}

export enum Severity {
    Off = 0,
    Info = 1,
    Warning = 2,
    Error = 3
}

export enum StandardFilterableTriggeringRule {
    DerivativeUniformity = 0,
    SubgroupUniformity = 1
}

export enum FilterableTriggeringRule {
    Standard,
    Unknown,
    User
}

export class DiagnosticFilter {
    new_severity: Severity,
    triggering_rule: FilterableTriggeringRule,
}

export class DiagnosticFilterNode {
    inner: DiagnosticFilter,
    parent: Handle(DiagnosticFilterNode)?,
    fn search(leaf: Handle(DiagnosticFilterNode)?, arena: &Arena(DiagnosticFilterNode), rule: FilterableTriggeringRule): Severity;
}

export enum SwitchValue {
    I32,
    U32,
    Default
}

export class SwitchCase {
    value: SwitchValue,
    body: Block,
    fall_through: bool,
}

export enum RayQueryFunction {
    Initialize { acceleration_structure: Handle(Expression), descriptor: Handle(Expression) },
    Proceed { result: Handle(Expression) },
    GenerateIntersection { hit_t: Handle(Expression) },
    ConfirmIntersection,
    Terminate,
    Begin
}

export enum RayPipelineFunction {
    TraceRay { acceleration_structure: Handle(Expression), descriptor: Handle(Expression), payload: Handle(Expression) }
}

export class ReorderHint {
    hint: Handle(Expression),
    bits: Handle(Expression),
}

export enum HitObjectFunction {
    RecordEmpty,
    TraceRay { acceleration_structure: Handle(Expression), descriptor: Handle(Expression), payload: Handle(Expression) },
    ExecuteShader { payload: Handle(Expression) },
    ReorderThread { hint: ReorderHint? }
}

export class Block {
    body: std.ArrayListUnmanaged(Statement),
    span_info: std.ArrayListUnmanaged(Span),
    fn init(): Block;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn len(): usize;
    fn isEmpty(): bool;
    fn push(_: auto, allocator: std.mem.Allocator, stmt: Statement, span: Span): !void;
    fn slice(): &[]Statement;
    fn sliceMut(_: auto): []Statement;
    fn getSpan(idx: usize): Span;
    fn clear(_: auto);
}

export enum Statement {
    Emit,
    Block,
    If { condition: Handle(Expression), accept: Block, reject: Block },
    Switch { selector: Handle(Expression), cases: std.ArrayListUnmanaged(SwitchCase) },
    Loop { body: Block, continuing: Block, break_if: Handle(Expression)? },
    Break,
    Continue,
    Return { value: Handle(Expression)? },
    Kill,
    ControlBarrier,
    MemoryBarrier,
    Store { pointer: Handle(Expression), value: Handle(Expression) },
    ImageStore { image: Handle(Expression), coordinate: Handle(Expression), array_index: Handle(Expression)?, value: Handle(Expression) },
    Atomic { pointer: Handle(Expression), fun: AtomicFunction, value: Handle(Expression), result: Handle(Expression)? },
    ImageAtomic { image: Handle(Expression), coordinate: Handle(Expression), array_index: Handle(Expression)?, fun: AtomicFunction, value: Handle(Expression) },
    WorkGroupUniformLoad { pointer: Handle(Expression), result: Handle(Expression) },
    Call { function: Handle(Function), arguments: std.ArrayListUnmanaged(Handle(Expression)), result: Handle(Expression)? },
    RayQuery { query: Handle(Expression), fun: RayQueryFunction },
    RayPipelineFunction,
    HitObject { hit_object: Handle(Expression), fun: HitObjectFunction },
    SubgroupBallot { result: Handle(Expression), predicate: Handle(Expression)? },
    SubgroupGather { mode: GatherMode, argument: Handle(Expression), result: Handle(Expression) },
    SubgroupCollectiveOperation { op: SubgroupOperation, collective_op: CollectiveOperation, argument: Handle(Expression), result: Handle(Expression) },
    SubgroupBallotFindBit { order: BallotFindBitOrder, argument: Handle(Expression), result: Handle(Expression) },
    CooperativeStore { target: Handle(Expression), data: CooperativeData },
    DebugPrintf { format: string, arguments: std.ArrayListUnmanaged(Handle(Expression)) }
}

export class NamedExpressionEntry {
    handle: Handle(Expression),
    name: string,
}

export class NamedExpressions {
    entries: std.ArrayListUnmanaged(NamedExpressionEntry),
    fn init(): NamedExpressions;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn insert(_: auto, allocator: std.mem.Allocator, handle: Handle(Expression), name: string): !void;
    fn get(handle: Handle(Expression)): string?;
    fn remove(_: auto, handle: Handle(Expression)): string?;
    fn len(): usize;
    fn isEmpty(): bool;
    fn clear(_: auto);
}

export class FunctionArgument {
    name: string?,
    ty: Handle(Type),
    binding: Binding?,
}

export class FunctionResult {
    ty: Handle(Type),
    binding: Binding?,
}

export class Function {
    name: string?,
    arguments: std.ArrayListUnmanaged(FunctionArgument),
    result: FunctionResult?,
    local_variables: Arena(LocalVariable),
    expressions: Arena(Expression),
    named_expressions: NamedExpressions,
    body: Block,
    diagnostic_filter_leaf: Handle(DiagnosticFilterNode)?,
    fn init(): Function;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn toRef(handle: Handle(Function)): FunctionRef;
    fn fromRef(fref: FunctionRef): Handle(Function);
}

export enum MeshOutputTopology {
    Points = 0,
    Lines = 1,
    Triangles = 2
}

export class MeshStageInfo {
    topology: MeshOutputTopology,
    max_vertices: u32,
    max_vertices_override: Handle(Expression)?,
    max_primitives: u32,
    max_primitives_override: Handle(Expression)?,
    vertex_output_type: Handle(Type),
    primitive_output_type: Handle(Type),
    output_variable: Handle(GlobalVariable),
}

export class EntryPoint {
    name: string,
    stage: ShaderStage,
    early_depth_test: EarlyDepthTest?,
    workgroup_size: [3]u32,
    workgroup_size_overrides: [3]Handle(Expression)??,
    function: Function,
    mesh_info: MeshStageInfo?,
    task_payload: Handle(GlobalVariable)?,
    incoming_ray_payload: Handle(GlobalVariable)?,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export enum PredeclaredType {
    AtomicCompareExchangeWeakResult,
    ModfResult { size: VectorSize?, scalar: Scalar },
    FrexpResult { size: VectorSize?, scalar: Scalar }
}

export class PredeclaredTypeEntry {
    key: PredeclaredType,
    handle: Handle(Type),
}

export enum RayQueryIntersection {
    None = 0,
    Triangle = 1,
    Generated = 2,
    Aabb = 3
}

export class SpecialTypes {
    ray_desc: Handle(Type)?,
    ray_intersection: Handle(Type)?,
    ray_vertex_return: Handle(Type)?,
    external_texture_params: Handle(Type)?,
    external_texture_transfer_function: Handle(Type)?,
    predeclared_types: std.ArrayListUnmanaged(PredeclaredTypeEntry),
    fn init(): SpecialTypes;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn getPredeclared(key: PredeclaredType): Handle(Type)?;
    fn putPredeclared(_: auto, allocator: std.mem.Allocator, key: PredeclaredType, handle: Handle(Type)): !void;
}

export class Module {
    types: UniqueArena(Type),
    special_types: SpecialTypes,
    constants: Arena(Constant),
    overrides: Arena(Override),
    global_variables: Arena(GlobalVariable),
    global_expressions: Arena(Expression),
    functions: Arena(Function),
    entry_points: std.ArrayListUnmanaged(EntryPoint),
    diagnostic_filters: Arena(DiagnosticFilterNode),
    diagnostic_filter_leaf: Handle(DiagnosticFilterNode)?,
    fn init(): Module;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn generatePredeclaredType(_: auto, allocator: std.mem.Allocator, special: PredeclaredType): !Handle(Type);
    fn findEntryPoint(name: string, stage: ShaderStage?): usize?;
}

export fn scalarToWgsl(scalar: Scalar): string;
export fn vectorSizeToWgsl(size: VectorSize): string;
export fn vectorSizeStr(size: VectorSize): string;
export fn addressSpaceToWgsl(space: AddressSpace): string;
export fn storageAccessToWgsl(access: StorageAccess): string;
export fn interpolationToWgsl(interp: Interpolation): string;
export fn samplingToWgsl(samp: Sampling): string;
export fn storageFormatToWgsl(fmt: StorageFormat): string;
export fn builtInToWgsl(b: BuiltIn): string;
export fn mathFunctionToWgsl(fun: MathFunction): string;
export fn relationalFunctionToWgsl(fun: RelationalFunction): string;
export fn unaryOpToWgsl(op: UnaryOperator): string;
export fn binaryOpToWgsl(op: BinaryOperator): string;
export fn imageDimensionToWgsl(dim: ImageDimension): string;
export fn predeclaredTypeName(ty: PredeclaredType): string;
export fn formatTypeInnerWgsl(allocator: std.mem.Allocator, inner: TypeInner, types: &UniqueArena(Type)): ![]u8;
export fn writeTypeInnerWgsl(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), inner: TypeInner, types: &UniqueArena(Type)): !void;
export fn writeTypeHandleWgsl(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), handle: Handle(Type), types: &UniqueArena(Type)): !void;
export fn formatLiteralWgsl(allocator: std.mem.Allocator, lit: Literal): ![]u8;
export fn shaderStageName(stage: ShaderStage): string;
export fn binarySearchKeyword(sorted: &[]string, needle: string): bool;
export fn eqlIgnoreAsciiCase(a: string, b: string): bool;
export fn containsIgnoreAsciiCase(table: &[]string, needle: string): bool;
export class KeywordSet {
    sorted_static: &[]string,
    extra: std.ArrayListUnmanaged(string),
    fn empty(): KeywordSet;
    fn fromSorted(sorted: &[]string): KeywordSet;
    fn wgsl(): KeywordSet;
    fn glsl(): KeywordSet;
    fn hlsl(): KeywordSet;
    fn msl(): KeywordSet;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn insert(_: auto, allocator: std.mem.Allocator, kw: string): !void;
    fn extend(_: auto, allocator: std.mem.Allocator, kws: &[]string): !void;
    fn contains(identifier: string): bool;
    fn len(): usize;
}

export class CaseInsensitiveKeywordSet {
    static_table: &[]string,
    extra: std.ArrayListUnmanaged(string),
    fn empty(): CaseInsensitiveKeywordSet;
    fn fromSlice(table: &[]string): CaseInsensitiveKeywordSet;
    fn hlsl(): CaseInsensitiveKeywordSet;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn insert(_: auto, allocator: std.mem.Allocator, kw: string): !void;
    fn contains(identifier: string): bool;
    fn len(): usize;
}

export fn isWgslReserved(ident: string): bool;
export fn isGlslReserved(ident: string): bool;
export fn isHlslReserved(ident: string): bool;
export fn isHlslReservedCaseInsensitive(ident: string): bool;
export fn isMslReserved(ident: string): bool;
export enum KeepUnused {
    No = 0,
    Yes = 1
}

export fn HandleMap(comptime T: type): type;
export class ModuleMap {
    types: HandleMap(Type),
    constants: HandleMap(Constant),
    overrides: HandleMap(Override),
    globals: HandleMap(GlobalVariable),
    global_expressions: HandleMap(Expression),
    functions: HandleMap(Function),
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn adjustType(ty: &mut Handle(Type));
    fn adjustGlobal(g: &mut Handle(GlobalVariable));
    fn adjustGlobalExpr(e: &mut Handle(Expression));
    fn adjustFunction(f: &mut Handle(Function));
}

export fn compact(allocator: std.mem.Allocator, module: &mut Module, keep_unused: KeepUnused): !void;
export class CompactBitSet {
    words: std.ArrayListUnmanaged(u64),
    bit_len: usize,
    fn init(): CompactBitSet;
    fn initCapacity(allocator: std.mem.Allocator, count: usize): !CompactBitSet;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clear(_: auto);
    fn ensureCapacity(_: auto, allocator: std.mem.Allocator, count: usize): !void;
    fn insert(_: auto, allocator: std.mem.Allocator, index: u32): !bool;
    fn insertFixed(_: auto, index: u32): bool;
    fn remove(_: auto, index: u32): bool;
    fn contains(index: u32): bool;
    fn countOnes(): usize;
    fn isEmpty(): bool;
    fn popHighest(_: auto): u32?;
    fn popLowest(_: auto): u32?;
    fn unionWith(_: auto, allocator: std.mem.Allocator, other: &CompactBitSet): !void;
    fn intersectWith(_: auto, other: &CompactBitSet);
    fn markAll(_: auto);
}

export class CompactIndexMap {
    mapping: std.ArrayListUnmanaged(u32),
    kept_count: u32,
    fn init(): CompactIndexMap;
    fn fromBitSet(allocator: std.mem.Allocator, set: &CompactBitSet, total_len: usize): !CompactIndexMap;
    fn identity(allocator: std.mem.Allocator, total_len: usize): !CompactIndexMap;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn tryAdjust(old_index: u32): u32?;
    fn adjustInPlace(old_index: &mut u32): bool;
    fn isUsed(old_index: u32): bool;
    fn removedCount(): usize;
    fn adjustRange(first: u32, last_exclusive: u32): CompactRange;
}

export class CompactRange {
    start: u32,
    end: u32,
    fn len(): u32;
    fn isEmpty(): bool;
}

export class ModuleCompactionStats {
    types_before: usize,
    types_after: usize,
    globals_before: usize,
    globals_after: usize,
    constants_before: usize,
    constants_after: usize,
    overrides_before: usize,
    overrides_after: usize,
    global_exprs_before: usize,
    global_exprs_after: usize,
    functions_before: usize,
    functions_after: usize,
    special_types_preserved: usize,
    fn zero(): ModuleCompactionStats;
    fn totalRemoved(): usize;
}

export class ModuleCompactionPlan {
    types_used: CompactBitSet,
    globals_used: CompactBitSet,
    constants_used: CompactBitSet,
    overrides_used: CompactBitSet,
    global_exprs_used: CompactBitSet,
    functions_used: CompactBitSet,
    keep_unused_all: bool,
    fn init(allocator: std.mem.Allocator, num_types: usize, num_globals: usize, num_constants: usize, num_overrides: usize, num_global_exprs: usize, num_functions: usize, keep_unused_all: bool): !ModuleCompactionPlan;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn markType(_: auto, allocator: std.mem.Allocator, ty_idx: u32): !bool;
    fn markGlobal(_: auto, allocator: std.mem.Allocator, gv_idx: u32): !bool;
    fn markConstant(_: auto, allocator: std.mem.Allocator, c_idx: u32): !bool;
    fn markOverride(_: auto, allocator: std.mem.Allocator, ov_idx: u32): !bool;
    fn markGlobalExpr(_: auto, allocator: std.mem.Allocator, expr_idx: u32): !bool;
    fn markFunction(_: auto, allocator: std.mem.Allocator, fn_idx: u32): !bool;
    fn computeStats(): ModuleCompactionStats;
}

export class FunctionCompactionPlan {
    exprs_used: CompactBitSet,
    locals_used: CompactBitSet,
    worklist: std.ArrayListUnmanaged(u32),
    fn init(allocator: std.mem.Allocator, num_exprs: usize, num_locals: usize): !FunctionCompactionPlan;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn markExpr(_: auto, allocator: std.mem.Allocator, expr_idx: u32): !void;
    fn markExprRange(_: auto, allocator: std.mem.Allocator, start: u32, end: u32): !void;
    fn markLocal(_: auto, allocator: std.mem.Allocator, local_idx: u32): !bool;
    fn popWorklist(_: auto): u32?;
    fn buildExprMap(allocator: std.mem.Allocator): !CompactIndexMap;
    fn buildLocalMap(allocator: std.mem.Allocator): !CompactIndexMap;
}

export enum CompactExprKind {
    Literal,
    Constant,
    Override,
    ZeroValue,
    Compose,
    Access,
    AccessIndex,
    Splat,
    Swizzle,
    FunctionArgument,
    GlobalVariable,
    LocalVariable,
    Load,
    ImageSample,
    ImageLoad,
    ImageQuery,
    Unary,
    Binary,
    Select,
    Derivative,
    Relational,
    Math,
    As,
    CallResult,
    AtomicResult,
    WorkGroupUniformLoadResult,
    ArrayLength,
    RayQueryProceedResult,
    RayQueryGetIntersection,
    SubgroupBallotResult,
    SubgroupOperationResult,
    RayQueryVertexPositions,
    CooperativeLoad,
    CooperativeMultiplyAdd
}

export class CompactExprNode {
    kind: CompactExprKind,
    ref_a: u32,
    ref_b: u32,
    ref_c: u32,
    ref_d: u32,
    type_ref: u32,
    has_ref_a: bool,
    has_ref_b: bool,
    has_ref_c: bool,
    has_ref_d: bool,
    has_type_ref: bool,
    extra_exprs_start: u32,
    extra_exprs_len: u32,
    fn empty(kind: CompactExprKind): CompactExprNode;
    fn unary(expr: u32): CompactExprNode;
    fn binary(left: u32, right: u32): CompactExprNode;
    fn selectNode(cond: u32, accept: u32, reject: u32): CompactExprNode;
    fn composeNode(ty_idx: u32, extra_start: u32, extra_len: u32): CompactExprNode;
    fn constantRef(const_idx: u32): CompactExprNode;
    fn overrideRef(ov_idx: u32): CompactExprNode;
    fn globalVarRef(gv_idx: u32): CompactExprNode;
    fn localVarRef(lv_idx: u32): CompactExprNode;
    fn zeroValueNode(ty_idx: u32): CompactExprNode;
    fn loadNode(ptr_expr: u32): CompactExprNode;
    fn accessNode(base: u32, index: u32): CompactExprNode;
    fn accessIndexNode(base: u32): CompactExprNode;
    fn callResultNode(fn_idx: u32): CompactExprNode;
}

export fn traceFunctionExpressions(allocator: std.mem.Allocator, nodes: &[]CompactExprNode, extra_pool: &[]u32, fn_plan: &mut FunctionCompactionPlan, mod_plan: &mut ModuleCompactionPlan): !void;
export fn adjustCompactExprNodes(nodes: []CompactExprNode, extra_pool: []u32, expr_map: &CompactIndexMap, local_map: &CompactIndexMap, type_map: &CompactIndexMap, global_map: &CompactIndexMap, const_map: &CompactIndexMap, override_map: &CompactIndexMap, fn_map: &CompactIndexMap): usize;
export class CompactTypeDeps {
    child_type_start: u32,
    child_type_len: u32,
    size_override_ref: u32,
    has_size_override: bool,
}

export fn closeTypeReachability(allocator: std.mem.Allocator, type_deps: &[]CompactTypeDeps, child_pool: &[]u32, plan: &mut ModuleCompactionPlan): !usize;
export class CompactEmitRange {
    start: u32,
    end: u32,
    fn isEmpty(): bool;
    fn count(): u32;
}

export fn compactEmitRange(allocator: std.mem.Allocator, old_start: u32, old_end: u32, expr_map: &CompactIndexMap, out_ranges: &mut std.ArrayListUnmanaged(CompactEmitRange)): !usize;
export class GlobalExprCompactor {
    exprs_used: CompactBitSet,
    worklist: std.ArrayListUnmanaged(u32),
    fn init(allocator: std.mem.Allocator, count: usize): !GlobalExprCompactor;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn seed(_: auto, allocator: std.mem.Allocator, expr_idx: u32): !void;
    fn trace(_: auto, allocator: std.mem.Allocator, nodes: &[]CompactExprNode, extra_pool: &[]u32, mod_plan: &mut ModuleCompactionPlan): !void;
}

export class FunctionCallEdge {
    caller: u32,
    callee: u32,
}

export fn traceReachableFunctions(allocator: std.mem.Allocator, root_callees: &[]u32, edges: &[]FunctionCallEdge, plan: &mut ModuleCompactionPlan): !usize;
export fn verifyCallGraphAcyclic(allocator: std.mem.Allocator, num_functions: usize, edges: &[]FunctionCallEdge): !bool;
export fn topologicalSortFunctions(allocator: std.mem.Allocator, num_functions: usize, edges: &[]FunctionCallEdge, out_order: &mut std.ArrayListUnmanaged(u32)): !bool;
export class Emitter {
    start_len: usize?,
    fn init(): Emitter;
    fn start(_: auto, arena: &Arena(Expression));
    fn finish(_: auto, arena: &Arena(Expression)): Statement?;
    fn isRunning(): bool;
    fn finishInto(_: auto, allocator: std.mem.Allocator, arena: &Arena(Expression), block: &mut Block, span: Span): !void;
}

export enum BoundsCheckPolicy {
    Restrict = 0,
    ReadZeroSkipWrite = 1,
    Unchecked = 2
}

export class BoundsCheckPolicies {
    index: BoundsCheckPolicy,
    buffer: BoundsCheckPolicy,
    image_load: BoundsCheckPolicy,
    binding_array: BoundsCheckPolicy,
    fn contains(policy: BoundsCheckPolicy): bool;
    fn eql(other: BoundsCheckPolicies): bool;
}

export enum IndexableLength {
    Known,
    Dynamic
}

export enum IndexableLengthError {
    TypeNotIndexable = 0,
    Pending = 1,
    Dynamic = 2
}

export fn indexableLength(inner: TypeInner, types: &UniqueArena(Type)): IndexableLength?;
export fn indexableLengthKnown(inner: TypeInner, types: &UniqueArena(Type)): u32?;
export fn ensureBlockReturns(allocator: std.mem.Allocator, block: &mut Block): !void;
export fn overridable(module: &Module): bool;
export fn compareTypes(a: TypeInner, b: TypeInner, types: &UniqueArena(Type)): bool;
export fn roundUp(alignment: u32, offset: u32): u32;
export class Alignment {
    value: u32,
    fn new(n: u32): Alignment?;
    fn fromWidth(width: Bytes): Alignment;
    fn fromVectorSize(size: VectorSize): Alignment;
    fn fromCooperativeSize(size: CooperativeSize): Alignment;
    fn get(): u32;
    fn isAligned(n: u32): bool;
    fn roundUp(n: u32): u32;
    fn mulU32(rhs: u32): u32;
    fn mul(rhs: Alignment): Alignment;
    fn max(other: Alignment): Alignment;
    fn eql(other: Alignment): bool;
}

export class TypeLayout {
    size: u32,
    alignment: Alignment,
    fn new(size: u32, alignment: Alignment): TypeLayout;
    fn toStride(): u32;
    fn eql(other: TypeLayout): bool;
}

export enum LayoutErrorInner {
    InvalidArrayElementType,
    InvalidStructMemberType { member_index: u32, ty: Handle(Type) },
    NonPowerOfTwoWidth,
    TooLarge
}

export class LayoutError {
    ty: Handle(Type),
    inner: LayoutErrorInner,
}

export class Layouter {
    layouts: HandleVec(Type, TypeLayout),
    last_error: LayoutError?,
    fn init(): Layouter;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clear(_: auto);
    fn len(): usize;
    fn get(handle: Handle(Type)): TypeLayout;
    fn tryGet(handle: Handle(Type)): TypeLayout?;
    fn update(_: auto, allocator: std.mem.Allocator, types: &UniqueArena(Type)): !void;
    fn computeLayout(_: auto, handle: Handle(Type), inner: TypeInner): !TypeLayout;
}

export class LayoutAlignment {
    bytes: u32,
    fn one(): LayoutAlignment;
    fn two(): LayoutAlignment;
    fn four(): LayoutAlignment;
    fn eight(): LayoutAlignment;
    fn sixteen(): LayoutAlignment;
    fn fromPowerOfTwo(n: u32): LayoutAlignment?;
    fn roundUp(value: u32): u32;
    fn isAligned(offset: u32): bool;
    fn max(other: LayoutAlignment): LayoutAlignment;
}

export class ComputedTypeLayout {
    size: u32,
    alignment: LayoutAlignment,
    is_sized: bool,
    fn sized(size: u32, align_bytes: u32): ComputedTypeLayout;
    fn unsized(min_size: u32, align_bytes: u32): ComputedTypeLayout;
    fn paddedSize(): u32;
    fn arrayStride(): u32;
}

export enum LayoutStandard {
    Wgsl,
    Std140,
    Std430
}

export fn vectorCount(sz: VectorSize): u32;
export fn layoutScalar(s: Scalar): ComputedTypeLayout;
export fn layoutVector(s: Scalar, sz: VectorSize): ComputedTypeLayout;
export fn layoutMatrix(s: Scalar, cols: VectorSize, rows: VectorSize, std_mode: LayoutStandard): ComputedTypeLayout;
export fn layoutArray(elem: ComputedTypeLayout, count: u32?, std_mode: LayoutStandard): ComputedTypeLayout;
export fn layoutAtomic(s: Scalar): ComputedTypeLayout;
export class StructFieldLayoutInput {
    member_layout: ComputedTypeLayout,
    explicit_align: u32?,
    explicit_size: u32?,
}

export class ComputedMemberOffset {
    offset: u32,
    size: u32,
    alignment: u32,
    padding_before: u32,
}

export class ComputedStructLayout {
    total_size: u32,
    alignment: LayoutAlignment,
    is_sized: bool,
    trailing_padding: u32,
    members: std.ArrayListUnmanaged(ComputedMemberOffset),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn computeStructLayout(allocator: std.mem.Allocator, fields: &[]StructFieldLayoutInput, std_mode: LayoutStandard): !ComputedStructLayout;
export enum LayoutCheckError {
    Ok,
    UnsizedNotAllowedInUniform,
    MisalignedMemberOffset,
    OverlappingMembers,
    UniformArrayStrideNotMultipleOf16,
    UniformStructMemberNotMultipleOf16,
    BoolNotHostShareable,
    AbstractTypeNotHostShareable,
    EmptyStructNotHostShareable
}

export fn isScalarHostShareable(s: Scalar): LayoutCheckError;
export fn validateArrayStrideForSpace(stride: u32, elem_align: u32, space: AddressSpace): LayoutCheckError;
export fn validateStructMemberOffsets(members: &[]ComputedMemberOffset, space: AddressSpace): LayoutCheckError;
export fn requiredBindingSizeBytes(layout: ComputedTypeLayout): u64;
export fn structNeedsExplicitPadding(layout: &ComputedStructLayout): bool;
export enum ExternalTextureNameKey {
    Plane,
    Params
}

export enum NameKey {
    Constant,
    Override,
    GlobalVariable,
    Type,
    StructMember { ty: Handle(Type), member: u32 },
    Function,
    FunctionArgument { func: Handle(Function), arg: u32 },
    FunctionLocal { func: Handle(Function), local: Handle(LocalVariable) },
    FunctionOobLocal { func: Handle(Function), ty: Handle(Type) },
    EntryPoint,
    EntryPointLocal { ep: EntryPointIndex, local: Handle(LocalVariable) },
    EntryPointArgument { ep: EntryPointIndex, arg: u32 },
    EntryPointOobLocal { ep: EntryPointIndex, ty: Handle(Type) },
    ExternalTextureGlobalVariable { global: Handle(GlobalVariable), component: ExternalTextureNameKey },
    ExternalTextureFunctionArgument { func: Handle(Function), arg: u32, component: ExternalTextureNameKey }
}

export class NameMapEntry {
    key: NameKey,
    name: []u8,
}

export class NameMap {
    entries: std.ArrayListUnmanaged(NameMapEntry),
    fn init(): NameMap;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clear(_: auto, allocator: std.mem.Allocator);
    fn put(_: auto, allocator: std.mem.Allocator, key: NameKey, name: []u8): !void;
    fn get(key: NameKey): string?;
    fn len(): usize;
}

export class Namer {
    unique: std.ArrayListUnmanaged(CounterEntry),
    keywords: KeywordSet,
    builtin_identifiers: KeywordSet,
    keywords_case_insensitive: CaseInsensitiveKeywordSet,
    reserved_prefixes: &[]string,
    fn init(): Namer;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn reset(_: auto, allocator: std.mem.Allocator, module: &Module, reserved_prefixes: &[]string, keywords: KeywordSet, keywords_case_insensitive: CaseInsensitiveKeywordSet, builtin_identifiers: KeywordSet, output: &mut NameMap): !void;
    fn call(_: auto, allocator: std.mem.Allocator, label: string): ![]u8;
    fn callOr(_: auto, allocator: std.mem.Allocator, label: string?, fallback: string): ![]u8;
    fn isReserved(ident: string): bool;
    fn sanitize(allocator: std.mem.Allocator, raw: string): ![]u8;
}

export enum TypeResolution {
    Handle,
    Value
}

export enum ResolveError {
    OutOfBoundsIndex { expr: Handle(Expression), index: u32 },
    OutOfBoundsAccess { expr: Handle(Expression) },
    InvalidOperand { name: string, expr: Handle(Expression) },
    FunctionReturnsVoid,
    IncompatibleOperands,
    MissingSpecialType,
    UnsupportedExpression
}

export class ResolveContext {
    constants: &Arena(Constant),
    overrides: &Arena(Override),
    types: &UniqueArena(Type),
    special_types: &SpecialTypes,
    global_vars: &Arena(GlobalVariable),
    local_vars: (&Arena(LocalVariable))?,
    functions: &Arena(Function),
    arguments: &[]FunctionArgument,
    fn withLocals(module: &Module, local_vars: &Arena(LocalVariable), arguments: &[]FunctionArgument): ResolveContext;
    fn globalOnly(module: &Module): ResolveContext;
    fn resolve(expr: Expression, past: &HandleVec(Expression, TypeResolution)): !TypeResolution;
    fn resolveAccess(base: Handle(Expression), const_index: u32?, past: &HandleVec(Expression, TypeResolution)): !TypeResolution;
    fn resolveBinary(op: BinaryOperator, left: Handle(Expression), right: Handle(Expression), past: &HandleVec(Expression, TypeResolution)): !TypeResolution;
    fn resolveMath(fun: MathFunction, arg: Handle(Expression), arg1: Handle(Expression)?, past: &HandleVec(Expression, TypeResolution)): !TypeResolution;
}

export class Typifier {
    resolutions: HandleVec(Expression, TypeResolution),
    fn init(): Typifier;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clear(_: auto);
    fn len(): usize;
    fn get(handle: Handle(Expression)): TypeResolution;
    fn getInner(handle: Handle(Expression), types: &UniqueArena(Type)): TypeInner;
    fn grow(_: auto, allocator: std.mem.Allocator, expr_handle: Handle(Expression), expressions: &Arena(Expression), ctx: &ResolveContext): !void;
    fn resolveAll(_: auto, allocator: std.mem.Allocator, expressions: &Arena(Expression), ctx: &ResolveContext): !void;
    fn invalidate(_: auto, handle: Handle(Expression));
}

export enum ExpressionKind {
    Const = 0,
    Override = 1,
    Runtime = 2
}

export class ExpressionKindTracker {
    kinds: HandleVec(Expression, ExpressionKind),
    fn init(): ExpressionKindTracker;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clear(_: auto);
    fn isConst(handle: Handle(Expression)): bool;
    fn isConstOrOverride(handle: Handle(Expression)): bool;
    fn insert(_: auto, allocator: std.mem.Allocator, handle: Handle(Expression), expr: Expression): !void;
    fn classify(expr: Expression): ExpressionKind;
    fn kindOf(handle: Handle(Expression)): ExpressionKind;
    fn fromArena(allocator: std.mem.Allocator, arena: &Arena(Expression)): !ExpressionKindTracker;
}

export enum ConstantEvaluatorError {
    FunctionCall,
    SubexpressionsAreNotConstant,
    InvalidBinaryOpArgs,
    InvalidUnaryOpArg,
    InvalidCastArg,
    InvalidBitcastArg,
    InvalidMathArg,
    InvalidVectorComponent,
    IndexOutOfBounds { index: u32, len: u32 },
    DivisionByZero,
    RemainderByZero,
    Overflow,
    ShiftOverflow,
    NonFiniteFloat,
    OverrideNotResolved,
    TypeNotConstructible,
    NotImplemented
}

export class ConstantEvaluator {
    types: &mut UniqueArena(Type),
    constants: &Arena(Constant),
    overrides: &Arena(Override),
    global_expressions: &mut Arena(Expression),
    expressions: &mut Arena(Expression),
    tracker: ExpressionKindTracker,
    last_error: ConstantEvaluatorError?,
    fn forGlobal(allocator: std.mem.Allocator, module: &mut Module): !ConstantEvaluator;
    fn forFunction(allocator: std.mem.Allocator, module: &mut Module, func: &mut Function): !ConstantEvaluator;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn tryEvalAndAppend(_: auto, allocator: std.mem.Allocator, expr: Expression, span: Span): !Handle(Expression);
    fn evalAndAppend(_: auto, allocator: std.mem.Allocator, expr: Expression, span: Span): !Handle(Expression);
    fn evalExpr(_: auto, allocator: std.mem.Allocator, expr: Expression, span: Span): !Expression;
    fn resolveLiteral(handle: Handle(Expression)): Literal?;
    fn extractComponents(allocator: std.mem.Allocator, handle: Handle(Expression), out: &mut std.ArrayListUnmanaged(Literal)): !void;
    fn packLiterals(_: auto, allocator: std.mem.Allocator, lits: &[]Literal, span: Span): !Expression;
    fn evalUnary(_: auto, allocator: std.mem.Allocator, op: UnaryOperator, sub: Handle(Expression), span: Span): !Expression;
    fn evalBinary(_: auto, allocator: std.mem.Allocator, op: BinaryOperator, left: Handle(Expression), right: Handle(Expression), span: Span): !Expression;
    fn evalSelect(_: auto, condition: Handle(Expression), accept: Handle(Expression), reject: Handle(Expression)): !Expression;
    fn evalAs(_: auto, allocator: std.mem.Allocator, sub: Handle(Expression), target: Scalar, span: Span): !Expression;
    fn evalBitcast(_: auto, allocator: std.mem.Allocator, sub: Handle(Expression), ty: Handle(Type), span: Span): !Expression;
    fn evalAccessIndex(base: Handle(Expression), index: u32): !Expression;
    fn evalSwizzle(_: auto, allocator: std.mem.Allocator, size: VectorSize, vector: Handle(Expression), pattern: [4]SwizzleComponent, span: Span): !Expression;
    fn evalSplat(_: auto, allocator: std.mem.Allocator, size: VectorSize, value: Handle(Expression), span: Span): !Expression;
    fn evalRelationalExpr(allocator: std.mem.Allocator, fun: RelationalFunction, argument: Handle(Expression)): !Expression;
    fn evalMathExpr(_: auto, allocator: std.mem.Allocator, fun: MathFunction, arg: Handle(Expression), arg1: Handle(Expression)?, arg2: Handle(Expression)?, span: Span): !Expression;
    fn evalToU32(handle: Handle(Expression)): !u32;
    fn evalToI32(handle: Handle(Expression)): !i32;
    fn evalToBool(handle: Handle(Expression)): !bool;
    fn evalToF32(handle: Handle(Expression)): !f32;
}

export fn evalUnaryLiteral(op: UnaryOperator, lit: Literal): !Literal;
export fn evalBinaryLiteral(op: BinaryOperator, left: Literal, right: Literal): !Literal;
export fn evalAsLiteral(lit: Literal, target: Scalar): !Literal;
export fn evalBitcastLiteral(lit: Literal, target: Scalar): !Literal;
export fn evalMathUnary(fun: MathFunction, lit: Literal): !Literal;
export fn evalMathBinary(fun: MathFunction, a: Literal, b: Literal): !Literal;
export fn evalMathTernary(fun: MathFunction, a: Literal, b: Literal, c: Literal): !Literal;
export fn evalRelational(fun: RelationalFunction, components: &[]Literal): !Literal;
export enum ConstEvalErrKind {
    Ok,
    DivisionByZero,
    RemainderByZero,
    IntegerOverflow,
    FloatNonFinite,
    InvalidShiftAmount,
    TypeMismatch,
    UnsupportedOp,
    OutOfBounds
}

export class ConstScalarVal {
    kind: ScalarKind,
    width: u8,
    f64_val: f64,
    i64_val: i64,
    u64_val: u64,
    bool_val: bool,
    fn fromF32(v: f32): ConstScalarVal;
    fn fromF64(v: f64): ConstScalarVal;
    fn fromI32(v: i32): ConstScalarVal;
    fn fromI64(v: i64): ConstScalarVal;
    fn fromU32(v: u32): ConstScalarVal;
    fn fromU64(v: u64): ConstScalarVal;
    fn fromBool(v: bool): ConstScalarVal;
    fn fromLiteral(lit: Literal): ConstScalarVal;
    fn asI32(): i32;
    fn asU32(): u32;
    fn asF32(): f32;
}

export class ConstScalarRes {
    val: ConstScalarVal,
    err: ConstEvalErrKind,
    fn ok(v: ConstScalarVal): ConstScalarRes;
    fn fail(e: ConstEvalErrKind): ConstScalarRes;
    fn isOk(): bool;
}

export class ConstVecVal {
    len: u8,
    lanes: [4]ConstScalarVal,
    fn splat(val: ConstScalarVal, count: u8): ConstVecVal;
    fn swizzle(dst_len: u8, pat: [4]SwizzleComponent): ConstVecVal;
}

export fn evalConstScalarUnary(op: UnaryOperator, a: ConstScalarVal): ConstScalarRes;
export fn evalConstScalarBinary(op: BinaryOperator, a: ConstScalarVal, b: ConstScalarVal): ConstScalarRes;
export fn evalConstMathUnaryF64(fun: MathFunction, x: f64): ConstScalarRes;
export fn evalConstMathBinaryF64(fun: MathFunction, x: f64, y: f64): ConstScalarRes;
export fn evalConstMathTernaryF64(fun: MathFunction, a: f64, b: f64, c: f64): ConstScalarRes;
export fn evalConstBitOpU32(fun: MathFunction, v: u32): ConstScalarRes;
export fn evalPack4x8Unorm(v: [4]f32): u32;
export fn evalUnpack4x8Unorm(packed_val: u32): [4]f32;
export fn evalPack2x16Unorm(v: [2]f32): u32;
export fn evalUnpack2x16Unorm(packed_val: u32): [2]f32;
export enum TerminationKind {
    FallThrough = 0,
    Returns = 1,
    Breaks = 2,
    Continues = 3,
    Diverges = 4
}

export class TerminatorStats {
    returns_inserted: usize,
    blocks_visited: usize,
    unreachable_trimmed: usize,
}

export fn ensureBlockReturnsFull(allocator: std.mem.Allocator, block: &mut Block): !void;
export fn ensureBlockReturnsTracked(allocator: std.mem.Allocator, block: &mut Block, stats: &mut TerminatorStats): !void;
export fn analyzeStatementTermination(stmt: &Statement): TerminationKind;
export fn analyzeBlockTermination(block: &Block): TerminationKind;
export fn blockMayFallThrough(block: &Block): bool;
export fn blockContainsUnnestedBreak(block: &Block): bool;
export fn blockContainsUnnestedContinue(block: &Block): bool;
export fn ensureModuleReturns(allocator: std.mem.Allocator, module: &mut Module): !TerminatorStats;
export enum BoundsCheckResult {
    KnownInBounds,
    KnownLength,
    DynamicArray,
    DynamicBindingArray,
    Unchecked
}

export class IndexableLengthInfo {
    length: IndexableLength,
    is_pointer: bool,
    is_binding_array: bool,
    address_space: AddressSpace?,
    element_ty: Handle(Type)?,
}

export fn chooseBoundsCheckPolicy(policies: BoundsCheckPolicies, base: Handle(Expression), types: &UniqueArena(Type), info: &FunctionInfo): BoundsCheckPolicy;
export fn queryIndexableLengthInfo(inner: TypeInner, types: &UniqueArena(Type)): IndexableLengthInfo?;
export fn isConstantIndexInBounds(index_handle: Handle(Expression), expressions: &Arena(Expression), global_expressions: &Arena(Expression), constants: &Arena(Constant), length: u32): bool;
export fn extractConstantU32Index(handle: Handle(Expression), expressions: &Arena(Expression), global_expressions: &Arena(Expression), constants: &Arena(Constant)): u32?;
export fn computeAccessBoundsCheck(policies: BoundsCheckPolicies, base: Handle(Expression), index: Handle(Expression), module: &Module, func: &Function, info: &FunctionInfo): BoundsCheckResult;
export fn computeAccessIndexBoundsCheck(policies: BoundsCheckPolicies, base: Handle(Expression), index: u32, module: &Module, info: &FunctionInfo): BoundsCheckResult;
export class BoundsCheckTracker {
    checked_accesses: HandleSet(Expression),
    checked_image_loads: HandleSet(Expression),
    oob_local_types: std.ArrayListUnmanaged(Handle(Type)),
    fn init(): BoundsCheckTracker;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn analyzeFunction(_: auto, allocator: std.mem.Allocator, policies: BoundsCheckPolicies, module: &Module, func: &Function, info: &FunctionInfo): !void;
    fn needsBoundsCheck(handle: Handle(Expression)): bool;
    fn recordOobLocalType(_: auto, allocator: std.mem.Allocator, ty: Handle(Type)): !void;
}

export class DiagnosticFilterConflict {
    rule: FilterableTriggeringRule,
    first_severity: Severity,
    second_severity: Severity,
    first_span: Span,
    second_span: Span,
}

export class DiagnosticFilterTree {
    nodes: &mut Arena(DiagnosticFilterNode),
    fn init(nodes: &mut Arena(DiagnosticFilterNode)): DiagnosticFilterTree;
    fn lookupSeverity(leaf: Handle(DiagnosticFilterNode)?, rule: FilterableTriggeringRule): Severity;
    fn isRuleOff(leaf: Handle(DiagnosticFilterNode)?, rule: FilterableTriggeringRule): bool;
    fn pushFilter(_: auto, allocator: std.mem.Allocator, parent: Handle(DiagnosticFilterNode)?, filter: DiagnosticFilter, span: Span): !Handle(DiagnosticFilterNode);
    fn chainDepth(leaf: Handle(DiagnosticFilterNode)?): usize;
    fn detectConflict(filters: &[]DiagnosticFilter, spans: &[]Span): DiagnosticFilterConflict?;
    fn collectChain(allocator: std.mem.Allocator, leaf: Handle(DiagnosticFilterNode)?): !std.ArrayListUnmanaged(DiagnosticFilter);
}

export fn defaultSeverityForRule(rule: FilterableTriggeringRule): Severity;
export fn severityToWgsl(sev: Severity): string;
export fn standardRuleToWgsl(rule: StandardFilterableTriggeringRule): string;
export enum ExpressionPurity {
    ConstPure = 0,
    OverridePure = 1,
    RuntimePure = 2,
    ReadsMemory = 3,
    ImpureResult = 4
}

export class ExpressionCharacteristics {
    kind: ExpressionKind,
    purity: ExpressionPurity,
    is_reference: bool,
    must_bake: bool,
    never_bake: bool,
}

export fn classifyExpression(expr: Expression, expressions: &Arena(Expression)): ExpressionCharacteristics;
export fn combineExpressionKind(a: ExpressionKind, b: ExpressionKind): ExpressionKind;
export fn combineExpressionPurity(a: ExpressionPurity, b: ExpressionPurity): ExpressionPurity;
export fn isAccessChainToLocalOrGlobal(handle: Handle(Expression), expressions: &Arena(Expression)): bool;
export fn rootGlobalVariable(handle: Handle(Expression), expressions: &Arena(Expression)): Handle(GlobalVariable)?;
export fn rootLocalVariable(handle: Handle(Expression), expressions: &Arena(Expression)): Handle(LocalVariable)?;
export fn collectDirectExpressionChildren(allocator: std.mem.Allocator, expr: Expression, out: &mut std.ArrayListUnmanaged(Handle(Expression))): !void;
export class ScalarSet {
    bits: u16,
    fn fromScalar(s: Scalar): ScalarSet;
    fn contains(other: ScalarSet): bool;
    fn containsScalar(s: Scalar): bool;
    fn unionWith(other: ScalarSet): ScalarSet;
    fn intersection(other: ScalarSet): ScalarSet;
    fn isEmpty(): bool;
}

export fn scalarConversionRank(src: Scalar, dst: Scalar): u8?;
export fn commonScalar(a: Scalar, b: Scalar): Scalar?;
export fn concretizeScalar(s: Scalar): Scalar;
export fn concretizeTypeInner(inner: TypeInner): TypeInner;
export fn isFloatType(inner: TypeInner): bool;
export fn isIntType(inner: TypeInner): bool;
export fn isSignedIntType(inner: TypeInner): bool;
export fn isUnsignedIntType(inner: TypeInner): bool;
export fn isBoolType(inner: TypeInner): bool;
export fn vectorSizeOf(inner: TypeInner): VectorSize?;
export fn componentCountOf(inner: TypeInner): u32?;
export class OverloadRule {
    arg_count: u8,
    allowed_scalars: ScalarSet,
    allows_scalar: bool,
    allows_vector: bool,
    allows_matrix: bool,
    returns_bool: bool,
    returns_scalar: bool,
}

export fn mathFunctionOverloadRule(fun: MathFunction): OverloadRule;
export fn mathFunctionAcceptsType(fun: MathFunction, inner: TypeInner): bool;
export fn moduleUsesF16(module: &Module): bool;
export fn moduleUsesF64(module: &Module): bool;
export fn moduleUsesInt64(module: &Module): bool;
export fn moduleUsesDualSourceBlending(module: &Module): bool;
export fn moduleUsesClipDistances(module: &Module): bool;
export fn moduleUsesPrimitiveIndex(module: &Module): bool;
export fn moduleUsesSubgroups(module: &Module): bool;
export class OneBitsIter {
    remaining: u64,
    fn new(bits: u64): OneBitsIter;
    fn next(_: auto): u64?;
    fn count(): u32;
    fn isEmpty(): bool;
}

export class ScalarSetIter {
    inner: OneBitsIter,
    fn next(_: auto): Scalar?;
}

export enum ConstructorSize {
    Scalar,
    Vector,
    Matrix { columns: VectorSize, rows: VectorSize }
}

export class ConstructorSet {
    bits: u16,
    fn empty(): ConstructorSet;
    fn singleton(inner: TypeInner): ConstructorSet;
    fn isEmpty(): bool;
    fn isSingleton(): bool;
    fn count(): u32;
    fn unionWith(other: ConstructorSet): ConstructorSet;
    fn intersection(other: ConstructorSet): ConstructorSet;
    fn eql(other: ConstructorSet): bool;
    fn size(): ConstructorSize?;
    fn iter(): ConstructorSetIter;
}

export class ConstructorSetIter {
    inner: OneBitsIter,
    fn next(_: auto): ConstructorSize?;
}

export enum Conclusion {
    Value,
    Predeclared
}

export enum ConclusionRule {
    ArgumentType,
    Scalar,
    Frexp,
    Modf,
    U32,
    I32,
    Vec2F,
    Vec4F,
    Vec4I,
    Vec4U
}

export fn typeInnerIsAbstract(inner: TypeInner, types: &UniqueArena(Type)): bool;
export fn scalarForConversions(inner: TypeInner, types: &UniqueArena(Type)): Scalar?;
export fn automaticallyConvertsTo(src: TypeInner, dst: TypeInner, types: &UniqueArena(Type)): bool;
export class RegularOverloads {
    arity: u8,
    constructors: ConstructorSet,
    scalars: ScalarSet,
    conclude: ConclusionRule,
    fn new(arity: u8, constructors: ConstructorSet, scalars: ScalarSet, conclude: ConclusionRule): RegularOverloads;
    fn isEmpty(): bool;
    fn minArguments(): usize;
    fn maxArguments(): usize;
    fn arg(i: usize, ty: TypeInner, types: &UniqueArena(Type)): RegularOverloads;
    fn concreteOnly(): RegularOverloads;
    fn mostPreferred(): OverloadRule?;
    fn collectRules(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(OverloadRule)): !void;
    fn allowedArgs(allocator: std.mem.Allocator, i: usize, out: &mut std.ArrayListUnmanaged(TypeResolution)): !void;
}

export class OverloadList {
    members: u64,
    rules: std.ArrayListUnmanaged(OverloadRule),
    fn init(): OverloadList;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn pushRule(_: auto, allocator: std.mem.Allocator, rule: OverloadRule): !void;
    fn isEmpty(): bool;
    fn count(): u32;
    fn minArguments(): usize;
    fn maxArguments(): usize;
    fn filterArg(_: auto, i: usize, arg_ty: TypeInner, types: &UniqueArena(Type));
    fn filterConcreteOnly(_: auto, types: &UniqueArena(Type));
    fn mostPreferred(): OverloadRule?;
    fn collectRules(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(OverloadRule)): !void;
    fn allowedArgs(allocator: std.mem.Allocator, i: usize, out: &mut std.ArrayListUnmanaged(TypeResolution)): !void;
}

export enum AnyOverloadSet {
    Regular,
    List
}

export fn mathFunctionOverloads(allocator: std.mem.Allocator, fun: MathFunction): !AnyOverloadSet;
export fn resolveMathFunctionOverload(allocator: std.mem.Allocator, fun: MathFunction, arg_types: &[]TypeInner, types: &UniqueArena(Type), require_concrete: bool): OverloadRule ! OverloadErr;
export enum GuardedIndex {
    Known,
    Expression
}

export fn evalConstIndexU32(expr_h: Handle(Expression), expressions: &Arena(Expression), module: &Module): u32?;
export fn arraySizeToIndexableLength(size: ArraySize, module: &Module, resolve_overrides: bool): IndexableLength?;
export fn indexableLengthPending(inner: TypeInner, module: &Module): IndexableLength?;
export fn indexableLengthResolved(inner: TypeInner, module: &Module): IndexableLength?;
export fn accessNeedsCheck(base: Handle(Expression), index_in: GuardedIndex, module: &Module, expressions: &Arena(Expression), resolved_types: &HandleVec(Expression, TypeResolution)): IndexableLength?;
export class BoundsCheckItem {
    base: Handle(Expression),
    index: GuardedIndex,
    length: IndexableLength,
}

export fn collectBoundsChecks(allocator: std.mem.Allocator, chain_start: Handle(Expression), module: &Module, function: &Function, resolved_types: &HandleVec(Expression, TypeResolution), out: &mut std.ArrayListUnmanaged(BoundsCheckItem)): !void;
export fn findCheckedIndexes(allocator: std.mem.Allocator, module: &Module, function: &Function, resolved_types: &HandleVec(Expression, TypeResolution), policies: BoundsCheckPolicies): !HandleSet(Expression);
export fn findOobLocalTypes(allocator: std.mem.Allocator, module: &Module, function: &Function, resolved_types: &HandleVec(Expression, TypeResolution), policies: BoundsCheckPolicies): !HandleSet(Type);
export fn evalUnaryFloatMath(fun: MathFunction, x: f64): f64 ! ConstMathErr;
export fn roundHalfToEven(x: f64): f64;
export fn evalBinaryFloatMath(fun: MathFunction, x: f64, y: f64): f64 ! ConstMathErr;
export fn evalTernaryFloatMath(fun: MathFunction, a: f64, b: f64, c: f64): f64 ! ConstMathErr;
export class FrexpEvalResult {
    fract: f64,
    exp: i32,
}

export fn evalFrexp(x: f64): FrexpEvalResult;
export class ModfEvalResult {
    fract: f64,
    whole: f64,
}

export fn evalModf(x: f64): ModfEvalResult;
export fn evalLdexp(mantissa: f64, exponent: i32): f64 ! ConstMathErr;
export fn firstLeadingBitI32(x: i32): i32;
export fn firstLeadingBitU32(x: u32): u32;
export fn firstTrailingBitU32(x: u32): u32;
export fn firstTrailingBitI32(x: i32): i32;
export fn extractBitsU32(e: u32, offset: u32, count: u32): u32;
export fn extractBitsI32(e: i32, offset: u32, count: u32): i32;
export fn insertBitsU32(e: u32, newbits: u32, offset: u32, count: u32): u32;
export fn pack4x8snorm(v: [4]f32): u32;
export fn pack4x8unorm(v: [4]f32): u32;
export fn pack2x16snorm(v: [2]f32): u32;
export fn pack2x16unorm(v: [2]f32): u32;
export fn pack2x16float(v: [2]f32): u32;
export fn unpack4x8snorm(e: u32): [4]f32;
export fn unpack4x8unorm(e: u32): [4]f32;
export fn unpack2x16snorm(e: u32): [2]f32;
export fn unpack2x16unorm(e: u32): [2]f32;
export fn unpack2x16float(e: u32): [2]f32;
export fn dot4I8Packed(a: u32, b: u32): i32;
export fn dot4U8Packed(a: u32, b: u32): u32;
export fn evalCrossVec3(a: [3]f64, b: [3]f64): [3]f64;
export fn evalDotVec(a: [4]f64, b: [4]f64, len: usize): f64;
export fn evalLengthVec(a: [4]f64, len: usize): f64;
export fn evalNormalizeVec(a: [4]f64, len: usize): [4]f64 ! ConstMathErr;
export fn evalDeterminant2x2(m: [2][2]f64): f64;
export fn evalDeterminant3x3(m: [3][3]f64): f64;
export fn evalDeterminant4x4(m: [4][4]f64): f64;
export fn evalReflectVec(e1: [4]f64, e2: [4]f64, len: usize): [4]f64;
export fn evalRefractVec(e1: [4]f64, e2: [4]f64, eta: f64, len: usize): [4]f64;
export fn evalFaceForwardVec(e1: [4]f64, e2: [4]f64, e3: [4]f64, len: usize): [4]f64;
export class ScalarSetMask {
    bits: u16,
    fn empty(): ScalarSetMask;
    fn allFloats(): ScalarSetMask;
    fn concreteFloats(): ScalarSetMask;
    fn signedInts(): ScalarSetMask;
    fn unsignedInts(): ScalarSetMask;
    fn allInts(): ScalarSetMask;
    fn concreteInts32(): ScalarSetMask;
    fn allNumeric(): ScalarSetMask;
    fn allSigned(): ScalarSetMask;
    fn fromScalar(s: Scalar): ScalarSetMask;
    fn contains(other: ScalarSetMask): bool;
    fn containsScalar(s: Scalar): bool;
    fn intersect(other: ScalarSetMask): ScalarSetMask;
    fn unionWith(other: ScalarSetMask): ScalarSetMask;
    fn isEmpty(): bool;
    fn isSingleton(): bool;
    fn count(): u32;
    fn mostGeneralScalar(): Scalar?;
    fn conversionTargets(s: Scalar): ScalarSetMask;
}

export class DimensionSetMask {
    bits: u8,
    fn scalarOnly(): DimensionSetMask;
    fn vectorsOnly(): DimensionSetMask;
    fn scalarOrVector(): DimensionSetMask;
    fn vec3Only(): DimensionSetMask;
    fn vec2Only(): DimensionSetMask;
    fn vec4Only(): DimensionSetMask;
    fn squareMatrices(): DimensionSetMask;
    fn anyMatrix(): DimensionSetMask;
    fn allowsDim(vec_size: u8, mat_cols: u8, mat_rows: u8): bool;
}

export enum OverloadReturnShape {
    SameAsArg0,
    ScalarOfArg0,
    U32Scalar,
    Vec2F32,
    Vec4F32,
    I32Scalar,
    TransposedMatrix,
    OuterMatrix,
    PredeclaredModf,
    PredeclaredFrexp
}

export class OverloadArgType {
    scalar: Scalar,
    vec_size: u8,
    mat_cols: u8,
    mat_rows: u8,
    fn scalarArg(s: Scalar): OverloadArgType;
    fn vecArg(s: Scalar, sz: u8): OverloadArgType;
    fn matArg(s: Scalar, cols: u8, rows: u8): OverloadArgType;
    fn isScalar(): bool;
    fn isVector(): bool;
    fn isMatrix(): bool;
}

export class OverloadRuleSpec {
    arg_count: u8,
    scalars: ScalarSetMask,
    dims: DimensionSetMask,
    return_shape: OverloadReturnShape,
    uniform_args: bool,
    last_arg_scalar_allowed: bool,
}

export fn getMathOverloadRule(fun: MathFunction): OverloadRuleSpec;
export class OverloadResolutionResult {
    matched: bool,
    resolved_scalar: Scalar,
    return_type: OverloadArgType,
    conversion_rank: u32,
    error_msg: string,
    fn fail(msg: string): OverloadResolutionResult;
}

export fn scalarConversionPenalty(actual: Scalar, target: Scalar): u32?;
export fn resolveMathOverload(fun: MathFunction, args: &[]OverloadArgType): OverloadResolutionResult;
export class ValidationFlags {
    bits: u8,
    fn all(): ValidationFlags;
    fn empty(): ValidationFlags;
    fn contains(other: ValidationFlags): bool;
    fn unionWith(other: ValidationFlags): ValidationFlags;
    fn difference(other: ValidationFlags): ValidationFlags;
    fn eql(other: ValidationFlags): bool;
}

export class Capabilities {
    bits: u64,
    fn all(): Capabilities;
    fn empty(): Capabilities;
    fn contains(other: Capabilities): bool;
    fn intersects(other: Capabilities): bool;
    fn unionWith(other: Capabilities): Capabilities;
    fn eql(other: Capabilities): bool;
}

export class TypeFlags {
    bits: u16,
    fn contains(other: TypeFlags): bool;
    fn intersects(other: TypeFlags): bool;
    fn unionWith(other: TypeFlags): TypeFlags;
    fn intersection(other: TypeFlags): TypeFlags;
    fn difference(other: TypeFlags): TypeFlags;
    fn insert(_: auto, other: TypeFlags);
    fn remove(_: auto, other: TypeFlags);
}

export class ShaderStages {
    bits: u16,
    fn fromStage(stage: ShaderStage): ShaderStages;
    fn contains(other: ShaderStages): bool;
    fn intersection(other: ShaderStages): ShaderStages;
    fn isEmpty(): bool;
}

export class UniformityRequirements {
    bits: u8,
    fn isEmpty(): bool;
    fn intersects(other: UniformityRequirements): bool;
    fn unionWith(other: UniformityRequirements): UniformityRequirements;
    fn insert(_: auto, other: UniformityRequirements);
}

export class Uniformity {
    non_uniform_result: Handle(Expression)?,
    requirements: UniformityRequirements,
    fn uniform(): Uniformity;
    fn isUniform(): bool;
}

export class ExpressionInfo {
    ty: TypeResolution,
    ref_count: usize,
    non_uniform_result: Handle(Expression)?,
    emitted: bool,
}

export class SamplingKey {
    image: Handle(GlobalVariable),
    sampler: Handle(GlobalVariable),
    fn eql(other: SamplingKey): bool;
}

export class FunctionInfo {
    available_stages: ShaderStages,
    uniformity: Uniformity,
    may_kill: bool,
    sampling_set: std.ArrayListUnmanaged(SamplingKey),
    global_uses: std.ArrayListUnmanaged(GlobalUse),
    expressions: std.ArrayListUnmanaged(ExpressionInfo),
    dual_source_blending: bool,
    fn init(): FunctionInfo;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn getExpressionType(handle: Handle(Expression)): TypeResolution;
    fn getExpressionRefCount(handle: Handle(Expression)): usize;
    fn getGlobalUse(handle: Handle(GlobalVariable)): GlobalUse;
    fn addSamplingPair(_: auto, allocator: std.mem.Allocator, key: SamplingKey): !void;
}

export class ModuleInfo {
    type_flags: HandleVec(Type, TypeFlags),
    functions: HandleVec(Function, FunctionInfo),
    entry_points: std.ArrayListUnmanaged(FunctionInfo),
    const_expression_types: HandleVec(Expression, TypeResolution),
    fn init(): ModuleInfo;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn getTypeFlags(handle: Handle(Type)): TypeFlags;
    fn getFunctionInfo(_: auto, handle: Handle(Function)): &FunctionInfo;
    fn getEntryPointInfo(_: auto, index: usize): &FunctionInfo;
    fn getConstExpressionType(handle: Handle(Expression)): TypeResolution;
}

export enum TypeError {
    InvalidWidth,
    InvalidPointerBase,
    InvalidArrayBaseType,
    InvalidArraySize,
    InvalidArrayStride { stride: u32, min_stride: u32 },
    EmptyStruct,
    InvalidStructMemberType { member: u32, ty: Handle(Type) },
    InvalidStructMemberOffset { member: u32, offset: u32, expected_min: u32 },
    UnalignedStructMember { member: u32, alignment: Alignment },
    UnsizedStructMember,
    MissingCapability,
    InvalidMatrixScalar,
    InvalidAtomicScalar,
    InvalidStorageTextureFormat,
    LayoutError
}

export enum ExpressionError {
    DoesntExist,
    NotInScope,
    InvalidBaseType,
    InvalidIndexType,
    NegativeIndex,
    IndexOutOfBounds { index: u32, len: u32 },
    InvalidUnaryOperandType { op: UnaryOperator, expr: Handle(Expression) },
    InvalidBinaryOperandTypes { op: BinaryOperator, left: Handle(Expression), right: Handle(Expression) },
    InvalidSelectTypes,
    InvalidSwizzleSize,
    InvalidSwizzleComponent,
    InvalidCastArgument,
    InvalidBitcastArgument,
    InvalidLoadPointer,
    InvalidImageOperand,
    InvalidMathArgument { fun: MathFunction, arg: Handle(Expression) },
    InvalidRelationalArgument,
    InvalidComposeLength { expected: usize, actual: usize },
    InvalidComposeComponent,
    NonFiniteLiteral,
    UnsupportedAbstractType,
    MissingCapability
}

export enum FunctionError {
    Expression { handle: Handle(Expression), err: ExpressionError },
    ExpressionAlreadyInScope,
    LocalVariable { handle: Handle(LocalVariable), reason: string },
    NonUniformControlFlow,
    InvalidReturnType,
    MissingReturn,
    InvalidIfType,
    InvalidSwitchType,
    ConflictingSwitchCase,
    MissingDefaultSwitchCase,
    InvalidStorePointer,
    InvalidStoreValue,
    InvalidStoreAddressSpace,
    InvalidCallTarget,
    InvalidCallArgumentCount { expected: usize, actual: usize },
    InvalidCallArgumentType,
    InvalidBarrier,
    BreakOutsideLoopOrSwitch,
    ContinueOutsideLoop,
    ReturnInContinuing,
    KillInContinuing,
    MissingCapability
}

export enum GlobalVariableError {
    InvalidType,
    InvalidAddressSpace,
    MissingBinding,
    InvalidBinding,
    DuplicateBinding,
    InitializerNotAllowed,
    InitializerTypeMismatch,
    MultipleImmediateVariables,
    MissingCapability
}

export enum EntryPointError {
    DuplicateName,
    InvalidWorkgroupSize,
    MissingBinding,
    DuplicateBuiltIn,
    DuplicateLocation,
    InvalidBuiltInForStage { builtin: BuiltIn, stage: ShaderStage },
    InvalidInterpolation,
    StageNotSupported,
    Function,
    MissingCapability
}

export enum ValidationError {
    Type { handle: Handle(Type), err: TypeError },
    Constant { handle: Handle(Constant), reason: string },
    Override { handle: Handle(Override), reason: string },
    GlobalVariable { handle: Handle(GlobalVariable), err: GlobalVariableError },
    Function { handle: Handle(Function), err: FunctionError },
    EntryPoint { stage: ShaderStage, name: string, err: EntryPointError },
    InvalidHandle
}

export class FunctionAnalyzer {
    flags: ValidationFlags,
    capabilities: Capabilities,
    last_error: FunctionError?,
    fn init(flags: ValidationFlags, capabilities: Capabilities): FunctionAnalyzer;
    fn analyze(_: auto, allocator: std.mem.Allocator, module: &Module, func: &Function, type_flags: &HandleVec(Type, TypeFlags), callee_infos: &HandleVec(Function, FunctionInfo)): !FunctionInfo;
    fn validateExpression(_: auto, allocator: std.mem.Allocator, module: &Module, func: &Function, handle: Handle(Expression), expr: Expression, resolved: &HandleVec(Expression, TypeResolution), callee_infos: &HandleVec(Function, FunctionInfo), info: &mut FunctionInfo, expr_info: &mut ExpressionInfo): !void;
    fn validateBlock(_: auto, allocator: std.mem.Allocator, module: &Module, func: &Function, block: &Block, resolved: &HandleVec(Expression, TypeResolution), callee_infos: &HandleVec(Function, FunctionInfo), info: &mut FunctionInfo, cf: ControlFlowCtx): !bool;
    fn validateStatement(_: auto, allocator: std.mem.Allocator, module: &Module, func: &Function, stmt: Statement, resolved: &HandleVec(Expression, TypeResolution), callee_infos: &HandleVec(Function, FunctionInfo), info: &mut FunctionInfo, cf: ControlFlowCtx): !bool;
    fn validateBarrier(_: auto, barrier: Barrier, info: &mut FunctionInfo, cf: ControlFlowCtx): !void;
    fn addRef(info: &mut FunctionInfo, sub: Handle(Expression), current: &mut ExpressionInfo);
    fn rootGlobal(func: &Function, expr_h: Handle(Expression)): Handle(GlobalVariable)?;
    fn markGlobalUseFromPointer(func: &Function, ptr: Handle(Expression), info: &mut FunctionInfo, use: GlobalUse);
    fn markGlobalUseFromExpr(func: &Function, expr_h: Handle(Expression), info: &mut FunctionInfo, use: GlobalUse);
}

export enum LiteralError {
    NaN,
    Infinity,
    UnsupportedF64,
    UnsupportedF16,
    UnsupportedI64,
    UnsupportedU64,
    AbstractNotAllowed
}

export enum ConstExpressionError {
    NonConstOrOverrideSpecific,
    Compose,
    SplatScalarOnly,
    InvalidSplatType,
    InvalidSwizzle,
    InvalidCastArgument,
    InvalidUnaryOperandType,
    InvalidBinaryOperandTypes,
    InvalidSelectTypes,
    InvalidAccess,
    Literal,
    UnsupportedCapability
}

export enum ExprValidationError {
    DoesntExist,
    NotInScope,
    InvalidBaseType,
    InvalidIndexType,
    NegativeIndex,
    IndexOutOfBounds { handle: Handle(Expression), index: u32 },
    FunctionArgumentDoesntExist,
    InvalidPointerType,
    InvalidArrayType,
    InvalidRayQueryType,
    InvalidSplatType,
    InvalidVectorType,
    InvalidSwizzleSubindices,
    Compose,
    InvalidImageClass,
    InvalidImageCoordinateType,
    InvalidImageArrayIndexType,
    InvalidImageLevelType,
    InvalidImageSampleType,
    InvalidImageOffsetType,
    InvalidImageDepthRefType,
    InvalidSamplerType,
    InvalidGatherComponent,
    InvalidGatherDimension,
    InvalidImageQuery,
    InvalidUnaryOperandType { op: UnaryOperator, expr: Handle(Expression) },
    InvalidBinaryOperandTypes { op: BinaryOperator, left: Handle(Expression), right: Handle(Expression) },
    InvalidSelectTypes,
    InvalidDerivativeType,
    InvalidRelationalArgument,
    InvalidMathArgumentCount { fun: MathFunction, expected: usize, actual: usize },
    InvalidMathArgumentType { fun: MathFunction, arg: Handle(Expression) },
    InvalidCastArgument,
    InvalidBitcastSizeMismatch,
    InvalidBitcastType,
    MissingCapability,
    Literal,
    ExpectedConstExpression,
    UnsupportedExpression
}

export fn validateLiteral(lit: Literal, capabilities: Capabilities, allow_abstract: bool, err_out: &mut OptLiteralError): void ! ExprValidationErr;
export fn validateConstExpression(module: &Module, handle: Handle(Expression), capabilities: Capabilities, err_out: &mut OptConstExpressionError): void ! ExprValidationErr;
export class ExpressionValidator {
    capabilities: Capabilities,
    last_error: ExprValidationError?,
    fn init(capabilities: Capabilities): ExpressionValidator;
    fn resolveExpr(_: auto, resolved: &HandleVec(Expression, TypeResolution), h: Handle(Expression)): TypeResolution ! ExprValidationErr;
    fn validateExpression(_: auto, allocator: std.mem.Allocator, module: &Module, func: &Function, handle: Handle(Expression), resolved: &HandleVec(Expression, TypeResolution), type_flags: &HandleVec(Type, TypeFlags)): ShaderStages ! ExprValidationErr;
    fn validateAccess(_: auto, module: &Module, resolved: &HandleVec(Expression, TypeResolution), base: Handle(Expression), index: Handle(Expression)): void ! ExprValidationErr;
    fn validateAccessIndex(_: auto, module: &Module, resolved: &HandleVec(Expression, TypeResolution), base: Handle(Expression), index: u32): void ! ExprValidationErr;
    fn validateLoad(_: auto, module: &Module, resolved: &HandleVec(Expression, TypeResolution), type_flags: &HandleVec(Type, TypeFlags), pointer: Handle(Expression)): void ! ExprValidationErr;
    fn validateImageSample(_: auto, module: &Module, resolved: &HandleVec(Expression, TypeResolution), image: Handle(Expression), sampler: Handle(Expression), gather: SwizzleComponent?, coordinate: Handle(Expression), array_index: Handle(Expression)?, offset: Handle(Expression)?, level: SampleLevel, depth_ref: Handle(Expression)?): ShaderStages ! ExprValidationErr;
    fn validateImageLoad(_: auto, module: &Module, resolved: &HandleVec(Expression, TypeResolution), image: Handle(Expression), coordinate: Handle(Expression), array_index: Handle(Expression)?, sample: Handle(Expression)?, level: Handle(Expression)?): void ! ExprValidationErr;
    fn validateImageQuery(_: auto, module: &Module, resolved: &HandleVec(Expression, TypeResolution), image: Handle(Expression), query: ImageQuery): void ! ExprValidationErr;
    fn validateUnary(_: auto, module: &Module, resolved: &HandleVec(Expression, TypeResolution), op: UnaryOperator, sub: Handle(Expression)): void ! ExprValidationErr;
    fn validateBinary(_: auto, module: &Module, resolved: &HandleVec(Expression, TypeResolution), op: BinaryOperator, left: Handle(Expression), right: Handle(Expression)): void ! ExprValidationErr;
    fn validateSelect(_: auto, module: &Module, resolved: &HandleVec(Expression, TypeResolution), condition: Handle(Expression), accept: Handle(Expression), reject: Handle(Expression)): void ! ExprValidationErr;
    fn validateRelational(_: auto, module: &Module, resolved: &HandleVec(Expression, TypeResolution), fun: RelationalFunction, argument: Handle(Expression)): void ! ExprValidationErr;
    fn validateMath(_: auto, module: &Module, resolved: &HandleVec(Expression, TypeResolution), fun: MathFunction, arg: Handle(Expression), arg1: Handle(Expression)?, arg2: Handle(Expression)?, arg3: Handle(Expression)?): void ! ExprValidationErr;
    fn validateAs(_: auto, module: &Module, resolved: &HandleVec(Expression, TypeResolution), sub: Handle(Expression), target: Scalar): void ! ExprValidationErr;
    fn validateBitcast(_: auto, module: &Module, resolved: &HandleVec(Expression, TypeResolution), sub: Handle(Expression), ty: Handle(Type)): void ! ExprValidationErr;
    fn validateArrayLength(_: auto, module: &Module, resolved: &HandleVec(Expression, TypeResolution), ptr: Handle(Expression)): void ! ExprValidationErr;
    fn validateRayQueryHandle(_: auto, module: &Module, resolved: &HandleVec(Expression, TypeResolution), query: Handle(Expression)): void ! ExprValidationErr;
}

export enum CallError {
    ArgumentCountMismatch { required: usize, seen: usize },
    ArgumentTypeMismatch { index: usize },
    ResultAlreadyInScope,
    ResultTypeMismatch,
    ExpressionMismatch,
    ArgumentPointerAliasing
}

export enum AtomicError {
    InvalidPointer,
    InvalidOperand,
    InvalidResult,
    InvalidResultType,
    MissingCapability
}

export enum SubgroupError {
    UnsupportedOperation,
    InvalidOperand,
    InvalidResult,
    MissingCapability
}

export enum LocalVariableError {
    InvalidType,
    InitializerTypeMismatch
}

export enum FuncValidationError {
    Expression { handle: Handle(Expression), err: ExprValidationError },
    ExpressionAlreadyInScope,
    LocalVariable { handle: Handle(LocalVariable), err: LocalVariableError },
    InvalidArgumentType { index: usize, ty: Handle(Type) },
    InvalidReturnType,
    InvalidIfType,
    InvalidSwitchType,
    ConflictingSwitchCase,
    MissingDefaultSwitchCase,
    LastCaseFallTrough,
    InvalidStorePointer,
    InvalidStoreValue,
    InvalidStoreTypes { pointer: Handle(Expression), value: Handle(Expression) },
    InvalidImageStore,
    InvalidCall { function: Handle(Function), err: CallError },
    InvalidAtomic,
    InvalidSubgroup,
    InvalidWorkGroupUniformLoad,
    InvalidReturnValue,
    MissingReturn,
    BreakOutsideLoopOrSwitch,
    ContinueOutsideLoop,
    ReturnInContinuing,
    KillInContinuing,
    InvalidEmitPreEmitted,
    MissingCapability
}

export class BlockAbilities {
    bits: u8,
    fn contains(flag: BlockAbilities): bool;
    fn with(flag: BlockAbilities): BlockAbilities;
    fn without(flag: BlockAbilities): BlockAbilities;
}

export class BlockInfo {
    stages: ShaderStages,
    finished: bool,
}

export class FunctionValidator {
    flags: ValidationFlags,
    capabilities: Capabilities,
    expr_validator: ExpressionValidator,
    last_error: FuncValidationError?,
    fn init(flags: ValidationFlags, capabilities: Capabilities): FunctionValidator;
    fn validateFunction(_: auto, allocator: std.mem.Allocator, module: &Module, func: &Function, resolved: &HandleVec(Expression, TypeResolution), type_flags: &HandleVec(Type, TypeFlags), callee_infos: &HandleVec(Function, FunctionInfo)): BlockInfo ! FuncValidationErr;
    fn validateBlock(_: auto, allocator: std.mem.Allocator, module: &Module, func: &Function, block: &Block, resolved: &HandleVec(Expression, TypeResolution), type_flags: &HandleVec(Type, TypeFlags), callee_infos: &HandleVec(Function, FunctionInfo), in_scope: &mut HandleSet(Expression), abilities: BlockAbilities, return_type: Handle(Type)?): BlockInfo ! FuncValidationErr;
    fn validateBarrierStmt(_: auto, barrier: Barrier): ShaderStages ! FuncValidationErr;
    fn validateStoreStmt(_: auto, module: &Module, resolved: &HandleVec(Expression, TypeResolution), type_flags: &HandleVec(Type, TypeFlags), pointer: Handle(Expression), value: Handle(Expression)): void ! FuncValidationErr;
    fn validateImageStoreStmt(_: auto, module: &Module, resolved: &HandleVec(Expression, TypeResolution), image: Handle(Expression), coordinate: Handle(Expression), value: Handle(Expression)): void ! FuncValidationErr;
    fn validateAtomicStmt(_: auto, module: &Module, resolved: &HandleVec(Expression, TypeResolution), in_scope: &mut HandleSet(Expression), pointer: Handle(Expression), fun: AtomicFunction, value: Handle(Expression), result: Handle(Expression)?): void ! FuncValidationErr;
    fn validateImageAtomicStmt(_: auto, module: &Module, resolved: &HandleVec(Expression, TypeResolution), image: Handle(Expression), value: Handle(Expression)): void ! FuncValidationErr;
    fn validateWorkGroupUniformLoadStmt(_: auto, module: &Module, resolved: &HandleVec(Expression, TypeResolution), in_scope: &mut HandleSet(Expression), pointer: Handle(Expression), result: Handle(Expression)): void ! FuncValidationErr;
    fn validateCallStmt(_: auto, module: &Module, resolved: &HandleVec(Expression, TypeResolution), callee_infos: &HandleVec(Function, FunctionInfo), in_scope: &mut HandleSet(Expression), callee_h: Handle(Function), arguments: &[]Handle(Expression), result: Handle(Expression)?): ShaderStages ! FuncValidationErr;
}

export enum ComposeError {
    Type,
    ComponentCount { given: u32, expected: u32 },
    ComponentType { index: u32 }
}

export fn validateCompose(self_ty_handle: Handle(Type), types: &UniqueArena(Type), components: &[]TypeResolution, err_out: &mut OptComposeError): void ! ComposeErr;
export class ImmediateSlotsOverflowError {
    size: u64,
    fn formatBuf(buf: []u8): string;
}

export class ImmediateSlots {
    bits: u64,
    fn empty(): ImmediateSlots;
    fn fromRaw(raw: u64): ImmediateSlots;
    fn fromRange(offset: u32, size_bytes: u32): ImmediateSlots ! ImmediateSlotsErr;
    fn fromType(ty: TypeInner, types: &UniqueArena(Type), layouter: &Layouter): ImmediateSlots ! ImmediateSlotsErr;
    fn fromTypeAtOffset(ty: TypeInner, offset: u32, types: &UniqueArena(Type), layouter: &Layouter): ImmediateSlots ! ImmediateSlotsErr;
    fn unionWith(other: ImmediateSlots): ImmediateSlots;
    fn intersection(other: ImmediateSlots): ImmediateSlots;
    fn contains(other: ImmediateSlots): bool;
    fn difference(other: ImmediateSlots): ImmediateSlots;
    fn isEmpty(): bool;
    fn eql(other: ImmediateSlots): bool;
    fn formatBuf(buf: []u8): string;
}

export enum ImmediateUsage {
    Valid { slots: ImmediateSlots, size: u32 },
    Invalid { size: u32 }
}

export class FwdDepError {
    subject_kind: string,
    subject_index: usize,
    depends_on_kind: string,
    depends_on_index: usize,
    fn new(subject_kind: string, subject_index: usize, depends_on_kind: string, depends_on_index: usize): FwdDepError;
    fn formatBuf(buf: []u8): string;
}

export enum InvalidHandleError {
    BadHandle,
    BadRange,
    FwdDep
}

export class HandleValidator {
    last_error: InvalidHandleError?,
    fn init(): HandleValidator;
    fn checkIndex(_: auto, kind: string, index: usize, limit: usize): void ! HandleValidationErr;
    fn checkNoFwdDep(_: auto, subject_kind: string, subject_idx: usize, dep_kind: string, dep_idx: usize, limit: usize): void ! HandleValidationErr;
    fn checkRange(_: auto, kind: string, range: Range(Expression), limit: usize): void ! HandleValidationErr;
    fn validateModule(_: auto, module: &Module): void ! HandleValidationErr;
    fn validateTypes(_: auto, module: &Module): void ! HandleValidationErr;
    fn validateGlobalExpressions(_: auto, module: &Module): void ! HandleValidationErr;
    fn validateConstants(_: auto, module: &Module): void ! HandleValidationErr;
    fn validateOverrides(_: auto, module: &Module): void ! HandleValidationErr;
    fn validateGlobalVariables(_: auto, module: &Module): void ! HandleValidationErr;
    fn validateFunctions(_: auto, module: &Module): void ! HandleValidationErr;
    fn validateEntryPoints(_: auto, module: &Module): void ! HandleValidationErr;
    fn validateFunctionHandles(_: auto, module: &Module, func: &Function, func_limit: usize): void ! HandleValidationErr;
    fn validateExprHandles(_: auto, module: &Module, func_opt: (&Function)?, expr: Expression, expr_idx: usize, arena_len: usize, is_global: bool): void ! HandleValidationErr;
    fn validateBlockHandles(_: auto, module: &Module, func: &Function, block: &Block, func_limit: usize): void ! HandleValidationErr;
    fn validateSpecialTypes(_: auto, module: &Module): void ! HandleValidationErr;
    fn validateDiagnosticFilters(_: auto, module: &Module): void ! HandleValidationErr;
}

export enum VaryingError {
    InvalidType,
    NotIOShareableType,
    InvalidInterpolationInStage { interpolation: Interpolation, stage: ShaderStage },
    InvalidInterpolationSamplingCombination { interpolation: Interpolation, sampling: Sampling },
    InvalidInterpolationForInteger,
    MissingInterpolation,
    InvalidBuiltInStage,
    InvalidBuiltInType { built_in: BuiltIn, ty: Handle(Type) },
    MissingBinding,
    MemberMissingBinding,
    BindingCollision,
    BindingCollisionBlendSrc,
    DuplicateBuiltIn,
    UnsupportedCapability,
    InvalidBlendSrcIndex { location: u32, blend_src: u32 },
    IncompleteBlendSrcUsage,
    InvalidBlendSrcWithOtherBindings,
    BlendSrcOutputTypeMismatch { blend_src_0_type: Handle(Type), blend_src_1_type: Handle(Type) },
    BlendSrcNotOnStructMember,
    InvalidMultiDimensionalSubgroupBuiltIn,
    InvalidPerPrimitive,
    MissingPerPrimitive,
    PerVertexNotArrayOfThree,
    InvalidPerVertexSampling
}

export enum InterfaceError {
    Conflict,
    MissingVertexOutputPosition,
    UnexpectedEarlyDepthTest,
    UnexpectedWorkgroupSize,
    OutOfRangeWorkgroupSize,
    ForbiddenStageOperations,
    InvalidGlobalUsage { handle: Handle(GlobalVariable), usage: GlobalUse },
    MoreThanOneImmediateUsed,
    BindingCollision,
    Argument { index: u32, err: VaryingError },
    Result,
    UnsupportedCapability,
    ExpectedMeshShaderAttributes,
    UnexpectedMeshShaderAttributes,
    UnexpectedTaskPayload,
    TaskPayloadWrongAddressSpace,
    WrongTaskPayloadUsed,
    WrongTaskShaderEntryResult,
    ExpectedTaskPayload,
    BadMeshOutputVariableType,
    UnexpectedMeshShaderEntryResult,
    InvalidMeshOutputType,
    InvalidMeshPrimitiveOutputType,
    WrongMeshOutputAddressSpace,
    TaskPayloadTooSmall,
    RayPayloadInInvalidStage,
    IncomingRayPayloadInInvalidStage,
    UnexpectedComputeShaderEntryResult
}

export fn storageUsage(access: StorageAccess): GlobalUse;
export enum MeshOutputType {
    None,
    VertexOutput,
    PrimitiveOutput
}

export class VaryingContext {
    stage: ShaderStage,
    output: bool,
    types: &UniqueArena(Type),
    type_flags: &HandleVec(Type, TypeFlags),
    capabilities: Capabilities,
    flags: ValidationFlags,
    mesh_output_type: MeshOutputType,
    has_task_payload: bool,
    used_locations: std.ArrayListUnmanaged(u32),
    used_built_ins: std.ArrayListUnmanaged(BuiltIn),
    dual_source_blending: bool,
    last_error: VaryingError?,
    fn init(stage: ShaderStage, output: bool, types: &UniqueArena(Type), type_flags: &HandleVec(Type, TypeFlags), capabilities: Capabilities, flags: ValidationFlags): VaryingContext;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn hasLocation(loc: u32): bool;
    fn recordLocation(_: auto, allocator: std.mem.Allocator, loc: u32): void ! InterfaceErr;
    fn hasBuiltIn(bi: BuiltIn): bool;
    fn recordBuiltIn(_: auto, allocator: std.mem.Allocator, bi: BuiltIn): void ! InterfaceErr;
    fn validateBinding(_: auto, allocator: std.mem.Allocator, ep: &EntryPoint, ty: Handle(Type), binding: Binding, on_struct_member: bool): void ! InterfaceErr;
    fn validateBuiltIn(_: auto, allocator: std.mem.Allocator, ep: &EntryPoint, ty: Handle(Type), inner: TypeInner, bi: BuiltIn): void ! InterfaceErr;
    fn validateLocation(_: auto, allocator: std.mem.Allocator, ty: Handle(Type), inner: TypeInner, location: u32, interpolation: Interpolation?, sampling: Sampling?, blend_src: u32?, per_primitive: bool, on_struct_member: bool): void ! InterfaceErr;
    fn validateVarying(_: auto, allocator: std.mem.Allocator, ep: &EntryPoint, ty: Handle(Type), binding: Binding?): void ! InterfaceErr;
}

export class InterfaceValidator {
    flags: ValidationFlags,
    capabilities: Capabilities,
    last_error: InterfaceError?,
    fn init(flags: ValidationFlags, capabilities: Capabilities): InterfaceValidator;
    fn validateEntryPointInterface(_: auto, allocator: std.mem.Allocator, module: &Module, ep: &EntryPoint, type_flags: &HandleVec(Type, TypeFlags), info: &FunctionInfo): void ! InterfaceErr;
    fn validateEntryPointGlobals(_: auto, allocator: std.mem.Allocator, module: &Module, ep: &EntryPoint, info: &FunctionInfo): void ! InterfaceErr;
    fn validateMeshInfo(_: auto, allocator: std.mem.Allocator, module: &Module, ep: &EntryPoint, type_flags: &HandleVec(Type, TypeFlags), mi: MeshStageInfo): void ! InterfaceErr;
}

export class Validator {
    flags: ValidationFlags,
    capabilities: Capabilities,
    layouter: Layouter,
    last_error: ValidationError?,
    fn init(flags: ValidationFlags, capabilities: Capabilities): Validator;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn reset(_: auto);
    fn validate(_: auto, allocator: std.mem.Allocator, module: &Module): !ModuleInfo;
    fn validateType(_: auto, module: &Module, handle: Handle(Type), prev_flags: &HandleVec(Type, TypeFlags)): !TypeFlags;
    fn checkScalarCapability(_: auto, handle: Handle(Type), s: Scalar): !void;
    fn validateConstant(_: auto, module: &Module, handle: Handle(Constant)): !void;
    fn validateOverride(_: auto, module: &Module, handle: Handle(Override)): !void;
    fn validateGlobalVariable(_: auto, allocator: std.mem.Allocator, module: &Module, handle: Handle(GlobalVariable), type_flags: &HandleVec(Type, TypeFlags), seen_bindings: &mut std.ArrayListUnmanaged(ResourceBinding), has_immediate: &mut bool): !void;
    fn validateEntryPoint(_: auto, allocator: std.mem.Allocator, module: &Module, ep: &EntryPoint, type_flags: &HandleVec(Type, TypeFlags), callee_infos: &HandleVec(Function, FunctionInfo), analyzer: &mut FunctionAnalyzer): !FunctionInfo;
    fn validateVaryingBinding(_: auto, allocator: std.mem.Allocator, module: &Module, ep: &EntryPoint, ty_handle: Handle(Type), binding: Binding?, seen_locations: &mut std.ArrayListUnmanaged(u32)): !void;
}

export class ShaderStageMask {
    bits: u8,
    fn empty(): ShaderStageMask;
    fn all(): ShaderStageMask;
    fn vertex(): ShaderStageMask;
    fn fragment(): ShaderStageMask;
    fn compute(): ShaderStageMask;
    fn task(): ShaderStageMask;
    fn mesh(): ShaderStageMask;
    fn computeLike(): ShaderStageMask;
    fn fromStage(stage: ShaderStage): ShaderStageMask;
    fn contains(other: ShaderStageMask): bool;
    fn intersects(other: ShaderStageMask): bool;
    fn intersect(other: ShaderStageMask): ShaderStageMask;
    fn unionWith(other: ShaderStageMask): ShaderStageMask;
    fn isEmpty(): bool;
}

export enum ExprValidErrorKind {
    Ok,
    NotInScope,
    InvalidBaseType,
    InvalidIndexType,
    NegativeIndex,
    IndexOutOfBounds,
    InvalidFunctionArgument,
    InvalidSplatType,
    InvalidSwizzlePattern,
    InvalidSwizzleSize,
    InvalidVectorSize,
    InvalidLoadPointer,
    InvalidUnaryOperand,
    InvalidBinaryOperands,
    InvalidSelectCondition,
    InvalidSelectBranches,
    InvalidDerivativeType,
    InvalidDerivativeStage,
    InvalidRelationalArgument,
    InvalidMathArgumentCount,
    InvalidMathArgumentType,
    InvalidCastSource,
    InvalidCastTarget,
    InvalidArrayLengthArgument,
    InvalidImageType,
    InvalidSamplerType,
    InvalidImageCoordinate,
    InvalidImageLevel,
    InvalidImageDepthRef,
    InvalidImageOffset,
    InvalidImageQuery,
    InvalidComposeType,
    InvalidComposeComponentCount,
    InvalidComposeComponentType,
    InvalidAtomicTarget,
    InvalidSubgroupOperation,
    UnsupportedCapability,
    NonConstExpression,
    ExpectedGlobalVariable,
    ExpectedLocalVariable,
    ExpectedConstant,
    ExpectedOverride
}

export class ExprValidResult {
    kind: ExprValidErrorKind,
    stages: ShaderStageMask,
    message: string,
    fn ok(stages: ShaderStageMask): ExprValidResult;
    fn okAll(): ExprValidResult;
    fn fail(kind: ExprValidErrorKind, msg: string): ExprValidResult;
    fn isOk(): bool;
}

export fn scalarIsNumeric(s: Scalar): bool;
export fn scalarIsInteger(s: Scalar): bool;
export fn scalarIsSigned(s: Scalar): bool;
export fn scalarIsFloat(s: Scalar): bool;
export fn scalarIsAbstract(s: Scalar): bool;
export fn scalarEqual(a: Scalar, b: Scalar): bool;
export fn vectorSizeToU8(sz: VectorSize): u8;
export fn swizzleComponentIndex(c: SwizzleComponent): u8;
export fn validateLiteralValue(lit: Literal): ExprValidResult;
export fn validateUnaryOp(op: UnaryOperator, operand_scalar: Scalar, is_vector: bool, is_matrix: bool): ExprValidResult;
export class BinaryOperandDesc {
    scalar: Scalar,
    vec_size: u8,
    mat_cols: u8,
    mat_rows: u8,
    fn fromScalar(s: Scalar): BinaryOperandDesc;
    fn fromVector(s: Scalar, sz: u8): BinaryOperandDesc;
    fn fromMatrix(s: Scalar, cols: u8, rows: u8): BinaryOperandDesc;
    fn isScalar(): bool;
    fn isVector(): bool;
    fn isMatrix(): bool;
}

export fn validateBinaryOp(op: BinaryOperator, left: BinaryOperandDesc, right: BinaryOperandDesc): ExprValidResult;
export fn validateSelectOp(cond_is_bool: bool, cond_vec_size: u8, accept_vec_size: u8, types_equal: bool): ExprValidResult;
export fn validateDerivativeOp(axis: DerivativeAxis, ctrl: DerivativeControl, expr_scalar: Scalar, is_matrix: bool): ExprValidResult;
export fn validateRelationalOp(fun: RelationalFunction, arg_scalar: Scalar, arg_vec_size: u8): ExprValidResult;
export fn validateSwizzleOp(src_vec_size: u8, dst_size: VectorSize, pattern: [4]SwizzleComponent): ExprValidResult;
export fn validateSplatOp(value_is_scalar: bool, size: VectorSize): ExprValidResult;
export class MathAritySpec {
    min_args: u8,
    max_args: u8,
    requires_float: bool,
    requires_int: bool,
    allows_matrix: bool,
}

export fn mathFunctionArity(fun: MathFunction): MathAritySpec;
export fn validateMathCall(fun: MathFunction, arg_count: u8, arg0_scalar: Scalar, arg0_is_matrix: bool, arg0_vec_size: u8): ExprValidResult;
export fn validateCastOp(src_scalar: Scalar, src_is_matrix: bool, dst_kind: ScalarKind, dst_width: u8?): ExprValidResult;
export fn imageDimCoordComponents(dim: ImageDimension): u8;
export fn validateImageSampleOp(dim: ImageDimension, is_arrayed: bool, is_multisampled: bool, is_depth: bool, coord_vec_size: u8, coord_is_float: bool, has_array_index: bool, has_depth_ref: bool, has_offset: bool, level: SampleLevel, sampler_is_comparison: bool): ExprValidResult;
export fn validateImageLoadOp(dim: ImageDimension, is_arrayed: bool, is_multisampled: bool, coord_vec_size: u8, coord_is_int: bool, has_array_index: bool, has_sample: bool, has_level: bool): ExprValidResult;
export fn validateImageQueryOp(query: ImageQuery, is_multisampled: bool, is_arrayed: bool, is_storage: bool): ExprValidResult;
export enum ComposeTargetKind {
    Vector,
    Matrix,
    Array,
    Struct,
    Other
}

export fn validateComposeOp(target_kind: ComposeTargetKind, expected_count: usize, component_count: usize, flattened_vector_lanes: usize, all_components_match: bool): ExprValidResult;
export fn validateSubgroupOp(op: SubgroupOperation, collective: CollectiveOperation, arg_scalar: Scalar, is_matrix: bool): ExprValidResult;
export fn validateAtomicOp(fun: AtomicFunction, ptr_space: AddressSpace, atomic_scalar: Scalar, value_scalar: Scalar): ExprValidResult;
export class HandleAuditReport {
    checked_handles: usize,
    invalid_handles: usize,
    first_bad_index: u32?,
    first_bad_arena: string,
    fn empty(): HandleAuditReport;
    fn isOk(): bool;
    fn checkIndex(_: auto, arena_name: string, index: u32, arena_len: usize): bool;
    fn checkRange(_: auto, arena_name: string, start: u32, end: u32, arena_len: usize): bool;
    fn checkForwardOnly(_: auto, arena_name: string, parent_idx: u32, child_idx: u32): bool;
}

export class Level {
    depth: usize,
    fn init(depth: usize): Level;
    fn next(): Level;
    fn write(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): !void;
}

export class Components {
    fn letter(c: SwizzleComponent): u8;
    fn writeSwizzle(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), size: VectorSize, pattern: [4]SwizzleComponent): !void;
}

export enum Baked {
    Never = 0,
    Explicit = 1,
    Always = 2
}

export class NeedBakeExpressions {
    set: HandleSet(Expression),
    fn init(): NeedBakeExpressions;
    fn forFunction(allocator: std.mem.Allocator, func: &Function): !NeedBakeExpressions;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clear(_: auto);
    fn insert(_: auto, handle: Handle(Expression)): bool;
    fn contains(handle: Handle(Expression)): bool;
    fn collectFromInfo(_: auto, allocator: std.mem.Allocator, func: &Function, info: &FunctionInfo): !void;
}

export class RayFlag {
    bits: u32,
    fn contains(other: RayFlag): bool;
    fn unionWith(other: RayFlag): RayFlag;
}

export enum FunctionType {
    Function,
    EntryPoint
}

export class FunctionCtx {
    ty: FunctionType,
    info: &FunctionInfo,
    expressions: &Arena(Expression),
    named_expressions: &NamedExpressions,
    fn resolveType(handle: Handle(Expression), types: &UniqueArena(Type)): TypeInner;
    fn resolveTypeResolution(handle: Handle(Expression)): TypeResolution;
    fn isNamed(handle: Handle(Expression)): bool;
}

export class BinaryOperation {
    op: BinaryOperator,
    fn from(op: BinaryOperator): BinaryOperation;
    fn symbol(): string;
    fn precedence(): u8;
}

export class PipelineConstantEntry {
    key: string,
    value: f64,
}

export class PipelineConstants {
    entries: std.ArrayListUnmanaged(PipelineConstantEntry),
    fn init(): PipelineConstants;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn put(_: auto, allocator: std.mem.Allocator, key: string, value: f64): !void;
    fn get(key: string): f64?;
    fn len(): usize;
    fn isEmpty(): bool;
}

export fn processOverrides(allocator: std.mem.Allocator, module: &mut Module, constants: &PipelineConstants, capabilities: Capabilities): !ModuleInfo;
export class ContinueCtx {
    nesting: std.ArrayListUnmanaged(string?),
    next_id: u32,
    fn init(): ContinueCtx;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clear(_: auto);
    fn enterSwitch(_: auto, allocator: std.mem.Allocator, flag_name: string?): !void;
    fn exitSwitch(_: auto): string?;
    fn activeFlag(): string?;
    fn nextFlagId(_: auto): u32;
}

export class DotOptions {
    cfg_only: bool,
}

export fn writeDot(allocator: std.mem.Allocator, module: &Module, info: (&ModuleInfo)?, options: DotOptions): ![]u8;
export enum GlslProfileKind {
    Desktop,
    Embedded
}

export class GlslTargetVersion {
    profile: GlslProfileKind,
    number: u16,
    fn desktop(num: u16): GlslTargetVersion;
    fn embedded(num: u16): GlslTargetVersion;
    fn isEs(): bool;
    fn supportsExplicitLocations(): bool;
    fn supportsComputeShaders(): bool;
    fn supportsStorageBuffers(): bool;
    fn supportsIoLocations(): bool;
    fn supportsPackUnpack4x8(): bool;
    fn supportsDerivativeControl(): bool;
    fn supportsEarlyDepthTest(): bool;
    fn supportsFma(): bool;
    fn formatVersionDirective(allocator: std.mem.Allocator): ![]u8;
}

export fn glslScalarTypeName(s: Scalar): string;
export fn glslVectorTypeName(s: Scalar, sz: VectorSize): string;
export fn glslBuiltInVarName(bi: BuiltIn, stage: ShaderStage): string?;
export fn glslMathFunctionName(fun: MathFunction): string;
export fn glslStorageFormatQualifier(fmt: StorageFormat): string;
export fn glslInterpolationQualifier(interp: Interpolation, sampling: Sampling?): string;
export fn glslAtomicFunctionName(fun: AtomicFunction): string;
export fn glslBarrierCall(barrier: Barrier): string;
export enum Version {
    Desktop,
    Embedded { version: u16, is_webgl: bool }
}

export class WriterFlags {
    bits: u32,
    fn empty(): WriterFlags;
    fn contains(other: WriterFlags): bool;
    fn unionWith(other: WriterFlags): WriterFlags;
}

export class BindingMapEntry {
    resource_binding: ResourceBinding,
    bind_target: u8,
}

export class BindingMap {
    entries: std.ArrayListUnmanaged(BindingMapEntry),
    fn init(): BindingMap;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn insert(_: auto, allocator: std.mem.Allocator, rb: ResourceBinding, target: u8): !void;
    fn get(rb: ResourceBinding): u8?;
    fn len(): usize;
}

export class Options {
    version: Version,
    writer_flags: WriterFlags,
    binding_map: BindingMap,
    zero_initialize_workgroup_memory: bool,
    bounds_check_policies: BoundsCheckPolicies,
    fn init(version: Version): Options;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class PipelineOptions {
    shader_stage: ShaderStage,
    entry_point: string,
    multiview: u32?,
}

export class Features {
    bits: u32,
    fn empty(): Features;
    fn isEmpty(): bool;
    fn contains(other: Features): bool;
    fn unionWith(other: Features): Features;
    fn insert(_: auto, other: Features);
}

export class FeaturesManager {
    features: Features,
    fn init(): FeaturesManager;
    fn request(_: auto, f: Features);
    fn contains(f: Features): bool;
    fn clear(_: auto);
    fn findMissing(version: Version): Features;
    fn checkAvailability(version: Version): !void;
    fn writeExtensions(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), version: Version, flags: WriterFlags): !void;
    fn collectFromModule(_: auto, module: &Module, ep: &EntryPoint, pipeline_options: &PipelineOptions);
    fn collectFromType(_: auto, inner: TypeInner, module: &Module);
    fn collectFromBinding(_: auto, binding: Binding);
    fn collectFromFunction(_: auto, func: &Function);
    fn collectFromBlock(_: auto, block: &Block);
}

export class TextureMapping {
    glsl_name: []u8,
    texture: Handle(GlobalVariable),
    sampler: Handle(GlobalVariable)?,
}

export class UniformReflectionEntry {
    handle: Handle(GlobalVariable),
    glsl_name: []u8,
}

export class VaryingReflectionEntry {
    location: u32,
    glsl_name: []u8,
    is_output: bool,
}

export class ReflectionInfo {
    texture_mapping: std.ArrayListUnmanaged(TextureMapping),
    uniforms: std.ArrayListUnmanaged(UniformReflectionEntry),
    varyings: std.ArrayListUnmanaged(VaryingReflectionEntry),
    uses_first_instance_uniform: bool,
    uses_frag_depth_clamp: bool,
    fn init(): ReflectionInfo;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addTextureMapping(_: auto, allocator: std.mem.Allocator, name: string, texture: Handle(GlobalVariable), sampler: Handle(GlobalVariable)?): !void;
    fn findCombinedSamplerName(texture: Handle(GlobalVariable), sampler: Handle(GlobalVariable)?): string?;
    fn addUniform(_: auto, allocator: std.mem.Allocator, handle: Handle(GlobalVariable), name: string): !void;
    fn addVarying(_: auto, allocator: std.mem.Allocator, location: u32, name: string, is_output: bool): !void;
}

export class VaryingOptions {
    output: bool,
    targeting_webgl: bool,
    draw_parameters: bool,
}

export class ScalarString {
    prefix: string,
    full: string,
}

export fn glslScalar(scalar: Scalar): !ScalarString;
export fn glslBuiltIn(built_in: BuiltIn, options: VaryingOptions): string;
export fn glslStorageFormat(fmt: StorageFormat): !string;
export fn glslInterpolation(interp: Interpolation): string;
export fn glslSampling(samp: Sampling): string?;
export fn glslDimension(dim: ImageDimension): string;
export fn glslAtomicFunction(fun: AtomicFunction): string;
export fn glslAddressSpaceInitializable(space: AddressSpace): bool;
export fn glslStorageAccessQualifier(access: StorageAccess): string?;
export fn glslDerivativeFunction(axis: DerivativeAxis, ctrl: DerivativeControl, version: Version): string;
export enum GlslError {
    FmtError,
    MissingFeatures,
    MultipleFilesNotSupported,
    VersionNotSupported,
    EntryPointNotFound,
    UnsupportedExternal,
    UnsupportedScalar,
    ImageMultipleSamplers,
    Custom,
    Override,
    FirstInstanceNotSupported,
    UnsupportedType,
    UnsupportedExpression,
    UnsupportedStatement
}

export class IdGenerator {
    next_id: u32,
    fn init(): IdGenerator;
    fn generate(_: auto): u32;
}

export class ImmediateItem {
    name: []u8,
    ty: Handle(Type),
    offset: u32,
}

export class VaryingName {
    location: u32,
    stage: ShaderStage,
    is_output: bool,
    fn format(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): !void;
}

export fn isValueInitSupported(module: &Module, ty: Handle(Type)): bool;
export fn glslSupportedCapabilities(): Capabilities;
export fn glslReservedKeywordSet(allocator: std.mem.Allocator): !KeywordSet;
export fn writeGlslSamplerTypeWithComparison(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), dim: ImageDimension, arrayed: bool, img_class: ImageClass, is_comparison: bool): !void;
export fn writeGlslStorageAccess(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), storage_access: StorageAccess): !void;
export fn writeGlslOutputBindingTarget(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), stage: ShaderStage, binding: Binding): !void;
export fn writeGlslPolyfills(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), flags: &GlslPolyfillFlags): !void;
export class GlslWriter {
    out: std.ArrayListUnmanaged(u8),
    body_buf: std.ArrayListUnmanaged(u8),
    module: &Module,
    info: &ModuleInfo,
    options: Options,
    pipeline_options: PipelineOptions,
    policies: BoundsCheckPolicies,
    entry_point_idx: EntryPointIndex,
    namer: Namer,
    names: NameMap,
    layouter: Layouter,
    features: FeaturesManager,
    polyfills: GlslPolyfillFlags,
    need_bake_expressions: NeedBakeExpressions,
    baked_names: std.ArrayListUnmanaged(GlslBakedName),
    combined_samplers: std.ArrayListUnmanaged(CombinedSamplerEntry),
    continue_ctx: ContinueCtx,
    block_id_gen: IdGenerator,
    multiview_active: bool,
    first_instance_polyfill: bool,
    clamp_frag_depth: bool,
    fn init(allocator: std.mem.Allocator, module: &Module, info: &ModuleInfo, options: Options, pipeline_options: PipelineOptions, policies: BoundsCheckPolicies): !GlslWriter;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clearBakedNames(_: auto, allocator: std.mem.Allocator);
    fn registerBakedName(_: auto, allocator: std.mem.Allocator, handle: Handle(Expression), name: []u8): !void;
    fn finish(_: auto, allocator: std.mem.Allocator): ![]u8;
    fn makeExprEmitter(_: auto): GlslExprEmitter;
    fn write(_: auto, allocator: std.mem.Allocator): !ReflectionInfo;
    fn writeHeader(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): !void;
    fn writeStructDecl(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), ty: Handle(Type), members: &[]StructMember): !void;
    fn writeStructBody(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), ty: Handle(Type), members: &[]StructMember, level: Level): !void;
    fn writeGlobalConstant(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), handle: Handle(Constant)): !void;
    fn writeOverrideDecl(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), handle: Handle(Override)): !void;
    fn writeGlobalLayout(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), global: &GlobalVariable): !void;
    fn writeGlobal(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), handle: Handle(GlobalVariable)): !void;
    fn writeSimpleGlobal(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), handle: Handle(GlobalVariable), global: &GlobalVariable, qualifier: string): !void;
    fn writeInterfaceBlock(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), handle: Handle(GlobalVariable), global: &GlobalVariable, block_qual: string, access: StorageAccess): !void;
    fn buildCombinedSamplers(_: auto, allocator: std.mem.Allocator): !void;
    fn scanFunctionCombinedSamplers(_: auto, allocator: std.mem.Allocator, func: &Function): !void;
    fn hasCombinedSamplerForTexture(texture: Handle(GlobalVariable)): bool;
    fn registerCombinedSampler(_: auto, allocator: std.mem.Allocator, texture: Handle(GlobalVariable), sampler: Handle(GlobalVariable)?): !void;
    fn writeCombinedSamplerDecl(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), cs: CombinedSamplerEntry): !void;
    fn writeEntryPointVaryings(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), ep: &EntryPoint): !void;
    fn writeVarying(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), stage: ShaderStage, ty: Handle(Type), binding: Binding, is_output: bool): !bool;
    fn updateExpressionsToBake(_: auto, allocator: std.mem.Allocator, func: &Function, finfo: &FunctionInfo): !void;
    fn writeFunction(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), func_ty: FunctionType, func: &Function, finfo: &FunctionInfo): !void;
    fn writeEntryPointInputUnpacking(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), ep_idx: EntryPointIndex, ep: &EntryPoint, level: Level): !void;
    fn writeInputBindingSource(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), stage: ShaderStage, ty: Handle(Type), binding: Binding): !void;
    fn writeWorkgroupVariablesInitialization(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), level: Level): !void;
    fn writeBlock(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), block: &Block, level: Level, ctx: &FunctionCtx): !void;
    fn writeStmt(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), stmt: Statement, level: Level, ctx: &FunctionCtx): !void;
    fn writeLoopStmt(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), body: &Block, continuing: &Block, break_if: Handle(Expression)?, level: Level, ctx: &FunctionCtx): !void;
    fn writeReturnStmt(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), value: Handle(Expression)?, level: Level, ctx: &FunctionCtx): !void;
    fn writeEntryPointReturnOutput(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), ep: &EntryPoint, res: FunctionResult, val: Handle(Expression), level: Level, ctx: &FunctionCtx): !void;
    fn collectReflectionInfo(_: auto, allocator: std.mem.Allocator): !ReflectionInfo;
    fn collectVaryingReflection(_: auto, allocator: std.mem.Allocator, refl: &mut ReflectionInfo, stage: ShaderStage, ty: Handle(Type), binding: Binding?, is_output: bool): !void;
    fn appendVaryingEntry(_: auto, allocator: std.mem.Allocator, refl: &mut ReflectionInfo, stage: ShaderStage, binding: Binding, is_output: bool): !void;
    fn collectImmediatesItems(_: auto, allocator: std.mem.Allocator, ty: Handle(Type), prefix: string, base_offset: u32, out_items: &mut std.ArrayListUnmanaged(ImmediateItem)): !void;
}

export class GlslOutput {
    source: []u8,
    reflection: ReflectionInfo,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn writeGlslWithReflection(allocator: std.mem.Allocator, module: &Module, info: &ModuleInfo, options: Options, pipeline_options: PipelineOptions, policies: BoundsCheckPolicies): !GlslOutput;
export fn writeGlslString(allocator: std.mem.Allocator, module: &Module, info: &ModuleInfo, options: Options, pipeline_options: PipelineOptions, policies: BoundsCheckPolicies): ![]u8;
export class GlslBakedName {
    handle: Handle(Expression),
    name: []u8,
}

export class CombinedSamplerEntry {
    texture: Handle(GlobalVariable),
    sampler: Handle(GlobalVariable)?,
    name: []u8,
}

export class GlslPolyfillFlags {
    modf_f32: bool,
    modf_f32_vec2: bool,
    modf_f32_vec3: bool,
    modf_f32_vec4: bool,
    frexp_f32: bool,
    frexp_f32_vec2: bool,
    frexp_f32_vec3: bool,
    frexp_f32_vec4: bool,
    extract_bits_i32: bool,
    extract_bits_u32: bool,
    insert_bits_i32: bool,
    insert_bits_u32: bool,
    count_leading_zeros_u32: bool,
    count_trailing_zeros_u32: bool,
    first_leading_bit_i32: bool,
    first_leading_bit_u32: bool,
    first_trailing_bit_i32: bool,
    first_trailing_bit_u32: bool,
    neg_i32: bool,
    div_i32: bool,
    div_u32: bool,
    mod_i32: bool,
    mod_u32: bool,
    f2i32: bool,
    f2u32: bool,
    unpack4xI8: bool,
    unpack4xU8: bool,
    pack4xI8: bool,
    pack4xU8: bool,
    pack4xI8Clamp: bool,
    pack4xU8Clamp: bool,
    dot4I8Packed: bool,
    dot4U8Packed: bool,
    fn empty(): GlslPolyfillFlags;
    fn anyUsed(): bool;
}

export fn glslAppendFmt(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), comptime fmt: string, args: auto): !void;
export fn writeGlslIndent(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), level: Level): !void;
export fn glslVectorSizeU32(size: VectorSize): u32;
export fn glslVectorSizeU8(size: VectorSize): u8;
export fn glslSwizzleChar(comp: SwizzleComponent): u8;
export fn glslSwizzleIndex(comp: SwizzleComponent): u32;
export fn writeGlslVectorType(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), size: VectorSize, scalar: Scalar): !void;
export fn writeGlslMatrixType(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), columns: VectorSize, rows: VectorSize, scalar: Scalar): !void;
export fn writeGlslArraySize(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), base: Handle(Type), size: ArraySize, module: &Module): !void;
export fn writeGlslValueType(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), inner: TypeInner, module: &Module, names: &NameMap): !void;
export fn writeGlslType(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), ty: Handle(Type), module: &Module, names: &NameMap): !void;
export fn writeGlslFullType(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), ty: Handle(Type), module: &Module, names: &NameMap): !void;
export fn writeGlslImageType(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), dim: ImageDimension, arrayed: bool, img_class: ImageClass): !void;
export fn writeGlslZeroInitScalar(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), scalar: Scalar): !void;
export fn writeGlslZeroInitValue(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), ty: Handle(Type), module: &Module, names: &NameMap): !void;
export fn writeGlslLiteral(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), lit: Literal): !void;
export fn getGlslCoordinateVectorSize(dim: ImageDimension, arrayed: bool): u8;
export fn writeGlslConstExpr(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), expr_handle: Handle(Expression), module: &Module, names: &NameMap): !void;
export class GlslExprEmitter {
    module: &Module,
    info: &ModuleInfo,
    options: &Options,
    policies: BoundsCheckPolicies,
    stage: ShaderStage,
    names: &NameMap,
    features: &mut FeaturesManager,
    polyfills: &mut GlslPolyfillFlags,
    need_bake: &NeedBakeExpressions,
    baked_names: &std.ArrayListUnmanaged(GlslBakedName),
    combined_samplers: &std.ArrayListUnmanaged(CombinedSamplerEntry),
    continue_ctx: &mut ContinueCtx,
    multiview_active: bool,
    first_instance_polyfill: bool,
    clamp_frag_depth: bool,
    fn lookupBakedName(handle: Handle(Expression)): string?;
    fn lookupCombinedSampler(texture: Handle(GlobalVariable), sampler: Handle(GlobalVariable)?): string?;
    fn resolveGlobalHandle(expr_handle: Handle(Expression), ctx: &FunctionCtx): Handle(GlobalVariable)?;
    fn writeNameKey(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), key: NameKey): !void;
    fn writeExpr(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), expr_handle: Handle(Expression), ctx: &FunctionCtx): !void;
    fn writeExprUncached(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), expr_handle: Handle(Expression), ctx: &FunctionCtx): !void;
    fn writeAccessExpr(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), base: Handle(Expression), index: Handle(Expression), ctx: &FunctionCtx): !void;
    fn writeAccessIndexExpr(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), base: Handle(Expression), index: u32, ctx: &FunctionCtx): !void;
    fn writeUnaryExpr(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), op: UnaryOperator, inner_e: Handle(Expression), ctx: &FunctionCtx): !void;
    fn writeBinaryExpr(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), op: BinaryOperator, left: Handle(Expression), right: Handle(Expression), ctx: &FunctionCtx): !void;
    fn writeSelectExpr(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), condition: Handle(Expression), accept: Handle(Expression), reject: Handle(Expression), ctx: &FunctionCtx): !void;
    fn writeRelationalExpr(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), fun: RelationalFunction, argument: Handle(Expression), ctx: &FunctionCtx): !void;
    fn writeAsExpr(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), inner_e: Handle(Expression), target: Scalar, ctx: &FunctionCtx): !void;
    fn writeBitcastExpr(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), inner_e: Handle(Expression), ty: Handle(Type), ctx: &FunctionCtx): !void;
    fn writeDotProduct(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), arg: Handle(Expression), arg1: Handle(Expression), ctx: &FunctionCtx): !void;
    fn writeMathExpr(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), fun: MathFunction, arg: Handle(Expression), arg1: Handle(Expression)?, arg2: Handle(Expression)?, arg3: Handle(Expression)?, ctx: &FunctionCtx): !void;
    fn markModfPolyfill(_: auto, inner: TypeInner);
    fn markFrexpPolyfill(_: auto, inner: TypeInner);
    fn writeGlslCall1(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), name: string, arg: Handle(Expression), ctx: &FunctionCtx): !void;
    fn writeGlslCall2(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), name: string, arg: Handle(Expression), arg1: Handle(Expression)?, ctx: &FunctionCtx): !void;
    fn writeGlslCall3(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), name: string, arg: Handle(Expression), arg1: Handle(Expression)?, arg2: Handle(Expression)?, ctx: &FunctionCtx): !void;
    fn writeExprAsInt(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), expr_handle: Handle(Expression), ctx: &FunctionCtx): !void;
    fn writeTextureCoord(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), dim: ImageDimension, coordinate: Handle(Expression), array_index: Handle(Expression)?, depth_ref: Handle(Expression)?, is_int: bool, ctx: &FunctionCtx): !void;
    fn writeImageSample(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), image: Handle(Expression), sampler: Handle(Expression), gather: SwizzleComponent?, coordinate: Handle(Expression), array_index: Handle(Expression)?, offset: Handle(Expression)?, level: SampleLevel, depth_ref: Handle(Expression)?, clamp_to_edge: bool, ctx: &FunctionCtx): !void;
    fn writeImageLoad(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), image: Handle(Expression), coordinate: Handle(Expression), array_index: Handle(Expression)?, sample: Handle(Expression)?, level: Handle(Expression)?, ctx: &FunctionCtx): !void;
    fn writeImageQuery(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), image: Handle(Expression), query: ImageQuery, ctx: &FunctionCtx): !void;
    fn writeImageHandleExpr(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), image: Handle(Expression), ctx: &FunctionCtx): !void;
    fn writeClampedLod(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), image: Handle(Expression), level: Handle(Expression), expr_handle: Handle(Expression), level_indent: Level, ctx: &FunctionCtx): !void;
    fn writeNamedExpr(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), handle: Handle(Expression), level: Level, ctx: &FunctionCtx): !void;
    fn writeImageStore(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), image: Handle(Expression), coordinate: Handle(Expression), array_index: Handle(Expression)?, value: Handle(Expression), level: Level, ctx: &FunctionCtx): !void;
    fn writeAtomicStmt(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), pointer: Handle(Expression), fun: AtomicFunction, value: Handle(Expression), result: Handle(Expression)?, level: Level, ctx: &FunctionCtx): !void;
    fn writeImageAtomic(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), image: Handle(Expression), coordinate: Handle(Expression), array_index: Handle(Expression)?, fun: AtomicFunction, value: Handle(Expression), level: Level, ctx: &FunctionCtx): !void;
    fn writeCallStmt(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), function: Handle(Function), arguments: &[]Handle(Expression), result: Handle(Expression)?, level: Level, ctx: &FunctionCtx): !void;
    fn writeSubgroupGatherStmt(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), mode: GatherMode, argument: Handle(Expression), result: Handle(Expression), level: Level, ctx: &FunctionCtx): !void;
    fn writeSubgroupCollectiveStmt(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), op: SubgroupOperation, collective_op: CollectiveOperation, argument: Handle(Expression), result: Handle(Expression), level: Level, ctx: &FunctionCtx): !void;
    fn writeControlBarrier(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), flags: Barrier, level: Level): !void;
    fn writeMemoryBarrier(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), flags: Barrier, level: Level): !void;
}

export enum HlslShaderModel {
    V5_0,
    V5_1,
    V6_0,
    V6_1,
    V6_2,
    V6_3,
    V6_4,
    V6_5,
    V6_6,
    V6_7
}

export fn hlslScalarTypeName(s: Scalar): string;
export fn hlslBuiltInSemantic(bi: BuiltIn): string?;
export fn hlslInterpolationModifier(interp: Interpolation, sampling: Sampling?): string;
export fn hlslMathIntrinsic(fun: MathFunction): string;
export fn hlslDerivativeIntrinsic(axis: DerivativeAxis, ctrl: DerivativeControl): string;
export fn hlslRelationalIntrinsic(fun: RelationalFunction): string;
export fn hlslSubgroupIntrinsic(op: SubgroupOperation, collective: CollectiveOperation): string;
export fn hlslAtomicIntrinsic(fun: AtomicFunction, is_byte_address_buffer: bool): string;
export fn hlslBarrierCall(barrier: Barrier): string;
export fn hlslTextureTypeName(dim: ImageDimension, arrayed: bool, multisampled: bool, is_rw: bool): string;
export fn hlslStorageFormatElementType(fmt: StorageFormat): string;
export fn formatHlslRegisterBinding(allocator: std.mem.Allocator, reg_kind: u8, reg_index: u32, space_index: u32): ![]u8;
export fn scalarKindToHlslCast(kind: ScalarKind): !string;
export fn scalarKindToHlslCast16Bit(kind: ScalarKind): !string;
export fn scalarToHlslStr(scalar: Scalar): !string;
export fn scalarToHlslIdStr(scalar: Scalar): !string;
export fn scalarToHlslZeroLiteral(scalar: Scalar): !string;
export fn scalarToHlslOneLiteral(scalar: Scalar): !string;
export fn vectorSizeToHlslStr(size: VectorSize): string;
export fn vectorSizeU32(size: VectorSize): u32;
export fn imageDimensionToHlslStr(dim: ImageDimension): string;
export fn imageDimensionCoordCount(dim: ImageDimension): u32;
export fn storageFormatToHlslStr(fmt: StorageFormat): string;
export fn imageSampledKindToHlslStr(kind: ScalarKind): string;
export fn writeHlslImageType(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), dim: ImageDimension, arrayed: bool, img_class: ImageClass): !void;
export fn builtInToHlslStr(builtin: BuiltIn): !string?;
export fn fragDepthSemantic(depth: ConservativeDepth?): string;
export fn interpolationToHlslStr(interp: Interpolation): string?;
export fn samplingToHlslStr(samp: Sampling): string?;
export fn meshTopologyToHlslStr(topo: MeshOutputTopology): !string;
export fn builtInMinShaderModel(builtin: BuiltIn): ShaderModel;
export fn atomicFunctionToHlslSuffix(fun: AtomicFunction): string;
export fn unaryOpToHlslStr(op: UnaryOperator): string;
export fn binaryOpToHlslStr(op: BinaryOperator): string;
export fn relationalFunctionToHlslStr(fun: RelationalFunction): string;
export fn derivativeToHlslStr(axis: DerivativeAxis, ctrl: DerivativeControl): string;
export fn mathFunctionDirectHlslName(fun: MathFunction): string?;
export fn subgroupCollectiveToHlslIntrinsic(op: SubgroupOperation, collective: CollectiveOperation): string?;
export fn gatherModeToHlslIntrinsic(mode: GatherMode): string;
export fn barrierToHlslIntrinsic(barrier: Barrier, is_control: bool): string;
export fn typeInnerIsMatrix(inner: TypeInner): bool;
export fn typeInnerIsMatCx2(inner: TypeInner): bool;
export fn typeInnerSizeHlsl(inner: TypeInner, module: &Module): !u32;
export fn writeHlslTypeId(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), base: Handle(Type), module: &Module, names: &NameMap): !void;
export fn allocHlslTypeId(allocator: std.mem.Allocator, base: Handle(Type), module: &Module, names: &NameMap): ![]u8;
export fn writeHlslRegisterBinding(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), reg_type: u8, target: BindTarget, sm: ShaderModel): !void;
export fn writeHlslSemantic(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), binding: Binding, stage: ShaderStage, is_output: bool, conservative_depth: ConservativeDepth?): !void;
export fn writeHlslBindingModifiers(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), binding: Binding): !void;
export fn writeHlslLiteral(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), lit: Literal): !void;
export fn writeHlslScalarOrVector(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), scalar: Scalar, size: VectorSize?): !void;
export fn writeHlslMatrixType(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), columns: VectorSize, rows: VectorSize, scalar: Scalar, row_major_prefix: bool): !void;
export fn writeHlslMemoryDecorations(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), decorations: MemoryDecorations): !void;
export fn writeHlslStorageBufferType(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), access: StorageAccess): !void;
export fn globalRegisterType(space: AddressSpace, ty_inner: TypeInner): u8;
export fn writeHlslTypePrefix(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), ty: Handle(Type), module: &Module, names: &NameMap): !void;
export fn writeHlslTypeArraySuffix(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), ty: Handle(Type), module: &Module): !void;
export fn writeHlslArrayReturnTypedef(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), ty: Handle(Type), module: &Module, names: &NameMap): !void;
export fn writeWrappedArrayLengthFunctionName(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), key: WrappedArrayLength): !void;
export fn writeWrappedArrayLengthFunction(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), wrapped: &mut Wrapped, key: WrappedArrayLength): !void;
export fn writeWrappedZeroValueFunctionName(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), ty: Handle(Type), module: &Module, names: &NameMap): !void;
export fn writeWrappedZeroValueFunction(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), wrapped: &mut Wrapped, ty: Handle(Type), module: &Module, names: &NameMap): !void;
export fn writeWrappedConstructorFunctionName(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), ty: Handle(Type), module: &Module, names: &NameMap): !void;
export fn writeWrappedConstructorFunction(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), wrapped: &mut Wrapped, ty: Handle(Type), module: &Module, names: &NameMap): !void;
export fn writeExternalTextureParamsStruct(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), wrapped: &mut Wrapped): !void;
export fn writeWrappedImageLoadFunctionName(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), key: WrappedImageLoad): !void;
export fn writeWrappedImageLoadFunction(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), wrapped: &mut Wrapped, key: WrappedImageLoad): !void;
export fn writeWrappedImageSampleFunctionName(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), key: WrappedImageSample): !void;
export fn writeWrappedImageSampleFunction(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), wrapped: &mut Wrapped, key: WrappedImageSample): !void;
export fn writeWrappedImageQueryFunctionName(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), key: WrappedImageQuery): !void;
export fn writeWrappedImageQueryFunction(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), wrapped: &mut Wrapped, key: WrappedImageQuery): !void;
export fn writeWrappedMathFunctionName(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), key: WrappedMathFunction): !void;
export fn writeWrappedMathFunction(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), wrapped: &mut Wrapped, key: WrappedMathFunction, ret_struct_name: string?): !void;
export fn writeWrappedUnaryOpName(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), key: WrappedUnaryOp): !void;
export fn writeWrappedUnaryOp(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), wrapped: &mut Wrapped, key: WrappedUnaryOp): !void;
export fn writeWrappedBinaryOpName(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), key: WrappedBinaryOp): !void;
export fn writeWrappedBinaryOp(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), wrapped: &mut Wrapped, key: WrappedBinaryOp): !void;
export fn writeWrappedCastName(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), key: WrappedCast): !void;
export fn writeWrappedCast(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), wrapped: &mut Wrapped, key: WrappedCast): !void;
export fn writeWrappedBitcastName(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), key: WrappedBitcast): !void;
export fn writeWrappedBitcast(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), wrapped: &mut Wrapped, key: WrappedBitcast): !void;
export fn writeSamplerHeaps(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), wrapped: &mut Wrapped, options: &Options): !void;
export fn writeWrappedSamplerBuffer(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), wrapped: &mut Wrapped, options: &Options, group: u32): !string;
export fn writeWrappedStructMatrixGetFunctionName(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), ty: Handle(Type), member_index: u32, names: &NameMap): !void;
export fn writeWrappedStructMatrixGetFunction(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), wrapped: &mut Wrapped, ty: Handle(Type), member_index: u32, module: &Module, names: &NameMap): !void;
export fn writeWrappedStructMatrixSetFunctionName(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), ty: Handle(Type), member_index: u32, names: &NameMap): !void;
export fn writeWrappedStructMatrixSetFunction(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), wrapped: &mut Wrapped, ty: Handle(Type), member_index: u32, module: &Module, names: &NameMap): !void;
export fn writeWrappedStructMatrixSetVecFunctionName(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), ty: Handle(Type), member_index: u32, names: &NameMap): !void;
export fn writeWrappedStructMatrixSetVecFunction(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), wrapped: &mut Wrapped, ty: Handle(Type), member_index: u32, module: &Module, names: &NameMap): !void;
export fn writeWrappedStructMatrixSetScalarFunctionName(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), ty: Handle(Type), member_index: u32, names: &NameMap): !void;
export fn writeWrappedStructMatrixSetScalarFunction(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), wrapped: &mut Wrapped, ty: Handle(Type), member_index: u32, module: &Module, names: &NameMap): !void;
export fn writeMatCx2TypedefAndFunctions(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), wrapped: &mut Wrapped, columns: VectorSize): !void;
export fn writeRayDescConstructorFunction(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), naga_ray_desc_type: string): !void;
export fn writeCommittedIntersectionFunction(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), intersection_type: string, tracking: bool): !void;
export fn writeCandidateIntersectionFunction(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), intersection_type: string, tracking: bool): !void;
export fn writeRayQueryInitializeStmt(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), level: Level, query_name: string, accel_str: string, desc_str: string, tracking: bool): !void;
export fn writeRayQueryProceedStmt(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), level: Level, query_name: string, result_name: string, tracking: bool): !void;
export fn writeRayQueryGenerateIntersectionStmt(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), level: Level, query_name: string, hit_t_str: string, tracking: bool): !void;
export fn writeRayQueryConfirmIntersectionStmt(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), level: Level, query_name: string, tracking: bool): !void;
export fn writeRayQueryTerminateStmt(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), level: Level, query_name: string, tracking: bool): !void;
export fn writeImmediateWord(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), raw_name: string, word: u32): !void;
export fn writeGlobalImmediate(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), var_name: string, raw_name: string, ty: Handle(Type), target: BindTarget, sm: ShaderModel, module: &Module, names: &NameMap): !void;
export fn writeImmediateScalarLoad(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), raw_name: string, scalar: Scalar, byte_offset: u32): !void;
export fn writeImmediateUnpackStmts(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), level: Level, dst_expr: string, raw_name: string, ty: Handle(Type), byte_offset: u32, module: &Module, names: &NameMap): !void;
export fn writeMeshOutputTopologyAttr(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), topology: MeshOutputTopology): !void;
export fn writeTaskDispatchMeshCall(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), level: Level, grid_expr: string, payload_var: string, limits: TaskDispatchLimits?): !void;
export fn writeEpMeshOutputStruct(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), struct_name: string, ty: Handle(Type), module: &Module, names: &NameMap): !void;
export fn writeEpMeshOutputIndicesParam(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), topology: MeshOutputTopology, max_primitives: u32): !void;
export fn hlslRayMeshAppendFmt(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), comptime fmt: string, args: auto): !void;
export fn writeHlslRayMeshIndent(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), level: Level): !void;
export class RayQueryPoint {
    bits: u32,
    fn contains(other: RayQueryPoint): bool;
    fn unionWith(other: RayQueryPoint): RayQueryPoint;
}

export class RayQueryHelperFlags {
    ray_desc_ctor: bool,
    committed_intersection: bool,
    candidate_intersection: bool,
    committed_vertex_positions: bool,
    candidate_vertex_positions: bool,
    fn empty(): RayQueryHelperFlags;
    fn anyUsed(): bool;
}

export fn writeHlslNotFinite(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), expr: string): !void;
export fn writeHlslIsNan(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), expr: string): !void;
export fn writeHlslContainsFlags(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), expr: string, flags: u32): !void;
export fn writeHlslLessThanTwoTrue(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), conds: &[]string): !void;
export fn writeHlslRayQueryType(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): !void;
export fn writeHlslRayQueryTrackerName(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), base_name: string): !void;
export fn writeRayDescFromRayDescHelper(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), module: &Module, names: &NameMap): !void;
export fn writeCommittedIntersectionHelper(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), module: &Module, names: &NameMap, track_init: bool): !void;
export fn writeCandidateIntersectionHelper(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), module: &Module, names: &NameMap, track_init: bool): !void;
export fn writeRayQueryVertexPositionsHelper(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), committed: bool, track_init: bool): !void;
export fn writeAllRayQueryHelpers(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), module: &Module, names: &NameMap, flags: &RayQueryHelperFlags, track_init: bool): !void;
export fn writeRayQueryInitializeChecked(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), query_str: string, tracker_str: string, accel_str: string, desc_str: string, desc_ty_name: string, track_init: bool, level: Level): !void;
export fn writeRayQueryProceedChecked(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), query_str: string, tracker_str: string, result_name: string, track_init: bool, level: Level): !void;
export fn writeRayQueryGenerateIntersectionChecked(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), query_str: string, tracker_str: string, hit_t_str: string, track_init: bool, level: Level): !void;
export fn writeRayQueryConfirmIntersectionChecked(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), query_str: string, tracker_str: string, track_init: bool, level: Level): !void;
export fn writeRayQueryTerminateChecked(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), query_str: string, tracker_str: string, track_init: bool, level: Level): !void;
export fn writeRayQueryGetIntersectionExpr(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), query_str: string, tracker_str: string, committed: bool): !void;
export fn writeRayQueryVertexPositionsExpr(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), query_str: string, tracker_str: string, committed: bool): !void;
export fn writeRayPipelineStatement(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), fun: RayPipelineFunction, level: Level): !void;
export class NestedEntryPointArgs {
    user_args: std.ArrayListUnmanaged([]u8),
    task_payload: ([]u8)?,
    local_invocation_index: []u8,
    fn init(): NestedEntryPointArgs;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn writeCallArgs(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): !void;
}

export class MeshOutputParamInfo {
    ty_name: []u8,
    arg_name: []u8,
    source_member_name: []u8,
    member_count: u32,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class MeshShaderInterface {
    vertices: MeshOutputParamInfo,
    primitives: MeshOutputParamInfo,
    indices: MeshOutputParamInfo,
    vertex_count_field: []u8,
    primitive_count_field: []u8,
    vertex_struct_ty: Handle(Type)?,
    primitive_struct_ty: Handle(Type)?,
    topology: MeshOutputTopology,
    max_vertices: u32,
    max_primitives: u32,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn meshIndicesElementType(topo: MeshOutputTopology): string;
export fn meshIndicesPerPrimitive(topo: MeshOutputTopology): u32;
export fn entryPointWorkgroupSizeTotal(ep: &EntryPoint): u32;
export fn buildMeshShaderInterface(allocator: std.mem.Allocator, module: &Module, names: &NameMap, ep: &EntryPoint, ep_name: string): !MeshShaderInterface;
export fn writeMeshShaderOutputStructs(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), module: &Module, names: &NameMap, iface: &MeshShaderInterface, shader_model: ShaderModel): !void;
export fn writeMeshShaderWrapper(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), module: &Module, names: &NameMap, ep: &EntryPoint, ep_name: string, nested_name: string, iface: &MeshShaderInterface, args: &NestedEntryPointArgs, has_prior_params: bool, zero_init_wg: bool): !void;
export fn writeTaskShaderWrapper(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), module: &Module, names: &NameMap, ep: &EntryPoint, ep_name: string, nested_name: string, args: &NestedEntryPointArgs, limits: TaskDispatchLimits?): !void;
export enum ResolvedSubAccess {
    Offset,
    Index { expr_text: string, stride: u32 },
    BufferOffset { group: u32, offset_index: u32 }
}

export enum ResolvedStoreValue {
    ExprText,
    TempIndex { depth: usize, index: u32, ty: TypeResolution },
    TempAccess { depth: usize, base: Handle(Type), member_index: u32 },
    TempColumnAccess { depth: usize, base: Handle(Type), member_index: u32, column: u32 }
}

export class StorageAccessChain {
    var_handle: Handle(GlobalVariable),
    steps: std.ArrayListUnmanaged(SubAccess),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn findStorageRootGlobal(module: &Module, expr_handle: Handle(Expression), func_ctx: &FunctionCtx): Handle(GlobalVariable)?;
export fn fillAccessChain(allocator: std.mem.Allocator, module: &Module, options: &Options, expr_handle: Handle(Expression), func_ctx: &FunctionCtx, chain_out: &mut std.ArrayListUnmanaged(SubAccess)): !Handle(GlobalVariable);
export fn computeDynamicAccessStride(base_inner: TypeInner): u32;
export fn computeStaticAccessOffset(base_inner: TypeInner, index: u32): u32;
export fn writeStorageAddress(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), chain: &[]ResolvedSubAccess): !void;
export fn writeStorageLoad(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), module: &Module, names: &NameMap, var_handle: Handle(GlobalVariable), result_ty: TypeResolution, chain: &mut std.ArrayListUnmanaged(ResolvedSubAccess)): !void;
export fn writeStorageStore(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), module: &Module, names: &NameMap, var_handle: Handle(GlobalVariable), value: ResolvedStoreValue, ty_res: TypeResolution, chain: &mut std.ArrayListUnmanaged(ResolvedSubAccess), level: Level, depth: usize): !void;
export fn writeStorageAtomic(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), names: &NameMap, var_handle: Handle(GlobalVariable), fun: AtomicFunction, scalar: Scalar, chain: &[]ResolvedSubAccess, value_text: string, compare_text: string?, result_var_name: string?, result_struct_name: string?, level: Level): !void;
export fn hlslReservedKeywordSet(allocator: std.mem.Allocator): !KeywordSet;
export fn hlslCaseInsensitiveKeywordSet(allocator: std.mem.Allocator): !CaseInsensitiveKeywordSet;
export enum ShaderModel {
    V5_0 = 50,
    V5_1 = 51,
    V6_0 = 60,
    V6_1 = 61,
    V6_2 = 62,
    V6_3 = 63,
    V6_4 = 64,
    V6_5 = 65,
    V6_6 = 66,
    V6_7 = 67,
    V6_8 = 68,
    V6_9 = 69
}

export fn shaderStageToHlslStr(stage: ShaderStage): string;
export fn formatShaderProfile(allocator: std.mem.Allocator, stage: ShaderStage, sm: ShaderModel): ![]u8;
export class BindTarget {
    space: u8,
    register: u32,
    binding_array_size: u32?,
    dynamic_storage_buffer_offsets_index: u32?,
    restrict_indexing: bool,
    fn default(): BindTarget;
    fn init(space: u8, register: u32): BindTarget;
    fn eql(other: BindTarget): bool;
}

export class OffsetsBindTarget {
    space: u8,
    register: u32,
    size: u32,
    fn default(): OffsetsBindTarget;
    fn eql(other: OffsetsBindTarget): bool;
}

export class SamplerIndexBufferKey {
    group: u32,
    fn eql(other: SamplerIndexBufferKey): bool;
}

export class SamplerHeapBindTargets {
    standard_samplers: BindTarget,
    comparison_samplers: BindTarget,
    fn default(): SamplerHeapBindTargets;
    fn eql(other: SamplerHeapBindTargets): bool;
}

export class SamplerIndexBufferBindingEntry {
    key: SamplerIndexBufferKey,
    target: BindTarget,
}

export class SamplerIndexBufferBindingMap {
    entries: std.ArrayListUnmanaged(SamplerIndexBufferBindingEntry),
    fn init(): SamplerIndexBufferBindingMap;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn put(_: auto, allocator: std.mem.Allocator, key: SamplerIndexBufferKey, target: BindTarget): !void;
    fn get(key: SamplerIndexBufferKey): BindTarget?;
}

export class DynamicStorageBufferOffsetEntry {
    group: u32,
    target: OffsetsBindTarget,
}

export class DynamicStorageBufferOffsetsTargets {
    entries: std.ArrayListUnmanaged(DynamicStorageBufferOffsetEntry),
    fn init(): DynamicStorageBufferOffsetsTargets;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn put(_: auto, allocator: std.mem.Allocator, group: u32, target: OffsetsBindTarget): !void;
    fn get(group: u32): OffsetsBindTarget?;
}

export class ExternalTextureBindTarget {
    planes: [3]BindTarget,
    params: BindTarget,
    fn default(): ExternalTextureBindTarget;
}

export class ExternalTextureBindingEntry {
    key: ResourceBinding,
    target: ExternalTextureBindTarget,
}

export class ExternalTextureBindingMap {
    entries: std.ArrayListUnmanaged(ExternalTextureBindingEntry),
    fn init(): ExternalTextureBindingMap;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn put(_: auto, allocator: std.mem.Allocator, key: ResourceBinding, target: ExternalTextureBindTarget): !void;
    fn get(key: ResourceBinding): ExternalTextureBindTarget?;
}

export class TaskDispatchLimits {
    max_mesh_workgroups_per_dim: u32,
    max_mesh_workgroups_total: u32,
}

export class EntryPointSelector {
    stage: ShaderStage,
    name: string,
}

export class EntryPointBinding {
    stage: ShaderStage,
    original_name: string,
    hlsl_name: string?,
    missing_binding: ResourceBinding?,
}

export enum EntryPointNameResult {
    Ok,
    Err
}

export enum HlslError {
    IoError,
    UnsupportedScalar,
    Unimplemented,
    Custom,
    Override,
    ResolveArraySizeError,
    EntryPointNotFound,
    ShaderModelTooLow { reason: string, required: ShaderModel }
}

export class FragmentEntryPoint {
    module: &Module,
    func: &Function,
    fn find(module: &Module, ep_name: string): FragmentEntryPoint?;
}

export class WrappedZeroValue {
    ty: Handle(Type),
    fn eql(other: WrappedZeroValue): bool;
}

export class WrappedArrayLength {
    writable: bool,
    fn eql(other: WrappedArrayLength): bool;
}

export class WrappedImageSample {
    dim: ImageDimension,
    arrayed: bool,
    class: ImageClass,
    clamp_to_edge: bool,
    fn eql(other: WrappedImageSample): bool;
}

export class WrappedImageQuery {
    dim: ImageDimension,
    arrayed: bool,
    class: ImageClass,
    query: WrappedImageQueryKind,
    fn eql(other: WrappedImageQuery): bool;
}

export enum WrappedImageQueryKind {
    Size = 0,
    SizeLevel = 1,
    NumLevels = 2,
    NumLayers = 3,
    NumSamples = 4
}

export class WrappedImageLoad {
    dim: ImageDimension,
    arrayed: bool,
    class: ImageClass,
    multisampled: bool,
    fn eql(other: WrappedImageLoad): bool;
}

export class WrappedConstructor {
    ty: Handle(Type),
    fn eql(other: WrappedConstructor): bool;
}

export enum StructMatrixAccessKind {
    Get = 0,
    Set = 1,
    SetVec = 2,
    SetScalar = 3
}

export class WrappedStructMatrixAccess {
    ty: Handle(Type),
    index: u32,
    kind: StructMatrixAccessKind,
    fn eql(other: WrappedStructMatrixAccess): bool;
}

export class WrappedMatCx2 {
    columns: VectorSize,
    fn eql(other: WrappedMatCx2): bool;
}

export class WrappedMathFunction {
    fun: MathFunction,
    scalar: Scalar,
    size: VectorSize?,
    fn eql(other: WrappedMathFunction): bool;
}

export class WrappedUnaryOp {
    op: UnaryOperator,
    scalar: Scalar,
    size: VectorSize?,
    fn eql(other: WrappedUnaryOp): bool;
}

export class WrappedBinaryOp {
    op: BinaryOperator,
    scalar: Scalar,
    size: VectorSize?,
    fn eql(other: WrappedBinaryOp): bool;
}

export class WrappedCast {
    src_scalar: Scalar,
    dst_scalar: Scalar,
    size: VectorSize?,
    fn eql(other: WrappedCast): bool;
}

export class WrappedBitcast {
    src_scalar: Scalar,
    src_size: VectorSize?,
    dst_scalar: Scalar,
    dst_size: VectorSize?,
    fn eql(other: WrappedBitcast): bool;
}

export enum WrappedType {
    ZeroValue,
    ArrayLength,
    ImageSample,
    ImageQuery,
    ImageLoad,
    ImageLoadScalar,
    Constructor,
    StructMatrixAccess,
    MatCx2,
    Math,
    UnaryOp,
    BinaryOp,
    Cast,
    Bitcast,
    ExternalTextureParams
}

export class SamplerIndexBufferNameEntry {
    key: SamplerIndexBufferKey,
    name: string,
}

export class Wrapped {
    types: std.ArrayListUnmanaged(WrappedType),
    sampler_heaps: bool,
    sampler_index_buffers: std.ArrayListUnmanaged(SamplerIndexBufferNameEntry),
    fn init(): Wrapped;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clear(_: auto, allocator: std.mem.Allocator);
    fn insert(_: auto, allocator: std.mem.Allocator, wt: WrappedType): !bool;
    fn contains(wt: WrappedType): bool;
    fn getSamplerIndexBufferName(key: SamplerIndexBufferKey): string?;
    fn putSamplerIndexBufferName(_: auto, allocator: std.mem.Allocator, key: SamplerIndexBufferKey, name: string): !void;
}

export class EpStructMember {
    name: string,
    ty: Handle(Type),
    binding: Binding,
    index: u32,
}

export class EntryPointInterface {
    stage: ShaderStage,
    arg_struct_name: string?,
    ret_struct_name: string?,
    input_members: std.ArrayListUnmanaged(EpStructMember),
    output_members: std.ArrayListUnmanaged(EpStructMember),
    fn init(stage: ShaderStage): EntryPointInterface;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class EntryPointIoEntry {
    ep_index: usize,
    iface: EntryPointInterface,
}

export enum SubAccess {
    Offset,
    Index { value: Handle(Expression), stride: u32 },
    BufferOffset { group: u32, offset_index: u32 }
}

export enum StoreValue {
    Expression,
    TempIndex { depth: usize, index: u32, ty: TypeInner },
    TempAccess { depth: usize, base: Handle(Type), member_index: u32 }
}

export class MatCx2InStruct {
    columns: VectorSize,
    scalar: Scalar,
}

export class FunctionTaskPayloadEntry {
    func: Handle(Function),
    global: Handle(GlobalVariable),
}

export class ImmediateRawNameEntry {
    global: Handle(GlobalVariable),
    name: string,
}

export fn supportedCapabilities(): Capabilities;
export fn writeHlslGlobalImmediateCbuffer(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), module: &Module, options: &Options, global_handle: Handle(GlobalVariable), raw_name: string, var_name: string, names: &NameMap): !void;
export fn writeHlslImmediatesInitPrologue(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), module: &Module, names: &NameMap, immediate_entries: &[]ImmediateRawNameEntry, level: Level): !void;
export class HlslWriter {
    out: std.ArrayListUnmanaged(u8),
    body_buf: std.ArrayListUnmanaged(u8),
    options: Options,
    pipeline_options: PipelineOptions,
    policies: BoundsCheckPolicies,
    namer: Namer,
    names: NameMap,
    layouter: Layouter,
    wrapped: Wrapped,
    ray_helpers: RayQueryHelperFlags,
    need_bake_expressions: NeedBakeExpressions,
    baked_names: std.ArrayListUnmanaged(HlslBakedName),
    continue_ctx: ContinueCtx,
    entry_point_io: std.ArrayListUnmanaged(EntryPointIoEntry),
    immediate_raw_names: std.ArrayListUnmanaged(ImmediateRawNameEntry),
    needs_special_constants: bool,
    needs_external_texture_params: bool,
    needs_sampler_heaps: bool,
    loop_bound_counter: u32,
    fn init(options: Options, pipeline_options: PipelineOptions, policies: BoundsCheckPolicies): HlslWriter;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clearBakedNames(_: auto, allocator: std.mem.Allocator);
    fn registerBakedName(_: auto, allocator: std.mem.Allocator, handle: Handle(Expression), name: []u8): !void;
    fn finish(_: auto, allocator: std.mem.Allocator): ![]u8;
    fn reset(_: auto, allocator: std.mem.Allocator, module: &Module): !void;
    fn makeExprEmitter(_: auto, module: &Module, info: &ModuleInfo): HlslExprEmitter;
    fn write(_: auto, allocator: std.mem.Allocator, module: &Module, info: &ModuleInfo): !ReflectionInfo;
    fn shouldEmitEntryPoint(ep: &EntryPoint): bool;
    fn scanModuleRequirements(_: auto, module: &Module);
    fn hasOffsetBuiltIn(module: &Module, ep: &EntryPoint): bool;
    fn writeSpecialConstantsCbuffer(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): !void;
    fn writeDynamicStorageBufferOffsetsCbuffers(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): !void;
    fn writeAllWrappedHelpers(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), module: &Module): !void;
    fn writeStruct(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), module: &Module, ty: Handle(Type), members: &[]StructMember): !void;
    fn writeGlobalConstant(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), module: &Module, handle: Handle(Constant)): !void;
    fn writeOverrideDecl(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), module: &Module, handle: Handle(Override)): !void;
    fn writeGlobal(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), module: &Module, handle: Handle(GlobalVariable)): !void;
    fn writeHandleGlobal(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), module: &Module, gv: &GlobalVariable, name: string, ty_inner: TypeInner, bt: BindTarget?): !void;
    fn updateExpressionsToBake(_: auto, allocator: std.mem.Allocator, func: &Function, finfo: &FunctionInfo): !void;
    fn writeFunction(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), module: &Module, info: &ModuleInfo, func_ty: FunctionType, func: &Function, finfo: &FunctionInfo): !void;
    fn writeEntryPoint(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), module: &Module, info: &ModuleInfo, ep_idx: EntryPointIndex, ep: &EntryPoint, finfo: &FunctionInfo): !void;
    fn writeMeshEntryPoint(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), module: &Module, info: &ModuleInfo, ep_idx: EntryPointIndex, ep: &EntryPoint, ep_name: string, finfo: &FunctionInfo): !void;
    fn writeTaskEntryPoint(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), module: &Module, info: &ModuleInfo, ep_idx: EntryPointIndex, ep: &EntryPoint, ep_name: string, finfo: &FunctionInfo): !void;
    fn writeEpOutputStruct(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), module: &Module, stage: ShaderStage, ty: Handle(Type), struct_name: string): !void;
    fn writeLocalVariables(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), module: &Module, info: &ModuleInfo, func_ty: FunctionType, func: &Function, finfo: &FunctionInfo, level: Level): !void;
    fn writeWorkgroupVariablesInitialization(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), module: &Module, level: Level): !void;
    fn writeBlock(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), module: &Module, info: &ModuleInfo, block: &Block, level: Level, ctx: &FunctionCtx): !void;
    fn writeStmt(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), module: &Module, info: &ModuleInfo, stmt: Statement, level: Level, ctx: &FunctionCtx): !void;
    fn writeSwitchStmt(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), module: &Module, info: &ModuleInfo, selector: Handle(Expression), cases: &[]SwitchCase, level: Level, ctx: &FunctionCtx): !void;
    fn writeLoopStmt(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), module: &Module, info: &ModuleInfo, body: &Block, continuing: &Block, break_if: Handle(Expression)?, level: Level, ctx: &FunctionCtx): !void;
    fn writeLoopBoundCheck(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), bound_id: u32?, level: Level): !void;
    fn writeReturnStmt(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), module: &Module, info: &ModuleInfo, value: Handle(Expression)?, level: Level, ctx: &FunctionCtx): !void;
}

export class HlslOutput {
    source: []u8,
    reflection: ReflectionInfo,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn writeHlslWithReflection(allocator: std.mem.Allocator, module: &Module, info: &ModuleInfo, options: Options, pipeline_options: PipelineOptions, policies: BoundsCheckPolicies): !HlslOutput;
export fn writeHlslString(allocator: std.mem.Allocator, module: &Module, info: &ModuleInfo, options: Options, pipeline_options: PipelineOptions, policies: BoundsCheckPolicies): ![]u8;
export class HlslBakedName {
    handle: Handle(Expression),
    name: []u8,
}

export fn hlslAppendFmt(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), comptime fmt: string, args: auto): !void;
export fn writeHlslIndent(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), level: Level): !void;
export fn hlslSwizzleChar(comp: SwizzleComponent): u8;
export fn writeHlslDefaultInit(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), module: &Module, names: &NameMap, ty: Handle(Type)): !void;
export fn writeHlslValueType(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), module: &Module, names: &NameMap, inner: TypeInner): !void;
export fn writeHlslConstExpr(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), module: &Module, names: &NameMap, expr_handle: Handle(Expression)): !void;
export class HlslExprEmitter {
    module: &Module,
    info: &ModuleInfo,
    options: &Options,
    policies: BoundsCheckPolicies,
    names: &NameMap,
    wrapped: &mut Wrapped,
    ray_helpers: &mut RayQueryHelperFlags,
    need_bake: &NeedBakeExpressions,
    baked_names: &std.ArrayListUnmanaged(HlslBakedName),
    continue_ctx: &mut ContinueCtx,
    fn lookupBakedName(handle: Handle(Expression)): string?;
    fn writeNameKey(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), key: NameKey): !void;
    fn renderExprToString(_: auto, allocator: std.mem.Allocator, expr_handle: Handle(Expression), ctx: &FunctionCtx): ![]u8;
    fn resolveSubAccessChain(_: auto, allocator: std.mem.Allocator, chain: &[]SubAccess, ctx: &FunctionCtx, out_resolved: &mut std.ArrayListUnmanaged(ResolvedSubAccess), owned_strings: &mut std.ArrayListUnmanaged([]u8)): !void;
    fn writeExpr(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), expr_handle: Handle(Expression), ctx: &FunctionCtx): !void;
    fn writeExprUncached(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), expr_handle: Handle(Expression), ctx: &FunctionCtx): !void;
    fn writeComposeExpr(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), ty: Handle(Type), components: &[]Handle(Expression), ctx: &FunctionCtx): !void;
    fn writeLoadExpr(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), pointer: Handle(Expression), load_handle: Handle(Expression), ctx: &FunctionCtx): !void;
    fn writeAccessExpr(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), base: Handle(Expression), index: Handle(Expression), ctx: &FunctionCtx): !void;
    fn writeAccessIndexExpr(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), base: Handle(Expression), index: u32, ctx: &FunctionCtx): !void;
    fn writeUnaryExpr(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), op: UnaryOperator, inner_e: Handle(Expression), ctx: &FunctionCtx): !void;
    fn writeBinaryExpr(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), op: BinaryOperator, left: Handle(Expression), right: Handle(Expression), ctx: &FunctionCtx): !void;
    fn writeAsExpr(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), inner_e: Handle(Expression), target: Scalar, ctx: &FunctionCtx): !void;
    fn writeBitcastExpr(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), inner_e: Handle(Expression), ty: Handle(Type), ctx: &FunctionCtx): !void;
    fn writeArrayLengthExpr(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), arr_expr: Handle(Expression), ctx: &FunctionCtx): !void;
    fn writeMathExpr(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), fun: MathFunction, arg: Handle(Expression), arg1: Handle(Expression)?, arg2: Handle(Expression)?, arg3: Handle(Expression)?, ctx: &FunctionCtx): !void;
    fn writeImageSample(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), image: Handle(Expression), sampler: Handle(Expression), gather: SwizzleComponent?, coordinate: Handle(Expression), array_index: Handle(Expression)?, offset: Handle(Expression)?, level: SampleLevel, depth_ref: Handle(Expression)?, clamp_to_edge: bool, ctx: &FunctionCtx): !void;
    fn writeHlslTexCoord(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), dim: ImageDimension, coordinate: Handle(Expression), array_index: Handle(Expression)?, is_int: bool, ctx: &FunctionCtx): !void;
    fn writeImageLoad(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), image: Handle(Expression), coordinate: Handle(Expression), array_index: Handle(Expression)?, sample: Handle(Expression)?, level: Handle(Expression)?, ctx: &FunctionCtx): !void;
    fn writeImageQuery(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), image: Handle(Expression), query: ImageQuery, ctx: &FunctionCtx): !void;
    fn writeNamedExpr(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), handle: Handle(Expression), level: Level, ctx: &FunctionCtx): !void;
    fn writeStoreStmt(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), pointer: Handle(Expression), value: Handle(Expression), level: Level, ctx: &FunctionCtx): !void;
    fn writeImageStoreStmt(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), image: Handle(Expression), coordinate: Handle(Expression), array_index: Handle(Expression)?, value: Handle(Expression), level: Level, ctx: &FunctionCtx): !void;
    fn writeAtomicStmt(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), pointer: Handle(Expression), fun: AtomicFunction, value: Handle(Expression), result: Handle(Expression)?, level: Level, ctx: &FunctionCtx): !void;
    fn writeImageAtomicStmt(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), image: Handle(Expression), coordinate: Handle(Expression), array_index: Handle(Expression)?, fun: AtomicFunction, value: Handle(Expression), level: Level, ctx: &FunctionCtx): !void;
    fn writeCallStmt(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), function: Handle(Function), arguments: &[]Handle(Expression), result: Handle(Expression)?, level: Level, ctx: &FunctionCtx): !void;
    fn writeSubgroupBallotStmt(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), result: Handle(Expression), predicate: Handle(Expression)?, level: Level, ctx: &FunctionCtx): !void;
    fn writeSubgroupGatherStmt(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), mode: GatherMode, argument: Handle(Expression), result: Handle(Expression), level: Level, ctx: &FunctionCtx): !void;
    fn writeSubgroupCollectiveStmt(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), op: SubgroupOperation, collective_op: CollectiveOperation, argument: Handle(Expression), result: Handle(Expression), level: Level, ctx: &FunctionCtx): !void;
    fn writeSubgroupBallotFindBitStmt(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), order: BallotFindBitOrder, argument: Handle(Expression), result: Handle(Expression), level: Level, ctx: &FunctionCtx): !void;
    fn writeRayQueryStmt(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), query: Handle(Expression), fun: RayQueryFunction, level: Level, ctx: &FunctionCtx): !void;
    fn writeRayPipelineStmt(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), fun: RayPipelineFunction, level: Level): !void;
    fn writeControlBarrier(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), flags: Barrier, level: Level): !void;
    fn writeMemoryBarrier(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), flags: Barrier, level: Level): !void;
}

export fn metalIntersectorTy(): string;
export fn writeContainsFlags(writer: &mut MslWriterCore, allocator: std.mem.Allocator, expr: string, flags: u32): !void;
export fn writeNotFinite(writer: &mut MslWriterCore, allocator: std.mem.Allocator, expr: string): !void;
export fn writeIsNan(writer: &mut MslWriterCore, allocator: std.mem.Allocator, expr: string): !void;
export fn formatTrackerName(allocator: std.mem.Allocator, local_name: string): ![]u8;
export fn formatTmaxTrackerName(allocator: std.mem.Allocator, local_name: string): ![]u8;
export fn writeRqGetIntersectionFunction(writer: &mut MslWriterCore, allocator: std.mem.Allocator, module: &Module, committed: bool, options: &Options): !void;
export fn writeRayQueryStmt(writer: &mut MslWriterCore, allocator: std.mem.Allocator, level: Level, context: &ExpressionContext, query: Handle(Expression), fun: RayQueryFunction, comptime put_expr: auto, comptime write_result_assign: auto): !void;
export enum Coord {
    Normalized = 0,
    Pixel = 1
}

export enum Address {
    Repeat = 0,
    MirroredRepeat = 1,
    ClampToEdge = 2,
    ClampToZero = 3,
    ClampToBorder = 4
}

export enum BorderColor {
    TransparentBlack = 0,
    OpaqueBlack = 1,
    OpaqueWhite = 2
}

export enum Filter {
    Nearest = 0,
    Linear = 1
}

export enum CompareFunc {
    Never = 0,
    Less = 1,
    LessEqual = 2,
    Greater = 3,
    GreaterEqual = 4,
    Equal = 5,
    NotEqual = 6,
    Always = 7
}

export class LodRange {
    start: f32,
    end: f32,
    fn init(start: f32, end: f32): LodRange;
    fn eql(other: LodRange): bool;
}

export class InlineSampler {
    coord: Coord,
    address: [3]Address,
    border_color: BorderColor,
    mag_filter: Filter,
    min_filter: Filter,
    mip_filter: Filter?,
    lod_clamp: LodRange?,
    max_anisotropy: u32?,
    compare_func: CompareFunc,
    fn default(): InlineSampler;
    fn eql(other: InlineSampler): bool;
    fn hasUniformAddress(): bool;
    fn usesBorderColor(): bool;
    fn isComparison(): bool;
    fn isAllDefault(): bool;
}

export fn writeInlineSamplerProperties(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), sampler: &InlineSampler, namespace: string, indent: string): !void;
export fn writeInlineSamplerDeclaration(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), name: string, sampler: &InlineSampler, namespace: string, base_indent: string, prop_indent: string): !void;
export enum BindSamplerTarget {
    Resource,
    Inline
}

export class BindExternalTextureTarget {
    planes: [3]Slot,
    params: Slot,
    fn eql(other: BindExternalTextureTarget): bool;
}

export class EntryPointResources {
    resources: BindingMap,
    immediates_buffer: Slot?,
    sizes_buffer: Slot?,
    fn init(): EntryPointResources;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class EntryPointResourceEntry {
    name: string,
    resources: EntryPointResources,
}

export class EntryPointResourceMap {
    entries: std.ArrayListUnmanaged(EntryPointResourceEntry),
    fn init(): EntryPointResourceMap;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn put(_: auto, allocator: std.mem.Allocator, name: string, resources: EntryPointResources): !void;
    fn get(_: auto, name: string): (&EntryPointResources)?;
    fn len(): usize;
}

export class PerStageMap {
    vs: EntryPointResources?,
    fs: EntryPointResources?,
    cs: EntryPointResources?,
    ts: EntryPointResources?,
    ms: EntryPointResources?,
    fn init(): PerStageMap;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn getForStage(_: auto, stage: ShaderStage): (&EntryPointResources)?;
}

export class MslVersion {
    major: u8,
    minor: u8,
    fn init(major: u8, minor: u8): MslVersion;
    fn lt(major: u8, minor: u8): bool;
    fn ge(major: u8, minor: u8): bool;
    fn eql(other: MslVersion): bool;
}

export enum VertexFormat {
    Uint8 = 0,
    Uint8x2 = 1,
    Uint8x4 = 2,
    Sint8 = 3,
    Sint8x2 = 4,
    Sint8x4 = 5,
    Unorm8 = 6,
    Unorm8x2 = 7,
    Unorm8x4 = 8,
    Snorm8 = 9,
    Snorm8x2 = 10,
    Snorm8x4 = 11,
    Uint16 = 12,
    Uint16x2 = 13,
    Uint16x4 = 14,
    Sint16 = 15,
    Sint16x2 = 16,
    Sint16x4 = 17,
    Unorm16 = 18,
    Unorm16x2 = 19,
    Unorm16x4 = 20,
    Snorm16 = 21,
    Snorm16x2 = 22,
    Snorm16x4 = 23,
    Float16 = 24,
    Float16x2 = 25,
    Float16x4 = 26,
    Float32 = 27,
    Float32x2 = 28,
    Float32x3 = 29,
    Float32x4 = 30,
    Uint32 = 31,
    Uint32x2 = 32,
    Uint32x3 = 33,
    Uint32x4 = 34,
    Sint32 = 35,
    Sint32x2 = 36,
    Sint32x3 = 37,
    Sint32x4 = 38,
    Float64 = 39,
    Float64x2 = 40,
    Float64x3 = 41,
    Float64x4 = 42,
    Unorm10_10_10_2 = 43,
    Unorm8x4Bgra = 44
}

export enum VertexBufferStepMode {
    Constant = 0,
    ByVertex = 1,
    ByInstance = 2
}

export class AttributeMapping {
    shader_location: u32,
    offset: u32,
    format: VertexFormat,
}

export class VertexBufferMapping {
    id: u32,
    stride: u32,
    step_mode: VertexBufferStepMode,
    attributes: std.ArrayListUnmanaged(AttributeMapping),
    fn init(id: u32, stride: u32, step_mode: VertexBufferStepMode): VertexBufferMapping;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class BindingArrayLengthEntry {
    binding: ResourceBinding,
    count: u32,
}

export class EntryPointFilter {
    stage: ShaderStage,
    name: string,
}

export enum LocationMode {
    VertexInput = 0,
    VertexOutput = 1,
    FragmentInput = 2,
    FragmentOutput = 3,
    MeshOutput = 4,
    Uniform = 5
}

export enum ResolvedInterpolation {
    CenterPerspective = 0,
    CenterNoPerspective = 1,
    CentroidPerspective = 2,
    CentroidNoPerspective = 3,
    SamplePerspective = 4,
    SampleNoPerspective = 5,
    Flat = 6,
    PerVertex = 7
}

export enum ResolvedBinding {
    BuiltIn,
    Attribute,
    Color { location: u32, blend_src: u32? },
    User { prefix: string, index: u32, interpolation: ResolvedInterpolation? },
    Resource,
    Payload,
    ConservativeDepth
}

export enum ResolvedBindingOrEpError {
    Ok,
    Err
}

export enum EntryPointTranslationResult {
    Ok,
    Err
}

export class TranslationInfo {
    entry_point_names: std.ArrayListUnmanaged(EntryPointTranslationResult),
    fn init(): TranslationInfo;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class EntryPointArgument {
    ty_name: []u8,
    name: []u8,
    binding: []u8,
    init: Handle(Expression)?,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export enum FunctionOrigin {
    Handle,
    EntryPoint
}

export enum WrappedFunction {
    UnaryOp { op: UnaryOperator, ty: TypeInner },
    BinaryOp { op: BinaryOperator, left_ty: TypeInner, right_ty: TypeInner },
    Cast { src_scalar: Scalar, dst_scalar: Scalar, size: VectorSize? },
    Math { fun: MathFunction, arg_ty: TypeInner },
    RayQueryGetIntersection { committed: bool },
    ImageLoadExternal,
    ImageSampleBaseClampToEdge,
    ImageQueryExternal,
    CooperativeLoad { columns: CooperativeSize, rows: CooperativeSize, scalar: Scalar, role: CooperativeRole },
    CooperativeMultiplyAdd { columns: CooperativeSize, rows: CooperativeSize, scalar: Scalar, role: CooperativeRole },
    UnpackVertexFormat { format: VertexFormat, target_scalar: Scalar, target_components: u8 }
}

export class WrappedFunctionSet {
    items: std.ArrayListUnmanaged(WrappedFunction),
    fn init(): WrappedFunctionSet;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clear(_: auto);
    fn contains(wf: WrappedFunction): bool;
    fn insert(_: auto, allocator: std.mem.Allocator, wf: WrappedFunction): !bool;
}

export class HoistSet {
    set: HandleSet(Expression),
    ordered: std.ArrayListUnmanaged(Handle(Expression)),
    fn init(): HoistSet;
    fn forArena(allocator: std.mem.Allocator, arena: &Arena(Expression)): !HoistSet;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clear(_: auto);
    fn insert(_: auto, allocator: std.mem.Allocator, handle: Handle(Expression)): !bool;
    fn contains(handle: Handle(Expression)): bool;
    fn isEmpty(): bool;
    fn count(): usize;
    fn items(): &[]Handle(Expression);
}

export fn isStatementResult(expr: Expression): bool;
export fn fitsInTemporary(module: &Module, info: &FunctionInfo, handle: Handle(Expression)): bool;
export fn isHoistableExpression(module: &Module, info: &FunctionInfo, expr: Expression, handle: Handle(Expression)): bool;
export fn shouldHoistExpression(writer: &MslWriterCore, handle: Handle(Expression), context: &ExpressionContext): bool;
export fn collectBlockDefinitions(allocator: std.mem.Allocator, expressions: &Arena(Expression), block: &Block): !HandleSet(Expression);
export fn collectHoistedExpressions(allocator: std.mem.Allocator, writer: &MslWriterCore, body: &Block, continuing: &Block, break_if: Handle(Expression)?, context: &ExpressionContext): !HoistSet;
export fn hoistContinuingDependencies(writer: &mut MslWriterCore, allocator: std.mem.Allocator, level: Level, body: &Block, continuing: &Block, break_if: Handle(Expression)?, context: &ExpressionContext, comptime put_baked_type: auto): !void;
export class MeshOutputInfo {
    out_vertex_ty_name: []u8,
    out_primitive_ty_name: []u8,
    out_vertex_member_names: std.ArrayListUnmanaged(([]u8)?),
    out_primitive_member_names: std.ArrayListUnmanaged(([]u8)?),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class MeshShaderContext {
    options: &Options,
    ep: &EntryPoint,
    module: &Module,
    mod_info: &ModuleInfo,
    fun_info: &FunctionInfo,
    args: &[]EntryPointArgument,
    local_invocation_index: NameKey?,
    nested_name: string,
    outer_name: string,
    out_mesh_info: (&MeshOutputInfo)?,
    allow_and_force_point_size: bool,
}

export fn meshTopologyToMsl(topology: MeshOutputTopology): string;
export fn meshTopologyIndexCount(topology: MeshOutputTopology): u32;
export fn writeMeshOutputStruct(writer: &mut MslWriterCore, allocator: std.mem.Allocator, mesh_info: &MeshStageInfo, fun_name: string, module: &Module, allow_and_force_point_size: bool, options: &Options): !MeshOutputInfo;
export fn writeMeshShaderHelpers(writer: &mut MslWriterCore, allocator: std.mem.Allocator, ctx: &MeshShaderContext): !void;
export fn writeTaskPayloadWrapper(writer: &mut MslWriterCore, allocator: std.mem.Allocator, ep: &EntryPoint, module: &Module, options: &Options): !void;
export class MeshEntrySetupResult {
    mesh_out_name: ([]u8)?,
    mesh_variable_name: ([]u8)?,
    task_grid_name: ([]u8)?,
    task_result_name: ([]u8)?,
    local_invocation_index: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn writeMeshEntryPointSetup(writer: &mut MslWriterCore, allocator: std.mem.Allocator, ctx: &MeshShaderContext): !MeshEntrySetupResult;
export fn writeSetMeshOutputs(writer: &mut MslWriterCore, allocator: std.mem.Allocator, ctx: &MeshShaderContext, mesh_out_name: string, mesh_variable_name: string, local_invocation_index: string): !void;
export fn writeMeshGridProperties(writer: &mut MslWriterCore, allocator: std.mem.Allocator, grid_name: string, result_name: string, local_invocation_index: string, limits: TaskDispatchLimits?): !void;
export fn writeTaskDispatch(writer: &mut MslWriterCore, allocator: std.mem.Allocator, ctx: &MeshShaderContext): !void;
export enum LevelOfDetail {
    Direct,
    Restricted
}

export class TexelAddress {
    coordinate: Handle(Expression),
    array_index: Handle(Expression)?,
    sample: Handle(Expression)?,
    level: LevelOfDetail?,
}

export fn isExternalImage(ty: TypeInner): bool;
export fn writeClampedLodName(writer: &mut MslWriterCore, allocator: std.mem.Allocator, load: Handle(Expression)): !void;
export fn putLevelOfDetail(writer: &mut MslWriterCore, allocator: std.mem.Allocator, lod: LevelOfDetail, context: &ExpressionContext, comptime put_expr: auto): !void;
export fn putImageCoordinate(writer: &mut MslWriterCore, allocator: std.mem.Allocator, expr: Handle(Expression), context: &ExpressionContext, comptime put_expr: auto): !void;
export fn writeSampleLevel(writer: &mut MslWriterCore, allocator: std.mem.Allocator, image: Handle(Expression), level: SampleLevel, context: &ExpressionContext, comptime put_expr: auto): !void;
export fn writeGatherComponent(writer: &mut MslWriterCore, allocator: std.mem.Allocator, image: Handle(Expression), gather: SwizzleComponent?, has_offset: bool, context: &ExpressionContext): !void;
export fn putImageSample(writer: &mut MslWriterCore, allocator: std.mem.Allocator, image: Handle(Expression), sampler: Handle(Expression), gather: SwizzleComponent?, coordinate: Handle(Expression), array_index: Handle(Expression)?, offset: Handle(Expression)?, level: SampleLevel, depth_ref: Handle(Expression)?, clamp_to_edge: bool, context: &ExpressionContext, comptime put_expr: auto): !void;
export fn putImageSizeQuery(writer: &mut MslWriterCore, allocator: std.mem.Allocator, image: Handle(Expression), level: LevelOfDetail?, kind: ScalarKind, context: &ExpressionContext, comptime put_expr: auto): !void;
export fn putImageQuery(writer: &mut MslWriterCore, allocator: std.mem.Allocator, image: Handle(Expression), query: ImageQuery, context: &ExpressionContext, comptime put_expr: auto): !void;
export fn putImageCoordinateLimits(writer: &mut MslWriterCore, allocator: std.mem.Allocator, image: Handle(Expression), level: LevelOfDetail?, context: &ExpressionContext, comptime put_expr: auto): !void;
export fn putRestrictedScalarImageIndex(writer: &mut MslWriterCore, allocator: std.mem.Allocator, image: Handle(Expression), index: Handle(Expression), limit_method: string, context: &ExpressionContext, comptime put_expr: auto): !void;
export fn putCacheRestrictedLevel(writer: &mut MslWriterCore, allocator: std.mem.Allocator, load: Handle(Expression), image: Handle(Expression), mip_level: Handle(Expression)?, indent: Level, context: &ExpressionContext, comptime put_expr: auto): !void;
export fn putImageBoundsCheck(writer: &mut MslWriterCore, allocator: std.mem.Allocator, image: Handle(Expression), address: &TexelAddress, context: &ExpressionContext, comptime put_expr: auto): !void;
export fn putImageLoad(writer: &mut MslWriterCore, allocator: std.mem.Allocator, load: Handle(Expression), image: Handle(Expression), address: TexelAddress, context: &ExpressionContext, comptime put_expr: auto): !void;
export fn putImageStore(writer: &mut MslWriterCore, allocator: std.mem.Allocator, level: Level, image: Handle(Expression), address: &TexelAddress, value: Handle(Expression), context: &ExpressionContext, comptime put_expr: auto): !void;
export fn putImageAtomic(writer: &mut MslWriterCore, allocator: std.mem.Allocator, level: Level, image: Handle(Expression), address: &TexelAddress, fun: AtomicFunction, value: Handle(Expression), context: &ExpressionContext, comptime put_expr: auto): !void;
export enum AtomicMemoryOrder {
    Relaxed = 0
}

export fn writeAtomicMemoryOrder(writer: &mut MslWriterCore, allocator: std.mem.Allocator, order: AtomicMemoryOrder): !void;
export fn writeAtomicCompareExchangeHelper(writer: &mut MslWriterCore, allocator: std.mem.Allocator, struct_ty: Handle(Type), scalar: Scalar): !void;
export fn putAtomicCompareExchange(writer: &mut MslWriterCore, allocator: std.mem.Allocator, pointer: Handle(Expression), compare: Handle(Expression), value: Handle(Expression), policy: BoundsCheckPolicy, context: &ExpressionContext, comptime put_expr: auto, comptime put_access_chain: auto): !void;
export fn putAtomicLoad(writer: &mut MslWriterCore, allocator: std.mem.Allocator, pointer: Handle(Expression), policy: BoundsCheckPolicy, context: &ExpressionContext, comptime put_access_chain: auto): !void;
export fn putAtomicStore(writer: &mut MslWriterCore, allocator: std.mem.Allocator, level: Level, pointer: Handle(Expression), value: Handle(Expression), policy: BoundsCheckPolicy, context: &ExpressionContext, comptime put_expr: auto, comptime put_access_chain: auto): !void;
export fn putAtomicStatement(writer: &mut MslWriterCore, allocator: std.mem.Allocator, level: Level, pointer: Handle(Expression), fun: AtomicFunction, value: Handle(Expression), result: Handle(Expression)?, context: &ExpressionContext, comptime put_expr: auto, comptime put_access_chain: auto, comptime put_bounds_checks: auto, comptime write_result_assign: auto): !void;
export fn subgroupOpToMsl(collective_op: CollectiveOperation, op: SubgroupOperation): !string;
export fn subgroupGatherModeToMsl(mode: GatherMode): string;
export fn quadSwapDirectionToMsl(dir: Direction): string;
export fn putSubgroupBallot(writer: &mut MslWriterCore, allocator: std.mem.Allocator, level: Level, result: Handle(Expression), predicate: Handle(Expression)?, context: &ExpressionContext, comptime put_expr: auto, comptime write_result_assign: auto): !void;
export fn putSubgroupCollectiveOperation(writer: &mut MslWriterCore, allocator: std.mem.Allocator, level: Level, op: SubgroupOperation, collective_op: CollectiveOperation, argument: Handle(Expression), result: Handle(Expression), context: &ExpressionContext, comptime put_expr: auto, comptime write_result_assign: auto): !void;
export fn putSubgroupGather(writer: &mut MslWriterCore, allocator: std.mem.Allocator, level: Level, mode: GatherMode, argument: Handle(Expression), result: Handle(Expression), context: &ExpressionContext, comptime put_expr: auto, comptime write_result_assign: auto): !void;
export fn putSubgroupBallotFindBit(writer: &mut MslWriterCore, allocator: std.mem.Allocator, level: Level, order: BallotFindBitOrder, argument: Handle(Expression), result: Handle(Expression), context: &ExpressionContext, comptime put_expr: auto, comptime write_result_assign: auto): !void;
export class MslCodeBuffer {
    out: std.ArrayListUnmanaged(u8),
    indent_level: u32,
    fn init(): MslCodeBuffer;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn slice(): &[]u8;
    fn pushIndent(_: auto);
    fn popIndent(_: auto);
    fn writeIndent(_: auto, allocator: std.mem.Allocator): !void;
    fn writeStr(_: auto, allocator: std.mem.Allocator, s: &[]u8): !void;
    fn writeByte(_: auto, allocator: std.mem.Allocator, b: u8): !void;
    fn writeLine(_: auto, allocator: std.mem.Allocator, s: &[]u8): !void;
    fn writeU32(_: auto, allocator: std.mem.Allocator, val: u32): !void;
    fn writeI32(_: auto, allocator: std.mem.Allocator, val: i32): !void;
    fn writeU64(_: auto, allocator: std.mem.Allocator, val: u64): !void;
    fn writeI64(_: auto, allocator: std.mem.Allocator, val: i64): !void;
    fn writeF32(_: auto, allocator: std.mem.Allocator, val: f32): !void;
    fn openBlock(_: auto, allocator: std.mem.Allocator, header: &[]u8): !void;
    fn closeBlock(_: auto, allocator: std.mem.Allocator): !void;
    fn closeBlockSemicolon(_: auto, allocator: std.mem.Allocator): !void;
}

export fn mslUnaryOperatorStr(op: UnaryOperator): string;
export fn mslBinaryOperatorStr(op: BinaryOperator): string;
export fn mslSwizzleChar(c: SwizzleComponent): u8;
export fn mslDerivativeIntrinsic(axis: DerivativeAxis, ctrl: DerivativeControl): string;
export fn mslRelationalIntrinsic(fun: RelationalFunction): string;
export fn mslMathFunctionName(fun: MathFunction): string;
export fn mslBuiltInAttribute(bi: BuiltIn, is_output: bool): string?;
export fn mslInterpolationAttribute(interp: Interpolation, sampling: Sampling?): string;
export fn mslStageKeyword(stage: ShaderStage): string;
export fn mslSubgroupIntrinsic(op: SubgroupOperation, collective: CollectiveOperation): string;
export fn emitMslReturn(buf: &mut MslCodeBuffer, allocator: std.mem.Allocator, expr_str: string?): !void;
export fn emitMslDiscard(buf: &mut MslCodeBuffer, allocator: std.mem.Allocator): !void;
export fn emitMslBreak(buf: &mut MslCodeBuffer, allocator: std.mem.Allocator): !void;
export fn emitMslContinue(buf: &mut MslCodeBuffer, allocator: std.mem.Allocator): !void;
export fn emitMslStore(buf: &mut MslCodeBuffer, allocator: std.mem.Allocator, pointer_expr: string, value_expr: string, needs_deref: bool): !void;
export fn emitMslLocalDecl(buf: &mut MslCodeBuffer, allocator: std.mem.Allocator, type_str: string, var_name: string, init_expr: string?): !void;
export fn emitMslIfHeader(buf: &mut MslCodeBuffer, allocator: std.mem.Allocator, cond_expr: string): !void;
export fn emitMslElseBranch(buf: &mut MslCodeBuffer, allocator: std.mem.Allocator): !void;
export fn emitMslSwitchHeader(buf: &mut MslCodeBuffer, allocator: std.mem.Allocator, selector_expr: string): !void;
export fn emitMslSwitchCaseInt(buf: &mut MslCodeBuffer, allocator: std.mem.Allocator, val: i32, open_brace: bool): !void;
export fn emitMslSwitchCaseUint(buf: &mut MslCodeBuffer, allocator: std.mem.Allocator, val: u32, open_brace: bool): !void;
export fn emitMslSwitchDefault(buf: &mut MslCodeBuffer, allocator: std.mem.Allocator, open_brace: bool): !void;
export fn emitMslLoopOpen(buf: &mut MslCodeBuffer, allocator: std.mem.Allocator, has_continuing: bool, loop_init_var: string): !void;
export fn emitMslLoopContinuingEnd(buf: &mut MslCodeBuffer, allocator: std.mem.Allocator, loop_init_var: string, break_if_expr: string?): !void;
export fn emitMslBarrierStmt(buf: &mut MslCodeBuffer, allocator: std.mem.Allocator, barrier: Barrier): !void;
export fn emitMslAtomicStmt(buf: &mut MslCodeBuffer, allocator: std.mem.Allocator, fun: AtomicFunction, ptr_expr: string, value_expr: string, result_var: string?, compare_expr: string?): !void;
export fn emitMslWorkgroupUniformLoad(buf: &mut MslCodeBuffer, allocator: std.mem.Allocator, result_var: string, ptr_expr: string): !void;
export fn emitMslSubgroupBallot(buf: &mut MslCodeBuffer, allocator: std.mem.Allocator, result_var: string, predicate_expr: string?): !void;
export fn emitMslSubgroupCollective(buf: &mut MslCodeBuffer, allocator: std.mem.Allocator, op: SubgroupOperation, collective: CollectiveOperation, result_var: string, arg_expr: string): !void;
export fn emitMslCallStmt(buf: &mut MslCodeBuffer, allocator: std.mem.Allocator, fn_name: string, args: &[]string, result_var: string?): !void;
export class MslStageParam {
    type_name: string,
    param_name: string,
    attribute: string,
}

export fn emitMslEntryPointSignature(buf: &mut MslCodeBuffer, allocator: std.mem.Allocator, stage: ShaderStage, return_type: string, ep_name: string, params: &[]MslStageParam): !void;
export fn emitMslStageStruct(buf: &mut MslCodeBuffer, allocator: std.mem.Allocator, struct_name: string, fields: &[]MslStageParam): !void;
export fn formatMslResourceAttribute(allocator: std.mem.Allocator, kind_prefix: string, slot_index: u32): ![]u8;
export fn emitMslPolyfillPrelude(buf: &mut MslCodeBuffer, allocator: std.mem.Allocator): !void;
export class ExprNameEntry {
    handle: Handle(Expression),
    name: []u8,
}

export class ExprNameMap {
    entries: std.ArrayListUnmanaged(ExprNameEntry),
    fn init(): ExprNameMap;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clear(_: auto, allocator: std.mem.Allocator);
    fn put(_: auto, allocator: std.mem.Allocator, handle: Handle(Expression), name: []u8): !void;
    fn get(handle: Handle(Expression)): string?;
    fn remove(_: auto, handle: Handle(Expression)): ([]u8)?;
    fn contains(handle: Handle(Expression)): bool;
}

export class StructMemberPad {
    ty: Handle(Type),
    member_index: u32,
    fn eql(other: StructMemberPad): bool;
}

export class MslWriterCore {
    out: std.ArrayListUnmanaged(u8),
    names: NameMap,
    namer: Namer,
    named_expressions: ExprNameMap,
    hoisted_loop_expressions: ExprNameMap,
    need_bake_expressions: HandleSet(Expression),
    wrapped_functions: WrappedFunctionSet,
    struct_member_pads: std.ArrayListUnmanaged(StructMemberPad),
    continue_ctx: ContinueCtx,
    layouter: Layouter,
    put_default_constructible: bool,
    put_argument_buffer_wrapper: bool,
    put_external_texture_wrapper: bool,
    put_sizes_buffer_struct: bool,
    temp_counter: u32,
    fn init(): MslWriterCore;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn resetState(_: auto, allocator: std.mem.Allocator);
    fn writeStr(_: auto, allocator: std.mem.Allocator, s: string): !void;
    fn writeByte(_: auto, allocator: std.mem.Allocator, b: u8): !void;
    fn writeLine(_: auto, allocator: std.mem.Allocator, s: string): !void;
    fn writeNewline(_: auto, allocator: std.mem.Allocator): !void;
    fn writeLevel(_: auto, allocator: std.mem.Allocator, level: Level): !void;
    fn writeU32(_: auto, allocator: std.mem.Allocator, val: u32): !void;
    fn writeUsize(_: auto, allocator: std.mem.Allocator, val: usize): !void;
    fn writeI32(_: auto, allocator: std.mem.Allocator, val: i32): !void;
    fn writeI64(_: auto, allocator: std.mem.Allocator, val: i64): !void;
    fn writeU64(_: auto, allocator: std.mem.Allocator, val: u64): !void;
    fn writeHexU32(_: auto, allocator: std.mem.Allocator, val: u32): !void;
    fn getName(key: NameKey): string;
    fn hasStructMemberPad(ty: Handle(Type), member_index: u32): bool;
    fn markStructMemberPad(_: auto, allocator: std.mem.Allocator, ty: Handle(Type), member_index: u32): !void;
    fn nextTempName(_: auto, allocator: std.mem.Allocator, prefix: string): ![]u8;
}

export class ExpressionContext {
    function: &Function,
    origin: FunctionOrigin,
    info: &FunctionInfo,
    lang_version: MslVersion,
    policies: BoundsCheckPolicies,
    module: &Module,
    mod_info: &ModuleInfo,
    pipeline_options: &PipelineOptions,
    emit_int_div_checks: bool,
    ray_query_initialization_tracking: bool,
    fn resolveType(handle: Handle(Expression)): TypeInner;
    fn resolveTypeResolution(handle: Handle(Expression)): TypeResolution;
    fn isGlobalAccessChain(expr: Handle(Expression)): bool;
    fn structMemberNeedsArrow(base: Handle(Expression)): bool;
    fn imageNeedsLod(image: Handle(Expression)): bool;
    fn chooseBoundsCheckPolicy(base: Handle(Expression)): BoundsCheckPolicy;
    fn accessNeedsCheck(base: Handle(Expression), index: Handle(Expression)?): bool;
    fn getPackedVecKind(expr_handle: Handle(Expression)): Scalar?;
    fn bindingArrayGlobalFromChain(expr: Handle(Expression)): Handle(GlobalVariable)?;
}

export fn scalarToMslName(scalar: Scalar): string;
export fn scalarToMslAtomicName(scalar: Scalar): string;
export fn scalarIsInt(scalar: Scalar): bool;
export fn addressSpaceToMsl(space: AddressSpace): string?;
export fn addressSpaceNeedsAccessQualifier(space: AddressSpace): bool;
export fn storageFormatScalar(fmt: StorageFormat): Scalar;
export fn typeNeedsAlias(ty: &Type): bool;
export fn putNumericType(writer: &mut MslWriterCore, allocator: std.mem.Allocator, scalar: Scalar, dims: &[]VectorSize): !void;
export fn writeTypeInner(writer: &mut MslWriterCore, allocator: std.mem.Allocator, module: &Module, inner: TypeInner, access: StorageAccess): !void;
export fn writeTypeHandle(writer: &mut MslWriterCore, allocator: std.mem.Allocator, module: &Module, handle: Handle(Type), access: StorageAccess, first_time: bool): !void;
export fn writeTypedGlobalVariable(writer: &mut MslWriterCore, allocator: std.mem.Allocator, module: &Module, handle: Handle(GlobalVariable), usage: GlobalUse, reference: bool): !void;
export fn formatTypedGlobalType(writer: &mut MslWriterCore, allocator: std.mem.Allocator, module: &Module, handle: Handle(GlobalVariable), usage: GlobalUse, reference: bool): ![]u8;
export fn shouldPackStructMember(members: &[]StructMember, span: u32, index: usize, module: &Module): Scalar?;
export fn isFragDepth(binding: Binding?): bool;
export fn onlyWritesFragDepth(module: &Module, ep: &EntryPoint): bool;
export fn discardsFragDepth(ep: &EntryPoint): bool;
export fn onlyWritesDiscardedDepth(module: &Module, ep: &EntryPoint): bool;
export fn separate(need_separator: bool): string;
export fn writeMetalHeader(writer: &mut MslWriterCore, allocator: std.mem.Allocator): !void;
export fn writeDefaultConstructible(writer: &mut MslWriterCore, allocator: std.mem.Allocator): !void;
export fn writeNagaBufferLengthsStruct(writer: &mut MslWriterCore, allocator: std.mem.Allocator, module: &Module): !void;
export fn writeTypeDefs(writer: &mut MslWriterCore, allocator: std.mem.Allocator, module: &Module): !void;
export fn writeLiteral(writer: &mut MslWriterCore, allocator: std.mem.Allocator, lit: Literal): !void;
export fn putConstExpression(writer: &mut MslWriterCore, allocator: std.mem.Allocator, expr_handle: Handle(Expression), module: &Module, mod_info: &ModuleInfo, expressions: &Arena(Expression)): !void;
export fn writeGlobalConstants(writer: &mut MslWriterCore, allocator: std.mem.Allocator, module: &Module, mod_info: &ModuleInfo): !void;
export fn writeBarrier(writer: &mut MslWriterCore, allocator: std.mem.Allocator, barrier: Barrier, level: Level): !void;
export fn atomicFunctionToMsl32(fun: AtomicFunction): string;
export fn atomicFunctionToMsl64(fun: AtomicFunction): !string;
export fn getDotWrapperFunctionName(allocator: std.mem.Allocator, scalar: Scalar, size: VectorSize): ![]u8;
export fn writeConvertYuvToRgbAndReturn(writer: &mut MslWriterCore, allocator: std.mem.Allocator, level: Level, y: string, uv: string, params: string): !void;
export fn writeWrappedImageLoad(writer: &mut MslWriterCore, allocator: std.mem.Allocator, module: &Module, fun_info: &FunctionInfo, image: Handle(Expression)): !void;
export fn writeWrappedImageSample(writer: &mut MslWriterCore, allocator: std.mem.Allocator, module: &Module, fun_info: &FunctionInfo, image: Handle(Expression), clamp_to_edge: bool): !void;
export fn writeWrappedImageQuery(writer: &mut MslWriterCore, allocator: std.mem.Allocator, module: &Module, fun_info: &FunctionInfo, image: Handle(Expression), query: ImageQuery): !void;
export fn writeWrappedCooperativeLoad(writer: &mut MslWriterCore, allocator: std.mem.Allocator, columns: CooperativeSize, rows: CooperativeSize, scalar: Scalar, role: CooperativeRole): !void;
export fn writeWrappedCooperativeMultiplyAdd(writer: &mut MslWriterCore, allocator: std.mem.Allocator, columns: CooperativeSize, rows: CooperativeSize, scalar: Scalar, role: CooperativeRole): !void;
export fn vertexFormatUnpackFnName(format: VertexFormat): string;
export fn writeUnpackingFunction(writer: &mut MslWriterCore, allocator: std.mem.Allocator, format: VertexFormat, target_scalar: Scalar, target_components: u8): !void;
export fn writeWrappedFunctions(writer: &mut MslWriterCore, allocator: std.mem.Allocator, module: &Module, func: &Function, fun_info: &FunctionInfo, options: &Options): !void;
export enum DiagnosticLogLevel {
    Info,
    Warn,
    Error
}

export enum DiagnosticAction {
    Ignore,
    LogInfo,
    LogWarn,
    FailError
}

export fn evaluateDiagnosticSeverity(severity: Severity): DiagnosticAction;
export fn standardRuleDefaultSeverity(rule: StandardFilterableTriggeringRule): Severity;
export fn standardRuleName(rule: StandardFilterableTriggeringRule): string;
export fn parseStandardRule(name: string): StandardFilterableTriggeringRule?;
export fn parseDiagnosticSeverity(name: string): Severity?;
export enum ShouldConflictOnFullDuplicate {
    Yes,
    No
}

export class ConflictingDiagnosticRuleError {
    triggering_rule_spans: [2]Span,
    fn new(first: Span, second: Span): ConflictingDiagnosticRuleError;
    fn firstSpan(): Span;
    fn secondSpan(): Span;
    fn formatBuf(buf: []u8): string;
}

export fn triggeringRulesEqual(a: FilterableTriggeringRule, b: FilterableTriggeringRule): bool;
export class DiagnosticFilterMapEntry {
    rule: FilterableTriggeringRule,
    severity: Severity,
    span: Span,
}

export class DiagnosticFilterMap {
    entries: std.ArrayListUnmanaged(DiagnosticFilterMapEntry),
    last_conflict: ConflictingDiagnosticRuleError?,
    fn init(): DiagnosticFilterMap;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clear(_: auto);
    fn add(_: auto, allocator: std.mem.Allocator, diagnostic_filter: DiagnosticFilter, span: Span, should_conflict_on_full_duplicate: ShouldConflictOnFullDuplicate): void ! DiagnosticFilterErr;
    fn isEmpty(): bool;
    fn len(): usize;
    fn get(rule: FilterableTriggeringRule): DiagnosticFilterMapEntry?;
    fn getStandard(rule: StandardFilterableTriggeringRule): Severity?;
    fn collectSpans(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(Span)): !void;
    fn appendToArena(allocator: std.mem.Allocator, arena: &mut Arena(DiagnosticFilterNode), parent: Handle(DiagnosticFilterNode)?): !Handle(DiagnosticFilterNode)?;
}

export fn searchDiagnosticFilter(node: Handle(DiagnosticFilterNode)?, arena: &Arena(DiagnosticFilterNode), triggering_rule: StandardFilterableTriggeringRule): Severity;
export fn searchAnyDiagnosticFilter(node: Handle(DiagnosticFilterNode)?, arena: &Arena(DiagnosticFilterNode), target_rule: FilterableTriggeringRule): Severity?;
export enum ContinueNesting {
    Loop,
    Switch { variable: string, continue_encountered: bool }
}

export enum ExitControlFlow {
    None,
    Continue { variable: string },
    Break { variable: string }
}

export class ContinueForwardCtx {
    stack: std.ArrayListUnmanaged(ContinueNesting),
    owned_names: std.ArrayListUnmanaged([]u8),
    fn init(): ContinueForwardCtx;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clear(_: auto, allocator: std.mem.Allocator);
    fn depth(): usize;
    fn inLoop(): bool;
    fn inForwardingSwitch(): bool;
    fn enterLoop(_: auto, allocator: std.mem.Allocator): void ! ContinueForwardErr;
    fn exitLoop(_: auto): void ! ContinueForwardErr;
    fn enterSwitch(_: auto, allocator: std.mem.Allocator, namer: &mut Namer): string? ! ContinueForwardErr;
    fn exitSwitch(_: auto): ExitControlFlow ! ContinueForwardErr;
    fn continueEncountered(_: auto): string?;
}

export fn formatContinueFlagDecl(buf: []u8, variable: string): string;
export fn formatForwardedContinue(buf: []u8, variable: string): string;
export enum PipelineConstantError {
    MissingValue,
    NotFound,
    SrcNeedsToBeFinite,
    DstRangeTooSmall,
    ConstantEvaluatorError,
    ValidationError,
    NegativeWorkgroupSize,
    NegativeMeshOutputMax,
    InvalidOverrideType
}

export class EntryPointTarget {
    stage: ShaderStage,
    name: string,
    fn new(stage: ShaderStage, name: string): EntryPointTarget;
    fn matches(ep: &EntryPoint): bool;
}

export fn mapValueToLiteral(value: f64, scalar: Scalar): Literal ! PipelineConstError;
export fn expressionNeedsPreEmit(expr: Expression): bool;
export fn parseOverrideIdKey(key: string): u16?;
export fn overrideMatchesKey(ov: Override, key: string): bool;
export fn extractConstU32(module: &Module, expr_h: Handle(Expression)): u32?;
export fn adjustExpr(allocator: std.mem.Allocator, new_pos: &HandleVec(Expression, Handle(Expression)), expr: &mut Expression): !void;
export fn adjustReorderHint(new_pos: &HandleVec(Expression, Handle(Expression)), hint_opt: &mut OptReorderHint);
export fn adjustBlock(new_pos: &HandleVec(Expression, Handle(Expression)), block: &mut Block);
export fn adjustStmt(new_pos: &HandleVec(Expression, Handle(Expression)), stmt: &mut Statement);
export fn filterEmitsInBlock(allocator: std.mem.Allocator, block: &mut Block, expressions: &Arena(Expression)): !void;
export class PipelineConstantProcessor {
    capabilities: Capabilities,
    validation_flags: ValidationFlags,
    last_error: PipelineConstantError?,
    overrides_resolved: usize,
    functions_processed: usize,
    entry_points_retained: usize,
    fn init(flags: ValidationFlags, capabilities: Capabilities): PipelineConstantProcessor;
    fn initAll(): PipelineConstantProcessor;
    fn validateConstantKeys(_: auto, allocator: std.mem.Allocator, module: &Module, pipeline_constants: &PipelineConstants): void ! PipelineConstError;
    fn retainEntryPoint(_: auto, allocator: std.mem.Allocator, module: &mut Module, target: EntryPointTarget);
    fn processOverride(_: auto, allocator: std.mem.Allocator, old_h: Handle(Override), ov: &mut Override, span: Span, pipeline_constants: &PipelineConstants, module: &mut Module, override_map: &mut HandleVec(Override, Handle(Constant)), adjusted_global_expressions: &HandleVec(Expression, Handle(Expression)), adjusted_constant_initializers: &mut HandleSet(Constant), kind_tracker: &mut ExpressionKindTracker): Handle(Constant) ! PipelineConstError;
    fn recordLiteralError(_: auto, e: PipelineConstError, ov_h: Handle(Override));
    fn processFunction(_: auto, allocator: std.mem.Allocator, module: &mut Module, override_map: &HandleVec(Override, Handle(Constant)), layouter: &mut Layouter, function: &mut Function): void ! PipelineConstError;
    fn processWorkgroupSizeOverride(_: auto, module: &Module, adjusted_global_expressions: &HandleVec(Expression, Handle(Expression)), ep: &mut EntryPoint): void ! PipelineConstError;
    fn processMeshShaderOverrides(_: auto, module: &Module, adjusted_global_expressions: &HandleVec(Expression, Handle(Expression)), ep: &mut EntryPoint): void ! PipelineConstError;
    fn revalidate(_: auto, allocator: std.mem.Allocator, module: &Module): ModuleInfo ! PipelineConstError;
    fn process(_: auto, allocator: std.mem.Allocator, module: &mut Module, entry_point: EntryPointTarget?, pipeline_constants: &PipelineConstants): ModuleInfo ! PipelineConstError;
}

export fn processOverridesFull(allocator: std.mem.Allocator, module: &mut Module, entry_point: EntryPointTarget?, pipeline_constants: &PipelineConstants, capabilities: Capabilities): ModuleInfo ! PipelineConstError;
export class OverrideDescriptor {
    handle: Handle(Override),
    id: u16?,
    name: string?,
    scalar: Scalar?,
    has_default: bool,
    span: Span,
    fn formatKey(buf: []u8): string;
    fn isRequired(): bool;
}

export fn collectOverrideDescriptors(allocator: std.mem.Allocator, module: &Module, out: &mut std.ArrayListUnmanaged(OverrideDescriptor)): !void;
export fn countMissingPipelineConstants(module: &Module, pipeline_constants: &PipelineConstants): usize;
export fn needsOverrideProcessing(module: &Module, entry_point: EntryPointTarget?, pipeline_constants: &PipelineConstants): bool;
export fn blockNeedsContinueForwarding(block: &Block): bool;
export fn isSingleBodySwitch(cases: &[]SwitchCase): bool;
export fn checkPendingArrayOverrides(module: &Module, pipeline_constants: &PipelineConstants): bool;
export fn countEmitStatements(block: &Block): usize;
export fn blockHasInvalidPreEmit(block: &Block, expressions: &Arena(Expression)): bool;
export fn buildDiagnosticFilterMap(allocator: std.mem.Allocator, items: &[]DiagnosticFilter, spans: &[]Span, conflict_mode: ShouldConflictOnFullDuplicate): DiagnosticFilterMap ! DiagnosticFilterErr;
export fn mergeDiagnosticFilterMaps(allocator: std.mem.Allocator, parent: &DiagnosticFilterMap, child: &DiagnosticFilterMap): !DiagnosticFilterMap;
export fn validateDiagnosticFilterArena(arena: &Arena(DiagnosticFilterNode)): bool;
export class PipelineSpecializationStats {
    overrides_resolved: usize,
    functions_processed: usize,
    entry_points_retained: usize,
    remaining_overrides: usize,
    global_expressions_count: usize,
    constants_count: usize,
    fn fromProcessor(proc: &PipelineConstantProcessor, module: &Module): PipelineSpecializationStats;
    fn formatBuf(buf: []u8): string;
}

export class SpvTargetVersion {
    major: u8,
    minor: u8,
    fn v1_0(): SpvTargetVersion;
    fn v1_1(): SpvTargetVersion;
    fn v1_2(): SpvTargetVersion;
    fn v1_3(): SpvTargetVersion;
    fn v1_4(): SpvTargetVersion;
    fn v1_5(): SpvTargetVersion;
    fn v1_6(): SpvTargetVersion;
    fn toWord(): u32;
    fn atLeast(maj: u8, min: u8): bool;
    fn supportsGroupNonUniform(): bool;
    fn supportsRuntimeDescriptorArray(): bool;
    fn supportsMeshShading(): bool;
    fn supportsVulkanMemoryModel(): bool;
}

export enum SpvCapabilityCode {
    Matrix = 0,
    Shader = 1,
    Geometry = 2,
    Tessellation = 3,
    Addresses = 4,
    Linkage = 5,
    Float16 = 9,
    Float64 = 10,
    Int64 = 11,
    Int64Atomics = 12,
    ImageBasic = 13,
    Sampled1D = 43,
    Image1D = 44,
    SampledCubeArray = 45,
    SampledBuffer = 46,
    ImageBuffer = 47,
    ImageMSArray = 48,
    StorageImageExtendedFormats = 49,
    ImageQuery = 50,
    DerivativeControl = 51,
    InterpolationFunction = 52,
    TransformFeedback = 53,
    GeometryStreams = 54,
    StorageImageReadWithoutFormat = 55,
    StorageImageWriteWithoutFormat = 56,
    MultiViewport = 57,
    GroupNonUniform = 61,
    GroupNonUniformVote = 62,
    GroupNonUniformArithmetic = 63,
    GroupNonUniformBallot = 64,
    GroupNonUniformShuffle = 65,
    GroupNonUniformShuffleRelative = 66,
    GroupNonUniformClustered = 67,
    GroupNonUniformQuad = 68,
    DrawParameters = 4427,
    MultiView = 4439,
    StorageBuffer16BitAccess = 4433,
    UniformAndStorageBuffer16BitAccess = 4434,
    StoragePushConstant16 = 4435,
    StorageInputOutput16 = 4436,
    DeviceGroup = 4437,
    VariablePointersStorageBuffer = 4441,
    VariablePointers = 4442,
    RayQueryKHR = 4472,
    RayTracingKHR = 4479,
    RuntimeDescriptorArray = 5302,
    VulkanMemoryModel = 5345,
    FragmentBarycentricKHR = 5284,
    MeshShadingEXT = 5283,
    Int8 = 39,
    Int16 = 22,
    ClipDistance = 32,
    CullDistance = 33,
    SampleRateShading = 35,
    ImageCubeArray = 34
}

export fn spvCapabilityForStorageFormat(fmt: StorageFormat): SpvCapabilityCode?;
export fn spvCapabilityForBuiltIn(bi: BuiltIn): SpvCapabilityCode?;
export fn spvCapabilityForScalar(s: Scalar): SpvCapabilityCode?;
export fn spvExtensionForCapability(cap: SpvCapabilityCode, ver: SpvTargetVersion): string?;
export fn spvGlslStd450Opcode(fun: MathFunction, is_signed_int: bool, is_unsigned_int: bool): u32?;
export fn spvExecutionModelForStage(stage: ShaderStage): u32;
export fn spvDimForImageDimension(dim: ImageDimension): u32;
export class SpvRequirementTracker {
    capabilities: std.ArrayListUnmanaged(u32),
    extensions: std.ArrayListUnmanaged(string),
    target_version: SpvTargetVersion,
    fn init(ver: SpvTargetVersion): SpvRequirementTracker;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn requireCapability(_: auto, allocator: std.mem.Allocator, cap: SpvCapabilityCode): !void;
    fn requireExtension(_: auto, allocator: std.mem.Allocator, ext: string): !void;
    fn hasCapability(cap: SpvCapabilityCode): bool;
    fn hasExtension(ext: string): bool;
}

export class SpvVersion {
    major: u8,
    minor: u8,
    fn new(major: u8, minor: u8): SpvVersion;
    fn toWord(): Word;
    fn atLeast(major: u8, minor: u8): bool;
    fn eql(other: SpvVersion): bool;
}

export enum SourceLanguage {
    Unknown = 0,
    ESSL = 1,
    GLSL = 2,
    OpenCL_C = 3,
    OpenCL_CPP = 4,
    HLSL = 5,
    CPP_for_OpenCL = 6,
    SYCL = 7,
    HERO_C = 8,
    NZSL = 9,
    WGSL = 10,
    Slang = 11
}

export enum ExecutionModel {
    Vertex = 0,
    TessellationControl = 1,
    TessellationEvaluation = 2,
    Geometry = 3,
    Fragment = 4,
    GLCompute = 5,
    Kernel = 6,
    TaskNV = 5267,
    MeshNV = 5268,
    RayGenerationKHR = 5313,
    IntersectionKHR = 5314,
    AnyHitKHR = 5315,
    ClosestHitKHR = 5316,
    MissKHR = 5317,
    CallableKHR = 5318,
    TaskEXT = 5364,
    MeshEXT = 5365
}

export enum AddressingModel {
    Logical = 0,
    Physical32 = 1,
    Physical64 = 2,
    PhysicalStorageBuffer64 = 5348
}

export enum MemoryModel {
    Simple = 0,
    GLSL450 = 1,
    OpenCL = 2,
    Vulkan = 3
}

export enum ExecutionMode {
    Invocations = 0,
    SpacingEqual = 1,
    SpacingFractionalEven = 2,
    SpacingFractionalOdd = 3,
    VertexOrderCw = 4,
    VertexOrderCcw = 5,
    PixelCenterInteger = 6,
    OriginUpperLeft = 7,
    OriginLowerLeft = 8,
    EarlyFragmentTests = 9,
    PointMode = 10,
    Xfb = 11,
    DepthReplacing = 12,
    DepthGreater = 14,
    DepthLess = 15,
    DepthUnchanged = 16,
    LocalSize = 17,
    LocalSizeHint = 18,
    InputPoints = 19,
    InputLines = 20,
    InputLinesAdjacency = 21,
    Triangles = 22,
    InputTrianglesAdjacency = 23,
    Quads = 24,
    Isolines = 25,
    OutputVertices = 26,
    OutputPoints = 27,
    OutputLineStrip = 28,
    OutputTriangleStrip = 29,
    VecTypeHint = 30,
    ContractionOff = 31,
    Initializer = 33,
    Finalizer = 34,
    SubgroupSize = 35,
    SubgroupsPerWorkgroup = 36,
    SubgroupsPerWorkgroupId = 37,
    LocalSizeId = 38,
    LocalSizeHintId = 39,
    NonCoherentColorAttachmentReadEXT = 4169,
    NonCoherentDepthAttachmentReadEXT = 4170,
    NonCoherentStencilAttachmentReadEXT = 4171,
    SubgroupUniformControlFlowKHR = 4421,
    PostDepthCoverage = 4446,
    DenormPreserve = 4459,
    DenormFlushToZero = 4460,
    SignedZeroInfNanPreserve = 4461,
    RoundingModeRTE = 4462,
    RoundingModeRTZ = 4463,
    EarlyAndLateFragmentTestsAMD = 5017,
    StencilRefReplacingEXT = 5027,
    OutputLinesEXT = 5269,
    OutputPrimitivesEXT = 5270,
    DerivativeGroupQuadsNV = 5289,
    DerivativeGroupLinearNV = 5290,
    OutputTrianglesEXT = 5298,
    PixelInterlockOrderedEXT = 5366,
    PixelInterlockUnorderedEXT = 5367,
    SampleInterlockOrderedEXT = 5368,
    SampleInterlockUnorderedEXT = 5369,
    ShadingRateInterlockOrderedEXT = 5370,
    ShadingRateInterlockUnorderedEXT = 5371,
    SharedLocalMemorySizeINTEL = 5618
}

export enum StorageClass {
    UniformConstant = 0,
    Input = 1,
    Uniform = 2,
    Output = 3,
    Workgroup = 4,
    CrossWorkgroup = 5,
    Private = 6,
    Function = 7,
    Generic = 8,
    PushConstant = 9,
    AtomicCounter = 10,
    Image = 11,
    StorageBuffer = 12,
    CallableDataKHR = 5328,
    IncomingCallableDataKHR = 5329,
    RayPayloadKHR = 5338,
    HitAttributeKHR = 5339,
    IncomingRayPayloadKHR = 5342,
    ShaderRecordBufferKHR = 5343,
    PhysicalStorageBuffer = 5349,
    TaskPayloadWorkgroupEXT = 5402
}

export enum Dim {
    Dim1D = 0,
    Dim2D = 1,
    Dim3D = 2,
    DimCube = 3,
    DimRect = 4,
    DimBuffer = 5,
    DimSubpassData = 6
}

export enum SamplerAddressingMode {
    None = 0,
    ClampToEdge = 1,
    Clamp = 2,
    Repeat = 3,
    RepeatMirrored = 4
}

export enum SamplerFilterMode {
    Nearest = 0,
    Linear = 1
}

export enum ImageFormat {
    Unknown = 0,
    Rgba32f = 1,
    Rgba16f = 2,
    R32f = 3,
    Rgba8 = 4,
    Rgba8Snorm = 5,
    Rg32f = 6,
    Rg16f = 7,
    R11fG11fB10f = 8,
    R16f = 9,
    Rgba16 = 10,
    Rgb10A2 = 11,
    Rg16 = 12,
    Rg8 = 13,
    R16 = 14,
    R8 = 15,
    Rgba16Snorm = 16,
    Rg16Snorm = 17,
    Rg8Snorm = 18,
    R16Snorm = 19,
    R8Snorm = 20,
    Rgba32i = 21,
    Rgba16i = 22,
    Rgba8i = 23,
    R32i = 24,
    Rg32i = 25,
    Rg16i = 26,
    Rg8i = 27,
    R16i = 28,
    R8i = 29,
    Rgba32ui = 30,
    Rgba16ui = 31,
    Rgba8ui = 32,
    R32ui = 33,
    Rgb10a2ui = 34,
    Rg32ui = 35,
    Rg16ui = 36,
    Rg8ui = 37,
    R16ui = 38,
    R8ui = 39,
    R64ui = 40,
    R64i = 41
}

export class ImageOperands {
    bits: Word,
    fn isEmpty(): bool;
    fn contains(other: ImageOperands): bool;
    fn unionWith(other: ImageOperands): ImageOperands;
    fn toWord(): Word;
}

export enum FPRoundingMode {
    RTE = 0,
    RTZ = 1,
    RTP = 2,
    RTN = 3
}

export enum LinkageType {
    Export = 0,
    Import = 1,
    LinkOnceODR = 2
}

export enum AccessQualifier {
    ReadOnly = 0,
    WriteOnly = 1,
    ReadWrite = 2
}

export enum Decoration {
    RelaxedPrecision = 0,
    SpecId = 1,
    Block = 2,
    BufferBlock = 3,
    RowMajor = 4,
    ColMajor = 5,
    ArrayStride = 6,
    MatrixStride = 7,
    GLSLShared = 8,
    GLSLPacked = 9,
    CPacked = 10,
    BuiltIn = 11,
    NoPerspective = 13,
    Flat = 14,
    Patch = 15,
    Centroid = 16,
    Sample = 17,
    Invariant = 18,
    Restrict = 19,
    Aliased = 20,
    Volatile = 21,
    Constant = 22,
    Coherent = 23,
    NonWritable = 24,
    NonReadable = 25,
    Uniform = 26,
    UniformId = 27,
    SaturatedConversion = 28,
    Stream = 29,
    Location = 30,
    Component = 31,
    Index = 32,
    Binding = 33,
    DescriptorSet = 34,
    Offset = 35,
    XfbBuffer = 36,
    XfbStride = 37,
    FuncParamAttr = 38,
    FPRoundingMode = 39,
    FPFastMathMode = 40,
    LinkageAttributes = 41,
    NoContraction = 42,
    InputAttachmentIndex = 43,
    Alignment = 44,
    MaxByteOffset = 45,
    AlignmentId = 46,
    MaxByteOffsetId = 47,
    NoSignedWrap = 4469,
    NoUnsignedWrap = 4470,
    ExplicitInterpAMD = 4999,
    NonUniform = 5300,
    PerPrimitiveEXT = 5271,
    PerViewNV = 5272,
    PerTaskNV = 5273,
    PerVertexKHR = 5285,
    HlslCounterBufferGOOGLE = 5634,
    HlslSemanticGOOGLE = 5635,
    UserTypeGOOGLE = 5636
}

export class SelectionControl {
    bits: Word,
    fn toWord(): Word;
}

export class LoopControl {
    bits: Word,
    fn toWord(): Word;
}

export class FunctionControl {
    bits: Word,
    fn toWord(): Word;
}

export class MemorySemantics {
    bits: Word,
    fn isEmpty(): bool;
    fn contains(other: MemorySemantics): bool;
    fn unionWith(other: MemorySemantics): MemorySemantics;
    fn toWord(): Word;
}

export class MemoryAccess {
    bits: Word,
    fn isEmpty(): bool;
    fn unionWith(other: MemoryAccess): MemoryAccess;
    fn toWord(): Word;
}

export enum Scope {
    CrossDevice = 0,
    Device = 1,
    Workgroup = 2,
    Subgroup = 3,
    Invocation = 4,
    QueueFamily = 5,
    ShaderCallKHR = 6
}

export enum GroupOperation {
    Reduce = 0,
    InclusiveScan = 1,
    ExclusiveScan = 2,
    ClusteredReduce = 3,
    PartitionedReduceNV = 6,
    PartitionedInclusiveScanNV = 7,
    PartitionedExclusiveScanNV = 8
}

export enum RayQueryIntersectionType {
    Candidate = 0,
    Committed = 1
}

export enum RayQueryCommittedIntersectionType {
    None = 0,
    Triangle = 1,
    Generated = 2
}

export enum RayQueryCandidateIntersectionType {
    Triangle = 0,
    Aabb = 1
}

export enum CooperativeMatrixLayout {
    RowMajorKHR = 0,
    ColumnMajorKHR = 1
}

export enum CooperativeMatrixUse {
    MatrixAKHR = 0,
    MatrixBKHR = 1,
    MatrixAccumulatorKHR = 2
}

export class CooperativeMatrixOperands {
    bits: Word,
    fn unionWith(other: CooperativeMatrixOperands): CooperativeMatrixOperands;
    fn toWord(): Word;
}

export enum Capability {
    Matrix = 0,
    Shader = 1,
    Geometry = 2,
    Tessellation = 3,
    Addresses = 4,
    Linkage = 5,
    Kernel = 6,
    Vector16 = 7,
    Float16Buffer = 8,
    Float16 = 9,
    Float64 = 10,
    Int64 = 11,
    Int64Atomics = 12,
    ImageBasic = 13,
    ImageReadWrite = 14,
    ImageMipmap = 15,
    Pipes = 17,
    Groups = 18,
    DeviceEnqueue = 19,
    LiteralSampler = 20,
    AtomicStorage = 21,
    Int16 = 22,
    TessellationPointSize = 23,
    GeometryPointSize = 24,
    ImageGatherExtended = 25,
    StorageImageMultisample = 27,
    UniformBufferArrayDynamicIndexing = 28,
    SampledImageArrayDynamicIndexing = 29,
    StorageBufferArrayDynamicIndexing = 30,
    StorageImageArrayDynamicIndexing = 31,
    ClipDistance = 32,
    CullDistance = 33,
    ImageCubeArray = 34,
    SampleRateShading = 35,
    ImageRect = 36,
    SampledRect = 37,
    GenericPointer = 38,
    Int8 = 39,
    InputAttachment = 40,
    SparseResidency = 41,
    MinLod = 42,
    Sampled1D = 43,
    Image1D = 44,
    SampledCubeArray = 45,
    SampledBuffer = 46,
    ImageBuffer = 47,
    ImageMSArray = 48,
    StorageImageExtendedFormats = 49,
    ImageQuery = 50,
    DerivativeControl = 51,
    InterpolationFunction = 52,
    TransformFeedback = 53,
    GeometryStreams = 54,
    StorageImageReadWithoutFormat = 55,
    StorageImageWriteWithoutFormat = 56,
    MultiViewport = 57,
    SubgroupDispatch = 58,
    NamedBarrier = 59,
    PipeStorage = 60,
    GroupNonUniform = 61,
    GroupNonUniformVote = 62,
    GroupNonUniformArithmetic = 63,
    GroupNonUniformBallot = 64,
    GroupNonUniformShuffle = 65,
    GroupNonUniformShuffleRelative = 66,
    GroupNonUniformClustered = 67,
    GroupNonUniformQuad = 68,
    ShaderLayer = 69,
    ShaderViewportIndex = 70,
    UniformDecoration = 71,
    FragmentShadingRateKHR = 4422,
    SubgroupBallotKHR = 4423,
    DrawParameters = 4427,
    WorkgroupMemoryExplicitLayoutKHR = 4428,
    WorkgroupMemoryExplicitLayout8BitAccessKHR = 4429,
    WorkgroupMemoryExplicitLayout16BitAccessKHR = 4430,
    SubgroupVoteKHR = 4431,
    StorageBuffer16BitAccess = 4433,
    UniformAndStorageBuffer16BitAccess = 4434,
    StoragePushConstant16 = 4435,
    StorageInputOutput16 = 4436,
    DeviceGroup = 4437,
    MultiView = 4439,
    VariablePointersStorageBuffer = 4441,
    VariablePointers = 4442,
    AtomicStorageOps = 4445,
    SampleMaskPostDepthCoverage = 4447,
    StorageBuffer8BitAccess = 4448,
    UniformAndStorageBuffer8BitAccess = 4449,
    StoragePushConstant8 = 4450,
    DenormPreserve = 4464,
    DenormFlushToZero = 4465,
    SignedZeroInfNanPreserve = 4466,
    RoundingModeRTE = 4467,
    RoundingModeRTZ = 4468,
    RayQueryProvisionalKHR = 4471,
    RayQueryKHR = 4472,
    RayTraversalPrimitiveCullingKHR = 4478,
    RayTracingKHR = 4479,
    Float16ImageAMD = 5008,
    ImageGatherBiasLodAMD = 5009,
    FragmentMaskAMD = 5010,
    StencilExportEXT = 5013,
    ImageReadWriteLodAMD = 5015,
    Int64ImageEXT = 5016,
    ShaderClockKHR = 5055,
    FragmentBarycentricKHR = 5284,
    MeshShadingEXT = 5283,
    ShaderNonUniform = 5301,
    RuntimeDescriptorArray = 5302,
    InputAttachmentArrayDynamicIndexing = 5303,
    UniformTexelBufferArrayDynamicIndexing = 5304,
    StorageTexelBufferArrayDynamicIndexing = 5305,
    UniformBufferArrayNonUniformIndexing = 5306,
    SampledImageArrayNonUniformIndexing = 5307,
    StorageBufferArrayNonUniformIndexing = 5308,
    StorageImageArrayNonUniformIndexing = 5309,
    InputAttachmentArrayNonUniformIndexing = 5310,
    UniformTexelBufferArrayNonUniformIndexing = 5311,
    StorageTexelBufferArrayNonUniformIndexing = 5312,
    RayTracingPositionFetchKHR = 5336,
    RayQueryPositionFetchKHR = 5335,
    VulkanMemoryModel = 5345,
    VulkanMemoryModelDeviceScope = 5346,
    PhysicalStorageBufferAddresses = 5347,
    DemoteToHelperInvocation = 5379,
    ShaderInvocationReorderNV = 5383,
    DotProductInputAll = 6016,
    DotProductInput4x8Bit = 6017,
    DotProductInput4x8BitPacked = 6018,
    DotProduct = 6019,
    CooperativeMatrixKHR = 6022,
    AtomicFloat32AddEXT = 6033,
    AtomicFloat64AddEXT = 6034,
    AtomicFloat16AddEXT = 6095,
    AtomicFloat16MinMaxEXT = 5616,
    AtomicFloat32MinMaxEXT = 5617,
    AtomicFloat64MinMaxEXT = 5618
}

export enum Op {
    Nop = 0,
    Undef = 1,
    SourceContinued = 2,
    Source = 3,
    SourceExtension = 4,
    Name = 5,
    MemberName = 6,
    String = 7,
    Line = 8,
    Extension = 10,
    ExtInstImport = 11,
    ExtInst = 12,
    MemoryModel = 14,
    EntryPoint = 15,
    ExecutionMode = 16,
    Capability = 17,
    TypeVoid = 19,
    TypeBool = 20,
    TypeInt = 21,
    TypeFloat = 22,
    TypeVector = 23,
    TypeMatrix = 24,
    TypeImage = 25,
    TypeSampler = 26,
    TypeSampledImage = 27,
    TypeArray = 28,
    TypeRuntimeArray = 29,
    TypeStruct = 30,
    TypeOpaque = 31,
    TypePointer = 32,
    TypeFunction = 33,
    TypeEvent = 34,
    TypeDeviceEvent = 35,
    TypeReserveId = 36,
    TypeQueue = 37,
    TypePipe = 38,
    TypeForwardPointer = 39,
    ConstantTrue = 41,
    ConstantFalse = 42,
    Constant = 43,
    ConstantComposite = 44,
    ConstantSampler = 45,
    ConstantNull = 46,
    SpecConstantTrue = 48,
    SpecConstantFalse = 49,
    SpecConstant = 50,
    SpecConstantComposite = 51,
    SpecConstantOp = 52,
    Function = 54,
    FunctionParameter = 55,
    FunctionEnd = 56,
    FunctionCall = 57,
    Variable = 59,
    ImageTexelPointer = 60,
    Load = 61,
    Store = 62,
    CopyMemory = 63,
    CopyMemorySized = 64,
    AccessChain = 65,
    InBoundsAccessChain = 66,
    PtrAccessChain = 67,
    ArrayLength = 68,
    GenericPtrMemSemantics = 69,
    InBoundsPtrAccessChain = 70,
    Decorate = 71,
    MemberDecorate = 72,
    DecorationGroup = 73,
    GroupDecorate = 74,
    GroupMemberDecorate = 75,
    VectorExtractDynamic = 77,
    VectorInsertDynamic = 78,
    VectorShuffle = 79,
    CompositeConstruct = 80,
    CompositeExtract = 81,
    CompositeInsert = 82,
    CopyObject = 83,
    Transpose = 84,
    SampledImage = 86,
    ImageSampleImplicitLod = 87,
    ImageSampleExplicitLod = 88,
    ImageSampleDrefImplicitLod = 89,
    ImageSampleDrefExplicitLod = 90,
    ImageSampleProjImplicitLod = 91,
    ImageSampleProjExplicitLod = 92,
    ImageSampleProjDrefImplicitLod = 93,
    ImageSampleProjDrefExplicitLod = 94,
    ImageFetch = 95,
    ImageGather = 96,
    ImageDrefGather = 97,
    ImageRead = 98,
    ImageWrite = 99,
    Image = 100,
    ImageQueryFormat = 101,
    ImageQueryOrder = 102,
    ImageQuerySizeLod = 103,
    ImageQuerySize = 104,
    ImageQueryLod = 105,
    ImageQueryLevels = 106,
    ImageQuerySamples = 107,
    ConvertFToU = 109,
    ConvertFToS = 110,
    ConvertSToF = 111,
    ConvertUToF = 112,
    UConvert = 113,
    SConvert = 114,
    FConvert = 115,
    QuantizeToF16 = 116,
    ConvertPtrToU = 117,
    SatConvertSToU = 118,
    SatConvertUToS = 119,
    ConvertUToPtr = 120,
    PtrCastToGeneric = 121,
    GenericCastToPtr = 122,
    GenericCastToPtrExplicit = 123,
    Bitcast = 124,
    SNegate = 126,
    FNegate = 127,
    IAdd = 128,
    FAdd = 129,
    ISub = 130,
    FSub = 131,
    IMul = 132,
    FMul = 133,
    UDiv = 134,
    SDiv = 135,
    FDiv = 136,
    UMod = 137,
    SRem = 138,
    SMod = 139,
    FRem = 140,
    FMod = 141,
    VectorTimesScalar = 142,
    MatrixTimesScalar = 143,
    VectorTimesMatrix = 144,
    MatrixTimesVector = 145,
    MatrixTimesMatrix = 146,
    OuterProduct = 147,
    Dot = 148,
    IAddCarry = 149,
    ISubBorrow = 150,
    UMulExtended = 151,
    SMulExtended = 152,
    Any = 154,
    All = 155,
    IsNan = 156,
    IsInf = 157,
    IsFinite = 158,
    IsNormal = 159,
    SignBitSet = 160,
    LessOrGreater = 161,
    Ordered = 162,
    Unordered = 163,
    LogicalEqual = 164,
    LogicalNotEqual = 165,
    LogicalOr = 166,
    LogicalAnd = 167,
    LogicalNot = 168,
    Select = 169,
    IEqual = 170,
    INotEqual = 171,
    UGreaterThan = 172,
    SGreaterThan = 173,
    UGreaterThanEqual = 174,
    SGreaterThanEqual = 175,
    ULessThan = 176,
    SLessThan = 177,
    ULessThanEqual = 178,
    SLessThanEqual = 179,
    FOrdEqual = 180,
    FUnordEqual = 181,
    FOrdNotEqual = 182,
    FUnordNotEqual = 183,
    FOrdLessThan = 184,
    FUnordLessThan = 185,
    FOrdGreaterThan = 186,
    FUnordGreaterThan = 187,
    FOrdLessThanEqual = 188,
    FUnordLessThanEqual = 189,
    FOrdGreaterThanEqual = 190,
    FUnordGreaterThanEqual = 191,
    ShiftRightLogical = 194,
    ShiftRightArithmetic = 195,
    ShiftLeftLogical = 196,
    BitwiseOr = 197,
    BitwiseXor = 198,
    BitwiseAnd = 199,
    Not = 200,
    BitFieldInsert = 201,
    BitFieldSExtract = 202,
    BitFieldUExtract = 203,
    BitReverse = 204,
    BitCount = 205,
    DPdx = 207,
    DPdy = 208,
    Fwidth = 209,
    DPdxFine = 210,
    DPdyFine = 211,
    FwidthFine = 212,
    DPdxCoarse = 213,
    DPdyCoarse = 214,
    FwidthCoarse = 215,
    EmitVertex = 218,
    EndPrimitive = 219,
    ControlBarrier = 224,
    MemoryBarrier = 225,
    AtomicLoad = 227,
    AtomicStore = 228,
    AtomicExchange = 229,
    AtomicCompareExchange = 230,
    AtomicCompareExchangeWeak = 231,
    AtomicIIncrement = 232,
    AtomicIDecrement = 233,
    AtomicIAdd = 234,
    AtomicISub = 235,
    AtomicSMin = 236,
    AtomicUMin = 237,
    AtomicSMax = 238,
    AtomicUMax = 239,
    AtomicAnd = 240,
    AtomicOr = 241,
    AtomicXor = 242,
    Phi = 245,
    LoopMerge = 246,
    SelectionMerge = 247,
    Label = 248,
    Branch = 249,
    BranchConditional = 250,
    Switch = 251,
    Kill = 252,
    Return = 253,
    ReturnValue = 254,
    Unreachable = 255,
    LifetimeStart = 256,
    LifetimeStop = 257,
    NoLine = 317,
    ModuleProcessed = 330,
    ExecutionModeId = 331,
    DecorateId = 332,
    GroupNonUniformElect = 333,
    GroupNonUniformAll = 334,
    GroupNonUniformAny = 335,
    GroupNonUniformAllEqual = 336,
    GroupNonUniformBroadcast = 337,
    GroupNonUniformBroadcastFirst = 338,
    GroupNonUniformBallot = 339,
    GroupNonUniformInverseBallot = 340,
    GroupNonUniformBallotBitExtract = 341,
    GroupNonUniformBallotBitCount = 342,
    GroupNonUniformBallotFindLSB = 343,
    GroupNonUniformBallotFindMSB = 344,
    GroupNonUniformShuffle = 345,
    GroupNonUniformShuffleXor = 346,
    GroupNonUniformShuffleUp = 347,
    GroupNonUniformShuffleDown = 348,
    GroupNonUniformIAdd = 349,
    GroupNonUniformFAdd = 350,
    GroupNonUniformIMul = 351,
    GroupNonUniformFMul = 352,
    GroupNonUniformSMin = 353,
    GroupNonUniformUMin = 354,
    GroupNonUniformFMin = 355,
    GroupNonUniformSMax = 356,
    GroupNonUniformUMax = 357,
    GroupNonUniformFMax = 358,
    GroupNonUniformBitwiseAnd = 359,
    GroupNonUniformBitwiseOr = 360,
    GroupNonUniformBitwiseXor = 361,
    GroupNonUniformLogicalAnd = 362,
    GroupNonUniformLogicalOr = 363,
    GroupNonUniformLogicalXor = 364,
    GroupNonUniformQuadBroadcast = 365,
    GroupNonUniformQuadSwap = 366,
    CopyLogical = 400,
    SDot = 4450,
    UDot = 4451,
    SUDot = 4452,
    SDotAccSat = 4453,
    UDotAccSat = 4454,
    SUDotAccSat = 4455,
    TypeCooperativeMatrixKHR = 4456,
    CooperativeMatrixLoadKHR = 4457,
    CooperativeMatrixStoreKHR = 4458,
    CooperativeMatrixMulAddKHR = 4459,
    CooperativeMatrixLengthKHR = 4460,
    TypeRayQueryKHR = 4472,
    RayQueryInitializeKHR = 4473,
    RayQueryTerminateKHR = 4474,
    RayQueryGenerateIntersectionKHR = 4475,
    RayQueryConfirmIntersectionKHR = 4476,
    RayQueryProceedKHR = 4477,
    RayQueryGetIntersectionTypeKHR = 4479,
    TerminateInvocation = 4416,
    IgnoreIntersectionKHR = 4448,
    TerminateRayKHR = 4449,
    TraceRayKHR = 4445,
    ExecuteCallableKHR = 4446,
    ConvertUToAccelerationStructureKHR = 4447,
    TypeAccelerationStructureKHR = 5341,
    ReportIntersectionKHR = 5334,
    DemoteToHelperInvocation = 5380,
    IsHelperInvocationEXT = 5381,
    EmitMeshTasksEXT = 5294,
    SetMeshOutputsEXT = 5295,
    RayQueryGetRayTMinKHR = 6016,
    RayQueryGetRayFlagsKHR = 6017,
    RayQueryGetIntersectionTKHR = 6018,
    RayQueryGetIntersectionInstanceCustomIndexKHR = 6019,
    RayQueryGetIntersectionInstanceIdKHR = 6020,
    RayQueryGetIntersectionInstanceShaderBindingTableRecordOffsetKHR = 6021,
    RayQueryGetIntersectionGeometryIndexKHR = 6022,
    RayQueryGetIntersectionPrimitiveIndexKHR = 6023,
    RayQueryGetIntersectionBarycentricsKHR = 6024,
    RayQueryGetIntersectionFrontFaceKHR = 6025,
    RayQueryGetIntersectionCandidateAABBOpaqueKHR = 6026,
    RayQueryGetIntersectionObjectRayDirectionKHR = 6027,
    RayQueryGetIntersectionObjectRayOriginKHR = 6028,
    RayQueryGetWorldRayDirectionKHR = 6029,
    RayQueryGetWorldRayOriginKHR = 6030,
    RayQueryGetIntersectionObjectToWorldKHR = 6031,
    RayQueryGetIntersectionWorldToObjectKHR = 6032,
    RayQueryGetIntersectionTriangleVertexPositionsKHR = 5340,
    AtomicFAddEXT = 6035,
    AtomicFMinEXT = 5614,
    AtomicFMaxEXT = 5615,
    DecorateString = 5632,
    MemberDecorateString = 5633,
    TypeHitObjectNV = 5274,
    HitObjectTraceRayNV = 5259,
    HitObjectTraceRayMotionNV = 5260,
    HitObjectRecordHitNV = 5261,
    HitObjectRecordHitMotionNV = 5262,
    HitObjectRecordHitWithIndexNV = 5263,
    HitObjectRecordHitWithIndexMotionNV = 5264,
    HitObjectRecordMissNV = 5265,
    HitObjectRecordMissMotionNV = 5266,
    HitObjectRecordEmptyNV = 5267,
    HitObjectExecuteShaderNV = 5268,
    HitObjectGetCurrentTimeNV = 5269,
    HitObjectGetAttributesNV = 5270,
    HitObjectGetHitKindNV = 5271,
    HitObjectGetPrimitiveIndexNV = 5272,
    HitObjectGetGeometryIndexNV = 5273,
    HitObjectGetInstanceIdNV = 5275,
    HitObjectGetInstanceCustomIndexNV = 5276,
    HitObjectGetWorldRayOriginNV = 5277,
    HitObjectGetWorldRayDirectionNV = 5278,
    HitObjectGetObjectRayOriginNV = 5279,
    HitObjectGetObjectRayDirectionNV = 5280,
    HitObjectGetRayTMinNV = 5281,
    HitObjectGetRayTMaxNV = 5282,
    HitObjectGetObjectToWorldNV = 5283,
    HitObjectGetWorldToObjectNV = 5284,
    HitObjectGetShaderBindingTableRecordIndexNV = 5285,
    HitObjectIsEmptyNV = 5286,
    HitObjectIsMissNV = 5287,
    HitObjectIsHitNV = 5288,
    ReorderThreadWithHitObjectNV = 5289,
    ReorderThreadWithHintNV = 5290
}

export enum GLSLstd450 {
    Round = 1,
    RoundEven = 2,
    Trunc = 3,
    FAbs = 4,
    SAbs = 5,
    FSign = 6,
    SSign = 7,
    Floor = 8,
    Ceil = 9,
    Fract = 10,
    Radians = 11,
    Degrees = 12,
    Sin = 13,
    Cos = 14,
    Tan = 15,
    Asin = 16,
    Acos = 17,
    Atan = 18,
    Sinh = 19,
    Cosh = 20,
    Tanh = 21,
    Asinh = 22,
    Acosh = 23,
    Atanh = 24,
    Atan2 = 25,
    Pow = 26,
    Exp = 27,
    Log = 28,
    Exp2 = 29,
    Log2 = 30,
    Sqrt = 31,
    InverseSqrt = 32,
    Determinant = 33,
    MatrixInverse = 34,
    Modf = 35,
    ModfStruct = 36,
    FMin = 37,
    UMin = 38,
    SMin = 39,
    FMax = 40,
    UMax = 41,
    SMax = 42,
    FClamp = 43,
    UClamp = 44,
    SClamp = 45,
    FMix = 46,
    Step = 48,
    SmoothStep = 49,
    Fma = 50,
    Frexp = 51,
    FrexpStruct = 52,
    Ldexp = 53,
    PackSnorm4x8 = 54,
    PackUnorm4x8 = 55,
    PackSnorm2x16 = 56,
    PackUnorm2x16 = 57,
    PackHalf2x16 = 58,
    PackDouble2x32 = 59,
    UnpackSnorm2x16 = 60,
    UnpackUnorm2x16 = 61,
    UnpackHalf2x16 = 62,
    UnpackSnorm4x8 = 63,
    UnpackUnorm4x8 = 64,
    UnpackDouble2x32 = 65,
    Length = 66,
    Distance = 67,
    Cross = 68,
    Normalize = 69,
    FaceForward = 70,
    Reflect = 71,
    Refract = 72,
    FindILsb = 73,
    FindSMsb = 74,
    FindUMsb = 75,
    InterpolateAtCentroid = 76,
    InterpolateAtSample = 77,
    InterpolateAtOffset = 78,
    NMin = 79,
    NMax = 80,
    NClamp = 81
}

export enum DebugPrintfOp {
    DebugPrintf = 1
}

export enum PackedVectorFormat {
    PackedVectorFormat4x8Bit = 0
}

export enum QuadSwapDirection {
    Horizontal = 0,
    Vertical = 1,
    Diagonal = 2
}

export enum NumericType {
    Scalar,
    Vector { size: VectorSize, scalar: Scalar },
    Matrix { columns: VectorSize, rows: VectorSize, scalar: Scalar }
}

export class LocalImageType {
    dim: ImageDimension,
    arrayed: bool,
    class: ImageClass,
    fn eql(other: LocalImageType): bool;
}

export enum LocalType {
    Void,
    Numeric,
    Pointer { base_id: Word, class: StorageClass },
    Image,
    Sampler,
    SampledImage,
    Array { base_id: Word, length: u32, stride: u32? },
    RuntimeArray { base_id: Word, stride: u32? },
    AccelerationStructure,
    RayQuery,
    HitObject,
    CooperativeMatrix { columns: CooperativeSize, rows: CooperativeSize, scalar: Scalar, role: CooperativeRole }
}

export enum LookupType {
    Handle,
    Local
}

export class TypeCacheEntry {
    key: LookupType,
    id: Word,
}

export class SpvTypeCache {
    entries: std.ArrayListUnmanaged(TypeCacheEntry),
    fn init(): SpvTypeCache;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clear(_: auto);
    fn get(key: LookupType): Word?;
    fn put(_: auto, allocator: std.mem.Allocator, key: LookupType, id: Word): !void;
}

export class LookupFunctionType {
    parameter_type_ids: std.ArrayListUnmanaged(Word),
    return_type_id: Word,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn matches(return_type_id: Word, param_ids: &[]Word): bool;
}

export class FunctionTypeCacheEntry {
    key: LookupFunctionType,
    id: Word,
}

export class SpvFunctionTypeCache {
    entries: std.ArrayListUnmanaged(FunctionTypeCacheEntry),
    fn init(): SpvFunctionTypeCache;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clear(_: auto, allocator: std.mem.Allocator);
    fn get(return_type_id: Word, param_ids: &[]Word): Word?;
    fn put(_: auto, allocator: std.mem.Allocator, return_type_id: Word, param_ids: &[]Word, id: Word): !void;
}

export enum CachedConstant {
    Bool,
    I32,
    U32,
    I64,
    U64,
    F16,
    F32,
    F64,
    Null
}

export class ConstCacheEntry {
    key: CachedConstant,
    id: Word,
}

export class CompositeConstEntry {
    type_id: Word,
    constituents: std.ArrayListUnmanaged(Word),
    id: Word,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn matches(type_id: Word, items: &[]Word): bool;
}

export class SpvConstCache {
    scalars: std.ArrayListUnmanaged(ConstCacheEntry),
    composites: std.ArrayListUnmanaged(CompositeConstEntry),
    fn init(): SpvConstCache;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clear(_: auto, allocator: std.mem.Allocator);
    fn get(key: CachedConstant): Word?;
    fn put(_: auto, allocator: std.mem.Allocator, key: CachedConstant, id: Word): !void;
    fn getComposite(type_id: Word, constituents: &[]Word): Word?;
    fn putComposite(_: auto, allocator: std.mem.Allocator, type_id: Word, constituents: &[]Word, id: Word): !void;
}

export class SpvCapabilitySet {
    items: std.ArrayListUnmanaged(Capability),
    fn init(): SpvCapabilitySet;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clear(_: auto);
    fn contains(cap: Capability): bool;
    fn insert(_: auto, allocator: std.mem.Allocator, cap: Capability): !void;
}

export class SpvExtensionSet {
    items: std.ArrayListUnmanaged(string),
    fn init(): SpvExtensionSet;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clear(_: auto);
    fn contains(name: string): bool;
    fn insert(_: auto, allocator: std.mem.Allocator, name: string): !void;
}

export class SpvGlobalVariable {
    id: Word,
    handle_id: Word,
    var_type_id: Word,
    ptr_type_id: Word,
    storage_class: StorageClass,
    is_wrapped: bool,
    needs_workgroup_init: bool,
    is_used: bool,
}

export class SpvLocalVariable {
    id: Word,
    type_id: Word,
    ptr_type_id: Word,
    tracker_id: Word?,
}

export class VaryingVar {
    id: Word,
    type_id: Word,
    ptr_type_id: Word,
    binding: Binding,
    storage_class: StorageClass,
    name: string?,
    member_index: u32?,
}

export class EntryPointContext {
    argument_ids: std.ArrayListUnmanaged(Word),
    inputs: std.ArrayListUnmanaged(VaryingVar),
    outputs: std.ArrayListUnmanaged(VaryingVar),
    interface_ids: std.ArrayListUnmanaged(Word),
    position_output_id: Word?,
    point_size_output_id: Word?,
    frag_depth_output_id: Word?,
    task_payload_id: Word?,
    mesh_output_var_id: Word?,
    fn init(): EntryPointContext;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addInterfaceId(_: auto, allocator: std.mem.Allocator, id: Word): !void;
}

export fn mapStorageClass(space: AddressSpace, version: SpvVersion): StorageClass;
export fn mapExecutionModel(stage: ShaderStage): ExecutionModel;
export fn mapDim(dim: ImageDimension): Dim;
export fn mapImageFormat(format: StorageFormat): ImageFormat;
export fn mapBuiltIn(bi: BuiltIn, stage: ShaderStage, is_output: bool): SpvBuiltIn?;
export fn mapInterpolation(interp: Interpolation): Decoration?;
export fn mapSampling(sampling: Sampling): Decoration?;
export fn mapBarrierToMemorySemantics(barrier: Barrier): MemorySemantics;
export fn mapBarrierToScope(barrier: Barrier): Scope;
export fn mapAtomicScope(space: AddressSpace): Scope;
export fn mapAtomicSemantics(space: AddressSpace): MemorySemantics;
export fn mapCooperativeRole(role: CooperativeRole): CooperativeMatrixUse;
export fn globalNeedsWrapper(types: &UniqueArena(Type), ty: Handle(Type), space: AddressSpace): bool;
export fn containsBuiltin(types: &UniqueArena(Type), ty: Handle(Type), target: BuiltIn): bool;
export fn isScalar(inner: TypeInner): bool;
export fn isVector(inner: TypeInner): bool;
export fn isMatrix(inner: TypeInner): bool;
export fn matrixStrideBytes(rows: VectorSize, sc: Scalar): u32;
export fn f16BitsToF32Bits(h: u16): u32;
export fn f32BitsToF16Bits(f: u32): u16;
export class F16Polyfill {
    use_native_io_16: bool,
    polyfilled_vars: std.ArrayListUnmanaged(F16PolyfillEntry),
    fn init(use_native_io_16: bool): F16Polyfill;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clear(_: auto);
    fn needsPolyfill(sc: Scalar): bool;
    fn registerVar(_: auto, allocator: std.mem.Allocator, var_id: Word, f32_type_id: Word, f16_type_id: Word): !void;
    fn emitF32ToF16(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, block: &mut SpvBlock, f16_type_id: Word, val_id: Word): !Word;
    fn emitF16ToF32(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, block: &mut SpvBlock, f32_type_id: Word, val_id: Word): !Word;
}

export class F16PolyfillEntry {
    var_id: Word,
    f32_type_id: Word,
    f16_type_id: Word,
}

export class LiteralWords {
    words: [2]Word,
    count: u8,
    fn fromLiteral(lit: Literal): LiteralWords;
    fn slice(): &[]Word;
}

export class ImageTypeContext {
    bool_type_id: Word,
    u32_type_id: Word,
    i32_type_id: Word,
    f32_type_id: Word,
    vec2_u32_type_id: Word,
    vec3_u32_type_id: Word,
    vec4_u32_type_id: Word,
    vec2_i32_type_id: Word,
    vec3_i32_type_id: Word,
    vec4_i32_type_id: Word,
    vec2_f32_type_id: Word,
    vec3_f32_type_id: Word,
    vec4_f32_type_id: Word,
    zero_u32_id: Word,
    one_u32_id: Word,
    zero_i32_id: Word,
    zero_f32_id: Word,
    half_f32_id: Word,
    one_f32_id: Word,
    glsl_ext_id: Word,
    fn vecTypeFor(kind: ScalarKind, count: u32): Word;
}

export fn imageBaseCoordCount(dim: ImageDimension): u32;
export fn imageFullCoordCount(dim: ImageDimension, arrayed: bool): u32;
export fn imageQuerySizeCount(dim: ImageDimension, arrayed: bool): u32;
export fn composeImageCoordinates(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, block: &mut SpvBlock, ctx: ImageTypeContext, dim: ImageDimension, coord_kind: ScalarKind, coord_id: Word, array_index_id: Word?, array_index_is_signed: bool): !Word;
export class ImageSampleParams {
    image_id: Word,
    sampler_id: Word,
    sampled_image_type_id: Word,
    dim: ImageDimension,
    arrayed: bool,
    class: ImageClass,
    coordinate_id: Word,
    array_index_id: Word?,
    array_index_is_signed: bool,
    offset_id: Word?,
    level_kind: SampleLevelKind,
    level_expr_id: Word?,
    grad_x_id: Word?,
    grad_y_id: Word?,
    depth_ref_id: Word?,
    gather_component_id: Word?,
    clamp_to_edge: bool,
    result_type_id: Word,
    vec4_result_type_id: Word,
}

export enum SampleLevelKind {
    Auto = 0,
    Zero = 1,
    Exact = 2,
    Bias = 3,
    Gradient = 4
}

export fn emitImageSample(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, block: &mut SpvBlock, ctx: ImageTypeContext, params: ImageSampleParams): !Word;
export class ImageLoadParams {
    image_id: Word,
    dim: ImageDimension,
    arrayed: bool,
    class: ImageClass,
    coordinate_id: Word,
    coord_is_signed: bool,
    array_index_id: Word?,
    array_index_is_signed: bool,
    sample_id: Word?,
    level_id: Word?,
    result_type_id: Word,
    vec4_result_type_id: Word,
    zero_result_id: Word,
    bounds_check_policy: BoundsCheckPolicy,
}

export fn emitImageLoad(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, func: &mut SpvFunction, block: &mut SpvBlock, ctx: ImageTypeContext, params: ImageLoadParams): !Word;
export class ImageBoundsCheckResult {
    coord_id: Word,
    level_id: Word?,
    sample_id: Word?,
    in_bounds_cond_id: Word?,
}

export class ImageStoreParams {
    image_id: Word,
    dim: ImageDimension,
    arrayed: bool,
    class: ImageClass,
    coordinate_id: Word,
    coord_is_signed: bool,
    array_index_id: Word?,
    array_index_is_signed: bool,
    value_id: Word,
    bounds_check_policy: BoundsCheckPolicy,
}

export fn emitImageStore(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, func: &mut SpvFunction, block: &mut SpvBlock, ctx: ImageTypeContext, params: ImageStoreParams): !void;
export class ImageQueryParams {
    image_id: Word,
    dim: ImageDimension,
    arrayed: bool,
    class: ImageClass,
    query: ImageQuery,
    level_id: Word?,
    result_type_id: Word,
}

export fn emitImageQuery(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, block: &mut SpvBlock, ctx: ImageTypeContext, params: ImageQueryParams): !Word;
export fn emitImageTexelPointer(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, block: &mut SpvBlock, ctx: ImageTypeContext, image_ptr_id: Word, texel_ptr_type_id: Word, dim: ImageDimension, coordinate_id: Word, coord_is_signed: bool, array_index_id: Word?, array_index_is_signed: bool): !Word;
export class BoundsCheckConsts {
    u32_type_id: Word,
    bool_type_id: Word,
    zero_u32_id: Word,
    one_u32_id: Word,
    glsl_ext_id: Word,
}

export fn policyForAddressSpace(policies: BoundsCheckPolicies, space: AddressSpace?): BoundsCheckPolicy;
export fn getIndexableLength(base_inner: TypeInner, struct_ptr_id: Word?, member_index: u32): IndexableLength?;
export fn emitDynamicArrayLength(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, block: &mut SpvBlock, u32_type_id: Word, struct_ptr_id: Word, member_index: u32): !Word;
export fn emitIndexBoundsCheck(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, block: &mut SpvBlock, consts: BoundsCheckConsts, policy: BoundsCheckPolicy, index: GuardedIndex, length: IndexableLength, const_length_id: Word?, const_max_index_id: Word?): !BoundsCheckResult;
export fn emitRestrictClampDynamic(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, block: &mut SpvBlock, consts: BoundsCheckConsts, u32_index_id: Word, dyn_len_id: Word): !Word;
export fn combineConditions(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, block: &mut SpvBlock, bool_type_id: Word, conditions: &[]Word): !Word?;
export fn emitGuardedLoad(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, func: &mut SpvFunction, block: &mut SpvBlock, result_type_id: Word, ptr_id: Word, zero_value_id: Word, in_bounds_cond_id: Word?): !Word;
export fn emitGuardedStore(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, func: &mut SpvFunction, block: &mut SpvBlock, ptr_id: Word, value_id: Word, in_bounds_cond_id: Word?): !void;
export class AccessChainBuilder {
    base_ptr_id: Word,
    index_ids: std.ArrayListUnmanaged(Word),
    conditions: std.ArrayListUnmanaged(Word),
    fn init(base_ptr_id: Word): AccessChainBuilder;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn pushIndex(_: auto, allocator: std.mem.Allocator, idx_id: Word): !void;
    fn pushCondition(_: auto, allocator: std.mem.Allocator, cond_id: Word): !void;
    fn emitAccessChain(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, block: &mut SpvBlock, result_ptr_type_id: Word): !Word;
}

export fn emitValueExtractDynamic(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, func: &mut SpvFunction, block: &mut SpvBlock, base_inner: TypeInner, base_val_id: Word, base_type_id: Word, base_ptr_type_id: Word, elem_type_id: Word, elem_ptr_type_id: Word, index_id: Word, zero_elem_id: Word, in_bounds_cond_id: Word?): !Word;
export enum ZeroInitializeWorkgroupMemoryMode {
    Polyfill = 0,
    Native = 1,
    None = 2
}

export class BindingInfo {
    descriptor_set: u32,
    binding: u32,
    binding_array_size: u32?,
}

export class DebugInfo {
    source_code: string,
    file_name: string,
    language: SourceLanguage,
}

export fn appendStringWords(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(Word), text: string): !void;
export fn stringWordCount(text: string): usize;
export class Instruction {
    op: Op,
    wc: u32,
    type_id: Word?,
    result_id: Word?,
    operands: std.ArrayListUnmanaged(Word),
    fn new(op: Op): Instruction;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn setType(_: auto, id: Word);
    fn setResult(_: auto, id: Word);
    fn addOperand(_: auto, allocator: std.mem.Allocator, val: Word): !void;
    fn addOperands(_: auto, allocator: std.mem.Allocator, vals: &[]Word): !void;
    fn addString(_: auto, allocator: std.mem.Allocator, text: string): !void;
    fn wordCount(): u32;
    fn toWords(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(Word)): !void;
    fn nop(): Instruction;
    fn capability(allocator: std.mem.Allocator, cap: Capability): !Instruction;
    fn extension(allocator: std.mem.Allocator, ext_name: string): !Instruction;
    fn extInstImport(allocator: std.mem.Allocator, id: Word, import_name: string): !Instruction;
    fn memoryModel(allocator: std.mem.Allocator, addressing: AddressingModel, memory: MemoryModel): !Instruction;
    fn entryPoint(allocator: std.mem.Allocator, exec_model: ExecutionModel, id: Word, ep_name: string, iface_ids: &[]Word): !Instruction;
    fn executionMode(allocator: std.mem.Allocator, function_id: Word, mode: ExecutionMode, args: &[]Word): !Instruction;
    fn executionModeId(allocator: std.mem.Allocator, function_id: Word, mode: ExecutionMode, args: &[]Word): !Instruction;
    fn source(allocator: std.mem.Allocator, lang: SourceLanguage, version: Word, file_id: Word?, source_text: string?): !Instruction;
    fn sourceContinued(allocator: std.mem.Allocator, text: string): !Instruction;
    fn sourceExtension(allocator: std.mem.Allocator, ext: string): !Instruction;
    fn stringInst(allocator: std.mem.Allocator, id: Word, text: string): !Instruction;
    fn name(allocator: std.mem.Allocator, target_id: Word, sym_label: string): !Instruction;
    fn memberName(allocator: std.mem.Allocator, target_id: Word, member: Word, sym_label: string): !Instruction;
    fn line(allocator: std.mem.Allocator, file_id: Word, line_num: Word, col_num: Word): !Instruction;
    fn noLine(): Instruction;
    fn moduleProcessed(allocator: std.mem.Allocator, process: string): !Instruction;
    fn decorate(allocator: std.mem.Allocator, id: Word, decoration: Decoration, operands: &[]Word): !Instruction;
    fn memberDecorate(allocator: std.mem.Allocator, id: Word, member_index: Word, decoration: Decoration, operands: &[]Word): !Instruction;
    fn decorateString(allocator: std.mem.Allocator, id: Word, decoration: Decoration, text: string): !Instruction;
    fn typeVoid(id: Word): Instruction;
    fn typeBool(id: Word): Instruction;
    fn typeInt(allocator: std.mem.Allocator, id: Word, width: Word, signedness: Word): !Instruction;
    fn typeFloat(allocator: std.mem.Allocator, id: Word, width: Word): !Instruction;
    fn typeVector(allocator: std.mem.Allocator, id: Word, component_type_id: Word, count: Word): !Instruction;
    fn typeMatrix(allocator: std.mem.Allocator, id: Word, column_type_id: Word, count: Word): !Instruction;
    fn typeImage(allocator: std.mem.Allocator, id: Word, sampled_type_id: Word, dim: Dim, depth: Word, arrayed: Word, multisampled: Word, sampled: Word, format: ImageFormat): !Instruction;
    fn typeSampler(id: Word): Instruction;
    fn typeSampledImage(allocator: std.mem.Allocator, id: Word, image_type_id: Word): !Instruction;
    fn typeArray(allocator: std.mem.Allocator, id: Word, element_type_id: Word, length_id: Word): !Instruction;
    fn typeRuntimeArray(allocator: std.mem.Allocator, id: Word, element_type_id: Word): !Instruction;
    fn typeStruct(allocator: std.mem.Allocator, id: Word, member_ids: &[]Word): !Instruction;
    fn typePointer(allocator: std.mem.Allocator, id: Word, storage_class: StorageClass, type_id: Word): !Instruction;
    fn typeFunction(allocator: std.mem.Allocator, id: Word, return_type_id: Word, parameter_ids: &[]Word): !Instruction;
    fn typeAccelerationStructure(id: Word): Instruction;
    fn typeRayQuery(id: Word): Instruction;
    fn typeHitObject(id: Word): Instruction;
    fn typeCooperativeMatrix(allocator: std.mem.Allocator, id: Word, component_type_id: Word, scope_id: Word, rows_id: Word, columns_id: Word, use_id: Word): !Instruction;
    fn constantTrue(type_id: Word, id: Word): Instruction;
    fn constantFalse(type_id: Word, id: Word): Instruction;
    fn constant(allocator: std.mem.Allocator, type_id: Word, id: Word, values: &[]Word): !Instruction;
    fn constant32Bit(allocator: std.mem.Allocator, type_id: Word, id: Word, value: Word): !Instruction;
    fn constant64Bit(allocator: std.mem.Allocator, type_id: Word, id: Word, low: Word, high: Word): !Instruction;
    fn constantComposite(allocator: std.mem.Allocator, type_id: Word, id: Word, constituents: &[]Word): !Instruction;
    fn constantNull(type_id: Word, id: Word): Instruction;
    fn specConstantTrue(type_id: Word, id: Word): Instruction;
    fn specConstantFalse(type_id: Word, id: Word): Instruction;
    fn specConstant(allocator: std.mem.Allocator, type_id: Word, id: Word, values: &[]Word): !Instruction;
    fn specConstantComposite(allocator: std.mem.Allocator, type_id: Word, id: Word, constituents: &[]Word): !Instruction;
    fn specConstantOp(allocator: std.mem.Allocator, type_id: Word, id: Word, op: Op, operands: &[]Word): !Instruction;
    fn undef(type_id: Word, id: Word): Instruction;
    fn function(allocator: std.mem.Allocator, return_type_id: Word, id: Word, control: FunctionControl, function_type_id: Word): !Instruction;
    fn functionParameter(type_id: Word, id: Word): Instruction;
    fn functionEnd(): Instruction;
    fn functionCall(allocator: std.mem.Allocator, return_type_id: Word, id: Word, function_id: Word, arguments: &[]Word): !Instruction;
    fn variable(allocator: std.mem.Allocator, type_id: Word, id: Word, storage_class: StorageClass, initializer_id: Word?): !Instruction;
    fn load(allocator: std.mem.Allocator, type_id: Word, id: Word, pointer_id: Word, memory_access: MemoryAccess?): !Instruction;
    fn store(allocator: std.mem.Allocator, pointer_id: Word, value_id: Word, memory_access: MemoryAccess?): !Instruction;
    fn accessChain(allocator: std.mem.Allocator, type_id: Word, id: Word, base_id: Word, indices: &[]Word): !Instruction;
    fn arrayLength(allocator: std.mem.Allocator, type_id: Word, id: Word, structure_id: Word, member_index: Word): !Instruction;
    fn copyMemory(allocator: std.mem.Allocator, target_id: Word, source_id: Word, memory_access: MemoryAccess?): !Instruction;
    fn copyObject(allocator: std.mem.Allocator, type_id: Word, id: Word, operand_id: Word): !Instruction;
    fn vectorExtractDynamic(allocator: std.mem.Allocator, type_id: Word, id: Word, vector_id: Word, index_id: Word): !Instruction;
    fn vectorInsertDynamic(allocator: std.mem.Allocator, type_id: Word, id: Word, vector_id: Word, component_id: Word, index_id: Word): !Instruction;
    fn vectorShuffle(allocator: std.mem.Allocator, type_id: Word, id: Word, v1_id: Word, v2_id: Word, components: &[]Word): !Instruction;
    fn compositeConstruct(allocator: std.mem.Allocator, type_id: Word, id: Word, constituents: &[]Word): !Instruction;
    fn compositeExtract(allocator: std.mem.Allocator, type_id: Word, id: Word, composite_id: Word, indices: &[]Word): !Instruction;
    fn compositeInsert(allocator: std.mem.Allocator, type_id: Word, id: Word, object_id: Word, composite_id: Word, indices: &[]Word): !Instruction;
    fn transpose(allocator: std.mem.Allocator, type_id: Word, id: Word, matrix_id: Word): !Instruction;
    fn sampledImage(allocator: std.mem.Allocator, type_id: Word, id: Word, image_id: Word, sampler_id: Word): !Instruction;
    fn imageTexelPointer(allocator: std.mem.Allocator, type_id: Word, id: Word, image_id: Word, coordinate_id: Word, sample_id: Word): !Instruction;
    fn imageSample(allocator: std.mem.Allocator, op: Op, type_id: Word, id: Word, sampled_image_id: Word, coordinate_id: Word, dref_id: Word?, operands: ImageOperands, extra_ids: &[]Word): !Instruction;
    fn imageGather(allocator: std.mem.Allocator, type_id: Word, id: Word, sampled_image_id: Word, coordinate_id: Word, component_id: Word, operands: ImageOperands, extra_ids: &[]Word): !Instruction;
    fn imageDrefGather(allocator: std.mem.Allocator, type_id: Word, id: Word, sampled_image_id: Word, coordinate_id: Word, dref_id: Word, operands: ImageOperands, extra_ids: &[]Word): !Instruction;
    fn imageFetchOrRead(allocator: std.mem.Allocator, op: Op, type_id: Word, id: Word, image_id: Word, coordinate_id: Word, operands: ImageOperands, extra_ids: &[]Word): !Instruction;
    fn imageWrite(allocator: std.mem.Allocator, image_id: Word, coordinate_id: Word, texel_id: Word, operands: ImageOperands, extra_ids: &[]Word): !Instruction;
    fn imageQuery(allocator: std.mem.Allocator, op: Op, type_id: Word, id: Word, image_id: Word, lod_id: Word?): !Instruction;
    fn unary(allocator: std.mem.Allocator, op: Op, type_id: Word, id: Word, operand_id: Word): !Instruction;
    fn binary(allocator: std.mem.Allocator, op: Op, type_id: Word, id: Word, left_id: Word, right_id: Word): !Instruction;
    fn ternary(allocator: std.mem.Allocator, op: Op, type_id: Word, id: Word, a: Word, b: Word, c: Word): !Instruction;
    fn quaternary(allocator: std.mem.Allocator, op: Op, type_id: Word, id: Word, a: Word, b: Word, c: Word, d: Word): !Instruction;
    fn select(allocator: std.mem.Allocator, type_id: Word, id: Word, condition_id: Word, accept_id: Word, reject_id: Word): !Instruction;
    fn extInst(allocator: std.mem.Allocator, set_id: Word, op: Word, type_id: Word, id: Word, operands: &[]Word): !Instruction;
    fn extInstGlsl(allocator: std.mem.Allocator, set_id: Word, op: GLSLstd450, type_id: Word, id: Word, operands: &[]Word): !Instruction;
    fn integerDot(allocator: std.mem.Allocator, op: Op, type_id: Word, id: Word, v1: Word, v2: Word, packed_format: PackedVectorFormat?): !Instruction;
    fn bitFieldInsert(allocator: std.mem.Allocator, type_id: Word, id: Word, base_id: Word, insert_id: Word, offset_id: Word, count_id: Word): !Instruction;
    fn bitFieldExtract(allocator: std.mem.Allocator, signed: bool, type_id: Word, id: Word, base_id: Word, offset_id: Word, count_id: Word): !Instruction;
    fn label(id: Word): Instruction;
    fn branch(allocator: std.mem.Allocator, target_label: Word): !Instruction;
    fn branchConditional(allocator: std.mem.Allocator, condition_id: Word, true_label: Word, false_label: Word): !Instruction;
    fn switchInst(allocator: std.mem.Allocator, selector_id: Word, default_label: Word, targets: &[]Word): !Instruction;
    fn selectionMerge(allocator: std.mem.Allocator, merge_block: Word, control: SelectionControl): !Instruction;
    fn loopMerge(allocator: std.mem.Allocator, merge_block: Word, continue_target: Word, control: LoopControl): !Instruction;
    fn phi(allocator: std.mem.Allocator, type_id: Word, id: Word, pairs: &[][2]Word): !Instruction;
    fn returnVoid(): Instruction;
    fn returnValue(allocator: std.mem.Allocator, value_id: Word): !Instruction;
    fn kill(): Instruction;
    fn demoteToHelperInvocation(): Instruction;
    fn terminateInvocation(): Instruction;
    fn unreachableInst(): Instruction;
    fn controlBarrier(allocator: std.mem.Allocator, exec_scope_id: Word, mem_scope_id: Word, semantics_id: Word): !Instruction;
    fn memoryBarrier(allocator: std.mem.Allocator, mem_scope_id: Word, semantics_id: Word): !Instruction;
    fn atomicLoad(allocator: std.mem.Allocator, type_id: Word, id: Word, pointer_id: Word, scope_id: Word, semantics_id: Word): !Instruction;
    fn atomicStore(allocator: std.mem.Allocator, pointer_id: Word, scope_id: Word, semantics_id: Word, value_id: Word): !Instruction;
    fn atomicBinary(allocator: std.mem.Allocator, op: Op, type_id: Word, id: Word, pointer_id: Word, scope_id: Word, semantics_id: Word, value_id: Word): !Instruction;
    fn atomicCompareExchange(allocator: std.mem.Allocator, type_id: Word, id: Word, pointer_id: Word, scope_id: Word, equal_semantics_id: Word, unequal_semantics_id: Word, value_id: Word, comparator_id: Word): !Instruction;
    fn groupNonUniformElect(allocator: std.mem.Allocator, type_id: Word, id: Word, scope_id: Word): !Instruction;
    fn groupNonUniformBallot(allocator: std.mem.Allocator, type_id: Word, id: Word, scope_id: Word, predicate_id: Word): !Instruction;
    fn groupNonUniformOp(allocator: std.mem.Allocator, op: Op, type_id: Word, id: Word, scope_id: Word, group_op: GroupOperation?, value_id: Word, extra_id: Word?): !Instruction;
    fn setMeshOutputsEXT(allocator: std.mem.Allocator, vertex_count_id: Word, primitive_count_id: Word): !Instruction;
    fn emitMeshTasksEXT(allocator: std.mem.Allocator, group_x_id: Word, group_y_id: Word, group_z_id: Word, payload_id: Word?): !Instruction;
    fn rayQueryInitialize(allocator: std.mem.Allocator, query_id: Word, accel_id: Word, flags_id: Word, cull_mask_id: Word, origin_id: Word, tmin_id: Word, dir_id: Word, tmax_id: Word): !Instruction;
    fn rayQueryTerminate(allocator: std.mem.Allocator, query_id: Word): !Instruction;
    fn rayQueryGenerateIntersection(allocator: std.mem.Allocator, query_id: Word, t_hit_id: Word): !Instruction;
    fn rayQueryConfirmIntersection(allocator: std.mem.Allocator, query_id: Word): !Instruction;
    fn rayQueryProceed(allocator: std.mem.Allocator, bool_type_id: Word, id: Word, query_id: Word): !Instruction;
    fn rayQueryGetIntersection(allocator: std.mem.Allocator, op: Op, type_id: Word, id: Word, query_id: Word, intersection_id: Word): !Instruction;
    fn traceRayKHR(allocator: std.mem.Allocator, accel_id: Word, flags_id: Word, cull_mask_id: Word, sbt_offset_id: Word, sbt_stride_id: Word, miss_index_id: Word, origin_id: Word, tmin_id: Word, dir_id: Word, tmax_id: Word, payload_id: Word): !Instruction;
    fn ignoreIntersectionKHR(): Instruction;
    fn terminateRayKHR(): Instruction;
    fn reportIntersectionKHR(allocator: std.mem.Allocator, bool_type_id: Word, id: Word, hit_t_id: Word, hit_kind_id: Word): !Instruction;
    fn hitObjectRecordEmptyNV(allocator: std.mem.Allocator, hit_object_id: Word): !Instruction;
    fn hitObjectRecordMissNV(allocator: std.mem.Allocator, hit_object_id: Word, sbt_index_id: Word, origin_id: Word, tmin_id: Word, dir_id: Word, tmax_id: Word): !Instruction;
    fn hitObjectTraceRayNV(allocator: std.mem.Allocator, hit_object_id: Word, accel_id: Word, flags_id: Word, cull_mask_id: Word, sbt_offset_id: Word, sbt_stride_id: Word, miss_index_id: Word, origin_id: Word, tmin_id: Word, dir_id: Word, tmax_id: Word, payload_id: Word): !Instruction;
    fn hitObjectExecuteShaderNV(allocator: std.mem.Allocator, hit_object_id: Word, payload_id: Word): !Instruction;
    fn reorderThreadWithHitObjectNV(allocator: std.mem.Allocator, hit_object_id: Word, hint_id: Word?, bits_id: Word?): !Instruction;
    fn reorderThreadWithHintNV(allocator: std.mem.Allocator, hint_id: Word, bits_id: Word): !Instruction;
    fn cooperativeMatrixLoadKHR(allocator: std.mem.Allocator, type_id: Word, id: Word, pointer_id: Word, layout_id: Word, stride_id: Word?, memory_access: MemoryAccess?): !Instruction;
    fn cooperativeMatrixStoreKHR(allocator: std.mem.Allocator, pointer_id: Word, object_id: Word, layout_id: Word, stride_id: Word?, memory_access: MemoryAccess?): !Instruction;
    fn cooperativeMatrixMulAddKHR(allocator: std.mem.Allocator, type_id: Word, id: Word, a_id: Word, b_id: Word, c_id: Word, operands: CooperativeMatrixOperands?): !Instruction;
}

export class SpvBlock {
    label_id: Word,
    body: std.ArrayListUnmanaged(Instruction),
    termination: Instruction?,
    fn init(label_id: Word): SpvBlock;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn push(_: auto, allocator: std.mem.Allocator, inst: Instruction): !void;
    fn isTerminated(): bool;
    fn terminate(_: auto, inst: Instruction);
    fn toWords(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(Word)): !void;
}

export class SpvFunction {
    signature: Instruction?,
    parameters: std.ArrayListUnmanaged(Instruction),
    variables: std.ArrayListUnmanaged(Instruction),
    blocks: std.ArrayListUnmanaged(SpvBlock),
    fn init(): SpvFunction;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn consume(_: auto, allocator: std.mem.Allocator, block: &mut SpvBlock, termination: Instruction): !void;
    fn toWords(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(Word)): !void;
}

export class PhysicalLayout {
    magic_number: Word,
    version: Word,
    generator: Word,
    bound: Word,
    instruction_schema: Word,
    fn init(version: SpvVersion): PhysicalLayout;
    fn reset(_: auto, version: SpvVersion);
    fn inWords(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(Word)): !void;
}

export class LogicalLayout {
    capabilities: std.ArrayListUnmanaged(Word),
    extensions: std.ArrayListUnmanaged(Word),
    ext_inst_imports: std.ArrayListUnmanaged(Word),
    memory_model: std.ArrayListUnmanaged(Word),
    entry_points: std.ArrayListUnmanaged(Word),
    execution_modes: std.ArrayListUnmanaged(Word),
    debugs: std.ArrayListUnmanaged(Word),
    annotations: std.ArrayListUnmanaged(Word),
    declarations: std.ArrayListUnmanaged(Word),
    function_declarations: std.ArrayListUnmanaged(Word),
    function_definitions: std.ArrayListUnmanaged(Word),
    fn init(): LogicalLayout;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clear(_: auto);
    fn totalWords(): usize;
    fn inWords(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(Word)): !void;
}

export class ReclaimableWords {
    words: std.ArrayListUnmanaged(Word),
    max_retained_capacity: usize,
    peak_len: usize,
    reclaim_count: u64,
    fn init(): ReclaimableWords;
    fn initWithThreshold(max_retained_capacity: usize): ReclaimableWords;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn len(): usize;
    fn capacity(): usize;
    fn isEmpty(): bool;
    fn slice(): &[]Word;
    fn sliceMut(_: auto): []Word;
    fn ensureCapacity(_: auto, allocator: std.mem.Allocator, cap: usize): !void;
    fn push(_: auto, allocator: std.mem.Allocator, word: Word): !void;
    fn appendSlice(_: auto, allocator: std.mem.Allocator, src: &[]Word): !void;
    fn reclaim(_: auto, allocator: std.mem.Allocator);
    fn reclaimTo(_: auto, allocator: std.mem.Allocator, target_capacity: usize);
    fn resetStats(_: auto);
}

export class ReclaimableWordEntry {
    key: Word,
    value: Word,
}

export class ReclaimableWordMap {
    entries: std.ArrayListUnmanaged(ReclaimableWordEntry),
    max_retained_capacity: usize,
    fn init(): ReclaimableWordMap;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn len(): usize;
    fn isEmpty(): bool;
    fn get(key: Word): Word?;
    fn contains(key: Word): bool;
    fn put(_: auto, allocator: std.mem.Allocator, key: Word, value: Word): !void;
    fn reclaim(_: auto, allocator: std.mem.Allocator);
}

export class ReclaimableBuffer {
    words: ReclaimableWords,
    scratch: ReclaimableWords,
    id_map: ReclaimableWordMap,
    fn init(): ReclaimableBuffer;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn wordCount(): usize;
    fn byteCount(): usize;
    fn slice(): &[]Word;
    fn pushWord(_: auto, allocator: std.mem.Allocator, word: Word): !void;
    fn pushWords(_: auto, allocator: std.mem.Allocator, src: &[]Word): !void;
    fn pushInstruction(_: auto, allocator: std.mem.Allocator, inst: Instruction): !void;
    fn reclaim(_: auto, allocator: std.mem.Allocator);
}

export class F16PolyfillVar {
    var_id: Word,
    f32_type_id: Word,
    f16_type_id: Word,
    vector_size: VectorSize?,
}

export class UnpackedF16Pair {
    low_f32_id: Word,
    high_f32_id: Word,
}

export class F16PolyfillContext {
    glsl_ext_inst_id: Word,
    u32_type_id: Word,
    f32_type_id: Word,
    vec2_f32_type_id: Word,
    f16_type_id: Word,
    vec2_f16_type_id: Word,
    const_f32_zero_id: Word,
    fn emitPackHalf2x16(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, block: &mut SpvBlock, vec2_f32_id: Word): !Word;
    fn emitUnpackHalf2x16(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, block: &mut SpvBlock, packed_u32_id: Word): !Word;
    fn emitPackF32PairToHalf2x16(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, block: &mut SpvBlock, low_f32_id: Word, high_f32_id: Word): !Word;
    fn emitPackSingleF32ToHalf(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, block: &mut SpvBlock, val_f32_id: Word): !Word;
    fn emitUnpackHalf2x16ToPair(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, block: &mut SpvBlock, packed_u32_id: Word): !UnpackedF16Pair;
    fn packTwoF32ToU32(low: f32, high: f32): u32;
    fn unpackU32ToTwoF32(packed_val: u32): [2]f32;
}

export class SubgroupTypeContext {
    scope_subgroup_id: Word,
    bool_type_id: Word,
    const_true_id: Word,
    u32_type_id: Word,
    vec4_u32_type_id: Word,
    quad_swap_x_id: Word,
    quad_swap_y_id: Word,
    quad_swap_diag_id: Word,
    spv_version: SpvVersion,
}

export fn mapCollectiveOp(op: CollectiveOperation): GroupOperation;
export fn mapQuadSwapDirection(dir: Direction): QuadSwapDirection;
export fn requiredCapabilityForSubgroupOp(op: SubgroupOperation): Capability;
export fn requiredCapabilityForGatherMode(mode: GatherMode): Capability;
export fn mapSubgroupArithmeticOp(op: SubgroupOperation, kind: ScalarKind, is_scalar: bool): Op?;
export fn emitSubgroupElect(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, caps: &mut SpvCapabilitySet, block: &mut SpvBlock, ctx: SubgroupTypeContext): !Word;
export fn emitSubgroupAllEqual(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, caps: &mut SpvCapabilitySet, block: &mut SpvBlock, ctx: SubgroupTypeContext, value_id: Word): !Word;
export fn emitSubgroupBallot(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, caps: &mut SpvCapabilitySet, block: &mut SpvBlock, ctx: SubgroupTypeContext, predicate_id: Word?): !Word;
export fn emitSubgroupInverseBallot(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, caps: &mut SpvCapabilitySet, block: &mut SpvBlock, ctx: SubgroupTypeContext, ballot_arg_id: Word): !Word;
export fn emitSubgroupBallotFindBit(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, caps: &mut SpvCapabilitySet, block: &mut SpvBlock, ctx: SubgroupTypeContext, order: BallotFindBitOrder, ballot_arg_id: Word): !Word;
export fn emitSubgroupBallotBitCount(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, caps: &mut SpvCapabilitySet, block: &mut SpvBlock, ctx: SubgroupTypeContext, collective_op: CollectiveOperation, ballot_arg_id: Word): !Word;
export fn emitSubgroupBallotBitExtract(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, caps: &mut SpvCapabilitySet, block: &mut SpvBlock, ctx: SubgroupTypeContext, ballot_arg_id: Word, bit_index_id: Word): !Word;
export fn emitSubgroupCollectiveOp(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, caps: &mut SpvCapabilitySet, block: &mut SpvBlock, ctx: SubgroupTypeContext, op: SubgroupOperation, collective_op: CollectiveOperation, scalar_kind: ScalarKind, is_scalar: bool, result_type_id: Word, arg_id: Word): !Word;
export fn emitSubgroupBroadcast(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, caps: &mut SpvCapabilitySet, block: &mut SpvBlock, ctx: SubgroupTypeContext, result_type_id: Word, value_id: Word, lane_id: Word?, is_constant_lane: bool): !Word;
export fn emitSubgroupGather(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, caps: &mut SpvCapabilitySet, block: &mut SpvBlock, ctx: SubgroupTypeContext, mode: GatherMode, result_type_id: Word, arg_id: Word, index_id: Word?): !Word;
export class ExtractedRayDesc {
    ray_flags_id: Word,
    cull_mask_id: Word,
    tmin_id: Word,
    tmax_id: Word,
    ray_origin_id: Word,
    ray_dir_id: Word,
    valid_id: Word?,
}

export class RayFlagConstants {
    skip_triangles_id: Word,
    skip_aabbs_id: Word,
    cull_back_facing_id: Word,
    cull_front_facing_id: Word,
    force_opaque_id: Word,
    force_no_opaque_id: Word,
    cull_opaque_id: Word,
    cull_no_opaque_id: Word,
    rq_initialized_id: Word,
    rq_proceed_id: Word,
    rq_finished_id: Word,
    rq_proceed_finished_id: Word,
}

export class RayQueryTypeContext {
    void_type_id: Word,
    bool_type_id: Word,
    bool_ptr_fn_type_id: Word,
    vec3_bool_type_id: Word,
    u32_type_id: Word,
    u32_ptr_fn_type_id: Word,
    f32_type_id: Word,
    f32_ptr_fn_type_id: Word,
    vec2_f32_type_id: Word,
    vec2_f32_ptr_fn_type_id: Word,
    vec3_f32_type_id: Word,
    mat4x3_f32_type_id: Word,
    mat4x3_f32_ptr_fn_type_id: Word,
    accel_type_id: Word,
    ray_query_type_id: Word,
    ray_query_ptr_fn_type_id: Word,
    ray_desc_type_id: Word,
    ray_intersection_type_id: Word,
    ray_intersection_ptr_fn_type_id: Word,
    ray_vertex_return_type_id: Word,
    const_bool_false_id: Word,
    const_bool_true_id: Word,
    const_f32_zero_id: Word,
    const_u32_0: Word,
    const_u32_1: Word,
    const_u32_2: Word,
    const_u32_3: Word,
    const_u32_4: Word,
    const_u32_5: Word,
    const_u32_6: Word,
    const_u32_7: Word,
    const_u32_8: Word,
    const_u32_9: Word,
    const_u32_10: Word,
    const_committed_id: Word,
    const_candidate_id: Word,
    const_cand_tri_id: Word,
    const_ir_none_id: Word,
    const_ir_tri_id: Word,
    const_ir_gen_id: Word,
    const_ir_aabb_id: Word,
    const_null_intersection_id: Word,
    const_null_vertex_return_id: Word,
    const_hit_kind_front_tri_id: Word,
    flag_consts: RayFlagConstants,
    validate_ray_desc: bool,
}

export fn emitRayFlagsContains(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, block: &mut SpvBlock, ctx: RayQueryTypeContext, flags_id: Word, mask_const_id: Word): !Word;
export fn emitLogicalAnd(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, block: &mut SpvBlock, bool_type_id: Word, lhs_id: Word, rhs_id: Word): !Word;
export fn emitReduceAnd(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, block: &mut SpvBlock, bool_type_id: Word, bools: &[]Word): !Word;
export fn emitLessThanTwoTrue(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, block: &mut SpvBlock, bool_type_id: Word, bools: &[]Word): !Word;
export fn emitVec3IsFinite(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, block: &mut SpvBlock, ctx: RayQueryTypeContext, vec3_id: Word): !Word;
export fn emitExtractRayDesc(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, block: &mut SpvBlock, ctx: RayQueryTypeContext, desc_id: Word, validate: bool): !ExtractedRayDesc;
export class RayQueryVarTrack {
    query_var_id: Word,
    state_tracker_var_id: Word,
    t_max_tracker_var_id: Word,
}

export class RayQueryTracker {
    queries: std.ArrayListUnmanaged(RayQueryVarTrack),
    initialize_fn_id: Word?,
    proceed_fn_id: Word?,
    terminate_fn_id: Word?,
    generate_intersection_fn_id: Word?,
    confirm_intersection_fn_id: Word?,
    get_committed_fn_id: Word?,
    get_candidate_fn_id: Word?,
    get_committed_vertices_fn_id: Word?,
    get_candidate_vertices_fn_id: Word?,
    fn init(): RayQueryTracker;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn reclaim(_: auto);
    fn registerQuery(_: auto, allocator: std.mem.Allocator, query_var_id: Word, state_tracker_var_id: Word, t_max_tracker_var_id: Word): !void;
    fn findQuery(query_var_id: Word): RayQueryVarTrack?;
    fn declareTrackerVars(_: auto, allocator: std.mem.Allocator, id_gen: &mut IdGenerator, func: &mut SpvFunction, ctx: RayQueryTypeContext, query_var_id: Word): !RayQueryVarTrack;
}

export fn requireRayQueryCapabilities(allocator: std.mem.Allocator, caps: &mut SpvCapabilitySet, exts: &mut SpvExtensionSet, need_position_fetch: bool): !void;
export fn emitRayQueryInitialize(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, caps: &mut SpvCapabilitySet, exts: &mut SpvExtensionSet, func: &mut SpvFunction, current_block: &mut SpvBlock, ctx: RayQueryTypeContext, track: RayQueryVarTrack, accel_id: Word, desc_id: Word): !void;
export fn emitRayQueryProceed(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, caps: &mut SpvCapabilitySet, exts: &mut SpvExtensionSet, func: &mut SpvFunction, current_block: &mut SpvBlock, ctx: RayQueryTypeContext, track: RayQueryVarTrack): !Word;
export fn emitRayQueryTerminate(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, caps: &mut SpvCapabilitySet, exts: &mut SpvExtensionSet, func: &mut SpvFunction, current_block: &mut SpvBlock, ctx: RayQueryTypeContext, track: RayQueryVarTrack): !void;
export fn emitRayQueryGenerateIntersection(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, caps: &mut SpvCapabilitySet, exts: &mut SpvExtensionSet, func: &mut SpvFunction, current_block: &mut SpvBlock, ctx: RayQueryTypeContext, track: RayQueryVarTrack, hit_t_id: Word): !void;
export fn emitRayQueryConfirmIntersection(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, caps: &mut SpvCapabilitySet, exts: &mut SpvExtensionSet, func: &mut SpvFunction, current_block: &mut SpvBlock, ctx: RayQueryTypeContext, track: RayQueryVarTrack): !void;
export fn emitRayQueryGetIntersection(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, caps: &mut SpvCapabilitySet, exts: &mut SpvExtensionSet, func: &mut SpvFunction, current_block: &mut SpvBlock, ctx: RayQueryTypeContext, track: RayQueryVarTrack, is_committed: bool): !Word;
export fn emitRayQueryVertexPositions(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, caps: &mut SpvCapabilitySet, exts: &mut SpvExtensionSet, func: &mut SpvFunction, current_block: &mut SpvBlock, ctx: RayQueryTypeContext, track: RayQueryVarTrack, is_committed: bool): !Word;
export fn emitRayQueryProperty(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, caps: &mut SpvCapabilitySet, exts: &mut SpvExtensionSet, block: &mut SpvBlock, op: Op, result_type_id: Word, query_var_id: Word, intersection_id: Word?): !Word;
export fn requireRayTracingPipelineCapabilities(allocator: std.mem.Allocator, caps: &mut SpvCapabilitySet, exts: &mut SpvExtensionSet): !void;
export fn requireHitObjectCapabilities(allocator: std.mem.Allocator, caps: &mut SpvCapabilitySet, exts: &mut SpvExtensionSet): !void;
export fn emitRayPipelineTraceRay(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, caps: &mut SpvCapabilitySet, exts: &mut SpvExtensionSet, func: &mut SpvFunction, current_block: &mut SpvBlock, ctx: RayQueryTypeContext, accel_id: Word, desc_id: Word, payload_id: Word): !void;
export class HitObjectContext {
    hit_object_type_id: Word,
    hit_object_ptr_fn_type_id: Word,
    attribute_var_id: Word,
    ray_ctx: RayQueryTypeContext,
    record_miss_fn_id: Word?,
    record_from_query_fn_id: Word?,
    get_intersection_fn_id: Word?,
    fn reclaim(_: auto);
}

export fn emitHitObjectRecordEmpty(allocator: std.mem.Allocator, caps: &mut SpvCapabilitySet, exts: &mut SpvExtensionSet, block: &mut SpvBlock, hit_object_id: Word): !void;
export fn emitHitObjectRecordMiss(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, caps: &mut SpvCapabilitySet, exts: &mut SpvExtensionSet, block: &mut SpvBlock, ho_ctx: HitObjectContext, hit_object_id: Word, desc_id: Word): !void;
export fn emitHitObjectTraceRay(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, caps: &mut SpvCapabilitySet, exts: &mut SpvExtensionSet, func: &mut SpvFunction, current_block: &mut SpvBlock, ho_ctx: HitObjectContext, hit_object_id: Word, accel_id: Word, desc_id: Word, payload_id: Word): !void;
export fn emitHitObjectExecuteShader(allocator: std.mem.Allocator, caps: &mut SpvCapabilitySet, exts: &mut SpvExtensionSet, block: &mut SpvBlock, hit_object_id: Word, payload_id: Word): !void;
export fn emitHitObjectQuery(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, caps: &mut SpvCapabilitySet, exts: &mut SpvExtensionSet, block: &mut SpvBlock, ho_ctx: HitObjectContext, query: HitObjectQuery, hit_object_id: Word): !Word;
export fn emitHitObjectGetIntersection(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, caps: &mut SpvCapabilitySet, exts: &mut SpvExtensionSet, func: &mut SpvFunction, current_block: &mut SpvBlock, ho_ctx: HitObjectContext, hit_object_id: Word): !Word;
export fn emitHitObjectReorder(allocator: std.mem.Allocator, caps: &mut SpvCapabilitySet, exts: &mut SpvExtensionSet, block: &mut SpvBlock, hit_object_id: Word?, hint_id: Word?, bits_id: Word?): !void;
export class MeshReturnMember {
    ty_id: Word,
    ptr_wg_ty_id: Word,
    ptr_out_ty_id: Word,
    binding: Binding,
    member_index_const_id: Word,
}

export class PerOutputTypeMeshReturnInfo {
    max_length_const_id: Word,
    array_type_id: Word,
    out_struct_field_const_id: Word,
    struct_members: std.ArrayListUnmanaged(MeshReturnMember),
    builtin_block_var_id: Word?,
    binding_var_ids: std.ArrayListUnmanaged(Word),
    fn init(): PerOutputTypeMeshReturnInfo;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clear(_: auto);
}

export class MeshShaderSpvContext {
    topology: MeshOutputTopology,
    max_vertices: u32,
    max_primitives: u32,
    workgroup_size: [3]u32,
    workgroup_size_product_const_id: Word,
    out_variable_id: Word,
    local_invocation_index_var_id: Word,
    task_payload_var_id: Word?,
    u32_type_id: Word,
    u32_ptr_wg_type_id: Word,
    u32_ptr_out_type_id: Word,
    u32_ptr_in_type_id: Word,
    bool_type_id: Word,
    const_u32_0: Word,
    const_u32_1: Word,
    scope_workgroup_id: Word,
    mem_sem_wg_acq_rel_id: Word,
    f32_type_id: Word,
    vec4_f32_type_id: Word,
    const_f32_half_id: Word,
    vertex_info: PerOutputTypeMeshReturnInfo,
    primitive_info: PerOutputTypeMeshReturnInfo,
    primitive_indices_var_id: Word?,
    primitive_indices_elem_type_id: Word,
    primitive_indices_ptr_wg_type_id: Word,
    primitive_indices_ptr_out_type_id: Word,
    primitive_indices_member_const_id: Word,
    flags: WriterFlags,
    fn init(): MeshShaderSpvContext;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn reclaim(_: auto);
    fn totalWorkgroupInvocations(): u32;
}

export fn requireMeshShaderCapabilities(allocator: std.mem.Allocator, caps: &mut SpvCapabilitySet, exts: &mut SpvExtensionSet): !void;
export fn mapMeshOutputTopologyMode(topology: MeshOutputTopology): ExecutionMode;
export fn isMeshPrimitiveIndicesBuiltIn(bi: BuiltIn): bool;
export fn emitMeshExecutionModes(allocator: std.mem.Allocator, caps: &mut SpvCapabilitySet, exts: &mut SpvExtensionSet, layout: &mut LogicalLayout, entry_point_id: Word, ctx: &MeshShaderSpvContext): !void;
export fn emitMeshOutputDecorations(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, caps: &mut SpvCapabilitySet, exts: &mut SpvExtensionSet, layout: &mut LogicalLayout, ctx: &mut MeshShaderSpvContext, interface_vars: &mut std.ArrayListUnmanaged(Word)): !void;
export class ClampedMeshCounts {
    vertex_count_id: Word,
    primitive_count_id: Word,
}

export fn emitMeshWorkgroupBarrier(allocator: std.mem.Allocator, block: &mut SpvBlock, ctx: &MeshShaderSpvContext): !void;
export fn emitSetMeshOutputs(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, caps: &mut SpvCapabilitySet, exts: &mut SpvExtensionSet, block: &mut SpvBlock, ctx: &MeshShaderSpvContext, glsl_ext_inst_id: Word, vertex_count_id: Word, primitive_count_id: Word): !ClampedMeshCounts;
export fn emitMeshTaskDispatch(allocator: std.mem.Allocator, caps: &mut SpvCapabilitySet, exts: &mut SpvExtensionSet, func: &mut SpvFunction, current_block: &mut SpvBlock, ctx: &MeshShaderSpvContext, group_x_id: Word, group_y_id: Word, group_z_id: Word): !void;
export fn emitMeshVertexOutputStore(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, func: &mut SpvFunction, current_block: &mut SpvBlock, ctx: &MeshShaderSpvContext, clamped_vertex_count_id: Word): !void;
export fn emitMeshPrimitiveOutputStore(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, func: &mut SpvFunction, current_block: &mut SpvBlock, ctx: &MeshShaderSpvContext, clamped_primitive_count_id: Word): !void;
export fn emitMeshPrimitiveIndicesStore(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, func: &mut SpvFunction, current_block: &mut SpvBlock, ctx: &MeshShaderSpvContext, clamped_primitive_count_id: Word): !void;
export class MergeTuple {
    value_id: Word,
    block_id: Word,
    fn init(value_id: Word, block_id: Word): MergeTuple;
    fn asPair(): [2]Word;
}

export class LoopContext {
    continuing_id: Word?,
    break_id: Word?,
    fn forLoop(continuing_id: Word, break_id: Word): LoopContext;
    fn forSwitch(outer_continuing_id: Word?, break_id: Word): LoopContext;
    fn hasBreak(): bool;
    fn hasContinue(): bool;
}

export class Selection {
    has_selection: bool,
    merge_label_id: Word,
    merge_tuples: std.ArrayListUnmanaged(MergeTuple),
    fn init(): Selection;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn ifTrue(_: auto, allocator: std.mem.Allocator, id_gen: &mut IdGenerator, func: &mut SpvFunction, current_block: &mut SpvBlock, condition_id: Word, fallback_value_id: Word?): !void;
    fn finish(_: auto, allocator: std.mem.Allocator, id_gen: &mut IdGenerator, func: &mut SpvFunction, current_block: &mut SpvBlock, result_type_id: Word?, true_value_id: Word?): !Word?;
    fn finishVoid(_: auto, allocator: std.mem.Allocator, func: &mut SpvFunction, current_block: &mut SpvBlock): !void;
}

export class IfSelection {
    merge_label_id: Word,
    accept_label_id: Word,
    reject_label_id: Word,
    has_reject: bool,
    fn begin(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, func: &mut SpvFunction, current_block: &mut SpvBlock, condition_id: Word, has_reject: bool): !IfSelection;
    fn enterReject(allocator: std.mem.Allocator, func: &mut SpvFunction, current_block: &mut SpvBlock): !void;
    fn finish(allocator: std.mem.Allocator, func: &mut SpvFunction, current_block: &mut SpvBlock): !void;
}

export class SwitchCaseTarget {
    selector_word: Word?,
    label_id: Word,
    fall_through: bool,
}

export class SwitchBuilder {
    merge_label_id: Word,
    default_label_id: Word,
    targets: std.ArrayListUnmanaged(SwitchCaseTarget),
    fn init(id_gen: &mut IdGenerator): SwitchBuilder;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addCase(_: auto, allocator: std.mem.Allocator, id_gen: &mut IdGenerator, selector_word: Word?, fall_through: bool): !Word;
    fn emitSwitchHeader(_: auto, allocator: std.mem.Allocator, func: &mut SpvFunction, current_block: &mut SpvBlock, selector_id: Word): !void;
    fn finishCase(allocator: std.mem.Allocator, func: &mut SpvFunction, current_block: &mut SpvBlock, case_index: usize): !void;
    fn enterMerge(current_block: &mut SpvBlock);
}

export class LoopBoundState {
    enabled: bool,
    u32_type_id: Word,
    bool_type_id: Word,
    zero_u32_id: Word,
    one_u32_id: Word,
    max_u32_id: Word,
    pre_header_id: Word,
    phi_low_id: Word,
    phi_high_id: Word,
    next_low_id: Word,
    next_high_id: Word,
}

export class LoopBuilder {
    header_label_id: Word,
    body_label_id: Word,
    continuing_label_id: Word,
    merge_label_id: Word,
    pre_header_label_id: Word,
    bound: LoopBoundState,
    fn begin(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, func: &mut SpvFunction, current_block: &mut SpvBlock, bound_state: LoopBoundState): !LoopBuilder;
    fn loopContext(): LoopContext;
    fn enterContinuing(allocator: std.mem.Allocator, func: &mut SpvFunction, current_block: &mut SpvBlock): !void;
    fn finish(allocator: std.mem.Allocator, id_gen: &mut IdGenerator, func: &mut SpvFunction, current_block: &mut SpvBlock, break_if_cond_id: Word?): !void;
}

export class SpvWriter {
    allocator: std.mem.Allocator,
    options: Options,
    physical_layout: PhysicalLayout,
    logical_layout: LogicalLayout,
    id_gen: IdGenerator,
    capabilities_used: SpvCapabilitySet,
    extensions_used: SpvExtensionSet,
    type_cache: SpvTypeCache,
    function_type_cache: SpvFunctionTypeCache,
    const_cache: SpvConstCache,
    int16_consts: std.ArrayListUnmanaged(Int16ConstEntry),
    std140_cache: Std140TypeCache,
    block_decorated_types: std.ArrayListUnmanaged(Word),
    debugs: std.ArrayListUnmanaged(Instruction),
    debug_strings: std.ArrayListUnmanaged(Instruction),
    debug_string_map: std.ArrayListUnmanaged(DebugStringEntry),
    annotations: std.ArrayListUnmanaged(Instruction),
    void_type: Word,
    glsl_ext_id: Word,
    debug_printf_ext_id: Word?,
    global_variables: std.ArrayListUnmanaged(GlobalVarLookupEntry),
    constant_ids: std.ArrayListUnmanaged(Word),
    lookup_function: std.ArrayListUnmanaged(FunctionLookupEntry),
    f16_polyfill: F16Polyfill,
    has_ray_tracing_pipeline: bool,
    hit_object_attribute_var: Word?,
    source_file_id: Word?,
    void_type_emitted: bool,
    glsl_import_emitted: bool,
    fn init(allocator: std.mem.Allocator, opts: Options): !SpvWriter;
    fn deinit(_: auto);
    fn reset(_: auto): !void;
    fn setOptions(_: auto, opts: Options);
    fn nextId(_: auto): Word;
    fn langVersion(): SpvVersion;
    fn flags(): WriterFlags;
    fn getCapabilitiesUsed(): &[]Capability;
    fn getExtensionsUsed(): &[]string;
    fn emitDecl(_: auto, inst_val: Instruction): !void;
    fn ensureVoidTypeEmitted(_: auto): !void;
    fn ensureGlslExtEmitted(_: auto): !void;
    fn checkCapability(cap: Capability): bool;
    fn requireCapability(_: auto, cap: Capability): !void;
    fn requireAnyCapability(_: auto, caps: &[]Capability): !void;
    fn requireAllCapabilities(_: auto, caps: &[]Capability): !void;
    fn requireExtension(_: auto, ext_name: string): !void;
    fn requireHitObjects(_: auto): !void;
    fn requireDebugPrintf(_: auto): !Word;
    fn requestImageFormatCapabilities(_: auto, format: ImageFormat): !void;
    fn requestTypeCapabilities(_: auto, inner: TypeInner): !void;
    fn requestScalarCapabilities(_: auto, sc: Scalar): !void;
    fn requestBuiltInCapabilities(_: auto, bi: SpvBuiltIn): !void;
    fn requestStorageClassCapabilities(_: auto, sc: StorageClass): !void;
    fn getVoidTypeId(_: auto): !Word;
    fn getTypeId(_: auto, lookup_ty: LookupType): !Word;
    fn getHandleTypeId(_: auto, handle: Handle(Type)): !Word;
    fn getOrWriteHandleTypeId(_: auto, ir_module: &Module, handle: Handle(Type)): !Word;
    fn getLocalTypeId(_: auto, local_ty: LocalType): !Word;
    fn getNumericTypeId(_: auto, numeric: NumericType): !Word;
    fn getScalarTypeId(_: auto, sc: Scalar): !Word;
    fn getBoolTypeId(_: auto): !Word;
    fn getU32TypeId(_: auto): !Word;
    fn getI32TypeId(_: auto): !Word;
    fn getF32TypeId(_: auto): !Word;
    fn getVecTypeId(_: auto, size: VectorSize, sc: Scalar): !Word;
    fn getVec2uTypeId(_: auto): !Word;
    fn getVec2fTypeId(_: auto): !Word;
    fn getVec3uTypeId(_: auto): !Word;
    fn getVec4fTypeId(_: auto): !Word;
    fn getVec2BoolTypeId(_: auto): !Word;
    fn getVec3BoolTypeId(_: auto): !Word;
    fn getPointerTypeId(_: auto, base_id: Word, sc: StorageClass): !Word;
    fn getHandlePointerTypeId(_: auto, handle: Handle(Type), sc: StorageClass): !Word;
    fn getFunctionTypeId(_: auto, return_type_id: Word, param_ids: &[]Word): !Word;
    fn getImageTypeId(_: auto, dim: ImageDimension, arrayed: bool, img_class: ImageClass): !Word;
    fn getSamplerTypeId(_: auto): !Word;
    fn getSampledImageTypeId(_: auto, image_type_id: Word): !Word;
    fn getArrayTypeId(_: auto, elem_type_id: Word, length: u32, stride: u32?): !Word;
    fn getRuntimeArrayTypeId(_: auto, elem_type_id: Word, stride: u32?): !Word;
    fn getStructTypeId(_: auto, member_ids: &[]Word, is_block: bool): !Word;
    fn getRayQueryPointerId(_: auto): !Word;
    fn getHitObjectPointerId(_: auto): !Word;
    fn getHitObjectAttributeVar(_: auto): !Word;
    fn getExpressionLookupType(_: auto, tr: TypeResolution): !LookupType;
    fn getExpressionTypeId(_: auto, tr: TypeResolution): !Word;
    fn localTypeFromInner(_: auto, inner: TypeInner): !LocalType?;
    fn makeScalar(_: auto, id: Word, sc: Scalar): !Instruction;
    fn writeNumericTypeDeclaration(_: auto, id: Word, numeric: NumericType): !void;
    fn writeCooperativeTypeDeclaration(_: auto, id: Word, columns: CooperativeSize, rows: CooperativeSize, sc: Scalar, role: CooperativeRole): !void;
    fn writeTypeDeclarationLocal(_: auto, id: Word, local_ty: LocalType): !void;
    fn writeTypeDeclarationArena(_: auto, ir_module: &Module, handle: Handle(Type)): !Word;
    fn needsStd140Compat(ir_module: &Module, handle: Handle(Type)): bool;
    fn writeStd140CompatTypeDeclaration(_: auto, ir_module: &Module, handle: Handle(Type)): !Word?;
    fn getIndexConstant(_: auto, index: Word): !Word;
    fn getConstantBool(_: auto, val: bool): !Word;
    fn getConstantU32(_: auto, val: u32): !Word;
    fn getConstantI32(_: auto, val: i32): !Word;
    fn getConstantF32(_: auto, val: f32): !Word;
    fn getConstantF64(_: auto, val: f64): !Word;
    fn getConstantF16(_: auto, val: f16): !Word;
    fn getConstantU64(_: auto, val: u64): !Word;
    fn getConstantI64(_: auto, val: i64): !Word;
    fn getConstantScalarWith(_: auto, value: u8, sc: Scalar): !Word;
    fn getConstantScalar(_: auto, lit: Literal): !Word;
    fn writeConstantScalar(_: auto, id: Word, lit: Literal, debug_name: string?): !void;
    fn getConstantNull(_: auto, type_id: Word): !Word;
    fn writeConstantNull(_: auto, type_id: Word): !Word;
    fn getConstantComposite(_: auto, type_id: Word, constituents: &[]Word): !Word;
    fn writeConstantComposite(_: auto, id: Word, type_id: Word, constituents: &[]Word, debug_name: string?): !void;
    fn getConstantSplat(_: auto, vec_type_id: Word, size: VectorSize, scalar_const_id: Word): !Word;
    fn getConstantHandle(_: auto, ir_module: &Module, handle: Handle(Constant)): !Word;
    fn getExpressionConstant(_: auto, ir_module: &Module, expr_handle: Handle(Expression)): !Word;
    fn writeConstantExpr(_: auto, handle: Handle(Expression), ir_module: &Module, mod_info: (&ModuleInfo)?): !Word;
    fn writeSpecConstant(_: auto, ir_module: &Module, ov_handle: Handle(Override)): !Word;
    fn decorate(_: auto, id: Word, decoration: Decoration, operands: &[]Word): !void;
    fn memberDecorate(_: auto, struct_id: Word, member_idx: Word, decoration: Decoration, operands: &[]Word): !void;
    fn decorateString(_: auto, id: Word, decoration: Decoration, text: string): !void;
    fn decorateBlockOnce(_: auto, struct_id: Word): !void;
    fn decorateNonUniformBindingArrayAccess(_: auto, id: Word): !void;
    fn resolveResourceBinding(_: auto, res_binding: ResourceBinding): !BindingInfo;
    fn writeResourceBindingDecorations(_: auto, id: Word, res_binding: ResourceBinding): !BindingInfo;
    fn writeMemoryDecorations(_: auto, id: Word, mem_decs: MemoryDecorations): !void;
    fn writeStorageAccessDecorations(_: auto, id: Word, access: StorageAccess): !void;
    fn writeBuiltInDecoration(_: auto, id: Word, bi: SpvBuiltIn, invariant: bool): !void;
    fn writeLocationDecoration(_: auto, id: Word, location: u32, blend_src: u32?): !void;
    fn writeInterpolationDecorations(_: auto, id: Word, stage: ShaderStage, sc: StorageClass, interp: Interpolation?, sampling: Sampling?, per_primitive: bool): !void;
    fn mapBinding(_: auto, stage: ShaderStage, sc: StorageClass, binding: Binding): !BindingDecorations;
    fn writeBindingDecorations(_: auto, id: Word, stage: ShaderStage, sc: StorageClass, binding: Binding): !void;
    fn emitBindingDecorations(_: auto, id: Word, decs: BindingDecorations): !void;
    fn writeBindingStructMember(_: auto, struct_id: Word, member_idx: Word, decs: BindingDecorations): !void;
    fn writeStructMemberDecorations(_: auto, struct_id: Word, member_idx: u32, member: StructMember, types: &UniqueArena(Type)): !void;
    fn writeDebugName(_: auto, target_id: Word, label: string): !void;
    fn writeDebugMemberName(_: auto, struct_id: Word, member_idx: Word, label: string): !void;
    fn writeDebugString(_: auto, text: string): !Word;
    fn writeDebugLine(_: auto, block: &mut SpvBlock, line_num: u32, col_num: u32): !void;
    fn writeDebugNoLine(_: auto, block: &mut SpvBlock): !void;
    fn writeModuleProcessed(_: auto, process: string): !void;
    fn writeSourceDebugInfo(_: auto, info: DebugInfo): !Word;
    fn writeGlobalVariable(_: auto, ir_module: &Module, handle: Handle(GlobalVariable), global_var: &GlobalVariable): !SpvGlobalVariable;
    fn putGlobalVariable(_: auto, handle: Handle(GlobalVariable), info: SpvGlobalVariable): !void;
    fn getGlobalVariable(handle: Handle(GlobalVariable)): SpvGlobalVariable?;
    fn getGlobalVariableId(handle: Handle(GlobalVariable)): Word?;
    fn getConstantExprId(handle: Handle(Expression)): Word?;
    fn registerFunctionId(_: auto, handle: Handle(Function), id: Word): !void;
    fn getFunctionId(handle: Handle(Function)): Word?;
    fn pushFunction(_: auto, func: &SpvFunction): !void;
    fn pushFunctionDeclaration(_: auto, func: &SpvFunction): !void;
    fn needsF16Polyfill(ty_inner: TypeInner): bool;
    fn getF16PolyfillF32TypeId(_: auto, ty_inner: TypeInner): !Word;
    fn loadIoWithF16Polyfill(_: auto, block: &mut SpvBlock, var_id: Word, target_type_id: Word, ty_inner: TypeInner): !Word;
    fn storeIoWithF16Polyfill(_: auto, block: &mut SpvBlock, var_id: Word, value_id: Word, ty_inner: TypeInner): !void;
    fn writeVarying(_: auto, ir_module: &Module, stage: ShaderStage, base_sc: StorageClass, debug_name: string?, ty_handle: Handle(Type), binding: Binding): !VaryingVar;
    fn trackOutputBuiltIn(ctx: &mut EntryPointContext, binding: Binding, var_id: Word);
    fn writeEntryPointInterface(_: auto, ir_module: &Module, entry_point: &EntryPoint, ep_info: (&FunctionInfo)?): !EntryPointContext;
    fn writeEntryPointHeader(_: auto, exec_model: ExecutionModel, function_id: Word, ep_name: string, interface_ids: &[]Word): !void;
    fn writeSingleExecutionMode(_: auto, function_id: Word, mode: ExecutionMode, args: &[]Word): !void;
    fn writeExecutionModes(_: auto, ir_module: &Module, entry_point: &EntryPoint, function_id: Word): !ExecutionModel;
    fn writeEntryPointWrapper(_: auto, ir_module: &Module, entry_point: &EntryPoint, ep_info: (&FunctionInfo)?, inner_func_id: Word?): !EntryPointEmitResult;
    fn storeEntryPointOutput(_: auto, block: &mut SpvBlock, stage: ShaderStage, out_var: VaryingVar, val_id: Word, ty_inner: TypeInner): !void;
    fn emitCoordinateSpaceAdjustment(_: auto, block: &mut SpvBlock, pos_id: Word): !Word;
    fn emitForcePointSize(_: auto, block: &mut SpvBlock, point_size_var_id: Word): !void;
    fn emitClampFragDepth(_: auto, block: &mut SpvBlock, depth_id: Word): !Word;
    fn emitWorkgroupZeroInit(_: auto, block: &mut SpvBlock, ep_info: (&FunctionInfo)?): !void;
    fn writeControlBarrier(_: auto, barrier: Barrier, block: &mut SpvBlock): !void;
    fn writeMemoryBarrier(_: auto, barrier: Barrier, block: &mut SpvBlock): !void;
}

export class SpvLayoutEmitter {
    writer: &mut SpvWriter,
    fn writePhysicalLayout(_: auto);
    fn writeLogicalLayoutHeader(_: auto, ir_module: &Module, mod_info: (&ModuleInfo)?, ep_index: usize?, debug_info: DebugInfo?): !void;
    fn finalizeLogicalLayout(_: auto, has_entry_points: bool): !void;
    fn writeLogicalLayout(_: auto, ir_module: &Module, mod_info: (&ModuleInfo)?, ep_index: usize?, debug_info: DebugInfo?): !void;
    fn assembleWords(_: auto, out: &mut std.ArrayListUnmanaged(Word)): !void;
    fn writeModule(_: auto, ir_module: &Module, mod_info: (&ModuleInfo)?, pipeline_options: PipelineOptions?, debug_info: DebugInfo?, out: &mut std.ArrayListUnmanaged(Word)): !void;
    fn buildBoundsCheckConsts(_: auto): !BoundsCheckConsts;
    fn buildImageTypeContext(_: auto): !ImageTypeContext;
}

export enum BindingDecorations {
    None,
    BuiltIn { builtin: SpvBuiltIn, extras: [MAX_EXTRA_DECORATIONS]Decoration, extra_count: u8 },
    Location { location: u32, extras: [MAX_EXTRA_DECORATIONS]Decoration, extra_count: u8, blend_src: u32? }
}

export class Std140TypeInfo {
    orig_handle: Handle(Type),
    type_id: Word,
    member_indices: std.ArrayListUnmanaged(u32),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class Std140TypeCache {
    entries: std.ArrayListUnmanaged(Std140TypeInfo),
    fn init(): Std140TypeCache;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clear(_: auto, allocator: std.mem.Allocator);
    fn get(handle: Handle(Type)): (&Std140TypeInfo)?;
    fn getTypeId(handle: Handle(Type)): Word?;
    fn put(_: auto, allocator: std.mem.Allocator, info: Std140TypeInfo): !void;
}

export class FunctionLookupEntry {
    handle: Handle(Function),
    id: Word,
}

export class GlobalVarLookupEntry {
    handle: Handle(GlobalVariable),
    info: SpvGlobalVariable,
}

export class Int16ConstEntry {
    is_signed: bool,
    bits: u16,
    id: Word,
}

export class DebugStringEntry {
    text: string,
    id: Word,
}

export class DebugInfoInner {
    source_code: string,
    source_file_id: Word,
}

export class FunctionInterface {
    stage: ShaderStage,
    task_payload: Handle(GlobalVariable)?,
    mesh_info: MeshStageInfo?,
    workgroup_size: [3]u32,
    ctx: EntryPointContext,
    fn init(ep: &EntryPoint): FunctionInterface;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class EntryPointEmitResult {
    function_id: Word,
    exec_model: ExecutionModel,
}

export fn bindingContainsBuiltIn(types: &UniqueArena(Type), binding: Binding?, ty: Handle(Type), target: BuiltIn): bool;
export fn moduleHasStorageBuffers(ir_module: &Module): bool;
export fn moduleHasViewIndex(ir_module: &Module): bool;
export fn moduleUsesRayQuery(ir_module: &Module): bool;
export fn moduleUsesRayTracingPipeline(ir_module: &Module, ep_index: usize?): bool;
export fn moduleUsesMeshShaders(ir_module: &Module): bool;
export fn moduleUsesInvocationReorder(ir_module: &Module): bool;
export class WgslEnableFlags {
    f16: bool,
    dual_source_blending: bool,
    clip_distances: bool,
    subgroups: bool,
    primitive_index: bool,
    fn empty(): WgslEnableFlags;
    fn writeDirectives(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): !void;
}

export fn wgslScalarName(s: Scalar): string;
export fn wgslVectorPrefix(sz: VectorSize): string;
export fn wgslAddressSpaceName(space: AddressSpace): string;
export fn wgslBuiltInAttributeName(bi: BuiltIn): string?;
export fn wgslStageAttribute(stage: ShaderStage): string;
export fn wgslInterpolationAttribute(interp: Interpolation, sampling: Sampling?): string;
export fn wgslStorageFormatName(fmt: StorageFormat): string;
export fn wgslMathFunctionName(fun: MathFunction): string;
export fn wgslAtomicFunctionName(fun: AtomicFunction): string;
export fn wgslBarrierCall(barrier: Barrier): string;
export fn wgslSubgroupFunctionName(op: SubgroupOperation, collective: CollectiveOperation): string;
export fn emitWgslInverse2x2Polyfill(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): !void;
export fn emitWgslInverse3x3Polyfill(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): !void;
export class WgslWriter {
    out: std.ArrayListUnmanaged(u8),
    flags: WgslWriterFlags,
    namer: Namer,
    names: NameMap,
    need_bake_expressions: NeedBakeExpressions,
    baked_names: std.ArrayListUnmanaged(BakedNameEntry),
    layouter: Layouter,
    fn init(flags: WgslWriterFlags): WgslWriter;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clearBakedNames(_: auto, allocator: std.mem.Allocator);
    fn registerBakedName(_: auto, allocator: std.mem.Allocator, handle: Handle(Expression), name: []u8): !void;
    fn makeExprEmitter(_: auto): WgslExprEmitter;
    fn finish(_: auto, allocator: std.mem.Allocator): ![]u8;
    fn write(_: auto, allocator: std.mem.Allocator, module: &Module, info: &ModuleInfo): !void;
    fn writeEnableDirectives(_: auto, allocator: std.mem.Allocator, module: &Module): !void;
    fn writeModuleDiagnosticFilters(_: auto, allocator: std.mem.Allocator, module: &Module): !void;
    fn writeStructDeclarations(_: auto, allocator: std.mem.Allocator, module: &Module): !void;
    fn isPredeclaredType(module: &Module, handle: Handle(Type)): bool;
    fn writeConstants(_: auto, allocator: std.mem.Allocator, module: &Module): !void;
    fn writeOverrides(_: auto, allocator: std.mem.Allocator, module: &Module): !void;
    fn writeGlobalVariables(_: auto, allocator: std.mem.Allocator, module: &Module): !void;
    fn writeEntryPoint(_: auto, allocator: std.mem.Allocator, module: &Module, ep_index: EntryPointIndex, ep: &EntryPoint, ep_info: &FunctionInfo): !void;
    fn writeFunction(_: auto, allocator: std.mem.Allocator, module: &Module, func: &Function, func_ty: FunctionType, func_info: &FunctionInfo, stage: ShaderStage?): !void;
    fn writeBlock(_: auto, allocator: std.mem.Allocator, module: &Module, func_ctx: &FunctionCtx, block: &Block, level: Level): !void;
    fn writeStatement(_: auto, allocator: std.mem.Allocator, module: &Module, func_ctx: &FunctionCtx, stmt: &Statement, level: Level): !void;
    fn bakeExpression(_: auto, allocator: std.mem.Allocator, module: &Module, func_ctx: &FunctionCtx, handle: Handle(Expression), level: Level): !void;
    fn allocateBakeName(_: auto, allocator: std.mem.Allocator, func_ctx: &FunctionCtx, handle: Handle(Expression)): ![]u8;
    fn writeResultPrefix(_: auto, allocator: std.mem.Allocator, module: &Module, func_ctx: &FunctionCtx, result: Handle(Expression)): !void;
    fn writeSwitch(_: auto, allocator: std.mem.Allocator, module: &Module, func_ctx: &FunctionCtx, selector: Handle(Expression), cases: &[]SwitchCase, level: Level): !void;
    fn writeBarrier(_: auto, allocator: std.mem.Allocator, barrier: Barrier, level: Level): !void;
    fn writeRayQuery(_: auto, allocator: std.mem.Allocator, module: &Module, func_ctx: &FunctionCtx, query: Handle(Expression), fun: RayQueryFunction, level: Level): !void;
    fn writeSubgroupGather(_: auto, allocator: std.mem.Allocator, module: &Module, func_ctx: &FunctionCtx, mode: GatherMode, argument: Handle(Expression), result: Handle(Expression), level: Level): !void;
    fn writeSubgroupCollective(_: auto, allocator: std.mem.Allocator, module: &Module, func_ctx: &FunctionCtx, op: SubgroupOperation, collective_op: CollectiveOperation, argument: Handle(Expression), result: Handle(Expression), level: Level): !void;
}

export fn writeWgslString(allocator: std.mem.Allocator, module: &Module, info: &ModuleInfo, flags: WgslWriterFlags): ![]u8;
export class WgslWriterFlags {
    bits: u32,
    fn empty(): WgslWriterFlags;
    fn contains(other: WgslWriterFlags): bool;
    fn unionWith(other: WgslWriterFlags): WgslWriterFlags;
}

export fn wgslSupportedCapabilities(): Capabilities;
export fn atomicFunctionToWgsl(fun: AtomicFunction): string;
export fn derivativeToWgsl(axis: DerivativeAxis, ctrl: DerivativeControl): string;
export fn cooperativeSizeToWgsl(sz: CooperativeSize): string;
export fn cooperativeRoleToWgsl(role: CooperativeRole): string;
export fn wgslAppendFmt(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), comptime fmt: string, args: auto): !void;
export fn writeWgslDiagnosticRule(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), rule: FilterableTriggeringRule): !void;
export fn writeWgslDiagnosticFilter(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), filter: DiagnosticFilter, is_attribute: bool): !void;
export fn writeWgslBindingAttributes(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), binding: Binding, stage: ShaderStage?): !void;
export fn writeWgslTypeHandle(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), module: &Module, names: &NameMap, handle: Handle(Type)): !void;
export fn writeWgslTypeInner(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), module: &Module, names: &NameMap, inner: TypeInner): !void;
export fn writeWgslImageType(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), dim: ImageDimension, arrayed: bool, img_class: ImageClass): !void;
export fn writeWgslTypeResolution(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), module: &Module, names: &NameMap, res: TypeResolution): !void;
export fn writeWgslLiteral(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), lit: Literal): !void;
export fn writeWgslGlobalExpression(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), module: &Module, names: &NameMap, handle: Handle(Expression)): !void;
export class WgslExprEmitter {
    names: &NameMap,
    need_bake: &NeedBakeExpressions,
    baked_names: &std.ArrayListUnmanaged(BakedNameEntry),
    flags: WgslWriterFlags,
    fn getBakedName(handle: Handle(Expression)): string?;
    fn writeExpr(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), module: &Module, func_ctx: &FunctionCtx, handle: Handle(Expression)): !void;
    fn writeExprWithParens(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), module: &Module, func_ctx: &FunctionCtx, handle: Handle(Expression)): !void;
    fn writeExprInner(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), module: &Module, func_ctx: &FunctionCtx, handle: Handle(Expression)): !void;
    fn writeBinaryOperand(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), module: &Module, func_ctx: &FunctionCtx, operand: Handle(Expression), parent_prec: u8, is_rhs: bool): !void;
    fn isPointerParam(func_ctx: &FunctionCtx, module: &Module, handle: Handle(Expression)): bool;
    fn writeAccessBase(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), module: &Module, func_ctx: &FunctionCtx, base: Handle(Expression)): !void;
    fn writeAccessIndex(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), module: &Module, func_ctx: &FunctionCtx, base: Handle(Expression), index: u32): !void;
    fn writeImageSample(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), module: &Module, func_ctx: &FunctionCtx, image: Handle(Expression), sampler: Handle(Expression), gather: SwizzleComponent?, coordinate: Handle(Expression), array_index: Handle(Expression)?, offset: Handle(Expression)?, level: SampleLevel, depth_ref: Handle(Expression)?, clamp_to_edge: bool): !void;
    fn writeImageQuery(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), module: &Module, func_ctx: &FunctionCtx, image: Handle(Expression), query: ImageQuery): !void;
}

export class BakedNameEntry {
    handle: Handle(Expression),
    name: []u8,
}

export fn SymbolTable(comptime V: type): type;
export fn applyDefaultInterpolation(binding: &mut Binding, ty_inner: TypeInner);
export fn generateRayDescType(allocator: std.mem.Allocator, module: &mut Module): !Handle(Type);
export fn generateRayIntersectionType(allocator: std.mem.Allocator, module: &mut Module): !Handle(Type);
export class FrontTypifier {
    inner: Typifier,
    fn init(): FrontTypifier;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clear(_: auto);
    fn grow(_: auto, allocator: std.mem.Allocator, handle: Handle(Expression), expressions: &Arena(Expression), ctx: &ResolveContext): !void;
    fn get(handle: Handle(Expression)): TypeResolution;
    fn getInner(handle: Handle(Expression), types: &UniqueArena(Type)): TypeInner;
    fn registerType(_: auto, allocator: std.mem.Allocator, handle: Handle(Expression), types: &mut UniqueArena(Type)): !Handle(Type);
}

export class UpgradedGlobals {
    globals: std.ArrayListUnmanaged(Handle(GlobalVariable)),
    fn init(): UpgradedGlobals;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn insert(_: auto, allocator: std.mem.Allocator, handle: Handle(GlobalVariable)): !void;
    fn contains(handle: Handle(GlobalVariable)): bool;
    fn isEmpty(): bool;
}

export class GlslDefine {
    name: string,
    value: string,
}

export class GlslOptions {
    stage: ShaderStage,
    defines: &[]GlslDefine,
    fn fromStage(stage: ShaderStage): GlslOptions;
    fn withDefines(stage: ShaderStage, defines: &[]GlslDefine): GlslOptions;
}

export enum GlslProfile {
    Core = 0,
    Es = 1,
    Compatibility = 2
}

export enum Precision {
    Low = 0,
    Medium = 1,
    High = 2
}

export enum StorageQualifier {
    AddressSpace,
    Input,
    Output,
    Const
}

export enum StructLayout {
    Std140 = 0,
    Std430 = 1
}

export enum ParameterQualifier {
    In = 0,
    Out = 1,
    InOut = 2,
    Const = 3
}

export enum QualifierKey {
    Named,
    Layout,
    Format,
    Index
}

export enum QualifierValue {
    None,
    Uint,
    Layout,
    Format
}

export class LayoutQualifierEntry {
    key: QualifierKey,
    value: QualifierValue,
    span: Span,
    used: bool,
}

export class SpannedStorage {
    value: StorageQualifier,
    span: Span,
}

export class SpannedInterpolation {
    value: Interpolation,
    span: Span,
}

export class SpannedPrecision {
    value: Precision,
    span: Span,
}

export class SpannedSampling {
    value: Sampling,
    span: Span,
}

export class SpannedStorageAccess {
    value: StorageAccess,
    span: Span,
}

export class TypeQualifiers {
    span: Span,
    storage: SpannedStorage,
    has_explicit_storage: bool,
    invariant: Span?,
    interpolation: SpannedInterpolation?,
    precision: SpannedPrecision?,
    sampling: SpannedSampling?,
    storage_access: SpannedStorageAccess?,
    layout_qualifiers: std.ArrayListUnmanaged(LayoutQualifierEntry),
    fn init(): TypeQualifiers;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn setLayout(_: auto, allocator: std.mem.Allocator, key: QualifierKey, value: QualifierValue, span: Span): !void;
    fn takeLayoutNamed(_: auto, name: string): QualifierValue?;
    fn takeLayoutUint(_: auto, name: string): u32?;
    fn takeLayoutFlag(_: auto, name: string): bool;
    fn takeStructLayout(_: auto): StructLayout?;
    fn takeStorageFormat(_: auto): StorageFormat?;
    fn takeIndex(_: auto): u32?;
    fn unusedErrors(allocator: std.mem.Allocator, errors: &mut std.ArrayListUnmanaged(GlslError)): !void;
}

export enum GlobalLookupKind {
    Variable,
    Constant { constant: Handle(Constant), ty: Handle(Type) },
    Override { override_handle: Handle(Override), ty: Handle(Type) },
    BlockSelect { variable: Handle(GlobalVariable), member_index: u32 }
}

export class GlobalLookup {
    kind: GlobalLookupKind,
    entry_arg: usize?,
    mutable: bool,
}

export class ParameterInfo {
    qualifier: ParameterQualifier,
    depth: bool,
}

export enum BuiltinMacroId {
    MathFunc = 0,
    Atan = 1,
    Mod = 2,
    Mix = 3,
    Clamp = 4,
    MinMax = 5,
    Modf = 6,
    Frexp = 7,
    Ldexp = 8,
    RelationalFunc = 9,
    VectorCompare = 10,
    Not = 11,
    FloatBitsToInt = 12,
    FloatBitsToUint = 13,
    IntBitsToFloat = 14,
    UintBitsToFloat = 15,
    MatrixCompMult = 16,
    OuterProduct = 17,
    Derivative = 18,
    Texture = 19,
    TextureProj = 20,
    TextureLod = 21,
    TextureOffset = 22,
    TexelFetch = 23,
    TexelFetchOffset = 24,
    TextureProjOffset = 25,
    TextureLodOffset = 26,
    TextureProjLod = 27,
    TextureProjLodOffset = 28,
    TextureGrad = 29,
    TextureGradOffset = 30,
    TextureProjGrad = 31,
    TextureProjGradOffset = 32,
    TextureGather = 33,
    TextureGatherOffset = 34,
    TextureSize = 35,
    TextureQueryLevels = 36,
    TextureSamples = 37,
    ImageSize = 38,
    ImageLoad = 39,
    ImageStore = 40,
    ImageAtomic = 41,
    Atomic = 42,
    AtomicCompSwap = 43,
    ControlBarrier = 44,
    MemoryBarrier = 45,
    SubgroupBarrier = 46,
    SubgroupElect = 47,
    SubgroupBallot = 48,
    SubgroupBallotBitOp = 49,
    SubgroupBroadcast = 50,
    SubgroupBroadcastFirst = 51,
    SubgroupShuffle = 52,
    SubgroupCollective = 53,
    SubgroupQuad = 54,
    BitfieldExtract = 55,
    BitfieldInsert = 56,
    PackUnpack = 57,
    CombineSampler = 58
}

export enum FunctionKind {
    Call,
    Macro { id: BuiltinMacroId, sub_op: u16 }
}

export class Overload {
    parameters: std.ArrayListUnmanaged(Handle(Type)),
    parameters_info: std.ArrayListUnmanaged(ParameterInfo),
    kind: FunctionKind,
    defined: bool,
    internal: bool,
    void: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class BuiltinVariations {
    bits: u32,
    fn contains(other: BuiltinVariations): bool;
    fn insert(_: auto, other: BuiltinVariations);
    fn unionWith(other: BuiltinVariations): BuiltinVariations;
}

export class FunctionDeclaration {
    name: string,
    overloads: std.ArrayListUnmanaged(Overload),
    variations: BuiltinVariations,
    fn init(name: string): FunctionDeclaration;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class EntryArg {
    name: string?,
    binding: Binding,
    handle: Handle(GlobalVariable),
    storage: StorageQualifier,
}

export class VariableReference {
    expr: Handle(Expression),
    load: bool,
    mutable: bool,
    constant: Handle(Constant)?,
    constant_ty: Handle(Type)?,
    entry_arg: usize?,
}

export enum FunctionCallKind {
    TypeConstructor,
    Function
}

export class FunctionCall {
    kind: FunctionCallKind,
    args: std.ArrayListUnmanaged(Handle(HirExpr)),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export enum HirExprKind {
    Sequence,
    Access { base: Handle(HirExpr), index: Handle(HirExpr) },
    Select { base: Handle(HirExpr), field: string },
    Literal,
    Binary { left: Handle(HirExpr), op: BinaryOperator, right: Handle(HirExpr) },
    Unary { op: UnaryOperator, expr: Handle(HirExpr) },
    Variable,
    Call,
    Conditional { condition: Handle(HirExpr), accept: Handle(HirExpr), reject: Handle(HirExpr) },
    Assign { tgt: Handle(HirExpr), value: Handle(HirExpr) },
    PrePostfix { op: BinaryOperator, postfix: bool, expr: Handle(HirExpr) },
    Method { expr: Handle(HirExpr), name: string, args: std.ArrayListUnmanaged(Handle(HirExpr)) }
}

export class HirExpr {
    kind: HirExprKind,
    meta: Span,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ProgramMeta {
    version: u16,
    profile: GlslProfile,
    stage: ShaderStage,
    workgroup_size: [3]u32,
    early_fragment_tests: bool,
    depth_mode: EarlyDepthTest?,
    default_precision_float: Precision,
    default_precision_int: Precision,
    extensions: std.ArrayListUnmanaged(string),
    fn init(stage: ShaderStage): ProgramMeta;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addExtension(_: auto, allocator: std.mem.Allocator, name: string): !void;
    fn hasExtension(name: string): bool;
}

export class GlslTypeLayout {
    size: u32,
    alignment: u32,
}

export fn calculateOffset(allocator: std.mem.Allocator, ty: Handle(Type), meta: Span, layout: StructLayout, types: &mut UniqueArena(Type), errors: &mut std.ArrayListUnmanaged(GlslError)): !GlslTypeLayout;
export fn layoutStructMembers(allocator: std.mem.Allocator, members: []StructMember, meta: Span, layout: StructLayout, types: &mut UniqueArena(Type), errors: &mut std.ArrayListUnmanaged(GlslError)): !GlslTypeLayout;
export class BuiltinVarDesc {
    name: string,
    builtin: BuiltIn,
    ty: TypeInner,
    storage: StorageQualifier,
    mutable: bool,
}

export fn lookupBuiltinVariable(name: string, stage: ShaderStage): BuiltinVarDesc?;
export enum BuiltinCallResult {
    NotBuiltin,
    Value,
    Void
}

export fn lookupDirectMathBuiltin(name: string): MathFunction?;
export fn isGlslBuiltinFunction(name: string): bool;
export fn lowerBuiltinCall(allocator: std.mem.Allocator, ctx: &mut GlslContext, name: string, args: &[]Handle(Expression), span: Span, body: &mut Block): !BuiltinCallResult;
export class GlslBuiltInVarInfo {
    built_in: BuiltIn,
    scalar: Scalar,
    vec_size: u8,
    is_input: bool,
    is_output: bool,
    stage_mask: u8,
}

export fn resolveGlslBuiltInVar(name: &[]u8, stage: ShaderStage): GlslBuiltInVarInfo?;
export enum GlslBuiltinFnKind {
    Unknown,
    Math,
    Relational,
    Derivative,
    TextureSample,
    TextureLod,
    TextureGrad,
    TextureOffset,
    TextureGather,
    TexelFetch,
    TextureSize,
    TextureQueryLevels,
    TextureSamples,
    ImageLoad,
    ImageStore,
    ImageSize,
    AtomicOp,
    AtomicCompSwap,
    Barrier,
    MemoryBarrier,
    BitcastFloatToInt,
    BitcastFloatToUint,
    BitcastIntToFloat,
    BitcastUintToFloat,
    SubgroupOp,
    SubgroupBallot
}

export class GlslBuiltinFnDesc {
    kind: GlslBuiltinFnKind,
    math_fn: MathFunction?,
    rel_fn: RelationalFunction?,
    deriv_axis: DerivativeAxis?,
    deriv_ctrl: DerivativeControl?,
    atomic_fn: AtomicFunction?,
    subgroup_op: SubgroupOperation?,
    collective_op: CollectiveOperation?,
    fn unknown(): GlslBuiltinFnDesc;
    fn ofKind(k: GlslBuiltinFnKind): GlslBuiltinFnDesc;
    fn ofMath(m: MathFunction): GlslBuiltinFnDesc;
    fn ofRelational(r: RelationalFunction): GlslBuiltinFnDesc;
    fn ofDeriv(ax: DerivativeAxis, ct: DerivativeControl): GlslBuiltinFnDesc;
    fn ofAtomic(af: AtomicFunction): GlslBuiltinFnDesc;
    fn ofSubgroup(op: SubgroupOperation, col: CollectiveOperation): GlslBuiltinFnDesc;
}

export fn resolveGlslBuiltinFunction(name: &[]u8): GlslBuiltinFnDesc;
export fn resolveGlslStorageFormat(qualifier: &[]u8): StorageFormat?;
export class StmtContext {
    hir_exprs: Arena(HirExpr),
    fn init(): StmtContext;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn append(_: auto, allocator: std.mem.Allocator, expr: HirExpr): !Handle(HirExpr);
    fn get(handle: Handle(HirExpr)): HirExpr;
    fn getConstPtr(handle: Handle(HirExpr)): &HirExpr;
}

export enum ExprPos {
    Lhs,
    Rhs,
    AccessBase { constant_index: bool }
}

export class LoweredExpr {
    handle: Handle(Expression),
    is_pointer: bool,
    mutable: bool,
    sampler: Handle(Expression)?,
}

export class SamplerBindingPair {
    image_expr: Handle(Expression),
    sampler_expr: Handle(Expression),
}

export class ParsedSwizzle {
    components: [4]SwizzleComponent,
    len: u8,
    has_duplicates: bool,
    max_index: u8,
    fn vectorSize(): VectorSize?;
    fn isValidFor(vec_size: VectorSize): bool;
}

export class BinaryOperands {
    left: Handle(Expression),
    right: Handle(Expression),
    left_inner: TypeInner,
    right_inner: TypeInner,
}

export class GlslContext {
    module: &mut Module,
    function: &mut Function,
    emitter: Emitter,
    typifier: FrontTypifier,
    symbol_table: SymbolTable(VariableReference),
    samplers: std.ArrayListUnmanaged(SamplerBindingPair),
    errors: &mut std.ArrayListUnmanaged(GlslError),
    meta: &ProgramMeta,
    is_const_context: bool,
    fn init(module: &mut Module, function: &mut Function, errors: &mut std.ArrayListUnmanaged(GlslError), meta: &ProgramMeta): GlslContext;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn emitStart(_: auto);
    fn emitRestart(_: auto, allocator: std.mem.Allocator, body: &mut Block, span: Span): !void;
    fn emitFlush(_: auto, allocator: std.mem.Allocator, body: &mut Block, span: Span): !void;
    fn addExpression(_: auto, allocator: std.mem.Allocator, expr: Expression, span: Span, body: &mut Block): !Handle(Expression);
    fn addLiteral(_: auto, allocator: std.mem.Allocator, lit: Literal, span: Span, body: &mut Block): !Handle(Expression);
    fn addLocalVar(_: auto, allocator: std.mem.Allocator, name: string?, ty: Handle(Type), init_expr: Handle(Expression)?, span: Span, body: &mut Block): !Handle(Expression);
    fn resolveType(_: auto, allocator: std.mem.Allocator, expr: Handle(Expression), span: Span): !TypeResolution;
    fn resolveTypeInner(_: auto, allocator: std.mem.Allocator, expr: Handle(Expression), span: Span): !TypeInner;
    fn resolveTypeHandle(_: auto, allocator: std.mem.Allocator, expr: Handle(Expression), span: Span): !Handle(Type);
    fn pushScope(_: auto, allocator: std.mem.Allocator): !void;
    fn popScope(_: auto);
    fn addVar(_: auto, allocator: std.mem.Allocator, name: string, var_ref: VariableReference): !VariableReference?;
    fn lookupLocalVar(name: string): VariableReference?;
    fn registerSamplerPair(_: auto, allocator: std.mem.Allocator, image_expr: Handle(Expression), sampler_expr: Handle(Expression)): !void;
    fn findSamplerFor(image_expr: Handle(Expression)): Handle(Expression)?;
    fn loadIfPointer(_: auto, allocator: std.mem.Allocator, expr: Handle(Expression), span: Span, body: &mut Block): !Handle(Expression);
    fn implicitConversion(_: auto, allocator: std.mem.Allocator, expr: Handle(Expression), span: Span, target_scalar: Scalar, body: &mut Block): !Handle(Expression);
    fn explicitConversion(_: auto, allocator: std.mem.Allocator, expr: Handle(Expression), span: Span, target_scalar: Scalar, body: &mut Block): !Handle(Expression);
    fn splat(_: auto, allocator: std.mem.Allocator, expr: Handle(Expression), size: VectorSize, span: Span, body: &mut Block): !Handle(Expression);
    fn vectorResize(_: auto, allocator: std.mem.Allocator, target_size: VectorSize, expr: Handle(Expression), span: Span, body: &mut Block): !Handle(Expression);
    fn harmonizeBinaryOperands(_: auto, allocator: std.mem.Allocator, op: BinaryOperator, left_in: Handle(Expression), left_span: Span, right_in: Handle(Expression), right_span: Span, body: &mut Block): !BinaryOperands;
    fn lowerSwizzle(_: auto, allocator: std.mem.Allocator, base: Handle(Expression), vec_size: VectorSize, swizzle: ParsedSwizzle, span: Span, body: &mut Block): !Handle(Expression);
    fn internType(_: auto, allocator: std.mem.Allocator, inner: TypeInner, span: Span): !Handle(Type);
    fn internScalar(_: auto, allocator: std.mem.Allocator, scalar: Scalar, span: Span): !Handle(Type);
    fn internVector(_: auto, allocator: std.mem.Allocator, size: VectorSize, scalar: Scalar, span: Span): !Handle(Type);
    fn internMatrix(_: auto, allocator: std.mem.Allocator, columns: VectorSize, rows: VectorSize, scalar: Scalar, span: Span): !Handle(Type);
}

export fn isPointerType(ty: TypeInner): bool;
export fn derefTypeInner(ty: TypeInner, types: &UniqueArena(Type)): TypeInner;
export fn canImplicitlyConvert(src: Scalar, dst: Scalar): bool;
export fn implicitConversionRank(src: TypeInner, dst: TypeInner, types: &UniqueArena(Type)): u32?;
export fn parseSwizzle(field: string): ParsedSwizzle?;
export fn glslTypeTokenToInner(tok: GlslTypeToken): TypeInner?;
export fn internGlslTypeToken(allocator: std.mem.Allocator, types: &mut UniqueArena(Type), tok: GlslTypeToken, span: Span): !Handle(Type)?;
export fn glslIntToLiteral(lit: Integer): Literal;
export fn glslFloatToLiteral(lit: Float): Literal;
export fn parseStorageFormatQualifier(name: string): StorageFormat?;
export fn scalarComponentCount(inner: TypeInner): usize;
export enum ExpectedToken {
    Token,
    TypeName,
    Identifier,
    IntLiteral,
    FloatLiteral,
    BoolLiteral,
    Eof
}

export enum GlslErrorKind {
    EndOfFile,
    InvalidProfile,
    InvalidVersion,
    InvalidToken { found: TokenValue, expected: &[]ExpectedToken },
    NotImplemented,
    UnknownVariable,
    UnknownType,
    UnknownField,
    UnknownLayoutQualifier,
    UnsupportedMatrixWithTwoRowsInStd140 { columns: u8 },
    UnsupportedF16MatrixInStd140 { columns: u8, rows: u8 },
    VariableAlreadyDeclared,
    SemanticError,
    PreprocessorError,
    InternalError
}

export fn joinExpectedTokens(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), list: &[]ExpectedToken): !void;
export class ParseErrors {
    errors: std.ArrayListUnmanaged(GlslError),
    fn init(): ParseErrors;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn push(_: auto, allocator: std.mem.Allocator, err: GlslError): !void;
    fn pushSemantic(_: auto, allocator: std.mem.Allocator, msg: string, meta: Span): !void;
    fn isEmpty(): bool;
    fn len(): usize;
    fn slice(): &[]GlslError;
    fn emitToString(allocator: std.mem.Allocator, source: string): ![]u8;
    fn emitToStringWithPath(allocator: std.mem.Allocator, source: string, path: string): ![]u8;
}

export fn isIntegerScalar(s: Scalar): bool;
export fn isSignedIntegerScalar(s: Scalar): bool;
export fn isUnsignedIntegerScalar(s: Scalar): bool;
export fn isFloatScalar(s: Scalar): bool;
export fn isBoolScalar(s: Scalar): bool;
export fn isNumericScalar(s: Scalar): bool;
export fn isScalarType(inner: TypeInner): bool;
export fn isVectorType(inner: TypeInner): bool;
export fn isMatrixType(inner: TypeInner): bool;
export fn isArrayType(inner: TypeInner): bool;
export fn isStructType(inner: TypeInner): bool;
export fn isImageType(inner: TypeInner): bool;
export fn isSamplerType(inner: TypeInner): bool;
export fn isOpaqueType(inner: TypeInner): bool;
export fn typeContainsOpaque(ty: Handle(Type), types: &UniqueArena(Type)): bool;
export fn typeContainsRuntimeArray(ty: Handle(Type), types: &UniqueArena(Type)): bool;
export fn scalarOfType(inner: TypeInner): Scalar?;
export fn vectorSizeOfType(inner: TypeInner): VectorSize?;
export fn arrayElementType(inner: TypeInner): Handle(Type)?;
export fn arrayLengthConstant(inner: TypeInner): u32?;
export fn typesEqual(a: Handle(Type), b: Handle(Type), types: &UniqueArena(Type)): bool;
export fn typeInnersEqual(a: TypeInner, b: TypeInner, types: &UniqueArena(Type)): bool;
export fn wrapInArrayType(allocator: std.mem.Allocator, types: &mut UniqueArena(Type), base: Handle(Type), size: ArraySize, span: Span): !Handle(Type);
export fn wrapInPointerType(allocator: std.mem.Allocator, types: &mut UniqueArena(Type), base: Handle(Type), space: AddressSpace, span: Span): !Handle(Type);
export fn applyImageFormatAndAccess(allocator: std.mem.Allocator, types: &mut UniqueArena(Type), ty: Handle(Type), format_opt: StorageFormat?, access_opt: StorageAccess?, span: Span): !Handle(Type);
export fn defaultInterpolationForType(ty: Handle(Type), types: &UniqueArena(Type)): Interpolation?;
export fn locationSlotsUsed(ty: Handle(Type), types: &UniqueArena(Type)): u32;
export fn isValidLocationType(ty: Handle(Type), types: &UniqueArena(Type)): bool;
export fn convertExprToType(allocator: std.mem.Allocator, ctx: &mut GlslContext, expr: Handle(Expression), target_ty: Handle(Type), span: Span, body: &mut Block): !Handle(Expression);
export fn makeZeroLocalExpr(allocator: std.mem.Allocator, ctx: &mut GlslContext, ty: Handle(Type), span: Span, body: &mut Block): !Handle(Expression);
export class DetailedTypeLayout {
    size: u32,
    alignment: u32,
    stride: u32,
    has_runtime_array: bool,
}

export class MemberLayoutOverride {
    explicit_offset: u32?,
    explicit_align: u32?,
}

export class RewrittenLayoutType {
    ty: Handle(Type),
    layout: DetailedTypeLayout,
}

export fn alignUpU32(alignment: u32, value: u32): u32;
export fn isPowerOfTwo(alignment: u32): bool;
export fn computeArrayStride(elem: GlslTypeLayout, layout: StructLayout): u32;
export fn rewriteTypeForBlockLayout(allocator: std.mem.Allocator, ty: Handle(Type), meta: Span, layout: StructLayout, types: &mut UniqueArena(Type), errors: &mut std.ArrayListUnmanaged(GlslError)): !RewrittenLayoutType;
export fn layoutStructMembersWithOverrides(allocator: std.mem.Allocator, members: []StructMember, overrides: &[]MemberLayoutOverride, meta: Span, layout: StructLayout, types: &mut UniqueArena(Type), errors: &mut std.ArrayListUnmanaged(GlslError)): !DetailedTypeLayout;
export class BuiltinVarResolved {
    name: string,
    builtin: BuiltIn,
    ty: Handle(Type),
    storage: StorageQualifier,
    mutable: bool,
}

export fn lookupExtendedBuiltinVariable(allocator: std.mem.Allocator, types: &mut UniqueArena(Type), name: string, stage: ShaderStage, span: Span): !BuiltinVarResolved?;
export fn ensureBuiltinVariable(allocator: std.mem.Allocator, state: &mut GlslProgramState, name: string, span: Span): !GlobalLookup?;
export fn redeclareBuiltinVariable(allocator: std.mem.Allocator, state: &mut GlslProgramState, name: string, ty_override: Handle(Type)?, qualifiers: &mut TypeQualifiers, span: Span): !bool;
export fn hirToGlobalConstExpr(allocator: std.mem.Allocator, state: &mut GlslProgramState, stmt: &StmtContext, hir_handle: Handle(HirExpr)): !Handle(Expression)?;
export fn evalConstExprI64(state: &GlslProgramState, stmt: &StmtContext, handle: Handle(HirExpr)): i64?;
export fn evalGlobalExprI64(state: &GlslProgramState, expr_handle: Handle(Expression)): i64?;
export fn evalConstExprU32(state: &GlslProgramState, stmt: &StmtContext, handle: Handle(HirExpr)): u32?;
export fn makeZeroGlobalExpr(allocator: std.mem.Allocator, state: &mut GlslProgramState, ty: Handle(Type), span: Span): !Handle(Expression);
export class GlobalVarSpec {
    name: string,
    ty: Handle(Type),
    init_expr: Handle(Expression)?,
    memory_decorations: MemoryDecorations,
    span: Span,
}

export class InterfaceBlockMemberSpec {
    name: string,
    ty: Handle(Type),
    binding: Binding?,
    layout_override: MemberLayoutOverride,
    span: Span,
}

export class InterfaceBlockSpec {
    block_name: string,
    instance_name: string?,
    instance_array_size: ArraySize?,
    members: &[]InterfaceBlockMemberSpec,
    memory_decorations: MemoryDecorations,
    span: Span,
}

export class LocalVarSpec {
    name: string,
    ty: Handle(Type),
    is_const: bool,
    init_hir: Handle(HirExpr)?,
    span: Span,
}

export fn addGlobalVariable(allocator: std.mem.Allocator, state: &mut GlslProgramState, qualifiers: &mut TypeQualifiers, spec: GlobalVarSpec): !GlobalLookup;
export fn addInterfaceBlock(allocator: std.mem.Allocator, state: &mut GlslProgramState, qualifiers: &mut TypeQualifiers, spec: InterfaceBlockSpec, default_uniform_layout: StructLayout, default_buffer_layout: StructLayout): !void;
export fn addLocalVariable(allocator: std.mem.Allocator, state: &mut GlslProgramState, ctx: &mut GlslContext, stmt: &StmtContext, spec: LocalVarSpec, body: &mut Block): !VariableReference;
export class ParsedParam {
    name: string?,
    ty: Handle(Type),
    qualifier: ParameterQualifier,
    is_depth: bool,
    span: Span,
}

export class FunctionSignature {
    name: string,
    return_ty: Handle(Type)?,
    params: &[]ParsedParam,
    span: Span,
}

export class RegisteredOverload {
    fn_handle: Handle(Function),
    overload_index: usize,
    is_redefinition: bool,
}

export enum OverloadMatchResult {
    Matched { index: usize, rank: u32 },
    Ambiguous { first_index: usize, second_index: usize },
    NoMatch
}

export fn areParamListsExactMatch(a: &[]Handle(Type), b: &[]Handle(Type), types: &UniqueArena(Type)): bool;
export fn findExactOverload(decl: &FunctionDeclaration, params: &[]ParsedParam, types: &UniqueArena(Type)): usize?;
export fn resolveFunctionOverload(decl: &FunctionDeclaration, arg_types: &[]TypeInner, types: &UniqueArena(Type)): OverloadMatchResult;
export fn registerFunctionPrototype(allocator: std.mem.Allocator, state: &mut GlslProgramState, sig: FunctionSignature, is_definition: bool): !RegisteredOverload;
export fn bindFunctionParameters(allocator: std.mem.Allocator, ctx: &mut GlslContext, params: &[]ParsedParam, body: &mut Block): !void;
export fn lowerReturnStatement(allocator: std.mem.Allocator, state: &mut GlslProgramState, ctx: &mut GlslContext, stmt: &StmtContext, expr_opt: Handle(HirExpr)?, expected_return_ty: Handle(Type)?, span: Span, body: &mut Block): !void;
export fn finishFunctionDefinition(allocator: std.mem.Allocator, state: &mut GlslProgramState, ctx: &mut GlslContext, fn_handle: Handle(Function), sig: FunctionSignature, body: Block): !void;
export class EntryPointSynthesisInfo {
    input_count: usize,
    output_count: usize,
    has_output_struct: bool,
    workgroup_size: [3]u32,
}

export fn synthesizeEntryPoint(allocator: std.mem.Allocator, state: &mut GlslProgramState): !EntryPointSynthesisInfo;
export class Integer {
    value: u64,
    signed: bool,
    width: u8,
    fn i32Val(v: u64): Integer;
    fn u32Val(v: u64): Integer;
    fn i64Val(v: u64): Integer;
    fn u64Val(v: u64): Integer;
    fn eql(other: Integer): bool;
}

export class Float {
    value: f64,
    width: u8,
    fn f32Val(v: f64): Float;
    fn f64Val(v: f64): Float;
    fn f16Val(v: f64): Float;
    fn eql(other: Float): bool;
}

export enum DirectiveKind {
    Version = 0,
    Extension = 1,
    Pragma = 2,
    Line = 3,
    Define = 4,
    Undef = 5,
    If = 6,
    Ifdef = 7,
    Ifndef = 8,
    Elif = 9,
    Else = 10,
    Endif = 11,
    Error = 12,
    Unknown = 13
}

export enum ExtensionBehavior {
    Require = 0,
    Enable = 1,
    Warn = 2,
    Disable = 3
}

export enum PreprocessorErrorKind {
    UnexpectedToken = 0,
    InvalidDirective = 1,
    UnterminatedConditional = 2,
    UnexpectedElse = 3,
    UnexpectedEndif = 4,
    InvalidVersion = 5,
    InvalidExtension = 6,
    MacroRecursionLimit = 7,
    UserError = 8,
    UnterminatedComment = 9,
    InvalidNumber = 10,
    InvalidCharacter = 11,
    MissingVersion = 12
}

export class PreprocessorError {
    kind: PreprocessorErrorKind,
    detail: string,
    span: Span,
    fn new(kind: PreprocessorErrorKind, detail: string, span: Span): PreprocessorError;
}

export enum GlslTypeToken {
    Void,
    Scalar,
    Vector { size: VectorSize, scalar: Scalar },
    Matrix { columns: VectorSize, rows: VectorSize, scalar: Scalar },
    Sampler { comparison: bool },
    Image { dim: ImageDimension, arrayed: bool, class: ImageClass },
    CombinedSampler { dim: ImageDimension, arrayed: bool, multi: bool, shadow: bool, kind: ScalarKind },
    SubpassInput { multi: bool, kind: ScalarKind },
    AtomicUint
}

export enum QualifierToken {
    Const = 0,
    In = 1,
    Out = 2,
    InOut = 3,
    Uniform = 4,
    Buffer = 5,
    Shared = 6,
    Attribute = 7,
    Varying = 8,
    Patch = 9,
    Sample = 10,
    Centroid = 11,
    Flat = 12,
    Smooth = 13,
    NoPerspective = 14,
    Invariant = 15,
    Precise = 16,
    Coherent = 17,
    Volatile = 18,
    Restrict = 19,
    ReadOnly = 20,
    WriteOnly = 21,
    HighP = 22,
    MediumP = 23,
    LowP = 24
}

export enum TokenValue {
    Identifier,
    IntConstant,
    FloatConstant,
    BoolConstant,
    Version { version: u16, is_es: bool, is_compat: bool },
    Extension { name: string, behavior: ExtensionBehavior },
    LeftBrace,
    RightBrace,
    LeftParen,
    RightParen,
    LeftBracket,
    RightBracket,
    Dot,
    Comma,
    Semicolon,
    Colon,
    Question,
    Plus,
    Dash,
    Star,
    Slash,
    Percent,
    Increment,
    Decrement,
    Tilde,
    Bang,
    Ampersand,
    VerticalBar,
    Caret,
    LeftOp,
    RightOp,
    AndOp,
    OrOp,
    XorOp,
    EqualOp,
    NotEqualOp,
    LeftAngle,
    RightAngle,
    LessEqualOp,
    GreaterEqualOp,
    Assign,
    AddAssign,
    SubAssign,
    MulAssign,
    DivAssign,
    ModAssign,
    LeftAssign,
    RightAssign,
    AndAssign,
    XorAssign,
    OrAssign,
    Break,
    Continue,
    Do,
    For,
    While,
    Switch,
    Case,
    Default,
    If,
    Else,
    Discard,
    Return,
    Struct,
    Layout,
    Precision,
    Subroutine,
    TypeName,
    Qualifier,
    Eof
}

export class Token {
    value: TokenValue,
    meta: Span,
    fn new(value: TokenValue, meta: Span): Token;
    fn eof(pos: usize): Token;
}

export class MacroDef {
    name: string,
    params: std.ArrayListUnmanaged(string),
    is_function_like: bool,
    body: string,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ConditionalFrame {
    parent_active: bool,
    current_active: bool,
    any_taken: bool,
    seen_else: bool,
    span: Span,
}

export class Preprocessor {
    macros: std.ArrayListUnmanaged(MacroDef),
    cond_stack: std.ArrayListUnmanaged(ConditionalFrame),
    errors: std.ArrayListUnmanaged(PreprocessorError),
    version: u16,
    is_es: bool,
    line_number: u32,
    file_number: u32,
    fn init(): Preprocessor;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn isActive(): bool;
    fn defineObject(_: auto, allocator: std.mem.Allocator, name: string, body: string): !void;
    fn defineFunction(_: auto, allocator: std.mem.Allocator, name: string, params: &[]string, body: string): !void;
    fn undef(_: auto, allocator: std.mem.Allocator, name: string);
    fn lookupMacro(name: string): (&MacroDef)?;
    fn isDefined(name: string): bool;
    fn evalConstExpr(expr_text: string): i64;
    fn processDirective(_: auto, allocator: std.mem.Allocator, line_text: string, span: Span): !TokenValue?;
    fn parseVersionDirective(_: auto, allocator: std.mem.Allocator, rest: string, span: Span): !TokenValue?;
    fn parseExtensionDirective(_: auto, allocator: std.mem.Allocator, rest: string, span: Span): !TokenValue?;
    fn parseDefineDirective(_: auto, allocator: std.mem.Allocator, rest: string, span: Span): !void;
}

export class GlslLexer {
    source: string,
    pos: usize,
    at_line_start: bool,
    pp: Preprocessor,
    expansion_depth: u32,
    fn init(source: string): GlslLexer;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addDefine(_: auto, allocator: std.mem.Allocator, name: string, value: string): !void;
    fn tokenizeAll(_: auto, allocator: std.mem.Allocator): !std.ArrayListUnmanaged(Token);
    fn tokenizeInto(_: auto, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(Token)): !void;
    fn expandMacroBody(_: auto, allocator: std.mem.Allocator, body: string, origin_span: Span, out: &mut std.ArrayListUnmanaged(Token)): !void;
    fn expandFunctionMacro(_: auto, allocator: std.mem.Allocator, m: &MacroDef, span: Span): ![]u8;
    fn scanNumber(_: auto, allocator: std.mem.Allocator): !Token;
    fn scanIntSuffix(_: auto, val: u64): Integer;
    fn scanOperator(_: auto, allocator: std.mem.Allocator): !Token;
}

export fn lookupKeywordOrType(word: string): TokenValue;
export fn lookupBuiltinGlslType(word: string): GlslTypeToken?;
export fn isIdentStart(c: u8): bool;
export fn isIdentContinue(c: u8): bool;
export fn isDigit(c: u8): bool;
export fn hexDigit(c: u8): u8?;
export fn trimAscii(s: string): string;
export class GlslParseResult {
    module: Module,
    errors: ParseErrors,
    meta: ProgramMeta,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn hasErrors(): bool;
}

export class GlslFrontend {
    default_uniform_layout: StructLayout,
    default_buffer_layout: StructLayout,
    fn init(): GlslFrontend;
    fn parseWithResult(allocator: std.mem.Allocator, options: GlslOptions, source: string): !GlslParseResult;
    fn parse(allocator: std.mem.Allocator, options: GlslOptions, source: string): !Module;
}

export fn validateGlslVersion(version: u16, profile: GlslProfile): bool;
export fn isSupportedGlslExtension(ext_name: string): bool;
export fn ensureBoolCondition(allocator: std.mem.Allocator, ctx: &mut GlslContext, cond_expr: Handle(Expression), span: Span, body: &mut Block): !Handle(Expression);
export fn finalizeSwitchCaseBody(case_body: &mut Block): bool;
export fn makeLoopBreakGuard(allocator: std.mem.Allocator, ctx: &mut GlslContext, cond_expr: Handle(Expression), span: Span, body: &mut Block): !Statement;
export class ParsedQualifiers {
    qualifiers: TypeQualifiers,
    memory_decorations: MemoryDecorations,
    param_qualifier: ParameterQualifier,
    has_any: bool,
    has_const: bool,
    has_in: bool,
    has_out: bool,
    has_inout: bool,
    has_readonly: bool,
    has_writeonly: bool,
    has_restrict: bool,
    has_precise: bool,
    fn init(): ParsedQualifiers;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ParsedTypeSpec {
    ty: Handle(Type)?,
    is_void: bool,
    is_depth_sampler: bool,
    span: Span,
}

export class GlslParser {
    allocator: std.mem.Allocator,
    stream: TokenStream,
    state: GlslProgramState,
    default_uniform_layout: StructLayout,
    default_buffer_layout: StructLayout,
    loop_depth: u32,
    switch_depth: u32,
    current_return_ty: Handle(Type)?,
    origin_upper_left: bool,
    pixel_center_integer: bool,
    has_seen_version: bool,
    fn init(allocator: std.mem.Allocator, tokens: &[]Token, stage: ShaderStage, default_uniform_layout: StructLayout, default_buffer_layout: StructLayout): GlslParser;
    fn deinit(_: auto);
    fn parseTranslationUnit(_: auto): !void;
    fn handleVersionDirective(_: auto, version: u16, is_es: bool, is_compat: bool, span: Span): !void;
    fn handleExtensionDirective(_: auto, ext_name: string, behavior: ExtensionBehavior, span: Span): !void;
    fn parsePrecisionDeclaration(_: auto): !void;
    fn parseTypeQualifiers(_: auto): !ParsedQualifiers;
    fn applyQualifierToken(_: auto, pq: &mut ParsedQualifiers, q: QualifierToken, span: Span);
    fn parseLayoutQualifierList(_: auto, qualifiers: &mut TypeQualifiers): !void;
    fn parseLayoutUintValue(_: auto): !u32?;
    fn recordLayoutQualifier(_: auto, qualifiers: &mut TypeQualifiers, q_name: string, uint_val: u32?, span: Span): !void;
    fn parseTypeSpecifier(_: auto): !ParsedTypeSpec?;
    fn parseStructDeclaration(_: auto): !Handle(Type);
    fn parseArraySpecifiers(_: auto, base_ty: Handle(Type)): !Handle(Type);
    fn parseExternalDeclaration(_: auto): !void;
    fn applyGlobalLayoutDeclaration(_: auto, qualifiers: &mut TypeQualifiers): !void;
    fn parseInterfaceBlock(_: auto, pq: &mut ParsedQualifiers): !void;
    fn parseGlobalVariableList(_: auto, pq: &mut ParsedQualifiers, base_ty: Handle(Type)): !void;
    fn parseGlobalInitializer(_: auto, target_ty: Handle(Type), span: Span): !Handle(Expression)?;
    fn parseGlobalBracedInitializer(_: auto, target_ty: Handle(Type), span: Span): !Handle(Expression)?;
    fn resolveCompositeElementType(_: auto, parent_ty: Handle(Type), parent_inner: TypeInner, idx: usize): Handle(Type);
    fn parseFunctionPrototypeOrDefinition(_: auto, return_spec: ParsedTypeSpec): !void;
    fn parseFunctionParameterList(_: auto, params: &mut std.ArrayListUnmanaged(ParsedParam)): !void;
    fn parseCompoundStatement(_: auto, ctx: &mut GlslContext, body: &mut Block, push_scope: bool): !void;
    fn parseStatement(_: auto, ctx: &mut GlslContext, body: &mut Block): !void;
    fn parseIfStatement(_: auto, ctx: &mut GlslContext, body: &mut Block): !void;
    fn parseSwitchStatement(_: auto, ctx: &mut GlslContext, body: &mut Block): !void;
    fn parseForStatement(_: auto, ctx: &mut GlslContext, body: &mut Block): !void;
    fn parseWhileStatement(_: auto, ctx: &mut GlslContext, body: &mut Block): !void;
    fn parseDoWhileStatement(_: auto, ctx: &mut GlslContext, body: &mut Block): !void;
    fn parseReturnStatement(_: auto, ctx: &mut GlslContext, body: &mut Block): !void;
    fn parseExpressionStatement(_: auto, ctx: &mut GlslContext, body: &mut Block): !void;
    fn isLocalDeclarationStart(_: auto): bool;
    fn isArrayTypeDeclAhead(_: auto, start_offset: usize): bool;
    fn parseLocalDeclaration(_: auto, ctx: &mut GlslContext, body: &mut Block, consume_semi: bool): !void;
    fn parseLocalBracedInitializer(_: auto, ctx: &mut GlslContext, stmt_ctx: &mut StmtContext, target_ty: Handle(Type), span: Span, body: &mut Block): !Handle(HirExpr)?;
    fn synchronizeTopLevel(_: auto);
    fn synchronizeStatement(_: auto);
}

export class TokenStream {
    tokens: &[]Token,
    index: usize,
    fn init(tokens: &[]Token): TokenStream;
    fn isEof(): bool;
    fn peek(): Token;
    fn peekAt(offset: usize): Token;
    fn currentSpan(): Span;
    fn bump(_: auto): Token;
    fn bumpIf(_: auto, expected: TokenValue): Token?;
    fn expect(_: auto, allocator: std.mem.Allocator, expected: TokenValue, errors: &mut std.ArrayListUnmanaged(GlslError)): Token?;
    fn expectIdent(_: auto, allocator: std.mem.Allocator, errors: &mut std.ArrayListUnmanaged(GlslError)): Token?;
}

export class NamedTypeEntry {
    name: string,
    handle: Handle(Type),
}

export class NamedGlobalEntry {
    name: string,
    lookup: GlobalLookup,
}

export class GlslProgramState {
    module: Module,
    meta: ProgramMeta,
    errors: std.ArrayListUnmanaged(GlslError),
    lookup_type: std.ArrayListUnmanaged(NamedTypeEntry),
    lookup_global: std.ArrayListUnmanaged(NamedGlobalEntry),
    lookup_function: std.ArrayListUnmanaged(FunctionDeclaration),
    entry_args: std.ArrayListUnmanaged(EntryArg),
    main_function: Handle(Function)?,
    fn init(stage: ShaderStage): GlslProgramState;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn deinitAuxOnly(_: auto, allocator: std.mem.Allocator);
    fn registerType(_: auto, allocator: std.mem.Allocator, name: string, handle: Handle(Type)): !void;
    fn findType(name: string): Handle(Type)?;
    fn registerGlobal(_: auto, allocator: std.mem.Allocator, name: string, lookup: GlobalLookup): !void;
    fn findGlobal(name: string): GlobalLookup?;
    fn getOrCreateFunctionDecl(_: auto, allocator: std.mem.Allocator, name: string): !&mut FunctionDeclaration;
    fn findFunctionDecl(name: string): (&FunctionDeclaration)?;
    fn resolveVariable(_: auto, allocator: std.mem.Allocator, ctx: &mut GlslContext, name: string, span: Span, body: &mut Block): !VariableReference?;
    fn materializeGlobalLookup(_: auto, allocator: std.mem.Allocator, ctx: &mut GlslContext, glob: GlobalLookup, span: Span, body: &mut Block): !VariableReference;
}

export fn parseExpression(allocator: std.mem.Allocator, stream: &mut TokenStream, state: &mut GlslProgramState, ctx: &mut GlslContext, stmt: &mut StmtContext, body: &mut Block): !Handle(HirExpr)?;
export fn parseAssignment(allocator: std.mem.Allocator, stream: &mut TokenStream, state: &mut GlslProgramState, ctx: &mut GlslContext, stmt: &mut StmtContext, body: &mut Block): !Handle(HirExpr)?;
export fn parseConditional(allocator: std.mem.Allocator, stream: &mut TokenStream, state: &mut GlslProgramState, ctx: &mut GlslContext, stmt: &mut StmtContext, body: &mut Block): !Handle(HirExpr)?;
export fn evalHirConstI64(stmt: &StmtContext, handle: Handle(HirExpr)): i64?;
export fn evalHirConstU32(stmt: &StmtContext, handle: Handle(HirExpr)): u32?;
export fn lowerHirExpr(allocator: std.mem.Allocator, state: &mut GlslProgramState, ctx: &mut GlslContext, stmt: &StmtContext, handle: Handle(HirExpr), pos: ExprPos, body: &mut Block): !LoweredExpr;
export fn nextBlock(state: &mut SpvFrontendState, block_id: BlockId, ctx: &mut BlockContext): void ! SpvParseError;
export fn isParent(child_start: BodyIndex, parent: BodyIndex, ctx: &BlockContext): bool;
export fn validateStructuredCfg(ctx: &BlockContext): void ! SpvParseError;
export fn getExprHandle(state: &mut SpvFrontendState, id: Word, lookup: LookupExpression, ctx: &mut BlockContext, emitter: &mut Emitter, block: &mut Block, body_idx: BodyIndex): Handle(Expression) ! SpvParseError;
export fn addCall(state: &mut SpvFrontendState, caller_id: Word, callee_id: Word): Handle(Function) ! SpvParseError;
export fn makeExpressionStorage(state: &mut SpvFrontendState, module: &Module): Arena(Expression) ! SpvParseError;
export fn allocateChildBody(allocator: std.mem.Allocator, ctx: &mut BlockContext, parent_idx: BodyIndex): BodyIndex ! SpvParseError;
export fn resolveBodyForLabel(allocator: std.mem.Allocator, ctx: &mut BlockContext, label_id: BlockId): BodyIndex ! SpvParseError;
export fn handleSelectionMerge(state: &mut SpvFrontendState, ctx: &mut BlockContext, merge_block_id: BlockId, control: Word, current_body_idx: BodyIndex): MergeInstruction ! SpvParseError;
export fn handleLoopMerge(state: &mut SpvFrontendState, ctx: &mut BlockContext, merge_block_id: BlockId, continuing_block_id: BlockId, control: Word, current_body_idx: BodyIndex): MergeInstruction ! SpvParseError;
export fn consumeBranch(state: &mut SpvFrontendState, ctx: &mut BlockContext, block_id: BlockId, target_id: BlockId, body_idx: BodyIndex, merge_inst: MergeInstruction?): void ! SpvParseError;
export fn consumeBranchConditional(state: &mut SpvFrontendState, ctx: &mut BlockContext, block_id: BlockId, cond_handle: Handle(Expression), true_id: BlockId, false_id: BlockId, body_idx: BodyIndex, merge_inst: MergeInstruction?): void ! SpvParseError;
export fn consumeSwitch(state: &mut SpvFrontendState, ctx: &mut BlockContext, block_id: BlockId, selector_handle: Handle(Expression), default_id: BlockId, body_idx: BodyIndex, merge_inst: MergeInstruction?): void ! SpvParseError;
export fn finalizePhiNodes(state: &mut SpvFrontendState, ctx: &mut BlockContext): void ! SpvParseError;
export fn appendBlock(allocator: std.mem.Allocator, dst: &mut Block, src: &mut Block): void ! SpvParseError;
export fn lowerBlockContext(allocator: std.mem.Allocator, ctx: &mut BlockContext): Block ! SpvParseError;
export class ParsedFunctionHeader {
    fun_id: Word,
    start_offset: usize,
    function: Function,
    parameters_sampling: std.ArrayListUnmanaged(SamplingFlags),
}

export fn parseFunctionHeader(state: &mut SpvFrontendState, module: &Module): ParsedFunctionHeader ! SpvParseError;
export fn finalizeFunction(state: &mut SpvFrontendState, module: &mut Module, header: &mut ParsedFunctionHeader, ctx: &mut BlockContext): void ! SpvParseError;
export fn processEntryPoint(state: &mut SpvFrontendState, module: &mut Module, ep: LookupEntryPoint, fun_id: Word): void ! SpvParseError;
export fn getImageExprTy(state: &mut SpvFrontendState, ctx: &BlockContext, handle: Handle(Expression)): Handle(Type) ! SpvParseError;
export fn extractImageCoordinates(allocator: std.mem.Allocator, image_dim: ImageDimension, extra_coord: ExtraCoordinate, base: Handle(Expression), coordinate_ty: Handle(Type), ctx: &mut BlockContext): ExtractedCoordinates ! SpvParseError;
export fn patchComparisonType(allocator: std.mem.Allocator, flags: SamplingFlags, global_var: &mut GlobalVariable, arena: &mut UniqueArena(Type)): bool ! SpvParseError;
export fn parseImageCouple(state: &mut SpvFrontendState): void ! SpvParseError;
export fn parseImageUncouple(state: &mut SpvFrontendState, block_id: BlockId): void ! SpvParseError;
export fn parseImageWrite(state: &mut SpvFrontendState, words_left: u16, ctx: &mut BlockContext, emitter: &mut Emitter, block: &mut Block, body_idx: BodyIndex): Statement ! SpvParseError;
export fn parseImageLoad(state: &mut SpvFrontendState, words_left_in: u16, ctx: &mut BlockContext, emitter: &mut Emitter, block: &mut Block, block_id: BlockId, body_idx: BodyIndex): void ! SpvParseError;
export fn parseImageSample(state: &mut SpvFrontendState, words_left_in: u16, options: SamplingOptions, ctx: &mut BlockContext, emitter: &mut Emitter, block: &mut Block, block_id: BlockId, body_idx: BodyIndex): void ! SpvParseError;
export fn parseImageQuerySize(state: &mut SpvFrontendState, at_level: bool, ctx: &mut BlockContext, emitter: &mut Emitter, block: &mut Block, block_id: BlockId, body_idx: BodyIndex): void ! SpvParseError;
export fn parseImageQueryOther(state: &mut SpvFrontendState, query: ImageQuery, ctx: &mut BlockContext, block_id: BlockId): void ! SpvParseError;
export enum SpvParseErrorKind {
    Ok,
    IncompleteHeader,
    InvalidMagic,
    UnsupportedVersion,
    ZeroWordCount,
    TruncatedInstruction,
    InvalidUtf8String,
    InvalidIdBound,
    DuplicateId,
    MissingType,
    UnsupportedCapability,
    UnsupportedExecutionModel,
    UnsupportedStorageClass,
    UnsupportedImageDim,
    UnsupportedImageFormat,
    UnsupportedDecoration,
    InvalidOperands
}

export class SpvBinaryHeader {
    magic: u32,
    version_major: u8,
    version_minor: u8,
    generator_magic: u32,
    bound: u32,
    schema: u32,
    byte_swapped: bool,
    fn versionU32(): u32;
    fn isSupportedVersion(): bool;
}

export class SpvHeaderRes {
    header: SpvBinaryHeader?,
    err: SpvParseErrorKind,
}

export fn swapU32(w: u32): u32;
export fn parseSpvHeader(words: &[]u32): SpvHeaderRes;
export class SpvDecodedInst {
    opcode: u16,
    word_count: u16,
    operand_start: usize,
    operand_len: usize,
}

export class SpvWordStream {
    words: &[]u32,
    cursor: usize,
    byte_swapped: bool,
    fn init(words: &[]u32, byte_swapped: bool): SpvWordStream;
    fn readWord(idx: usize): u32;
    fn hasMore(): bool;
    fn nextInstruction(_: auto): SpvDecodedInst?;
    fn decodeString(allocator: std.mem.Allocator, start_word: usize, max_words: usize): ![]u8;
}

export class SpvDecorationInfo {
    name: (&[]u8)?,
    built_in: BuiltIn?,
    location: u32?,
    descriptor_set: u32?,
    binding: u32?,
    offset: u32?,
    array_stride: u32?,
    matrix_stride: u32?,
    spec_id: u32?,
    non_readable: bool,
    non_writable: bool,
    flat: bool,
    no_perspective: bool,
    centroid: bool,
    sample: bool,
    invariant: bool,
    block: bool,
    buffer_block: bool,
    row_major: bool,
    col_major: bool,
    fn empty(): SpvDecorationInfo;
    fn applyDecoration(_: auto, dec_code: u32, operand0: u32?);
    fn resolveStorageAccess(): StorageAccess;
    fn resolveInterpolation(): Interpolation;
    fn resolveSampling(): Sampling;
}

export fn mapSpvExecutionModel(model: u32): ShaderStage?;
export fn mapSpvStorageClass(sc: u32, access: StorageAccess): AddressSpace?;
export fn mapSpvBuiltIn(code: u32): BuiltIn?;
export fn mapSpvImageDim(dim_code: u32): ImageDimension?;
export fn mapSpvImageFormat(fmt_code: u32): StorageFormat?;
export class SpvImageOperands {
    bias_id: u32?,
    lod_id: u32?,
    grad_dx_id: u32?,
    grad_dy_id: u32?,
    const_offset_id: u32?,
    offset_id: u32?,
    sample_id: u32?,
    min_lod_id: u32?,
    fn empty(): SpvImageOperands;
    fn decode(mask: u32, extra_words: &[]u32): SpvImageOperands?;
}

export fn mapGlslStd450Op(op_code: u32): MathFunction?;
export fn spvNullLiteralForScalar(s: Scalar): Literal?;
export class SpvModuleScanSummary {
    version_major: u8,
    version_minor: u8,
    id_bound: u32,
    instruction_count: usize,
    capability_count: usize,
    entry_point_count: usize,
    function_count: usize,
    type_count: usize,
    decoration_count: usize,
    err: SpvParseErrorKind,
}

export fn scanSpvBinaryModule(words: &[]u32): SpvModuleScanSummary;
export enum ModuleState {
    Empty = 0,
    Capability = 1,
    Extension = 2,
    ExtInstImport = 3,
    MemoryModel = 4,
    EntryPoint = 5,
    ExecutionMode = 6,
    Source = 7,
    Name = 8,
    ModuleProcessed = 9,
    Annotation = 10,
    Type = 11,
    Function = 12
}

export enum Error {
    InvalidHeader,
    InvalidWordCount,
    UnknownInstruction,
    UnknownCapability,
    UnsupportedInstruction { state: ModuleState, op: spv.Op },
    UnsupportedCapability,
    UnsupportedExtension,
    UnsupportedExtSet,
    UnsupportedExtInstSet,
    UnsupportedExtInst,
    UnsupportedType,
    UnsupportedExecutionModel,
    UnsupportedExecutionMode,
    UnsupportedStorageClass,
    UnsupportedImageDim,
    UnsupportedImageFormat,
    UnsupportedBuiltIn,
    UnsupportedControlFlow,
    UnsupportedBinaryOperator,
    UnsupportedRuntimeArrayStorageClass,
    UnsupportedMatrixStride { stride: u32, columns: u8, rows: u8, width: u8 },
    UnknownBinaryOperator,
    UnknownRelationalFunction,
    UnsupportedGroupOperation,
    InvalidParameter,
    InvalidOperandCount { op: spv.Op, wc: u16 },
    InvalidOperand,
    InvalidId,
    InvalidDecoration,
    InvalidTypeWidth,
    InvalidSign,
    InvalidInnerType,
    InvalidVectorSize,
    InvalidAccessType,
    InvalidAccess,
    InvalidAccessIndex,
    InvalidIndexType,
    InvalidBinding,
    InvalidGlobalVar,
    InvalidImageExpression,
    InvalidImageDepthStorage,
    InvalidStorageImageWithoutFormat,
    InvalidImageBaseType,
    InvalidImage,
    InvalidAsType,
    InvalidVectorType,
    InconsistentComparisonSampling,
    WrongFunctionResultType,
    WrongFunctionArgumentType,
    MissingDecoration,
    BadString,
    IncompleteData,
    InvalidTerminator,
    InvalidEdgeClassification,
    ControlFlowGraphCycle,
    FunctionCallCycle,
    InvalidArraySize,
    InvalidBarrierScope,
    InvalidBarrierMemorySemantics,
    NonBindingArrayOfImageOrSamplers,
    SpecIdTooHigh,
    AtomicUpgradeError
}

export fn isSupportedCapability(cap: spv.Capability): bool;
export fn isSupportedExtension(ext: string): bool;
export class DecorationFlags {
    bits: u32,
    fn contains(other: DecorationFlags): bool;
    fn unionWith(other: DecorationFlags): DecorationFlags;
    fn insert(_: auto, other: DecorationFlags);
    fn toStorageAccess(): StorageAccess;
    fn toMemoryDecorations(): MemoryDecorations;
}

export enum Majority {
    Column = 0,
    Row = 1
}

export class SamplingFlags {
    bits: u32,
    fn contains(other: SamplingFlags): bool;
    fn insert(_: auto, other: SamplingFlags);
    fn isEmpty(): bool;
    fn isBoth(): bool;
}

export class LookupSampledImage {
    image: Handle(Expression),
    sampler: Handle(Expression),
}

export class SamplingOptions {
    project: bool,
    compare: bool,
    gather: bool,
}

export enum ExtraCoordinate {
    ArrayLayer = 0,
    Projection = 1,
    Garbage = 2
}

export class ExtractedCoordinates {
    coordinate: Handle(Expression),
    array_index: Handle(Expression)?,
    projection: Handle(Expression)?,
}

export enum SpvConstant {
    Constant,
    Override
}

export class LookupConstant {
    inner: SpvConstant,
    type_id: Word,
}

export enum SpvVariable {
    Global,
    Input,
    Output
}

export class LookupVariable {
    inner: SpvVariable,
    handle: Handle(GlobalVariable),
    type_id: Word,
}

export class LookupExpression {
    handle: Handle(Expression),
    type_id: Word,
    block_id: BlockId,
}

export class LookupMember {
    type_id: Word,
    row_major: bool,
}

export enum LookupLoadOverride {
    Pending,
    Loaded
}

export enum ExtendedClass {
    Global,
    Input,
    Output
}

export class LookupFunction {
    handle: Handle(Function),
    parameters_sampling: std.ArrayListUnmanaged(SamplingFlags),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class LookupEntryPoint {
    stage: ShaderStage,
    name: string,
    early_depth_test: EarlyDepthTest?,
    workgroup_size: [3]u32,
    variable_ids: std.ArrayListUnmanaged(Word),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class DeferredEntryPoint {
    entry_point: LookupEntryPoint,
    function_id: Word,
}

export class MemberKey {
    id: Word,
    index: MemberIndex,
}

export class TypeMemberKey {
    ty_raw: u32,
    index: MemberIndex,
    fn from(ty: Handle(Type), index: MemberIndex): TypeMemberKey;
}

export class CallGraphEdge {
    caller: Word,
    callee: Word,
}

export class SwitchCaseBody {
    value: i32,
    body_idx: BodyIndex,
}

export class SwitchTargetGroup {
    target_id: Word,
    body_idx: BodyIndex,
    literals: std.ArrayListUnmanaged(i32),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export enum MergeInstruction {
    SelectionMerge { merge_block_id: BlockId, control: Word },
    LoopMerge { merge_block_id: BlockId, continuing_block_id: BlockId, control: Word }
}

export enum MergeBlockInformation {
    LoopMerge = 0,
    LoopContinue = 1,
    SelectionMerge = 2,
    SwitchMerge = 3
}

export enum BodyFragment {
    BlockId,
    If { condition: Handle(Expression), accept: BodyIndex, reject: BodyIndex },
    Loop { body: BodyIndex, continuing: BodyIndex, break_if: Handle(Expression)? },
    Switch { selector: Handle(Expression), cases: std.ArrayListUnmanaged(SwitchCaseBody), default: BodyIndex },
    Break,
    Continue
}

export class Body {
    parent: BodyIndex,
    data: std.ArrayListUnmanaged(BodyFragment),
    fn withParent(parent: BodyIndex): Body;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class PhiIncoming {
    expr_id: Word,
    block_id: BlockId,
}

export class PhiExpression {
    local: Handle(LocalVariable),
    expressions: std.ArrayListUnmanaged(PhiIncoming),
    fn init(local: Handle(LocalVariable)): PhiExpression;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export enum SignAnchor {
    Result = 0,
    Operand = 1
}

export class BlockContext {
    phis: std.ArrayListUnmanaged(PhiExpression),
    blocks: std.AutoHashMapUnmanaged(BlockId, Block),
    body_for_label: std.AutoHashMapUnmanaged(BlockId, BodyIndex),
    mergers: std.AutoHashMapUnmanaged(BlockId, MergeBlockInformation),
    bodies: std.ArrayListUnmanaged(Body),
    module: &mut Module,
    function_id: Word,
    expressions: &mut Arena(Expression),
    local_arena: &mut Arena(LocalVariable),
    arguments: &[]FunctionArgument,
    parameter_sampling: []SamplingFlags,
    fn init(allocator: std.mem.Allocator, module: &mut Module, function_id: Word, expressions: &mut Arena(Expression), local_arena: &mut Arena(LocalVariable), arguments: &[]FunctionArgument, parameter_sampling: []SamplingFlags): BlockContext ! SpvParseError;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn gctx(_: auto): &UniqueArena(Type);
}

export fn LookupHelper(comptime V: type): type;
export class SpvFrontendState {
    allocator: std.mem.Allocator,
    words: &[]Word,
    cursor: usize,
    data_offset: usize,
    state: ModuleState,
    layouter: Layouter,
    temp_bytes: std.ArrayListUnmanaged(u8),
    ext_glsl_id: Word?,
    ext_non_semantic_id: Word?,
    ext_debug_printf_id: Word?,
    future_decor: std.AutoHashMapUnmanaged(Word, Decoration),
    future_member_decor: std.AutoHashMapUnmanaged(MemberKey, Decoration),
    lookup_member: std.AutoHashMapUnmanaged(TypeMemberKey, LookupMember),
    handle_sampling: std.AutoHashMapUnmanaged(u32, SamplingFlags),
    upgrade_atomics: UpgradedGlobals,
    lookup_string: LookupHelper(string),
    lookup_type: LookupHelper(LookupType),
    lookup_void_type: Word?,
    lookup_storage_buffer_types: std.AutoHashMapUnmanaged(u32, StorageAccess),
    lookup_constant: LookupHelper(LookupConstant),
    lookup_variable: LookupHelper(LookupVariable),
    lookup_expression: LookupHelper(LookupExpression),
    lookup_load_override: LookupHelper(LookupLoadOverride),
    lookup_sampled_image: LookupHelper(LookupSampledImage),
    lookup_function_type: LookupHelper(LookupFunctionType),
    lookup_function: LookupHelper(LookupFunction),
    lookup_entry_point: LookupHelper(LookupEntryPoint),
    deferred_entry_points: std.ArrayListUnmanaged(DeferredEntryPoint),
    deferred_function_calls: std.ArrayListUnmanaged(Word),
    dummy_functions: Arena(Function),
    function_call_edges: std.ArrayListUnmanaged(CallGraphEdge),
    function_order: std.ArrayListUnmanaged(Word),
    options: Options,
    switch_cases: std.ArrayListUnmanaged(SwitchTargetGroup),
    gl_per_vertex_builtin_access: std.ArrayListUnmanaged(BuiltIn),
    last_error: Error?,
    version_major: u8,
    version_minor: u8,
    bound: Word,
    fn init(allocator: std.mem.Allocator, words: &[]Word, options: Options): SpvFrontendState;
    fn deinit(_: auto);
    fn fail(_: auto, err: Error): SpvParseError;
    fn spanFrom(start_offset: usize): Span;
    fn spanFromWithOp(start_offset: usize): Span;
    fn hasMore(): bool;
    fn remainingWords(): usize;
    fn next(_: auto): Word ! SpvParseError;
    fn nextInst(_: auto): Instruction ! SpvParseError;
    fn nextInstExpect(_: auto, inst: Instruction, expected: u16): void ! SpvParseError;
    fn nextInstExpectAtLeast(_: auto, inst: Instruction, min_wc: u16): u16 ! SpvParseError;
    fn skipWords(_: auto, count: u16): void ! SpvParseError;
    fn nextString(_: auto, count: u16): struct { text: string, remaining: u16 } ! SpvParseError;
    fn switchState(_: auto, next_state: ModuleState, op: spv.Op): void ! SpvParseError;
    fn getOrCreateDecor(_: auto, id: Word): &mut Decoration ! SpvParseError;
    fn getOrCreateMemberDecor(_: auto, id: Word, member_index: MemberIndex): &mut Decoration ! SpvParseError;
    fn takeDecor(_: auto, id: Word): Decoration;
    fn takeMemberDecor(_: auto, id: Word, member_index: MemberIndex): Decoration;
    fn recordGlPerVertexAccess(_: auto, bi: BuiltIn): void ! SpvParseError;
    fn hasGlPerVertexAccess(bi: BuiltIn): bool;
    fn recordCallEdge(_: auto, caller: Word, callee: Word): void ! SpvParseError;
    fn clearSwitchCases(_: auto);
}

export fn enumFromWord(comptime E: type, word: Word): E?;
export fn opFromWord(word: Word): spv.Op?;
export fn capabilityFromWord(word: Word): spv.Capability?;
export fn decorationFromWord(word: Word): spv.Decoration?;
export fn builtInFromWord(word: Word): spv.BuiltIn?;
export fn storageClassFromWord(word: Word): spv.StorageClass?;
export fn dimFromWord(word: Word): spv.Dim?;
export fn imageFormatFromWord(word: Word): spv.ImageFormat?;
export fn executionModelFromWord(word: Word): spv.ExecutionModel?;
export fn executionModeFromWord(word: Word): spv.ExecutionMode?;
export fn addressingModelFromWord(word: Word): spv.AddressingModel?;
export fn memoryModelFromWord(word: Word): spv.MemoryModel?;
export fn scopeFromWord(word: Word): spv.Scope?;
export fn groupOperationFromWord(word: Word): spv.GroupOperation?;
export fn glslStd450FromWord(word: Word): spv.GLSLstd450?;
export fn mapBinaryOperator(op: spv.Op): BinaryOperator ! SpvParseError;
export fn mapUnaryOperator(op: spv.Op): UnaryOperator?;
export fn mapRelationalFun(op: spv.Op): RelationalFunction ! SpvParseError;
export fn mapVectorSize(word: Word): VectorSize ! SpvParseError;
export fn mapImageDim(word: Word): ImageDimension ! SpvParseError;
export fn mapWidth(word: Word): Bytes ! SpvParseError;
export fn mapBarrierSemantics(semantics_word: Word): Barrier;
export fn mapGroupOperation(word: Word): CollectiveOperation ! SpvParseError;
export fn mapGlslStd450Math(op: spv.GLSLstd450): MathFunction?;
export fn mapDerivativeOp(op: spv.Op): struct { axis: DerivativeAxis, ctrl: DerivativeControl }?;
export fn mapAtomicOp(op: spv.Op): AtomicFunction?;
export fn generateDefaultBuiltIn(allocator: std.mem.Allocator, built_in: BuiltIn?, ty: Handle(Type), global_expressions: &mut Arena(Expression), span: Span): Handle(Expression) ! SpvParseError;
export fn generateZeroConstant(allocator: std.mem.Allocator, ty: Handle(Type), global_expressions: &mut Arena(Expression), span: Span): Handle(Expression) ! SpvParseError;
export fn canComparisonSample(inner: TypeInner, types: &UniqueArena(Type)): bool;
export fn makeIndexLiteral(allocator: std.mem.Allocator, expressions: &mut Arena(Expression), index: u32, scalar: Scalar, span: Span): Handle(Expression) ! SpvParseError;
export fn evalConstU32(expr_handle: Handle(Expression), expressions: &Arena(Expression), module: &Module): u32?;
export fn evalConstI32(expr_handle: Handle(Expression), expressions: &Arena(Expression), module: &Module): i32?;
export fn extractScalar(inner: TypeInner): Scalar?;
export fn combineWordsToU64(lo: Word, hi: Word): u64;
export fn wordToF32(w: Word): f32;
export fn wordsToF64(lo: Word, hi: Word): f64;
export fn wordToF16AsF32(w: Word): f32;
export enum Number {
    AbstractInt,
    AbstractFloat,
    F32,
    F16,
    F64,
    I32,
    U32,
    I64,
    U64
}

export enum ImplementedEnableExtension {
    WgpuMeshShader = 0,
    WgpuRayQueryVertexReturn = 1,
    WgpuCooperativeMatrix = 2,
    DualSourceBlending = 3,
    F16 = 4,
    ClipDistances = 5,
    Subgroups = 6,
    PrimitiveIndex = 7,
    F64 = 8,
    AtomicInt64 = 9,
    DrawIndex = 10,
    WgpuPerVertex = 11,
    WgpuRayQuery = 12,
    WgpuRayTracingPipeline = 13,
    WgpuRayTracingInvocationReorder = 14,
    WgpuBindingArray = 15,
    WgpuInt16 = 16
}

export enum UnimplementedEnableExtension {
    SubgroupsF16 = 0,
    ChromiumExperimentalBarycentricCoord = 1,
    ChromiumExperimentalFramebufferFetch = 2,
    ChromiumExperimentalPixelLocal = 3,
    ChromiumInternalGraphite = 4,
    ChromiumInternalInputAttachments = 5
}

export enum EnableExtension {
    Implemented,
    Unimplemented
}

export class EnableExtensions {
    bits: u32,
    fn empty(): EnableExtensions;
    fn all(): EnableExtensions;
    fn add(_: auto, ext: ImplementedEnableExtension);
    fn remove(_: auto, ext: ImplementedEnableExtension);
    fn contains(ext: ImplementedEnableExtension): bool;
    fn isEmpty(): bool;
    fn unionWith(other: EnableExtensions): EnableExtensions;
    fn eql(other: EnableExtensions): bool;
}

export enum ImplementedLanguageExtension {
    ReadonlyAndReadwriteStorageTextures = 0,
    Packed4x8IntegerDotProduct = 1,
    UnrestrictedPointerParameters = 2,
    PointerCompositeAccess = 3
}

export enum UnimplementedLanguageExtension {
    SizedBindingArray = 0,
    TexelBuffers = 1,
    UniformBufferStandardLayout = 2,
    SubgroupId = 3
}

export enum LanguageExtension {
    Implemented,
    Unimplemented
}

export class Ident {
    name: string,
    span: Span,
    fn new(name: string, span: Span): Ident;
    fn eqlName(other_name: string): bool;
    fn eql(other: Ident): bool;
}

export class Local {
    dummy: u8,
}

export enum IdentExpr {
    Unresolved,
    Local
}

export class TemplateElaboratedIdent {
    ident: IdentExpr,
    ident_span: Span,
    template_list: std.ArrayListUnmanaged(Handle(Expression)),
    template_list_span: Span,
    fn simple(ident: IdentExpr, span: Span): TemplateElaboratedIdent;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn hasTemplateArgs(): bool;
    fn totalSpan(): Span;
}

export class CallPhrase {
    function: TemplateElaboratedIdent,
    arguments: std.ArrayListUnmanaged(Handle(Expression)),
    fn init(function: TemplateElaboratedIdent): CallPhrase;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class Dependency {
    ident: string,
    usage: Span,
    fn new(ident: string, usage: Span): Dependency;
}

export class DependencySet {
    items: std.ArrayListUnmanaged(Dependency),
    fn init(): DependencySet;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn insert(_: auto, allocator: std.mem.Allocator, ident: string, usage: Span): !void;
    fn contains(ident: string): bool;
    fn len(): usize;
    fn slice(): &[]Dependency;
}

export class Let {
    name: Ident,
    ty: TemplateElaboratedIdent?,
    init: Handle(Expression),
    handle: Handle(Local),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class LocalConst {
    name: Ident,
    ty: TemplateElaboratedIdent?,
    init: Handle(Expression),
    handle: Handle(Local),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export enum LocalDecl {
    Var,
    Let,
    Const
}

export enum StatementKind {
    LocalDecl,
    Block,
    If { condition: Handle(Expression), accept: Block, reject: Block },
    Switch { selector: Handle(Expression), cases: std.ArrayListUnmanaged(SwitchCase) },
    Loop { body: Block, continuing: Block, break_if: Handle(Expression)? },
    Break,
    Continue,
    Return { value: Handle(Expression)? },
    Kill,
    Call,
    Assign { target: Handle(Expression), op: BinaryOperator?, value: Handle(Expression) },
    Increment,
    Decrement,
    Phony,
    ConstAssert
}

export class Struct {
    name: Ident,
    members: std.ArrayListUnmanaged(StructMember),
    doc_comments: std.ArrayListUnmanaged(string),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class TypeAlias {
    name: Ident,
    ty: TemplateElaboratedIdent,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class Const {
    name: Ident,
    ty: TemplateElaboratedIdent?,
    init: Handle(Expression),
    doc_comments: std.ArrayListUnmanaged(string),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export enum GlobalDeclKind {
    Fn,
    Var,
    Const,
    Override,
    Struct,
    Type,
    ConstAssert
}

export class GlobalDecl {
    kind: GlobalDeclKind,
    dependencies: DependencySet,
    fn init(kind: GlobalDeclKind, dependencies: DependencySet): GlobalDecl;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn ident(): Ident?;
}

export class TranslationUnit {
    enable_extensions: EnableExtensions,
    decls: Arena(GlobalDecl),
    expressions: Arena(Expression),
    diagnostic_filters: Arena(DiagnosticFilterNode),
    diagnostic_filter_leaf: Handle(DiagnosticFilterNode)?,
    doc_comments: std.ArrayListUnmanaged(string),
    fn init(): TranslationUnit;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn ConvResult(comptime T: type): type;
export class DerivativePair {
    axis: DerivativeAxis,
    ctrl: DerivativeControl,
}

export class SubgroupOpPair {
    op: SubgroupOperation,
    collective: CollectiveOperation,
}

export class SwizzlePattern {
    len: u8,
    components: [4]SwizzleComponent,
    fn vectorSize(): VectorSize?;
}

export enum TypeGenerator {
    Vector { size: VectorSize },
    Matrix { columns: VectorSize, rows: VectorSize },
    Array,
    Atomic,
    Pointer,
    SampledTexture { dim: ImageDimension, arrayed: bool, multi: bool },
    StorageTexture { dim: ImageDimension, arrayed: bool },
    BindingArray,
    AccelerationStructure,
    RayQuery,
    HitObject,
    CooperativeMatrix { columns: CooperativeSize, rows: CooperativeSize }
}

export enum BuiltinFuncKind {
    Math = 0,
    Relational = 1,
    Derivative = 2,
    SubgroupCollective = 3,
    SubgroupOther = 4,
    Atomic = 5,
    Texture = 6,
    Barrier = 7,
    Select = 8,
    ArrayLength = 9,
    WorkgroupUniformLoad = 10,
    RayQuery = 11,
    Cooperative = 12,
    Other = 13
}

export enum TextureBuiltinKind {
    Sample = 0,
    SampleBias = 1,
    SampleCompare = 2,
    SampleCompareLevel = 3,
    SampleGrad = 4,
    SampleLevel = 5,
    SampleBaseClampToEdge = 6,
    Gather = 7,
    GatherCompare = 8,
    Load = 9,
    Store = 10,
    Dimensions = 11,
    NumLayers = 12,
    NumLevels = 13,
    NumSamples = 14
}

export enum BarrierBuiltinKind {
    StorageBarrier = 0,
    WorkgroupBarrier = 1,
    TextureBarrier = 2,
    SubgroupBarrier = 3
}

export enum RayQueryBuiltinKind {
    Initialize = 0,
    Proceed = 1,
    Terminate = 2,
    GetCommittedIntersection = 3,
    GetCandidateIntersection = 4,
    GenerateIntersection = 5,
    ConfirmIntersection = 6,
    GetCommittedVertexPositions = 7,
    GetCandidateVertexPositions = 8
}

export enum SubgroupOtherBuiltinKind {
    Ballot = 0,
    Broadcast = 1,
    BroadcastFirst = 2,
    Shuffle = 3,
    ShuffleXor = 4,
    ShuffleUp = 5,
    ShuffleDown = 6,
    QuadBroadcast = 7,
    QuadSwapX = 8,
    QuadSwapY = 9,
    QuadSwapDiagonal = 10,
    Elect = 11
}

export fn mapAddressSpace(word: string, enable_extensions: EnableExtensions): ConvResult(AddressSpace);
export fn mapAccessMode(word: string): StorageAccess?;
export fn mapRayFlag(word: string, enable_extensions: EnableExtensions): ConvResult(bool);
export fn mapStorageFormat(word: string): StorageFormat?;
export fn mapConservativeDepth(word: string): ConservativeDepth?;
export fn mapDiagnosticSeverity(word: string): Severity?;
export fn mapStandardTriggeringRule(word: string): StandardFilterableTriggeringRule?;
export fn mapShaderStage(word: string): ShaderStage?;
export fn mapScalar(word: string): Scalar?;
export fn mapPredeclaredType(word: string, enable_extensions: EnableExtensions): ConvResult(PredeclaredType);
export fn mapDerivative(word: string): DerivativePair?;
export fn mapMathFun(word: string): MathFunction?;
export fn mapSubgroupOp(word: string): SubgroupOpPair?;
export fn mapSubgroupOther(word: string): SubgroupOtherBuiltinKind?;
export fn mapAtomicFun(word: string): AtomicFunction?;
export fn isAtomicBuiltin(word: string): bool;
export fn mapTextureBuiltin(word: string): TextureBuiltinKind?;
export fn mapBarrierBuiltin(word: string): BarrierBuiltinKind?;
export fn mapRayQueryBuiltin(word: string): RayQueryBuiltinKind?;
export fn classifyBuiltinFunc(word: string): BuiltinFuncKind?;
export fn mathFunArgCount(fun: MathFunction): u32;
export class ParseErrorLabel {
    span: Span,
    message: string,
    fn new(span: Span, message: string): ParseErrorLabel;
}

export class ParseError {
    message: string,
    message_owned: bool,
    labels: std.ArrayListUnmanaged(ParseErrorLabel),
    notes: std.ArrayListUnmanaged(string),
    fn init(message: string): ParseError;
    fn initOwned(message: string): ParseError;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addLabel(_: auto, allocator: std.mem.Allocator, span: Span, msg: string): !void;
    fn addNote(_: auto, allocator: std.mem.Allocator, note: string): !void;
    fn getMessage(): string;
    fn getLabels(): &[]ParseErrorLabel;
    fn getNotes(): &[]string;
    fn location(source: string): SourceLocation?;
    fn emitToString(allocator: std.mem.Allocator, source: string): ![]u8;
    fn emitToStringWithPath(allocator: std.mem.Allocator, source: string, path: string): ![]u8;
}

export enum NumberError {
    Invalid = 0,
    NotRepresentable = 1
}

export enum InvalidAssignmentType {
    Other,
    Swizzle,
    ImmutableBinding
}

export enum DiagnosticAttributeNotSupportedPosition {
    SemicolonInModulePosition = 0,
    SemicolonInStatementPosition = 1,
    Other = 2
}

export class TypeMismatchError {
    span: Span,
    expected: string,
    got: string,
}

export class AutoConversionError {
    dest_span: Span,
    dest_type: string,
    source_span: Span,
    source_type: string,
}

export class AutoConversionLeafScalarError {
    dest_span: Span,
    dest_scalar: string,
    source_span: Span,
    source_type: string,
}

export class ConcretizationFailedError {
    expr_span: Span,
    expr_type: string,
    scalar: string,
    inner_message: string,
}

export class CycleEdge {
    decl: Span,
    reference: Span,
}

export class ArgCountRange {
    min: u32,
    max: u32,
    fn exact(n: u32): ArgCountRange;
    fn range(min: u32, max: u32): ArgCountRange;
}

export fn formatError(input_err: Error, allocator: std.mem.Allocator, source: string): ParseError ! AnyErr;
export enum NumberResult {
    Ok,
    Err
}

export class TokenSpan {
    token: Token,
    span: Span,
    fn new(token: Token, span: Span): TokenSpan;
}

export fn numberRequiresEnableExtension(num: Number): ImplementedEnableExtension?;
export fn enableExtensionCapability(ext: ImplementedEnableExtension): Capabilities;
export fn consumeNumber(input: string): ConsumeResult;
export fn isCommentEnd(c: u21): bool;
export fn isBlankspace(c: u21): bool;
export fn isWordStart(c: u21): bool;
export fn isWordPart(c: u21): bool;
export class IdentSpan {
    word: string,
    span: Span,
}

export class Lexer {
    allocator: std.mem.Allocator,
    input: string,
    source: string,
    last_end_offset: usize,
    tokens: std.ArrayListUnmanaged(BufferedToken),
    ignore_doc_comments: bool,
    enable_extensions: EnableExtensions,
    last_error: WgslError?,
    fn init(allocator: std.mem.Allocator, source: string, ignore_doc_comments: bool): Lexer;
    fn deinit(_: auto);
    fn fail(_: auto, err: WgslError): anyerror;
    fn takeError(_: auto): WgslError?;
    fn requireEnableExtension(_: auto, extension: ImplementedEnableExtension, span: Span): !void;
    fn currentByteOffset(): usize;
    fn startByteOffset(_: auto): usize;
    fn accumulateModuleDocComments(_: auto, allocator: std.mem.Allocator): !std.ArrayListUnmanaged(string);
    fn accumulateDocComments(_: auto, allocator: std.mem.Allocator): !std.ArrayListUnmanaged(string);
    fn spanFrom(offset: usize): Span;
    fn spanWithStart(span: Span): Span;
    fn next(_: auto): !TokenSpan;
    fn nextWithUnignoredDocComments(_: auto): !TokenSpan;
    fn nextImpl(_: auto, ignore_doc_comments: bool): !TokenSpan;
    fn peek(_: auto): !TokenSpan;
    fn nextIf(_: auto, what: Token): !bool;
    fn expectSpan(_: auto, expected: Token): !Span;
    fn expect(_: auto, expected: Token): !void;
    fn nextIdentWithSpan(_: auto): !IdentSpan;
    fn nextIdent(_: auto): !Ident;
    fn openArguments(_: auto): !void;
    fn nextArgument(_: auto): !bool;
}

export fn applyEnableExtension(lexer: &mut Lexer, enabled: &mut EnableExtensions, ident: string, span: Span, capabilities: Capabilities): !void;
export fn validateLanguageExtension(lexer: &mut Lexer, ident: string, span: Span): !void;
export enum ConstructorKind {
    PartialVector { size: VectorSize },
    PartialMatrix { columns: VectorSize, rows: VectorSize },
    PartialArray,
    Type
}

export fn Declared(comptime T: type): type;
export fn Typed(comptime T: type): type;
export enum LoweredGlobalDecl {
    Function { handle: Handle(IrFunction), must_use: bool },
    Var,
    Const,
    Override,
    Type,
    EntryPoint
}

export enum AbstractRule {
    Concretize = 0,
    Allow = 1
}

export enum MustUse {
    Yes = 0,
    No = 1
}

export class ArgumentContext {
    args: &[]Handle(AstExpression),
    cursor: usize,
    min_args: u32,
    args_used: u32,
    total_args: u32,
    span: Span,
    fn init(args: &[]Handle(AstExpression), min_args: u32, span: Span): ArgumentContext;
    fn remaining(): usize;
    fn hasNext(): bool;
    fn peek(): Handle(AstExpression)?;
    fn next(_: auto, lowerer: &mut Lowerer): !Handle(AstExpression);
    fn nextOpt(_: auto): Handle(AstExpression)?;
    fn finish(lowerer: &mut Lowerer): !void;
}

export class GlobalDeclEntry {
    name: string,
    decl: LoweredGlobalDecl,
}

export class GlobalDeclMap {
    entries: std.ArrayListUnmanaged(GlobalDeclEntry),
    fn init(): GlobalDeclMap;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clear(_: auto);
    fn len(): usize;
    fn contains(decl_name: string): bool;
    fn put(_: auto, allocator: std.mem.Allocator, decl_name: string, decl: LoweredGlobalDecl): !void;
    fn get(decl_name: string): LoweredGlobalDecl?;
}

export class LocalDeclEntry {
    handle: Handle(AstLocal),
    value: DeclaredTypedExpr,
}

export class LocalDeclMap {
    entries: std.ArrayListUnmanaged(LocalDeclEntry),
    fn init(): LocalDeclMap;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clear(_: auto);
    fn put(_: auto, allocator: std.mem.Allocator, handle: Handle(AstLocal), value: DeclaredTypedExpr): !void;
    fn get(handle: Handle(AstLocal)): DeclaredTypedExpr?;
}

export class NamedExprSpanEntry {
    handle: Handle(IrExpression),
    name: string,
    span: Span,
}

export class NamedExprSpanMap {
    entries: std.ArrayListUnmanaged(NamedExprSpanEntry),
    fn init(): NamedExprSpanMap;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn put(_: auto, allocator: std.mem.Allocator, handle: Handle(IrExpression), expr_name: string, span: Span): !void;
    fn getSpan(handle: Handle(IrExpression)): Span?;
    fn getName(handle: Handle(IrExpression)): string?;
    fn copyToNamedExpressions(allocator: std.mem.Allocator, dst: &mut NamedExpressions): !void;
}

export class GlobalContext {
    allocator: std.mem.Allocator,
    enable_extensions: EnableExtensions,
    ast_expressions: &Arena(AstExpression),
    globals: &mut GlobalDeclMap,
    module: &mut IrModule,
    const_typifier: &mut Typifier,
    layouter: &mut Layouter,
    global_expression_kind_tracker: &mut ExpressionKindTracker,
    fn asConst(_: auto): ExpressionContext;
    fn asOverride(_: auto): ExpressionContext;
    fn ensureTypeExists(_: auto, type_name: string?, inner: TypeInner): !Handle(Type);
    fn lookupGlobal(decl_name: string): LoweredGlobalDecl?;
    fn putGlobal(_: auto, decl_name: string, decl: LoweredGlobalDecl): !void;
}

export class LocalExpressionContext {
    local_table: &LocalDeclMap,
    function: &mut IrFunction,
    block: &mut IrBlock,
    emitter: &mut Emitter,
    typifier: &mut Typifier,
    local_expression_kind_tracker: &mut ExpressionKindTracker,
}

export enum ExpressionContextType {
    Constant,
    Override,
    Runtime
}

export class StatementContext {
    allocator: std.mem.Allocator,
    enable_extensions: EnableExtensions,
    ast_expressions: &Arena(AstExpression),
    globals: &mut GlobalDeclMap,
    local_table: &mut LocalDeclMap,
    const_typifier: &mut Typifier,
    typifier: &mut Typifier,
    layouter: &mut Layouter,
    function: &mut IrFunction,
    named_expressions: &mut NamedExprSpanMap,
    module: &mut IrModule,
    local_expression_kind_tracker: &mut ExpressionKindTracker,
    global_expression_kind_tracker: &mut ExpressionKindTracker,
    fn asConst(_: auto, block: &mut IrBlock, emitter: &mut Emitter): ExpressionContext;
    fn asExpression(_: auto, block: &mut IrBlock, emitter: &mut Emitter): ExpressionContext;
    fn asGlobal(_: auto): GlobalContext;
    fn invalidAssignmentType(expr: Handle(IrExpression)): InvalidAssignmentType;
}

export class ImageDataInfo {
    img_class: ImageClass,
    arrayed: bool,
}

export class EnumerantInfo {
    ident: string,
    span: Span,
}

export fn typeContainsAtomic(ty: Handle(Type), types: &UniqueArena(Type)): bool;
export fn isTypeConstructible(inner: TypeInner, types: &UniqueArena(Type)): bool;
export fn isTypeAbstract(inner: TypeInner, types: &UniqueArena(Type)): bool;
export class TypeWithSpan {
    ty: Handle(Type),
    span: Span,
}

export class ScalarWithSpan {
    scalar: Scalar,
    span: Span,
}

export class TemplateListIter {
    ident_span: Span,
    items: &[]Handle(AstExpression),
    cursor: usize,
    fn init(ident_span: Span, items: &[]Handle(AstExpression)): TemplateListIter;
    fn hasNext(): bool;
    fn remaining(): usize;
    fn finish(lowerer: &mut Lowerer, ctx: &ExpressionContext): !void;
    fn expectNext(_: auto, lowerer: &mut Lowerer): !Handle(AstExpression);
    fn ty(_: auto, lowerer: &mut Lowerer, ctx: &mut ExpressionContext): !Handle(Type);
    fn tyWithSpan(_: auto, lowerer: &mut Lowerer, ctx: &mut ExpressionContext): !TypeWithSpan;
    fn scalarTy(_: auto, lowerer: &mut Lowerer, ctx: &mut ExpressionContext): !ScalarWithSpan;
    fn maybeArraySize(_: auto, lowerer: &mut Lowerer, ctx: &mut ExpressionContext): !ArraySize;
    fn addressSpace(_: auto, lowerer: &mut Lowerer, ctx: &ExpressionContext): !AddressSpace;
    fn maybeAddressSpace(_: auto, lowerer: &mut Lowerer, ctx: &ExpressionContext): !AddressSpace?;
    fn accessMode(_: auto, lowerer: &mut Lowerer, ctx: &ExpressionContext): !StorageAccess;
    fn maybeAccessMode(_: auto, lowerer: &mut Lowerer, space: &mut AddressSpace, ctx: &ExpressionContext): !void;
    fn storageFormat(_: auto, lowerer: &mut Lowerer, ctx: &ExpressionContext): !StorageFormat;
    fn maybeVertexReturn(_: auto, lowerer: &mut Lowerer, ctx: &ExpressionContext): !bool;
    fn cooperativeRole(_: auto, lowerer: &mut Lowerer, ctx: &ExpressionContext): !CooperativeRole;
}

export class DeclOrder {
    order: std.ArrayListUnmanaged(Handle(GlobalDecl)),
    fn init(): DeclOrder;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn build(allocator: std.mem.Allocator, lowerer: &mut Lowerer, tu: &TranslationUnit): !DeclOrder;
}

export class TypeAndInitResult {
    ty: Handle(Type),
    init: Handle(IrExpression)?,
}

export class ConstU32Result {
    value: u32,
    span: Span,
}

export class WorkgroupSizeResult {
    size: [3]u32,
    overrides: [3]Handle(IrExpression)??,
}

export class FunctionSignatureResult {
    function: IrFunction,
    local_table: LocalDeclMap,
    named_expressions: NamedExprSpanMap,
    local_expression_kind_tracker: ExpressionKindTracker,
}

export class Lowerer {
    allocator: std.mem.Allocator,
    last_error: WgslError?,
    expr_hook: ExprHookFn?,
    block_hook: BlockHookFn?,
    try_auto_conv_hook: TryAutoConvHookFn?,
    concretize_hook: ConcretizeHookFn?,
    construct_hook: ConstructHookFn?,
    leaf_scalar_conv_hook: LeafScalarConvHookFn?,
    consensus_hook: ConsensusHookFn?,
    convert_slice_leaf_hook: ConvertSliceLeafHookFn?,
    fn init(allocator: std.mem.Allocator): Lowerer;
    fn deinit(_: auto);
    fn fail(_: auto, err_val: WgslError): LowerErr;
    fn takeError(_: auto): WgslError?;
    fn dispatchExpression(_: auto, expr: Handle(AstExpression), ctx: &mut ExpressionContext, allow_abstract: bool): !Handle(IrExpression);
    fn dispatchTryAutoConversions(_: auto, ctx: &mut ExpressionContext, expr: Handle(IrExpression), goal_ty: TypeResolution, goal_span: Span): !Handle(IrExpression);
    fn dispatchConcretize(_: auto, ctx: &mut ExpressionContext, expr: Handle(IrExpression)): !Handle(IrExpression);
    fn dispatchConstruct(_: auto, span: Span, constructor: ConstructorKind, ty_span: Span, components: &[]Handle(AstExpression), ctx: &mut ExpressionContext): !Handle(IrExpression);
    fn dispatchLeafScalarConv(_: auto, ctx: &mut ExpressionContext, expr: Handle(IrExpression), goal_scalar: Scalar, goal_span: Span): !Handle(IrExpression);
    fn dispatchConsensus(ctx: &mut ExpressionContext, base: Scalar?, components: &[]Handle(IrExpression)): Scalar?;
    fn dispatchConvertSliceLeaf(_: auto, ctx: &mut ExpressionContext, exprs: []Handle(IrExpression), goal: Scalar): !void;
    fn lowerModule(_: auto, tu: &TranslationUnit): !IrModule;
    fn lowerGlobalDecl(_: auto, decl: &GlobalDecl, span: Span, ctx: &mut GlobalContext): !void;
    fn lowerGlobalVar(_: auto, v: &AstGlobalVariable, span: Span, ctx: &mut GlobalContext): !Handle(IrGlobalVariable);
    fn lowerGlobalConst(_: auto, c: &AstConst, span: Span, ctx: &mut GlobalContext): !Handle(IrConstant);
    fn lowerGlobalOverride(_: auto, o: &AstOverride, span: Span, ctx: &mut GlobalContext): !Handle(IrOverride);
    fn lowerTypeAlias(_: auto, alias: &AstTypeAlias, ctx: &mut GlobalContext): !Handle(Type);
    fn lowerConstAssert(_: auto, condition: Handle(AstExpression), ctx: &mut GlobalContext): !void;
    fn typeAndInit(_: auto, decl_name: Ident, init_expr: Handle(AstExpression)?, explicit_ty: Handle(Type)?, abstract_rule: AbstractRule, ectx: &mut ExpressionContext): !TypeAndInitResult;
    fn lowerFunctionSignature(_: auto, f: &AstFunction, ctx: &mut GlobalContext): !FunctionSignatureResult;
    fn lowerFunction(_: auto, f: &AstFunction, span: Span, ctx: &mut GlobalContext): !LoweredGlobalDecl;
    fn lowerEntryPoint(_: auto, entry_name: string, entry: &AstEntryPoint, function: IrFunction, ctx: &mut GlobalContext): !LoweredGlobalDecl;
    fn lowerWorkgroupSize(_: auto, workgroup_size: [3]Handle(AstExpression)??, ctx: &mut GlobalContext): !WorkgroupSizeResult;
    fn workgroupSizeOverride(_: auto, size_expr: Handle(AstExpression), ctx: &mut ExpressionContext): !Handle(IrExpression);
    fn lookupGlobalVarByIdent(_: auto, ident: Ident, ctx: &GlobalContext): !Handle(IrGlobalVariable);
    fn typeExpression(_: auto, expr: Handle(AstExpression), ctx: &mut ExpressionContext): !Handle(Type);
    fn typeSpecifier(_: auto, ident: &TemplateElaboratedIdent, ctx: &mut ExpressionContext, alias_name: string?): !Handle(Type);
    fn finalizeType(_: auto, ctx: &mut ExpressionContext, predecl: WgslPredeclaredType, tl: &mut TemplateListIter, alias_name: string?): !Handle(Type);
    fn finalizeTypeGenerator(_: auto, ctx: &mut ExpressionContext, gen: TypeGenerator, tl: &mut TemplateListIter): !TypeInner;
    fn resolveNamedAstType(_: auto, ident: &TemplateElaboratedIdent, alias_name: string, ctx: &mut ExpressionContext): !Handle(Type);
    fn resolveAstType(_: auto, ident: &TemplateElaboratedIdent, ctx: &mut ExpressionContext): !Handle(Type);
    fn updateLayouter(_: auto, layouter: &mut Layouter, module: &IrModule, allocator: std.mem.Allocator, member_span: Span?): !void;
    fn lowerStruct(_: auto, s: &AstStruct, span: Span, ctx: &mut GlobalContext): !Handle(Type);
    fn constU32(_: auto, expr: Handle(AstExpression), ctx: &mut ExpressionContext): !ConstU32Result;
    fn constI32(_: auto, expr: Handle(AstExpression), ctx: &mut ExpressionContext): !i32;
    fn arraySize(_: auto, expr: Handle(AstExpression), ctx: &mut ExpressionContext): !ArraySize;
    fn arraySizeOverride(_: auto, size_expr: Handle(AstExpression), ctx: &mut ExpressionContext, span: Span): !Handle(IrOverride);
    fn lowerResourceBinding(_: auto, rb: &AstResourceBinding, ctx: &mut GlobalContext): !IrResourceBinding;
    fn lowerBinding(_: auto, ast_binding: AstBinding?, ty: Handle(Type), ctx: &mut GlobalContext): !IrBinding?;
    fn evalConstAstExprFallback(_: auto, expr: Handle(AstExpression), ctx: &mut ExpressionContext, allow_abstract: bool): !Handle(IrExpression);
}

export fn ensureExternalTextureSpecialTypes(allocator: std.mem.Allocator, module: &mut IrModule): !void;
export fn analyzeMeshShaderInfo(module: &IrModule, output_var: Handle(IrGlobalVariable)): MeshStageInfo;
export enum WgslBuiltinKind {
    Unknown,
    Math,
    Relational,
    Derivative,
    TextureSample,
    TextureSampleBias,
    TextureSampleCompare,
    TextureSampleCompareLevel,
    TextureSampleGrad,
    TextureSampleLevel,
    TextureSampleBaseClampToEdge,
    TextureGather,
    TextureGatherCompare,
    TextureLoad,
    TextureStore,
    TextureDimensions,
    TextureNumLayers,
    TextureNumLevels,
    TextureNumSamples,
    AtomicLoad,
    AtomicStore,
    AtomicAdd,
    AtomicSub,
    AtomicMax,
    AtomicMin,
    AtomicAnd,
    AtomicOr,
    AtomicXor,
    AtomicExchange,
    AtomicCompareExchangeWeak,
    WorkgroupBarrier,
    StorageBarrier,
    TextureBarrier,
    WorkgroupUniformLoad,
    ArrayLength,
    Select,
    SubgroupBallot,
    SubgroupElect,
    SubgroupBroadcast,
    SubgroupBroadcastFirst,
    SubgroupShuffle,
    SubgroupShuffleXor,
    SubgroupShuffleUp,
    SubgroupShuffleDown,
    SubgroupAdd,
    SubgroupInclusiveAdd,
    SubgroupExclusiveAdd,
    SubgroupMul,
    SubgroupInclusiveMul,
    SubgroupExclusiveMul,
    SubgroupAnd,
    SubgroupOr,
    SubgroupXor,
    SubgroupMin,
    SubgroupMax,
    SubgroupAll,
    SubgroupAny,
    RayQueryInitialize,
    RayQueryProceed,
    RayQueryGenerateIntersection,
    RayQueryConfirmIntersection,
    RayQueryTerminate,
    RayQueryGetCommittedIntersection,
    RayQueryGetCandidateIntersection
}

export class WgslBuiltinResolution {
    kind: WgslBuiltinKind,
    math_fn: MathFunction?,
    rel_fn: RelationalFunction?,
    deriv_axis: DerivativeAxis?,
    deriv_ctrl: DerivativeControl?,
    atomic_fn: AtomicFunction?,
    subgroup_op: SubgroupOperation?,
    collective_op: CollectiveOperation?,
    fn unknown(): WgslBuiltinResolution;
    fn ofKind(k: WgslBuiltinKind): WgslBuiltinResolution;
    fn ofMath(m: MathFunction): WgslBuiltinResolution;
    fn ofRelational(rel: RelationalFunction): WgslBuiltinResolution;
    fn ofDerivative(axis: DerivativeAxis, ctrl: DerivativeControl): WgslBuiltinResolution;
    fn ofAtomic(k: WgslBuiltinKind, af: AtomicFunction): WgslBuiltinResolution;
    fn ofSubgroup(k: WgslBuiltinKind, op: SubgroupOperation, col: CollectiveOperation): WgslBuiltinResolution;
}

export fn resolveWgslBuiltinCall(name: &[]u8): WgslBuiltinResolution;
export enum ConversionFeasibility {
    Identical,
    Feasible,
    Infeasible
}

export fn wgslScalarConversionRank(src_scalar: Scalar, dst_scalar: Scalar): ConversionFeasibility;
export fn wgslConsensusScalar(a: Scalar, b: Scalar): Scalar?;
export fn wgslConcretizeScalar(s: Scalar): Scalar;
export enum WgslConstructorKind {
    NotConstructor,
    Scalar,
    Vector,
    Matrix,
    Array
}

export class WgslConstructorDesc {
    kind: WgslConstructorKind,
    scalar: Scalar?,
    vec_size: u8,
    mat_cols: u8,
    mat_rows: u8,
    fn none(): WgslConstructorDesc;
}

export fn resolveWgslPredeclaredConstructor(name: &[]u8): WgslConstructorDesc;
export class ParsedWgslSwizzle {
    size: VectorSize,
    pattern: [4]SwizzleComponent,
    count: u8,
}

export fn parseWgslSwizzle(field: &[]u8): ParsedWgslSwizzle?;
export fn resolveWgslAddressSpace(space_name: &[]u8, access_name: (&[]u8)?): AddressSpace?;
export fn resolveWgslBuiltInName(name: &[]u8): BuiltIn?;
export fn resolveWgslInterpolation(interp_name: &[]u8): Interpolation?;
export fn resolveWgslSampling(sampling_name: &[]u8): Sampling?;
export fn ParseResult(comptime T: type): type;
export enum Rule {
    Attribute = 0,
    VariableDecl = 1,
    FunctionDecl = 2,
    Block = 3,
    Statement = 4,
    PrimaryExpr = 5,
    SingularExpr = 6,
    UnaryExpr = 7,
    GeneralExpr = 8,
    Directive = 9,
    GenericExpr = 10,
    EnclosedExpr = 11,
    LhsExpr = 12
}

export fn ParsedAttribute(comptime T: type): type;
export class LocalScopeTable {
    inner: SymbolTable(Handle(Local)),
    lookup_reduced: bool,
    fn init(): LocalScopeTable;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn pushScope(_: auto, allocator: std.mem.Allocator): !void;
    fn popScope(_: auto);
    fn reduceLookupScope(_: auto);
    fn resetLookupScope(_: auto);
    fn add(_: auto, allocator: std.mem.Allocator, ident_name: string, handle: Handle(Local)): !Handle(Local)?;
    fn lookup(ident_name: string): Handle(Local)?;
}

export class ParsingContext {
    allocator: std.mem.Allocator,
    expressions: &mut Arena(Expression),
    local_table: &mut LocalScopeTable,
    locals: &mut Arena(Local),
    unresolved: &mut DependencySet,
    fn appendExpr(_: auto, expr: Expression, span: Span): !Handle(Expression);
    fn declareLocal(_: auto, parser: &mut Parser, ident: Ident): !Handle(Local);
}

export class Index {
    dependency_order: std.ArrayListUnmanaged(Handle(GlobalDecl)),
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn visitOrdered(): &[]Handle(GlobalDecl);
    fn generate(allocator: std.mem.Allocator, tu: &TranslationUnit): !ParseResult(Index);
}

export class DependencySolver {
    allocator: std.mem.Allocator,
    globals: &[]GlobalNameEntry,
    module: &TranslationUnit,
    visited: []bool,
    temp_visited: []bool,
    path: std.ArrayListUnmanaged(ResolvedDependency),
    out: std.ArrayListUnmanaged(Handle(GlobalDecl)),
    cycle_edges: std.ArrayListUnmanaged(CycleEdge),
    fn init(allocator: std.mem.Allocator, globals: &[]GlobalNameEntry, tu: &TranslationUnit): !DependencySolver;
    fn deinit(_: auto);
    fn takeOrder(_: auto): std.ArrayListUnmanaged(Handle(GlobalDecl));
    fn lookupGlobal(ident_name: string): Handle(GlobalDecl)?;
    fn solve(_: auto): !ParseResult(void);
    fn dfs(_: auto, id: Handle(GlobalDecl)): !ParseResult(void);
}

export class Parser {
    allocator: std.mem.Allocator,
    rules: std.ArrayListUnmanaged(RuleSpanEntry),
    recursion_depth: u32,
    last_error: WgslError?,
    fn init(allocator: std.mem.Allocator): Parser;
    fn deinit(_: auto);
    fn reset(_: auto);
    fn fail(_: auto, err: WgslError): anyerror;
    fn takeError(_: auto): WgslError?;
    fn pushRuleSpan(_: auto, rule: Rule, lexer: &mut Lexer): !void;
    fn popRule(_: auto);
    fn popRuleSpan(_: auto, lexer: &Lexer): Span;
    fn peekRuleSpan(lexer: &Lexer): Span;
    fn raceRules(rule0: Rule, rule1: Rule): Rule?;
    fn enterRecursion(_: auto): !void;
    fn leaveRecursion(_: auto);
    fn increaseBraceNesting(_: auto, brace_nesting_level: u8, brace_span: Span): !u8;
    fn parse(_: auto, allocator: std.mem.Allocator, source: string, options: Options): !ParseResult(TranslationUnit);
    fn parseStr(_: auto, allocator: std.mem.Allocator, source: string): !ParseResult(TranslationUnit);
    fn parseInto(_: auto, allocator: std.mem.Allocator, lexer: &mut Lexer, tu: &mut TranslationUnit, options: Options): !void;
    fn parseDirectiveIdentList(_: auto, lexer: &mut Lexer, is_enable: bool, enabled: &mut EnableExtensions, capabilities: Capabilities): !void;
    fn parseDiagnosticFilter(_: auto, lexer: &mut Lexer): !DiagnosticFilter;
    fn writeDiagnosticFilters(allocator: std.mem.Allocator, arena: &mut Arena(DiagnosticFilterNode), filters: &DiagnosticFilterMap, parent_leaf: Handle(DiagnosticFilterNode)?): !Handle(DiagnosticFilterNode)?;
    fn parseSwitchValue(_: auto, lexer: &mut Lexer, ctx: &mut ParsingContext): !SwitchValue;
    fn arguments(_: auto, lexer: &mut Lexer, ctx: &mut ParsingContext): !std.ArrayListUnmanaged(Handle(Expression));
    fn enclosedExpression(_: auto, lexer: &mut Lexer, ctx: &mut ParsingContext): !Handle(Expression);
    fn identExpr(_: auto, ident_name: string, name_span: Span, ctx: &mut ParsingContext): !IdentExpr;
    fn maybeTemplateList(_: auto, lexer: &mut Lexer, ctx: &mut ParsingContext): !TemplateListResult;
    fn templateElaboratedIdent(_: auto, word: string, span: Span, lexer: &mut Lexer, ctx: &mut ParsingContext): !TemplateElaboratedIdent;
    fn typeSpecifier(_: auto, lexer: &mut Lexer, ctx: &mut ParsingContext): !TemplateElaboratedIdent;
    fn primaryExpression(_: auto, lexer: &mut Lexer, ctx: &mut ParsingContext, ts: TokenSpan): !Handle(Expression);
    fn componentOrSwizzleSpecifier(_: auto, expr_start: Span, lexer: &mut Lexer, ctx: &mut ParsingContext, base_expr: Handle(Expression)): !Handle(Expression);
    fn singularExpression(_: auto, lexer: &mut Lexer, ctx: &mut ParsingContext, ts: TokenSpan): !Handle(Expression);
    fn unaryExpression(_: auto, lexer: &mut Lexer, ctx: &mut ParsingContext): !Handle(Expression);
    fn lhsExpression(_: auto, lexer: &mut Lexer, ctx: &mut ParsingContext, initial_token: TokenSpan?, expected_token: ExpectedToken): !Handle(Expression);
    fn multiplicativeExpression(_: auto, lexer: &mut Lexer, ctx: &mut ParsingContext): !Handle(Expression);
    fn additiveExpression(_: auto, lexer: &mut Lexer, ctx: &mut ParsingContext): !Handle(Expression);
    fn shiftExpression(_: auto, lexer: &mut Lexer, ctx: &mut ParsingContext, in_generic: bool): !Handle(Expression);
    fn relationalExpression(_: auto, lexer: &mut Lexer, ctx: &mut ParsingContext): !Handle(Expression);
    fn equalityExpression(_: auto, lexer: &mut Lexer, ctx: &mut ParsingContext): !Handle(Expression);
    fn bitwiseAndExpression(_: auto, lexer: &mut Lexer, ctx: &mut ParsingContext): !Handle(Expression);
    fn exclusiveOrExpression(_: auto, lexer: &mut Lexer, ctx: &mut ParsingContext): !Handle(Expression);
    fn inclusiveOrExpression(_: auto, lexer: &mut Lexer, ctx: &mut ParsingContext): !Handle(Expression);
    fn logicalAndExpression(_: auto, lexer: &mut Lexer, ctx: &mut ParsingContext): !Handle(Expression);
    fn expression(_: auto, lexer: &mut Lexer, ctx: &mut ParsingContext): !Handle(Expression);
    fn optionallyTypedIdent(_: auto, lexer: &mut Lexer, ctx: &mut ParsingContext): !OptTypedIdent;
    fn variableUpdatingStatement(_: auto, lexer: &mut Lexer, ctx: &mut ParsingContext, blk: &mut Block, ts: TokenSpan, expected_token: ExpectedToken): !void;
    fn maybeFuncCallStatement(_: auto, lexer: &mut Lexer, ctx: &mut ParsingContext, blk: &mut Block, ts: TokenSpan): !bool;
    fn funcCallOrVariableUpdatingStatement(_: auto, lexer: &mut Lexer, ctx: &mut ParsingContext, blk: &mut Block, ts: TokenSpan, expected_token: ExpectedToken): !void;
    fn variableOrValueOrFuncCallOrVariableUpdatingStatement(_: auto, lexer: &mut Lexer, ctx: &mut ParsingContext, blk: &mut Block, ts: TokenSpan, expected_token: ExpectedToken): !void;
    fn parseIfStatement(_: auto, lexer: &mut Lexer, ctx: &mut ParsingContext, brace_nesting_level: u8): !StatementKind;
    fn parseSwitchStatement(_: auto, lexer: &mut Lexer, ctx: &mut ParsingContext, brace_nesting_level: u8): !StatementKind;
    fn parseLoopStatement(_: auto, lexer: &mut Lexer, ctx: &mut ParsingContext, brace_nesting_level: u8): !StatementKind;
    fn parseWhileStatement(_: auto, lexer: &mut Lexer, ctx: &mut ParsingContext, brace_nesting_level: u8): !StatementKind;
    fn parseForStatement(_: auto, lexer: &mut Lexer, ctx: &mut ParsingContext, outer_block: &mut Block, brace_nesting_level: u8): !StatementKind;
    fn statement(_: auto, lexer: &mut Lexer, ctx: &mut ParsingContext, blk: &mut Block, brace_nesting_level: u8): !void;
    fn block(_: auto, lexer: &mut Lexer, ctx: &mut ParsingContext, brace_nesting_level: u8): !BlockSpan;
    fn varyingBinding(_: auto, lexer: &mut Lexer, ctx: &mut ParsingContext): !Binding?;
    fn variableDecl(_: auto, lexer: &mut Lexer, ctx: &mut ParsingContext): !GlobalVariable;
    fn structBody(_: auto, lexer: &mut Lexer, ctx: &mut ParsingContext): !std.ArrayListUnmanaged(StructMember);
    fn functionDecl(_: auto, allocator: std.mem.Allocator, lexer: &mut Lexer, diagnostic_filter_leaf: Handle(DiagnosticFilterNode)?, must_use: Span?, out: &mut TranslationUnit, dependencies: &mut DependencySet): !Function;
    fn ensureNoDiagAttrs(_: auto, pos: DiagnosticAttributeNotSupportedPosition, filters: &DiagnosticFilterMap): !void;
    fn globalDecl(_: auto, allocator: std.mem.Allocator, lexer: &mut Lexer, out: &mut TranslationUnit): !void;
    fn parseGlobalAttribute(_: auto, lexer: &mut Lexer, ctx: &mut ParsingContext, attr_name: string, name_span: Span, stage: &mut ParsedAttribute(ShaderStage), shader_stage_error_span: &mut Span, workgroup_size: &mut ParsedAttribute([3](Handle(Expression)?)), early_depth_test: &mut ParsedAttribute(EarlyDepthTest), bind_index: &mut ParsedAttribute(Handle(Expression)), bind_group: &mut ParsedAttribute(Handle(Expression)), id_attr: &mut ParsedAttribute(Handle(Expression)), payload: &mut ParsedAttribute(Ident), incoming_payload: &mut ParsedAttribute(Ident), mesh_output: &mut ParsedAttribute(Ident), must_use: &mut ParsedAttribute(Span), memory_decorations: &mut MemoryDecorations): !void;
}

export fn version(): &[]u8;
