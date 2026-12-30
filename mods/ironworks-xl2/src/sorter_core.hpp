#pragma once
#include <string_view>

namespace starkins {
enum class Route { reject, iron };
constexpr bool is_iron(std::string_view name) noexcept {
#define IRON_ID(id) if (name == id) return true;
#include "ore_ids.inc"
#undef IRON_ID
    return false;
}
constexpr Route route(std::string_view name) noexcept {
    return is_iron(name) ? Route::iron : Route::reject;
}
constexpr const char* belt(Route r) noexcept {
    return r == Route::iron ? "front" : "side";
}
} // namespace starkins
