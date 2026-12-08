// TypeGuards namespace mirroring ts-morph's `Node.is*` and `Structure.is*` runtime predicates.
import {
    SyntaxKind, ModifierFlags, isDeclarationKind, isStatementKind, isExpressionKind,
    isTypeNodeKind, isClassElementKind, isTypeElementKind, isLiteralKind, isJsxKind, isJsDocKind,
} from "./syntax_kind.cp";
import { Node } from "./ast_node.cp";
import { StructureKind } from "./structures.cp";
const std = @import("std");

/// Runtime AST node & structure type-guard helpers mirroring ts-morph's `TypeGuards` / `Node.is*`.
pub struct TypeGuards {
    // ==================== Core Declaration Guards ====================
    pub static fn isSourceFile(n: Node): bool { return n.getKind() == .SourceFile; }
    pub static fn isClassDeclaration(n: Node): bool { return n.getKind() == .ClassDeclaration; }
    pub static fn isClassExpression(n: Node): bool { return n.getKind() == .ClassExpression; }
    pub static fn isInterfaceDeclaration(n: Node): bool { return n.getKind() == .InterfaceDeclaration; }
    pub static fn isFunctionDeclaration(n: Node): bool { return n.getKind() == .FunctionDeclaration; }
    pub static fn isFunctionExpression(n: Node): bool { return n.getKind() == .FunctionExpression; }
    pub static fn isArrowFunction(n: Node): bool { return n.getKind() == .ArrowFunction; }
    pub static fn isTypeAliasDeclaration(n: Node): bool { return n.getKind() == .TypeAliasDeclaration; }
    pub static fn isEnumDeclaration(n: Node): bool { return n.getKind() == .EnumDeclaration; }
    pub static fn isEnumMember(n: Node): bool { return n.getKind() == .EnumMember; }
    pub static fn isModuleDeclaration(n: Node): bool { return n.getKind() == .ModuleDeclaration; }
    pub static fn isModuleBlock(n: Node): bool { return n.getKind() == .ModuleBlock; }
    pub static fn isVariableStatement(n: Node): bool { return n.getKind() == .VariableStatement; }
    pub static fn isVariableDeclarationList(n: Node): bool { return n.getKind() == .VariableDeclarationList; }
    pub static fn isVariableDeclaration(n: Node): bool { return n.getKind() == .VariableDeclaration; }

    // ==================== Class & Interface Member Guards ====================
    pub static fn isConstructorDeclaration(n: Node): bool { return n.getKind() == .Constructor; }
    pub static fn isPropertyDeclaration(n: Node): bool { return n.getKind() == .PropertyDeclaration; }
    pub static fn isPropertySignature(n: Node): bool { return n.getKind() == .PropertySignature; }
    pub static fn isMethodDeclaration(n: Node): bool { return n.getKind() == .MethodDeclaration; }
    pub static fn isMethodSignature(n: Node): bool { return n.getKind() == .MethodSignature; }
    pub static fn isGetAccessorDeclaration(n: Node): bool { return n.getKind() == .GetAccessor; }
    pub static fn isSetAccessorDeclaration(n: Node): bool { return n.getKind() == .SetAccessor; }
    pub static fn isCallSignatureDeclaration(n: Node): bool { return n.getKind() == .CallSignature; }
    pub static fn isConstructSignatureDeclaration(n: Node): bool { return n.getKind() == .ConstructSignature; }
    pub static fn isIndexSignatureDeclaration(n: Node): bool { return n.getKind() == .IndexSignature; }
    pub static fn isClassStaticBlockDeclaration(n: Node): bool { return n.getKind() == .ClassStaticBlockDeclaration; }
    pub static fn isParameterDeclaration(n: Node): bool { return n.getKind() == .Parameter; }
    pub static fn isTypeParameterDeclaration(n: Node): bool { return n.getKind() == .TypeParameter; }
    pub static fn isDecorator(n: Node): bool { return n.getKind() == .Decorator; }
    pub static fn isHeritageClause(n: Node): bool { return n.getKind() == .HeritageClause; }

    // ==================== Import / Export Guards ====================
    pub static fn isImportDeclaration(n: Node): bool { return n.getKind() == .ImportDeclaration; }
    pub static fn isImportClause(n: Node): bool { return n.getKind() == .ImportClause; }
    pub static fn isNamespaceImport(n: Node): bool { return n.getKind() == .NamespaceImport; }
    pub static fn isNamedImports(n: Node): bool { return n.getKind() == .NamedImports; }
    pub static fn isImportSpecifier(n: Node): bool { return n.getKind() == .ImportSpecifier; }
    pub static fn isExportDeclaration(n: Node): bool { return n.getKind() == .ExportDeclaration; }
    pub static fn isNamedExports(n: Node): bool { return n.getKind() == .NamedExports; }
    pub static fn isNamespaceExport(n: Node): bool { return n.getKind() == .NamespaceExport; }
    pub static fn isExportSpecifier(n: Node): bool { return n.getKind() == .ExportSpecifier; }
    pub static fn isExportAssignment(n: Node): bool { return n.getKind() == .ExportAssignment; }

