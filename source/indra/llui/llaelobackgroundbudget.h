/** Optional owner-provided admission for UI work; no viewer library dependency. LGPL-2.1-only */
#pragma once
namespace AeloBackgroundBudget
{
inline bool (*admitThumbnail)() = nullptr;
inline double (*inventorySeconds)(double, bool interactive) = nullptr;
inline void (*recordThumbnail)(double) = nullptr;
inline void (*recordInventory)(double) = nullptr;
} // namespace AeloBackgroundBudget
