#ifndef ADV_ANALYZER_HPP
#define ADV_ANALYZER_HPP

#include "compiler.hpp"

namespace adv {

class Options;
class Context;
class SymbolTable;

enum class CastResult {
    OK,
    WarningTruncate,
    ErrorForbidden
};

class Analyzer {
public:
    Analyzer(const Options& options, Context& ctx) noexcept;

    [[nodiscard]] adv_result_t build();

private:
    using FieldPath = std::vector<adv_symbol_h>;

    void resolveSymbols();
    void resolveTypes();
    void resolveSlots();

    void visitStmtsWithRules(
        adv_node_t* node,
        std::function<void(adv_node_t*, adv_node_t*)> accept,
        bool useScopes = false,
        bool allocateSlots = false);

    struct FunctionFrameState {
        adv_uint32_t currentSlot{};
        adv_uint32_t maxSlots{};
        adv_uint32_t maxTemporarySlots{};
    };

    void pushFrame();
    void popFrame() noexcept;
    void saveFrameSlot(class Symbol* sym);
    [[nodiscard]] FunctionFrameState& currFrame() noexcept;

    [[nodiscard]] adv_node_t* promoteCastNode(adv_node_t* node, adv_symbol_h targetType);
    [[nodiscard]] CastResult getCastResult(adv_symbol_h from, adv_symbol_h to, bool isExplicitAs) noexcept;
    [[nodiscard]] bool isOrderableType(adv_symbol_h type) const;
    [[nodiscard]] adv_symbol_h findBaseType(adv_scope_h scope, vm_string_h type) const noexcept;

    void expandStructureComparison(adv_node_t* node, adv_symbol_h structureType, SymbolTable& symbolTable);
    bool collectStructureLeafFields(
        adv_symbol_h structureType,
        const adv_location_t& loc,
        FieldPath& path,
        std::vector<adv_symbol_h>& ancestors,
        std::vector<FieldPath>& leafFields);
    [[nodiscard]] adv_node_t*
    buildMemberAccessNode(adv_node_t* baseNode, const FieldPath& path, const adv_location_t& loc);
    [[nodiscard]] adv_node_t* buildEqualityComparison(
        adv_node_t* leftNode,
        adv_node_t* rightNode,
        const std::vector<FieldPath>& leafFields,
        bool isEqual,
        const adv_location_t& loc,
        SymbolTable& symbolTable);
    [[nodiscard]] adv_node_t* buildLexicographicComparison(
        adv_node_t* leftNode,
        adv_node_t* rightNode,
        const std::vector<FieldPath>& leafFields,
        adv_uint32_t op,
        const adv_location_t& loc,
        SymbolTable& symbolTable);

    [[nodiscard]] static bool isEqualityOp(adv_uint32_t op) noexcept;
    [[nodiscard]] static bool isOrderingOp(adv_uint32_t op) noexcept;
    [[nodiscard]] static bool isComparisonOp(adv_uint32_t op) noexcept;
    [[nodiscard]] static bool isArithmeticOp(adv_uint32_t op) noexcept;
    [[nodiscard]] static bool isBitwiseOp(adv_uint32_t op) noexcept;
    [[nodiscard]] static bool isLogicOp(adv_uint32_t op) noexcept;

    const Options& _options;
    Context& _ctx;
    std::stack<FunctionFrameState> _frameStack{};
};

} // namespace adv

#endif // ADV_ANALYZER_HPP