    // ==================== Statement Guards ====================
    pub static fn isBlock(n: Node): bool { return n.getKind() == .Block; }
    pub static fn isEmptyStatement(n: Node): bool { return n.getKind() == .EmptyStatement; }
    pub static fn isExpressionStatement(n: Node): bool { return n.getKind() == .ExpressionStatement; }
    pub static fn isIfStatement(n: Node): bool { return n.getKind() == .IfStatement; }
    pub static fn isDoStatement(n: Node): bool { return n.getKind() == .DoStatement; }
    pub static fn isWhileStatement(n: Node): bool { return n.getKind() == .WhileStatement; }
    pub static fn isForStatement(n: Node): bool { return n.getKind() == .ForStatement; }
    pub static fn isForInStatement(n: Node): bool { return n.getKind() == .ForInStatement; }
    pub static fn isForOfStatement(n: Node): bool { return n.getKind() == .ForOfStatement; }
    pub static fn isContinueStatement(n: Node): bool { return n.getKind() == .ContinueStatement; }
    pub static fn isBreakStatement(n: Node): bool { return n.getKind() == .BreakStatement; }
    pub static fn isReturnStatement(n: Node): bool { return n.getKind() == .ReturnStatement; }
    pub static fn isSwitchStatement(n: Node): bool { return n.getKind() == .SwitchStatement; }
    pub static fn isCaseClause(n: Node): bool { return n.getKind() == .CaseClause; }
    pub static fn isDefaultClause(n: Node): bool { return n.getKind() == .DefaultClause; }
    pub static fn isThrowStatement(n: Node): bool { return n.getKind() == .ThrowStatement; }
    pub static fn isTryStatement(n: Node): bool { return n.getKind() == .TryStatement; }
    pub static fn isCatchClause(n: Node): bool { return n.getKind() == .CatchClause; }
    pub static fn isDebuggerStatement(n: Node): bool { return n.getKind() == .DebuggerStatement; }

    // ==================== Expression & Literal Guards ====================
    pub static fn isIdentifier(n: Node): bool { return n.getKind() == .Identifier; }
    pub static fn isPrivateIdentifier(n: Node): bool { return n.getKind() == .PrivateIdentifier; }
    pub static fn isStringLiteral(n: Node): bool { return n.getKind() == .StringLiteral; }
    pub static fn isNumericLiteral(n: Node): bool { return n.getKind() == .NumericLiteral; }
    pub static fn isBigIntLiteral(n: Node): bool { return n.getKind() == .BigIntLiteral; }
    pub static fn isNoSubstitutionTemplateLiteral(n: Node): bool { return n.getKind() == .NoSubstitutionTemplateLiteral; }
    pub static fn isTemplateExpression(n: Node): bool { return n.getKind() == .TemplateExpression; }
    pub static fn isBooleanLiteral(n: Node): bool { return n.getKind() == .TrueKeyword or n.getKind() == .FalseKeyword; }
    pub static fn isNullLiteral(n: Node): bool { return n.getKind() == .NullKeyword; }
    pub static fn isCallExpression(n: Node): bool { return n.getKind() == .CallExpression; }
    pub static fn isNewExpression(n: Node): bool { return n.getKind() == .NewExpression; }
    pub static fn isPropertyAccessExpression(n: Node): bool { return n.getKind() == .PropertyAccessExpression; }
    pub static fn isElementAccessExpression(n: Node): bool { return n.getKind() == .ElementAccessExpression; }
    pub static fn isBinaryExpression(n: Node): bool { return n.getKind() == .BinaryExpression; }
    pub static fn isConditionalExpression(n: Node): bool { return n.getKind() == .ConditionalExpression; }
    pub static fn isPrefixUnaryExpression(n: Node): bool { return n.getKind() == .PrefixUnaryExpression; }
    pub static fn isPostfixUnaryExpression(n: Node): bool { return n.getKind() == .PostfixUnaryExpression; }
    pub static fn isAwaitExpression(n: Node): bool { return n.getKind() == .AwaitExpression; }
    pub static fn isTypeOfExpression(n: Node): bool { return n.getKind() == .TypeOfExpression; }
    pub static fn isAsExpression(n: Node): bool { return n.getKind() == .AsExpression; }
    pub static fn isSatisfiesExpression(n: Node): bool { return n.getKind() == .SatisfiesExpression; }
    pub static fn isNonNullExpression(n: Node): bool { return n.getKind() == .NonNullExpression; }
    pub static fn isParenthesizedExpression(n: Node): bool { return n.getKind() == .ParenthesizedExpression; }
    pub static fn isObjectLiteralExpression(n: Node): bool { return n.getKind() == .ObjectLiteralExpression; }
    pub static fn isArrayLiteralExpression(n: Node): bool { return n.getKind() == .ArrayLiteralExpression; }
    pub static fn isPropertyAssignment(n: Node): bool { return n.getKind() == .PropertyAssignment; }
    pub static fn isShorthandPropertyAssignment(n: Node): bool { return n.getKind() == .ShorthandPropertyAssignment; }
    pub static fn isSpreadAssignment(n: Node): bool { return n.getKind() == .SpreadAssignment; }
    pub static fn isSpreadElement(n: Node): bool { return n.getKind() == .SpreadElement; }

