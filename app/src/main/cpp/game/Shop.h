#pragma once

#include <string>
#include <vector>

enum class ItemCategory { Hat, Mask, Skin, Aura };

struct ShopItem {
    std::string id;
    std::string name;
    std::string description;
    int price = 0;
    ItemCategory category = ItemCategory::Hat;
    bool purchased = false;
    bool equipped = false;
};

class Shop {
public:
    static constexpr int kStartingRubles = 500;

    Shop();

    int horrorRubles() const { return horrorRubles_; }
    void addHorrorRubles(int amount);

    const std::vector<ShopItem>& items() const { return items_; }
    bool buyItem(const std::string& itemId);
    void toggleEquipItem(const std::string& itemId);

private:
    int horrorRubles_ = kStartingRubles;
    std::vector<ShopItem> items_;
};
