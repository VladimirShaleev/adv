#include "analyzer.hpp"
#include "context.hpp"
#include "options.hpp"
#include "parser.hpp"
#include "visitor.hpp"

using namespace std::literals;

namespace adv {

Analyzer::Analyzer(const Options& options, Context& ctx) noexcept : _options(options), _ctx(ctx) {
    _ctx.symbolTable().init(options, _ctx);
}

adv_result_t Analyzer::build() {
    if (_ctx.hasErrors()) {
        return ADV_RESULT_COMPILATION_FAILED;
    }
    if (!_ctx.bytecode().empty()) {
        return ADV_RESULT_SUCCESS;
    }
    resolveSymbols();

    if (_ctx.hasErrors()) {
        return ADV_RESULT_COMPILATION_FAILED;
    }
    resolveTypes();

    if (_ctx.hasErrors()) {
        return ADV_RESULT_COMPILATION_FAILED;
    }
    resolveSlots();

    return _ctx.hasErrors() ? ADV_RESULT_COMPILATION_FAILED : ADV_RESULT_SUCCESS;
}

void Analyzer::resolveSymbols() {
    struct SymbolVisitor {
        SymbolVisitor(
            const Options& options,
            Context& ctx,
            Analyzer& analyzer,
            std::set<std::string>& modules,
            SymbolTable& symbolTable,
            adv_node_t* parent) noexcept
            : options(options), ctx(ctx), analyzer(analyzer), modules(modules), symbolTable(symbolTable), parent(parent) {
        }

        void visit(adv_node_t* node, Tag<ADV_NODE_PROGRAM>) {
            node->parent = parent;
            visitChildrens(node);
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_IMPORT_STMT>) {
            node->parent = parent;
            auto importModule = utils::getModuleName(ctx.getString(node->import_stmt.path));
            if (!modules.contains(importModule)) {
                modules.insert(importModule);
                if (node->import_stmt.root) {
                    acceptNode(node->import_stmt.root, node);
                }
                if (ctx.codeFormat(importModule) == utils::Format::Advb) {
                    loadSymbolsFromBinary(ctx.bytecode(importModule));
                }
            }
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_VAR_DECL>) {
            node->parent = parent;
            symbolTable.addSymbol(options, ctx, node);
            acceptNode(node->var_decl.init_expr, node);
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_NATIVE_DECL>) {
            node->parent = parent;
            symbolTable.addSymbol(options, ctx, node);
            auto param = node->func_decl.first_param;
            if (param) {
                symbolTable.beginScope();
                while (param) {
                    acceptNode(param, node);
                    param = param->next_sibling;
                }
                symbolTable.endScope();
            }
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_FUNCTION_DECL>) {
            node->parent = parent;
            symbolTable.addSymbol(options, ctx, node);
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_STRUCT_DECL>) {
            node->parent = parent;
            symbolTable.addSymbol(options, ctx, node);
            if (node->struct_decl.field_count == 0) {
                ctx.log<ADV_STATUS_N1002>(options, node->location, node->struct_decl.name);
            }
            symbolTable.beginScope();
            auto field = node->struct_decl.first_field;
            while (field) {
                acceptNode(field, node);
                field = field->next_sibling;
            }
            symbolTable.endScope();
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_FIELD_DECL>) {
            node->parent = parent;
            symbolTable.addSymbol(options, ctx, node);
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_PARAM_DECL>) {
            node->parent = parent;
            symbolTable.addSymbol(options, ctx, node);
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_IDENTIFIER_EXPR>) {
            auto [handle, _] = symbolTable.lookup(options, ctx, node->location, node->id_expr.name);
            node->parent = parent;
            node->id_expr.symbol = handle;
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_RETURN_STMT>) {
            node->parent = parent;
            acceptNode(node->expr_stmt.expr, node);
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_EXPR_STMT>) {
            node->parent = parent;
            acceptNode(node->expr_stmt.expr, node);
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_ASSIGN_EXPR>) {
            node->parent = parent;
            acceptNode(node->assign_expr.val, node);
            acceptNode(node->assign_expr.target, node);
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_BINARY_EXPR>) {
            node->parent = parent;
            acceptNode(node->binary_expr.left, node);
            acceptNode(node->binary_expr.right, node);
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_UNARY_EXPR>) {
            node->parent = parent;
            acceptNode(node->unary_expr.operand, node);
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_CALL_EXPR>) {
            auto [handle, _] = symbolTable.lookup(options, ctx, node->location, node->call_expr.name);
            node->parent = parent;
            node->call_expr.symbol = handle;
            auto curr = node->call_expr.first_arg;
            while (curr) {
                acceptNode(curr, node);
                curr = curr->next_sibling;
            }
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_EXPLICIT_CAST_EXPR>) {
            node->parent = parent;
            acceptNode(node->cast_expr.operand, node);
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_IF_STMT>) {
            node->parent = parent;
            acceptNode(node->if_stmt.cond, node);
            acceptNode(node->if_stmt.then_branch, node);
            acceptNode(node->if_stmt.else_branch, node);
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_WHILE_STMT>) {
            node->parent = parent;
            acceptNode(node->while_stmt.cond, node);
            acceptNode(node->while_stmt.body, node);
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_YIELD_STMT>) {
            node->parent = parent;
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_WAIT_STMT>) {
            node->parent = parent;
            acceptNode(node->expr_stmt.expr, node);
        }
        void visit(adv_node_t* /* node */, Tag<ADV_NODE_IMPLICIT_CAST_EXPR>) {
            assert(!"unreachable code");
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_MEMBER_ACCESS>) {
            node->parent = parent;
            acceptNode(node->member_access.target, node);
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_COLLECTION_GET_EXPR>) {
            node->parent = parent;
            acceptNode(node->collection_get_expr.collection, node);
            acceptNode(node->collection_get_expr.key, node);
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_COLLECTION_SET_STMT>) {
            node->parent = parent;
            acceptNode(node->collection_set_stmt.collection, node);
            acceptNode(node->collection_set_stmt.key, node);
            acceptNode(node->collection_set_stmt.value, node);
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_BOOL_LITERAL>) {
            node->parent = parent;
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_INT_LITERAL>) {
            node->parent = parent;
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_FLOAT_LITERAL>) {
            node->parent = parent;
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_STRING_LITERAL>) {
            node->parent = parent;
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_BLOCK>) {
            node->parent = parent;
            const auto isNonFunctionBlock = parent->type != ADV_NODE_FUNCTION_DECL;
            if (isNonFunctionBlock) {
                symbolTable.beginScope();
            }
            visitChildrens(node);
            if (isNonFunctionBlock) {
                symbolTable.endScope();
            }
        }
        void visitChildrens(adv_node_t* node) {
            analyzer.visitStmtsWithRules(node, [this](auto node, auto parent) { acceptNode(node, parent); }, true);
        }
        void acceptNode(adv_node_t* node, adv_node_t* parent) {
            accept<SymbolVisitor>(
                node, std::cref(options), std::ref(ctx), std::ref(analyzer), std::ref(modules), std::ref(symbolTable), parent);
        }
        void loadSymbolsFromBinary(std::span<const uint8_t> bytecode) noexcept {
            const auto data = utils::read<utils::SectionData>(bytecode).data;
            const auto exports = utils::read<vm_script_export_t>(bytecode);
            const auto moduleName = ctx.intern(utils::readString(exports.module_name, data));
            const auto location = adv_location_t{moduleName, 0, 0};
            auto resolveExportType = [&](vm_uint32_t type) -> adv_symbol_h {
                const auto baseType = static_cast<vm_value_type_t>(utils::exportTypeBase(type));
                if (utils::isPrimitive(baseType)) {
                    return symbolTable.lookup(static_cast<vm_value_type_t>(baseType));
                }
                if (baseType >= utils::PrimitiveCount && baseType <= utils::ExportTypeStructure) {
                    const auto typeNameOffset = utils::exportTypeDataOffset(type);
                    const auto typeName = ctx.intern(utils::readString(typeNameOffset, data));
                    return analyzer.findBaseType(symbolTable.getGlobalScope(), typeName);
                }
                return Undefined;
            };
            std::vector<adv_node_t> structures;
            structures.reserve(exports.struct_count);
            for (adv_uint32_t i = 0; i < exports.struct_count; ++i) {
                const auto exported = utils::read<vm_script_export_struct_t>(bytecode, i);
                auto& node = structures.emplace_back(ADV_NODE_STRUCT_DECL, location);
                node.struct_decl.name = ctx.intern(utils::readString(exported.name, data));
                symbolTable.addSymbol(options, ctx, &node);
            }
            for (adv_uint32_t i = 0; i < exports.struct_count; ++i) {
                const auto exported = utils::read<vm_script_export_struct_t>(bytecode, i);
                symbolTable.beginScope();
                for (adv_uint32_t j = 0; j < exported.field_count; ++j) {
                    const auto field = utils::read<vm_script_export_field_t>(bytecode, i, j);
                    adv_node_t fieldNode{ADV_NODE_FIELD_DECL, location, Undefined, &structures[i]};
                    fieldNode.field_decl.name = ctx.intern(utils::readString(field.name, data));
                    fieldNode.field_decl.symbol = Undefined;
                    symbolTable.addSymbol(options, ctx, &fieldNode);
                    const auto fieldType = resolveExportType(field.type);
                    symbolTable.getSymbol(fieldNode.field_decl.symbol)->type = fieldType;
                }
                symbolTable.endScope();
            }
            for (adv_uint32_t i = 0; i < exports.var_count; ++i) {
                const auto var = utils::read<vm_script_export_var_t>(bytecode, i);
                adv_node_t node{ADV_NODE_VAR_DECL, location};
                node.var_decl.name = ctx.intern(utils::readString(var.name, data));
                node.var_decl.is_global = 1;
                node.resolved_type = resolveExportType(var.type);
                if (node.resolved_type != Undefined) {
                    node.var_decl.type_hint = symbolTable.getSymbol(node.resolved_type)->name;
                    auto sym = symbolTable.addSymbol(options, ctx, &node);
                    sym->type = node.resolved_type;
                }
            }
            std::vector<adv_node_t> params;
            params.reserve(16);
            for (adv_uint32_t i = 0; i < exports.func_count; ++i) {
                params.clear();
                const auto func = utils::read<vm_script_export_func_t>(bytecode, i);
                adv_node_t node{ADV_NODE_FUNCTION_DECL, location};
                for (adv_uint32_t j = 0; j < func.param_count; ++j) {
                    const auto param = utils::read<vm_script_export_param_t>(bytecode, i, j);
                    auto& nodeParam = params.emplace_back(ADV_NODE_PARAM_DECL, location, Undefined, &node);
                    nodeParam.param_decl.name = ctx.intern(utils::readString(param.name, data));
                    nodeParam.resolved_type = resolveExportType(param.type);
                    if (nodeParam.resolved_type != Undefined) {
                        nodeParam.param_decl.type_hint = symbolTable.getSymbol(nodeParam.resolved_type)->name;
                    }
                }
                node.func_decl.name = ctx.intern(utils::readString(func.name, data));
                node.func_decl.param_count = static_cast<adv_uint32_t>(params.size());
                node.resolved_type =
                    func.return_type == VM_VALUE_TYPE_UNKNOWN ? symbolTable.lookupVoid() : resolveExportType(func.return_type);
                if (!params.empty()) {
                    node.func_decl.first_param = &params.front();
                    auto prevIt = params.begin();
                    for (auto it = params.begin() + 1; it != params.end(); ++it) {
                        prevIt->next_sibling = &(*it);
                        prevIt = it;
                    }
                }
                symbolTable.addSymbol(options, ctx, &node)->type = node.resolved_type;
                symbolTable.beginScope();
                for (auto& param : params) {
                    auto sym = symbolTable.addSymbol(options, ctx, &param);
                    sym->type = param.resolved_type;
                }
                symbolTable.endScope();
            }
            for (adv_uint32_t i = 0; i < exports.native_count; ++i) {
                params.clear();
                const auto native = utils::read<vm_script_export_native_t>(bytecode, i);
                adv_node_t node{ADV_NODE_NATIVE_DECL, location};
                for (adv_uint32_t j = 0; j < native.param_count; ++j) {
                    const auto param = utils::read<utils::NativeParam>(bytecode, i, j).param;
                    auto& nodeParam = params.emplace_back(ADV_NODE_PARAM_DECL, location, Undefined, &node);
                    nodeParam.param_decl.name = ctx.intern(utils::readString(param.name, data));
                    nodeParam.resolved_type = resolveExportType(param.type);
                    if (nodeParam.resolved_type != Undefined) {
                        nodeParam.param_decl.type_hint = symbolTable.getSymbol(nodeParam.resolved_type)->name;
                    }
                }
                node.func_decl.name = ctx.intern(utils::readString(native.name, data));
                node.func_decl.param_count = static_cast<adv_uint32_t>(params.size());
                node.resolved_type =
                    native.return_type == VM_VALUE_TYPE_UNKNOWN ? symbolTable.lookupVoid() : resolveExportType(native.return_type);
                if (!params.empty()) {
                    node.func_decl.first_param = &params.front();
                    auto prevIt = params.begin();
                    for (auto it = params.begin() + 1; it != params.end(); ++it) {
                        prevIt->next_sibling = &(*it);
                        prevIt = it;
                    }
                }
                symbolTable.addSymbol(options, ctx, &node)->type = node.resolved_type;
                symbolTable.beginScope();
                for (auto& param : params) {
                    auto sym = symbolTable.addSymbol(options, ctx, &param);
                    sym->type = param.resolved_type;
                }
                symbolTable.endScope();
            }
        }

        const Options& options;
        Context& ctx;
        Analyzer& analyzer;
        std::set<std::string>& modules;
        SymbolTable& symbolTable;
        adv_node_t* parent;
    };
    std::set<std::string> modules;
    accept<SymbolVisitor>(
        _ctx.root(), std::cref(_options), std::ref(_ctx), std::ref(*this), std::ref(modules), std::ref(_ctx.symbolTable()), nullptr);
}

void Analyzer::resolveTypes() {
    struct TypeVisitor {
        TypeVisitor(const Options& options, Context& ctx, Analyzer& analyzer, SymbolTable& symbolTable) noexcept
            : options(options), ctx(ctx), analyzer(analyzer), symbolTable(symbolTable) {
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_PROGRAM>) {
            visitChildrens(node);
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_IMPORT_STMT>) {
            acceptNode(node->import_stmt.root);
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_STRUCT_DECL>) {
            auto field = node->struct_decl.first_field;
            while (field) {
                acceptNode(field);
                field = field->next_sibling;
            }
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_FIELD_DECL>) {
            auto scope = symbolTable.getSymbol(node->field_decl.symbol)->scope;
            const auto fieldType = analyzer.findBaseType(scope, node->field_decl.type_hint);
            if (fieldType == Undefined) {
                ctx.log<ADV_STATUS_E3048>(options, node->location, node->field_decl.type_hint, node->field_decl.name);
                return;
            }
            auto field = symbolTable.getSymbol(node->field_decl.symbol);
            field->type = fieldType;
            node->resolved_type = fieldType;
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_INT_LITERAL>) {
            node->resolved_type = symbolTable.lookup(VM_VALUE_TYPE_INT);
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_FLOAT_LITERAL>) {
            node->resolved_type = symbolTable.lookup(VM_VALUE_TYPE_FLOAT);
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_STRING_LITERAL>) {
            node->resolved_type = symbolTable.lookup(VM_VALUE_TYPE_STRING);
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_BOOL_LITERAL>) {
            node->resolved_type = symbolTable.lookup(VM_VALUE_TYPE_BOOL);
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_NATIVE_DECL>) {
            auto returnType = symbolTable.lookupVoid();
            if (node->func_decl.return_type_hint.handle != 0) {
                auto scope = symbolTable.getSymbol(node->func_decl.symbol)->scope;
                returnType = analyzer.findBaseType(scope, node->func_decl.return_type_hint);
                if (returnType == Undefined) {
                    ctx.log<ADV_STATUS_E3045>(options, node->location, node->func_decl.return_type_hint, node->func_decl.name);
                    return;
                }
            }
            symbolTable.getSymbol(node->func_decl.symbol)->type = returnType;
            node->resolved_type = returnType;

            auto param = node->func_decl.first_param;
            while (param) {
                acceptNode(param);
                param = param->next_sibling;
            }
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_FUNCTION_DECL>) {
            auto returnType = symbolTable.lookupVoid();
            if (node->func_decl.return_type_hint.handle != 0) {
                auto scope = symbolTable.getSymbol(node->func_decl.symbol)->scope;
                returnType = analyzer.findBaseType(scope, node->func_decl.return_type_hint);
                if (returnType == Undefined) {
                    ctx.log<ADV_STATUS_E3011>(options, node->location, node->func_decl.return_type_hint, node->func_decl.name);
                    return;
                }
            }
            symbolTable.getSymbol(node->func_decl.symbol)->type = returnType;
            node->resolved_type = returnType;

            auto param = node->func_decl.first_param;
            while (param) {
                acceptNode(param);
                param = param->next_sibling;
            }
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_RETURN_STMT>) {
            adv_node_t* fn = node->parent;
            while (fn && fn->type != ADV_NODE_FUNCTION_DECL) {
                fn = fn->parent;
            }
            if (!fn) {
                ctx.log<ADV_STATUS_E3035>(options, node->location);
                return;
            }
            const bool hasExpr = node->expr_stmt.expr != nullptr;
            adv_symbol_h retType = Undefined;
            if (hasExpr) {
                retType = acceptNode(node->expr_stmt.expr);
                if (retType == Undefined) {
                    return;
                }
            }
            const auto resolvedType = symbolTable.getSymbol(fn->resolved_type);
            if (resolvedType->kind == ADV_SYMBOL_KIND_VOID && hasExpr) {
                ctx.log<ADV_STATUS_E3013>(options, node->location, fn->func_decl.name);
                return;
            }
            if (resolvedType->kind != ADV_SYMBOL_KIND_VOID && !hasExpr) {
                ctx.log<ADV_STATUS_E3014>(options, node->location, fn->func_decl.name);
                return;
            }
            if (fn->resolved_type != retType) {
                auto result = analyzer.getCastResult(retType, fn->resolved_type, false);
                if (result == CastResult::WarningTruncate) {
                    ctx.log<ADV_STATUS_W2002>(options, node->location, retType, fn->func_decl.return_type_hint);
                } else if (result == CastResult::ErrorForbidden) {
                    ctx.log<ADV_STATUS_E3015>(options, node->location, retType, fn->func_decl.return_type_hint, fn->func_decl.name);
                    return;
                }
                node->expr_stmt.expr = analyzer.promoteCastNode(node->expr_stmt.expr, fn->resolved_type);
                node->resolved_type = fn->resolved_type;
            }
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_EXPR_STMT>) {
            acceptNode(node->expr_stmt.expr);
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_PARAM_DECL>) {
            const bool hasTypeHint = node->param_decl.type_hint.handle != 0;
            if (!hasTypeHint) {
                ctx.log<ADV_STATUS_E3016>(options, node->location, node->param_decl.name);
                return;
            }
            auto scope = symbolTable.getSymbol(node->param_decl.symbol)->scope;
            const auto paramType = analyzer.findBaseType(scope, node->param_decl.type_hint);
            if (paramType == Undefined) {
                ctx.log<ADV_STATUS_E3017>(options, node->location, node->param_decl.type_hint, node->param_decl.name);
                return;
            }
            symbolTable.getSymbol(node->param_decl.symbol)->type = paramType;
            node->resolved_type = paramType;
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_IDENTIFIER_EXPR>) {
            const auto sym = symbolTable.getSymbol(node->id_expr.symbol);
            if (sym) {
                if (sym->type == Undefined) {
                    ctx.log<ADV_STATUS_E3018>(options, node->location, node->id_expr.name);
                    return;
                }
                node->resolved_type = sym->type;
            }
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_BINARY_EXPR>) {
            const auto leftType = acceptNode(node->binary_expr.left);
            const auto rightType = acceptNode(node->binary_expr.right);
            if (leftType == Undefined || rightType == Undefined) {
                return;
            }
            if (node->binary_expr.op == Parser::token::LOWERBOUND || node->binary_expr.op == Parser::token::UPPERBOUND) {
                const auto op = node->binary_expr.op == Parser::token::LOWERBOUND ? "lowerbound" : "upperbound";
                const auto arrayType = symbolTable.getSymbol(leftType);
                if (arrayType->kind != ADV_SYMBOL_KIND_ARRAY) {
                    ctx.log<ADV_STATUS_E3061>(options, node->binary_expr.left->location, op, leftType);
                    return;
                }
                const auto elementType = arrayType->type;
                if (!analyzer.isOrderableType(elementType)) {
                    ctx.log<ADV_STATUS_E3065>(options, node->binary_expr.left->location, op, elementType);
                    return;
                }
                if (rightType != elementType) {
                    const auto result = analyzer.getCastResult(rightType, elementType, false);
                    if (result == CastResult::WarningTruncate) {
                        ctx.log<ADV_STATUS_W2007>(options, node->binary_expr.right->location, rightType, elementType);
                    } else if (result == CastResult::ErrorForbidden) {
                        ctx.log<ADV_STATUS_E3062>(options, node->binary_expr.right->location, op, rightType, elementType);
                        return;
                    }
                    node->binary_expr.right = analyzer.promoteCastNode(node->binary_expr.right, elementType);
                }
                node->resolved_type = symbolTable.lookup(VM_VALUE_TYPE_INT);
                return;
            }
            if (node->binary_expr.op == Parser::token::CONTAINS || node->binary_expr.op == Parser::token::REMOVE) {
                const auto isRemove = node->binary_expr.op == Parser::token::REMOVE;
                const auto collectionType = symbolTable.getSymbol(leftType);
                const auto keyType = symbolTable.getSymbol(rightType);
                if (!collectionType) {
                    return;
                }
                if (collectionType->kind != ADV_SYMBOL_KIND_ARRAY && collectionType->kind != ADV_SYMBOL_KIND_MAP) {
                    if (isRemove) {
                        ctx.log<ADV_STATUS_E3057>(options, node->binary_expr.left->location, collectionType->name);
                    } else {
                        ctx.log<ADV_STATUS_E3055>(options, node->binary_expr.left->location, collectionType->name);
                    }
                    return;
                }
                if (collectionType->kind == ADV_SYMBOL_KIND_ARRAY) {
                    const auto expectedType = isRemove ? symbolTable.lookup(VM_VALUE_TYPE_INT) : collectionType->type;
                    if (rightType != expectedType) {
                        if (isRemove) {
                            ctx.log<ADV_STATUS_E3051>(options, node->binary_expr.right->location, rightType);
                        } else {
                            ctx.log<ADV_STATUS_E3056>(options, node->binary_expr.right->location, expectedType, rightType);
                        }
                        return;
                    }
                } else {
                    if (!keyType || keyType->kind != ADV_SYMBOL_KIND_PRIMITIVE) {
                        ctx.log<ADV_STATUS_E3052>(options, node->binary_expr.right->location, rightType);
                        return;
                    }
                    const auto expectedKeyType = symbolTable.lookup(collectionType->primitive_type);
                    if (rightType != expectedKeyType) {
                        ctx.log<ADV_STATUS_E3053>(options, node->binary_expr.right->location, expectedKeyType, rightType);
                        return;
                    }
                }
                node->resolved_type = symbolTable.lookup(VM_VALUE_TYPE_BOOL);
                return;
            }
            const auto leftSymbol = symbolTable.getSymbol(leftType);
            const auto rightSymbol = symbolTable.getSymbol(rightType);

            if (leftSymbol && rightSymbol && leftSymbol->kind == ADV_SYMBOL_KIND_STRUCTURE &&
                rightSymbol->kind == ADV_SYMBOL_KIND_STRUCTURE) {
                if (leftType == rightType && isComparisonOp(node->binary_expr.op)) {
                    analyzer.expandStructureComparison(node, leftType, symbolTable);
                    if (node->resolved_type != Undefined && node->type == ADV_NODE_BINARY_EXPR) {
                        acceptNode(node);
                    }
                    return;
                } else if (leftType != rightType) {
                    ctx.log<ADV_STATUS_E3019>(options, node->location, leftType, rightType);
                } else {
                    ctx.log<ADV_STATUS_E3064>(options, node->location, "operator is not supported");
                }
                return;
            }

            if ((leftSymbol && leftSymbol->kind == ADV_SYMBOL_KIND_STRUCTURE) ||
                (rightSymbol && rightSymbol->kind == ADV_SYMBOL_KIND_STRUCTURE)) {
                ctx.log<ADV_STATUS_E3019>(options, node->location, leftType, rightType);
                return;
            }

            if (leftSymbol->kind != ADV_SYMBOL_KIND_PRIMITIVE || rightSymbol->kind != ADV_SYMBOL_KIND_PRIMITIVE) {
                ctx.log<ADV_STATUS_E3033>(options, node->location, leftType, rightType);
                return;
            }

            const auto leftPrimitive = leftSymbol->primitive_type;
            const auto rightPrimitive = rightSymbol->primitive_type;
            const auto op = node->binary_expr.op;

            if (isLogicOp(op)) {
                if (leftPrimitive != VM_VALUE_TYPE_BOOL || rightPrimitive != VM_VALUE_TYPE_BOOL) {
                    ctx.log<ADV_STATUS_E3031>(options, node->location, leftSymbol->name, rightSymbol->name);
                    return;
                }
                node->resolved_type = symbolTable.lookup(VM_VALUE_TYPE_BOOL);
                return;
            }

            if (isBitwiseOp(op) || op == '%') {
                if (leftPrimitive != VM_VALUE_TYPE_INT || rightPrimitive != VM_VALUE_TYPE_INT) {
                    ctx.log<ADV_STATUS_E3032>(options, node->location, leftSymbol->name, rightSymbol->name);
                    return;
                }
                node->resolved_type = symbolTable.lookup(VM_VALUE_TYPE_INT);
                return;
            }

            auto targetType = leftType;
            if (leftType != rightType) {
                const auto needSwap = static_cast<int>(rightPrimitive) < static_cast<int>(leftPrimitive);
                const auto from = needSwap ? rightType : leftType;
                const auto to = needSwap ? leftType : rightType;
                const auto result = analyzer.getCastResult(from, to, false);
                if (result == CastResult::WarningTruncate) {
                    ctx.log<ADV_STATUS_W2003>(options, node->location, from, to);
                } else if (result == CastResult::ErrorForbidden) {
                    ctx.log<ADV_STATUS_E3019>(options, node->location, from, to);
                    return;
                }
                if (leftType == from) {
                    node->binary_expr.left = analyzer.promoteCastNode(node->binary_expr.left, to);
                } else {
                    node->binary_expr.right = analyzer.promoteCastNode(node->binary_expr.right, to);
                }
                targetType = to;
            }

            if (isComparisonOp(node->binary_expr.op)) {
                node->resolved_type = symbolTable.lookup(VM_VALUE_TYPE_BOOL);
            } else {
                node->resolved_type = targetType;
            }
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_CALL_EXPR>) {
            auto sym = symbolTable.getSymbol(node->call_expr.symbol);
            if (sym->kind != ADV_SYMBOL_KIND_FUNCTION && sym->kind != ADV_SYMBOL_KIND_NATIVE) {
                ctx.log<ADV_STATUS_E3021>(options, node->location, node->call_expr.name);
                return;
            }
            node->resolved_type = sym->type;
            if (node->call_expr.is_async) {
                if (sym->kind == ADV_SYMBOL_KIND_NATIVE) {
                    ctx.log<ADV_STATUS_E3068>(options, node->location, node->call_expr.name);
                    return;
                }
                node->resolved_type = symbolTable.addFuture(ctx, sym->scope, sym->type);
            }

            adv_node_t** argPtr = &node->call_expr.first_arg;
            const auto paramCount = sym->linearChildren.size();
            if (paramCount != node->call_expr.arg_count) {
                ctx.log<ADV_STATUS_E3022>(options, node->location, node->call_expr.name, paramCount, node->call_expr.arg_count);
                return;
            }
            for (size_t i = 0; i < paramCount; ++i) {
                auto arg = *argPtr;
                const auto argType = acceptNode(arg);
                const auto paramHandle = symbolTable.getSymbol(node->call_expr.symbol)->linearChildren[i];
                const auto param = symbolTable.getSymbol(paramHandle);
                const auto paramType = param->type;
                if (argType == Undefined) {
                    return;
                }
                if (argType != paramType) {
                    const auto result = analyzer.getCastResult(argType, paramType, false);
                    if (result == CastResult::WarningTruncate) {
                        ctx.log<ADV_STATUS_W2004>(options, arg->location, argType, paramType, param->name, node->call_expr.name);
                    } else if (result == CastResult::ErrorForbidden) {
                        ctx.log<ADV_STATUS_E3023>(options, arg->location, param->name, argType, paramType, node->call_expr.name);
                        continue;
                    }
                    *argPtr = analyzer.promoteCastNode(arg, paramType);
                    (*argPtr)->next_sibling = arg->next_sibling;
                    arg->next_sibling = nullptr;
                }
                argPtr = &(*argPtr)->next_sibling;
            }
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_UNARY_EXPR>) {
            auto typeHandle = acceptNode(node->unary_expr.operand);
            if (typeHandle == Undefined) {
                return;
            }
            auto typeSymbol = symbolTable.getSymbol(typeHandle);
            assert(typeSymbol);
            if (node->unary_expr.op == Parser::token::AWAIT) {
                if (typeSymbol->kind != ADV_SYMBOL_KIND_FUTURE) {
                    ctx.log<ADV_STATUS_E3067>(options, node->location, typeSymbol->name);
                    return;
                }
                node->resolved_type = typeSymbol->type;
                return;
            }
            if (node->unary_expr.op == Parser::token::LENGTH) {
                if (typeSymbol->kind != ADV_SYMBOL_KIND_ARRAY && typeSymbol->kind != ADV_SYMBOL_KIND_MAP) {
                    ctx.log<ADV_STATUS_E3054>(options, node->location, typeSymbol->name);
                    return;
                }
                node->resolved_type = symbolTable.lookup(VM_VALUE_TYPE_INT);
                return;
            }
            if (node->unary_expr.op == Parser::token::COPY) {
                if (typeSymbol->kind != ADV_SYMBOL_KIND_ARRAY && typeSymbol->kind != ADV_SYMBOL_KIND_MAP) {
                    ctx.log<ADV_STATUS_E3058>(options, node->location, typeSymbol->name);
                    return;
                }
                node->resolved_type = typeHandle;
                return;
            }
            if (node->unary_expr.op == Parser::token::KEYS || node->unary_expr.op == Parser::token::VALUES) {
                const bool keys = node->unary_expr.op == Parser::token::KEYS;
                if (typeSymbol->kind != ADV_SYMBOL_KIND_MAP) {
                    ctx.log<ADV_STATUS_E3060>(options, node->location, keys ? "keys" : "values", typeSymbol->name);
                    return;
                }
                const auto elementType = keys ? symbolTable.lookup(typeSymbol->primitive_type) : typeSymbol->type;
                node->resolved_type = symbolTable.addArray(ctx, typeSymbol->scope, elementType);
                return;
            }
            if (node->unary_expr.op == Parser::token::CLEAR) {
                if (typeSymbol->kind != ADV_SYMBOL_KIND_ARRAY && typeSymbol->kind != ADV_SYMBOL_KIND_MAP) {
                    ctx.log<ADV_STATUS_E3059>(options, node->location, typeSymbol->name);
                    return;
                }
                node->resolved_type = symbolTable.lookupVoid();
                return;
            }
            if (node->unary_expr.op == Parser::token::SORT || node->unary_expr.op == Parser::token::REVERSE) {
                const bool isSort = node->unary_expr.op == Parser::token::SORT;
                const auto op = isSort ? "sort" : "reverse";
                if (typeSymbol->kind != ADV_SYMBOL_KIND_ARRAY) {
                    ctx.log<ADV_STATUS_E3061>(options, node->location, op, typeHandle);
                    return;
                }
                if (isSort && !analyzer.isOrderableType(typeSymbol->type)) {
                    ctx.log<ADV_STATUS_E3065>(options, node->location, "sort", typeSymbol->type);
                    return;
                }
                node->resolved_type = symbolTable.lookupVoid();
                return;
            }
            if (typeSymbol->kind != ADV_SYMBOL_KIND_PRIMITIVE) {
                ctx.log<ADV_STATUS_E3066>(options, node->location, typeSymbol->name);
                return;
            }
            const auto type = typeSymbol->primitive_type;
            const auto op = node->unary_expr.op;
            if (op == Parser::token::NOT) {
                if (type != VM_VALUE_TYPE_BOOL) {
                    ctx.log<ADV_STATUS_E3028>(options, node->location, typeSymbol->name);
                    return;
                }
            } else if (op == '~') {
                if (type != VM_VALUE_TYPE_INT) {
                    ctx.log<ADV_STATUS_E3029>(options, node->location, typeSymbol->name);
                    return;
                }
            } else if (op == '-') {
                if (type != VM_VALUE_TYPE_INT && type != VM_VALUE_TYPE_FLOAT) {
                    ctx.log<ADV_STATUS_E3030>(options, node->location, typeSymbol->name);
                    return;
                }
            } else {
                assert(!"unreachable code");
            }
            node->resolved_type = typeHandle;
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_ASSIGN_EXPR>) {
            const auto targetType = acceptNode(node->assign_expr.target);
            if (targetType == Undefined) {
                return;
            }
            const auto valueType = acceptNode(node->assign_expr.val);
            if (valueType == Undefined) {
                return;
            }
            if (targetType != valueType) {
                auto result = analyzer.getCastResult(valueType, targetType, false);
                if (result == CastResult::WarningTruncate) {
                    ctx.log<ADV_STATUS_W2005>(options, node->location, valueType, targetType);
                } else if (result == CastResult::ErrorForbidden) {
                    ctx.log<ADV_STATUS_E3024>(options, node->location, valueType, targetType);
                    return;
                }
                node->assign_expr.val = analyzer.promoteCastNode(node->assign_expr.val, targetType);
            }
            node->resolved_type = targetType;
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_VAR_DECL>) {
            const bool hasTypeHint = node->var_decl.type_hint.handle != 0;
            const bool hasInitExpr = node->var_decl.init_expr != nullptr;
            if (!hasTypeHint && !hasInitExpr) {
                ctx.log<ADV_STATUS_E3025>(options, node->location, node->var_decl.name);
                return;
            }
            adv_symbol_h hintType = Undefined;
            adv_symbol_h initType = Undefined;
            if (hasTypeHint) {
                auto scope = symbolTable.getSymbol(node->var_decl.symbol)->scope;
                hintType = analyzer.findBaseType(scope, node->var_decl.type_hint);
                if (hintType == Undefined) {
                    ctx.log<ADV_STATUS_E3026>(options, node->location, node->var_decl.type_hint, node->var_decl.name);
                    return;
                }
            }
            if (hasInitExpr) {
                initType = acceptNode(node->var_decl.init_expr);
                if (initType == Undefined) {
                    return;
                }
                if (initType == symbolTable.lookupVoid()) {
                    ctx.log<ADV_STATUS_E3063>(options, node->var_decl.init_expr->location, node->var_decl.name);
                    return;
                }
            }
            if (hasTypeHint && hasInitExpr && hintType != initType) {
                auto result = analyzer.getCastResult(initType, hintType, false);
                if (result == CastResult::WarningTruncate) {
                    ctx.log<ADV_STATUS_W2006>(options, node->location, initType, hintType, node->var_decl.name);
                } else if (result == CastResult::ErrorForbidden) {
                    ctx.log<ADV_STATUS_E3027>(options, node->location, node->var_decl.name, initType, hintType);
                    return;
                }
                node->var_decl.init_expr = analyzer.promoteCastNode(node->var_decl.init_expr, hintType);
            }
            const auto finalType = hasTypeHint ? hintType : initType;

            symbolTable.getSymbol(node->var_decl.symbol)->type = finalType;
            node->resolved_type = finalType;
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_EXPLICIT_CAST_EXPR>) {
            const auto srcType = acceptNode(node->cast_expr.operand);
            if (srcType == Undefined) {
                return;
            }
            adv_node_t* fn = node->parent;
            while (fn && fn->type != ADV_NODE_FUNCTION_DECL) {
                fn = fn->parent;
            }
            auto scope = fn ? symbolTable.getSymbol(fn->func_decl.symbol)->scope : symbolTable.getGlobalScope();
            const auto targetType = analyzer.findBaseType(scope, node->cast_expr.target_type_hint);
            if (targetType == Undefined) {
                ctx.log<ADV_STATUS_E3010>(options, node->location, node->cast_expr.target_type_hint);
                return;
            }
            const auto result = analyzer.getCastResult(srcType, targetType, true);
            if (result == CastResult::ErrorForbidden) {
                ctx.log<ADV_STATUS_E3012>(options, node->location, srcType, node->cast_expr.target_type_hint);
                return;
            }
            node->cast_expr.from_type = srcType;
            node->cast_expr.to_type = targetType;
            node->resolved_type = targetType;
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_BLOCK>) {
            visitChildrens(node);
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_IF_STMT>) {
            const auto condType = acceptNode(node->if_stmt.cond);
            if (condType != Undefined && condType != symbolTable.lookup(VM_VALUE_TYPE_BOOL)) {
                ctx.log<ADV_STATUS_E3034>(options, node->if_stmt.cond->location, condType);
            }
            if (node->if_stmt.then_branch) {
                acceptNode(node->if_stmt.then_branch);
            }
            if (node->if_stmt.else_branch) {
                acceptNode(node->if_stmt.else_branch);
            }
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_WHILE_STMT>) {
            const auto condType = acceptNode(node->while_stmt.cond);
            if (condType != Undefined && condType != symbolTable.lookup(VM_VALUE_TYPE_BOOL)) {
                ctx.log<ADV_STATUS_E3036>(options, node->while_stmt.cond->location, condType);
            }
            if (node->while_stmt.body) {
                acceptNode(node->while_stmt.body);
            }
        }
        void visit(adv_node_t* /* node */, Tag<ADV_NODE_YIELD_STMT>) {
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_WAIT_STMT>) {
            if (!node->expr_stmt.expr) {
                ctx.log<ADV_STATUS_E3041>(options, node->location);
                return;
            }
            const auto exprType = acceptNode(node->expr_stmt.expr);
            if (exprType == Undefined) {
                return;
            }
            if (exprType != symbolTable.lookup(VM_VALUE_TYPE_INT)) {
                ctx.log<ADV_STATUS_E3040>(options, node->expr_stmt.expr->location, exprType);
                return;
            }
        }
        void visit(adv_node_t* /* node */, Tag<ADV_NODE_IMPLICIT_CAST_EXPR>) {
            assert(!"unreachable code");
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_MEMBER_ACCESS>) {
            const auto targetTypeHandle = acceptNode(node->member_access.target);
            if (targetTypeHandle == Undefined) {
                return;
            }
            const auto targetType = symbolTable.getSymbol(targetTypeHandle);
            if (!targetType) {
                return;
            }
            if (targetType->kind == ADV_SYMBOL_KIND_STRUCTURE) {
                for (const auto fieldHandle : targetType->linearChildren) {
                    const auto field = symbolTable.getSymbol(fieldHandle);
                    if (field && field->name == node->member_access.member) {
                        if (field->type == Undefined) {
                            ctx.log<ADV_STATUS_E3018>(options, node->location, field->name);
                            return;
                        }
                        node->member_access.symbol = fieldHandle;
                        node->resolved_type = field->type;
                        return;
                    }
                }
            }
            ctx.log<ADV_STATUS_E3049>(options, node->location, targetTypeHandle, node->member_access.member);
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_COLLECTION_GET_EXPR>) {
            const auto collectionType = acceptNode(node->collection_get_expr.collection);
            const auto keyType = acceptNode(node->collection_get_expr.key);
            if (collectionType == Undefined || keyType == Undefined) {
                return;
            }

            const auto collectionSymbol = symbolTable.getSymbol(collectionType);
            if (!collectionSymbol || (collectionSymbol->kind != ADV_SYMBOL_KIND_ARRAY && collectionSymbol->kind != ADV_SYMBOL_KIND_MAP)) {
                ctx.log<ADV_STATUS_E3050>(options, node->location, collectionType);
                return;
            }
            if (collectionSymbol->kind == ADV_SYMBOL_KIND_ARRAY) {
                const auto intType = symbolTable.lookup(VM_VALUE_TYPE_INT);
                if (keyType != intType) {
                    ctx.log<ADV_STATUS_E3051>(options, node->collection_get_expr.key->location, keyType);
                    return;
                }
            } else {
                const auto keySymbol = symbolTable.getSymbol(keyType);
                if (!keySymbol || keySymbol->kind != ADV_SYMBOL_KIND_PRIMITIVE) {
                    ctx.log<ADV_STATUS_E3052>(options, node->collection_get_expr.key->location, keyType);
                    return;
                }
                const auto expectedKeyType = symbolTable.lookup(collectionSymbol->primitive_type);
                if (keyType != expectedKeyType) {
                    ctx.log<ADV_STATUS_E3053>(options, node->collection_get_expr.key->location, expectedKeyType, keyType);
                    return;
                }
                node->collection_get_expr.is_map = true;
            }
            node->resolved_type = collectionSymbol->type;
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_COLLECTION_SET_STMT>) {
            const auto collectionType = acceptNode(node->collection_set_stmt.collection);
            const auto keyType = acceptNode(node->collection_set_stmt.key);
            const auto valueType = acceptNode(node->collection_set_stmt.value);
            if (collectionType == Undefined || keyType == Undefined || valueType == Undefined) {
                return;
            }

            const auto collectionSymbol = symbolTable.getSymbol(collectionType);
            if (!collectionSymbol || (collectionSymbol->kind != ADV_SYMBOL_KIND_ARRAY && collectionSymbol->kind != ADV_SYMBOL_KIND_MAP)) {
                ctx.log<ADV_STATUS_E3050>(options, node->location, collectionType);
                return;
            }
            if (collectionSymbol->kind == ADV_SYMBOL_KIND_ARRAY) {
                const auto intType = symbolTable.lookup(VM_VALUE_TYPE_INT);
                if (keyType != intType) {
                    ctx.log<ADV_STATUS_E3051>(options, node->collection_set_stmt.key->location, keyType);
                    return;
                }
            } else {
                const auto keySymbol = symbolTable.getSymbol(keyType);
                if (!keySymbol || keySymbol->kind != ADV_SYMBOL_KIND_PRIMITIVE) {
                    ctx.log<ADV_STATUS_E3052>(options, node->collection_set_stmt.key->location, keyType);
                    return;
                }
                const auto expectedKeyType = symbolTable.lookup(collectionSymbol->primitive_type);
                if (keyType != expectedKeyType) {
                    ctx.log<ADV_STATUS_E3053>(options, node->collection_set_stmt.key->location, expectedKeyType, keyType);
                    return;
                }
                node->collection_set_stmt.is_map = true;
            }

            const auto elementType = collectionSymbol->type;
            if (valueType != elementType) {
                const auto result = analyzer.getCastResult(valueType, elementType, false);
                if (result == CastResult::WarningTruncate) {
                    ctx.log<ADV_STATUS_W2005>(options, node->location, valueType, elementType);
                } else if (result == CastResult::ErrorForbidden) {
                    ctx.log<ADV_STATUS_E3024>(options, node->location, valueType, elementType);
                    return;
                }
                node->collection_set_stmt.value = analyzer.promoteCastNode(node->collection_set_stmt.value, elementType);
            }
        }
        void visitChildrens(adv_node_t* node) {
            analyzer.visitStmtsWithRules(node, [this](auto node, auto /* parent */) { acceptNode(node); });
        }
        adv_symbol_h acceptNode(adv_node_t* node) {
            accept<TypeVisitor>(node, std::cref(options), std::ref(ctx), std::ref(analyzer), std::ref(symbolTable));
            return node ? node->resolved_type : Undefined;
        }
        const Options& options;
        Context& ctx;
        Analyzer& analyzer;
        SymbolTable& symbolTable;
    };
    accept<TypeVisitor>(_ctx.root(), std::cref(_options), std::ref(_ctx), std::ref(*this), std::ref(_ctx.symbolTable()));
}

void Analyzer::resolveSlots() {
    struct SlotVisitor {
        SlotVisitor(const Options& options, Context& ctx, Analyzer& analyzer, SymbolTable& symbolTable) noexcept
            : options(options), ctx(ctx), analyzer(analyzer), symbolTable(symbolTable) {
        }

        void visit(adv_node_t* node, Tag<ADV_NODE_PROGRAM>) {
            visitChildrens(node);
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_IMPORT_STMT>) {
            acceptNode(node->import_stmt.root);
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_STRUCT_DECL>) {
            calculateStructureSlots(symbolTable.getSymbol(node->struct_decl.symbol), nullptr);
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_NATIVE_DECL>) {
            auto param = node->func_decl.first_param;
            while (param) {
                calculateSymbolSlots(symbolTable.getSymbol(param->param_decl.symbol));
                param = param->next_sibling;
            }
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_VAR_DECL>) {
            auto sym = symbolTable.getSymbol(node->var_decl.symbol);
            if (calculateSymbolSlots(sym)) {
                analyzer.saveFrameSlot(sym);
            }
            acceptNode(node->var_decl.init_expr);
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_PARAM_DECL>) {
            auto sym = symbolTable.getSymbol(node->param_decl.symbol);
            if (calculateSymbolSlots(sym)) {
                analyzer.saveFrameSlot(sym);
            }
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_ASSIGN_EXPR>) {
            acceptNode(node->assign_expr.val);
            acceptNode(node->assign_expr.target);
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_RETURN_STMT>) {
            acceptNode(node->expr_stmt.expr);
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_EXPR_STMT>) {
            acceptNode(node->expr_stmt.expr);
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_WAIT_STMT>) {
            acceptNode(node->expr_stmt.expr);
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_BINARY_EXPR>) {
            acceptNode(node->binary_expr.left);
            acceptNode(node->binary_expr.right);
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_UNARY_EXPR>) {
            acceptNode(node->unary_expr.operand);
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_CALL_EXPR>) {
            auto arg = node->call_expr.first_arg;
            while (arg) {
                acceptNode(arg);
                arg = arg->next_sibling;
            }
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_MEMBER_ACCESS>) {
            const auto isNestedAccess =
                node->parent && node->parent->type == ADV_NODE_MEMBER_ACCESS && node->parent->member_access.target == node;
            if (!isNestedAccess) {
                auto root = node;
                while (root->type == ADV_NODE_MEMBER_ACCESS) {
                    root = root->member_access.target;
                }
                if (root->type == ADV_NODE_CALL_EXPR || root->type == ADV_NODE_COLLECTION_GET_EXPR ||
                    (root->type == ADV_NODE_UNARY_EXPR && root->unary_expr.op == Parser::token::AWAIT)) {
                    auto type = symbolTable.getSymbol(root->resolved_type);
                    if (type && type->kind == ADV_SYMBOL_KIND_STRUCTURE && calculateStructureSlots(type, nullptr)) {
                        auto& frame = analyzer.currFrame();
                        frame.maxTemporarySlots = std::max<adv_uint32_t>(frame.maxTemporarySlots, type->slot_count);
                    }
                }
            }
            acceptNode(node->member_access.target);
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_COLLECTION_GET_EXPR>) {
            acceptNode(node->collection_get_expr.collection);
            acceptNode(node->collection_get_expr.key);
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_COLLECTION_SET_STMT>) {
            acceptNode(node->collection_set_stmt.collection);
            acceptNode(node->collection_set_stmt.key);
            acceptNode(node->collection_set_stmt.value);
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_EXPLICIT_CAST_EXPR>) {
            acceptNode(node->cast_expr.operand);
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_IF_STMT>) {
            acceptNode(node->if_stmt.cond);
            acceptNode(node->if_stmt.then_branch);
            acceptNode(node->if_stmt.else_branch);
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_WHILE_STMT>) {
            acceptNode(node->while_stmt.cond);
            acceptNode(node->while_stmt.body);
        }
        void visit(adv_node_t* node, Tag<ADV_NODE_BLOCK>) {
            const auto slotsBeforeBlock = analyzer.currFrame().currentSlot;
            visitChildrens(node);
            analyzer.currFrame().currentSlot = slotsBeforeBlock;
        }
        void visit(...) {
        }
        void visitChildrens(adv_node_t* node) {
            analyzer.visitStmtsWithRules(node, [this](auto child, auto /* parent */) { acceptNode(child); }, false, true);
        }
        void acceptNode(adv_node_t* node) {
            accept<SlotVisitor>(node, std::cref(options), std::ref(ctx), std::ref(analyzer), std::ref(symbolTable));
        }
        bool calculateSymbolSlots(Symbol* sym) {
            const auto type = symbolTable.getSymbol(sym->type);
            if (!type) {
                return false;
            }
            if (type->kind == ADV_SYMBOL_KIND_PRIMITIVE || type->kind == ADV_SYMBOL_KIND_ARRAY || type->kind == ADV_SYMBOL_KIND_MAP ||
                type->kind == ADV_SYMBOL_KIND_FUTURE) {
                sym->slot_count = 1;
                return true;
            }
            if (type->kind == ADV_SYMBOL_KIND_STRUCTURE) {
                if (!calculateStructureSlots(type, nullptr)) {
                    return false;
                }
                sym->slot_count = type->slot_count;
                return true;
            }
            return false;
        }
        bool calculateStructureSlots(Symbol* structure, const Symbol* throughField) {
            switch (structure->slotLayoutState) {
            case SlotLayoutState::Resolved:
                return true;
            case SlotLayoutState::Invalid:
                return false;
            case SlotLayoutState::Resolving:
                assert(throughField);
                ctx.log<ADV_STATUS_E3046>(options, throughField->location, structure->name, throughField->name);
                return false;
            case SlotLayoutState::Unresolved:
                break;
            }

            structure->slotLayoutState = SlotLayoutState::Resolving;
            adv_uint32_t slotCount = 0;
            const auto maxSlotCount = static_cast<adv_uint32_t>(std::numeric_limits<adv_uint16_t>::max());
            for (const auto fieldHandle : structure->linearChildren) {
                auto field = symbolTable.getSymbol(fieldHandle);
                auto fieldType = symbolTable.getSymbol(field->type);
                if (!fieldType) {
                    structure->slotLayoutState = SlotLayoutState::Invalid;
                    return false;
                }

                adv_uint32_t fieldSlotCount = 0;
                if (fieldType->kind == ADV_SYMBOL_KIND_PRIMITIVE || fieldType->kind == ADV_SYMBOL_KIND_ARRAY ||
                    fieldType->kind == ADV_SYMBOL_KIND_MAP || fieldType->kind == ADV_SYMBOL_KIND_FUTURE ||
                    fieldType->kind == ADV_SYMBOL_KIND_MONO) {
                    fieldSlotCount = 1;
                } else if (fieldType->kind == ADV_SYMBOL_KIND_STRUCTURE) {
                    if (!calculateStructureSlots(fieldType, field)) {
                        structure->slotLayoutState = SlotLayoutState::Invalid;
                        return false;
                    }
                    fieldSlotCount = fieldType->slot_count;
                } else {
                    structure->slotLayoutState = SlotLayoutState::Invalid;
                    return false;
                }

                if (fieldSlotCount > maxSlotCount - slotCount) {
                    ctx.log<ADV_STATUS_E3047>(options, field->location, field->name);
                    structure->slotLayoutState = SlotLayoutState::Invalid;
                    return false;
                }
                field->slot_index = static_cast<adv_uint16_t>(slotCount);
                field->slot_count = static_cast<adv_uint16_t>(fieldSlotCount);
                slotCount += fieldSlotCount;
            }

            structure->slot_count = static_cast<adv_uint16_t>(slotCount);
            structure->slotLayoutState = SlotLayoutState::Resolved;
            return true;
        }

        const Options& options;
        Context& ctx;
        Analyzer& analyzer;
        SymbolTable& symbolTable;
    };

    pushFrame();
    accept<SlotVisitor>(_ctx.root(), std::cref(_options), std::ref(_ctx), std::ref(*this), std::ref(_ctx.symbolTable()));
    const auto rootFrameSize = currFrame().maxSlots + currFrame().maxTemporarySlots;
    if (rootFrameSize > std::numeric_limits<adv_uint16_t>::max()) {
        _ctx.log<ADV_STATUS_E3047>(_options, _ctx.root()->location, _ctx.rootModule());
        _ctx.setRootFrameSlots(0);
    } else {
        _ctx.setRootFrameSlots(static_cast<adv_uint16_t>(rootFrameSize));
    }
    popFrame();
}

void Analyzer::visitStmtsWithRules(
    adv_node_t* node, std::function<void(adv_node_t*, adv_node_t*)> accept, bool useScopes, bool allocateSlots) {
    auto hasFunctions = false;
    auto curr = node->stmts.first_stmt;
    while (curr) {
        accept(curr, node);
        if (curr->type == ADV_NODE_FUNCTION_DECL) {
            hasFunctions = true;
        }
        curr = curr->next_sibling;
    }
    if (hasFunctions) {
        auto& symbolTable = _ctx.symbolTable();
        curr = node->stmts.first_stmt;
        while (curr) {
            if (curr->type == ADV_NODE_FUNCTION_DECL) {
                if (useScopes) {
                    symbolTable.beginScope();
                }
                if (allocateSlots) {
                    pushFrame();
                }
                if (useScopes || allocateSlots) {
                    auto param = curr->func_decl.first_param;
                    while (param) {
                        accept(param, curr);
                        param = param->next_sibling;
                    }
                }
                accept(curr->func_decl.body, curr);
                if (allocateSlots) {
                    auto sym = symbolTable.getSymbol(curr->func_decl.symbol);
                    const auto frameSize = currFrame().maxSlots + currFrame().maxTemporarySlots;
                    if (frameSize > std::numeric_limits<adv_uint16_t>::max()) {
                        _ctx.log<ADV_STATUS_E3047>(_options, curr->location, sym->name);
                        sym->slot_count = 0;
                    } else {
                        sym->slot_count = static_cast<adv_uint16_t>(frameSize);
                    }
                    popFrame();
                }
                if (useScopes) {
                    symbolTable.endScope();
                }
            }
            curr = curr->next_sibling;
        }
    }
}

void Analyzer::pushFrame() {
    _frameStack.emplace();
}

void Analyzer::popFrame() noexcept {
    _frameStack.pop();
}

void Analyzer::saveFrameSlot(Symbol* sym) {
    if (!sym->is_global) {
        auto& frame = currFrame();
        const auto nextSlot = frame.currentSlot + sym->slot_count;
        const auto maxSlotCount = static_cast<adv_uint32_t>(std::numeric_limits<adv_uint16_t>::max());
        if (nextSlot > maxSlotCount) {
            _ctx.log<ADV_STATUS_E3047>(_options, sym->location, sym->name);
            return;
        }
        sym->slot_index = static_cast<adv_uint16_t>(frame.currentSlot);
        frame.currentSlot = nextSlot;
        frame.maxSlots = std::max(frame.maxSlots, nextSlot);
    }
}

Analyzer::FunctionFrameState& Analyzer::currFrame() noexcept {
    return _frameStack.top();
}

adv_node_t* Analyzer::promoteCastNode(adv_node_t* node, adv_symbol_h targetType) {
    if (!node || node->resolved_type == targetType) {
        return node;
    }
    auto castNode = _ctx.allocNode(node->location, ADV_NODE_IMPLICIT_CAST_EXPR);
    castNode->cast_expr.operand = node;
    castNode->cast_expr.from_type = node->resolved_type;
    castNode->cast_expr.to_type = targetType;
    castNode->resolved_type = targetType;
    return castNode;
}

CastResult Analyzer::getCastResult(adv_symbol_h from, adv_symbol_h to, bool isExplicitAs) noexcept {
    if (from == to) {
        return CastResult::OK;
    }
    const auto symbolFrom = _ctx.symbolTable().getSymbol(from);
    const auto symbolTo = _ctx.symbolTable().getSymbol(to);
    assert(symbolFrom);
    assert(symbolTo);
    if (symbolFrom->kind != ADV_SYMBOL_KIND_PRIMITIVE || symbolTo->kind != ADV_SYMBOL_KIND_PRIMITIVE) {
        return CastResult::ErrorForbidden;
    }
    if (symbolFrom->primitive_type == VM_VALUE_TYPE_BOOL) {
        return isExplicitAs ? CastResult::OK : CastResult::ErrorForbidden;
    }
    if (symbolFrom->primitive_type == VM_VALUE_TYPE_INT && symbolTo->primitive_type == VM_VALUE_TYPE_FLOAT) {
        return CastResult::OK;
    }
    if (symbolFrom->primitive_type == VM_VALUE_TYPE_FLOAT && symbolTo->primitive_type == VM_VALUE_TYPE_INT) {
        return isExplicitAs ? CastResult::OK : CastResult::WarningTruncate;
    }
    return isExplicitAs ? CastResult::OK : CastResult::ErrorForbidden;
}

bool Analyzer::isOrderableType(adv_symbol_h type) const {
    std::vector<adv_symbol_h> ancestors;
    auto isOrderable = [this, &ancestors](auto&& self, adv_symbol_h type) {
        const auto symbol = _ctx.symbolTable().getSymbol(type);
        if (!symbol) {
            return false;
        }
        if (symbol->kind == ADV_SYMBOL_KIND_PRIMITIVE) {
            return utils::isPrimitive(symbol->primitive_type);
        }
        if (symbol->kind != ADV_SYMBOL_KIND_STRUCTURE || std::find(ancestors.begin(), ancestors.end(), type) != ancestors.end()) {
            return false;
        }
        ancestors.push_back(type);
        for (const auto fieldHandle : symbol->linearChildren) {
            const auto field = _ctx.symbolTable().getSymbol(fieldHandle);
            if (!field || !self(self, field->type)) {
                ancestors.pop_back();
                return false;
            }
        }
        ancestors.pop_back();
        return true;
    };
    return isOrderable(isOrderable, type);
}

adv_symbol_h Analyzer::findBaseType(adv_scope_h scope, vm_string_h type) const noexcept {
    struct CompositeType {
        enum Kind {
            Future,
            Mono,
            Array,
            Map
        } kind;
        std::string_view key;
    };
    const std::string typeText(_ctx.getString(type));
    std::vector<CompositeType> types;
    std::string_view typeView(typeText);
    while (typeView.starts_with("array "sv) || typeView.starts_with("map "sv) || typeView.starts_with("future "sv) ||
           typeView.starts_with("mono "sv)) {
        if (typeView.starts_with("array "sv)) {
            types.push_back({CompositeType::Array, {}});
            typeView = typeView.substr(6);
        } else if (typeView.starts_with("future "sv)) {
            types.push_back({CompositeType::Future, {}});
            typeView = typeView.substr(7);
        } else if (typeView.starts_with("mono "sv)) {
            types.push_back({CompositeType::Mono, {}});
            typeView = typeView.substr(5);
        } else {
            typeView = typeView.substr(4);
            const auto pos = typeView.find(" of "sv);
            if (pos == std::string_view::npos) {
                return Undefined;
            }
            types.push_back({CompositeType::Map, typeView.substr(0, pos)});
            typeView = typeView.substr(pos + 4);
        }
    }
    auto& symbols = _ctx.symbolTable();
    adv_symbol_h result;
    if (typeView == "future"sv) {
        result = symbols.addFuture(_ctx, scope, symbols.lookupVoid());
    } else {
        result = symbols.lookup(scope, _ctx.intern(typeView));
        if (result == Undefined) {
            return Undefined;
        }
        const auto kind = symbols.getSymbol(result)->kind;
        if (kind != ADV_SYMBOL_KIND_PRIMITIVE && kind != ADV_SYMBOL_KIND_STRUCTURE) {
            return Undefined;
        }
    }

    for (auto it = types.rbegin(); it != types.rend(); ++it) {
        if (it->kind == CompositeType::Future) {
            result = symbols.addFuture(_ctx, scope, result);
        } else if (it->kind == CompositeType::Mono) {
            // result = symbols.addMono(_ctx, scope, result);
            // TODO: Handle Mono type
        } else if (it->kind == CompositeType::Array) {
            result = symbols.addArray(_ctx, scope, result);
        } else {
            const auto key = symbols.lookup(scope, _ctx.intern(it->key));
            if (key == Undefined || symbols.getSymbol(key)->kind != ADV_SYMBOL_KIND_PRIMITIVE) {
                return Undefined;
            }
            result = symbols.addMap(_ctx, scope, key, result);
        }
    }
    return result;
}

bool Analyzer::collectStructureLeafFields(
    adv_symbol_h structureType,
    const adv_location_t& loc,
    FieldPath& path,
    std::vector<adv_symbol_h>& ancestors,
    std::vector<FieldPath>& leafFields) {
    if (std::find(ancestors.begin(), ancestors.end(), structureType) != ancestors.end()) {
        _ctx.log<ADV_STATUS_E3064>(_options, loc, "recursive structure");
        return false;
    }
    ancestors.push_back(structureType);
    const auto structure = _ctx.symbolTable().getSymbol(structureType);
    for (const auto fieldHandle : structure->linearChildren) {
        const auto field = _ctx.symbolTable().getSymbol(fieldHandle);
        const auto fieldType = _ctx.symbolTable().getSymbol(field->type);
        if (!fieldType) {
            _ctx.log<ADV_STATUS_E3018>(_options, loc, field->name);
            return false;
        }
        path.push_back(fieldHandle);
        if (fieldType->kind == ADV_SYMBOL_KIND_STRUCTURE) {
            if (!collectStructureLeafFields(field->type, loc, path, ancestors, leafFields)) {
                return false;
            }
        } else if (fieldType->kind != ADV_SYMBOL_KIND_PRIMITIVE) {
            _ctx.log<ADV_STATUS_E3064>(_options, loc, "collection fields are not supported");
            return false;
        } else {
            leafFields.push_back(path);
        }
        path.pop_back();
    }
    ancestors.pop_back();
    return true;
}

adv_node_t* Analyzer::buildMemberAccessNode(adv_node_t* baseNode, const FieldPath& path, const adv_location_t& loc) {
    auto copy = _ctx.allocNode(baseNode->location, baseNode->type);
    *copy = *baseNode;
    copy->next_sibling = nullptr;
    if (baseNode->type == ADV_NODE_MEMBER_ACCESS) {
        copy->member_access.target = buildMemberAccessNode(baseNode->member_access.target, {}, loc);
        copy->member_access.target->parent = copy;
    }
    for (const auto fieldHandle : path) {
        const auto field = _ctx.symbolTable().getSymbol(fieldHandle);
        auto member = _ctx.allocNode(loc, ADV_NODE_MEMBER_ACCESS);
        member->member_access.target = copy;
        member->member_access.symbol = fieldHandle;
        member->member_access.member = field->name;
        member->resolved_type = field->type;
        copy->parent = member;
        copy = member;
    }
    return copy;
}

adv_node_t* Analyzer::buildEqualityComparison(
    adv_node_t* leftNode,
    adv_node_t* rightNode,
    const std::vector<FieldPath>& leafFields,
    bool isEqual,
    const adv_location_t& loc,
    SymbolTable& symbolTable) {

    if (leafFields.empty()) {
        auto literalNode = _ctx.allocNode(loc, ADV_NODE_BOOL_LITERAL);
        literalNode->bool_val = isEqual;
        literalNode->resolved_type = symbolTable.lookup(VM_VALUE_TYPE_BOOL);
        return literalNode;
    }

    adv_node_t* resultNode = nullptr;

    for (const auto& fieldPath : leafFields) {
        auto fieldCmpNode = _ctx.allocNode(loc, ADV_NODE_BINARY_EXPR);
        fieldCmpNode->binary_expr.op = isEqual ? Parser::token::EQ : Parser::token::NE;

        auto leftFieldNode = buildMemberAccessNode(leftNode, fieldPath, loc);
        fieldCmpNode->binary_expr.left = leftFieldNode;
        leftFieldNode->parent = fieldCmpNode;

        auto rightFieldNode = buildMemberAccessNode(rightNode, fieldPath, loc);
        fieldCmpNode->binary_expr.right = rightFieldNode;
        rightFieldNode->parent = fieldCmpNode;

        fieldCmpNode->resolved_type = symbolTable.lookup(VM_VALUE_TYPE_BOOL);

        if (!resultNode) {
            resultNode = fieldCmpNode;
        } else {
            auto chainNode = _ctx.allocNode(loc, ADV_NODE_BINARY_EXPR);
            chainNode->binary_expr.op = isEqual ? Parser::token::AND : Parser::token::OR;
            chainNode->binary_expr.left = resultNode;
            chainNode->binary_expr.right = fieldCmpNode;
            chainNode->resolved_type = symbolTable.lookup(VM_VALUE_TYPE_BOOL);
            resultNode->parent = chainNode;
            fieldCmpNode->parent = chainNode;
            resultNode = chainNode;
        }
    }

    return resultNode;
}

adv_node_t* Analyzer::buildLexicographicComparison(
    adv_node_t* leftNode,
    adv_node_t* rightNode,
    const std::vector<FieldPath>& leafFields,
    adv_uint32_t op,
    const adv_location_t& loc,
    SymbolTable& symbolTable) {

    if (leafFields.empty()) {
        auto literalNode = _ctx.allocNode(loc, ADV_NODE_BOOL_LITERAL);
        literalNode->bool_val = op == Parser::token::LE || op == Parser::token::GE;
        literalNode->resolved_type = symbolTable.lookup(VM_VALUE_TYPE_BOOL);
        return literalNode;
    }

    adv_node_t* resultNode = nullptr;

    for (auto it = leafFields.rbegin(); it != leafFields.rend(); ++it) {
        const auto& fieldPath = *it;

        auto fieldOpsNode = _ctx.allocNode(loc, ADV_NODE_BINARY_EXPR);
        auto fieldOp = op;
        if (resultNode && op == Parser::token::LE) {
            fieldOp = '<';
        } else if (resultNode && op == Parser::token::GE) {
            fieldOp = '>';
        }
        fieldOpsNode->binary_expr.op = fieldOp;

        auto leftFieldNode = buildMemberAccessNode(leftNode, fieldPath, loc);
        auto rightFieldNode = buildMemberAccessNode(rightNode, fieldPath, loc);

        fieldOpsNode->binary_expr.left = leftFieldNode;
        fieldOpsNode->binary_expr.right = rightFieldNode;
        leftFieldNode->parent = fieldOpsNode;
        rightFieldNode->parent = fieldOpsNode;
        fieldOpsNode->resolved_type = symbolTable.lookup(VM_VALUE_TYPE_BOOL);

        if (!resultNode) {
            resultNode = fieldOpsNode;
        } else {
            auto eqNode = _ctx.allocNode(loc, ADV_NODE_BINARY_EXPR);
            eqNode->binary_expr.op = Parser::token::EQ;

            auto leftEqFieldNode = buildMemberAccessNode(leftNode, fieldPath, loc);
            auto rightEqFieldNode = buildMemberAccessNode(rightNode, fieldPath, loc);

            eqNode->binary_expr.left = leftEqFieldNode;
            eqNode->binary_expr.right = rightEqFieldNode;
            leftEqFieldNode->parent = eqNode;
            rightEqFieldNode->parent = eqNode;
            eqNode->resolved_type = symbolTable.lookup(VM_VALUE_TYPE_BOOL);

            auto andNode = _ctx.allocNode(loc, ADV_NODE_BINARY_EXPR);
            andNode->binary_expr.op = Parser::token::AND;
            andNode->binary_expr.left = eqNode;
            andNode->binary_expr.right = resultNode;
            eqNode->parent = andNode;
            resultNode->parent = andNode;
            andNode->resolved_type = symbolTable.lookup(VM_VALUE_TYPE_BOOL);

            auto orNode = _ctx.allocNode(loc, ADV_NODE_BINARY_EXPR);
            orNode->binary_expr.op = Parser::token::OR;
            orNode->binary_expr.left = fieldOpsNode;
            orNode->binary_expr.right = andNode;
            fieldOpsNode->parent = orNode;
            andNode->parent = orNode;
            orNode->resolved_type = symbolTable.lookup(VM_VALUE_TYPE_BOOL);

            resultNode = orNode;
        }
    }

    return resultNode;
}

void Analyzer::expandStructureComparison(adv_node_t* node, adv_symbol_h structureType, SymbolTable& symbolTable) {
    auto isStableReference = [](adv_node_t* operand) {
        while (operand->type == ADV_NODE_MEMBER_ACCESS) {
            operand = operand->member_access.target;
        }
        return operand->type == ADV_NODE_IDENTIFIER_EXPR;
    };
    if (!isStableReference(node->binary_expr.left) || !isStableReference(node->binary_expr.right)) {
        _ctx.log<ADV_STATUS_E3064>(_options, node->location, "operands must be structure variables or fields");
        return;
    }
    FieldPath path;
    std::vector<adv_symbol_h> ancestors;
    std::vector<FieldPath> leafFields;
    if (!collectStructureLeafFields(structureType, node->location, path, ancestors, leafFields)) {
        return;
    }
    adv_node_t* expandedNode = nullptr;

    const auto op = node->binary_expr.op;

    if (op == Parser::token::EQ) {
        expandedNode =
            buildEqualityComparison(node->binary_expr.left, node->binary_expr.right, leafFields, true, node->location, symbolTable);
    } else if (op == Parser::token::NE) {
        expandedNode =
            buildEqualityComparison(node->binary_expr.left, node->binary_expr.right, leafFields, false, node->location, symbolTable);
    } else if (op == '<' || op == '>' || op == Parser::token::LE || op == Parser::token::GE) {
        expandedNode =
            buildLexicographicComparison(node->binary_expr.left, node->binary_expr.right, leafFields, op, node->location, symbolTable);
    }

    if (expandedNode) {
        const auto parent = node->parent;
        const auto sibling = node->next_sibling;
        *node = *expandedNode;
        node->parent = parent;
        node->next_sibling = sibling;
        if (node->type == ADV_NODE_BINARY_EXPR) {
            node->binary_expr.left->parent = node;
            node->binary_expr.right->parent = node;
        }
    }
}

bool Analyzer::isEqualityOp(adv_uint32_t op) noexcept {
    switch (op) {
    case Parser::token::EQ:
    case Parser::token::NE:
        return true;
    default:
        return false;
    }
}

bool Analyzer::isOrderingOp(adv_uint32_t op) noexcept {
    switch (op) {
    case '<':
    case '>':
    case Parser::token::LE:
    case Parser::token::GE:
        return true;
    default:
        return false;
    }
}

bool Analyzer::isComparisonOp(adv_uint32_t op) noexcept {
    return isEqualityOp(op) || isOrderingOp(op);
}

bool Analyzer::isArithmeticOp(adv_uint32_t op) noexcept {
    switch (op) {
    case '+':
    case '-':
    case '*':
    case '/':
    case '%':
        return true;
    default:
        return false;
    }
}

bool Analyzer::isBitwiseOp(adv_uint32_t op) noexcept {
    switch (op) {
    case '|':
    case '&':
    case '^':
    case Parser::token::SHL:
    case Parser::token::ASHR:
    case Parser::token::LSHR:
        return true;
    default:
        return false;
    }
}

bool Analyzer::isLogicOp(adv_uint32_t op) noexcept {
    switch (op) {
    case Parser::token::AND:
    case Parser::token::OR:
        return true;
    default:
        return false;
    }
}

} // namespace adv