    // ==================== TypeNode Guards ====================
    pub static fn isTypeReference(n: Node): bool { return n.getKind() == .TypeReference; }
    pub static fn isUnionTypeNode(n: Node): bool { return n.getKind() == .UnionType; }
    pub static fn isIntersectionTypeNode(n: Node): bool { return n.getKind() == .IntersectionType; }
    pub static fn isArrayTypeNode(n: Node): bool { return n.getKind() == .ArrayType; }
    pub static fn isTupleTypeNode(n: Node): bool { return n.getKind() == .TupleType; }
    pub static fn isFunctionTypeNode(n: Node): bool { return n.getKind() == .FunctionType; }
    pub static fn isTypeLiteral(n: Node): bool { return n.getKind() == .TypeLiteral; }
    pub static fn isLiteralTypeNode(n: Node): bool { return n.getKind() == .LiteralType; }
    pub static fn isConditionalTypeNode(n: Node): bool { return n.getKind() == .ConditionalType; }
    pub static fn isIndexedAccessTypeNode(n: Node): bool { return n.getKind() == .IndexedAccessType; }
    pub static fn isParenthesizedTypeNode(n: Node): bool { return n.getKind() == .ParenthesizedType; }
    pub static fn isTypeOperatorTypeNode(n: Node): bool { return n.getKind() == .TypeOperator; }
    pub static fn isTypeQuery(n: Node): bool { return n.getKind() == .TypeQuery; }

    // ==================== Category & Capability Guards ====================
    pub static fn isDeclaration(n: Node): bool { return isDeclarationKind(n.getKind()); }
    pub static fn isStatement(n: Node): bool { return isStatementKind(n.getKind()); }
    pub static fn isExpression(n: Node): bool { return isExpressionKind(n.getKind()); }
    pub static fn isTypeNode(n: Node): bool { return isTypeNodeKind(n.getKind()); }
    pub static fn isClassElement(n: Node): bool { return isClassElementKind(n.getKind()); }
    pub static fn isTypeElement(n: Node): bool { return isTypeElementKind(n.getKind()); }
    pub static fn isLiteral(n: Node): bool { return isLiteralKind(n.getKind()); }
    pub static fn isJsxNode(n: Node): bool { return isJsxKind(n.getKind()); }
    pub static fn isJsDocNode(n: Node): bool { return isJsDocKind(n.getKind()); }

    pub static fn isFunctionLike(n: Node): bool {
        return switch (n.getKind()) {
            .FunctionDeclaration, .FunctionExpression, .ArrowFunction,
            .MethodDeclaration, .Constructor, .GetAccessor, .SetAccessor,
            => true,
            else => false,
        };
    }

    pub static fn isExportable(n: Node): bool {
        return switch (n.getKind()) {
            .FunctionDeclaration, .ClassDeclaration, .InterfaceDeclaration,
            .TypeAliasDeclaration, .EnumDeclaration, .VariableStatement,
            .ModuleDeclaration,
            => true,
            else => false,
        };
    }

    pub static fn isExported(n: Node): bool {
        return n.hasModifier(ModifierFlags.Export);
    }

    pub static fn isAmbient(n: Node): bool {
        return n.hasModifier(ModifierFlags.Ambient);
    }

    pub static fn isAsync(n: Node): bool {
        return n.hasModifier(ModifierFlags.Async);
    }

    pub static fn isStatic(n: Node): bool {
        return n.hasModifier(ModifierFlags.Static);
    }

    pub static fn isAbstract(n: Node): bool {
        return n.hasModifier(ModifierFlags.Abstract);
    }

    pub static fn isReadonly(n: Node): bool {
        return n.hasModifier(ModifierFlags.Readonly);
    }

    pub static fn hasName(n: Node): bool {
        return n.getNameNode() != null;
    }

    pub static fn hasTypeAnnotation(n: Node): bool {
        return n.getTypeNode() != null;
    }

    pub static fn isStructureKind(kind: StructureKind, expected: StructureKind): bool {
        return kind == expected;
    }
}
