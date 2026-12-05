#include "Shop.h"

#include <algorithm>

Shop::Shop()
    : items_{
          {"scary_mask", "👺 Маска Скэри Бабуни", "Жуткая маска из темного лабиринта", 500, ItemCategory::Mask},
          {"golden_hands", "✨ Золотые Лапы Gorilla", "Блестящие руки с золотым отливом", 1000, ItemCategory::Skin},
          {"lava_aura", "🔥 Огненная Аура Лавы", "Пламенное свечение вокруг тела обезьяны", 1500, ItemCategory::Aura},
          {"top_hat", "🎩 Цилиндр Джентльмена", "Элегантная шляпа для стильного паркура", 300, ItemCategory::Hat},
          {"skeleton_skin", "💀 Скелет-Бабуин", "Светящиеся в темноте кости", 2500, ItemCategory::Skin},
      } {}

void Shop::addHorrorRubles(int amount) {
    if (amount > 0) horrorRubles_ += amount;
}

bool Shop::buyItem(const std::string& itemId) {
    auto it = std::find_if(items_.begin(), items_.end(), [&](const ShopItem& i) { return i.id == itemId; });
    if (it == items_.end()) return false;
    if (it->purchased) return true;

    if (horrorRubles_ >= it->price) {
        horrorRubles_ -= it->price;
        it->purchased = true;
        return true;
    }
    return false;
}

void Shop::toggleEquipItem(const std::string& itemId) {
    auto it = std::find_if(items_.begin(), items_.end(), [&](const ShopItem& i) { return i.id == itemId; });
    if (it == items_.end() || !it->purchased) return;

    const ItemCategory category = it->category;
    const bool wasEquipped = it->equipped;
    for (ShopItem& item : items_) {
        if (item.category == category) item.equipped = false;
    }
    it->equipped = !wasEquipped;
}
